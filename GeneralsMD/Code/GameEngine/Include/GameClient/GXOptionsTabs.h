// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 Tabbed Options menu: tab switching, texts, "About this setting" panel (from GeneralsOnline genonline-client v2026.11, GPL)
// Port of the "Options menu pages" part of GenOnlineOptionsMenu.cpp. The layout is Window/Menus/OptionsMenu.wnd, compiled from
// tools/ui/wnd_yaml/Window/Menus/OptionsMenu.yaml. Every lookup tolerates a missing window, so the calls do nothing on a retail
// OptionsMenu.wnd. The menu (OptionsMenu.cpp) calls these from its init, system callback, defaults and save code.

#pragma once

#include "Lib/BaseType.h"

class GameWindow;
class OptionPreferences;

/** End of OptionsMenuInit, after the menu set its own controls and locked the ones a running game cannot change: fills in
 *  the texts and tooltips, the drop-downs and sliders of the page controls from pref, shows the first tab. */
void GXOptionsTabsInit(OptionPreferences &pref);

/** The Defaults button: puts the default value into every control this file owns. */
void GXOptionsTabsDefaults();

/** Start of saveOptions: writes the values of the controls this file owns into pref (Options.ini keys the engine reads) and
 *  into the globals the menu does not set itself. saveOptions then applies the pref values as it always did. */
void GXOptionsTabsAccept(OptionPreferences &pref);

/** GBM_SELECTED: true when control is a tab button (handled, the page changed). Also shows the description of a check box and
 *  makes the detail level Custom when a graphics check box changed. */
Bool GXOptionsTabsButtonSelected(GameWindow *control);

/** GCM_SELECTED (after the menu's ignoreSelected check): shows the description; a detail level shows its values in the
 *  graphics controls. */
void GXOptionsTabsComboSelected(GameWindow *control);

/** GSM_SLIDER_TRACK (after the menu's ignoreSelected check): shows the description; a graphics slider makes the detail level Custom. */
void GXOptionsTabsSliderMoved(GameWindow *control);

/** GBM_MOUSE_ENTERING (hover with a mouse, the first touch on a finger) and GGM_FOCUS_CHANGE of a drop-down: shows the
 *  description of the control. */
void GXOptionsTabsDescribe(GameWindow *control);
