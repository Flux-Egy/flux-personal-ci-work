/*
**	Command & Conquer Generals(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////
// FILE: LobbyUtils.cpp
// Author: Matthew D. Campbell, Sept 2002
// Description: GameSpy lobby utils
///////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/GameEngine.h"
#include "Common/MultiplayerSettings.h"
#include "Common/PlayerTemplate.h"
#include "Common/version.h"
#include "GameClient/AnimateWindowManager.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/Image.h"
#include "GameClient/Shell.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameText.h"
#include "GameClient/MapUtil.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpyOverlay.h"

#include "GameClient/LanguageFilter.h"
#include "GameNetwork/GameSpy/BuddyDefs.h"
#include "GameNetwork/GameSpy/LadderDefs.h"
#include "GameNetwork/GameSpy/LobbyUtils.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/PeerThread.h"
#include "GameNetwork/GameSpy/PersistentStorageDefs.h"
#include "GameNetwork/GameSpy/GSConfig.h"

#include "Common/STLTypedefs.h"
// GeneralsX @bugfix GameSpy 13/07/2026 GENERALS_ONLINE is only defined for
// the GeneralsMD (Zero Hour) target's CMakeLists.txt -- these headers only
// exist under GeneralsMD/Code/GameEngine/Include/, so an unconditional
// include here breaks the base Generals target, which shares this .cpp via
// Core/. Match the existing #if defined(GENERALS_ONLINE) guard below that
// already wraps everything that actually uses these headers.
#if defined(GENERALS_ONLINE)
#include "GameNetwork/GeneralsOnline/NGMP_interfaces.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_LobbyInterface.h"
#endif


// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
// Note: if you add more columns, you must modify the .wnd files and change the listbox properties (yuck!)

// TODO_NGMP: We probably need to modify this in the WND... they set the width for observer to 0, for now we dont show ping, but we should show box
#if defined(GENERALS_ONLINE)
enum {
	COLUMN_NAME = 0,
	COLUMN_MAP,
	COLUMN_LADDER,
	COLUMN_NUMPLAYERS,
	COLUMN_PASSWORD,
	COLUMN_OBSERVER,
  COLUMN_USE_STATS,
  COLUMN_PING
};
#else
enum {
	COLUMN_NAME = 0,
	COLUMN_MAP,
	COLUMN_LADDER,
	COLUMN_NUMPLAYERS,
	COLUMN_PASSWORD,
	COLUMN_OBSERVER,
#if !RTS_GENERALS
  COLUMN_USE_STATS,
#endif
	COLUMN_PING,
};
#endif

// ---------------------------------------------------------------------------
// row entry animation
// ---------------------------------------------------------------------------

static std::map<int, GameRowAnim> g_gameListAnim;

// initialize the smoothed index for this lobbyID
static float UpdateAndGetGameRowIndex(int lobbyID, float logicalIndex)
{
    GameRowAnim& anim = g_gameListAnim[lobbyID];

    if (!anim.alive)
    {
        // start slightly below, then glide into place
        anim.currentIndex = logicalIndex + 2.f;
        anim.targetIndex  = logicalIndex;
        anim.alive        = true;
    }
    else
    {
        anim.targetIndex = logicalIndex;
    }

    // how fast to snap into place
    const float t = 0.2f; 

    float delta = anim.targetIndex - anim.currentIndex;
    anim.currentIndex += delta * t;

    return anim.currentIndex;
}

static NameKeyType buttonSortAlphaID = NAMEKEY_INVALID;
static NameKeyType buttonSortPingID = NAMEKEY_INVALID;
static NameKeyType buttonSortBuddiesID = NAMEKEY_INVALID;
static NameKeyType windowSortAlphaID = NAMEKEY_INVALID;
static NameKeyType windowSortPingID = NAMEKEY_INVALID;
static NameKeyType windowSortBuddiesID = NAMEKEY_INVALID;

static GameWindow *buttonSortAlpha = nullptr;
static GameWindow *buttonSortPing = nullptr;
static GameWindow *buttonSortBuddies = nullptr;
static GameWindow *windowSortAlpha = nullptr;
static GameWindow *windowSortPing = nullptr;
static GameWindow *windowSortBuddies = nullptr;

// GeneralsX @feature Flux Build 04/12/2026 v1.5 The game list starts newest first like GO, the order a third header click returns to (from GeneralsOnline genonline-client v2026.11, GPL)
static GameSortType theGameSortType = GAMESORT_AGE_ASCENDING;
static Bool sortBuddies = TRUE;

#if defined(GENERALS_ONLINE)
// GeneralsX @feature Flux Build 04/12/2026 v1.5 Header cells over the game list columns, a sorting push button cycles ascending, descending, newest first (from GeneralsOnline genonline-client v2026.11, GPL)
struct GameListHeader
{
	const char *name;
	Int column;
	Bool sorts;
	GameSortType ascending;
	GameSortType descending;
	const char *label;
	const WideChar *text;
};

static const GameListHeader gameListHeaders[] =
{
	{ "WOLCustomLobby.wnd:ButtonHeaderName", COLUMN_NAME, TRUE, GAMESORT_ALPHA_ASCENDING, GAMESORT_ALPHA_DESCENDING, "GUI:GOHeaderName", L"Name" },
	{ "WOLCustomLobby.wnd:ButtonHeaderMap", COLUMN_MAP, TRUE, GAMESORT_MAP_ASCENDING, GAMESORT_MAP_DESCENDING, "GUI:GOHeaderMap", L"Map" },
	{ "WOLCustomLobby.wnd:ButtonHeaderPlayers", COLUMN_NUMPLAYERS, TRUE, GAMESORT_PLAYERS_ASCENDING, GAMESORT_PLAYERS_DESCENDING, "GUI:GOHeaderPlayers", L"Players" },
	{ "WOLCustomLobby.wnd:StaticTextHeaderLock", COLUMN_PASSWORD, FALSE, GAMESORT_AGE_ASCENDING, GAMESORT_AGE_ASCENDING, nullptr, nullptr },
	{ "WOLCustomLobby.wnd:ButtonHeaderPing", COLUMN_PING, TRUE, GAMESORT_PING_ASCENDING, GAMESORT_PING_DESCENDING, "GUI:GOHeaderPing", L"Ping" },
};
static const Int GAME_LIST_HEADER_COUNT = (Int)(sizeof(gameListHeaders) / sizeof(gameListHeaders[0]));

static NameKeyType gameListHeaderIDs[sizeof(gameListHeaders) / sizeof(gameListHeaders[0])];
static GameWindow *gameListHeaderWindows[sizeof(gameListHeaders) / sizeof(gameListHeaders[0])];
static GameWindow *windowHeaderArrow = nullptr;

// Move a window to a screen position inside its parent.
static void setScreenPosition(GameWindow *window, Int x, Int y)
{
	Int parentX = 0;
	Int parentY = 0;
	GameWindow *parentWindow = window->winGetParent();
	if (parentWindow != nullptr)
		parentWindow->winGetScreenPosition(&parentX, &parentY);
	window->winSetPosition(x - parentX, y - parentY);
}

// The header cell that currently sorts the list, or -1.
static Int activeSortHeader()
{
	for (Int i = 0; i < GAME_LIST_HEADER_COUNT; ++i)
	{
		const GameListHeader &header = gameListHeaders[i];
		if (gameListHeaderWindows[i] != nullptr && header.sorts && (theGameSortType == header.ascending || theGameSortType == header.descending))
			return i;
	}
	return -1;
}

// Snap the header cells onto the list columns as the engine sized them.
static void alignGameListHeaders(GameWindow *list)
{
	if (list == nullptr)
		return;

	Int listX, listY;
	list->winGetScreenPosition(&listX, &listY);
	const Int columns = GadgetListBoxGetNumColumns(list);
	for (Int i = 0; i < GAME_LIST_HEADER_COUNT; ++i)
	{
		GameWindow *cell = gameListHeaderWindows[i];
		if (cell == nullptr)
			continue;

		// A cell spans the columns up to the next cell, so the header bar has no gaps over unlabelled columns.
		const Int column = gameListHeaders[i].column;
		const Int nextColumn = (i + 1 < GAME_LIST_HEADER_COUNT) ? gameListHeaders[i + 1].column : columns;
		Int width = 0;
		for (Int c = column; c < nextColumn && c < columns; ++c)
			width += GadgetListBoxGetColumnWidth(list, c);
		if (width <= 0)
		{
			cell->winHide(TRUE);
			continue;
		}

		Int left = 0;
		for (Int c = 0; c < column; ++c)
			left += GadgetListBoxGetColumnWidth(list, c);

		Int cellX, cellY, cellWidth, cellHeight;
		cell->winGetScreenPosition(&cellX, &cellY);
		cell->winGetSize(&cellWidth, &cellHeight);
		setScreenPosition(cell, listX + left, cellY);
		cell->winSetSize(width, cellHeight);
	}

	// The corner cell covers the scroll bar column from the last list column to the list edge.
	GameWindow *corner = TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY("WOLCustomLobby.wnd:StaticTextHeaderCorner"));
	if (corner != nullptr)
	{
		Int columnsWidth = 0;
		for (Int c = 0; c < columns; ++c)
			columnsWidth += GadgetListBoxGetColumnWidth(list, c);
		Int listWidth, listHeight, cornerX, cornerY, cornerWidth, cornerHeight;
		list->winGetSize(&listWidth, &listHeight);
		corner->winGetScreenPosition(&cornerX, &cornerY);
		corner->winGetSize(&cornerWidth, &cornerHeight);
		if (listWidth > columnsWidth)
		{
			setScreenPosition(corner, listX + columnsWidth, cornerY);
			corner->winSetSize(listWidth - columnsWidth, cornerHeight);
		}
	}
}

// GeneralsX @feature Flux Build 04/12/2026 v1.5 The sort arrow sits at the right end of the sorting header cell. The .wnd supplies the ascending arrow as the enabled image and the descending arrow as the disabled image (from GeneralsOnline genonline-client v2026.11, GPL)
static void showHeaderArrow()
{
	if (windowHeaderArrow == nullptr)
		return;

	const Int active = activeSortHeader();
	if (active < 0)
	{
		windowHeaderArrow->winHide(TRUE);
		return;
	}

	GameWindow *cell = gameListHeaderWindows[active];
	Int cellX, cellY, cellWidth, cellHeight, arrowWidth, arrowHeight;
	cell->winGetScreenPosition(&cellX, &cellY);
	cell->winGetSize(&cellWidth, &cellHeight);
	windowHeaderArrow->winGetSize(&arrowWidth, &arrowHeight);
	setScreenPosition(windowHeaderArrow, cellX + cellWidth - arrowWidth - 4, cellY + (cellHeight - arrowHeight) / 2);
	windowHeaderArrow->winHide(FALSE);
	windowHeaderArrow->winEnable(theGameSortType == gameListHeaders[active].ascending);
	windowHeaderArrow->winBringToTop();
}
#endif

static void showSortIcons()
{
	if (windowSortAlpha && windowSortPing)
	{
		switch (theGameSortType)
		{
		case GAMESORT_AGE_ASCENDING: // was alpha
			windowSortAlpha->winHide(FALSE);
			windowSortAlpha->winEnable(TRUE);
			windowSortPing->winHide(TRUE);
			break;
		case GAMESORT_AGE_DESCENDING: // was alpha
			windowSortAlpha->winHide(FALSE);
			windowSortAlpha->winEnable(FALSE);
			windowSortPing->winHide(TRUE);
			break;
		case GAMESORT_MAP_ASCENDING: // was ping
			windowSortPing->winHide(FALSE);
			windowSortPing->winEnable(TRUE);
			windowSortAlpha->winHide(TRUE);
			break;
		case GAMESORT_MAP_DESCENDING: // was ping
			windowSortPing->winHide(FALSE);
			windowSortPing->winEnable(FALSE);
			windowSortAlpha->winHide(TRUE);
			break;
		}
	}

	if (sortBuddies)
	{
		if (windowSortBuddies)
		{
			windowSortBuddies->winHide(FALSE);
		}
	}
	else
	{
		if (windowSortBuddies)
		{
			windowSortBuddies->winHide(TRUE);
		}
	}

#if defined(GENERALS_ONLINE)
	showHeaderArrow();
#endif
}

LobbyGameModeFilter theLobbyFilter = LOBBY_FILTER_ALL;
// GeneralsX @feature Flux Build 04/12/2026 v1.5 The lobby menu search text filters the list by lobby and map name (from GeneralsOnline genonline-client v2026.11, GPL)
UnicodeString theLobbySearchText;
static LobbyGameModeFilter detectGameMode(const std::string& name)
{
	std::string modeName = name;
	std::transform(modeName.begin(), modeName.end(), modeName.begin(), tolower);

	// remove spaces
	modeName.erase(std::remove(modeName.begin(), modeName.end(), ' '), modeName.end());

	// handle common variations
	for (size_t i = 0; i < modeName.size(); ++i)
	{
		if (modeName.compare(i, 2, "vs") == 0)
		{
			modeName.erase(i + 1, 1);
			continue;
		}

		if (modeName[i] == 'x')
			modeName[i] = 'v';
	}

	if (modeName.find("aod") != -1)
		return LOBBY_FILTER_AOD;
	if (modeName.find("ffa") != -1 || modeName.find("1v1v1") != -1)
		return LOBBY_FILTER_FFA;
	if (modeName.find("1v1") != -1)
		return LOBBY_FILTER_1V1;
	if (modeName.find("2v2") != -1 || modeName.find("3v3") != -1 || modeName.find("4v4") != -1)
		return LOBBY_FILTER_TEAM;

	return LOBBY_FILTER_ALL;
}

#if defined(GENERALS_ONLINE)
// GeneralsX @feature Flux Build 04/12/2026 v1.5 A sort change re-sorts the last game list instead of asking the service again (from GeneralsOnline genonline-client v2026.11, GPL)
static void RedrawGameListFromCache();
void setSortMode(GameSortType sortType) { theGameSortType = sortType; showSortIcons(); RedrawGameListFromCache(); }
void sortByBuddies(Bool doSort) { sortBuddies = doSort; showSortIcons(); RedrawGameListFromCache(); }
#else
void setSortMode(GameSortType sortType) { theGameSortType = sortType; showSortIcons(); RefreshGameListBoxes(); }
void sortByBuddies(Bool doSort) { sortBuddies = doSort; showSortIcons(); RefreshGameListBoxes(); }
#endif

Bool HandleSortButton(NameKeyType sortButton)
{
	if (sortButton == buttonSortBuddiesID)
	{
		sortByBuddies(!sortBuddies);
		return TRUE;
	}
	else if (sortButton == buttonSortAlphaID)
	{
		if (theGameSortType == GAMESORT_AGE_ASCENDING) // was alpha
		{
			setSortMode(GAMESORT_AGE_DESCENDING); // was alpha
		}
		else
		{
			setSortMode(GAMESORT_AGE_ASCENDING); // was alpha
		}
		return TRUE;
	}
	else if (sortButton == buttonSortPingID)
	{
		if (theGameSortType == GAMESORT_MAP_ASCENDING) // was ping
		{
			setSortMode(GAMESORT_MAP_DESCENDING); // was ping
		}
		else
		{
			setSortMode(GAMESORT_MAP_ASCENDING); // was ping
		}
		return TRUE;
	}
#if defined(GENERALS_ONLINE)

	// GeneralsX @feature Flux Build 04/12/2026 v1.5 The sorting header cells of the game list: ascending, descending, then newest first again (from GeneralsOnline genonline-client v2026.11, GPL)
	for (Int i = 0; i < GAME_LIST_HEADER_COUNT; ++i)
	{
		const GameListHeader &header = gameListHeaders[i];
		if (gameListHeaderWindows[i] == nullptr || !header.sorts || sortButton != gameListHeaderIDs[i])
			continue;

		if (theGameSortType == header.ascending)
			setSortMode(header.descending);
		else if (theGameSortType == header.descending)
			setSortMode(GAMESORT_AGE_ASCENDING);
		else
			setSortMode(header.ascending);
		return TRUE;
	}
#endif
	return FALSE;
}

// window ids ------------------------------------------------------------------------------
static NameKeyType parentID = NAMEKEY_INVALID;
//static NameKeyType parentGameListSmallID = NAMEKEY_INVALID;
static NameKeyType parentGameListLargeID = NAMEKEY_INVALID;
static NameKeyType listboxLobbyGamesSmallID = NAMEKEY_INVALID;
static NameKeyType listboxLobbyGamesLargeID = NAMEKEY_INVALID;
//static NameKeyType listboxLobbyGameInfoID = NAMEKEY_INVALID;

// Window Pointers ------------------------------------------------------------------------
static GameWindow *parent = nullptr;
//static GameWindow *parentGameListSmall = nullptr;
static GameWindow *parentGameListLarge = nullptr;
       //GameWindow *listboxLobbyGamesSmall = nullptr;
       GameWindow *listboxLobbyGamesLarge = nullptr;
       //GameWindow *listboxLobbyGameInfo = nullptr;

static const Image *pingImages[3] = { nullptr, nullptr, nullptr };

#if defined(GENERALS_ONLINE)
// GeneralsX @feature Flux Build 04/12/2026 v1.5 The last list the service sent, re-sorted and re-filtered on a sort or search change without a new request (from GeneralsOnline genonline-client v2026.11, GPL)
static std::vector<LobbyEntry> s_cachedLobbies;
static Bool s_haveCachedLobbies = FALSE;

// GeneralsX @feature Flux Build 04/12/2026 v1.5 Every list icon is scaled to the same box of the text row (from GeneralsOnline genonline-client v2026.11, GPL)
static void addListIcon(GameWindow *win, const Image *img, Int index, Int column, Color color = 0xFFFFFFFF)
{
	const Int box = (std::max)(8, TheWindowManager->winFontHeight(win->winGetFont()) - 3);
	const Int side = (std::max)(1, (std::max)(img->getImageWidth(), img->getImageHeight()));
	const Int imageWidth = (std::max)(1, img->getImageWidth() * box / side);
	const Int imageHeight = (std::max)(1, img->getImageHeight() * box / side);
	// this engine's overload takes the height first
	GadgetListBoxAddEntryImage(win, img, index, column, imageHeight, imageWidth, TRUE, color);
}

// GeneralsX @feature Flux Build 04/12/2026 v1.5 The retail image of a lobby symbol (GO's own art is not shipped here, so the GenOnline name is tried first and the retail name is the fallback) (from GeneralsOnline genonline-client v2026.11, GPL)
static const Image *findLobbySymbol(const char *genOnlineName, const char *retailName)
{
	const Image *img = TheMappedImageCollection->findImageByName(genOnlineName);
	return img != nullptr ? img : TheMappedImageCollection->findImageByName(retailName);
}

// GeneralsX @feature Flux Build 04/12/2026 v1.5 The ping column draws five signal bars over the list, the latency per row index is kept here (from GeneralsOnline genonline-client v2026.11, GPL)
static std::vector<Int> s_lobbyRowPings;
static GameWinDrawFunc s_gameListDraw = nullptr;

static void drawGameListPing(GameWindow *window, WinInstanceData *instData)
{
	if (s_gameListDraw != nullptr)
		s_gameListDraw(window, instData);

	ListboxData *list = (ListboxData *)window->winGetUserData();
	if (list == nullptr || list->columns <= COLUMN_PING || list->columnWidth[COLUMN_PING] <= 0)
		return;

	Int x, y, width, height;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&width, &height);
	Int columnX = x;
	for (Int j = 0; j < COLUMN_PING; ++j)
		columnX += list->columnWidth[j];

	// the rows of this engine's list draw start 4 pixels below the window top (W3DListBox)
	const Int top = y + 4;
	const Int bottom = y + height - 1;
	Int rowY = top - list->displayPos;
	const Color unlit = GameMakeColor(52, 57, 88, 255);
	for (Int i = 0; i < list->endPos; ++i)
	{
		const Int rowHeight = list->listData[i].height + 1;
		const Int rowTop = rowY;
		rowY += rowHeight;
		if (rowTop < top || rowTop + rowHeight > bottom || (size_t)i >= s_lobbyRowPings.size() || s_lobbyRowPings[i] < 0)
			continue;

		const Int ms = s_lobbyRowPings[i];
		const Int lit = ms < 50 ? 5 : ms < 90 ? 4 : ms < 130 ? 3 : ms < 200 ? 2 : 1;
		const Color lamp = lit >= 4 ? GameMakeColor(56, 224, 122, 255) : lit == 3 ? GameMakeColor(255, 194, 15, 255) : GameMakeColor(255, 106, 74, 255);
		const Int unit = rowHeight >= 36 ? rowHeight / 18 : 1;
		const Int barWidth = unit * 3;
		const Int pitch = barWidth + unit;
		const Int baseline = rowTop + (rowHeight + unit * 12) / 2;
		const Int left = columnX + TEXT_X_OFFSET;
		for (Int bar = 0; bar < 5; ++bar)
		{
			const Int barHeight = unit * (3 + bar * 2);
			const Int barLeft = left + bar * pitch;
			TheWindowManager->winFillRect(bar < lit ? lamp : unlit, 1.0f, barLeft, baseline - barHeight, barLeft + barWidth, baseline);
		}
	}
}
#endif

static void gameTooltip(GameWindow* window,
	WinInstanceData* instData,
	UnsignedInt mouse)
{
	Int x, y, row, col;
	x = LOLONGTOSHORT(mouse);
	y = HILONGTOSHORT(mouse);

	GadgetListBoxGetEntryBasedOnXY(window, x, y, row, col);

	if (row == -1 || col == -1)
	{
		TheMouse->setCursorTooltip( UnicodeString::TheEmptyString);//TheGameText->fetch("TOOLTIP:GamesBeingFormed") );
		return;
	}

	Int gameID = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(window, row, 0)));
#if defined(GENERALS_ONLINE)
	NGMP_OnlineServices_LobbyInterface* pLobbyInterface = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_LobbyInterface>();
	if (pLobbyInterface == nullptr)
	{
		return;
	}

	LobbyEntry lobbyEntry = pLobbyInterface->GetLobbyFromID(gameID);
	if (lobbyEntry.lobbyID == -1)
	{
		return;
	}
#else
	GameSpyStagingRoom *room = TheGameSpyInfo->findStagingRoomByID(gameID);
	if (!room)
	{
		TheMouse->setCursorTooltip( TheGameText->fetch("TOOLTIP:UnknownGame") );
		return;
	}
#endif

	if (col == COLUMN_PING)
	{
#if 0 //def DEBUG_LOGGING
		UnicodeString s;
		s.format(L"Ping is %d ms (cutoffs are %d ms and %d ms\n%hs local pings\n%hs remote pings",
			room->getPingAsInt(), TheGameSpyConfig->getPingCutoffGood(), TheGameSpyConfig->getPingCutoffBad(),
			TheGameSpyInfo->getPingString().str(), room->getPingString().str()
		);
		TheMouse->setCursorTooltip( s, 10, nullptr, 2.0f ); // the text and width are the only params used.  the others are the default values.
#else
		TheMouse->setCursorTooltip( TheGameText->fetch("TOOLTIP:PingInfo"), 10, nullptr, 2.0f ); // the text and width are the only params used.  the others are the default values.
#endif
		return;
	}
	if (col == COLUMN_NUMPLAYERS)
	{
		TheMouse->setCursorTooltip( TheGameText->fetch("TOOLTIP:NumberOfPlayers"), 10, nullptr, 2.0f ); // the text and width are the only params used.  the others are the default values.
		return;
	}
	if (col == COLUMN_PASSWORD)
	{
#if defined(GENERALS_ONLINE)
		if (lobbyEntry.passworded)
#else
		if (room->getHasPassword())
#endif
		{
			UnicodeString checkTooltip =TheGameText->fetch("TOOTIP:Password");
			if(!checkTooltip.compare(L"Password required to joing game"))
				checkTooltip.set(L"Password required to join game");
			TheMouse->setCursorTooltip( checkTooltip, 10, nullptr, 2.0f ); // the text and width are the only params used.  the others are the default values.
		}
		else
			TheMouse->setCursorTooltip( UnicodeString::TheEmptyString );
		return;
	}
#if !RTS_GENERALS
  if (col == COLUMN_USE_STATS)
  {
#if defined(GENERALS_ONLINE)
	  if (lobbyEntry.track_stats)
#else
	  if (room->getUseStats())
#endif
    {
      TheMouse->setCursorTooltip( TheGameText->fetch("TOOLTIP:UseStatsOn") );
    }
    else
    {
      TheMouse->setCursorTooltip( TheGameText->fetch("TOOLTIP:UseStatsOff") );
    }
    return;
  }
#endif

	UnicodeString tooltip;

	UnicodeString mapName;

#if defined(GENERALS_ONLINE)
	// GO already has the full map info, don't need the cache
	// GeneralsX @bugfix Android port 27/09/2026 UTF-8, as the game list column reads it below.
	mapName = UnicodeString(from_utf8(lobbyEntry.map_name).c_str());
#else
	const MapMetaData *md = TheMapCache->findMap(room->getMap());
	if (md)
	{
		mapName = md->m_displayName;
	}
	else
	{
		const char *start = room->getMap().reverseFind('\\');
		if (start)
		{
			++start;
		}
		else
		{
			start = room->getMap().str();
		}
		mapName.translate( start );
	}
#endif
	UnicodeString tmp;

#if defined(GENERALS_ONLINE)
	UnicodeString gameName;
	gameName.format(L"%s", from_utf8(lobbyEntry.name).c_str());
	tooltip.format(TheGameText->fetch("TOOLTIP:GameInfoGameName"), gameName.str());

	UnicodeString region;
	region.format(L"\n\nRegion: %s", from_utf8(lobbyEntry.region).c_str());
	tooltip.concat(region);

	UnicodeString latency;
	latency.format(L"\nLatency: %d (%d frames)\n", lobbyEntry.latency, ConvertMSLatencyToGenToolFrames(lobbyEntry.latency));
	tooltip.concat(latency);
#else
	tooltip.format(TheGameText->fetch("TOOLTIP:GameInfoGameName"), room->getGameName().str());
#endif
	
#if defined(GENERALS_ONLINE)
	// TODO_QUICKMATCH
	if (false)
#else
	if (room->getLadderPort() != 0)

	{
		const LadderInfo *linfo = TheLadderList->findLadder(room->getLadderIP(), room->getLadderPort());
		if (linfo)
		{
			tmp.format(TheGameText->fetch("TOOLTIP:GameInfoLadderName"), linfo->name.str());
			tooltip.concat(tmp);
		}
	}
#endif
#if defined(GENERALS_ONLINE)
	if (lobbyEntry.exe_crc != TheGlobalData->m_exeCRC || lobbyEntry.ini_crc != TheGlobalData->m_iniCRC)
#else
	if (room->getExeCRC() != TheGlobalData->m_exeCRC || room->getIniCRC() != TheGlobalData->m_iniCRC)
#endif
	{
		tmp.format(TheGameText->fetch("TOOLTIP:InvalidGameVersion"), mapName.str());
		tooltip.concat(tmp);
	}
	tmp.format(TheGameText->fetch("TOOLTIP:GameInfoMap"), mapName.str());
	tooltip.concat(tmp);
	tooltip.concat(L"\n");

#if defined(GENERALS_ONLINE)
	for (LobbyMemberEntry& member : lobbyEntry.members)
	{
		if (member.IsHuman())
		{
			UnicodeString plrName;
			plrName.format(L"%s [%hs, %dms latency]", from_utf8(member.display_name).c_str(), member.region.c_str(), member.latency);

			// TODO_NGMP: We don't have stats info
			//tmp.format(TheGameText->fetch("TOOLTIP:GameInfoPlayer"), plrName.str(), slot->getWins(), slot->getLosses());
			tooltip.concat(L'\n');
			tooltip.concat(plrName);
		}
		else
		{
			switch (member.m_SlotState)
			{
			case SLOT_EASY_AI:
				tooltip.concat(L'\n');
				tooltip.concat(TheGameText->fetch("GUI:EasyAI"));
				break;
			case SLOT_MED_AI:
				tooltip.concat(L'\n');
				tooltip.concat(TheGameText->fetch("GUI:MediumAI"));
				break;
			case SLOT_BRUTAL_AI:
				tooltip.concat(L'\n');
				tooltip.concat(TheGameText->fetch("GUI:HardAI"));
				break;
			}
		}
	}
#else
	AsciiString aPlayer;
	UnicodeString player;
	Int numPlayers = 0;
	for (Int i=0; i<MAX_SLOTS; ++i)
	{
		GameSpyGameSlot *slot = room->getGameSpySlot(i);
		if (i == 0 && (!slot || !slot->isHuman()))
		{
			DEBUG_CRASH(("About to tooltip a non-hosted game!"));
		}
		if (slot && slot->isHuman())
		{
			tmp.format(TheGameText->fetch("TOOLTIP:GameInfoPlayer"), slot->getName().str(), slot->getWins(), slot->getLosses());
			tooltip.concat(tmp);
			++numPlayers;
		}
		else if (slot && slot->isAI())
		{
			++numPlayers;
			switch(slot->getState())
			{
			case SLOT_EASY_AI:
				tooltip.concat(L'\n');
				tooltip.concat(TheGameText->fetch("GUI:EasyAI"));
				break;
			case SLOT_MED_AI:
				tooltip.concat(L'\n');
				tooltip.concat(TheGameText->fetch("GUI:MediumAI"));
				break;
			case SLOT_BRUTAL_AI:
				tooltip.concat(L'\n');
				tooltip.concat(TheGameText->fetch("GUI:HardAI"));
				break;
			}
		}
	}
	DEBUG_ASSERTCRASH(numPlayers, ("Tooltipping a 0-player game!"));
#endif

	TheMouse->setCursorTooltip( tooltip, 10, nullptr, 2.0f ); // the text and width are the only params used.  the others are the default values.
}

static Bool isSmall = TRUE;

GameWindow *GetGameListBox()
{
	return listboxLobbyGamesLarge;
}

GameWindow *GetGameInfoListBox()
{
	return nullptr;
}

NameKeyType GetGameListBoxID()
{
	return listboxLobbyGamesLargeID;
}

NameKeyType GetGameInfoListBoxID()
{
	return NAMEKEY_INVALID;
}

void GrabWindowInfo()
{
	isSmall = TRUE;
	parentID = NAMEKEY( "WOLCustomLobby.wnd:WOLLobbyMenuParent" );
	parent = TheWindowManager->winGetWindowFromId(nullptr, parentID);

	pingImages[0] = TheMappedImageCollection->findImageByName("Ping03");
	pingImages[1] = TheMappedImageCollection->findImageByName("Ping02");
	pingImages[2] = TheMappedImageCollection->findImageByName("Ping01");
	DEBUG_ASSERTCRASH(pingImages[0], ("Can't find ping image!"));
	DEBUG_ASSERTCRASH(pingImages[1], ("Can't find ping image!"));
	DEBUG_ASSERTCRASH(pingImages[2], ("Can't find ping image!"));

//	parentGameListSmallID = NAMEKEY( "WOLCustomLobby.wnd:ParentGameListSmall" );
//	parentGameListSmall = TheWindowManager->winGetWindowFromId(nullptr, parentGameListSmallID);

	parentGameListLargeID = NAMEKEY( "WOLCustomLobby.wnd:ParentGameListLarge" );
	parentGameListLarge = TheWindowManager->winGetWindowFromId(nullptr, parentGameListLargeID);

	listboxLobbyGamesSmallID = NAMEKEY( "WOLCustomLobby.wnd:ListboxGames" );
//	listboxLobbyGamesSmall = TheWindowManager->winGetWindowFromId(nullptr, listboxLobbyGamesSmallID);
//	listboxLobbyGamesSmall->winSetTooltipFunc(gameTooltip);

	listboxLobbyGamesLargeID = NAMEKEY( "WOLCustomLobby.wnd:ListboxGamesLarge" );
	listboxLobbyGamesLarge = TheWindowManager->winGetWindowFromId(nullptr, listboxLobbyGamesLargeID);
	listboxLobbyGamesLarge->winSetTooltipFunc(gameTooltip);
#if defined(GENERALS_ONLINE)
	// GeneralsX @feature Flux Build 04/12/2026 v1.5 The game list draws its ping bars after the list itself (from GeneralsOnline genonline-client v2026.11, GPL)
	if (listboxLobbyGamesLarge->winGetDrawFunc() != nullptr && listboxLobbyGamesLarge->winGetDrawFunc() != drawGameListPing)
	{
		s_gameListDraw = listboxLobbyGamesLarge->winGetDrawFunc();
		listboxLobbyGamesLarge->winSetDrawFunc(drawGameListPing);
	}
#endif
//
//	listboxLobbyGameInfoID = NAMEKEY( "WOLCustomLobby.wnd:ListboxGameInfo" );
//	listboxLobbyGameInfo = TheWindowManager->winGetWindowFromId(nullptr, listboxLobbyGameInfoID);

	buttonSortAlphaID = NAMEKEY("WOLCustomLobby.wnd:ButtonSortAlpha");
	buttonSortPingID = NAMEKEY("WOLCustomLobby.wnd:ButtonSortPing");
	buttonSortBuddiesID = NAMEKEY("WOLCustomLobby.wnd:ButtonSortBuddies");
	windowSortAlphaID = NAMEKEY("WOLCustomLobby.wnd:WindowSortAlpha");
	windowSortPingID = NAMEKEY("WOLCustomLobby.wnd:WindowSortPing");
	windowSortBuddiesID = NAMEKEY("WOLCustomLobby.wnd:WindowSortBuddies");

	buttonSortAlpha = TheWindowManager->winGetWindowFromId(parent, buttonSortAlphaID);
	if (buttonSortAlpha)
	{
		buttonSortAlpha->winSetText(UnicodeString(L"Sort by Newest"));
		buttonSortAlpha->winSetTooltip(UnicodeString::TheEmptyString);
	}
	buttonSortPing = TheWindowManager->winGetWindowFromId(parent, buttonSortPingID);
	if (buttonSortPing)
	{
		buttonSortPing->winSetText(UnicodeString(L"Sort by Map"));
		buttonSortPing->winSetTooltip(UnicodeString::TheEmptyString);
	}
	buttonSortBuddies = TheWindowManager->winGetWindowFromId(parent, buttonSortBuddiesID);
	if (buttonSortBuddies)
	{
		buttonSortBuddies->winSetText(UnicodeString(L"Sort by Buddies"));
		buttonSortBuddies->winSetTooltip(UnicodeString::TheEmptyString);
	}

	windowSortAlpha = TheWindowManager->winGetWindowFromId(parent, windowSortAlphaID);
	windowSortPing = TheWindowManager->winGetWindowFromId(parent, windowSortPingID);
	windowSortBuddies = TheWindowManager->winGetWindowFromId(parent, windowSortBuddiesID);

#if defined(GENERALS_ONLINE)
	// GeneralsX @feature Flux Build 04/12/2026 v1.5 Look up the header cells, label them and snap them onto the list columns (from GeneralsOnline genonline-client v2026.11, GPL)
	for (Int i = 0; i < GAME_LIST_HEADER_COUNT; ++i)
	{
		const GameListHeader &header = gameListHeaders[i];
		gameListHeaderIDs[i] = NAMEKEY(header.name);
		gameListHeaderWindows[i] = TheWindowManager->winGetWindowFromId(parent, gameListHeaderIDs[i]);
		if (gameListHeaderWindows[i] == nullptr || header.label == nullptr)
			continue;

		gameListHeaderWindows[i]->winSetText(TheGameText->FETCH_OR_SUBSTITUTE(header.label, header.text));
	}
	alignGameListHeaders(listboxLobbyGamesLarge);
	windowHeaderArrow = TheWindowManager->winGetWindowFromId(parent, NAMEKEY("WOLCustomLobby.wnd:WindowHeaderArrow"));
	theLobbySearchText.clear();
	s_cachedLobbies.clear();
	s_haveCachedLobbies = FALSE;
	UpdateLobbyGameDetails();
#endif
	showSortIcons();
}

void ReleaseWindowInfo()
{
	isSmall = TRUE;
	parent = nullptr;
//	parentGameListSmall = nullptr;
	parentGameListLarge = nullptr;
//	listboxLobbyGamesSmall = nullptr;
	listboxLobbyGamesLarge = nullptr;
//	listboxLobbyGameInfo = nullptr;

	buttonSortAlpha = nullptr;
	buttonSortPing = nullptr;
	buttonSortBuddies = nullptr;
	windowSortAlpha = nullptr;
	windowSortPing = nullptr;
	windowSortBuddies = nullptr;
#if defined(GENERALS_ONLINE)
	for (Int i = 0; i < GAME_LIST_HEADER_COUNT; ++i)
		gameListHeaderWindows[i] = nullptr;
	windowHeaderArrow = nullptr;
	s_gameListDraw = nullptr;
	s_cachedLobbies.clear();
	s_haveCachedLobbies = FALSE;
#endif
}

#if defined(GENERALS_ONLINE)
typedef std::set<int64_t> BuddyGameSet;
#else
typedef std::set<GameSpyStagingRoom*> BuddyGameSet;
#endif

static BuddyGameSet *theBuddyGames = nullptr;
#if defined(GENERALS_ONLINE)
static void populateBuddyGames(std::vector<LobbyEntry>& vecLobbies)
#else
static void populateBuddyGames(void)
#endif
{
#if defined(GENERALS_ONLINE)
	theBuddyGames = NEW BuddyGameSet;

	NGMP_OnlineServices_SocialInterface* pSocialInterface = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_SocialInterface>();
	if (pSocialInterface == nullptr)
	{
		return;
	}

	for (LobbyEntry& lobby : vecLobbies)
	{
		// is host our friend?
		if (pSocialInterface->IsUserFriend(lobby.owner))
		{
			theBuddyGames->insert(lobby.lobbyID);
		}
		else // does the lobby contain any of our friends
		{
			for (auto member : lobby.members)
			{
				if (pSocialInterface->IsUserFriend(member.user_id))
				{
					theBuddyGames->insert(lobby.lobbyID);
					break; // its binary, we don't care how many friends
				}
			}
		}
	}
#else
	BuddyInfoMap *m = TheGameSpyInfo->getBuddyMap();
	theBuddyGames = NEW BuddyGameSet;
	if (!m)
	{
		return;
	}
	for (BuddyInfoMap::const_iterator bit = m->begin(); bit != m->end(); ++bit)
	{
		BuddyInfo info = bit->second;
		if (info.m_status == GP_STAGING)
		{
			StagingRoomMap *srm = TheGameSpyInfo->getStagingRoomList();
			for (StagingRoomMap::iterator srmIt = srm->begin(); srmIt != srm->end(); ++srmIt)
			{
				GameSpyStagingRoom *game = srmIt->second;
				game->cleanUpSlotPointers();
				const GameSpyGameSlot *slot = game->getGameSpySlot(0);
				if (slot && slot->getName() == info.m_locationString)
				{
					theBuddyGames->insert(game);
					break;
				}
			}
		}
	}
#endif
}

static void clearBuddyGames()
{
	delete theBuddyGames;
	theBuddyGames = nullptr;
}

#if defined(GENERALS_ONLINE)
// GeneralsX @feature Flux Build 04/12/2026 v1.5 Case-insensitive lobby search by lobby and map name (from GeneralsOnline genonline-client v2026.11, GPL)
static std::wstring toLowerWide(const WideChar* text)
{
	std::wstring lower(text);
	std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
	return lower;
}

static UnicodeString lobbyMapDisplayName(const LobbyEntry& lobby)
{
	const MapMetaData* md = TheMapCache->findMap(AsciiString(lobby.map_name.c_str()));
	if (md)
	{
		return md->m_displayName;
	}

	const char* start = lobby.map_name.c_str();
	const char* slashPos = strrchr(start, '\\');
	if (slashPos)
	{
		start = slashPos + 1;
	}

	UnicodeString mapName;
	mapName.format(L"%s", from_utf8(start).c_str());
	return mapName;
}

static Bool lobbyMatchesSearch(const LobbyEntry& lobby, const std::wstring& lowerSearch)
{
	return toLowerWide(from_utf8(lobby.name).c_str()).find(lowerSearch) != std::wstring::npos
		|| toLowerWide(lobbyMapDisplayName(lobby).str()).find(lowerSearch) != std::wstring::npos;
}

struct GameSortStruct
{
	bool operator()(const LobbyEntry& g1, const LobbyEntry& g2) const
	{
		const bool g1Join = !(g1.exe_crc != TheGlobalData->m_exeCRC || g1.ini_crc != TheGlobalData->m_iniCRC);
		const bool g2Join = !(g2.exe_crc != TheGlobalData->m_exeCRC || g2.ini_crc != TheGlobalData->m_iniCRC);

		if (g1Join != g2Join)
			return g1Join && !g2Join;

		if (sortBuddies)
		{
			const bool g1Buddy = (theBuddyGames && theBuddyGames->count(g1.lobbyID));
			const bool g2Buddy = (theBuddyGames && theBuddyGames->count(g2.lobbyID));

			if (g1Buddy != g2Buddy)
				return g1Buddy && !g2Buddy;
		}

		// Push passworded lobbies below open ones
		if (g1.passworded != g2.passworded)
			return !g1.passworded && g2.passworded;

        // NOTE: GO currently does not have private ladders, so this check is moot
		/*
		// sort games with private ladders to the bottom
		Bool g1UnknownLadder = (g1->getLadderPort() && TheLadderList->findLadder(g1->getLadderIP(), g1->getLadderPort()) == NULL);
		Bool g2UnknownLadder = (g2->getLadderPort() && TheLadderList->findLadder(g2->getLadderIP(), g2->getLadderPort()) == NULL);
		if (g1UnknownLadder ^ g2UnknownLadder)
		{
			return g2UnknownLadder;
		}
		*/

		switch (theGameSortType)
		{
		case GAMESORT_MAP_ASCENDING: // was ping
			if (g1.map_name != g2.map_name)
				return g1.map_name < g2.map_name;
			break;

		case GAMESORT_MAP_DESCENDING: // was ping
			if (g1.map_name != g2.map_name)
				return g1.map_name > g2.map_name;
			break;

		case GAMESORT_AGE_ASCENDING:  // was alpha
			return g1.lobbyID > g2.lobbyID;
		case GAMESORT_AGE_DESCENDING: // was alpha
			return g1.lobbyID < g2.lobbyID;

		// GeneralsX @feature Flux Build 04/12/2026 v1.5 The Name header sorts by lobby name without regard to case, ties fall through to newest first (from GeneralsOnline genonline-client v2026.11, GPL)
		case GAMESORT_ALPHA_ASCENDING:
		case GAMESORT_ALPHA_DESCENDING:
		{
			const std::wstring name1 = toLowerWide(from_utf8(g1.name).c_str());
			const std::wstring name2 = toLowerWide(from_utf8(g2.name).c_str());
			if (name1 != name2)
				return theGameSortType == GAMESORT_ALPHA_ASCENDING ? name1 < name2 : name1 > name2;
			break;
		}

		// GeneralsX @feature Flux Build 04/12/2026 v1.5 Player count and ping sorts of the column headers, ties fall through to newest first (from GeneralsOnline genonline-client v2026.11, GPL)
		case GAMESORT_PLAYERS_ASCENDING:
			if (g1.current_players != g2.current_players)
				return g1.current_players < g2.current_players;
			break;
		case GAMESORT_PLAYERS_DESCENDING:
			if (g1.current_players != g2.current_players)
				return g1.current_players > g2.current_players;
			break;
		case GAMESORT_PING_ASCENDING:
			if (g1.latency != g2.latency)
				return g1.latency < g2.latency;
			break;
		case GAMESORT_PING_DESCENDING:
			if (g1.latency != g2.latency)
				return g1.latency > g2.latency;
			break;
		}
		return g1.lobbyID > g2.lobbyID;
	}
};
#else
struct GameSortStruct
{
	bool operator()(GameSpyStagingRoom *g1, GameSpyStagingRoom *g2) const
	{
		// sort CRC mismatches to the bottom
		Bool g1Good = (g1->getExeCRC() == TheGlobalData->m_exeCRC && g1->getIniCRC() == TheGlobalData->m_iniCRC);
		Bool g2Good = (g2->getExeCRC() == TheGlobalData->m_exeCRC && g2->getIniCRC() == TheGlobalData->m_iniCRC);
		if ( g1Good ^ g2Good )
		{
			return g1Good;
		}

		// sort games with private ladders to the bottom
		Bool g1UnknownLadder = (g1->getLadderPort() && TheLadderList->findLadder(g1->getLadderIP(), g1->getLadderPort()) == nullptr);
		Bool g2UnknownLadder = (g2->getLadderPort() && TheLadderList->findLadder(g2->getLadderIP(), g2->getLadderPort()) == nullptr);
		if ( g1UnknownLadder ^ g2UnknownLadder )
		{
			return g2UnknownLadder;
		}

		// sort full games to the bottom
		Bool g1Full = (g1->getNumNonObserverPlayers() == g1->getMaxPlayers() || g1->getNumPlayers() == MAX_SLOTS);
		Bool g2Full = (g2->getNumNonObserverPlayers() == g2->getMaxPlayers() || g2->getNumPlayers() == MAX_SLOTS);
		if ( g1Full ^ g2Full )
		{
			return g2Full;
		}

		if (sortBuddies)
		{
			Bool g1HasBuddies = (theBuddyGames->find(g1) != theBuddyGames->end());
			Bool g2HasBuddies = (theBuddyGames->find(g2) != theBuddyGames->end());
			if ( g1HasBuddies ^ g2HasBuddies )
			{
				return g1HasBuddies;
			}
		}

		switch(theGameSortType)
		{
		case GAMESORT_AGE_ASCENDING:
			return wcsicmp(g1->getGameName().str(), g2->getGameName().str()) < 0;
			break;
		case GAMESORT_AGE_DESCENDING:
			return wcsicmp(g1->getGameName().str(),g2->getGameName().str()) > 0;
			break;
		case GAMESORT_MAP_ASCENDING:
			return g1->getPingAsInt() < g2->getPingAsInt();
			break;
		case GAMESORT_MAP_DESCENDING:
			return g1->getPingAsInt() > g2->getPingAsInt();
			break;
		}
		return false;
	}
};
#endif

