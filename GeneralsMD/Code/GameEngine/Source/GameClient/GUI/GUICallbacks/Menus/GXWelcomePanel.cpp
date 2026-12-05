// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 GO-style welcome dashboard (from GeneralsOnline genonline-client v2026.11, GPL)

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXWelcomePanel.h"
#include "GameClient/GXUIKit.h"
#include "GameClient/GXUIDraw.h"

#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Image.h"
#include "GameNetwork/RankPointValue.h"
#include "GameNetwork/GameSpy/ThreadUtils.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"
#include "GameNetwork/GeneralsOnline/NGMP_interfaces.h"
#include "GameNetwork/GeneralsOnline/NGMP_include.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_Init.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_StatsInterface.h"
#include "GameNetwork/GeneralsOnline/GXPresence.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace
{

// 800x600 layout units: the content frame left of the button column (buttons start at x=581, header sits above y=41)
constexpr Int AREA_LEFT = 47;
constexpr Int AREA_TOP = 44;
constexpr Int AREA_RIGHT = 570;
constexpr Int AREA_BOTTOM = 555;
constexpr Int ARMIES = 12;
// GeneralsX @tweak Flux Build 05/12/2026 v1.5 the layout whose centre-uniform transform places the panel (lines up with the right-column buttons)
constexpr const char *WELCOME_LAYOUT = "Menus/WOLWelcomeMenu.wnd";

typedef std::chrono::steady_clock Clock;

GameWindow *s_window = nullptr;
DisplayString *s_textBig = nullptr;
DisplayString *s_textRegular = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;

Int s_playersOnline = -1;
Int s_lobbyCount = -1; // GeneralsX @feature Flux Build 05/12/2026 v1.5 open lobbies this client can see (-1: not fetched yet)
UnicodeString s_motdSuffix;

// cached stats, refreshed about once a second
Clock::time_point s_nextRefresh;
Clock::time_point s_shownAt;
Bool s_hasStats = FALSE;
PSPlayerStats s_stats;
std::wstring s_name;

// today's per-army numbers (one request per show; the reply may arrive after Hide, it only writes these)
Bool s_armyKnown = FALSE;
Int s_armyWins[ARMIES];
Int s_armyMatches[ARMIES];

const char *const RANK_IMAGE_NAMES[] = { "Private", "Corporal", "Sergeant", "Lieutenant", "Captain", "Major", "Colonel", "General", "Brigadier", "Commander" };

struct ArmySpec { const char *key; const WideChar *text; };
const ArmySpec ARMY_NAMES[ARMIES] = {
	{ "GUI:GOArmyUSA", L"USA" }, { "GUI:GOArmyChina", L"China" }, { "GUI:GOArmyGLA", L"GLA" },
	{ "GUI:GOArmySuperWeapon", L"USA Superweapon" }, { "GUI:GOArmyLaser", L"USA Laser" }, { "GUI:GOArmyAirForce", L"USA Air Force" },
	{ "GUI:GOArmyTank", L"China Tank" }, { "GUI:GOArmyInfantry", L"China Infantry" }, { "GUI:GOArmyNuke", L"China Nuke" },
	{ "GUI:GOArmyToxin", L"GLA Toxin" }, { "GUI:GOArmyDemolition", L"GLA Demolition" }, { "GUI:GOArmyStealth", L"GLA Stealth" },
};

UnicodeString text(const char *key, const WideChar *fallback)
{
	return TheGameText->FETCH_OR_SUBSTITUTE(key, fallback);
}

void freeStrings()
{
	GXUIFreeString(s_textBig);
	GXUIFreeString(s_textRegular);
	GXUIFreeString(s_textSmall);
	GXUIFreeString(s_textTiny);
}

void refresh()
{
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	NGMP_OnlineServices_StatsInterface *stats = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_StatsInterface>();
	s_name = (auth != nullptr && auth->IsLoggedIn()) ? auth->GetDisplayNameW() : std::wstring();
	s_hasStats = auth != nullptr && stats != nullptr && stats->getPlayerStatsFromCache(auth->GetUserID(), &s_stats);
}

void panel(Int left, Int top, Int right, Int bottom, const UnicodeString &title)
{
	TheDisplay->drawFillRect(left, top, right - left, bottom - top, GXUIColorPanelFill());
	GXUIDrawFrame(GXUIColorLine(), left, top, right - left, bottom - top);
	if (!title.isEmpty())
	{
		GXUIDrawText(s_textTiny, GXUIUpper(title), left + GXUIScaleX(8), top + GXUIScaleY(5), right - GXUIScaleX(8), GXUIColorMuted());
	}
}

const Image *rankImage(Int rank, Int rankPoints)
{
	if (TheMappedImageCollection == nullptr)
	{
		return nullptr;
	}
	if (rankPoints <= 0 || rank < 0 || rank >= MAX_RANKS)
	{
		return TheMappedImageCollection->findImageByName("NewPlayer");
	}
	// The favourite side: the army with the most games (same pictures the player info popup uses).
	Int best = -1, bestGames = -1;
	for (auto &kv : s_stats.wins)
	{
		const Int games = (Int)kv.second + (Int)(s_stats.losses.count(kv.first) ? s_stats.losses[kv.first] : 0);
		if (games > bestGames) { bestGames = games; best = kv.first; }
	}
	const char *side = "_USA";
	if (best == 1 || best == 6 || best == 7 || best == 8) side = "_China";
	else if (best == 2 || best == 9 || best == 10 || best == 11) side = "_GLA";
	AsciiString name;
	name.format("Rank_%s%s", RANK_IMAGE_NAMES[rank], side);
	if (rank == 0)
	{
		name = "Rank";
	}
	const Image *image = TheMappedImageCollection->findImageByName(name);
	return image != nullptr ? image : TheMappedImageCollection->findImageByName("NewPlayer");
}

// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 every row is as tall as its measured text (the fixed heights let numbers run into their labels
// on the phone), and text that does not fit its cell ends in "..." instead of being cut.
UnicodeString fit(DisplayString *string, const UnicodeString &value, Int width)
{
	if (width <= 0 || GXUITextWidth(string, value) <= width)
	{
		return value;
	}
	const UnicodeString dots(L"...");
	std::wstring text(value.str());
	while (!text.empty())
	{
		text.pop_back();
		UnicodeString candidate(text.c_str());
		candidate.concat(dots);
		if (GXUITextWidth(string, candidate) <= width)
		{
			return candidate;
		}
	}
	return UnicodeString::TheEmptyString;
}

void drawFit(DisplayString *string, const UnicodeString &value, Int x, Int y, Int right, Color color)
{
	GXUIDrawText(string, fit(string, value, right - x), x, y, right + 1, color);
}

void drawCentred(DisplayString *string, const UnicodeString &value, Int left, Int y, Int right, Color color)
{
	const UnicodeString shown = fit(string, value, right - left);
	GXUIDrawText(string, shown, left + ((right - left) - GXUITextWidth(string, shown)) / 2, y, right + 1, color);
}

// "N player(s) online" from the message of the day: the service has no other count of everyone online.
Int motdPlayersOnline()
{
	NGMP_OnlineServicesManager *manager = NGMP_OnlineServicesManager::GetInstance();
	if (manager == nullptr)
	{
		return -1;
	}
	const std::string motd = manager->GetMOTD();
	const size_t at = motd.find("player(s) online");
	if (at == std::string::npos)
	{
		return -1;
	}
	size_t end = at;
	while (end > 0 && motd[end - 1] == ' ') --end;
	size_t begin = end;
	while (begin > 0 && motd[begin - 1] >= '0' && motd[begin - 1] <= '9') --begin;
	if (begin == end)
	{
		return -1;
	}
	return atoi(motd.substr(begin, end - begin).c_str());
}

// GeneralsX @feature Flux Build 05/12/2026 v1.5 12225 1:1 with the PC client (GenOnlineWelcomeMenu.cpp drawCounts / drawRankCard,
// genonline-client v2026.11, GPL): the layout (WOLWelcomeMenu.wnd, the PC client's GenOnlineWelcomeMenu.wnd) holds the title,
// the per-army grid and the message of the day; this panel draws the two windows the PC client draws by code, the counts
// row (StaticTextNumPlayersOnline) and the rank card (RankCard), into the rects the layout gives them.
const Color kWhite = GameMakeColor(255, 255, 255, 255);

Bool windowRect(const char *name, Int &left, Int &top, Int &right, Int &bottom)
{
	GameWindow *window = TheWindowManager != nullptr ? TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY(name)) : nullptr;
	if (window == nullptr)
	{
		return FALSE;
	}
	Int w = 0, h = 0;
	window->winGetScreenPosition(&left, &top);
	window->winGetSize(&w, &h);
	right = left + w;
	bottom = top + h;
	return w > 0 && h > 0;
}

