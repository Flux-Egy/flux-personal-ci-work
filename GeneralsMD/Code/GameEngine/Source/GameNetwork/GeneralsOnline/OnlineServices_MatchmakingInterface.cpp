#include "GameNetwork/GeneralsOnline/NGMP_interfaces.h"
#include "GameNetwork/GeneralsOnline/json.hpp"
#include "GameNetwork/GeneralsOnline/HTTP/HTTPManager.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_Init.h"

#include <cstdio>

NGMP_OnlineServices_MatchmakingInterface::NGMP_OnlineServices_MatchmakingInterface()
{

}

void NGMP_OnlineServices_MatchmakingInterface::RetrievePlaylists(std::function<void(std::vector<PlaylistEntry>)> callbackOnComplete)
{
	std::string strURI = NGMP_OnlineServicesManager::GetAPIEndpoint("Matchmaking/Playlists");
	std::map<std::string, std::string> mapHeaders;

	NGMP_OnlineServicesManager::GetInstance()->GetHTTPManager()->SendGETRequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, [=](bool bSuccess, int statusCode, std::string strBody, HTTPRequest* pReq)
		{
			// TODO_NGMP: Error handling
			try
			{
				nlohmann::json jsonObject = nlohmann::json::parse(strBody);

				std::vector<PlaylistEntry> vecPlaylists;
				for (const auto& playlistEntryIter : jsonObject["playlists"])
				{
					PlaylistEntry playlistEntry;
					playlistEntryIter["PlaylistID"].get_to(playlistEntry.PlaylistID);
					playlistEntryIter["Name"].get_to(playlistEntry.Name);
					playlistEntryIter["MinPlayers"].get_to(playlistEntry.MinPlayers);
					playlistEntryIter["DesiredPlayers"].get_to(playlistEntry.DesiredPlayers);
					// GeneralsX @bugfix Android port 07/11/2026 - ported from upstream GeneralsOnline, used by WOLQuickMatchMenu.cpp
					playlistEntryIter["MinSelectedMaps"].get_to(playlistEntry.MinSelectedMaps);
					playlistEntryIter["AllowTeams"].get_to(playlistEntry.AllowTeams);
					playlistEntryIter["TeamSize"].get_to(playlistEntry.TeamSize);
					playlistEntryIter["AllowArmySelection"].get_to(playlistEntry.AllowArmySelection);
					playlistEntryIter["GracePeriodAtMinPlayersMSec"].get_to(playlistEntry.GracePeriodAtMinPlayersMSec);

					// maps
					for (const auto& mapEntryIter : playlistEntryIter["Maps"])
					{
						PlaylistMapEntry mapEntry;

						mapEntryIter["Name"].get_to(mapEntry.Name);
						mapEntryIter["Path"].get_to(mapEntry.Path);
						mapEntryIter["Custom"].get_to(mapEntry.Custom);

						playlistEntry.Maps.push_back(mapEntry);
					}

					vecPlaylists.push_back(playlistEntry);
				}

				// cache
				m_vecCachedPlaylists = vecPlaylists;

				// invoke callback
				if (callbackOnComplete != nullptr)
				{
					callbackOnComplete(vecPlaylists);
				}
			}
			catch (...)
			{

			}

		});
}

void NGMP_OnlineServices_MatchmakingInterface::WidenSearch()
{
	std::map<std::string, std::string> mapHeaders;
	std::string strURI = NGMP_OnlineServicesManager::GetAPIEndpoint("Matchmaking/Widen");
	fprintf(stderr, "[GX-QM] WidenSearch: sending POST %s\n", strURI.c_str());
	fflush(stderr);
	NGMP_OnlineServicesManager::GetInstance()->GetHTTPManager()->SendPOSTRequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, "", [=](bool bSuccess, int statusCode, std::string strBody, HTTPRequest* pReq)
		{
			fprintf(stderr, "[GX-QM] WidenSearch RESPONSE: status=%d success=%s body=%s\n",
				statusCode, bSuccess ? "true" : "false", strBody.c_str());
			fflush(stderr);
		});
}

