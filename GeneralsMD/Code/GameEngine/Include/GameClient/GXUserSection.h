// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 GO-style user section: name badge with a drop-down profile panel (from GeneralsOnline genonline-client v2026.11, GPL)
// Reduced port of GenOnlineUserSection: a badge with the local display name and a down arrow; a tap opens a panel with the
// avatar placeholder, the name, an "Online" status row (display only), RATING / MONTHLY / RANKED GAMES from the stats cache, and
// the buttons MY PERSONA, OPTIONS and SIGN OUT. A tap outside closes the panel. Not ported: status change, communicator, dock chat,
// tabs, name change, staff actions, realtime badges.
//
// Everything is driven from the draw/input callbacks of its own windows, so no per-frame update call is needed.

#pragma once

class GameWindow;

/** Creates the badge as a child of parent (the screen's parent window), right/bottom edge in 800x600 layout units
 *  (default: GO's spot at the bottom right of the content frame). A panel opens upwards from a badge in the lower half of
 *  the screen and downwards from one in the upper half. Call again on every screen entry; windows of an earlier screen are
 *  forgotten, not destroyed (they went with their layout). The badge stays hidden while no one is logged in. */
void GXUserSectionShow(GameWindow *parent, int rightUnits = 759, int bottomUnits = 592);

/** Closes the panel, destroys the badge and frees its strings. Call in the screen's shutdown, before its layout is destroyed. */
void GXUserSectionHide();

/** True while the drop-down panel is up (a screen can use it to ignore Escape/Back for that tap). */
bool GXUserSectionPanelOpen();

/** Closes the panel only. */
void GXUserSectionClosePanel();
