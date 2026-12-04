// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 GO-style user section: name badge with a drop-down profile panel (from GeneralsOnline genonline-client v2026.11, GPL)

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXUserSection.h"
#include "GameClient/GXUIKit.h"

#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GameSpy/PersistentStorageDefs.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GeneralsOnline/NGMP_interfaces.h"
#include "GameNetwork/GeneralsOnline/NGMP_include.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_Init.h"

#include <algorithm>
#include <string>

namespace
{

// 800x600 layout units; a little larger than GO's so the badge and buttons are tappable on a phone.
constexpr Int BADGE_HEIGHT = 32;
constexpr Int BADGE_MAX_WIDTH = 200;
constexpr Int BADGE_PADDING = 6;
constexpr Int BADGE_GAP = 6;
constexpr Int PANEL_WIDTH = 220;
constexpr Int PANEL_PADDING = 8;
constexpr Int PANEL_AVATAR = 40;
constexpr Int PANEL_STATS = 30;
constexpr Int PANEL_BUTTON_HEIGHT = 26;
constexpr Int PANEL_GAP = 5;
constexpr Int PANEL_BUTTONS = 3;

enum PanelAction
{
	ACTION_PERSONA,
	ACTION_OPTIONS,
	ACTION_SIGN_OUT
};

struct PanelHit
{
	Int left, top, right, bottom;
	PanelAction action;
};

GameWindow *s_badge = nullptr;
GameWindow *s_catcher = nullptr;
GameWindow *s_panel = nullptr;
DisplayString *s_textName = nullptr;
DisplayString *s_textRegular = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
Bool s_hovered = FALSE;
Int s_rightUnits = 759;
Int s_bottomUnits = 592;
Int s_badgeLeft = 0;
Int s_badgeTop = 0;
Int s_badgeRight = 0;
Int s_badgeBottom = 0;
std::wstring s_displayName;
PanelHit s_hits[PANEL_BUTTONS];
Int s_hitCount = 0;

DisplayString *newString(Int pointSize, Bool bold)
{
	DisplayString *string = TheDisplayStringManager->newDisplayString();
	GameFont *font = GXUIFont(pointSize, bold);
	if (font != nullptr)
	{
		string->setFont(font);
	}
	string->setWordWrap(0);
	return string;
}

void freeString(DisplayString *&string)
{
	if (string != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(string);
		string = nullptr;
	}
}

Bool inside(const PanelHit &hit, Int x, Int y)
{
	return x >= hit.left && x < hit.right && y >= hit.top && y < hit.bottom;
}

Int textWidth(DisplayString *string, const UnicodeString &text)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	return width;
}

Int textHeight(DisplayString *string)
{
	Int width, height;
	string->getSize(&width, &height);
	return height;
}

void drawText(DisplayString *string, const UnicodeString &text, Int x, Int y, Int limit, Color color)
{
	Int width, height;
	string->setText(text);
	string->getSize(&width, &height);
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = y - height;
	clip.hi.x = limit;
	clip.hi.y = y + 2 * height;
	string->setClipRegion(&clip);
	string->draw(x, y, color, GameMakeColor(0, 0, 0, 255));
}

// A filled disc of horizontal spans, so it needs no art.
void drawDisc(Int left, Int top, Int size, Color color)
{
	const Real radius = size / 2.0f;
	for (Int row = 0; row < size; ++row)
	{
		const Real dy = row + 0.5f - radius;
		const Real half = sqrtf((std::max)(0.0f, radius * radius - dy * dy));
		const Int x0 = left + (Int)(radius - half + 0.5f);
		const Int x1 = left + (Int)(radius + half + 0.5f);
		if (x1 > x0)
		{
			TheDisplay->drawFillRect(x0, top + row, x1 - x0, 1, color);
		}
	}
}

// The down arrow of the badge as a filled triangle.
void drawArrow(Int left, Int top, Int width, Color color)
{
	const Int height = (std::max)(2, width / 2);
	for (Int row = 0; row < height; ++row)
	{
		const Int inset = (row * width) / (2 * height);
		TheDisplay->drawFillRect(left + inset, top + row, (std::max)(1, width - 2 * inset), 1, color);
	}
}

