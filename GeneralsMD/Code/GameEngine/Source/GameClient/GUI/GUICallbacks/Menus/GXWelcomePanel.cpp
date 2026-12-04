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

void drawStrip(Int left, Int top, Int right, Int bottom)
{
	struct Cell { UnicodeString label; UnicodeString value; };
	std::vector<Cell> cells;
	if (s_playersOnline >= 0)
	{
		Cell c; c.label = text("GUI:GOWelcomeOnline", L"ONLINE"); c.value.format(L"%d", s_playersOnline); cells.push_back(c);
	}
	if (GXPresence::Known())
	{
		Cell c; c.label = text("GUI:GOWelcomeFluxOnline", L"FLUX PLAYERS"); c.value.format(L"%d", GXPresence::Online()); cells.push_back(c);
		Cell q; q.label = text("GUI:GOWelcomeSearching", L"IN QUICKMATCH"); q.value.format(L"%d", GXPresence::QuickMatchTotal()); cells.push_back(q);
	}
	if (s_lobbyCount >= 0) // GeneralsX @feature Flux Build 05/12/2026 v1.5 from the lobby list the screen fetches every 30 s
	{
		Cell c; c.label = text("GUI:GOWelcomeLobbies", L"LOBBIES"); c.value.format(L"%d", s_lobbyCount); cells.push_back(c);
	}
	// IN MATCH / MATCHES TODAY: the service sends no count for them, so they are not shown.
	if (cells.empty())
	{
		return;
	}
	const Int gap = GXUIScaleX(6);
	const Int cellWidth = ((right - left) - gap * ((Int)cells.size() - 1)) / (Int)cells.size();
	for (size_t i = 0; i < cells.size(); ++i)
	{
		const Int l = left + (Int)i * (cellWidth + gap);
		panel(l, top, l + cellWidth, bottom, UnicodeString::TheEmptyString);
		const Int vw = GXUITextWidth(s_textBig, cells[i].value);
		GXUIDrawText(s_textBig, cells[i].value, l + (cellWidth - vw) / 2, top + GXUIScaleY(4), l + cellWidth, GameMakeColor(255, 255, 255, 255));
		const UnicodeString label = GXUIUpper(cells[i].label);
		const Int lw = GXUITextWidth(s_textTiny, label);
		GXUIDrawText(s_textTiny, label, l + (cellWidth - lw) / 2, bottom - GXUITextHeight(s_textTiny) - GXUIScaleY(4), l + cellWidth, GXUIColorMuted());
	}
}

