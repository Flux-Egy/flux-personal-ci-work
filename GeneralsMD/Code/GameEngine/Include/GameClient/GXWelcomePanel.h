// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 GO-style welcome dashboard (from GeneralsOnline genonline-client v2026.11, GPL)
// A draw-only top-level window over the content frame of the welcome screen (left of the right-hand button column): "Welcome
// back, <name>", a stats strip, the player card, "Today by army" and the message of the day. It takes no input, so the layout's
// real buttons stay tappable. Only values this client really has are shown.

#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"

/** Creates the dashboard. Call from the welcome screen's Init. Safe to call again (replaces the old window). */
void GXWelcomePanelShow();

/** Destroys it. Call from Shutdown; also safe when Show never ran or failed half way. */
void GXWelcomePanelHide();

/** Players online (service count) and the text appended to the "player(s) online" MOTD line (Flux players), from the screen. */
void GXWelcomePanelSetPlayers(Int playersOnline, const UnicodeString &motdSuffix);
/** GeneralsX @feature Flux Build 05/12/2026 v1.5 Open lobbies this client can see (the list WOLWelcomeMenu fetches). */
void GXWelcomePanelSetLobbies(Int lobbies);
