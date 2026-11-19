---
name: flux-v142-status
description: "v1.4.4-community golden master 12181 (10/11/2026, 9564c480, APK SHA 88dd3a8c..., launcher-only on the 12180 engines): 720p default (DeviceAutoConfig + fallback; upgraders keep Native), app label @string/app_name = "Flux Generals" (was literal "Flux Build Dev").
v1.4.4-community (10/11/2026, 12180, 30688f35, APK SHA 6d1570e8..., round trip 0 failed): flat-plane touch pan + level camera while a finger is down (12179 noteUserPan), GroupPanel.wnd no longer deleted with the touch overlay, stars tap (input-target push button on finger-down; distances scale with game height), ControlBar Pro no longer bundled (HudBundle = cleanup only), "The Dr." in testers. Awaiting device test.
v1.4.3 follow-ups (10/11/2026): 12177 (42df198a) mods safe-start popup removed (owner), "Fit control bar to screen" (GXUiScale composeFit, default on); 12178 (95eee38b, APK SHA 218d58b7..., round trip 0 failed) adaptive unit shadow budget (W3DVolumetricShadow.cpp, Graphics switch, ZH only) after a big-battle log showed stencil shadows 33-43 ms/frame. Awaiting device test of both. Contra AI defeat = DataScripts switch was off (loose retail Data/Scripts shadows mod scripts); engine-side priority was proposed but owner didn't need it.
v1.4.3-community released 10/11/2026 (12176, 1fcbce45); rounds 6-16 history; What's new sheet still at 1.4.1"
metadata:
  node_type: memory
  type: project
  originSessionId: 74bebfd6-28da-479b-b52d-c661de73f8a6
  modified: 2026-11-07T18:24:46.279Z
---

Latest (11/11/2026, branch v1.4.1-community, all awaiting device test): 12183 frame limiter; 12184 mouse edge scroll; 12185 one-shot toggles/loading-screen keys/tabs default; 12186 (6e474f4e+23acfac2) Ctrl+number fixed (modifier released 150 ms after the key: Keyboard::updateKeys stamps end-of-frame modifiers), fixed "i"/"G" always on (G = clear group, also via GroupPanel), Ctrl/Shift/Alt are editor keys; 12187 (7a6e83c1, APK SHA 162c922e...) [Android] lobby tag back, GXPerfGuard never kicks / no lobby limit. Personal branch got only the PerfGuard edit (ddae3f50); its spoof 7ab7d858 is an intentional deferred feature -- never revert or tag there. Owner stops the 166-map round trip themselves sometimes; don't auto-restart it.
git: partial clone (blob:none); 2 missing trees were lazily fetched 11/11; fsck with GIT_NO_LAZY_FETCH=1 now clean. Use GIT_NO_LAZY_FETCH=1 for read-only checks.