void drawCard(Int left, Int top, Int right, Int bottom)
{
	panel(left, top, right, bottom, text("GUI:GOWelcomeYourCard", L"Your rank"));
	const Int pad = GXUIScaleX(10);
	Int rankIndex = 0, rankPoints = 0;
	if (s_hasStats && TheRankPointValues != nullptr)
	{
		rankPoints = CalculateRank(s_stats);
		while (rankIndex + 1 < MAX_RANKS && rankPoints >= TheRankPointValues->m_ranks[rankIndex + 1])
		{
			++rankIndex;
		}
	}
	// rank picture
	const Int imageSize = GXUIScaleY(88);
	const Int imageW = GXUIScaleX(88);
	const Int imageLeft = left + pad;
	const Int imageTop = top + GXUIScaleY(24);
	if (const Image *image = rankImage(rankIndex, rankPoints))
	{
		TheDisplay->drawImage(image, imageLeft, imageTop, imageLeft + imageW, imageTop + imageSize);
	}
	const Int textLeft = imageLeft + imageW + GXUIScaleX(12);
	AsciiString key;
	key.format("GUI:GSRank%d", rankIndex);
	Int y = imageTop;
	GXUIDrawText(s_textBig, text(key.str(), L"Private"), textLeft, y, right - pad, GameMakeColor(255, 255, 255, 255));
	y += GXUITextHeight(s_textBig) + GXUIScaleY(4);

	// progress "x / y to <next rank>"
	const Int barWidth = (right - pad) - textLeft;
	const Int barHeight = (std::max)(4, GXUIScaleY(6));
	TheDisplay->drawFillRect(textLeft, y, barWidth, barHeight, GameMakeColor(14, 18, 52, 255));
	UnicodeString progress;
	if (s_hasStats && TheRankPointValues != nullptr && rankIndex + 1 < MAX_RANKS)
	{
		const Int from = TheRankPointValues->m_ranks[rankIndex];
		const Int to = TheRankPointValues->m_ranks[rankIndex + 1];
		const Real fraction = to > from ? (std::min)(1.0f, (std::max)(0.0f, (Real)(rankPoints - from) / (Real)(to - from))) : 1.0f;
		TheDisplay->drawFillRect(textLeft, y, (Int)(barWidth * fraction), barHeight, GameMakeColor(186, 255, 12, 255));
		AsciiString nextKey;
		nextKey.format("GUI:GSRank%d", rankIndex + 1);
		progress.format(L"%d / %d %s %s", rankPoints, to, text("GUI:GOWelcomeProgressTo", L"to").str(), text(nextKey.str(), L"").str());
	}
	else if (s_hasStats)
	{
		TheDisplay->drawFillRect(textLeft, y, barWidth, barHeight, GameMakeColor(186, 255, 12, 255));
		progress.format(L"%d", rankPoints);
	}
	GXUIDrawFrame(GXUIColorLine(), textLeft, y, barWidth, barHeight);
	y += barHeight + GXUIScaleY(4);
	GXUIDrawText(s_textSmall, progress, textLeft, y, right - pad, GXUIColorMuted());
	y += GXUITextHeight(s_textSmall) + GXUIScaleY(6);

	// W / L
	Int wins = 0, losses = 0;
	if (s_hasStats)
	{
		for (auto &kv : s_stats.wins) wins += (Int)kv.second;
		for (auto &kv : s_stats.losses) losses += (Int)kv.second;
	}
	UnicodeString wl;
	if (s_hasStats) wl.format(L"%d  /  %d", wins, losses); else wl = L"-";
	GXUIDrawText(s_textRegular, text("GUI:GOWelcomeWinLoss", L"W / L"), textLeft, y, right - pad, GXUIColorMuted());
	GXUIDrawText(s_textRegular, wl, textLeft + GXUIScaleX(70), y, right - pad, GameMakeColor(255, 255, 255, 255));

	// RATING / MONTHLY / RANKED GAMES along the bottom of the card
	UnicodeString values[3] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (s_hasStats)
	{
		if (s_stats.elo_rating > 0) values[0].format(L"%d", s_stats.elo_rating);
		if (s_stats.elo_num_matches > 0) values[2].format(L"%d", s_stats.elo_num_matches);
		if (s_stats.monthly_elo_rating > 0) values[1].format(L"%d", s_stats.monthly_elo_rating); // GeneralsX @feature Flux Build 05/12/2026 v1.5 the monthly rating
	}
	const UnicodeString labels[3] = {
		text("GUI:GOProfileRating", L"RATING"), text("GUI:GOProfileMonthlyRating", L"MONTHLY"), text("GUI:GOProfileRankedGames", L"RANKED GAMES")
	};
	const Int column = (right - left - 2 * pad) / 3;
	const Int valueTop = bottom - GXUIScaleY(10) - GXUITextHeight(s_textRegular) - GXUITextHeight(s_textTiny);
	for (Int i = 0; i < 3; ++i)
	{
		const Int cl = left + pad + i * column;
		GXUIDrawText(s_textRegular, values[i], cl + (column - GXUITextWidth(s_textRegular, values[i])) / 2, valueTop, cl + column, GameMakeColor(255, 255, 255, 255));
		GXUIDrawText(s_textTiny, labels[i], cl + (column - GXUITextWidth(s_textTiny, labels[i])) / 2, valueTop + GXUITextHeight(s_textRegular) + GXUIScaleY(2), cl + column, GXUIColorMuted());
	}
}

void drawArmies(Int left, Int top, Int right, Int bottom)
{
	panel(left, top, right, bottom, text("GUI:GOWelcomeTodayByArmy", L"Today by army"));
	const Int pad = GXUIScaleX(8);
	const Int gridTop = top + GXUIScaleY(22);
	const Int columns = 4, rows = 3;
	const Int cellW = (right - left - 2 * pad) / columns;
	const Int cellH = (bottom - gridTop - GXUIScaleY(4)) / rows;
	for (Int i = 0; i < ARMIES; ++i)
	{
		const Int cl = left + pad + (i % columns) * cellW;
		const Int ct = gridTop + (i / columns) * cellH;
		GXUIDrawText(s_textSmall, text(ARMY_NAMES[i].key, ARMY_NAMES[i].text), cl, ct, cl + cellW - GXUIScaleX(6), GameMakeColor(255, 255, 255, 255));
		UnicodeString value = L"-";
		Real fraction = 0.0f;
		if (s_armyKnown)
		{
			const Int m = s_armyMatches[i], w = s_armyWins[i];
			fraction = m > 0 ? (Real)w / (Real)m : 0.0f;
			value.format(L"%d%% (%d/%d)", (Int)(100.0f * fraction), w, m);
		}
		const Int line = ct + GXUITextHeight(s_textSmall) + GXUIScaleY(2);
		GXUIDrawText(s_textTiny, value, cl, line, cl + cellW - GXUIScaleX(6), GXUIColorMuted());
		const Int barY = line + GXUITextHeight(s_textTiny) + GXUIScaleY(2);
		const Int barW = cellW - GXUIScaleX(12);
		const Int barH = (std::max)(2, GXUIScaleY(3));
		TheDisplay->drawFillRect(cl, barY, barW, barH, GameMakeColor(14, 18, 52, 255));
		TheDisplay->drawFillRect(cl, barY, (Int)(barW * fraction), barH, GameMakeColor(186, 255, 12, 255));
	}
}

