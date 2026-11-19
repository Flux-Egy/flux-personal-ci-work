---
name: flux-build-tooling
description: "How to build, repackage, inspect the phone and render HTML in this workspace (non-obvious bits)"
metadata:
  node_type: memory
  type: reference
  originSessionId: 74bebfd6-28da-479b-b52d-c661de73f8a6
  modified: 2026-11-05T15:16:53.066Z
---

- Full build: `GX_UPDATE_CHANNEL=test ./scripts/build/android/build-dual-hz.sh` (writes build/engines.stamp; ccache now ~99% hits). Launcher/asset-only change: `GX_UPDATE_CHANNEL=test ./scripts/build/android/repackage-launcher.sh` (~1 min, refuses if engine sources changed).
- Quick Java check: `cd android && ANDROID_HOME=/opt/android-sdk gradle -q :app:compileDebugJavaWithJavac` (PATH=/opt/gradle/bin).
- The app is debuggable: `adb shell run-as com.generalsx.flux.dev cat shared_prefs/generalszh_setup.xml` shows the launcher settings (enabled mods, language) read-only.
- Headless Chromium for HTML screenshots: /data/data/com.termux/files/usr/lib/chromium/chrome with env -i HOME=/root/.cache/gxchr PREFIX=/data/data/com.termux/files/usr LD_LIBRARY_PATH=$PREFIX/lib:$PREFIX/lib/chromium TMPDIR=/root/.cache/gxchr (short path needed), flags --headless=new --no-sandbox --disable-gpu --user-data-dir=... --window-size=850,393 (phone landscape in CSS px) --screenshot=...
- Off-device check of the unit hotkey model: compile UnitHotkeyModel/GameDataIndex/BigArchive/CsfTable with small stand-ins for android.util.Log and the two HotkeyPackInstaller helpers, run against the game folder read-only.

Related: [[flux-v139-status]]
