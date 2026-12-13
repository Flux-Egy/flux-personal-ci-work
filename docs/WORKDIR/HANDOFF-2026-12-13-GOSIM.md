# Handoff 13/12/2026 -- GO 12.3 simulation port (Personal build)

Read this first, then `docs/WORKDIR/HANDOFF-2026-12-12.md` (rules, own-branch procedure) and
`docs/WORKDIR/lessons/LESSON-cross-play-desync-method.md`.

## Goal
Make the PERSONAL Android build (com.generalsx.flux.personal, private, never published) simulate exactly like GeneralsOnline
(GO) client 2026.12.3 so it plays PC rooms and PC replays with identical checksums. Owner approved this on 12/12/2026
(Quick Match / EAC attestation is parked, not cancelled).

## Rules that never change (owner's)
- Never spoof or override the INI or exe checksum, never skip/weaken the join check, GO's checks or Easy Anti-Cheat. Leave
  GoPcBuild, anti-cheat and `gx_pc_compat.txt` exactly as they are. The phone matches the PC by running the same code and data.
- Community build (worktree wt/v20-beta) is not touched by this work.
- Push only to remote `flux-work` (Flux-Egy/flux-personal-ci-work), branch `v2.0-personal`:
  `git push flux-work v2.0-personal-work:v2.0-personal`. Never to Flux-Egy/flux-personal-ci or MYSOREZ's origin.
- Commits carry `[skip ci]`; a CI build is started by hand and ONLY with the owner's word:
  `gh workflow run build-android.yml -R Flux-Egy/flux-personal-ci-work --ref v2.0-personal`.
- No `git commit -a`, no bare `git stash`, LF endings, annotate edits `// GeneralsX @bugfix|@feature Flux Build DD/MM/YYYY ...`,
  diary entry in docs/DEV_BLOG/2026-12-DIARY.md.
- Phone is the owner's: no screenshots, no input/uiautomator.

## Where things are
- Worktree: /root/GeneralsMerge/wt/v20-work, branch `v2.0-personal-work`.
- GO source (public genonline-client) on the phone: /root/GO_Source. Pin: 12.3 = commit 481526c51 (12/12/2026); 12.2 = 042e732f0.
  Use `git -c gc.auto=0`, never modify its working tree.
- Scratchpad (may be cleared): /tmp/claude-0/-root/c16a1284-4277-4b71-9d2f-e2b64c83bb4d/scratchpad -- simport_classification.md
  (every file: take-theirs / merged / kept ours, with reasons), simport_test_plan.md (test procedure + decision tree),
  orchestrator_plan.md, synzh_ci.sh (clang syntax checker), l_gosim1.log / l_gosim2.log (CI failure logs).
  Copies are now in docs/WORKDIR/gosim/ (orchestrator_plan, simport_classification, simport_test_plan) and docs/WORKDIR/planning/PLAN-QuickMatch-Android-2026-12-12.md.

## What was done (local commits on v2.0-personal-work, all pushed)
- 33f74aac0 phase 1: math, WWMath, Lib headers, GO sim switches; RETAIL_COMPATIBLE_CRC=0; GameMath ON by default.
- 025f9d441 phase 2: 277 core sim files 3-way merged with GO 12.3 (GameLogic.cpp, Recorder, GameState, GlobalData kept ours; reasons in the classification file).
- 116c3e8d1 phase 3: GO's split pathfinder (Pathfinder/*) + CMake.
- 8629db772 phase 3b: startNewGame as GO decides it (team guard, WWMath::Sqrt start spots, local player by slot).
- 75e905077 phase 4: ScriptEngine base-frame timers, PlayerList slot table, replay header keys CH and AO accepted.
- 7870eb095 versionCode 20005, engine build 216.
- 34da5243a BitFlags tag types as GO 12.3 (first CI build failed at link: duplicate `BitFlags<117>::s_bitNameList`).
- (13/12, local, see git log) getFrameLegacy for every engine + IABS duplicate removed (second CI build, run 49021806064, failed on exactly these:
  `GameLogic::getFrameLegacy` missing in the 30 Hz engine; `IABS` redefinition in WorldBuilder/WHeightMapEdit.cpp).