v1.4.3-community released 10/11/2026 (commit 1fcbce45, versionCode 12176, APK SHA f939b0b8..., round trip 166 maps 0 failed).
Rounds 6-16 since 1.4.2 r5 (branch v1.4.1-community, worktree ../GeneralsZH-WB):
- Lag on ContraX/Borderlands: DrawEntireTerrain + per-frame setTerrainDrawSize rebuilt the whole map every frame (setTerrainDrawSize now compares to createDrawArea's size). Upstream ce4af283 (tread dust) reverted on both branches.
- Mouse: [GX-INPUT], Alternate mouse while a real mouse is the pointer, right double-click treated as a press (Selection/LookAtXlat), hover card for mouse, BACK from mouse dropped.
- DataScripts: game file lock (gx_game_running.lock) + 60 s starting grace; Play brings a running game back.
- Touch: long hold with orderable units = order; padding treats decorations as gaps (1/30 height); TouchInput.cpp edited ONCE with owner permission (GET_REPAIRED/GET_HEALED/DOCK allow-list).
- Launcher: 6 tabs (Home, Maps & Mods, Graphics, Controls & Touch, Settings, Help), UI motion, Egyptian slang switch (values-ar-rEG), offline money boost (LAN host ok, GO closed), momentum slider default 150%.
- HUD: ControlBar Pro bundled from references/hud (git-ignored) via stageHudAssets + check-hud-bundle.sh gate; HudBundle.java; Leikeze NOT bundled (owner: players import their own); authors gave permission.
- Not done: WhatsNew.RELEASE_LINE still 1.4.1 (no What's new sheet for 1.4.3 -- offered). ROTR 1.87 tester crash = incomplete mod install (no !Rotr_INI.big); engine safety net dropped by owner.
- Personal branch v1.4.2-personal has the ce4af283 revert (fd97cfa2) only; still carries the spoof commit, not built.


Round 5 (09/11/2026, commit 6db49c9a, versionCode 12164, APK SHA f2de2b86...):
- Community logs showed "Snapdragon slow" was build + map, not GPU vendor. The cause was terrain dynamic-light relighting of the whole draw area: 9-38 MB/frame of uploads.
  - Fix: relight only tiles in view, rebuild skipped tiles when they enter the view, skip drawing tiles out of view. New log `[GX-TERRAIN-LIGHT]`.
- OpenCode (another agent) committed a broken "1.3.5 revert" (a9d30ce6, f9bbb3ef).
  - It also carried the personal-spoofed launcher into community, and stashed my uncommitted work (stash@{0}).
  - All of it is undone. Mod Manager v2 (5a733372) is kept.
  - OpenCode also rewrote the Arabic strings into formal Arabic (owner decision pending) and committed APKs into git.
- Other round-5 fixes:
  - DataScripts NPE;
  - scripted camera on logic time;
  - touch padding;
  - Performance Guard GO-only (the LAN "crash" was its kick);
  - 30/45 fps on the 30 Hz engine;
  - GSR decided by the engine (the launcher's EGL probe had failed on Adreno);
  - probe screenshots at 1280x720 / JPEG 95.
- ROTR control bar cut-off: not fixed; needs a screenshot. ROTR's scheme is 1920x1080, stretched 1.25x.
- The personal branch still has 7ab7d858 (spoof). The owner said to ignore it until the official GO client ID arrives.
- The round-trip harness now lives in GeneralsZH-WB/build/roundtrip (the old scratchpad is gone).


v1.4.2-community lives in worktree ../GeneralsZH-WB, branch v1.4.1-community. APK: apk/GeneralsXZH-android-v1.4.2-community.apk (also copied to /sdcard/Download with cat).

Round 4 (commit 519b589d, versionCode 12162, APK SHA 13b753fa...):
- Online "Mismatch" was NOT a desync.
  - The peer's CRC equalled ours without the 9-word OfficialLogicCRCRevision tail.
  - Since v1.4.0 the tag defaulted ON, because the data-pack choice was gated behind pc_crossplay.
  - The owner ordered the tag removed entirely. It is now 0 always, never included while TheNetwork exists, and only replay playback may adopt it.
  - 1.4.0 to 1.4.2r3 phones now mismatch with this build; testers must update together.
- MSAA removed completely (engine, in-game option locked to Off, launcher, strings). The depth/stencil invalidate is kept.
- Adaptive GSR (stretchVirtualBackbuffer): 1:1 nearest copy, below 1 bilinear, both axes up to 2x GSR, beyond that bilinear. Log `[GX-GSR]`; the launcher shows the method on the Next game line (hidden on Vulkan).
- Replay check (1st win.rep) runs only on the device, through ReplayCheckActivity. The owner must run it; there is no host harness.

Round 3 (d8659076, 12161):
- Render rate via TheSuperHackers' Logic Time Scale; the owner confirmed it smoother and the custom rate working.
- Terrain cap, tree culling and shader pre-warm; per-button touch-editor sliders; editor background parked.

Owner's HOLY GRAIL rule: lockstep, CRC, network tick and logic timing must stay untouched.

Awaiting the owner's device test: an online match vs a non-1.4 Android player (no DESYNC), the replay check, GSR at 720p.

**Why:** the next session needs to know what is still unverified on the device.
**How to apply:** start from the owner's device feedback. See [[flux-v141-status]] and [[flux-owner-rules]].

Personal build (08/11/2026, branch v1.4.2-personal, commit 45b4cffa, in worktree ../GeneralsZH-WB; the worktree was switched back to v1.4.1-community afterwards):
- Package com.generalsx.flux.personal, "C&C GZH-Flux Personal", 1.4.2-personal / 12163. APK apk/GeneralsXZH-android-v1.4.2-personal.apk, SHA 1e7d9fa3...
- It is community 519b589d plus identity changes only; engine OTA updates are skipped outside the community package.
- The owner asked for the PC spoof back for cross-play. I declined: the GeneralsOnline devs requested it off.
  - The owner then agreed to no spoof. They also asked for TODO hooks to re-enable it later; I declined those as well. The gate stays where it was (GlobalData.cpp).
  - pc_crossplay stays off.

12188 (12/11/2026, 9a9aa795, APK SHA 882f99ce..., /sdcard/Download/GeneralsXZH-android-v1.4.4-12188-Test.apk): LAN official-map "You do not have the map" fixed (separator: archive keys use '\', real path uses '/'; MapCache::findMapByPath in GameInfo setMapCRC/setMapSize only -- owner-approved Holy Grail touch); launcher Shadows switch GXShadows (ZH only; base game ignores it); .nomedia in /sdcard/Generals on game start. Round trip tool is NOT rebuilt by build-dual-hz: run `ninja fluxwb_roundtrip` in build/android-vulkan first. Awaiting device test.

12189 DEBUG (13/11/2026, 5758d974+6cf07286, APK SHA bb3d0adf..., /sdcard/Download/GeneralsXZH-android-v1.4.4-12189-DEBUG.apk): 12188 still failed ("You do not have the map Killing Fields (2)") -> CRC mismatch: official map CRCs come from Maps\MapCache.ini in the archives, not computed. Fallback: official map whose file CRC == host CRC is accepted and its cache record rebuilt from the file, coordinates rounded like the INI (%2.2f + INI::scanReal; random start positions are lockstep). Full [GX-MAP-LAN] logging. Waiting for host+client logs (launcher "Collect logs" on, View Logs > Share; file Android/data/com.generalsx.flux.community/files/generals-stderr.log).

12190 (13/11/2026, d7a337bb, APK SHA b6846a2e..., /sdcard/Download/GeneralsXZH-android-v1.4.4-12190-Test.apk): 12189 test showed LAN official-map joins work (12188 path fix sufficed; fallback unused). Client lobby showed "?" preview: positionStartSpots/updateMapStartSpots (SkirmishGameOptionsMenu.cpp) and GameInfoWindow used exact TheMapCache->find -> now findMapByPath. Both phones to update to 12190 for the next test.

v1.4.5-community 12191 (13/11/2026, db9dbd16, APK SHA 4128bc10..., /sdcard/Download/GeneralsXZH-android-v1.4.5-12191-Test.apk): online lobbies with another exe CRC listed (not hidden) and refused with a reason ([Android] tag -> other Flux version/mod scripts, else PC); GXIniManifest writes [GX-INI] per-file CRC list once per session (LAN/online lobby entry, refused join) for players to diff. Android exe CRC = version + SkirmishScripts.scb + MultiplayerScripts.scb. INI CRC is one rolling hash; GO only publishes totals. ZH LAN never checks CRC at join.

12192 (13/11/2026, 73a0ee1a, APK SHA 8638580a..., /sdcard/Download/GeneralsXZH-android-v1.4.5-12192-Test.apk): chat + gear are InGameHud fixed buttons (HudButtons CHAT/GEAR; gear only with panel on), launcher low-end switches GXParticles/GXLowEffects/GXLowTracks/GXPotato (GXLowEnd.h, drawing only, gxScaleOnce never compounds), Maps & Mods "import maps from a folder" (SAF tree). MSAA: built in v1.4.2, disabled on Android since round 4 (dx8wrapper.cpp) -- feasible behind a switch after a device test round.

12193 MSAA test (13/11/2026, 540df246, APK SHA 0e03b7bf..., /sdcard/Download/GeneralsXZH-android-v1.4.5-12193-MSAA-Test.apk): MSAA back on system GLES only (ANGLE/Vulkan off), max 8x; translator writes gx_msaa_caps.txt (filesDir) for the launcher's segmented Off/2x/4x/8x; in-game Options (ZH + Generals) locked, no write-back; red warning. Owner says v1.4.2 failures were on ANGLE. Watch for heat-related jitter (adaptive cap not restored).

12194 RC (13/11/2026, 0606de2b, APK SHA 8e527cef..., /sdcard/Download/GeneralsXZH-android-v1.4.5-12194-ReleaseCandidate.apk): launcher-only UX polish -- map import job (background, progress, Cancel, summary), first-run "Set up your game" card, graphics presets (Performance/Balanced/Quality/Custom derived from Options.ini keys; strings setup_gfx_preset_*, old setup_preset_* unused) with folded Advanced graphics, fixed buttons fade when idle (gx_hud_fade / gx_hud_fade_opacity). Auto-config now also sets the preset (fresh low-end installs start in Potato).

12195 FINAL v1.4.5 (13/11/2026, c7f01a9b, APK SHA 03921e99..., /sdcard/Download/GeneralsXZH-android-v1.4.5-12195-Final.apk; engine fingerprint ee1d8477 = 12193/12194): owner's preset mapping (Performance Potato+30 FPS, Balanced 45 FPS via presetRenderToken -- render-rate chips rewrite tokens they don't offer!, Quality MSAA up to 4x), grey FPS hints (estimates), OnboardingActivity tour on fresh installs (ViewPager2, LocaleHelper.wrap, safe insets), What's new RELEASE_LINE 1.4.5.

12196 FINAL v1.4.5 (13/11/2026, 9414d0f7, APK SHA be5db6a3..., /sdcard/Download/GeneralsXZH-android-v1.4.5-12196-Final.apk): supersedes 12195. Owner rule: graphics presets NEVER change the render rate / frame limit (player sets it alone); only a grey tip under Render rate recommends 30 FPS for Performance.

12197 FINAL (13/11/2026, 38cec221): Controls switches to hide i / G / Chat (HudButtons.isEnabled, gx_hud_show_*); supersedes 12196.

PERSONAL 1.4.5 (13/11/2026): branch v1.4.5-personal (Crossplay worktree) = community f2dd14eb + f3dce0e9 (app id) + dc455967 (spoof from 7ab7d858) + 54db7a01 (no [Android] tag, neutral exe-mismatch message); 12198, com.generalsx.flux.personal "Flux Generals Personal". v1.4.2-personal untouched. The Crossplay worktree now has its own build/ (first configured 13/11); references/hud created empty. Community cleanup f2dd14eb committed; public snapshot must be rebuilt from it before the held v1.4.5 push.

12199 (14/11/2026, 7d40e9f7): My maps multi-select + bulk delete. Owner: test 12199 first, then rebuild the public snapshot from this final commit and push v1.4.5 (push still held).