// GeneralsX @build Android port 04/10/2026 The GeneralsOnline game list (insertGame and
// RefreshGameListBox from upstream GeneralsOnline) for builds with GENERALS_ONLINE; the
// original GameSpy versions, restored from before that port, for the base game, which is built
// without it (for now).
#if defined(GENERALS_ONLINE)
static Int insertGame(GameWindow* win, LobbyEntry& lobbyInfo, Bool showMap)
{
	Color gameColor = GameSpyColor[GSCOLOR_GAME];
	if (lobbyInfo.exe_crc != TheGlobalData->m_exeCRC || lobbyInfo.ini_crc != TheGlobalData->m_iniCRC)
	{
		gameColor = GameSpyColor[GSCOLOR_GAME_CRCMISMATCH];
	}
#if defined(GENERALS_ONLINE)
	// GeneralsX @feature Android port 27/09/2026 Games hosted from a phone carry "[Android]" in
	// their name (PopupHostGame.cpp); show them green so they stand out in a long list. Joinable
	// and not rows keep the same contrast as the stock colours; a buddy's game stays cyan.
	if (lobbyInfo.name.find("[Android]") != std::string::npos)
	{
		gameColor = (gameColor == GameSpyColor[GSCOLOR_GAME_CRCMISMATCH])
			? GameMakeColor(46, 110, 46, 255)    // darker green
			: GameMakeColor(96, 220, 96, 255);   // lighter green
	}
	// Buddy lobby highlight:
	if (theBuddyGames && theBuddyGames->count(lobbyInfo.lobbyID))
	{
		const bool nonJoinable =
				(gameColor == GameSpyColor[GSCOLOR_GAME_CRCMISMATCH]);

		gameColor = nonJoinable
			? GameMakeColor(0, 98, 130, 255)   // darker cyan
			: GameMakeColor(20, 177, 255, 255); // lighter cyan
	}
#endif
	std::wstring strOwnerName = L"";
	for (LobbyMemberEntry& member : lobbyInfo.members)
	{
		if (member.user_id == lobbyInfo.owner)
		{
			strOwnerName = from_utf8(member.display_name);
		}
	}

	UnicodeString gameName;
	gameName.format(L"%s (%s)", from_utf8(lobbyInfo.name).c_str(), strOwnerName.c_str());

	int numPlayers = lobbyInfo.current_players;
	int maxPlayers = lobbyInfo.max_players;

	AsciiString lobbyMapName = AsciiString(lobbyInfo.map_name.c_str());
	AsciiString ladder = AsciiString("TODO_NGMP");
	USHORT ladderPort = 1;
	int gameID = lobbyInfo.lobbyID; // TODO_NGMP: Downcast. We should use int64 everywhere, although its unlikely we actually need int64 for lobby since its reset regularly.

	bool bHasPassword = lobbyInfo.passworded;

	bool bAllowSpectators = lobbyInfo.allow_observers;
	bool bTrackStats = lobbyInfo.track_stats;

	int latency = lobbyInfo.latency;

	// TODO_NGMP: Asian text
	/*
	if (TheGameSpyInfo->getDisallowAsianText())
	{
		const WideChar* buff = gameName.str();
		Int length = gameName.getLength();
		for (Int i = 0; i < length; ++i)
		{
			if (buff[i] >= 256)
				return -1;
		}
	}
	else if (TheGameSpyInfo->getDisallowNonAsianText())
	{
		const WideChar* buff = gameName.str();
		Int length = gameName.getLength();
		Bool hasUnicode = FALSE;
		for (Int i = 0; i < length; ++i)
		{
			if (buff[i] >= 256)
			{
				hasUnicode = TRUE;
				break;
			}
		}
		if (!hasUnicode)
			return -1;
	}
	*/


	Int rowCount = GadgetListBoxGetNumEntries(win);
	bool bAlternate = (rowCount % 2 == 0);
	if (bAlternate && gameColor == GameSpyColor[GSCOLOR_GAME])
	{
		gameColor = GameMakeColor(191, 198, 201, 255);
	}
	Int index = GadgetListBoxAddEntryText(win, gameName, gameColor, -1, COLUMN_NAME);
	GadgetListBoxSetItemData(win, (void*)gameID, index);

	UnicodeString s;

	if (showMap)
	{
		UnicodeString mapName;
		const MapMetaData* md = TheMapCache->findMap(lobbyMapName);
		if (md)
		{
			mapName = md->m_displayName;
		}
		else
		{
			const char* start = lobbyInfo.map_name.c_str();
			const char* slashPos = strrchr(start, '\\');
			if (slashPos)
				start = slashPos + 1;

			mapName.format(L"%s", from_utf8(start).c_str());
		}
		GadgetListBoxAddEntryText(win, mapName, gameColor, index, COLUMN_MAP);

		// TODO_NGMP: Support ladder again
		if (TheLadderList != nullptr)
		{
			const LadderInfo* li = TheLadderList->findLadder(ladder, ladderPort);
			if (li)
			{
				GadgetListBoxAddEntryText(win, li->name, gameColor, index, COLUMN_LADDER);
			}
			else if (ladderPort)
			{
				GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:UnknownLadder"), gameColor, index, COLUMN_LADDER);
			}
			else
			{
				GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:NoLadder"), gameColor, index, COLUMN_LADDER);
			}
		}
		else
		{
			GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:NoLadder"), gameColor, index, COLUMN_LADDER);
		}
	}
	else
	{
		GadgetListBoxAddEntryText(win, UnicodeString(L" "), gameColor, index, COLUMN_MAP);
		GadgetListBoxAddEntryText(win, UnicodeString(L" "), gameColor, index, COLUMN_LADDER);
	}

	s.format(L"%d/%d", numPlayers, maxPlayers);
	const bool bIsFull = (lobbyInfo.current_players == lobbyInfo.max_players || lobbyInfo.current_players == MAX_SLOTS);
	const bool bIsAlmostFull = !bIsFull && (maxPlayers > 0) && ((float)numPlayers / (float)maxPlayers >= 0.6f);
	Color numPlayersColor = bIsFull ? GameMakeColor(255, 80, 80, 255) 
		: bIsAlmostFull ? GameMakeColor(16, 173, 144, 255) 
		: gameColor;
	GadgetListBoxAddEntryText(win, s, numPlayersColor, index, COLUMN_NUMPLAYERS);

	// GeneralsX @feature Flux Build 04/12/2026 v1.5 Lobby symbols come from findLobbySymbol (retail images here) and a missing image no longer crashes the list (from GeneralsOnline genonline-client v2026.11, GPL)
	if (bHasPassword)
	{
		const Image* img = findLobbySymbol("GOLobbyIconPassword", "Password");
		if (img)
			addListIcon(win, img, index, COLUMN_PASSWORD);
	}
	else
	{
		GadgetListBoxAddEntryText(win, UnicodeString(L" "), gameColor, index, COLUMN_PASSWORD);
	}

	if (bAllowSpectators)
	{
		const Image* img = findLobbySymbol("GOLobbyIconObserver", "Observer");
		if (img)
			addListIcon(win, img, index, COLUMN_OBSERVER);
	}
	else
	{
		GadgetListBoxAddEntryText(win, UnicodeString(L" "), gameColor, index, COLUMN_OBSERVER);
	}

	if (bTrackStats)
	{
		const Image* img = findLobbySymbol("GOLobbyIconStats", "GoodStatsIcon");
		if (img)
			addListIcon(win, img, index, COLUMN_USE_STATS);
	}

	// GeneralsX @feature Flux Build 04/12/2026 v1.5 The ping cell stays blank, drawGameListPing draws the bars of the latency kept per row (from GeneralsOnline genonline-client v2026.11, GPL)
	if (s_gameListDraw != nullptr)
	{
		GadgetListBoxAddEntryText(win, UnicodeString(L" "), gameColor, index, COLUMN_PING);
		if ((size_t)index >= s_lobbyRowPings.size())
		{
			s_lobbyRowPings.resize(index + 1, -1);
		}
		s_lobbyRowPings[index] = latency;
	}
	else
	{
	s.format(L"%d", latency);
		GadgetListBoxAddEntryText(win, s, gameColor, index, COLUMN_PING);
		Int ping = latency;
		Int width = 10, height = 10;
		if (pingImages[0])
		{
			width = pingImages[0]->getImageWidth();
			height = pingImages[0]->getImageHeight();
		}
		// CLH picking an arbitrary number for our ping display
		// TODO_NGMP: Better values for this
		if (ping < 250)
		{
			GadgetListBoxAddEntryImage(win, pingImages[0], index, COLUMN_PING, width, height);
		}
		else if (ping < 500)
		{
			GadgetListBoxAddEntryImage(win, pingImages[1], index, COLUMN_PING, width, height);
		}
		else
		{
			GadgetListBoxAddEntryImage(win, pingImages[2], index, COLUMN_PING, width, height);
		}
	}

	return index;

	/*
	game->cleanUpSlotPointers();
	Color gameColor = GameSpyColor[GSCOLOR_GAME];
	if (game->getNumNonObserverPlayers() == game->getMaxPlayers() || game->getNumPlayers() == MAX_SLOTS)
	{
		gameColor = GameSpyColor[GSCOLOR_GAME_FULL];
	}
	if (game->getExeCRC() != TheGlobalData->m_exeCRC || game->getIniCRC() != TheGlobalData->m_iniCRC)
	{
		gameColor = GameSpyColor[GSCOLOR_GAME_CRCMISMATCH];
	}
	UnicodeString gameName = game->getGameName();

	if(TheGameSpyInfo->getDisallowAsianText())
	{
		const WideChar *buff = gameName.str();
		Int length =  gameName.getLength();
		for(Int i = 0; i < length; ++i)
		{
			if(buff[i] >= 256)
				return -1;
		}
	}
	else if(TheGameSpyInfo->getDisallowNonAsianText())
	{
		const WideChar *buff = gameName.str();
		Int length =  gameName.getLength();
		Bool hasUnicode = FALSE;
		for(Int i = 0; i < length; ++i)
		{
			if(buff[i] >= 256)
			{
				hasUnicode = TRUE;
				break;
			}
		}
		if(!hasUnicode)
			return -1;
	}



	Int index = GadgetListBoxAddEntryText(win, game->getGameName(), gameColor, -1, COLUMN_NAME);
	GadgetListBoxSetItemData(win, (void *)game->getID(), index);

	UnicodeString s;

	if (showMap)
	{
		UnicodeString mapName;
		const MapMetaData *md = TheMapCache->findMap(game->getMap());
		if (md)
		{
			mapName = md->m_displayName;
		}
		else
		{
			const char *start = game->getMap().reverseFind('\\');
			if (start)
			{
				++start;
			}
			else
			{
				start = game->getMap().str();
			}
			mapName.translate( start );
		}
		GadgetListBoxAddEntryText(win, mapName, gameColor, index, COLUMN_MAP);

		const LadderInfo * li = TheLadderList->findLadder(game->getLadderIP(), game->getLadderPort());
		if (li)
		{
			GadgetListBoxAddEntryText(win, li->name, gameColor, index, COLUMN_LADDER);
		}
		else if (game->getLadderPort())
		{
			GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:UnknownLadder"), gameColor, index, COLUMN_LADDER);
		}
		else
		{
			GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:NoLadder"), gameColor, index, COLUMN_LADDER);
		}
	}
	else
	{
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_MAP);
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_LADDER);
	}

	s.format(L"%d/%d", game->getReportedNumPlayers(), game->getReportedMaxPlayers());
	GadgetListBoxAddEntryText(win, s, gameColor, index, COLUMN_NUMPLAYERS);

	if (game->getHasPassword())
	{
		const Image *img = TheMappedImageCollection->findImageByName("Password");
		Int width = 10, height = 10;
		if (img)
		{
			width = img->getImageWidth();
			height = img->getImageHeight();
		}
		GadgetListBoxAddEntryImage(win, img, index, COLUMN_PASSWORD, width, height);
	}
	else
	{
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_PASSWORD);
	}

	if (game->getAllowObservers())
	{
		const Image *img = TheMappedImageCollection->findImageByName("Observer");
		GadgetListBoxAddEntryImage(win, img, index, COLUMN_OBSERVER);
	}
	else
	{
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_OBSERVER);
	}

#if !RTS_GENERALS
  {
    if (game->getUseStats())
    {
      if (const Image *img = TheMappedImageCollection->findImageByName("GoodStatsIcon"))
      {
        GadgetListBoxAddEntryImage(win, img, index, COLUMN_USE_STATS, img->getImageHeight(), img->getImageWidth());
      }
    }
  }
#endif

	s.format(L"%d", game->getPingAsInt());
	GadgetListBoxAddEntryText(win, s, gameColor, index, COLUMN_PING);
	Int ping = game->getPingAsInt();
	Int width = 10, height = 10;
	if (pingImages[0])
	{
		width = pingImages[0]->getImageWidth();
		height = pingImages[0]->getImageHeight();
	}
	// CLH picking an arbitrary number for our ping display
	if (ping < TheGameSpyConfig->getPingCutoffGood())
	{
		GadgetListBoxAddEntryImage(win, pingImages[0], index, COLUMN_PING, width, height);
	}
	else if (ping < TheGameSpyConfig->getPingCutoffBad())
	{
		GadgetListBoxAddEntryImage(win, pingImages[1], index, COLUMN_PING, width, height);
	}
	else
	{
		GadgetListBoxAddEntryImage(win, pingImages[2], index, COLUMN_PING, width, height);
	}

	return index;
	*/

}

