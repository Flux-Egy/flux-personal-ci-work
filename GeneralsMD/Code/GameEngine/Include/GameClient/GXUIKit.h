// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 UI kit helpers for the GO-style user section: kit button, frame, click, scaling (from GeneralsOnline genonline-client v2026.11, GPL)
// A reduced port of GenOnlineUIKit: only what the user section draws. Layout is in 800x600 units, scaled per axis like GO.

#pragma once

#include "Lib/BaseType.h"
#include "GameClient/Color.h"

class GameFont;

/** 800x600 layout units to screen pixels (GO's winScaleRounded against the display size). */
Int GXUIScaleX(Int units);
Int GXUIScaleY(Int units);
/** GeneralsX @feature Flux Build 05/12/2026 v1.5 Where a layout unit lands on screen (the size functions above give lengths). The layout the overlay sits on, e.g. "Menus/WOLWelcomeMenu.wnd" (nullptr: a full 800x600 shell layout). */
Int GXUIPosX(Int units);
Int GXUIPosY(Int units);
void GXUISetLayout(const char *layoutFile);

/** A font of the layout size (points are scaled for the resolution like every other font). */
GameFont *GXUIFont(Int pointSize, Bool bold);

/** Text button art of the theme, lit under the mouse/finger. Plain GO-coloured fill when the theme art is missing. */
void GXUIDrawKitButton(Int left, Int top, Int width, Int height, Bool lit);

/** One pixel-ish frame line in the given colour around a rectangle. */
void GXUIDrawFrame(Color color, Int left, Int top, Int width, Int height);

/** White, or the GO hover green for the text of a lit control. */
Color GXUIKitTextColor(Bool lit);

/** The click sound of the layout push buttons. */
void GXUIPlayKitClick();

/** GO palette (fixed defaults of GOUIColors.ini). */
Color GXUIColorMuted();
Color GXUIColorLine();
Color GXUIColorPanelFill();
