# Personal build vs GO PC desync at the first checkpoint -- lead plan (12/12/2026)

Read-only investigation. Nothing in the repo or on the phone was changed. No replay was launched (none was needed).

## 0. The fact that changes the picture

GO's client source IS on this device: `/root/GO_Source` = `community-outpost/genonline-client` (partial clone, branch
`release/2026.11`, HEAD befb25f5f 23/11/2026). The repo's commits for the exact PC versions are present locally and the
remote is public (`git ls-remote` works; tags v2026.12.0-rc.* .. v2026.12.3):

- v2026.12.2 = `042e732f0c` (committed 06/12/2026 20:12 +0100), v2026.12.1 = `0d3c6331` (06/12 19:18)
  -> matches the three vendetta replays (PC exe built 6 Dec).
- v2026.12.3 = `481526c51` (12/12/2026 00:24 +0100) -> matches the snowy replay (exe built 12 Dec 01:27) and the live PC host.

I exported v2026.12.2's logic tree with `git archive` (blobs fetched lazily, read-only) to
`/tmp/claude-0/-root/c16a1284-4277-4b71-9d2f-e2b64c83bb4d/scratchpad/go122/` for diffing.
Note for whoever uses /root/GO_Source next: run git there with `-c gc.auto=0` (one of my commands triggered an auto-pack; it
was stopped; harmless but slow).

## 1. Ranked hypotheses

### H1 (most likely) -- our simulation is the legacy GO "gameclient" sim; GO 2026.12.x runs a different, rebuilt sim. VERIFIED in source; not yet proven numerically.

Evidence (all VERIFIED by diff of `/root/GeneralsMerge/wt/v20-work` against GO v2026.12.2 `042e732f0c`):
- Only GO's network/online/UI layer was ported in 2.0 (diary 05/12: "GO's network layer, online provider and UI sources come from
  genonline-client rc.4"). The game logic was not: `GeneralsMD/Code/GameEngine/Source/GameLogic` differs in 128 of 251 .cpp files
  (whitespace-insensitive), its `Include/GameLogic` in 95 headers, `GeneralsMD/.../Source/Common` 34 of 48, `Core/GameEngine/Source/Common`
  37 differ + 38 files GO moved/added into Core, every WWMath .cpp differs (34/34), `Core/Libraries/Source/Lib` (BaseDefines.h,
  BaseFunctions.h, trig.h, Trig.cpp ...) 25 files we do not have at all.
- In GameLogic alone the GO side has 296 `#if defined(GENONLINE)` blocks that we lack, 40+21 `RETAIL_COMPATIBLE_CRC` arms, and 222
  lines routed through `WWMath::` (115 transcendental call sites in 12.2 logic; ours: 8, plus 126 raw libm calls).
- GO rewrote its 60 Hz handling: e.g. `Weapon.cpp` -- ours still has the old `GENERALS_ONLINE_HIGH_FPS_SERVER` hacks
  (`delayToUse = 2*FRAME_MULTIPLIER` floor, GattlingBuilding `/= 1.5`); GO uses `ConvertDurationFromMsecsToFramesRoundedUp`,
  `GameLogicRandomFramesInBaseFrames(...)` (different RNG draws: random in base frames then scaled), `DivideFramesInBaseFrames`.
  `GameLogicRandomFramesInBaseFrames` exists in GO's `LogicRandomValue.h`, not in ours.
- `GameLogic.cpp` start-of-game code differs (GO 24-28/11 colour/team/12-slot rules, opening unit orders in 12.3, upstream
  Caball009/Stubbjax/bobtista fixes) -> frame-0 state (objects, partition/shroud, player list) can differ before any update.
- Fits every observation: fails at the very first checkpoint, on both maps, against both exe dates; no single word reconciles
  (thousands of words differ); 20002 and 20004 feed the same state (hash change irrelevant).