// GeneralsX @feature Flux Build 04/12/2026 v1.5 Fills the list from a list of lobbies: game mode filter, search text filter, sort, rows, selection and the details panel (from GeneralsOnline genonline-client v2026.11, GPL)
static void populateGameListBox(GameWindow* win, std::vector<LobbyEntry> vecLobbies, Bool showMap, Int selectedID, Int prevPos)
{
	// empty listbox
	GadgetListBoxReset(win);
	s_lobbyRowPings.clear();

	size_t numResults = vecLobbies.size();

	if (numResults == 0)
	{
		win->winEnable(false);
		GadgetListBoxAddEntryText(win, UnicodeString(L"No lobbies were found"), GameMakeColor(255, 194, 15, 255), -1, -1);
		UpdateLobbyGameDetails();
		return;
	}

	win->winEnable(true);

	// filter lobbies by game mode
	if (theLobbyFilter != LOBBY_FILTER_ALL)
	{
		std::vector<LobbyEntry> filtered;
		for (Int i = 0; i < (Int)vecLobbies.size(); ++i)
		{
			if (detectGameMode(vecLobbies[i].name) == theLobbyFilter)
				filtered.push_back(vecLobbies[i]);
		}
		vecLobbies = filtered;
		if (vecLobbies.empty())
		{
			win->winEnable(false);
			GadgetListBoxAddEntryText(win, UnicodeString(L"No lobbies currently match this filter"), GameMakeColor(255, 194, 15, 255), -1, -1);
			UpdateLobbyGameDetails();
			return;
		}
	}

	// filter lobbies by the search text, name and map, without regard to case
	if (!theLobbySearchText.isEmpty())
	{
		const std::wstring lowerSearch = toLowerWide(theLobbySearchText.str());
		std::vector<LobbyEntry> matching;
		matching.reserve(vecLobbies.size());
		for (const LobbyEntry& lobby : vecLobbies)
		{
			if (lobbyMatchesSearch(lobby, lowerSearch))
				matching.push_back(lobby);
		}
		vecLobbies = matching;
		if (vecLobbies.empty())
		{
			win->winEnable(false);
			GadgetListBoxAddEntryText(win, UnicodeString(L"No lobbies match your search"), GameMakeColor(255, 194, 15, 255), -1, -1);
			UpdateLobbyGameDetails();
			return;
		}
	}

	// sort our games
	typedef std::multiset<LobbyEntry, GameSortStruct> SortedGameList;
	SortedGameList sgl;
	clearBuddyGames();
	populateBuddyGames(vecLobbies);
	for (LobbyEntry& lobby : vecLobbies)
	{
		sgl.insert(lobby);
	}

	// now add the games
	Int indexToSelect = -1;

	int i = 0;
	for (SortedGameList::iterator sglIt = sgl.begin(); sglIt != sgl.end(); ++sglIt)
	{
		LobbyEntry lobby = *sglIt;

		// Logical index for this entry in the new sorted list
		float logicalIndex = (float)i;

		// register/update animation index for this lobbyID
		UpdateAndGetGameRowIndex(lobby.lobbyID, logicalIndex);

		Int index = insertGame(win, lobby, showMap);
		if (lobby.lobbyID == selectedID)
		{
			indexToSelect = (int)index; // TODO_NGMP: downcast
		}

		++i;
	}

	clearBuddyGames();

	// restore selection
	GadgetListBoxSetSelected(win, indexToSelect); // even for -1, so we can disable the 'Join Game' button
	//	if(prevPos > 10)
	GadgetListBoxSetTopVisibleEntry(win, prevPos);//+ 1

	if (indexToSelect < 0 && selectedID)
	{
		TheWindowManager->winSetLoneWindow(NULL);
	}

	UpdateLobbyGameDetails();
}