void cardFrame(Int left, Int top, Int right, Int bottom)
{
	TheDisplay->drawFillRect(left, top, right - left, bottom - top, GameMakeColor(5, 7, 15, 242));
	GXUIDrawFrame(GXUIColorLine(), left, top, right - left, bottom - top);
}

// A text centred on the line between top and bottom (GenOnlineMiniProfile drawText).
void drawMiddle(DisplayString *string, const UnicodeString &value, Int x, Int top, Int bottom, Int limit, Color color)
{
	const UnicodeString shown = fit(string, value, limit - x);
	GXUIDrawText(string, shown, x, top + (bottom - top - GXUITextHeight(string)) / 2, limit + 1, color);
}

void drawStrip(Int left, Int top, Int right, Int bottom)
{
	cardFrame(left, top, right, bottom);
	// The PC client draws its logo at the left end of the row; Flux draws no GeneralsOnline art, so the four cells take the row.
	const Int padding = GXUIScaleX(8);
	const Int online = s_playersOnline > 0 ? s_playersOnline : motdPlayersOnline();
	// The current service sends no count of the players in a match or of today's matches: "-", as the PC client shows a count it lacks.
	const Int counts[4] = { online > 0 ? online : -1, s_lobbyCount, -1, -1 };
	const UnicodeString labels[4] = {
		text("GUI:GOWelcomeOnline", L"ONLINE"), text("GUI:GOWelcomeLobbies", L"LOBBIES"),
		text("GUI:GOWelcomeInMatch", L"IN MATCH"), text("GUI:GOWelcomeMatchesToday", L"MATCHES TODAY") };
	const Int cell = (right - left - 2 * padding) / 4;
	const Int valueH = GXUITextHeight(s_textRegular);
	const Int labelH = GXUITextHeight(s_textTiny);
	const Int y = top + (bottom - top - valueH - labelH) / 2;
	for (Int i = 0; i < 4; ++i)
	{
		const Int cl = left + padding + i * cell;
		UnicodeString value(L"-");
		if (counts[i] >= 0)
		{
			value.format(L"%d", counts[i]);
		}
		drawCentred(s_textRegular, value, cl, y, cl + cell, kWhite);
		drawCentred(s_textTiny, GXUIUpper(labels[i]), cl, y + valueH, cl + cell, GXUIColorMuted());
	}
}

