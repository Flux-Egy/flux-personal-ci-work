# GO 12.3 sim port: device test plan (build 20005, engine 216)

All runs on the phone use the launcher's Replay check screen (Logs -> Replay check), which starts
`-replay <name>` with `-gxFastTo -1 -gxAutoQuit` and switches `gx_net_trace.txt` on. No screenshots,
no input injection: only the launcher's own buttons and the log files.

Replays folder: `/data/media/0/Generals/Command and Conquer Generals Zero Hour Data/Replays/`
Logs: the user-data folder (`gx_replay_check_result.txt`, the `[GX-NET]` lines in the engine log).

Engine: both replays below are 60 Hz GeneralsOnline recordings, so the check must run on the
60 Hz engine (libmain60). Confirm the log's `[GX-FPS]` / logic rate line says 60 before reading any
number.

## 1. First run: `analysis_snowy_noCHAO.rep` (GO 12.3 era)

Why first: it is the 12.3 recording with no CH/AO keys in its header, so it loads even if the new
CH/AO parse were wrong, and it isolates the simulation change from the header change.

Proof lines (all three must appear exactly):

    [GX-NET] replay crc for frame 0: ours=43AF50F8 recorded=43AF50F8
    [GX-NET] replay crc for frame 100: ours=F5BC3D88 recorded=F5BC3D88
    [GX-NET] replay crc for frame 200: ours=C6C9310F recorded=C6C9310F

Then `gx_replay_check_result.txt` should read `status` ok with `matched` == `checkpoints`. Note the
`first_mismatch` line if not.

## 2. Header test: `match_1955366885376*.rep` (GO 12.3, header has `CH=..;AO=..;`)

Pass: the replay loads (no "options string" failure, the game starts) and its frame checkpoints
match the same way. A load failure here and a pass in step 1 means the CH/AO parse (GameInfo.cpp)
is the fault, not the simulation.

## 3. Regression on the old client: vendetta `match_1946531117056_player_65176.rep` (GO 12.2 era)

    [GX-NET] replay crc for frame 11: ours=8C601D54 recorded=8C601D54

12.2 did not use GameMath and its CRC frame-0 rule differed, so a mismatch here AFTER steps 1-2 pass
is expected-possible and is NOT a blocker for 12.3 crossplay: record it, do not "fix" it by mixing
math paths. (12.2 parity is what build 20004 had; 12.3 parity is what 20005 is for.)

## 4. Decision tree if snowy frame 0 differs

Frame 0 is computed before any command runs, so a frame-0 difference is map load / match start /
checksum shape, never gameplay.

1. Look at `crc parts frame 0` (objects / partition / player list / AI stage values).
   - Only the last stage (AI / GameSave tail) differs: checksum shape. Check the revision tag
     handling (`s_logicCRCRevision`, GlobalData tagged flag) and that `RETAIL_COMPATIBLE_CRC` is 0
     in every target (the build log of CMake shows `-DRETAIL_COMPATIBLE_CRC=0`).
   - The objects stage differs: go to 2.
   - The partition stage differs and objects match: shroud/threat grid; partition cell fill
     (`PartitionManager.cpp` circle fill) or object look radii.
   - The player list differs: player/team setup at match start (SidesList, Player::init,
     start positions, colours from `populateRandomSideAndColor`).
2. `crc obj frame 0`: per-object lines. Diff against nothing (no PC per-object data) but look for
   objects whose values are NaN, garbage, or obviously unset; a ThingTemplate default that moved
   (GO 12.3 INI/ThingTemplate changes) shows as every object of one template off.
3. `crc dump` / `crc locate` at frame 0: the stream is ~78446 words (92% partition cells).
   - The locator walks the recorded value backwards and prints single-word candidates. One clean
     candidate (a few bits apart, a small integer apart, zero on one side, or a rounded float) is
     the answer: map its index to the section with the `MARKER:` / mark lines printed around it.
   - "no single word reconciles the two" = more than one word differs (a Coord3D, a matrix, or a
     different object count). Then compare the dump section sizes: a different word COUNT in a
     section means an object/cell count difference (object created or not), not a value.
   - How to diff the 78446-word dump: dump both builds' streams for frame 0 (20004 = old, 20005 =
     new) with the same replay, `cut` the word column, and `diff` them; sections are delimited by
     the marker lines. The first differing section between 20004 and 20005 tells which ported
     change moved frame 0; the PC value tells which of the two is right.
4. If the stages all match but the final value does not: the revision tail (see 1).
5. If frame 0 matches but 100 or 200 does not: run `crc rng frame N` and the per-object diff between
   the last matching and first failing checkpoint (lesson file, "The playbook that works").
   Candidates specific to this port: Bezier missile paths (GLM summation order was replaced),
   script countdown timers (now step on IsBaseFrame, which is true on frame 0 unlike the old
   legacy-frame test), GameMath trig/sqrt (WWMath now dispatches to gm_* everywhere).