// GeneralsX @feature Flux Build 04/12/2026 v1.5 Search text and sort changes redraw the last list from the service (from GeneralsOnline genonline-client v2026.11, GPL)
static void RedrawGameListFromCache()
{
	GameWindow* win = GetGameListBox();
	if (win == nullptr)
		return;

	if (!s_haveCachedLobbies)
	{
		RefreshGameListBoxes();
		return;
	}

	Int selectedIndex = -1;
	Int selectedID = 0;
	GadgetListBoxGetSelected(win, &selectedIndex);
	if (selectedIndex != -1)
	{
		selectedID = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(win, selectedIndex)));
	}
	const int prevPos = GadgetListBoxGetTopVisibleEntry(win);
	populateGameListBox(win, s_cachedLobbies, (GetGameInfoListBox() == nullptr), selectedID, prevPos);
}

void SetLobbySearchText(const UnicodeString& text)
{
	theLobbySearchText = text;
	RedrawGameListFromCache();
}

// GeneralsX @feature Flux Build 04/12/2026 v1.5 The game details panel (ParentGameDetails + StaticTextDetails*) for the selected game. GO's layout carries the same panel and shows these details on a hover card; a tap selects a row, so here the panel is filled for the selection and replaces the room member list while a game is selected (set s_detailsPanelReplacesPlayers to FALSE to leave the panel hidden). The fields the service does not send us (anti-cheat, armies) stay hidden (from GeneralsOnline genonline-client v2026.11, GPL)
// GeneralsX @bugfix Flux Build 04/12/2026 v1.5 (owner test of 12221) off: the panel showed only the map picture and hid the
// players in the room; the member list stays, as on the PC.
static const Bool s_detailsPanelReplacesPlayers = FALSE;