- Upstream GameMath reached GO by the merge `24652242c` "Merge TheSuperHackers main 998f337e67" (11/11/2026): `merge-base
  --is-ancestor f12cfbbe8` (the #2670 BaseDefines commit) is true for 12.2, 12.3 and HEAD, false for the July/May merges. So every
  GO client since ~2026.11 differs from the sim this port matched in Sept/Oct (Global_War2.rep, 1946/1946).

### H1a -- GameMath (fdlibm) on the PC. VERIFIED in source for 12.2 and 12.3; that the shipped exe has it is a strong GUESS.
- GO `Core/Libraries/Source/Lib/Include/Lib/BaseDefines.h`: `GENONLINE` -> `RETAIL_COMPATIBLE_CRC (0)`; `USE_DETERMINISTIC_MATH (1)`,
  undefined only if `!HAS_GAMEMATH || RETAIL_COMPATIBLE_CRC`. `HAS_GAMEMATH` = `__has_include(<gmath.h>)`.
- GO `CMakeLists.txt`: `if (IS_VS6_BUILD) add_library(gamemath INTERFACE) else() include(cmake/gamemath.cmake)`; their release preset
  is `win32-vcpkg-release` (MSVC 14.44, not VC6); `cmake/gamemath.cmake` FetchContent GameMath `59f7ccd494f7...` unconditionally.
  So the PC exe almost certainly has `USE_DETERMINISTIC_MATH` = 1 (unverified only because we cannot inspect the exe).
- Same GameMath SHA as our `cmake/gamemath.cmake` (good). Differences: we force `GM_ENABLE_INTRINSICS OFF`; GO leaves GameMath's
  default (not checked: GameMath is not on disk). Our wwmath.h's deterministic arms are fbraz's pre-merge version, not GO's
  (GO: `Pow(double)` -> `gm_powf`, `Inv_Sqrt_Legacy` -> `1/gm_sqrtf`, `*f` variants, `Div_Safe`, `Normalize_Angle`, `Ceilf`...).
- Therefore flipping `SAGE_USE_DETERMINISTIC_MATH=ON` alone would NOT reproduce GO: our 126 raw `sinf/cosf/sqrtf/...` logic calls
  bypass WWMath, and the GENONLINE logic blocks of H1 remain. It is a necessary part, not a sufficient one.

### H1b -- GO's 60 Hz base-frame rewrite (rounding, RNG draw ranges). VERIFIED difference (part of H1). Explains RNG/timing drift from frame 1 on.
### H1c -- start-of-game setup (colours, teams, slots, observers, opening orders). VERIFIED difference (part of H1); can make frame 0 differ.

### Ruled out / unlikely
- Checksum shape. VERIFIED: GO 12.2 `GameLogic::getCRC` = markers "MARKER:Objects", objects, seed (XFER_CRC only), partition,
  player list, AI; no revision tag appended (our log: OfficialLogicCRCRevision 0 words). `XferCRC.cpp` and `Xfer.cpp` differ only in
  our capture hook and the non-Windows UTF-16 path that GO also has. Your own recomputation already excluded the hash form.
- Tick rate. VERIFIED both 60 Hz: our log `[GX-BUILD] sim tick: 60 Hz`; GO `WWCommon.h` `WWSyncPerSecond = 60` under GENONLINE.
- INI data bytes. INI CRC equal (0x37971BE8) on both -- but the same bytes are parsed by different code (H1), so this proves nothing about the sim.
- Pairing. Live desync at frame 13 = frame-0 CRC (with `RETAIL_COMPATIBLE_CRC 0`, GO does send the frame-0 CRC: the frame-0 skip
  in `GameLogic::update` is under `#if RETAIL_COMPATIBLE_CRC` in 12.2), consistent with your replay pairing.
- 12.2 vs 12.3 (GUESS, irrelevant now): 12.2->12.3 changed 81 logic/math files (+1151 lines, e.g. `Weapon.cpp` GENONLINE hit-timing fix
  09/12, `GameLogic.cpp` opening unit orders, ScriptEngine). The two PC versions are different sims too; we fail both.
- CH/AO replay keys (GUESS low): new 12.3 setup options (camera height, Allow Observers, commit 7e454f1b5). Our parser rejects them;
  stripping them could change the observer slot. Only matters for the snowy replay; vendetta replays have no such keys and fail too.

## 2. Experiments, ordered

E1 (done, free). The source diff above. Nothing more can be learned cheaply without a build: there is no single switch, file
marker or intent that changes our sim into GO's. I checked for one; none exists. Running more replays on 20004 adds nothing.

E2 (decisive, needs a CI test build -> owner's word). "GO sim" Personal engine built from GO v2026.12.3's simulation + GameMath.
- Play `analysis_snowy_noCHAO.rep` (12.3 exe): `am start -n com.generalsx.flux.personal/com.generalsx.zerohour.GeneralsZHActivity
  --es gx_replay analysis_snowy_noCHAO.rep --ez gx_auto_quit true`, then `am force-stop com.generalsx.flux.personal`.
- Proof line in generals-stderr.log: `[GX-NET] replay crc for frame 0: ours=43AF50F8 recorded=43AF50F8`, then frame 100
  `ours=F5BC3D88`. Frame 0 equal = H1 proven for the initial state; frame 100 equal = math/timing too.
- Better: first teach the replay parser to accept (and store) `CH=`/`AO=` (GO 12.3 `GameInfo` parse code is in the tree) and use the
  original `match_1955366885376_player_107831.rep`, so the observer setting is genuine.
- The three vendetta replays are 12.1/12.2 recordings: expect them to fail on a 12.3 engine if 12.3's changes touch them. Optional
  second engine from `042e732f0c` to prove them; not needed for the tournament.
- Then a live PC room on 12.3 (the real target).
- If frame 0 matches but a later checkpoint fails: the lesson's loop (every-frame copy, word dump, diff the code the dump points to
  against /root/GO_Source at the tag). The port-only fixes listed in the lesson are the usual suspects.

E2a (cheaper, NOT recommended): GameMath + GO's math layer only (BaseDefines/BaseFunctions/trig/wwmath + the 115 WWMath call sites).
A pass would prove it, but a fail (expected, H1b/H1c remain) proves nothing. Skip.

E3 (optional oracle, GUESS feasibility): GameMath is meant to be bit-identical across architectures, so a native aarch64 Linux build
of genonline-client 12.3 (headless replay) on this phone's Linux would produce reference word streams to diff against ours word for
word. GO has a `unix` preset and the POSIX PRs, but a GeneralsMD game build on Linux was not checked. Only worth it if E2 stalls.

## 3. The change for the best candidate (diff-ready description; nothing applied)

It is a simulation rebase, not a flag. Recommended shape: Personal branch only, so Community builds and their replays keep the
legacy sim. Two ways to scope it:

A. Branch scope (simplest): on a new branch from `flux-work/v2.0-personal` (e.g. `claude/go-sim-123`, CI does not run on it), replace
   the sim with GO 12.3's. Community branches are untouched because they are different branches.
B. Runtime scope (if one APK must carry both): a third engine library, like `scripts/build/android/build-dual-hz.sh` already does for
   30/60 Hz (`libmain.so` / `libmain60.so`, chosen in `GeneralsZHActivity.getLibraries()`): build pass with `-DSAGE_GO_SIM=ON` ->
   `libmain_go.so`, chosen when the package is `com.generalsx.flux.personal` (or a launcher setting). The sim cannot be a runtime
   switch inside one library: class layouts, enums and inline math differ (same reason the Hz switch is two libraries).

Concretely (either scope):
1. CMake. `cmake/config-build.cmake`: new `option(SAGE_GO_SIM "Simulate exactly as GeneralsOnline client v2026.12.3" OFF)`.
   `cmake/gamemath.cmake` line 31: default `SAGE_USE_DETERMINISTIC_MATH` to `${SAGE_GO_SIM}`; under SAGE_GO_SIM do NOT force
   `GM_ENABLE_INTRINSICS OFF` (match GO's cmake, which leaves the default) -- verify GameMath's default first; keep the SHA 59f7ccd.
   Replace `add_compile_definitions(USE_DETERMINISTIC_MATH)` by letting GO's `Lib/BaseDefines.h` decide (it uses `#if`, ours `#if defined`).
   `CMakeLists.txt:99`: under SAGE_GO_SIM do not define `GENERALS_ONLINE_HIGH_FPS_SERVER`/`FRAME_MULTIPLIER` (GO's code uses
   `GENONLINE` + `LOGICFRAMES_PER_BASEFRAME`); keep `WWSyncPerSecond = 60` via GENONLINE as GO's `WWCommon.h` does.
   The Android build script `scripts/build/android/build-android-zh.sh` uses `cmake --preset android-vulkan`; add `-DSAGE_GO_SIM=ON`
   via the preset or `GX_EXTRA_CMAKE` (as build-dual-hz.sh does). CI must reach github.com for FetchContent of GameMath (it already
   fetches SDL3 etc.; unchecked for GameMath).
2. Sources, taken from `git -C /root/GO_Source -c gc.auto=0 archive 481526c51 ...`:
   `Core/Libraries/Source/Lib/**` (BaseDefines.h, BaseFunctions.h, trig.h, Trig.cpp, ...), `Core/Libraries/Source/WWVegas/WWMath/**`,
   `Core/GameEngine/{Include,Source}/Common/**` sim parts (GameCommon.h, LogicRandomValue.h, RandomValue.cpp, INI parsers that GO moved
   into Core, ThingTemplate, DamageFX ...), `GeneralsMD/Code/GameEngine/{Include,Source}/GameLogic/**`,
   `GeneralsMD/Code/GameEngine/Source/Common/**` sim parts. Leave GameClient/W3D/audio/our platform layer; take GO's only where a
   logic header forces it.
3. Re-apply only the Android-necessary port fixes the lesson lists, checking each against GO's code first (GO has its own POSIX fixes:
   UTF-16 xfer, etc.): MSVC-compatible `itoa` (CompatLib), NaN/out-of-range float->int conversions, 64-bit pointer casts, `-ffp-contract=off`
   (keep on all TUs), `sincosf` merging (keep `-fno-builtin-sincos` or equivalent; GameMath calls avoid libm anyway). Do NOT carry over
   the old `GENERALS_ONLINE_HIGH_FPS_SERVER` Weapon/Gattling hacks, `FunctionLexicon::gxKeyPortOnlyEntries` without re-checking the
   name-key numbering against GO 12.3, or the old double-and-narrow trig patches (GameMath replaces them).
4. Startup checks to log (they caught every numbering bug before): `Upgrade_AmericaAdvancedControlRods=<key> (PC client: <key>)` with the
   key recomputed from GO 12.3's tables, KindOf count, and a new `[GX-BUILD] sim: GO 2026.12.3, deterministic math on` line.
5. Annotate edits per AGENTS.md, diary entry, `[skip ci]` commits, push only to flux-work.

Size: the GameLogic part alone is ~4200 changed lines on GO's side vs ours. This is days of work plus device verification, not a patch.

## 4. Owner decisions and what is not verified

Decisions:
- Accept that the fix is a rebase of the Personal sim onto GO's client source (GPL-3.0, already used for the network/UI port), not a switch.
- Version pin: GO ships fast (12.0 -> 12.3 within a week; 81 logic files changed 12.2 -> 12.3) and each release is a different sim.
  The Personal build must match the exact version the tournament runs; ask the GO team/organisers which release will be frozen.
- Scope A (Personal branch replaces sim) or B (third engine library in the APK); B costs APK size and build time.
- One CI test build for E2 (needs the owner's word). GO asked in October that Android stay out of PC rooms; the Personal build is
  for private tests with them, but a tournament appearance may need their explicit OK (handoff section 7).

Not verified:
- That the shipped PC exe was built with GameMath (source says yes; exe not inspected).
- GameMath's intrinsics default, and that GameMath compiles in our Android toolchain under `-ffp-contract=off` (it has never been built here).
- That E2 reaches frame-0 equality; other port-only differences could remain (the lesson's history says they will, one at a time).
- Whether GO's server accepts a build whose sim matches but whose exe checksum is unchanged -- out of scope by the owner's rules; nothing
  in this plan touches what the client claims.

## 5. GO 12.3 sim port -- notes from the port itself (12/12/2026, lead engineer)

Gating. The port is gated by branch, not by a runtime flag: it lives only on v2.0-personal-work (the Personal branch).
Community branches are not touched. Within this tree, Zero Hour is built with GENONLINE and gets GO's switches exactly
(GameDefines.h is GO's file); the base game (Generals) is built without GENONLINE and keeps its earlier switches through
the `#if !defined(GENONLINE)` block in GameDefines.h. A runtime flag was not used because the sim switches are compile-time
in GO itself (RETAIL_COMPATIBLE_*, USE_DETERMINISTIC_MATH); a mixed binary cannot match either side.

Global build switches. RETAIL_COMPATIBLE_CRC=0 is now a global compile definition (root CMakeLists) so every library agrees
with GO's BaseDefines.h; GameMath (fdlibm) is ON by default (cmake/gamemath.cmake). Both apply to Generals as well.

Not resolved, written down instead of guessed:
- GameLogic.cpp, GameLogicDispatch.cpp, Recorder.*, GameState*, GlobalData.* stay ours. GO's annotated changes there were
  reviewed (bad-lobby team guard, live stats, frame-0 CRC rule only active with RCC=1, playback CRC split, colours already in).
  UNVERIFIED: unannotated GENONLINE-arm differences in GameLogic.cpp (359 normalized hunks base->GO) were not all read.
- Generals (base game) shares Core sim (AIPathfind, Pathfinder) and now RCC=0 + GameMath: older Flux Generals replays may desync.
- WorldBuilder / other Tools were not syntax-checked.
- GO 12.2 replays (vendetta) may stop matching; 12.3 is the target. Not a blocker.
- Infrastructure kept ours (not sim): AsciiString/UnicodeString (GO needs ICU utf8), XferLoad/XferSave, INI.h/INI.cpp
  (GO's PathUtil), MessageStream (camera pitch messages), StatsCollector, GenOnlineBotBridge, OSDisplay.h.
- Client-only GO changes left out: Drawable frame-ratio argument (StealthUpdate calls updateDrawable() as before),
  TerrainLogic water map name strip (no Lib/PathUtil.h here).