void drawCard(Int left, Int top, Int right, Int bottom)
{
	cardFrame(left, top, right, bottom);
	const Int padding = GXUIScaleX(8);
	const Int persona = GXUIScaleY(40);
	const Int gap = GXUIScaleY(4);
	Int rankIndex = 0, rankPoints = 0;
	if (s_hasStats && TheRankPointValues != nullptr)
	{
		rankPoints = CalculateRank(s_stats);
		while (rankIndex + 1 < MAX_RANKS && rankPoints >= TheRankPointValues->m_ranks[rankIndex + 1])
		{
			++rankIndex;
		}
	}
	if (const Image *image = rankImage(rankIndex, rankPoints))
	{
		TheDisplay->drawImage(image, left + padding, top + padding, left + padding + persona, top + padding + persona);
	}

	// the rank and the way to the next one beside the persona
	const Int textLeft = left + padding + persona + GXUIScaleX(8);
	const Int textRight = right - padding;
	AsciiString key;
	key.format("GUI:GSRank%d", rankIndex);
	Int y = top + padding;
	drawFit(s_textRegular, text(key.str(), L"Private"), textLeft, y, textRight, kWhite);
	y += GXUITextHeight(s_textRegular) + gap;
	const Int barH = (std::max)(4, GXUIScaleY(6));
	TheDisplay->drawFillRect(textLeft, y, textRight - textLeft, barH, GameMakeColor(5, 7, 15, 255));
	UnicodeString progress;
	if (s_hasStats && TheRankPointValues != nullptr && rankIndex + 1 < MAX_RANKS)
	{
		const Int from = TheRankPointValues->m_ranks[rankIndex];
		const Int to = TheRankPointValues->m_ranks[rankIndex + 1];
		const Real fraction = to > from ? (std::min)(1.0f, (std::max)(0.0f, (Real)(rankPoints - from) / (Real)(to - from))) : 1.0f;
		const Int fill = (Int)((textRight - textLeft) * fraction);
		if (fill > 0)
		{
			TheDisplay->drawFillRect(textLeft, y, fill, barH, GameMakeColor(186, 255, 12, 255));
		}
		AsciiString nextKey;
		nextKey.format("GUI:GSRank%d", rankIndex + 1);
		progress.format(L"%d / %d %s %s", rankPoints - from, to - from, text("GUI:GOWelcomeProgressTo", L"to").str(), text(nextKey.str(), L"").str());
	}
	GXUIDrawFrame(GXUIColorLine(), textLeft, y, textRight - textLeft, barH);
	y += barH + gap;

	// the record at the right end of the progress line, the progress text clipped short of it
	Int wins = 0, losses = 0, dropped = 0;
	if (s_hasStats)
	{
		for (auto &kv : s_stats.wins) wins += (Int)kv.second;
		for (auto &kv : s_stats.losses) losses += (Int)kv.second;
		for (auto &kv : s_stats.discons) dropped += (Int)kv.second;
		for (auto &kv : s_stats.desyncs) dropped += (Int)kv.second;
	}
	UnicodeString record;
	record.format(L"%d W  %d L", wins, losses);
	if (dropped > 0)
	{
		UnicodeString d;
		d.format(L"  %d D", dropped);
		record.concat(d);
	}
	const Int recordLeft = (std::max)(textLeft, textRight - GXUITextWidth(s_textSmall, record));
	drawFit(s_textSmall, progress, textLeft, y, recordLeft - GXUIScaleX(8), GXUIColorMuted());
	GXUIDrawText(s_textSmall, record, recordLeft, y, textRight + 1, kWhite);
	y = (std::max)(y + GXUITextHeight(s_textSmall), top + padding + persona) + gap;

	// RATING / MONTHLY / RANKED GAMES (the PC client's 2026.11.0-rc.5 card)
	UnicodeString values[3] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (s_hasStats)
	{
		values[0].format(L"%d", s_stats.elo_rating);
		values[1].format(L"%d", s_stats.monthly_elo_rating);
		values[2].format(L"%d", s_stats.elo_num_matches);
	}
	const UnicodeString labels[3] = {
		text("GUI:GOProfileRating", L"RATING"), text("GUI:GOProfileMonthlyRating", L"MONTHLY"), text("GUI:GOProfileRankedGames", L"RANKED GAMES") };
	const Int middle = y + GXUIScaleY(16);
	const Int under = middle + GXUIScaleY(10);
	const Int column = (right - left) / 3;
	for (Int i = 0; i < 3; ++i)
	{
		const Int cl = left + i * column;
		const UnicodeString v = fit(s_textRegular, values[i], column);
		const UnicodeString l = fit(s_textTiny, GXUIUpper(labels[i]), column);
		drawMiddle(s_textRegular, v, cl + (column - GXUITextWidth(s_textRegular, v)) / 2, y, middle, cl + column, kWhite);
		drawMiddle(s_textTiny, l, cl + (column - GXUITextWidth(s_textTiny, l)) / 2, middle, under, cl + column, GXUIColorMuted());
	}
}

