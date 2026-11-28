// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 See GXPresence.h and tools/presence/README.md.

#include "GameNetwork/GeneralsOnline/GXPresence.h"
#include "GameNetwork/GeneralsOnline/NGMP_interfaces.h"
#include "GameNetwork/GeneralsOnline/json.hpp"
#include "GameNetwork/GeneralsOnline/HTTP/HTTPManager.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_Init.h"
#include "Common/GXRemoteConfig.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>

namespace GXPresence
{
	// The counter deployed from tools/presence; the signed settings (presence_url) can move it, or set it to "off" to
	// stop every report (GXRemoteConfig::get returns the fallback for an empty value, so empty cannot mean off).
	static const char *const kDefaultURL = "https://flux-presence.flux-generals.workers.dev/v1/presence";

	static const auto kOnlineInterval = std::chrono::seconds(300); // GeneralsX @tweak Flux Build 28/11/2026 v1.5 12219 was 180 s: room on the free plan
	static const auto kSearchInterval = std::chrono::seconds(60);

	namespace
	{
		enum class State { Off, Online, Searching };

		struct Status
		{
			bool decided = false;
			bool enabled = false;
			std::string url;
			std::string id;
			State sent = State::Off;
			uint16_t sentPlaylist = 0;
			bool inFlight = false;
			std::chrono::steady_clock::time_point sentAt; // a request dropped at teardown never calls back
			std::chrono::steady_clock::time_point next;
			bool known = false;
			int online = 0;
			std::map<int, int> quickMatch;
		};

		Status &status()
		{
			static Status s;
			return s;
		}

		std::string newId()
		{
			std::random_device rd;
			std::mt19937_64 gen((static_cast<uint64_t>(rd()) << 32) ^ rd()
				^ static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
			char buf[33];
			snprintf(buf, sizeof(buf), "%016llx%016llx", (unsigned long long)gen(), (unsigned long long)gen());
			return std::string(buf);
		}

		void decide(Status &s)
		{
			s.decided = true;
			// Relative on purpose, like gx_trace.txt: the engine runs in the game folder.
			if (FILE *marker = fopen("gx_presence_off.txt", "r"))
			{
				fclose(marker);
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[GX-PRESENCE] off (gx_presence_off.txt)");
				return;
			}
			s.url = GXRemoteConfig::get("presence_url", kDefaultURL);
			if (s.url.empty() || s.url == "off" || s.url == "0")
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[GX-PRESENCE] off (no counter URL)");
				return;
			}
			s.enabled = true;
			s.id = newId();
		}

		State currentState(uint16_t &playlist)
		{
			playlist = 0;
			NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
			if (auth == nullptr || !auth->IsLoggedIn())
				return State::Off;
			NGMP_OnlineServices_MatchmakingInterface *mm = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_MatchmakingInterface>();
			NGMP_OnlineServices_LobbyInterface *lobby = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_LobbyInterface>();
			// The queue flag is not cleared when a match is found; being in the arranged lobby (or its game) is not searching.
			if (mm != nullptr && mm->IsQueueActive() && (lobby == nullptr || !lobby->IsInLobby()))
			{
				playlist = mm->GetQueuedPlaylist();
				return State::Searching;
			}
			return State::Online;
		}

		void send(Status &s, State state, uint16_t playlist)
		{
			NGMP_OnlineServicesManager *mgr = NGMP_OnlineServicesManager::GetInstance();
			if (mgr == nullptr || mgr->GetHTTPManager() == nullptr)
				return;
			nlohmann::json j;
			j["id"] = s.id;
			j["s"] = state == State::Searching ? "qm" : state == State::Online ? "on" : "off";
			j["p"] = static_cast<int>(playlist);
			const std::string body = j.dump();

			s.inFlight = true;
			s.sentAt = std::chrono::steady_clock::now();
			s.sent = state;
			s.sentPlaylist = playlist;
			s.next = std::chrono::steady_clock::now() + (state == State::Searching ? kSearchInterval : kOnlineInterval);

			std::map<std::string, std::string> headers;
			headers["Content-Type"] = "application/json";
			mgr->GetHTTPManager()->SendPOSTRequest(s.url.c_str(), EIPProtocolVersion::DONT_CARE, headers, body.c_str(),
				[](bool bSuccess, int statusCode, std::string strBody, HTTPRequest *)
				{
					Status &st = status();
					st.inFlight = false;
					if (!bSuccess || statusCode != 200)
					{
						NetworkLog(ELogVerbosity::LOG_RELEASE, "[GX-PRESENCE] report failed (status %d)", statusCode);
						return;
					}
					try
					{
						nlohmann::json reply = nlohmann::json::parse(strBody);
						st.online = reply.value("online", 0);
						st.quickMatch.clear();
						if (reply.contains("qm") && reply["qm"].is_object())
						{
							for (auto it = reply["qm"].begin(); it != reply["qm"].end(); ++it)
								st.quickMatch[std::atoi(it.key().c_str())] = it.value().get<int>();
						}
						st.known = true;
					}
					catch (...)
					{
						NetworkLog(ELogVerbosity::LOG_RELEASE, "[GX-PRESENCE] unreadable reply");
					}
				},
				nullptr, 10000, true /* never the GeneralsOnline token */);
		}
	}

	void Tick()
	{
		Status &s = status();
		if (!s.decided)
			decide(s);
		if (s.inFlight && std::chrono::steady_clock::now() - s.sentAt > std::chrono::seconds(15))
			s.inFlight = false; // its 10 s timeout has passed: the request is gone (HTTPManager shut down)
		if (!s.enabled || s.inFlight)
			return;

		uint16_t playlist = 0;
		const State state = currentState(playlist);
		const bool changed = state != s.sent || (state == State::Searching && playlist != s.sentPlaylist);
		if (state == State::Off)
		{
			if (changed)
			{
				send(s, State::Off, 0); // logged out: leave the count now instead of after the TTL
				s.known = false;
			}
			return;
		}
		if (changed || std::chrono::steady_clock::now() >= s.next)
			send(s, state, playlist);
	}

	bool Known() { return status().known; }
	int Online() { return status().online; }

	int QuickMatch(uint16_t playlistID)
	{
		const std::map<int, int> &qm = status().quickMatch;
		auto it = qm.find(static_cast<int>(playlistID));
		return it != qm.end() ? it->second : 0;
	}

	int QuickMatchTotal()
	{
		int total = 0;
		for (const auto &entry : status().quickMatch)
			total += entry.second;
		return total;
	}
}