static GameWindow *detailsWindow(const char *shortName)
{
	AsciiString fullName;
	fullName.format("WOLCustomLobby.wnd:%s", shortName);
	return TheWindowManager->winGetWindowFromId(nullptr, NAMEKEY(fullName));
}

static void setDetailsText(const char *shortName, const UnicodeString &text)
{
	GameWindow *window = detailsWindow(shortName);
	if (window != nullptr)
		window->winSetText(text);
}

static void hideDetailsWindow(const char *shortName)
{
	GameWindow *window = detailsWindow(shortName);
	if (window != nullptr)
		window->winHide(TRUE);
}

void UpdateLobbyGameDetails()
{
	GameWindow *panel = detailsWindow("ParentGameDetails");
	if (panel == nullptr)
		return;
	GameWindow *players = detailsWindow("ListboxPlayers");

	const LobbyEntry *lobby = nullptr;
	GameWindow *list = GetGameListBox();
	if (list != nullptr)
	{
		Int selectedIndex = -1;
		GadgetListBoxGetSelected(list, &selectedIndex);
		if (selectedIndex >= 0)
		{
			const Int selectedID = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(list, selectedIndex)));
			for (const LobbyEntry &entry : s_cachedLobbies)
			{
				if ((Int)entry.lobbyID == selectedID)
				{
					lobby = &entry;
					break;
				}
			}
		}
	}

	if (lobby == nullptr || !s_detailsPanelReplacesPlayers)
	{
		panel->winHide(TRUE);
		if (players != nullptr)
			players->winHide(FALSE);
		return;
	}

	if (players != nullptr)
		players->winHide(TRUE);
	panel->winHide(FALSE);

	const UnicodeString yes = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsYes", L"Yes");
	const UnicodeString no = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsNo", L"No");

	std::wstring ownerName;
	for (const LobbyMemberEntry &member : lobby->members)
	{
		if (member.user_id == lobby->owner)
			ownerName = from_utf8(member.display_name);
	}

	UnicodeString text;
	setDetailsText("StaticTextDetailsName", UnicodeString(from_utf8(lobby->name).c_str()));
	if (ownerName.empty())
	{
		setDetailsText("StaticTextDetailsHost", UnicodeString::TheEmptyString);
	}
	else
	{
		text.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsHost", L"Host: %s").str(), ownerName.c_str());
		setDetailsText("StaticTextDetailsHost", text);
	}

	// the map preview, the unknown map image when this client does not have the map
	setDetailsText("StaticTextDetailsMapName", lobbyMapDisplayName(*lobby));
	GameWindow *mapWindow = detailsWindow("WindowDetailsMap");
	if (mapWindow != nullptr)
	{
		AsciiString mapKey(lobby->map_path.c_str());
		mapKey.toLower();
		const MapMetaData *mapData = TheMapCache->findMap(mapKey);
		Image *previewImage = (mapData != nullptr) ? getMapPreviewImage(mapKey) : nullptr;
		const Image *shownImage = previewImage != nullptr ? previewImage : TheMappedImageCollection->findImageByName("UnknownMap");
		if (shownImage != nullptr)
		{
			mapWindow->winSetStatus(WIN_STATUS_IMAGE);
			mapWindow->winSetEnabledImage(0, shownImage);
		}
		else
		{
			mapWindow->winClearStatus(WIN_STATUS_IMAGE);
		}
	}

	setDetailsText("StaticTextDetailsLabelPlayers", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsPlayers", L"Players"));
	text.format(L"%d/%d", lobby->current_players, lobby->max_players);
	setDetailsText("StaticTextDetailsValuePlayers", text);

	setDetailsText("StaticTextDetailsLabelCash", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsCash", L"Starting cash"));
	text.format(L"$%u", (unsigned)lobby->starting_cash);
	setDetailsText("StaticTextDetailsValueCash", text);

	setDetailsText("StaticTextDetailsLabelSuperweapons", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsSuperweapons", L"Superweapons"));
	setDetailsText("StaticTextDetailsValueSuperweapons", lobby->limit_superweapons
		? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsLimited", L"Limited")
		: TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsUnlimited", L"Unlimited"));

	setDetailsText("StaticTextDetailsLabelCameraHeight", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsCameraHeight", L"Camera height"));
	if (lobby->max_cam_height > 0)
		text.format(L"%u", (unsigned)lobby->max_cam_height);
	else
		text = UnicodeString(L"-");
	setDetailsText("StaticTextDetailsValueCameraHeight", text);

	setDetailsText("StaticTextDetailsLabelStats", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsStats", L"Tracks stats"));
	setDetailsText("StaticTextDetailsValueStats", lobby->track_stats ? yes : no);

	setDetailsText("StaticTextDetailsLabelObservers", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsObservers", L"Observers"));
	setDetailsText("StaticTextDetailsValueObservers", lobby->allow_observers ? yes : no);

	// the service sends the password flag only, not whether the game is friends only
	setDetailsText("StaticTextDetailsLabelAccess", TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsAccess", L"Access"));
	setDetailsText("StaticTextDetailsValueAccess", lobby->passworded
		? TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsAccessPassword", L"Password protected")
		: TheGameText->FETCH_OR_SUBSTITUTE("GUI:GODetailsAccessOpen", L"Open"));

	// not sent to this client: the anti-cheat of the lobby and the armies of its players
	hideDetailsWindow("StaticTextDetailsLabelAnticheat");
	hideDetailsWindow("StaticTextDetailsValueAnticheat");
	hideDetailsWindow("WindowDetailsShield");
	hideDetailsWindow("StaticTextDetailsLabelArmies");
	hideDetailsWindow("StaticTextDetailsValueArmies");
}

void RefreshGameListBox(GameWindow* win, Bool showMap)
{
	if (!win)
		return;

	NGMP_OnlineServices_LobbyInterface* pLobbyInterface = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_LobbyInterface>();
	if (pLobbyInterface == nullptr)
	{
		return;
	}

	// save off selection
	Int selectedIndex = -1;
	Int selectedID = 0;
	GadgetListBoxGetSelected(win, &selectedIndex);
	if (selectedIndex != -1)
	{
		selectedID = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(win, selectedIndex)));
	}
	int prevPos = GadgetListBoxGetTopVisibleEntry(win);

	// GeneralsX @bugfix Android port 11/07/2026 SearchForLobbies()'s callbacks
	// fire asynchronously (after an HTTP round-trip), so the screen this
	// listbox belongs to can be torn down (e.g. the user hits Back) before
	// they run -- capturing `win` by value in the lambdas below then left
	// them touching a destroyed GameWindow, a real use-after-free confirmed
	// via a real-device crash right after pressing Back out of Custom Match.
	// Capture the window's stable ID instead (safe -- it's just an Int, not
	// a pointer) and re-resolve it fresh inside each callback; a nullptr
	// result means the screen is gone and there's nothing to update.
	Int winID = win->winGetWindowId();

	pLobbyInterface->SearchForLobbies(
		[=]()
		{
			GameWindow* win = TheWindowManager->winGetWindowFromId(nullptr, winID);
			if (!win)
				return;
			win->winEnable(false);
			GadgetListBoxAddEntryText(win, UnicodeString(L"Searching for public lobbies..."), GameMakeColor(255, 194, 15, 255), -1, -1);
		},
		[=](std::vector<LobbyEntry> vecLobbies)
		{
			GameWindow* win = TheWindowManager->winGetWindowFromId(nullptr, winID);
			if (!win)
				return;

			// keep the list for the search box and the header sorts
			s_cachedLobbies = vecLobbies;
			s_haveCachedLobbies = TRUE;

			populateGameListBox(win, vecLobbies, showMap, selectedID, prevPos);
		});

	// Note: clearBuddyGames(), GadgetListBoxSetSelected(), and GadgetListBoxSetTopVisibleEntry()
	// are now handled inside the SearchForLobbies callback above (after async operation completes).
	// The code below was removed to fix a race condition where these operations executed on the
	// empty/reset listbox before the async callback populated it, causing crashes.
}

#else
static Int insertGame( GameWindow *win, GameSpyStagingRoom *game, Bool showMap )
{
	game->cleanUpSlotPointers();
	Color gameColor = GameSpyColor[GSCOLOR_GAME];
	if (game->getNumNonObserverPlayers() == game->getMaxPlayers() || game->getNumPlayers() == MAX_SLOTS)
	{
		gameColor = GameSpyColor[GSCOLOR_GAME_FULL];
	}
	if (game->getExeCRC() != TheGlobalData->m_exeCRC || game->getIniCRC() != TheGlobalData->m_iniCRC)
	{
		gameColor = GameSpyColor[GSCOLOR_GAME_CRCMISMATCH];
	}
	UnicodeString gameName = game->getGameName();

	if(TheGameSpyInfo->getDisallowAsianText())
	{
		const WideChar *buff = gameName.str();
		Int length =  gameName.getLength();
		for(Int i = 0; i < length; ++i)
		{
			if(buff[i] >= 256)
				return -1;
		}
	}
	else if(TheGameSpyInfo->getDisallowNonAsianText())
	{
		const WideChar *buff = gameName.str();
		Int length =  gameName.getLength();
		Bool hasUnicode = FALSE;
		for(Int i = 0; i < length; ++i)
		{
			if(buff[i] >= 256)
			{
				hasUnicode = TRUE;
				break;
			}
		}
		if(!hasUnicode)
			return -1;
	}



	Int index = GadgetListBoxAddEntryText(win, game->getGameName(), gameColor, -1, COLUMN_NAME);
	GadgetListBoxSetItemData(win, reinterpret_cast<void*>(std::uintptr_t(game->getID())), index);

	UnicodeString s;

	if (showMap)
	{
		UnicodeString mapName;
		const MapMetaData *md = TheMapCache->findMap(game->getMap());
		if (md)
		{
			mapName = md->m_displayName;
		}
		else
		{
			const char *start = game->getMap().reverseFind('\\');
			if (start)
			{
				++start;
			}
			else
			{
				start = game->getMap().str();
			}
			mapName.translate( start );
		}
		GadgetListBoxAddEntryText(win, mapName, gameColor, index, COLUMN_MAP);

		const LadderInfo * li = TheLadderList->findLadder(game->getLadderIP(), game->getLadderPort());
		if (li)
		{
			GadgetListBoxAddEntryText(win, li->name, gameColor, index, COLUMN_LADDER);
		}
		else if (game->getLadderPort())
		{
			GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:UnknownLadder"), gameColor, index, COLUMN_LADDER);
		}
		else
		{
			GadgetListBoxAddEntryText(win, TheGameText->fetch("GUI:NoLadder"), gameColor, index, COLUMN_LADDER);
		}
	}
	else
	{
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_MAP);
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_LADDER);
	}

	s.format(L"%d/%d", game->getReportedNumPlayers(), game->getReportedMaxPlayers());
	GadgetListBoxAddEntryText(win, s, gameColor, index, COLUMN_NUMPLAYERS);

	if (game->getHasPassword())
	{
		const Image *img = TheMappedImageCollection->findImageByName("Password");
		Int width = 10, height = 10;
		if (img)
		{
			width = img->getImageWidth();
			height = img->getImageHeight();
		}
		GadgetListBoxAddEntryImage(win, img, index, COLUMN_PASSWORD, width, height);
	}
	else
	{
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_PASSWORD);
	}

	if (game->getAllowObservers())
	{
		const Image *img = TheMappedImageCollection->findImageByName("Observer");
		GadgetListBoxAddEntryImage(win, img, index, COLUMN_OBSERVER);
	}
	else
	{
		GadgetListBoxAddEntryText(win, L" ", gameColor, index, COLUMN_OBSERVER);
	}

#if !RTS_GENERALS
  {
    if (game->getUseStats())
    {
      if (const Image *img = TheMappedImageCollection->findImageByName("GoodStatsIcon"))
      {
        GadgetListBoxAddEntryImage(win, img, index, COLUMN_USE_STATS, img->getImageHeight(), img->getImageWidth());
      }
    }
  }
#endif

	s.format(L"%d", game->getPingAsInt());
	GadgetListBoxAddEntryText(win, s, gameColor, index, COLUMN_PING);
	Int ping = game->getPingAsInt();
	Int width = 10, height = 10;
	if (pingImages[0])
	{
		width = pingImages[0]->getImageWidth();
		height = pingImages[0]->getImageHeight();
	}
	// CLH picking an arbitrary number for our ping display
	if (ping < TheGameSpyConfig->getPingCutoffGood())
	{
		GadgetListBoxAddEntryImage(win, pingImages[0], index, COLUMN_PING, width, height);
	}
	else if (ping < TheGameSpyConfig->getPingCutoffBad())
	{
		GadgetListBoxAddEntryImage(win, pingImages[1], index, COLUMN_PING, width, height);
	}
	else
	{
		GadgetListBoxAddEntryImage(win, pingImages[2], index, COLUMN_PING, width, height);
	}

	return index;
}

void RefreshGameListBox( GameWindow *win, Bool showMap )
{
	if (!win)
		return;

	// save off selection
	Int selectedIndex = -1;
	Int indexToSelect = -1;
	Int selectedID = 0;
	GadgetListBoxGetSelected(win, &selectedIndex);
	if (selectedIndex != -1 )
	{
	// GeneralsX @build BenderAI 12/02/2026 64-bit safe pointer cast
	selectedID = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(win, selectedIndex)));
	}
	int prevPos = GadgetListBoxGetTopVisibleEntry( win );

	// empty listbox
	GadgetListBoxReset(win);

	// sort our games
	typedef std::multiset<GameSpyStagingRoom *, GameSortStruct> SortedGameList;
	SortedGameList sgl;
	StagingRoomMap *srm = TheGameSpyInfo->getStagingRoomList();
	populateBuddyGames();
	for (StagingRoomMap::iterator srmIt = srm->begin(); srmIt != srm->end(); ++srmIt)
	{
		sgl.insert(srmIt->second);
	}

	// populate listbox
	for (SortedGameList::iterator sglIt = sgl.begin(); sglIt != sgl.end(); ++sglIt)
	{
		GameSpyStagingRoom *game = *sglIt;
		if (game)
		{
			Int index = insertGame(win, game, showMap);
			if (game->getID() == selectedID)
			{
				indexToSelect = index;
			}
		}
	}

	clearBuddyGames();

	// restore selection
	GadgetListBoxSetSelected(win, indexToSelect); // even for -1, so we can disable the 'Join Game' button
//	if(prevPos > 10)
		GadgetListBoxSetTopVisibleEntry( win, prevPos  );//+ 1

	if (indexToSelect < 0 && selectedID)
	{
		TheWindowManager->winSetLoneWindow(nullptr);
	}
}