## Lessons from the CI rounds (keep them)
- The dual-Hz build compiles FOUR engines (Zero Hour and Generals, 30 Hz and 60 Hz) plus FluxWB. Check every change in both modes:
  60 Hz defines GENERALS_ONLINE_HIGH_FPS_SERVER=1, LIMIT=60, FRAME_MULTIPLIER=2; 30 Hz LIMIT=30, MULTIPLIER=1 (CMakeLists.txt:99).
- A syntax-check failure is real until proven otherwise by the CI log. I once dismissed `getFrameLegacy` as an environment gap: wrong.
  Only these are known environment gaps: glm/glm.hpp (Bezier*, DumbProjectileBehavior), GameSpy headers, WOL* menus, GenOnline NetworkMesh etc.
- ninja keeps going past compile errors, so one CI round lists all compile errors but the LINK step only runs when everything compiled.
  Expect more link errors after the compile errors are gone.

## State at 13/12 03:30 (read this before "Next steps")
Build 20005 (run 49044444115) built and installed; on the original 12.3 replay every checkpoint was off by exactly 0x00080000 = one word
(m_forceIdleFramesCount 5 vs 6). Fix = INI.cpp parseDuration* as GO (commit after 11d4e0b04). Next build must show frame 100 = F5BC3D88.

## RESULT 13/12 ~05:00: build 20005 run 49048436742 matched the 12.3 snowy replay 975/975 checkpoints, 0 diverged.
Next: live PC room, other replays, performance vs 20004.

## 13/12 ~03:45: owner played a live PC room on 20005 without desync (0 DESYNC lines in the log). Map transfer stall at 99% is open (see diary 13/12).

## Next steps
1. Finish the two-mode syntax check (scratchpad hz_run.sh -> hz30_fail.txt / hz60_fail.txt), fix anything real, commit, push.
2. Ask the owner for the next CI build, watch it: `gh run view <id> -R Flux-Egy/flux-personal-ci-work --log-failed`.
3. When the APK builds: install 20005 over the Personal package (the APK is an artifact of the run; the owner's phone has the old 20004).
4. Proof test (details in simport_test_plan.md): replay `analysis_snowy_noCHAO.rep` (or the original match_1955366885376_player_107831.rep, now
   parseable) with
   `am start -n com.generalsx.flux.personal/com.generalsx.zerohour.GeneralsZHActivity --es gx_replay NAME.rep --ez gx_auto_quit true`
   then read `/data/media/0/Android/data/com.generalsx.flux.personal/files/generals-stderr.log` and `am force-stop` afterwards.
   Success = `replay crc for frame 0: ours=43AF50F8 recorded=43AF50F8`, then frame 100 = F5BC3D88, frame 200 = C6C9310F.
   Vendetta replay (match_1946*) was recorded by a 12.2 exe: a mismatch there is expected.
5. If frame 0 differs: follow the decision tree in simport_test_plan.md (stage CRCs `crc parts/ai/dump/locate`).
   Expect more small differences to appear one at a time after frame 0 matches (ARM vs x86 float behaviour, pathfinder details).
6. Measure performance: same replay on 20004 vs 20005, compare logic time / FPS in the log (GameMath and bigger pathfinder pools may cost something; unmeasured).

## Not verified (honest)
- Nothing has been run. No successful NDK build yet. GameMath-in-the-PC-exe is a strong guess from GO's source, not seen in the binary.
- The owner has not chosen the GO version for the tournament; 12.3 was chosen by me.
- GO asked in October that Android clients stay out of PC rooms: a tournament appearance may need GO's agreement.
