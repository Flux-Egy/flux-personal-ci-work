// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 GO-style welcome dashboard (from GeneralsOnline genonline-client v2026.11, GPL)

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXWelcomePanel.h"
#include "GameClient/GXUIKit.h"
#include "GameClient/GXUIDraw.h"
#include "Common/NameKeyGenerator.h"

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

// 800x600 layout units: the content frame left of the button column (buttons start at x=581, header sits above y=81)
constexpr Int AREA_LEFT = 47;
constexpr Int AREA_TOP = 89;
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

Int titleRow()
{
	return GXUIScaleY(5) + GXUITextHeight(s_textTiny) + GXUIScaleY(5);
}

Int stripHeight()
{
	return GXUIScaleY(4) + GXUITextHeight(s_textBig) + GXUIScaleY(2) + GXUITextHeight(s_textTiny) + GXUIScaleY(5);
}

Int barHeight()
{
	return (std::max)(4, GXUIScaleY(6));
}

Int cardBlockHeight()
{
	return GXUITextHeight(s_textBig) + GXUIScaleY(4) + barHeight() + GXUIScaleY(4) + GXUITextHeight(s_textSmall);
}

Int cardHeight()
{
	return titleRow() + cardBlockHeight() + GXUIScaleY(8) + GXUITextHeight(s_textRegular) + GXUIScaleY(2) + GXUITextHeight(s_textTiny) + GXUIScaleY(6);
}

Int armyCellHeight()
{
	return GXUITextHeight(s_textSmall) + GXUIScaleY(2) + GXUITextHeight(s_textTiny) + GXUIScaleY(2) + (std::max)(2, GXUIScaleY(3)) + GXUIScaleY(5);
}