#endif // GENERALS_ONLINE

void RefreshGameInfoListBox( GameWindow *mainWin, GameWindow *win )
{
//	if (!mainWin || !win)
//		return;
//
//	GadgetListBoxReset(win);
//
//	Int selected = -1;
//	GadgetListBoxGetSelected(mainWin, &selected);
//	if (selected < 0)
//	{
//		return;
//	}
//
//	Int selectedID = (Int)GadgetListBoxGetItemData(mainWin, selected);
//	if (selectedID < 0)
//	{
//		return;
//	}
//
//	StagingRoomMap *srm = TheGameSpyInfo->getStagingRoomList();
//	StagingRoomMap::iterator srmIt = srm->find(selectedID);
//	if (srmIt != srm->end())
//	{
//		GameSpyStagingRoom *theRoom = srmIt->second;
//		theRoom->cleanUpSlotPointers();
//
//		// game name
////		GadgetListBoxAddEntryText(listboxLobbyGameInfo, theRoom->getGameName(), GameSpyColor[GSCOLOR_DEFAULT], -1);
//
//		const LadderInfo * li = TheLadderList->findLadder(theRoom->getLadderIP(), theRoom->getLadderPort());
//		if (li)
//		{
//			UnicodeString tmp;
//			tmp.format(TheGameText->fetch("TOOLTIP:LadderName"), li->name.str());
//			GadgetListBoxAddEntryText(listboxLobbyGameInfo, tmp, GameSpyColor[GSCOLOR_DEFAULT], -1);
//		}
//		else if (theRoom->getLadderPort())
//		{
//			GadgetListBoxAddEntryText(listboxLobbyGameInfo, TheGameText->fetch("TOOLTIP:UnknownLadder"), GameSpyColor[GSCOLOR_DEFAULT], -1);
//		}
//		else
//		{
//			GadgetListBoxAddEntryText(listboxLobbyGameInfo, TheGameText->fetch("TOOLTIP:NoLadder"), GameSpyColor[GSCOLOR_DEFAULT], -1);
//		}
//
//		if (theRoom->getExeCRC() != TheGlobalData->m_exeCRC || theRoom->getIniCRC() != TheGlobalData->m_iniCRC)
//		{
//			GadgetListBoxAddEntryText(listboxLobbyGameInfo, TheGameText->fetch("TOOLTIP:InvalidGameVersionSingleLine"), GameSpyColor[GSCOLOR_DEFAULT], -1);
//		}
//
//		// map name
//		UnicodeString mapName;
//		const MapMetaData *md = TheMapCache->findMap(theRoom->getMap());
//		if (md)
//		{
//			mapName = md->m_displayName;
//		}
//		else
//		{
//			const char *start = theRoom->getMap().reverseFind('\\');
//			if (start)
//			{
//				++start;
//			}
//			else
//			{
//				start = theRoom->getMap().str();
//			}
//			mapName.translate( start );
//		}
//
//		GadgetListBoxAddEntryText(listboxLobbyGameInfo, mapName, GameSpyColor[GSCOLOR_DEFAULT], -1);
//
//		// player list (rank, win/loss, side)
//		for (Int i=0; i<MAX_SLOTS; ++i)
//		{
//			const GameSpyGameSlot *slot = theRoom->getGameSpySlot(i);
//			if (slot && slot->isHuman())
//			{
//				UnicodeString theName, theRating, thePlayerTemplate;
//				Int colorIdx = slot->getColor();
//				theName = slot->getName();
//				theRating.format(L" (%d-%d)", slot->getWins(), slot->getLosses());
//				const PlayerTemplate * pt = ThePlayerTemplateStore->getNthPlayerTemplate(slot->getPlayerTemplate());
//				if (pt)
//				{
//					thePlayerTemplate = pt->getDisplayName();
//				}
//				else
//				{
//					thePlayerTemplate = TheGameText->fetch("GUI:Random");
//				}
//
//				UnicodeString theText;
//				theText.format(L"%ls - %ls - %ls", theName.str(), thePlayerTemplate.str(), theRating.str());
//
//				Int theColor = GameSpyColor[GSCOLOR_DEFAULT];
//				const MultiplayerColorDefinition *mcd = TheMultiplayerSettings->getColor(colorIdx);
//				if (mcd)
//				{
//					theColor = mcd->getColor();
//				}
//
//				GadgetListBoxAddEntryText(listboxLobbyGameInfo, theText, theColor, -1);
//			}
//		}
//	}

}

