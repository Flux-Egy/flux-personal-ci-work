// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 Tabbed Options menu: tab switching, texts, "About this setting" panel (from GeneralsOnline genonline-client v2026.11, GPL)
//
// Port of the "Options menu pages" part of GenOnlineOptionsMenu.cpp (GeneralsOnline genonline-client v2026.11, GPL): the tab
// switching, the texts the layout leaves empty, the drop-down lists of numbers and the graphics preset logic. Not ported: the
// network page, the chat filter, friend notifications, display mode, aspect ratio, frame rate limit, JPEG quality, camera speed
// sliders and adaptive quality (all of them GeneralsOnline services or settings this engine has no key for).
// New here: the "About this setting" panel. GeneralsOnline shows the text as a tooltip on hover; a phone has no hover, so the
// panel shows the description of the control that was pointed at, touched or changed last.
//
// Every control is looked up by its window name and every lookup tolerates a missing window, because OptionsMenu.wnd may be the
// retail layout, which has none of the tabs.
//
// Text keys (all through FETCH_OR_SUBSTITUTE with the English text as the fallback, so no string file needs them; GeneralsOnline's
// scheme): GUI:GenOnline<window> for the text of a label, tab or section title, GUI:GenOnline<window>Tooltip for the description of
// a control, and these shared ones:
//   GUI:GenOnlineAboutTitle, GUI:GenOnlineAboutDefault, GUI:GenOnlineOff, GUI:GenOnlineAutomatic,
//   GUI:GenOnlineAppliesNextMatch

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/AudioSettings.h"
#include "Common/GameAudio.h"
#include "Common/GameLOD.h"
#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/OptionPreferences.h"

#include "GameClient/Color.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetSlider.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GXOptionsTabs.h"
#include "GameClient/InGameUI.h"
#include "GameClient/LookAtXlat.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{

// ------------------------------------------------------------------------------------------------
// Controls
// ------------------------------------------------------------------------------------------------

// GeneralsX @tweak Flux Build 05/12/2026 v1.5 12225 the PC client's eight tabs (its order): Network holds the LAN address
const char *const kTabs[] = { "Gameplay", "Controls", "Display", "Graphics", "Audio", "Interface", "Alerts", "Network" };
const Int kTabCount = static_cast<Int>(sizeof(kTabs) / sizeof(kTabs[0]));

NameKeyType controlKey(const std::string &name)
{
	return TheNameKeyGenerator->nameToKey(("OptionsMenu.wnd:" + name).c_str());
}

GameWindow *control(const std::string &name)
{
	return TheWindowManager->winGetWindowFromId(nullptr, controlKey(name));
}

Bool isControl(GameWindow *window, const std::string &name)
{
	return window != nullptr && window->winGetWindowId() == controlKey(name);
}

// Setting a control from code sends the same message as a click, so the changes made by this file are not taken for a player choice.
Bool s_updating = FALSE;

struct UpdateScope
{
	UpdateScope() : previous(s_updating) { s_updating = TRUE; }
	~UpdateScope() { s_updating = previous; }
	Bool previous;
};

void setChecked(const std::string &name, Bool checked)
{
	if (GameWindow *check = control(name))
		GadgetCheckBoxSetChecked(check, checked);
}

Bool isChecked(const std::string &name, Bool fallback)
{
	GameWindow *check = control(name);
	return check != nullptr ? GadgetCheckBoxIsChecked(check) : fallback;
}

// ------------------------------------------------------------------------------------------------
// Texts: the text of every control the layout leaves empty and the description of the controls
// ------------------------------------------------------------------------------------------------

struct OptionText
{
	const char *window;			// the window whose text is set, fetched as GUI:GenOnline<window>; nullptr text leaves it alone
	const wchar_t *text;
	const char *tooltipTarget;	// the control that gets the description, fetched as GUI:GenOnline<window>Tooltip
	const wchar_t *tooltip;
};

