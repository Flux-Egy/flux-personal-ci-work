# Flux Build (personal fork of GeneralsX) -- working notes for Claude

AGENTS.md is loaded every session and is the source of truth for architecture, build commands, code
conventions and the lessons index. Do not restate it here; this file holds only what AGENTS.md does not:
the owner's standing rules for this fork, the verify loop, and the invariants of recent work.
History is in docs/DEV_BLOG/2026-11-DIARY.md (one entry per test build) -- read the latest entry, not all.

## Standing rules (owner)
- Branch `v1.3.8-personal`. **Never push** (origin is MYSOREZ's repo). Commit locally, with the
  attribution trailer the session gives. Local builds only, never CI.
- **Phone storage is read-only** for game data: /sdcard, /storage/emulated/0, /data/media/0,
  /storage/self/primary. Outputs go to build/ or the scratchpad. A PreToolUse hook enforces it.
- **Ask before every** `scripts/qa/adb-test.sh install <apk>` (install only, opens nothing). Never open
  screens on the phone while the owner uses another app.
- **TouchInput.cpp stays untouched** (hook asks). Gesture timing lives in SDL3GameEngine.cpp; keep the
  160 ms Force Select and Screen Glide behaviour.
- Do not break the VFS mod loader or the GeneralsOnline integration. **Cross-play with PC stays OFF**
  (do not weaken GXSignedSettings or build around gx_pc_compat.txt).
- Launcher strings: every change in all 13 locales (values, ar, b+isv, de, es, fa, fr, ko, pl, pt-rBR,
  ru, uk, zh), texts changed together with the feature. Engine texts: GameText.cpp built-ins plus the
  12 language packs (languages/*/generalszh.str and generals.str).
- Annotate `// GeneralsX @keyword Flux Build DD/MM/YYYY ...`. Preserve each file's line endings (CRLF
  files exist; check with `file`).
- Before each build: diary entry, then the `engine-reviewer` / `launcher-reviewer` agents on the diff.
  They have found real bugs in every round -- act on CONFIRMED findings, re-review substantial rewrites.

## Build and verify loop
- Full: `GX_UPDATE_CHANNEL=test ./scripts/build/android/build-dual-hz.sh > logs/build-<tag>.log 2>&1`
  (four engines: libmain/libmain60 ZH, libgenerals/libgenerals60). Check `grep -c " error:"`, then that
  `build/engines.stamp` fingerprint equals `./scripts/build/android/engine-fingerprint.sh` (content-based).
  Never edit sources while it runs. Launcher-only change: `scripts/build/android/repackage-launcher.sh`.
- Version: android/app/build.gradle (`1.3.9-testN`, versionCode 12129+N). Tester APKs go to
  apk/testers/ with a README row and are never deleted. Report the APK path and SHA-256 first.
- Java: `cd android && ANDROID_HOME=/opt/android-sdk PATH=/opt/gradle/bin:$PATH gradle -q :app:compileDebugJavaWithJavac`.
- C++: `clangd --check=<file>`, count `^E\[` lines that are not `tweak:`. gles_pipeline.cpp always shows
  21 (baseline) -- the build is the real check there.
- Pure logic (parsers, rules) can be tested on the host: extract the static functions with awk into a
  small g++ harness and run them against the owner's files read-only (done for the CommandButton rule).
- Device logs (owner copies them): /sdcard/Download/generals-stderr.log, generals-network.log, crash.log.
  The app is debuggable: `adb shell run-as com.generalsx.flux.dev cat shared_prefs/generalszh_setup.xml`.

## Invariants of recent work (do not regress)
- **Data-mod rule** (ArchiveFileSystem.cpp gxArchiveIsDataMod; launcher BigArchive.isDataModArchive --
  keep the two identical). A data mod keeps the GeneralsOnline community patch out, which changes the INI
  checksum and blocks online joins. '!' and Mods-screen archives: client-only INI must hold only their own
  block type; CommandButton INI must equal the patch's (every button, no extras, 8 logic fields), read
  strictly like INI.cpp and **fail-closed** on anything not understood. Four review rounds each found a
  bypass -- never loosen it to "make a pack pass". Rule files count in single-file and split-dir form.
- **Render thread** (d3d8gles, gxrt): `sync` waits for the whole queue; avoid new syncs on hot paths.
  Name pools refill asynchronously; the next index stream is mapped ahead (gxrt::mapBufferAsync).
- **Performance Guard** (GXPerfGuard.cpp): warn <=50 fps, kick after 30 s <=45 fps in multiplayer,
  thresholds scale with a frame limit under 60, lobby limit at 3 violations, forgiven after 3 clean
  matches (2+ humans, no sandbox, 3+ min). Client-side only; must never touch game logic or the CRC.
- Archives named without .big (`!...ZH`, `*.zh`) are mounted natively (BIGF only) -- never rename them.
- **Android lifecycle** (SDL3GameEngine.cpp): window focus loss (an overlay) must NOT pause the engine --
  only the background events do, with no transition frame (the GL context is gone by then). Pausing on
  overlays stopped the network and got players kicked. The 20 s freeze gate ignores pause time
  (GXLifecycle.h serial) and runs in multiplayer only. `[GX-DISC]` logs every disconnect decision.
- **Touch hints**: the mouse-over card is the cursor tooltip; on touch it is drawn at the finger via
  Mouse's touch tooltip anchor (gxShowTouchHint / gxClearTouchHint) -- SDL3Mouse draws it only then.
  Info mode (the "i" button, GXSetUnitInfoMode) replaces a battlefield tap with that hint.
- **In-game overlays** (InGameHud.java, PerfHudView.java): small views over the SDL surface,
  elevation 1001; every native call guarded (an OTA engine can be older than the launcher).
  GXDeviceStats.h: fps and thermal from a reader thread, never sysfs on the engine thread.
- **Launcher UI** is built in code through UiKit (no XML layouts): style changes go there. Arabic is
  Egyptian colloquial with game terms in English (values-ar); the legal notice stays formal.
- **World Builder** (PLAN-032, branch v1.4.1-community, worktree ../GeneralsZH-WB): EA's WorldBuilder
  .cpp files compiled UNCHANGED against stand-ins in GeneralsMD/Code/Tools/FluxWB/compat (searched before
  EA's include/); port a body only for MFC classes (doc, view, dialogs), line by line, marking
  differences `Flux:`. Maps are written by EA's code only. WorldBuilderActivity runs in `:wb` (SDL3 +
  libfluxwb, never libmain). Run `fluxwb_roundtrip` (read-only on the game folder, output to the
  scratchpad) after any FluxWB change: 0 unstable, 0 failed. The HTML map editor (MapEditorActivity,
  assets/mapeditor) is removed from 1.4.1 on; it remains on the 1.4.0 branches.

## Log markers worth grepping
`[gxbig]` mounts and data-mod verdicts, `[GX-PERF]` per 5 s in a match, `[d3d8gles] perf-sync sites`,
`perf-other draws`, `perf-ui`, `perf-upload`, `[glyphpool]`, `[texchurn]`, `[GX-PERFGUARD]`,
`[GX-MAP-LAN]` (LAN custom maps, still waiting for a client log), `[GX-CRC]`.
