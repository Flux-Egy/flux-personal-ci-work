// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 Flux presence counter (owner): how many Flux clients are online
// and how many search in Quick Match, per playlist. GeneralsOnline's service has no per-platform count, so each client
// reports itself to Flux's own counter (tools/presence: a Cloudflare Worker) and reads the counts in the same reply.
//
// Sent: a random id made at every game start, the state (online / searching / leaving) and the Quick Match playlist id.
// Never sent: the GeneralsOnline token (service auth is off for these requests), the account, the player name, a
// device id. Off when the game folder holds gx_presence_off.txt (launcher: Diagnostics) or the counter URL is empty
// (signed settings key presence_url; "off" stops it).

#pragma once

#include <cstdint>

namespace GXPresence
{
	/** From NGMP_OnlineServicesManager::Tick(): reports on schedule and on every state change. */
	void Tick();

	/** True once a reply came back (the counts below are real). */
	bool Known();

	/** Flux clients logged in to GeneralsOnline now (this one included). */
	int Online();

	/** Flux clients searching in Quick Match now: on one playlist, or on all of them. */
	int QuickMatch(uint16_t playlistID);
	int QuickMatchTotal();
}