// The plain placeholder square: no avatar art is cached by this client.
void drawAvatar(const UnicodeString &name, Int left, Int top, Int size)
{
	TheDisplay->drawFillRect(left, top, size, size, GameMakeColor(14, 18, 52, 255));
	GXUIDrawFrame(GXUIColorLine(), left, top, size, size);
	if (name.getLength() > 0 && s_textRegular != nullptr)
	{
		UnicodeString initial;
		initial.concat((WideChar)towupper(name.getCharAt(0)));
		const Int width = textWidth(s_textRegular, initial);
		const Int height = textHeight(s_textRegular);
		drawText(s_textRegular, initial, left + (size - width) / 2, top + (size - height) / 2, left + size, GXUIColorMuted());
	}
}

// The local stats come from the cache the welcome screen and the stats requests fill.
Bool localStats(PSPlayerStats &stats)
{
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	NGMP_OnlineServices_StatsInterface *pStats = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_StatsInterface>();
	return auth != nullptr && pStats != nullptr && pStats->getPlayerStatsFromCache(auth->GetUserID(), &stats);
}

void refreshName()
{
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	const std::wstring name = (auth != nullptr && auth->IsLoggedIn()) ? auth->GetDisplayNameW() : std::wstring();
	s_displayName = name;
}

void closePanel()
{
	if (s_panel != nullptr)
	{
		TheWindowManager->winDestroy(s_panel);
		s_panel = nullptr;
	}
	if (s_catcher != nullptr)
	{
		TheWindowManager->winDestroy(s_catcher);
		s_catcher = nullptr;
	}
	s_hitCount = 0;
}

// Same teardown as the Log Out of the player info popup: end the session, then the pending full teardown.
void signOutConfirmed()
{
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	if (auth != nullptr)
	{
		auth->LogoutOfMyAccount();
		if (NGMP_OnlineServicesManager::GetInstance() != nullptr)
		{
			NGMP_OnlineServicesManager::GetInstance()->SetPendingFullTeardown(EGOTearDownReason::USER_LOGOUT);
		}
	}
}