const OptionText kTexts[] =
{
	{ "ButtonTabGameplay", L"GAMEPLAY", nullptr, nullptr },
	{ "ButtonTabControls", L"CONTROLS", nullptr, nullptr },
	{ "ButtonTabDisplay", L"DISPLAY", nullptr, nullptr },
	{ "ButtonTabGraphics", L"GRAPHICS", nullptr, nullptr },
	{ "ButtonTabAudio", L"AUDIO", nullptr, nullptr },
	{ "ButtonTabInterface", L"INTERFACE", nullptr, nullptr },
	{ "ButtonTabAlerts", L"ALERTS", nullptr, nullptr },
	{ "ButtonTabNetwork", L"NETWORK", nullptr, nullptr },

	{ "SectionGameplay1", L"Commands", nullptr, nullptr },
	{ "SectionGameplay2", L"Observing", nullptr, nullptr },
	{ "SectionGameplay3", L"Replays", nullptr, nullptr },
	// GeneralsX @tweak Flux Build 05/12/2026 v1.5 12225 the PC client's section names
	{ "SectionControls1", L"Camera", nullptr, nullptr },
	{ "SectionControls2", L"Mouse scrolling", nullptr, nullptr },
	{ "SectionDisplay1", L"Screen", nullptr, nullptr },
	{ "SectionGraphics1", L"Quality", nullptr, nullptr },
	{ "SectionGraphics2", L"Lighting and shadows", nullptr, nullptr },
	{ "SectionGraphics4", L"Detail", nullptr, nullptr },
	{ "SectionAudio1", L"Volume", nullptr, nullptr },
	{ "SectionInterface1", L"Menus", nullptr, nullptr },
	{ "SectionInterface2", L"Chat", nullptr, nullptr },
	{ "SectionInterface4", L"In game readouts", nullptr, nullptr },
	{ "SectionAlerts1", L"Observer notifications", nullptr, nullptr },
	{ "SectionNetwork1", L"LAN", nullptr, nullptr },
	{ "AboutTitle", L"About this setting", nullptr, nullptr },

	// Gameplay
	{ "CheckPlayerObserverLabel", L"Player observer", "CheckPlayerObserver", L"Lets a player switch to observing the other players during a game." },
	{ "CheckMoneyPerMinuteLabel", L"Money per minute", "CheckMoneyPerMinute", L"Shows the income per minute next to the money." },
	{ "CheckArchiveReplaysLabel", L"Archive replays", "CheckArchiveReplays", L"Moves the replays of earlier sessions into an archive folder." },
	{ "CheckBoxSaveCamera", nullptr, "CheckBoxSaveCamera", L"Saves the camera movements in the replays you record." },
	{ "CheckBoxUseCamera", nullptr, "CheckBoxUseCamera", L"Plays a replay with the camera of the player who recorded it, when the replay has one." },
	{ "StaticTextLANIpAddresses", L"LAN IP", "ComboBoxIP", L"The network address of this device that LAN games use. It cannot be changed during a game." },

	// Controls
	{ "CheckRightMouseScrollLabel", L"Right mouse scrolling", "CheckRightMouseScroll", L"Scrolls the view with the right mouse button when the alternate mouse mode is on." },
	{ "CheckBoxDrawAnchor", nullptr, "CheckBoxDrawAnchor", L"Draws a marker where scrolling with the right mouse button started." },
	{ "CheckBoxMoveAnchor", nullptr, "CheckBoxMoveAnchor", L"Moves the scroll marker while you scroll with the right mouse button." },
	{ "CheckEdgeScrollFullscreenLabel", L"Edge scrolling, fullscreen", "CheckEdgeScrollFullscreen", L"Scrolls the view when the cursor touches the screen edge." },
	{ "CheckEdgeScrollWindowedLabel", L"Edge scrolling, windowed", "CheckEdgeScrollWindowed", L"Scrolls the view when the cursor touches the window edge." },

	// Display and graphics
	{ "ComboBoxResolution", nullptr, "ComboBoxResolution", L"The screen resolution. It changes when you accept the options and asks you to keep it. It cannot be changed during a game." },
	{ "ComboBoxDetail", nullptr, "ComboBoxDetail", L"The overall graphics level. Changing any graphics setting below makes it Custom. It cannot be changed during a game." },

	// Audio
	{ "SliderMusicVolume", nullptr, "SliderMusicVolume", L"The volume of the music." },
	{ "SliderSFXVolume", nullptr, "SliderSFXVolume", L"The volume of sound effects such as weapons and explosions." },
	{ "SliderVoiceVolume", nullptr, "SliderVoiceVolume", L"The volume of unit speech and announcements." },
	{ "SliderMoneyVolumeLabel", L"Money volume", "SliderMoneyVolume", L"The volume of the sound that plays while money is spent or earned." },

	// Interface
	{ "ComboBoxTextScaleLabel", L"Text scale", "ComboBoxTextScale", L"Scales the text of the menus. Automatic follows the screen resolution. Menus that are opened later use the new scale." },
	{ "SliderTransitionSpeedLabel", L"Menu animation speed", "SliderTransitionSpeed", L"How fast menu windows slide in and out." },
	{ "CheckLanguageFilterLabel", L"Language filter", "CheckLanguageFilter", L"Hides swear words in the text other players write." },
	{ "ComboBoxFontFpsLabel", L"Frame rate", "ComboBoxFontFps", L"The size of the frame rate in game. Off hides it." },
	{ "ComboBoxFontLatencyLabel", L"Latency", "ComboBoxFontLatency", L"The size of the network latency in game. Off hides it." },
	{ "ComboBoxFontSystemTimeLabel", L"System time", "ComboBoxFontSystemTime", L"The size of the clock in game. Off hides it." },
	{ "ComboBoxFontGameTimeLabel", L"Game time", "ComboBoxFontGameTime", L"The size of the game time in game. Off hides it." },
	{ "ComboBoxFontPlayerListLabel", L"Player list", "ComboBoxFontPlayerList", L"The size of the player list in game. Off hides it." },
	{ "ComboBoxFontObserverStatsLabel", L"Observer statistics", "ComboBoxFontObserverStats", L"The size of the player statistics while observing. Off hides them." },

	// Alerts
	{ "ComboBoxFontObserverNotesLabel", L"Text size", "ComboBoxFontObserverNotes", L"The size of the notifications while observing. Off hides them." },
	{ "CheckObserverPowerUsedLabel", L"Special power used", "CheckObserverPowerUsed", L"Notifies when a player uses a special power." },
	{ "CheckObserverPowerBoughtLabel", L"Special power bought", "CheckObserverPowerBought", L"Notifies when a player buys a special power." },
	{ "CheckObserverMilestoneLabel", L"Milestones", "CheckObserverMilestone", L"Notifies when a player reaches a milestone." },
	// GeneralsX @feature Flux Build 04/12/2026 v1.5 the production row above factories while observing
	{ "CheckObserverProductionLabel", L"Production above buildings", "CheckObserverProduction", L"Shows what a building is producing, the queue and the progress above it: your own buildings while you play, everyone's while observing." },
};

