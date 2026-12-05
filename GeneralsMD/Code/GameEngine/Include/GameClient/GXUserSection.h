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

// GeneralsX @tweak Flux Build 05/12/2026 v1.5 header moved to the top right with the communicator button left of the badge (like GO 2026.11 rc.5)
/** Creates the header (communicator button + profile badge) as children of parent (the screen's parent window), right/top
 *  edge in 800x600 layout units (default: the top right corner). The panels open downwards. Call again on every screen
 *  entry; windows of an earlier screen are forgotten, not destroyed (they went with their layout). The header stays
 *  hidden while no one is logged in. layoutFile is the layout the header sits on (its centre-uniform transform, GXUiScale), nullptr = a full 800x600 shell layout. */
void GXUserSectionShow(GameWindow *parent, int rightUnits = 792, int topUnits = 6, const char *layoutFile = nullptr);

/** Presence the player can choose. TODO(realtime workstream): Flux's protocol has no presence status to send; this hook is
 *  where Away / Do not disturb / Invisible plug in. Today it does nothing and returns false (the panel shows Online only). */
enum GXPresenceChoice { GXPRESENCE_ONLINE, GXPRESENCE_AWAY, GXPRESENCE_DND, GXPRESENCE_INVISIBLE };
bool GXPresenceSetStatus(GXPresenceChoice choice);

/** Closes the panel, destroys the badge and frees its strings. Call in the screen's shutdown, before its layout is destroyed. */
void GXUserSectionHide();

/** True while the drop-down panel or the communicator is up (a screen can use it to ignore Escape/Back for that tap). */
bool GXUserSectionPanelOpen();

/** GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 Screen y just under the header while it is shown, -1 otherwise (the buddy notification moves below it). */
int GXUserSectionBottom();

/** Closes the drop-down panel only. */
void GXUserSectionClosePanel();