void drawPanel(GameWindow *window, WinInstanceData *)
{
	if (s_textRegular == nullptr)
	{
		return;
	}
	const Clock::time_point now = Clock::now();
	if (now >= s_nextRefresh)
	{
		refresh();
		s_nextRefresh = now + std::chrono::seconds(1);
	}
	GXUISetLayout(WELCOME_LAYOUT);
	Int l, t, r, b;
	if (windowRect("WOLWelcomeMenu.wnd:StaticTextNumPlayersOnline", l, t, r, b))
	{
		drawStrip(l, t, r, b);
	}
	if (windowRect("WOLWelcomeMenu.wnd:RankCard", l, t, r, b))
	{
		drawCard(l, t, r, b);
	}
}

} // namespace

void GXWelcomePanelSetLobbies(Int lobbies) // GeneralsX @feature Flux Build 05/12/2026 v1.5
{
	s_lobbyCount = lobbies;
}

void GXWelcomePanelSetPlayers(Int playersOnline, const UnicodeString &motdSuffix)
{
	s_playersOnline = playersOnline;
	s_motdSuffix = motdSuffix;
}

void GXWelcomePanelHide()
{
	if (s_window != nullptr && TheWindowManager != nullptr)
	{
		TheWindowManager->winDestroy(s_window);
	}
	s_window = nullptr;
	freeStrings();
}