// ---------------------------------------------------------------------------
// compute pixel offset for a game list row
// ---------------------------------------------------------------------------
int GetGameListRowPixelOffsetForRow(GameWindow* window, int rowIndex, int rowHeight)
{
	if (!window)
		return 0;

	// We rely on listbox item data storing lobbyID, like RefreshGameListBox uses
	Int lobbyID = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(window, rowIndex)));
	if (lobbyID == 0)
		return 0;

    GameWindow* mainGameList = GetGameListBox();

    int animKey;
    if (window == mainGameList)
    {
        // For the main game list: use lobbyID
        animKey = lobbyID;
    }
    else
    {
        // For all other lists: keep per row key to avoid overlap
        animKey = lobbyID * 1024 + rowIndex;
    }


	// Get smoothed "visual index" for this lobbyID
	float visualIndex = UpdateAndGetGameRowIndex(animKey, (float)rowIndex);

	// Offset = (visualIndex - logicalIndex) * rowHeight
	float offsetRows = visualIndex - (float)rowIndex;
	int pixelOffset = (int)(offsetRows * (float)rowHeight);

	return pixelOffset;
}


void RefreshGameListBoxes( void )
{
	GameWindow *main = GetGameListBox();
	GameWindow *info = GetGameInfoListBox();

	RefreshGameListBox( main, (info == nullptr) );

	if (info)
	{
		RefreshGameInfoListBox( main, info );
	}
}