// The description of a control by its window id, filled in from kTexts when the menu opens.
std::map<Int, UnicodeString> s_descriptions;
UnicodeString s_aboutDefault;
Int s_described = -1;

struct OptionLater
{
	const char *label;
};

// The settings the running game cannot take, so their label says when they apply.
const OptionLater kLater[] =
{
	{ "CheckPlayerObserverLabel" },
	{ "CheckShowPropsLabel" },
	{ "CheckExtraAnimationsLabel" },
};

void laterInit()
{
	const UnicodeString nextMatch = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineAppliesNextMatch", L"(next match)");
	for (const OptionLater &entry : kLater)
	{
		GameWindow *window = control(entry.label);
		if (window == nullptr)
			continue;
		UnicodeString text = GadgetStaticTextGetText(window);
		const std::wstring current(text.str());
		const std::wstring suffix(nextMatch.str());
		if (current.size() >= suffix.size() && current.compare(current.size() - suffix.size(), suffix.size(), suffix) == 0)
			continue;
		text.concat(L" ");
		text.concat(nextMatch);
		GadgetStaticTextSetText(window, text);
	}
}

// A drop-down shows its tooltip over its arrow button and its field too, which are child windows of their own.
void comboTooltips(GameWindow *window)
{
	for (; window != nullptr; window = window->winGetNext())
	{
		WinInstanceData *data = window->winGetInstanceData();
		if (BitIsSet(window->winGetStyle(), GWS_COMBO_BOX) && data->getTooltipTextLength() > 0)
		{
			const UnicodeString tip = data->getTooltipText();
			if (GameWindow *button = GadgetComboBoxGetDropDownButton(window))
				button->winSetTooltip(tip);
			if (GameWindow *field = GadgetComboBoxGetEditBox(window))
				field->winSetTooltip(tip);
		}
		comboTooltips(window->winGetChild());
	}
}