void GXWelcomePanelShow()
{
	GXWelcomePanelHide();
	GXUISetLayout(WELCOME_LAYOUT);
	if (TheWindowManager == nullptr || TheDisplay == nullptr)
	{
		return;
	}
	s_shownAt = Clock::now();
	s_motdKey.clear();
	s_motdWidth = -1;
	s_nextRefresh = Clock::time_point();
	s_hasStats = FALSE;
	s_armyKnown = FALSE;
	// top-level, draw only: the layout's buttons keep their taps, and nothing of the layout is drawn over it
	GameWindow *parent = nullptr;
	s_window = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_INPUT | WIN_STATUS_NO_FOCUS,
		GXUIPosX(AREA_LEFT), GXUIPosY(AREA_TOP), GXUIPosX(AREA_RIGHT) - GXUIPosX(AREA_LEFT), GXUIPosY(AREA_BOTTOM) - GXUIPosY(AREA_TOP), nullptr, nullptr);
	if (s_window == nullptr)
	{
		return;
	}
	s_textBig = GXUINewString(16, TRUE);
	s_textRegular = GXUINewString(13, TRUE);
	s_textSmall = GXUINewString(11, FALSE);
	s_textTiny = GXUINewString(9, FALSE);
	s_window->winSetDrawFunc(drawPanel);

	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	NGMP_OnlineServices_StatsInterface *stats = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_StatsInterface>();
	if (auth != nullptr && stats != nullptr)
	{
		stats->findPlayerStatsByID(auth->GetUserID(), [](bool, PSPlayerStats) {}, EStatsRequestPolicy::RESPECT_CACHE_ALLOW_REQUEST);
	}
	if (stats != nullptr)
	{
		stats->GetGlobalStats([](GlobalStats globalStats)
			{
				Bool any = FALSE;
				for (Int i = 0; i < ARMIES; ++i)
				{
					s_armyWins[i] = globalStats.wins.count(i) ? (Int)globalStats.wins[i] : 0;
					s_armyMatches[i] = globalStats.matches.count(i) ? (Int)globalStats.matches[i] : 0;
					any = any || s_armyMatches[i] > 0 || globalStats.matches.count(i) > 0;
				}
				s_armyKnown = any;
			});
	}
}