void NGMP_OnlineServices_MatchmakingInterface::StartMatchmaking(uint16_t playlistID, std::vector<int> vecSelectedMapIndexes, std::function<void(bool)> fnCallback)
{
	nlohmann::json j;
	j["playlist"] = playlistID;
	j["maps"] = vecSelectedMapIndexes;
	// GeneralsX @bugfix Flux Build v1.1.2 23/10/2026 QuickMatch must advertise the PC-spoof
	// checksum the launcher opted into. m_exeCRC is a shared writable field (lobby join,
	// /forcerelay, debug f_fakeCRC), so reading it here could send 0 or the native Android CRC
	// after an unrelated lobby action. The override is captured once in GlobalData::init().
	UnsignedInt qmExeCRC = 0;
	if (TheGlobalData->m_exeCRCOverrideActive && TheGlobalData->m_exeCRCOverride != 0)
	{
		qmExeCRC = TheGlobalData->m_exeCRCOverride;
	}
	else if (TheGlobalData->m_exeCRC != 0 && TheGlobalData->m_exeCRC != 4265514697U)
	{
		qmExeCRC = TheGlobalData->m_exeCRC;
	}
	else
	{
		qmExeCRC = 560676586U; // Standard PC GeneralsOnline 100126_QFE6 checksum
	}
	j["exe_crc"] = qmExeCRC;
	j["ini_crc"] = (TheGlobalData->m_iniCRC != 0) ? TheGlobalData->m_iniCRC : 2180732466U;

	std::map<std::string, std::string> mapHeaders;
	mapHeaders["Content-Type"] = "application/json";
	std::string strPostData = j.dump();
	std::string strURI = NGMP_OnlineServicesManager::GetAPIEndpoint("Matchmaking");

	fprintf(stderr, "[GX-QM] StartMatchmaking: sending PUT %s\n", strURI.c_str());
	fprintf(stderr, "[GX-QM] StartMatchmaking payload: %s\n", strPostData.c_str());
	fprintf(stderr, "[GX-QM] StartMatchmaking exe_crc=%u ini_crc=%u (pc_spoof=%s)\n",
		(unsigned)qmExeCRC, (unsigned)j["ini_crc"].get<unsigned>(),
		TheGlobalData->m_exeCRCOverrideActive ? "on" : "off");
	fflush(stderr);

	NGMP_OnlineServicesManager::GetInstance()->GetHTTPManager()->SendPUTRequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, strPostData.c_str(), [=](bool bSuccess, int statusCode, std::string strBody, HTTPRequest* pReq)
		{
			fprintf(stderr, "[GX-QM] StartMatchmaking RESPONSE: status=%d success=%s body=%s\n",
				statusCode, bSuccess ? "true" : "false", strBody.c_str());
			fflush(stderr);
			try
			{
				if (bSuccess && (statusCode == 200 || statusCode == 201))
				{
					// Matchmaking queue joined successfully
				}
				else
				{
					fprintf(stderr, "[GX-QM] ERROR: Matchmaking PUT rejected: status=%d body=%s\n",
						statusCode, strBody.c_str());
					fflush(stderr);
				}

				if (fnCallback != nullptr)
				{
					fnCallback(bSuccess && (statusCode == 200 || statusCode == 201));
				}
			}
			catch (...)
			{

			}
		});
}

void NGMP_OnlineServices_MatchmakingInterface::CancelMatchmaking()
{
	nlohmann::json j;

	std::map<std::string, std::string> mapHeaders;
	mapHeaders["Content-Type"] = "application/json";
	std::string strPostData = j.dump();
	std::string strURI = NGMP_OnlineServicesManager::GetAPIEndpoint("Matchmaking");
	fprintf(stderr, "[GX-QM] CancelMatchmaking: sending DELETE %s\n", strURI.c_str());
	fflush(stderr);
	NGMP_OnlineServicesManager::GetInstance()->GetHTTPManager()->SendDELETERequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, strPostData.c_str(), [=](bool bSuccess, int statusCode, std::string strBody, HTTPRequest* pReq)
		{
			fprintf(stderr, "[GX-QM] CancelMatchmaking RESPONSE: status=%d success=%s body=%s\n",
				statusCode, bSuccess ? "true" : "false", strBody.c_str());
			fflush(stderr);
		});

	// also reset host migration flags on lobby
	NGMP_OnlineServices_LobbyInterface* pLobbyInterface = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_LobbyInterface>();
	if (pLobbyInterface != nullptr)
	{
		pLobbyInterface->LeaveCurrentLobby();

		pLobbyInterface->ResetHostMigrationFlags();
	}
}