void textsInit()
{
	s_descriptions.clear();
	s_aboutDefault = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineAboutDefault", L"Point at a setting to read what it does.");
	for (const OptionText &entry : kTexts)
	{
		const std::string key = std::string("GUI:GenOnline") + entry.window;
		if (entry.text != nullptr)
		{
			if (GameWindow *window = control(entry.window))
			{
				const UnicodeString text = TheGameText->FETCH_OR_SUBSTITUTE(key.c_str(), entry.text);
				if (std::string(entry.window).compare(0, 9, "ButtonTab") == 0)
					GadgetButtonSetText(window, text);
				else
					GadgetStaticTextSetText(window, text);
			}
		}
		if (entry.tooltip != nullptr)
		{
			if (GameWindow *target = control(entry.tooltipTarget))
			{
				const UnicodeString tip = TheGameText->FETCH_OR_SUBSTITUTE((key + "Tooltip").c_str(), entry.tooltip);
				target->winSetTooltip(tip);
				s_descriptions[target->winGetWindowId()] = tip;
			}
		}
	}
	if (GameWindow *about = control("AboutText"))
		GadgetStaticTextSetText(about, s_aboutDefault);
	s_described = -1;
}

// ------------------------------------------------------------------------------------------------
// About this setting
// ------------------------------------------------------------------------------------------------

void showDefaultAbout()
{
	if (GameWindow *about = control("AboutText"))
		GadgetStaticTextSetText(about, s_aboutDefault);
	s_described = -1;
}

// The description of a control: the one of kTexts, or else the tooltip of its layout; a child window of a control (the arrow
// button of a drop-down) takes the one of the control it belongs to.
GameWindow *describedControl(GameWindow *window, UnicodeString &description)
{
	for (Int depth = 0; window != nullptr && depth < 4; ++depth, window = window->winGetParent())
	{
		const auto found = s_descriptions.find(window->winGetWindowId());
		if (found != s_descriptions.end())
		{
			description = found->second;
			return window;
		}
		WinInstanceData *data = window->winGetInstanceData();
		if (data != nullptr && data->getTooltipTextLength() > 0)
		{
			description = data->getTooltipText();
			return window;
		}
	}
	return nullptr;
}

void describe(GameWindow *window)
{
	GameWindow *about = control("AboutText");
	if (about == nullptr || window == nullptr)
		return;
	UnicodeString description;
	GameWindow *target = describedControl(window, description);
	if (target == nullptr || description.isEmpty())
		return;
	if (target->winGetWindowId() == s_described)
		return;
	s_described = target->winGetWindowId();
	UnicodeString text;
	// The name of the setting first, which is the text of the label in front of the control.
	const Int id = target->winGetWindowId();
	for (const OptionText &entry : kTexts)
	{
		if (entry.tooltipTarget == nullptr || static_cast<Int>(controlKey(entry.tooltipTarget)) != id)
			continue;
		GameWindow *label = nullptr;
		if (entry.text != nullptr && std::string(entry.window) != entry.tooltipTarget)
			label = control(entry.window);
		else
			label = control(std::string(entry.tooltipTarget) + "Label");
		if (label != nullptr && label != target)
			text = GadgetStaticTextGetText(label);
		break;
	}
	if (!text.isEmpty())
		text.concat(L"\n\n");
	text.concat(description);
	GadgetStaticTextSetText(about, text);
}

// ------------------------------------------------------------------------------------------------
// Tabs
// ------------------------------------------------------------------------------------------------

void showTab(Int shown)
{
	for (Int i = 0; i < kTabCount; ++i)
	{
		if (GameWindow *page = control(std::string("Page") + kTabs[i]))
			page->winHide(i != shown);
		if (GameWindow *tab = control(std::string("ButtonTab") + kTabs[i]))
			GadgetCheckLikeButtonSetVisualCheck(tab, i == shown);
	}
	showDefaultAbout();
}

Int tabOf(GameWindow *window)
{
	for (Int i = 0; i < kTabCount; ++i)
		if (isControl(window, std::string("ButtonTab") + kTabs[i]))
			return i;
	return -1;
}

// ------------------------------------------------------------------------------------------------
// Lists of numbers in drop-downs and sliders that keep the value of the file
// ------------------------------------------------------------------------------------------------

const Int kTextScaleAutomatic = -100;

// The combo boxes that list numbers keep their list, so a position maps back to the value.
std::map<std::string, std::vector<int> > s_lists;

std::vector<int> textScaleValues() { return { kTextScaleAutomatic, 80, 90, 100, 110, 120, 130, 140, 150 }; }
std::vector<int> hudFontSizes() { return { 0, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20 }; }
std::vector<int> observerFontSizes()
{
	std::vector<int> sizes;
	for (int size = 0; size <= 15; ++size)
		sizes.push_back(size);
	return sizes;
}