unsigned grabByte(const char *s)
{
	auto hex = [](char c) -> unsigned { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; if (c >= 'A' && c <= 'F') return c - 'A' + 10; return 0; };
	return hex(s[0]) * 16 + hex(s[1]);
}

struct MotdLine { UnicodeString text; Color color; Int height; };
std::vector<MotdLine> s_motdLines;
Int s_motdTotal = 0;
Int s_motdWidth = -1;
std::string s_motdKey;

void drawMotd(Int left, Int top, Int right, Int bottom)
{
	panel(left, top, right, bottom, text("GUI:GOWelcomeMotd", L"Message of the day"));
	NGMP_OnlineServicesManager *manager = NGMP_OnlineServicesManager::GetInstance();
	const std::string motdText = manager == nullptr ? std::string() : manager->GetMOTD();
	const Int pad = GXUIScaleX(10);
	const Int viewTop = top + GXUIScaleY(22);
	const Int viewBottom = bottom - GXUIScaleY(6);
	const Int width = right - left - 2 * pad;

	// Parsed and wrapped only when the message, the suffix or the width changed (not every frame).
	std::string key = motdText;
	key.push_back('\1');
	key += std::string(s_motdSuffix.isEmpty() ? "" : to_utf8(std::wstring(s_motdSuffix.str())));
	if (key != s_motdKey || width != s_motdWidth)
	{
		s_motdKey = key;
		s_motdWidth = width;
		s_motdLines.clear();
		s_motdTotal = 0;
		AsciiString motd(motdText.c_str());
		AsciiString raw;
		while (motd.nextToken(&raw, "\n"))
		{
			if (raw.getLength() > 0 && raw.getCharAt(raw.getLength() - 1) == '\r') raw.removeLastChar();
			raw.trim();
			Color color = GameMakeColor(220, 224, 240, 255);
			if (raw.startsWith("\\\\"))
			{
				const AsciiString rest(raw.str() + 1); // a temporary: assigning raw.str()+n to raw overlaps itself
				raw = rest;
			}
			else if (raw.startsWith("\\") && raw.getLength() > 9)
			{
				color = GameMakeColor(grabByte(raw.str() + 3), grabByte(raw.str() + 5), grabByte(raw.str() + 7), grabByte(raw.str() + 1));
				const AsciiString rest(raw.str() + 9);
				raw = rest;
			}
			MotdLine l;
			l.text = UnicodeString(MultiByteToWideCharSingleLine(raw.str()).c_str());
			if (strstr(raw.str(), "player(s) online") != nullptr)
			{
				l.text.concat(s_motdSuffix);
			}
			if (l.text.isEmpty()) l.text = L" ";
			l.color = color;
			l.height = GXUIDrawWrapped(s_textSmall, l.text, 0, 0, width, color, FALSE) + GXUIScaleY(2);
			s_motdTotal += l.height;
			s_motdLines.push_back(l);
		}
	}
	if (s_motdLines.empty())
	{
		return;
	}
	// A long message scrolls by itself (the panel takes no input); a short one stays put.
	const Int viewHeight = viewBottom - viewTop;
	Int offset = 0;
	if (s_motdTotal > viewHeight)
	{
		const Int cycle = s_motdTotal + viewHeight / 2;
		const Int ms = (Int)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - s_shownAt).count();
		const Int pause = 3000;
		offset = ms < pause ? 0 : ((ms - pause) / 40) % cycle;
	}
	Int y = viewTop - offset;
	for (const MotdLine &l : s_motdLines)
	{
		if (y >= viewTop && y + l.height <= viewBottom)
		{
			GXUIDrawWrapped(s_textSmall, l.text, left + pad, y, width, l.color, TRUE);
		}
		y += l.height;
	}
}

void drawPanel(GameWindow *window, WinInstanceData *)
{
	if (s_textBig == nullptr)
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
	const Int left = GXUIPosX(AREA_LEFT);
	const Int right = GXUIPosX(AREA_RIGHT);
	Int y = GXUIPosY(AREA_TOP);
	const Int bottom = GXUIPosY(AREA_BOTTOM);
	window->winSetPosition(left, y);
	window->winSetSize(right - left, bottom - y);

	// header
	const UnicodeString welcome = text("GUI:GOWelcomeBack", L"Welcome back,");
	UnicodeString full;
	full.format(L"%s %s", welcome.str(), s_name.c_str());
	GXUIDrawText(s_textBig, full, left, y + GXUIScaleY(4), right, GameMakeColor(255, 255, 255, 255));
	y += GXUIScaleY(34);

	const Int gap = GXUIScaleY(6);
	const Int stripH = GXUIScaleY(40);
	drawStrip(left, y, right, y + stripH);
	y += stripH + gap;
	const Int cardH = GXUIScaleY(132);
	drawCard(left, y, right, y + cardH);
	y += cardH + gap;
	const Int armyH = GXUIScaleY(124);
	drawArmies(left, y, right, y + armyH);
	y += armyH + gap;
	drawMotd(left, y, right, bottom);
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
