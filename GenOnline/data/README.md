# GeneralsOnline data (GO port, Flux Build 05/12/2026)

GeneralsOnline's GenOnline/data (genonline-client posix branch, v2026.11.0-rc.4-19-gc68d21200, GPL-3.0-or-later):
the screens (.wnd), UI images and UI-only INI its menus use. Packed into one archive by
scripts/build/android/package-android-zh.sh (GenOnline/tools/pack_genonline_data.py) and mounted by Zero Hour only.

Left out on purpose: GenOnline_LoadLogo (GO's logo; Flux carries no GO branding, the load screen falls back to the
retail one), the hand cursor (Android has no mouse cursor) and ZZ_GenOnline_Logo.INI (it redefines the retail
GeneralsLogo and would cover a mod's own logo).