void ToggleGameListType()
{
	isSmall = !isSmall;
	if(isSmall)
	{
		parentGameListLarge->winHide(TRUE);
//		parentGameListSmall->winHide(FALSE);
	}
	else
	{
		parentGameListLarge->winHide(FALSE);
//		parentGameListSmall->winHide(TRUE);
	}

	RefreshGameListBoxes();
}

// for use by GameWindow::winSetTooltipFunc
// displays the Army Tooltip for the player templates
void playerTemplateComboBoxTooltip(GameWindow *wndComboBox, WinInstanceData *instData, UnsignedInt mouse)
{
	Int index = 0;
	GadgetComboBoxGetSelectedPos(wndComboBox, &index);
	Int templateNum = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetComboBoxGetItemData(wndComboBox, index)));
	UnicodeString ustringTooltip;
	if (templateNum == -1)
	{
			// the "Random" template is always first
			ustringTooltip = TheGameText->fetch("TOOLTIP:BioStrategyLong_Random");
	}
	else
	{
		const PlayerTemplate *playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(templateNum);
		if (playerTemplate)
		{
			ustringTooltip = TheGameText->fetch(playerTemplate->getTooltip());
		}
	}
	TheMouse->setCursorTooltip(ustringTooltip);
}

// -----------------------------------------------------------------------------

// for use by GameWindow::winSetTooltipFunc
// displays the Army Tooltip for the player templates
void playerTemplateListBoxTooltip(GameWindow *wndListBox, WinInstanceData *instData, UnsignedInt mouse)
{
	Int x, y, row, col;
	x = LOLONGTOSHORT(mouse);
	y = HILONGTOSHORT(mouse);
	GadgetListBoxGetEntryBasedOnXY(wndListBox, x, y, row, col);
	if (row == -1 || col == -1)
		return;

	Int templateNum = static_cast<Int>(reinterpret_cast<intptr_t>(GadgetListBoxGetItemData(wndListBox, row, col)));
	UnicodeString ustringTooltip;
	if (templateNum == -1)
	{
			// the "Random" template is always first
			ustringTooltip = TheGameText->fetch("TOOLTIP:BioStrategyLong_Random");
	}
	else
	{
		const PlayerTemplate *playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(templateNum);
		if (playerTemplate)
		{
			ustringTooltip = TheGameText->fetch(playerTemplate->getTooltip());
		}
	}

	// use no tooltip delay here
	TheMouse->setCursorTooltip(ustringTooltip, 0);
}
