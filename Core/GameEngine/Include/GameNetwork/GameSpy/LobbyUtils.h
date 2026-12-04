/*
**	Command & Conquer Generals Zero Hour(tm)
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

// FILE: LobbyUtils.h //////////////////////////////////////////////////////
// Generals lobby utils
// Author: Matthew D. Campbell, Sept 2002

#pragma once

class GameWindow;
class UnicodeString;

GameWindow *GetGameListBox();
GameWindow *GetGameInfoListBox();
NameKeyType GetGameListBoxID();
NameKeyType GetGameInfoListBoxID();
void GrabWindowInfo();
void ReleaseWindowInfo();
void RefreshGameInfoListBox( GameWindow *mainWin, GameWindow *win );
void RefreshGameListBoxes();
void ToggleGameListType();

void playerTemplateComboBoxTooltip(GameWindow *wndComboBox, WinInstanceData *instData, UnsignedInt mouse);
void playerTemplateListBoxTooltip(GameWindow *wndListBox, WinInstanceData *instData, UnsignedInt mouse);

enum GameSortType CPP_11(: Int)
{
	GAMESORT_AGE_ASCENDING = 0, // was alpha
    GAMESORT_AGE_DESCENDING,	// was alpha
	GAMESORT_MAP_ASCENDING,		// was ping
	GAMESORT_MAP_DESCENDING,	// was ping
	// GeneralsX @feature Flux Build 04/12/2026 v1.5 Sorts of the clickable game list column headers (from GeneralsOnline genonline-client v2026.11, GPL)
	GAMESORT_ALPHA_ASCENDING,
	GAMESORT_ALPHA_DESCENDING,
	GAMESORT_PLAYERS_ASCENDING,
	GAMESORT_PLAYERS_DESCENDING,
	GAMESORT_PING_ASCENDING,
	GAMESORT_PING_DESCENDING,
};

Bool HandleSortButton( NameKeyType sortButton );
// GeneralsX @feature Flux Build 04/12/2026 v1.5 Lobby search box, details panel (from GeneralsOnline genonline-client v2026.11, GPL)
void SetLobbySearchText( const UnicodeString &text );	///< filters the game list by lobby and map name as you type
void UpdateLobbyGameDetails();												///< fills the game details panel for the selected game
void PopulateLobbyPlayerListbox();

enum LobbyGameModeFilter CPP_11(: Int)
{
    LOBBY_FILTER_ALL = 0,
    LOBBY_FILTER_1V1,
    LOBBY_FILTER_TEAM,
    LOBBY_FILTER_FFA,
    LOBBY_FILTER_AOD,
};
