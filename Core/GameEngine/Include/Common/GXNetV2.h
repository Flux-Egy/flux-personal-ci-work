/*
**	Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
**
**	This program is free software: you can redistribute it and/or modify it under the terms of the
**	GNU General Public License as published by the Free Software Foundation, either version 3 of the
**	License, or (at your option) any later version.
*/

// GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2 (ported from GeneralsOnline genonline-client, GPL): the switch
// between Flux's netv2 match netcode (GNS peer transport, packet envelope with loss feedback, adaptive redundancy,
// run-ahead cushion controller, match keys) and the old one. netv2 is ON by default. The kill switch is a file
// gx_netv1.txt in the game folder (or GX_NETV1 set), read once: the client then behaves as old Flux entirely (no
// HELLO, no envelope, old metrics layout) and v2 clients treat it as an old peer. Both sides of a match must use the
// same mode. (gx_netv2.txt, the opt-in of the test builds, is no longer read.)
//
// Peer channel byte table (first byte of every message on a mesh connection). Flux and GeneralsOnline both use it:
//   0 GAME        old game packet: TransportMessage (magic, crc, payload)
//   1 AC          anticheat traffic (GeneralsOnline only; Flux drops it and never sends it)
//   2 PING        GeneralsOnline link probe (reserved, Flux does not use it)
//   3 KEYS        match signing keys (GeneralsOnline layout; used by Flux in the match keys commit)
//   4 START       GeneralsOnline start run ahead handshake (reserved, not used by Flux)
//   5 SELECT      GeneralsOnline link race (reserved, not used by Flux)
//   6 HELLO       Flux protocol handshake, reliable: u8 kind(1), u16 protocol, u32 build tag, little endian
//   7 GAME_V2     Flux game packet with the packet envelope (u16 seq, u8 flags, optional loss feedback)
// 6 and 7 are free in both code bases (checked 05/12/2026).

#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace GXNetV2
{
	/// The wire protocol of the netv2 netcode. 1 (or no HELLO at all) = old Flux.
	constexpr uint16_t kProtocol = 2;
	/// Flux line that sent the HELLO, for logs and for "your Flux is older" detection later (1.5 = 1500).
	constexpr uint32_t kBuildTag = 1500;

	inline bool computeEnabled()
	{
		const char *env = getenv("GX_NETV1");
		if (env != nullptr && env[0] != '\0' && env[0] != '0')
			return false;

		FILE *marker = fopen("gx_netv1.txt", "r");
		if (marker != nullptr)
		{
			fclose(marker);
			return false;
		}
		return true;
	}

	inline bool enabled()
	{
		static const bool s_enabled = computeEnabled();
		return s_enabled;
	}

	/** One line in the engine log, the first time a match transport is set up. */
	inline void reportOnce()
	{
		static bool s_reported = false;
		if (s_reported)
			return;
		s_reported = true;
		fprintf(stderr, "[GX-NETV2] netv2 %s (protocol %u, gx_netv1.txt %s): the match uses the %s netcode\n",
			enabled() ? "on" : "off", enabled() ? (unsigned)kProtocol : 1u, enabled() ? "absent" : "found",
			enabled() ? "netv2 (GNS peer transport)" : "old (v1)");
		fflush(stderr);
	}
}
