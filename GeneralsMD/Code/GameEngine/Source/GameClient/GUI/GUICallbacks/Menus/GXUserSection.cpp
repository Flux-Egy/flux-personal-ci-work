// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 GO-style user section: name badge with a drop-down profile panel (from GeneralsOnline genonline-client v2026.11, GPL)

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXUserSection.h"
#include "GameClient/GXUIKit.h"
#include "GameClient/GXCommunicator.h"
#include "GameClient/GXUIDraw.h"
#include "GameNetwork/RankPointValue.h"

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
constexpr Int COMM_GAP = 6;
constexpr Int PANEL_WIDTH = 220;
constexpr Int PANEL_PADDING = 8;
constexpr Int PANEL_AVATAR = 48;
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
GameWindow *s_parent = nullptr; // the screen's parent: badge and communicator button are its children (positions are parent-relative)
GameWindow *s_comm = nullptr;
Int s_commLeft = 0;
Int s_commRight = 0;
Bool s_commHovered = FALSE;
GameWindow *s_catcher = nullptr;
GameWindow *s_panel = nullptr;
DisplayString *s_textName = nullptr;
DisplayString *s_textRegular = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
Bool s_hovered = FALSE;
Int s_rightUnits = 792;
Int s_topUnits = 6;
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

// GeneralsX @tweak Flux Build 05/12/2026 v1.5 the shapes live in GXUIDraw now and take a width and a height (square on the glass)
void drawAvatar(const UnicodeString &name, Int left, Int top, Int width, Int height)
{
	GXUIDrawAvatar(s_textRegular, name, left, top, width, height);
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

// RATING / MONTHLY / RANKED GAMES, "-" where the stats cache has no value (MONTHLY: the service's MonthlyEloRating).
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
		if (stats->monthly_elo_rating > 0) // GeneralsX @feature Flux Build 05/12/2026 v1.5 the service sends the monthly rating
		{
			values[1].format(L"%d", stats->monthly_elo_rating);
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
	const Int avatarW = GXUIScaleX(PANEL_AVATAR);
	const Int buttonHeight = GXUIScaleY(PANEL_BUTTON_HEIGHT);
	const Int statsHeight = GXUIScaleY(PANEL_STATS);
	const Int width = GXUIScaleX(PANEL_WIDTH);
	const Int height = padding + avatar + gap + statsHeight + gap + PANEL_BUTTONS * buttonHeight + (PANEL_BUTTONS - 1) * gap + padding;

	const Int displayWidth = (Int)TheDisplay->getWidth();
	const Int displayHeight = (Int)TheDisplay->getHeight();
	Int left = (std::min)(s_badgeRight, displayWidth) - width;
	left = (std::max)(0, left);
	// GeneralsX @tweak Flux Build 05/12/2026 v1.5 the header is at the top, the panel always opens downwards
	Int top = s_badgeBottom + GXUIScaleY(2);
	top = (std::max)(0, (std::min)(top, displayHeight - height));
	window->winSetPosition(left, top);
	window->winSetSize(width, height);

	TheDisplay->drawFillRect(left, top, width, height, GXUIColorPanelFill());
	GXUIDrawFrame(GXUIColorLine(), left, top, width, height);

	const Int textLeft = left + padding;
	const Int textRight = left + width - padding;
	Int y = top + padding;

	const UnicodeString name(s_displayName.c_str());
	drawAvatar(name, textLeft, y, avatarW, avatar);
	const Int nameLeft = textLeft + avatarW + GXUIScaleX(8);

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
	// GeneralsX @tweak Flux Build 05/12/2026 v1.5 three rows next to the avatar: name#tag, rank line, status (GO 2026.11 rc.5)
	PSPlayerStats stats;
	const Bool hasStats = localStats(stats);
	const Int nameH = textHeight(s_textRegular);
	const Int smallH = textHeight(s_textSmall);
	const Int rowGap = GXUIScaleY(2);
	const Int blockH = nameH + 2 * smallH + 2 * rowGap;
	const Int nameY = y + (avatar - blockH) / 2;
	const Int nameWidth = textWidth(s_textRegular, namePart);
	drawText(s_textRegular, namePart, nameLeft, nameY, textRight, white);
	if (!tagPart.isEmpty())
	{
		drawText(s_textRegular, tagPart, nameLeft + nameWidth, nameY, textRight, muted);
	}

	// Rank line: the rank name from the stats cache ("Private" while no stats arrived).
	Int rankIndex = 0;
	if (hasStats && TheRankPointValues != nullptr)
	{
		const Int rankPoints = CalculateRank(stats);
		while (rankIndex + 1 < MAX_RANKS && rankPoints >= TheRankPointValues->m_ranks[rankIndex + 1])
		{
			++rankIndex;
		}
	}
	AsciiString rankKey;
	rankKey.format("GUI:GSRank%d", rankIndex);
	drawText(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE(rankKey.str(), L"Private"), nameLeft, nameY + nameH + rowGap, textRight, muted);

	// Status row: display only, this client's protocol has no presence status to change (see GXPresenceSetStatus).
	const Int dot = (std::max)(4, GXUIScaleY(8));
	const Int dotW = (std::max)(4, GXUIScaleX(8));
	const Int statusY = nameY + nameH + smallH + 2 * rowGap;
	GXUIDrawDisc(nameLeft, statusY + (smallH - dot) / 2, dotW, dot, GameMakeColor(56, 224, 122, 255));
	drawText(s_textSmall, TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOPresenceOnline", L"Online"), nameLeft + dotW + GXUIScaleX(5), statusY, textRight, muted);
	y += avatar + gap;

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

// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 winSetPosition is parent-relative: screen pixels minus the parent's screen position
void placeInParent(GameWindow *window, Int screenX, Int screenY)
{
	Int px = 0, py = 0;
	if (s_parent != nullptr)
	{
		s_parent->winGetScreenPosition(&px, &py);
	}
	window->winSetPosition(screenX - px, screenY - py);
}

// While no one is logged in the windows take no input at all (they would eat taps in their corner).
void setInputEnabled(GameWindow *window, Bool enabled)
{
	if (enabled)
	{
		window->winClearStatus(WIN_STATUS_NO_INPUT);
	}
	else
	{
		window->winSetStatus(WIN_STATUS_NO_INPUT);
	}
}

void drawBadge(GameWindow *window, WinInstanceData *)
{
	if (s_textName == nullptr)
	{
		return;
	}
	refreshName();
	setInputEnabled(window, !s_displayName.empty());
	if (s_displayName.empty())
	{
		return;
	}
	const Int padding = GXUIScaleX(BADGE_PADDING);
	const Int gap = GXUIScaleX(BADGE_GAP);
	const Int height = GXUIScaleY(BADGE_HEIGHT);
	const Int icon = height - GXUIScaleY(8);
	const Int iconW = GXUIScaleX(BADGE_HEIGHT - 8);
	const Int arrow = (std::max)(6, GXUIScaleX(BADGE_HEIGHT / 3));
	const Int arrowH = (std::max)(2, GXUIScaleY(BADGE_HEIGHT / 6));
	const UnicodeString name(s_displayName.c_str());
	const Int nameWidth = textWidth(s_textName, name);
	const Int nameHeight = textHeight(s_textName);
	const Int fixed = padding + iconW + 2 * gap + arrow + padding;
	const Int width = (std::min)(GXUIScaleX(BADGE_MAX_WIDTH), fixed + nameWidth);

	s_badgeRight = GXUIPosX(s_rightUnits);
	s_badgeTop = GXUIPosY(s_topUnits);
	s_badgeBottom = s_badgeTop + height;
	s_badgeLeft = s_badgeRight - width;
	window->winSetSize(width, height);
	placeInParent(window, s_badgeLeft, s_badgeTop);

	const Bool lit = s_hovered || s_panel != nullptr;
	GXUIDrawKitButton(s_badgeLeft, s_badgeTop, width, height, lit);

	Int x = s_badgeLeft + padding;
	drawAvatar(name, x, s_badgeTop + (height - icon) / 2, iconW, icon);
	x += iconW + gap;
	const Int arrowLeft = s_badgeLeft + width - padding - arrow;
	GXUIDrawArrow(arrowLeft, s_badgeTop + (height - arrowH) / 2, arrow, arrowH, GXUIKitTextColor(lit));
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
		if (s_displayName.empty())
		{
			return MSG_IGNORED;
		}
		GXUIPlayKitClick();
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (s_displayName.empty())
		{
			return MSG_IGNORED;
		}
		openPanel();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

// GeneralsX @feature Flux Build 05/12/2026 v1.5 the communicator button (chat bubble + notification count) immediately left of the badge
void drawComm(GameWindow *window, WinInstanceData *)
{
	setInputEnabled(window, !s_displayName.empty() && s_badgeLeft > 0);
	if (s_displayName.empty() || s_badgeLeft <= 0)
	{
		return;
	}
	const Int height = GXUIScaleY(BADGE_HEIGHT);
	const Int width = GXUIScaleX(BADGE_HEIGHT + 6);
	s_commRight = s_badgeLeft - GXUIScaleX(COMM_GAP);
	s_commLeft = s_commRight - width;
	window->winSetSize(width, height);
	placeInParent(window, s_commLeft, s_badgeTop);
	const Bool lit = s_commHovered || GXCommunicatorIsOpen();
	GXUIDrawKitButton(s_commLeft, s_badgeTop, width, height, lit);
	const Int iconH = GXUIScaleY(BADGE_HEIGHT - 12);
	const Int iconW = GXUIScaleX(BADGE_HEIGHT - 12);
	GXUIDrawChatBubble(s_commLeft + (width - iconW) / 2, s_badgeTop + (height - iconH) / 2, iconW, iconH, GXUIKitTextColor(lit));

	NGMP_OnlineServices_SocialInterface *social = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_SocialInterface>();
	const Int count = social != nullptr ? social->GetNumTotalNotifications() : 0;
	if (count > 0 && s_textTiny != nullptr)
	{
		UnicodeString number;
		number.format(L"%d", count > 99 ? 99 : count);
		const Int dotH = (std::max)(GXUIScaleY(14), textHeight(s_textTiny) + GXUIScaleY(2));
		const Int dotW = (std::max)(GXUIScaleX(14), textWidth(s_textTiny, number) + GXUIScaleX(4));
		const Int dotLeft = s_commLeft + width - dotW + GXUIScaleX(3);
		const Int dotTop = s_badgeTop - GXUIScaleY(3);
		GXUIDrawDisc(dotLeft, dotTop, dotW, dotH, GameMakeColor(214, 40, 57, 255));
		drawText(s_textTiny, number, dotLeft + (dotW - textWidth(s_textTiny, number)) / 2, dotTop + (dotH - textHeight(s_textTiny)) / 2, dotLeft + dotW + 8, GameMakeColor(255, 255, 255, 255));
	}
}

WindowMsgHandledType inputComm(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_MOUSE_ENTERING:
		s_commHovered = TRUE;
		return MSG_HANDLED;
	case GWM_MOUSE_LEAVING:
		s_commHovered = FALSE;
		return MSG_HANDLED;
	case GWM_LEFT_DOWN:
		if (s_displayName.empty())
		{
			return MSG_IGNORED;
		}
		GXUIPlayKitClick();
		return MSG_HANDLED;
	case GWM_LEFT_UP:
		if (s_displayName.empty())
		{
			return MSG_IGNORED;
		}
		closePanel();
		GXCommunicatorToggle(s_rightUnits, s_topUnits + BADGE_HEIGHT + 2);
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

} // namespace

// GeneralsX @feature Flux Build 05/12/2026 v1.5 layoutFile: the layout the badge sits on, for its centre-uniform transform (GXUiScale).
void GXUserSectionShow(GameWindow *parent, int rightUnits, int topUnits, const char *layoutFile)
{
	GXUISetLayout(layoutFile);
	if (parent == nullptr)
	{
		return;
	}

	// Windows left from an earlier screen went down with its layout, so only the strings are reused.
	GXCommunicatorShutdown();
	s_badge = nullptr;
	s_comm = nullptr;
	s_parent = parent;
	s_catcher = nullptr;
	s_panel = nullptr;
	s_hitCount = 0;
	freeString(s_textName);
	freeString(s_textRegular);
	freeString(s_textSmall);
	freeString(s_textTiny);

	s_rightUnits = rightUnits;
	s_topUnits = topUnits;
	s_badgeLeft = 0;
	s_commHovered = FALSE;
	s_displayName.clear();
	s_hovered = FALSE;
	const Int width = GXUIScaleX(BADGE_MAX_WIDTH);
	const Int height = GXUIScaleY(BADGE_HEIGHT);
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 parent-relative creation, and no input until someone is logged in (drawBadge/drawComm enable it)
	Int parentX = 0, parentY = 0;
	parent->winGetScreenPosition(&parentX, &parentY);
	const Int badgeX = GXUIPosX(rightUnits) - width;
	const Int commWidth = GXUIScaleX(BADGE_HEIGHT + 6);
	s_badge = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS | WIN_STATUS_NO_INPUT, badgeX - parentX, GXUIPosY(topUnits) - parentY, width, height, nullptr, nullptr);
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
	s_comm = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS | WIN_STATUS_NO_INPUT, badgeX - GXUIScaleX(COMM_GAP) - commWidth - parentX, GXUIPosY(topUnits) - parentY, commWidth, height, nullptr, nullptr);
	if (s_comm != nullptr)
	{
		s_comm->winSetInputFunc(inputComm);
		s_comm->winSetDrawFunc(drawComm);
	}
}

void GXUserSectionHide()
{
	closePanel();
	GXCommunicatorShutdown();
	if (s_comm != nullptr)
	{
		TheWindowManager->winDestroy(s_comm);
		s_comm = nullptr;
	}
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
	s_parent = nullptr;
}

// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224
int GXUserSectionBottom()
{
	if (s_badge == nullptr || s_badge->winIsHidden() || (s_parent != nullptr && s_parent->winIsHidden()))
	{
		return -1;
	}
	Int x = 0, y = 0, w = 0, h = 0;
	s_badge->winGetScreenPosition(&x, &y);
	s_badge->winGetSize(&w, &h);
	return y + h;
}

bool GXUserSectionPanelOpen()
{
	return s_panel != nullptr || GXCommunicatorIsOpen();
}

void GXUserSectionClosePanel()
{
	closePanel();
}

// GeneralsX @feature Flux Build 05/12/2026 v1.5 presence hook for the realtime workstream (see header)
bool GXPresenceSetStatus(GXPresenceChoice choice)
{
	// TODO(realtime workstream): send the status once Flux's protocol carries one. Online is what every client reports today.
	return choice == GXPRESENCE_ONLINE;
}
