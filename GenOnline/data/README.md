# GeneralsOnline data (GO port, Flux Build 05/12/2026)

GeneralsOnline's GenOnline/data (genonline-client posix branch, v2026.11.0-rc.4-19-gc68d21200, GPL-3.0-or-later):
the screens (.wnd), UI images and UI-only INI its menus use. Packed into one archive by
scripts/build/android/package-android-zh.sh (GenOnline/tools/pack_genonline_data.py) and mounted by Zero Hour only.

Left out on purpose: GenOnline_LoadLogo (GO's logo; Flux carries no GO branding, the load screen falls back to the
retail one), the hand cursor (Android has no mouse cursor) and ZZ_GenOnline_Logo.INI (it redefines the retail
GeneralsLogo and would cover a mod's own logo).

Also left out (Flux Build 06/12/2026, owner test of 12313: the in-game bar came out broken with ControlBar Pro in the
game folder): GO's copies of the retail in-game screens ControlBar, ControlBarPopupDescription, GeneralsExpPoints,
GenPowersShortcutBar{China,GLA,US}, IMECandidateWindow, IMEStatusWindow, InGameChat, InGamePopupMessage, MOTD and
ReplayControl. Compared with the retail WindowZH.big ones they change only highlight colours or move a window by one
pixel, and the pack is mounted over every archive -- so they replaced a HUD mod's layout while its pictures and
ControlBarScheme.ini stayed. Without them the retail or the player's mod screens are used. Diplomacy.wnd stays: GO
rebuilt it for its match report.