void runAction(PanelAction action)
{
	switch (action)
	{
	case ACTION_PERSONA:
	{
		NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
		closePanel();
		if (auth != nullptr)
		{
			SetLookAtPlayer(auth->GetUserID(), UnicodeString(auth->GetDisplayNameW().c_str()));
			GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
		}
		return;
	}
	case ACTION_OPTIONS:
		closePanel();
		GameSpyOpenOverlay(GSOVERLAY_OPTIONS);
		return;
	case ACTION_SIGN_OUT:
		closePanel();
		MessageBoxYesNo(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOLogOutTitle", L"Log Out"),
			TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOLogOutConfirm", L"Are you sure you want to log out?"), signOutConfirmed, nullptr);
		return;
	}
}

void drawButton(const PanelHit &hit, const UnicodeString &text, Int mouseX, Int mouseY)
{
	UnicodeString label;
	for (Int i = 0; i < text.getLength(); ++i)
	{
		label.concat((WideChar)towupper(text.getCharAt(i)));
	}
	const Bool hot = inside(hit, mouseX, mouseY);
	GXUIDrawKitButton(hit.left, hit.top, hit.right - hit.left, hit.bottom - hit.top, hot);
	const Int width = textWidth(s_textSmall, label);
	const Int height = textHeight(s_textSmall);
	drawText(s_textSmall, label, hit.left + (hit.right - hit.left - width) / 2, hit.top + (hit.bottom - hit.top - height) / 2, hit.right, GXUIKitTextColor(hot));
}

// RATING / MONTHLY / RANKED GAMES, "-" where the stats cache has no value. This client's stats carry no monthly rating.
void drawStats(const PSPlayerStats *stats, Int left, Int top, Int right)
{
	UnicodeString values[3] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (stats != nullptr)
	{
		if (stats->elo_rating > 0)
		{
			values[0].format(L"%d", stats->elo_rating);
		}
		if (stats->elo_num_matches > 0)
		{
			values[2].format(L"%d", stats->elo_num_matches);
		}
	}
	const UnicodeString labels[3] = {
		TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRating", L"RATING"),
		TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileMonthlyRating", L"MONTHLY"),
		TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOProfileRankedGames", L"RANKED GAMES")
	};
	const Int valueHeight = textHeight(s_textRegular);
	const Int column = (right - left) / 3;
	const Int labelTop = top + valueHeight + GXUIScaleY(2);
	for (Int i = 0; i < 3; ++i)
	{
		const Int columnLeft = left + i * column;
		drawText(s_textRegular, values[i], columnLeft + (column - textWidth(s_textRegular, values[i])) / 2, top, columnLeft + column, GameMakeColor(255, 255, 255, 255));
		drawText(s_textTiny, labels[i], columnLeft + (column - textWidth(s_textTiny, labels[i])) / 2, labelTop, columnLeft + column, GXUIColorMuted());
	}
}

void drawPanel(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr || s_textRegular == nullptr || s_textSmall == nullptr || s_textTiny == nullptr)
	{
		return;
	}
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Color muted = GXUIColorMuted();
	const Color white = GameMakeColor(255, 255, 255, 255);
	const Int padding = GXUIScaleX(PANEL_PADDING);
	const Int gap = GXUIScaleY(PANEL_GAP);
	const Int avatar = GXUIScaleY(PANEL_AVATAR);
	const Int buttonHeight = GXUIScaleY(PANEL_BUTTON_HEIGHT);
	const Int statsHeight = GXUIScaleY(PANEL_STATS);
	const Int width = GXUIScaleX(PANEL_WIDTH);
	const Int height = padding + avatar + gap + statsHeight + gap + PANEL_BUTTONS * buttonHeight + (PANEL_BUTTONS - 1) * gap + padding;

	const Int displayWidth = (Int)TheDisplay->getWidth();
	const Int displayHeight = (Int)TheDisplay->getHeight();
	Int left = (std::min)(s_badgeRight, displayWidth) - width;
	left = (std::max)(0, left);
	// Opens upwards from a badge in the lower half of the screen, downwards from one in the upper half.
	Int top = (s_badgeTop + s_badgeBottom) / 2 > displayHeight / 2 ? s_badgeTop - GXUIScaleY(2) - height : s_badgeBottom + GXUIScaleY(2);
	top = (std::max)(0, (std::min)(top, displayHeight - height));
	window->winSetPosition(left, top);
	window->winSetSize(width, height);

	TheDisplay->drawFillRect(left, top, width, height, GXUIColorPanelFill());
	GXUIDrawFrame(GXUIColorLine(), left, top, width, height);

	const Int textLeft = left + padding;
	const Int textRight = left + width - padding;
	Int y = top + padding;

	const UnicodeString name(s_displayName.c_str());
	drawAvatar(name, textLeft, y, avatar);
	const Int nameLeft = textLeft + avatar + GXUIScaleX(8);
	const Int half = avatar / 2;

	// "Name#1234": the discriminator, when the display name carries one, in the muted colour.
	UnicodeString namePart(name);
	UnicodeString tagPart;
	const WideChar *hash = wcschr(name.str(), L'#');
	if (hash != nullptr)
	{
		const Int index = (Int)(hash - name.str());
		namePart = UnicodeString(L"");
		for (Int i = 0; i < index; ++i)
		{
			namePart.concat(name.getCharAt(i));
		}
		for (Int i = index; i < name.getLength(); ++i)
		{
			tagPart.concat(name.getCharAt(i));
		}
	}
	const Int nameY = y + (half - textHeight(s_textRegular)) / 2;
	const Int nameWidth = textWidth(s_textRegular, namePart);
	drawText(s_textRegular, namePart, nameLeft, nameY, textRight, white);
	if (!tagPart.isEmpty())
	{
		drawText(s_textRegular, tagPart, nameLeft + nameWidth, nameY, textRight, muted);
	}

	// Status row: display only, this client's protocol has no presence status to change.
	const Int dot = (std::max)(4, GXUIScaleY(8));
	const Int statusY = y + half + (half - textHeight(s_textSmall)) / 2;
	drawDisc(nameLeft, y + half + (half - dot) / 2, dot, GameMakeColor(56, 224, 122, 255));
	drawText(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOPresenceOnline", L"Online"), nameLeft + dot + GXUIScaleX(5), statusY, textRight, muted);
	y += avatar + gap;

	PSPlayerStats stats;
	const Bool hasStats = localStats(stats);
	TheDisplay->drawLine(left, y - gap / 2, left + width, y - gap / 2, 1.0f, GXUIColorLine());
	drawStats(hasStats ? &stats : nullptr, left, y, left + width);
	y += statsHeight + gap;

	struct ButtonSpec
	{
		PanelAction action;
		const char *key;
		const WideChar *text;
	};
	const ButtonSpec specs[PANEL_BUTTONS] = {
		{ ACTION_PERSONA, "GUI:GOUserMyPersona", L"My persona" },
		{ ACTION_OPTIONS, "GUI:Options", L"Options" },
		{ ACTION_SIGN_OUT, "GUI:GOUserSignOut", L"Sign out" },
	};
	s_hitCount = 0;
	for (Int i = 0; i < PANEL_BUTTONS; ++i)
	{
		PanelHit &hit = s_hits[s_hitCount++];
		hit.left = textLeft;
		hit.right = textRight;
		hit.top = y + i * (buttonHeight + gap);
		hit.bottom = hit.top + buttonHeight;
		hit.action = specs[i].action;
		drawButton(hit, TheGameText->FETCH_OR_SUBSTITUTE(specs[i].key, specs[i].text), mouse->pos.x, mouse->pos.y);
	}
}

WindowMsgHandledType inputPanel(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	{
		// GeneralsX @bugfix Flux Build 04/12/2026 v1.5 the tap's own position (mData1), not the cursor's
		const Int tapX = (Short)LOLONGTOSHORT(mData1), tapY = (Short)HILONGTOSHORT(mData1);
		for (Int i = 0; i < s_hitCount; ++i)
		{
			if (inside(s_hits[i], tapX, tapY))
			{
				GXUIPlayKitClick();
				break;
			}
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
	{
		const Int tapX = (Short)LOLONGTOSHORT(mData1), tapY = (Short)HILONGTOSHORT(mData1);
		for (Int i = 0; i < s_hitCount; ++i)
		{
			if (inside(s_hits[i], tapX, tapY))
			{
				const PanelAction chosen = s_hits[i].action;
				runAction(chosen);
				break;
			}
		}
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

// A full screen window under the panel: a tap anywhere else closes it.
WindowMsgHandledType inputCatcher(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	case GWM_RIGHT_UP:
		closePanel();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

void openPanel()
{
	if (s_badge == nullptr || s_panel != nullptr)
	{
		return;
	}
	// GeneralsX @bugfix Flux Build 04/12/2026 v1.5 top-level windows: as children of the screen's parent the panel
	// was drawn under (and lost taps to) the screen's other windows (welcome stats, lobby lists).
	GameWindow *parent = nullptr;
	s_catcher = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	s_panel = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, GXUIScaleX(PANEL_WIDTH), GXUIScaleY(PANEL_AVATAR), nullptr, nullptr);
	if (s_catcher != nullptr)
	{
		s_catcher->winSetInputFunc(inputCatcher);
	}
	if (s_panel != nullptr)
	{
		s_panel->winSetInputFunc(inputPanel);
		s_panel->winSetDrawFunc(drawPanel);
	}
	// Fill the stats cache when it is empty; the row shows "-" until the reply arrives.
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	NGMP_OnlineServices_StatsInterface *pStats = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_StatsInterface>();
	if (auth != nullptr && pStats != nullptr)
	{
		pStats->findPlayerStatsByID(auth->GetUserID(), [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
	}
}

void drawBadge(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr)
	{
		return;
	}
	refreshName();
	if (s_displayName.empty())
	{
		return;
	}
	const Int padding = GXUIScaleX(BADGE_PADDING);
	const Int gap = GXUIScaleX(BADGE_GAP);
	const Int height = GXUIScaleY(BADGE_HEIGHT);
	const Int icon = height - GXUIScaleY(8);
	const Int arrow = (std::max)(6, height / 3);
	const UnicodeString name(s_displayName.c_str());
	const Int nameWidth = textWidth(s_textName, name);
	const Int nameHeight = textHeight(s_textName);
	const Int fixed = padding + icon + 2 * gap + arrow + padding;
	const Int width = (std::min)(GXUIScaleX(BADGE_MAX_WIDTH), fixed + nameWidth);

	s_badgeRight = GXUIScaleX(s_rightUnits);
	s_badgeBottom = GXUIScaleY(s_bottomUnits);
	s_badgeLeft = s_badgeRight - width;
	s_badgeTop = s_badgeBottom - height;
	window->winSetSize(width, height);
	window->winSetPosition(s_badgeLeft, s_badgeTop);

	const Bool lit = s_hovered || s_panel != nullptr;
	GXUIDrawKitButton(s_badgeLeft, s_badgeTop, width, height, lit);

	Int x = s_badgeLeft + padding;
	drawAvatar(name, x, s_badgeTop + (height - icon) / 2, icon);
	x += icon + gap;
	const Int arrowLeft = s_badgeLeft + width - padding - arrow;
	drawArrow(arrowLeft, s_badgeTop + (height - (std::max)(2, arrow / 2)) / 2, arrow, GXUIKitTextColor(lit));
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = s_badgeTop;
	clip.hi.x = arrowLeft - gap;
	clip.hi.y = s_badgeBottom;
	s_textName->setClipRegion(&clip);
	s_textName->draw(x, s_badgeTop + (height - nameHeight) / 2, GXUIKitTextColor(lit), GameMakeColor(0, 0, 0, 255));
}

WindowMsgHandledType inputBadge(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_MOUSE_ENTERING:
		s_hovered = TRUE;
		return MSG_HANDLED;
	case GWM_MOUSE_LEAVING:
		s_hovered = FALSE;
		return MSG_HANDLED;
	case GWM_LEFT_DOWN:
		if (!s_displayName.empty())
		{
			GXUIPlayKitClick();
		}
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (!s_displayName.empty())
		{
			openPanel();
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

} // namespace

void GXUserSectionShow(GameWindow *parent, int rightUnits, int bottomUnits)
{
	if (parent == nullptr)
	{
		return;
	}

	// Windows left from an earlier screen went down with its layout, so only the strings are reused.
	s_badge = nullptr;
	s_catcher = nullptr;
	s_panel = nullptr;
	s_hitCount = 0;
	freeString(s_textName);
	freeString(s_textRegular);
	freeString(s_textSmall);
	freeString(s_textTiny);

	s_rightUnits = rightUnits;
	s_bottomUnits = bottomUnits;
	s_displayName.clear();
	s_hovered = FALSE;
	const Int width = GXUIScaleX(BADGE_MAX_WIDTH);
	const Int height = GXUIScaleY(BADGE_HEIGHT);
	s_badge = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, GXUIScaleX(rightUnits) - width, GXUIScaleY(bottomUnits) - height, width, height, nullptr, nullptr);
	if (s_badge == nullptr)
	{
		return;
	}
	s_textName = newString(13, TRUE);
	s_textRegular = newString(13, TRUE);
	s_textSmall = newString(11, TRUE);
	s_textTiny = newString(9, FALSE);
	s_badge->winSetInputFunc(inputBadge);
	s_badge->winSetDrawFunc(drawBadge);
}

void GXUserSectionHide()
{
	closePanel();
	if (s_badge != nullptr)
	{
		TheWindowManager->winDestroy(s_badge);
		s_badge = nullptr;
	}
	freeString(s_textName);
	freeString(s_textRegular);
	freeString(s_textSmall);
	freeString(s_textTiny);
	s_hovered = FALSE;
}

bool GXUserSectionPanelOpen()
{
	return s_panel != nullptr;
}

void GXUserSectionClosePanel()
{
	closePanel();
}