Int armiesHeight()
{
	return titleRow() + 3 * armyCellHeight();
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

void drawStrip(Int left, Int top, Int right, Int bottom)
{
	struct Cell { UnicodeString label; UnicodeString value; };
	std::vector<Cell> cells;
	const Int online = s_playersOnline > 0 ? s_playersOnline : motdPlayersOnline();
	if (online > 0) // you are online yourself: a 0 is a count that never came
	{
		Cell c; c.label = text("GUI:GOWelcomeOnline", L"ONLINE"); c.value.format(L"%d", online); cells.push_back(c);
	}
	if (GXPresence::Known())
	{
		Cell c; c.label = text("GUI:GOWelcomeFluxOnline", L"FLUX PLAYERS"); c.value.format(L"%d", GXPresence::Online()); cells.push_back(c);
		Cell q; q.label = text("GUI:GOWelcomeSearching", L"IN QUICKMATCH"); q.value.format(L"%d", GXPresence::QuickMatchTotal()); cells.push_back(q);
	}
	if (s_lobbyCount > 0) // GeneralsX @feature Flux Build 05/12/2026 v1.5 from the lobby list the screen fetches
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
	const Int pad = GXUIScaleX(4);
	for (size_t i = 0; i < cells.size(); ++i)
	{
		const Int l = left + (Int)i * (cellWidth + gap);
		panel(l, top, l + cellWidth, bottom, UnicodeString::TheEmptyString);
		const Int valueTop = top + GXUIScaleY(4);
		drawCentred(s_textBig, cells[i].value, l + pad, valueTop, l + cellWidth - pad, GameMakeColor(255, 255, 255, 255));
		drawCentred(s_textTiny, GXUIUpper(cells[i].label), l + pad, valueTop + GXUITextHeight(s_textBig) + GXUIScaleY(2), l + cellWidth - pad, GXUIColorMuted());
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
	// rank picture, as tall as the text beside it, square on the glass
	const Int blockTop = top + titleRow();
	const Int imageH = cardBlockHeight();
	const Int imageW = (Int)((Int64)imageH * GXUIScaleX(100) / (std::max)(1, GXUIScaleY(100)));
	const Int imageLeft = left + pad;
	if (const Image *image = rankImage(rankIndex, rankPoints))
	{
		TheDisplay->drawImage(image, imageLeft, blockTop, imageLeft + imageW, blockTop + imageH);
	}
	const Int textLeft = imageLeft + imageW + GXUIScaleX(12);
	const Int textRight = right - pad;
	AsciiString key;
	key.format("GUI:GSRank%d", rankIndex);
	Int y = blockTop;
	drawFit(s_textBig, text(key.str(), L"Private"), textLeft, y, textRight, GameMakeColor(255, 255, 255, 255));
	y += GXUITextHeight(s_textBig) + GXUIScaleY(4);

	// progress "x / y to <next rank>"
	const Int barWidth = textRight - textLeft;
	const Int barH = barHeight();
	TheDisplay->drawFillRect(textLeft, y, barWidth, barH, GameMakeColor(38, 52, 98, 235));
	UnicodeString progress;
	if (s_hasStats && TheRankPointValues != nullptr && rankIndex + 1 < MAX_RANKS)
	{
		const Int from = TheRankPointValues->m_ranks[rankIndex];
		const Int to = TheRankPointValues->m_ranks[rankIndex + 1];
		const Real fraction = to > from ? (std::min)(1.0f, (std::max)(0.0f, (Real)(rankPoints - from) / (Real)(to - from))) : 1.0f;
		TheDisplay->drawFillRect(textLeft, y, (Int)(barWidth * fraction), barH, GameMakeColor(186, 255, 12, 255));
		AsciiString nextKey;
		nextKey.format("GUI:GSRank%d", rankIndex + 1);
		progress.format(L"%d / %d %s %s", rankPoints, to, text("GUI:GOWelcomeProgressTo", L"to").str(), text(nextKey.str(), L"").str());
	}
	else if (s_hasStats)
	{
		TheDisplay->drawFillRect(textLeft, y, barWidth, barH, GameMakeColor(186, 255, 12, 255));
		progress.format(L"%d", rankPoints);
	}
	GXUIDrawFrame(GXUIColorLine(), textLeft, y, barWidth, barH);
	y += barH + GXUIScaleY(4);
	drawFit(s_textSmall, progress, textLeft, y, textRight, GXUIColorMuted());

	// RATING / MONTHLY / W / L / RANKED GAMES in one row under the picture (W / L used to have its own line,
	// which ran into this row)
	Int wins = 0, losses = 0;
	if (s_hasStats)
	{
		for (auto &kv : s_stats.wins) wins += (Int)kv.second;
		for (auto &kv : s_stats.losses) losses += (Int)kv.second;
	}
	UnicodeString values[4] = { UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-"), UnicodeString(L"-") };
	if (s_hasStats)
	{
		if (s_stats.elo_rating > 0) values[0].format(L"%d", s_stats.elo_rating);
		if (s_stats.monthly_elo_rating > 0) values[1].format(L"%d", s_stats.monthly_elo_rating); // GeneralsX @feature Flux Build 05/12/2026 v1.5 the monthly rating
		values[2].format(L"%d / %d", wins, losses);
		if (s_stats.elo_num_matches > 0) values[3].format(L"%d", s_stats.elo_num_matches);
	}
	const UnicodeString labels[4] = {
		text("GUI:GOProfileRating", L"RATING"), text("GUI:GOProfileMonthlyRating", L"MONTHLY"),
		text("GUI:GOWelcomeWinLoss", L"W / L"), text("GUI:GOProfileRankedGames", L"RANKED GAMES")
	};
	const Int column = (right - left - 2 * pad) / 4;
	const Int valueTop = blockTop + imageH + GXUIScaleY(8);
	for (Int i = 0; i < 4; ++i)
	{
		const Int cl = left + pad + i * column;
		drawCentred(s_textRegular, values[i], cl + GXUIScaleX(2), valueTop, cl + column - GXUIScaleX(2), GameMakeColor(255, 255, 255, 255));
		drawCentred(s_textTiny, GXUIUpper(labels[i]), cl + GXUIScaleX(2), valueTop + GXUITextHeight(s_textRegular) + GXUIScaleY(2), cl + column - GXUIScaleX(2), GXUIColorMuted());
	}
}

void drawArmies(Int left, Int top, Int right, Int bottom)
{
	panel(left, top, right, bottom, text("GUI:GOWelcomeTodayByArmy", L"Today by army"));
	const Int pad = GXUIScaleX(8);
	const Int gridTop = top + titleRow();
	const Int columns = 4;
	const Int cellW = (right - left - 2 * pad) / columns;
	const Int cellH = armyCellHeight();
	for (Int i = 0; i < ARMIES; ++i)
	{
		const Int cl = left + pad + (i % columns) * cellW;
		const Int ct = gridTop + (i / columns) * cellH;
		const Int cr = cl + cellW - GXUIScaleX(8);
		drawFit(s_textSmall, text(ARMY_NAMES[i].key, ARMY_NAMES[i].text), cl, ct, cr, GameMakeColor(255, 255, 255, 255));
		UnicodeString value = L"-";
		Real fraction = 0.0f;
		if (s_armyKnown)
		{
			const Int m = s_armyMatches[i], w = s_armyWins[i];
			fraction = m > 0 ? (Real)w / (Real)m : 0.0f;
			value.format(L"%d%% (%d/%d)", (Int)(100.0f * fraction), w, m);
		}
		const Int line = ct + GXUITextHeight(s_textSmall) + GXUIScaleY(2);
		drawFit(s_textTiny, value, cl, line, cr, GXUIColorMuted());
		const Int barY = line + GXUITextHeight(s_textTiny) + GXUIScaleY(2);
		const Int barW = cr - cl;
		const Int barH = (std::max)(2, GXUIScaleY(3));
		TheDisplay->drawFillRect(cl, barY, barW, barH, GameMakeColor(38, 52, 98, 235));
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
			Color color = GameMakeColor(245, 248, 255, 255);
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
	Int parentX = 0, parentY = 0;
	if (GameWindow *parent = window->winGetParent())
	{
		parent->winGetScreenPosition(&parentX, &parentY);
	}
	window->winSetPosition(left - parentX, y - parentY);
	window->winSetSize(right - left, bottom - y);

	// Header title ("Welcome to Generals Online, ...") already renders in WOLWelcomeMenu.wnd:StaticTextTitle above y=81;
	// only draw the fallback greeting here if StaticTextTitle is absent or hidden.
	GameWindow *titleWin = TheWindowManager ? TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY("WOLWelcomeMenu.wnd:StaticTextTitle")) : nullptr;
	if (titleWin == nullptr || titleWin->winIsHidden())
	{
		const UnicodeString welcome = text("GUI:GOWelcomeBack", L"Welcome back,");
		UnicodeString full;
		full.format(L"%s %s", welcome.str(), s_name.c_str());
		drawFit(s_textBig, full, left, y + GXUIScaleY(4), right, GameMakeColor(255, 255, 255, 255));
		y += GXUIScaleY(4) + GXUITextHeight(s_textBig) + GXUIScaleY(6); // GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 measured, not fixed
	}

	const Int gap = GXUIScaleY(6);
	const Int stripH = stripHeight();
	drawStrip(left, y, right, y + stripH);
	y += stripH + gap;
	const Int cardH = cardHeight();
	drawCard(left, y, right, y + cardH);
	y += cardH + gap;
	const Int armyH = armiesHeight();
	drawArmies(left, y, right, y + armyH);
	y += armyH + gap;
	if (bottom - y >= titleRow() + GXUITextHeight(s_textSmall) * 2) // the message gets the rest, when two lines fit
	{
		drawMotd(left, y, right, bottom);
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
	// Attach as newest child of WOLWelcomeMenuParent (drawn after GadgetParent's dark scrim so text stays full brightness,
	// while still staying behind popups/modals brought forward above WOLWelcomeMenuParent).
	GameWindow *parent = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY("WOLWelcomeMenu.wnd:WOLWelcomeMenuParent"));
	Int parentX = 0, parentY = 0;
	if (parent != nullptr)
	{
		parent->winGetScreenPosition(&parentX, &parentY);
	}
	const Int winLeft = GXUIPosX(AREA_LEFT);
	const Int winTop = GXUIPosY(AREA_TOP);
	s_window = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_INPUT | WIN_STATUS_NO_FOCUS,
		winLeft - parentX, winTop - parentY, GXUIPosX(AREA_RIGHT) - winLeft, GXUIPosY(AREA_BOTTOM) - winTop, nullptr, nullptr);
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