// Adds saved at its sorted place when the list does not have it yet, so a value from the file is never lost.
std::vector<int> withSaved(std::vector<int> values, int saved)
{
	if (std::find(values.begin(), values.end(), saved) == values.end())
		values.insert(std::upper_bound(values.begin(), values.end(), saved), saved);
	return values;
}

int indexOf(const std::vector<int> &values, int value)
{
	const auto found = std::find(values.begin(), values.end(), value);
	return found == values.end() ? -1 : static_cast<int>(found - values.begin());
}

std::wstring numberText(int value) { return std::to_wstring(value); }

std::wstring sizeText(int value)
{
	return value <= 0 ? std::wstring(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineOff", L"Off").str()) : numberText(value);
}

std::wstring percentText(int value)
{
	return value == kTextScaleAutomatic ? std::wstring(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GenOnlineAutomatic", L"Automatic").str()) : numberText(value) + L"%";
}

void fillValues(const char *name, const std::vector<int> &base, int saved, std::wstring (*format)(int))
{
	GameWindow *combo = control(name);
	if (combo == nullptr)
		return;
	const std::vector<int> values = withSaved(base, saved);
	const Color white = GameMakeColor(255, 255, 255, 255);
	GadgetComboBoxReset(combo);
	for (int value : values)
	{
		UnicodeString entry;
		entry.set(format(value).c_str());
		GadgetComboBoxAddEntry(combo, entry, white);
	}
	GadgetComboBoxSetMaxDisplay(combo, std::min<Int>(static_cast<Int>(values.size()), 6));
	GadgetComboBoxSetSelectedPos(combo, indexOf(values, saved));
	s_lists[name] = values;
}

int comboValue(const char *name, int fallback)
{
	const auto list = s_lists.find(name);
	GameWindow *combo = control(name);
	if (combo == nullptr || list == s_lists.end())
		return fallback;
	Int selected = -1;
	GadgetComboBoxGetSelectedPos(combo, &selected);
	return selected >= 0 && selected < static_cast<Int>(list->second.size()) ? list->second[selected] : fallback;
}

void selectValue(const char *name, int value)
{
	const auto list = s_lists.find(name);
	GameWindow *combo = control(name);
	if (combo != nullptr && list != s_lists.end())
		GadgetComboBoxSetSelectedPos(combo, indexOf(list->second, value));
}

// A slider shows a value clamped to its range. The value from the file is kept unless the player moves the slider.
struct OptionSlider
{
	const char *window;
	Int shownPosition;
	Int savedValue;
};

OptionSlider s_sliders[] =
{
	{ "SliderTransitionSpeed", 0, 0 },
	{ "SliderMoneyVolume", 0, 0 },
};

OptionSlider &sliderMemo(const char *name)
{
	for (OptionSlider &slider : s_sliders)
		if (std::string(slider.window) == name)
			return slider;
	return s_sliders[0];
}

void sliderShow(const char *name, Int value, Int minimum, Int maximum)
{
	GameWindow *slider = control(name);
	if (slider == nullptr)
		return;
	OptionSlider &memo = sliderMemo(name);
	TheWindowManager->winSendSystemMsg(slider, GSM_SET_MIN_MAX, minimum, maximum);
	memo.shownPosition = std::min(std::max(value, minimum), maximum);
	memo.savedValue = value;
	GadgetSliderSetPosition(slider, memo.shownPosition);
}

Int sliderValue(const char *name, Int fallback)
{
	GameWindow *slider = control(name);
	if (slider == nullptr)
		return fallback;
	const OptionSlider &memo = sliderMemo(name);
	const Int position = GadgetSliderGetPosition(slider);
	return position == memo.shownPosition ? memo.savedValue : position;
}

const Int kSpeedMinimum = 10;
const Int kSpeedMaximum = 50;
const Int kDefaultFontSize = 8;

Int transitionSpeedPosition(Real speed) { return static_cast<Int>(speed * 10.0f + 0.5f); }
Int moneyVolumeValue(const OptionPreferences &pref) { return static_cast<Int>(pref.getMoneyTransactionVolume() + 0.5f); }

// The Options.ini check boxes. The getter gives the saved value and the default is what the getter falls back to.
struct OptionPrefCheck
{
	const char *window;
	const char *key;
	Bool (OptionPreferences::*read)() const;
	Bool defaultValue;
};

const OptionPrefCheck kPrefChecks[] =
{
	{ "CheckEdgeScrollFullscreen", "ScreenEdgeScrollEnabledInFullscreenApp", &OptionPreferences::getScreenEdgeScrollEnabledInFullscreenApp, (ScreenEdgeScrollMode_Default & ScreenEdgeScrollMode_EnabledInFullscreenApp) != 0 },
	{ "CheckEdgeScrollWindowed", "ScreenEdgeScrollEnabledInWindowedApp", &OptionPreferences::getScreenEdgeScrollEnabledInWindowedApp, (ScreenEdgeScrollMode_Default & ScreenEdgeScrollMode_EnabledInWindowedApp) != 0 },
	{ "CheckRightMouseScroll", "UseRightMouseScrollWithAlternateMouse", &OptionPreferences::getRightMouseScrollWithAlternateMouseEnabled, FALSE },
	{ "CheckPlayerObserver", "PlayerObserverEnabled", &OptionPreferences::getPlayerObserverEnabled, TRUE },
	{ "CheckMoneyPerMinute", "ShowMoneyPerMinute", &OptionPreferences::getShowMoneyPerMinute, FALSE },
	{ "CheckArchiveReplays", "ArchiveReplays", &OptionPreferences::getArchiveReplaysEnabled, FALSE },
	{ "CheckObserverPowerUsed", "ObserverNotificationSpecialPowerUsage", &OptionPreferences::getObserverNotificationSpecialPowerUsage, TRUE },
	{ "CheckObserverPowerBought", "ObserverNotificationSpecialPowerPurchase", &OptionPreferences::getObserverNotificationSpecialPowerPurchase, TRUE },
	{ "CheckObserverMilestone", "ObserverNotificationMilestone", &OptionPreferences::getObserverNotificationMilestone, TRUE },
	{ "CheckObserverProduction", "ObserverProductionQueue", &OptionPreferences::getObserverProductionQueue, TRUE },
};

// The Options.ini font size keys of the readouts in game, with the combo box of each.
struct OptionFontSize
{
	const char *window;
	const char *key;
	Int (OptionPreferences::*read)();
};

const OptionFontSize kFontSizes[] =
{
	{ "ComboBoxFontFps", "RenderFpsFontSize", &OptionPreferences::getRenderFpsFontSize },
	{ "ComboBoxFontLatency", "NetworkLatencyFontSize", &OptionPreferences::getNetworkLatencyFontSize },
	{ "ComboBoxFontSystemTime", "SystemTimeFontSize", &OptionPreferences::getSystemTimeFontSize },
	{ "ComboBoxFontGameTime", "GameTimeFontSize", &OptionPreferences::getGameTimeFontSize },
	{ "ComboBoxFontPlayerList", "PlayerInfoListFontSize", &OptionPreferences::getPlayerInfoListFontSize },
};

void setKey(OptionPreferences &pref, const char *key, Int value)
{
	AsciiString text;
	text.format("%d", value);
	pref[key] = text;
}

// ------------------------------------------------------------------------------------------------
// Graphics: a preset shows its values in the toggles and sliders of the page, changing one of them makes the detail level Custom
// ------------------------------------------------------------------------------------------------

const char *const kGraphicsChecks[] =
{
	"Check3DShadows", "Check2DShadows", "CheckCloudShadows", "CheckGroundLighting", "CheckSmoothWater", "CheckBehindBuilding",
	"CheckShowProps", "CheckExtraAnimations", "CheckNoDynamicLOD", "CheckHeatEffects",
};

const char *const kGraphicsSliders[] = { "LowResSlider", "ParticleCapSlider" };

Bool isOneOf(GameWindow *window, const char *const *names, size_t count)
{
	for (size_t i = 0; i < count; ++i)
		if (isControl(window, names[i]))
			return TRUE;
	return FALSE;
}

// The custom graphics values are applied by the menu only at the Custom level. In a game the level cannot be chosen, so there the
// controls are only usable when it already is Custom.
void graphicsInit()
{
	if (GameWindow *advanced = control("WinAdvancedDisplayOptions"))
		advanced->winHide(FALSE);

	GameWindow *detail = control("ComboBoxDetail");
	if (detail == nullptr || detail->winGetEnabled())
		return;
	Int level = -1;
	GadgetComboBoxGetSelectedPos(detail, &level);
	const Bool usable = level == STATIC_GAME_LOD_CUSTOM;
	for (const char *name : kGraphicsChecks)
		if (GameWindow *check = control(name))
			check->winEnable(usable);
	for (const char *name : kGraphicsSliders)
		if (GameWindow *slider = control(name))
			slider->winEnable(usable);
}

void showPreset(Int level)
{
	if (level < STATIC_GAME_LOD_FIRST || level > STATIC_GAME_LOD_LAST || TheGameLODManager == nullptr)
		return;
	UpdateScope scope;
	const StaticGameLODInfo &info = TheGameLODManager->m_staticGameLODInfo[level];
	setChecked("Check3DShadows", info.m_useShadowVolumes);
	setChecked("Check2DShadows", info.m_useShadowDecals);
	setChecked("CheckCloudShadows", info.m_useCloudMap);
	setChecked("CheckGroundLighting", info.m_useLightMap);
	setChecked("CheckSmoothWater", info.m_showSoftWaterEdge);
	setChecked("CheckShowProps", info.m_useTrees);
	setChecked("CheckExtraAnimations", info.m_useBuildupScaffolds);
	setChecked("CheckNoDynamicLOD", !info.m_enableDynamicLOD);
	setChecked("CheckHeatEffects", info.m_useHeatEffects);
	if (GameWindow *texture = control("LowResSlider"))
		GadgetSliderSetPosition(texture, 2 - TheGameLODManager->getLevelTextureReduction(static_cast<StaticGameLODLevel>(level)));
	if (GameWindow *particles = control("ParticleCapSlider"))
		GadgetSliderSetPosition(particles, info.m_maxParticleCount);
}

void setDetailCustom()
{
	GameWindow *detail = control("ComboBoxDetail");
	if (detail == nullptr || !detail->winGetEnabled())
		return;
	UpdateScope scope;
	GadgetComboBoxSetSelectedPos(detail, STATIC_GAME_LOD_CUSTOM);
}

} // namespace

// ------------------------------------------------------------------------------------------------
// Entry points
// ------------------------------------------------------------------------------------------------

void GXOptionsTabsInit(OptionPreferences &pref)
{
	if (control("ButtonTabGameplay") == nullptr)
		return;	// the retail layout: no tabs

	UpdateScope scope;
	textsInit();
	laterInit();
	{
		GameWindow *root = control("ButtonTabGameplay");
		while (root->winGetParent() != nullptr)
			root = root->winGetParent();
		comboTooltips(root->winGetChild());
	}

	s_lists.clear();
	sliderShow("SliderTransitionSpeed", transitionSpeedPosition(pref.getGameWindowTransitionSpeedMultiplier()), kSpeedMinimum, kSpeedMaximum);
	sliderShow("SliderMoneyVolume", moneyVolumeValue(pref), 0, 100);
	for (const OptionPrefCheck &check : kPrefChecks)
		setChecked(check.window, (pref.*check.read)());

	const Real scale = pref.getResolutionFontAdjustment();
	fillValues("ComboBoxTextScale", textScaleValues(), scale < 0.0f ? kTextScaleAutomatic : static_cast<int>(scale * 100.0f + 0.5f), percentText);
	for (const OptionFontSize &font : kFontSizes)
		fillValues(font.window, hudFontSizes(), (pref.*font.read)(), sizeText);
	fillValues("ComboBoxFontObserverStats", observerFontSizes(), pref.getObserverStatsFontSize(), sizeText);
	fillValues("ComboBoxFontObserverNotes", observerFontSizes(), pref.getObserverNotificationFontSize(), sizeText);

	graphicsInit();
	showTab(0);
}

void GXOptionsTabsDefaults()
{
	if (control("ButtonTabGameplay") == nullptr)
		return;

	UpdateScope scope;
	sliderShow("SliderTransitionSpeed", 10, kSpeedMinimum, kSpeedMaximum);
	for (const OptionPrefCheck &check : kPrefChecks)
		setChecked(check.window, check.defaultValue);
	if (TheAudio != nullptr && TheAudio->getAudioSettings() != nullptr)
		sliderShow("SliderMoneyVolume", static_cast<Int>(TheAudio->getAudioSettings()->m_defaultMoneyTransactionVolume * 100.0f + 0.5f), 0, 100);
	selectValue("ComboBoxTextScale", kTextScaleAutomatic);
	for (const OptionFontSize &font : kFontSizes)
		selectValue(font.window, kDefaultFontSize);
	selectValue("ComboBoxFontObserverStats", 7);
	selectValue("ComboBoxFontObserverNotes", 10);
}

void GXOptionsTabsAccept(OptionPreferences &pref)
{
	if (control("ButtonTabGameplay") == nullptr)
		return;

	if (control("SliderTransitionSpeed") != nullptr)
	{
		const Int position = sliderValue("SliderTransitionSpeed", transitionSpeedPosition(pref.getGameWindowTransitionSpeedMultiplier()));
		AsciiString text;
		text.format("%g", position / 10.0);
		pref["GameWindowTransitionSpeedMultiplier"] = text;
	}
	for (const OptionPrefCheck &check : kPrefChecks)
	{
		if (control(check.window) != nullptr)
			pref[check.key] = isChecked(check.window, (pref.*check.read)()) ? "yes" : "no";
	}
	if (control("SliderMoneyVolume") != nullptr)
		setKey(pref, "MoneyTransactionVolume", sliderValue("SliderMoneyVolume", moneyVolumeValue(pref)));
	if (control("ComboBoxTextScale") != nullptr)
	{
		const int scale = comboValue("ComboBoxTextScale", kTextScaleAutomatic);
		setKey(pref, "ResolutionFontAdjustment", scale);
	}
	for (const OptionFontSize &font : kFontSizes)
	{
		if (control(font.window) != nullptr)
			setKey(pref, font.key, comboValue(font.window, (pref.*font.read)()));
	}
	if (control("ComboBoxFontObserverStats") != nullptr)
		setKey(pref, "ObserverStatsFontSize", comboValue("ComboBoxFontObserverStats", pref.getObserverStatsFontSize()));
	if (control("ComboBoxFontObserverNotes") != nullptr)
		setKey(pref, "ObserverNotificationFontSize", comboValue("ComboBoxFontObserverNotes", pref.getObserverNotificationFontSize()));

	// The readouts rebuild from the global sizes when the options are saved, which the game otherwise only reads at startup.
	TheWritableGlobalData->m_renderFpsFontSize = pref.getRenderFpsFontSize();
	TheWritableGlobalData->m_networkLatencyFontSize = pref.getNetworkLatencyFontSize();
	TheWritableGlobalData->m_systemTimeFontSize = pref.getSystemTimeFontSize();
	TheWritableGlobalData->m_gameTimeFontSize = pref.getGameTimeFontSize();
	TheWritableGlobalData->m_playerInfoListFontSize = pref.getPlayerInfoListFontSize();

	const Int statsFontSize = TheGlobalData->m_observerStatsFontSize;
	const Int notificationFontSize = TheGlobalData->m_observerNotificationFontSize;
	TheWritableGlobalData->m_observerStatsFontSize = pref.getObserverStatsFontSize();
	TheWritableGlobalData->m_observerNotificationFontSize = pref.getObserverNotificationFontSize();
	TheWritableGlobalData->m_observerNotificationSpecialPowerUsage = pref.getObserverNotificationSpecialPowerUsage();
	TheWritableGlobalData->m_observerNotificationSpecialPowerPurchase = pref.getObserverNotificationSpecialPowerPurchase();
	TheWritableGlobalData->m_observerNotificationMilestone = pref.getObserverNotificationMilestone();
	TheWritableGlobalData->m_observerProductionQueue = pref.getObserverProductionQueue();
	if (TheInGameUI != nullptr)
	{
		if (TheGlobalData->m_observerStatsFontSize != statsFontSize)
			TheInGameUI->initObserverOverlay();
		if (TheGlobalData->m_observerNotificationFontSize != notificationFontSize)
			TheInGameUI->refreshObserverNotificationResources();
	}
}

Bool GXOptionsTabsButtonSelected(GameWindow *window)
{
	const Int tab = tabOf(window);
	if (tab >= 0)
	{
		showTab(tab);
		return TRUE;
	}
	describe(window);
	if (isOneOf(window, kGraphicsChecks, sizeof(kGraphicsChecks) / sizeof(kGraphicsChecks[0])) && !s_updating)
		setDetailCustom();
	return FALSE;
}

void GXOptionsTabsComboSelected(GameWindow *window)
{
	describe(window);
	if (!s_updating && isControl(window, "ComboBoxDetail"))
	{
		Int level = -1;
		GadgetComboBoxGetSelectedPos(window, &level);
		showPreset(level);
	}
}

void GXOptionsTabsSliderMoved(GameWindow *window)
{
	describe(window);
	if (!s_updating && isOneOf(window, kGraphicsSliders, sizeof(kGraphicsSliders) / sizeof(kGraphicsSliders[0])))
		setDetailCustom();
}

void GXOptionsTabsDescribe(GameWindow *window)
{
	describe(window);
}
