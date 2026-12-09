# GeneralsOnline data (GO port, 1:1 PC UI)

GeneralsOnline's GenOnline/data (genonline-client main, v2026.12.1, GPL-3.0-or-later):
all screens (.wnd), ControlBar, in-game HUD layouts, UI images and UI-only INI packed into
`genonline_zerohour.big` by `scripts/build/android/package-android-zh.sh` (`GenOnline/tools/pack_genonline_data.py`).

Only the PC mouse cursor files are excluded so Android's cursor/touch behavior stays unchanged:
- `core/Art/Textures/GenOnline_CursorHand.tga`
- `core/Data/Cursors/GenOnline_CursorHand.ani`
- `core/Data/INI/MappedImages/TextureSize_512/ZZ_GenOnline_Cursor.INI`
- `core/Data/INI/Mouse/GenOnline_Cursor.ini`

