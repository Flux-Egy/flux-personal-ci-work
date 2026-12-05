# GeneralsX @build Flux Build 05/12/2026 GO port: Flux's version of GeneralsOnline's
# GenOnline/cmake/core-gameengine.cmake (genonline-client v2026.11.0-rc.4 + POSIX PRs #3-#13).
#
# GeneralsOnline builds its code into both games through Core's source list. Flux enables it
# for Zero Hour on Android only (FLUX_GENONLINE): Generals and the desktop builds keep the
# engine as it was. So this file only collects the GeneralsOnline Core sources into
# FLUX_GENONLINE_CORE_SRC, and GenOnline/cmake/zerohour-gameengine.cmake adds them to the
# Zero Hour engine target, which is also where GENONLINE gets defined.
#
# Left out on purpose:
#   Source/Common/AdaptiveQuality.cpp   GO's 60 Hz render pacing; Flux keeps 30 Hz (GENONLINE_NO_ADAPTIVE_QUALITY)
#   GenOnline/DiscordRichPresence.cpp   no Discord client on Android (GENONLINE_NO_DISCORD)
#   Provider/GenOnlinePluginPlatformWin32.cpp  the POSIX counterpart is used, as in GO's own POSIX build
# GO moved the GameSpy thread/config sources to Source/GameNetwork/Online/GameSpy; the old
# copies in Source/GameNetwork/GameSpy stay in Core's list for Generals and compile empty when
# GENONLINE is defined.

if(NOT DEFINED FLUX_GENONLINE)
    set(FLUX_GENONLINE ${ANDROID} CACHE BOOL "Build Zero Hour with the GeneralsOnline (GO) network layer and UI")
endif()

set(FLUX_GENONLINE_CORE_SRC)
foreach(_flux_go_src IN ITEMS
    Include/Common/AdaptiveQuality.h
    Include/Common/AdaptiveQualityModel.h
    Include/Common/AdaptiveQualityPower.h
    Include/Common/GOUIColors.h
    Include/Common/StatsExporter.h
    Include/Common/MatchEvents.h
    Include/Common/LocalApiControl.h
    Include/Common/LocalApiLive.h
    Include/Common/LocalApiLobby.h
    Include/Common/LocalApiReaders.h
    Include/Common/LocalApiQuery.h
    Include/Common/StatsUploader.h
    Include/GameClient/GenOnlineCameraMenu.h
    Include/GameClient/GenOnlineChatWrap.h
    Include/GameClient/GenOnlineContextMenu.h
    Include/GameClient/GenOnlineUIKit.h
    Include/GameClient/GenOnlineMenus.h
    Include/GameClient/GenOnlineMiniProfile.h
    Include/GameClient/GenOnlineMotd.h
    Include/GameClient/GenOnlineMotdImages.h
    Include/GameClient/GenOnlineRankProgress.h
    Include/GameClient/GenOnlineSanctionDialog.h
    Include/GameClient/GenOnlineScoreScreenActions.h
    Include/GameClient/GenOnlineUserSection.h
    Include/GameClient/GUI/ChatCompletion.h
    Include/GameClient/GUI/ChatCompletionSets.h
    Include/GameClient/GUI/ChatMentions.h
    Include/GameClient/MapCacheJson.h
    Include/GameClient/MapPreviewIcons.h
    Include/GameClient/MapSelectList.h
    Include/GameNetwork/Online/GameSpy/GameSpyMatchmaking.h
    Include/GameNetwork/Online/GameSpy/GameSpyGameHooks.h
    Include/GameNetwork/Online/GameSpy/GameSpyProviderFactory.h
    Include/GameNetwork/Online/GameSpy/GameSpySession.h
    Include/GameNetwork/Online/IOnlineChat.h
    Include/GameNetwork/Online/IOnlineConfig.h
    Include/GameNetwork/Online/IOnlineGameHooks.h
    Include/GameNetwork/Online/IOnlineLadder.h
    Include/GameNetwork/Online/IOnlineLobbyState.h
    Include/GameNetwork/Online/IOnlineMatchmaking.h
    Include/GameNetwork/Online/IOnlinePresence.h
    Include/GameNetwork/Online/IOnlineResults.h
    Include/GameNetwork/Online/IOnlineSession.h
    Include/GameNetwork/Online/IOnlineStats.h
    Include/GameNetwork/Online/OnlineProviderFactory.h
    Include/GameNetwork/Online/OnlineProviderType.h
    Include/GameNetwork/Online/OnlineRpcTypes.h
    Include/GameNetwork/TransportFactory.h
    Include/GameNetwork/UDPTransport.h
    Source/Common/GOUIColors.cpp
    Source/Common/StatsExporter.cpp
    Source/Common/MatchEvents.cpp
    Source/Common/LocalApiControl.cpp
    Source/Common/LocalApiLive.cpp
    Source/Common/LocalApiLobby.cpp
    Source/Common/LocalApiReaders.cpp
    Source/Common/LocalApiQuery.cpp
    Source/Common/StatsUploader.cpp
    Source/GameClient/GUI/ChatCompletion.cpp
    Source/GameClient/GUI/ChatCompletionSets.cpp
    Source/GameClient/GUI/ChatMentions.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineBuddyOverlay.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineCameraMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineChatWrap.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineCommunicator.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineGameSetupMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineContextMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineMotd.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineMotdImages.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineRankProgress.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineUIKit.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineLobbyMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineLoginMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineUserSection.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineMapSelectMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineMiniProfile.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineSanctionDialog.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineScoreScreenActions.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineOptionsMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlinePlayerInfoOverlay.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlinePopupHostGame.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlinePopupJoinGame.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineQuickMatchMenu.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GenOnline/GenOnlineWelcomeMenu.cpp
    Source/GameClient/GUI/MapSelectList.cpp
    Source/GameClient/MapCacheJson.cpp
    Source/GameClient/MapPreviewIcons.cpp
    Source/GameNetwork/Online/GameSpy/BuddyThread.cpp
    Source/GameNetwork/Online/GameSpy/GSConfig.cpp
    Source/GameNetwork/Online/GameSpy/GameResultsThread.cpp
    Source/GameNetwork/Online/GameSpy/GameSpyGameHooks.cpp
    Source/GameNetwork/Online/GameSpy/GameSpyMatchmaking.cpp
    Source/GameNetwork/Online/GameSpy/GameSpyProviderFactory.cpp
    Source/GameNetwork/Online/GameSpy/GameSpySession.cpp
    Source/GameNetwork/Online/GameSpy/LadderDefs.cpp
    Source/GameNetwork/Online/GameSpy/PeerDefs.cpp
    Source/GameNetwork/Online/GameSpy/PeerThread.cpp
    Source/GameNetwork/Online/GameSpy/PersistentStorageThread.cpp
    Source/GameNetwork/Online/OnlineProviderFactory.cpp
    Include/GameNetwork/PeerTransport/PeerTransport.h
    Include/GameNetwork/PeerTransport/GnsNetworkConfig.h
    Include/GameNetwork/PeerTransport/GnsPeerNetwork.h
    Include/GameNetwork/PeerTransport/GnsPeerTransport.h
    Include/GameNetwork/PeerTransport/PeerRouteLabel.h
    Include/GameNetwork/PeerTransport/PeerSignalChannel.h
    Include/GameNetwork/PeerTransport/PluginPeerTransport.h
    Source/GameNetwork/PeerTransport/GnsPeerNetwork.cpp
    Source/GameNetwork/PeerTransport/GnsPeerTransport.cpp
    Source/GameNetwork/PeerTransport/PeerRouteLabel.cpp
    Source/GameNetwork/PeerTransport/PeerSignalChannel.cpp
    Source/GameNetwork/PeerTransport/PeerTransportLog.cpp
    Source/GameNetwork/PeerTransport/PluginPeerTransport.cpp
    Source/GameNetwork/TransportFactory.cpp
    Source/GameNetwork/UDPTransport.cpp
    Include/GameNetwork/GenOnline/json.hpp
    Include/GameNetwork/GenOnline/ConnectionRating.h
    Include/GameNetwork/GenOnline/MatchKeys.h
    Include/GameNetwork/GenOnline/NetworkMesh.h
    Include/GameNetwork/GenOnline/NetBytes.h
    Include/GameNetwork/GenOnline/PacketFeedback.h
    Include/GameNetwork/GenOnline/GenOnlineDefines.h
    Include/GameNetwork/GenOnline/GenOnlineGame.h
    Include/GameNetwork/GenOnline/GenOnlineInclude.h
    Include/GameNetwork/GenOnline/GenOnlineInterfaces.h
    Include/GameNetwork/GenOnline/GenOnlineTypes.h
    Include/GameNetwork/GenOnline/GenOnlineAnticheatKind.h
    Include/GameNetwork/GenOnline/GenOnlineAuth.h
    Include/GameNetwork/GenOnline/GenOnlineInit.h
    Include/GameNetwork/GenOnline/GenOnlineLobbyInterface.h
    Include/GameNetwork/GenOnline/GenOnlineMainMenuUtils.h
    Include/GameNetwork/GenOnline/GenOnlineChatFilter.h
    Include/GameNetwork/GenOnline/GenOnlineChatFilterList.h
    Include/GameNetwork/GenOnline/GenOnlineOptionValues.h
    Include/GameNetwork/GenOnline/GenOnlineRegionPing.h
    Include/GameNetwork/GenOnline/GenOnlineModeration.h
    Include/GameNetwork/GenOnline/GenOnlineRoomsInterface.h
    Include/GameNetwork/GenOnline/GenOnlineStatsInterface.h
    Include/GameNetwork/GenOnline/GenOnlineSocialInterface.h
    Include/GameNetwork/GenOnline/GenOnlineMatchmakingInterface.h
    Include/GameNetwork/GenOnline/GenOnlineClientDescription.h
    Include/GameNetwork/GenOnline/GenOnlineClientFile.h
    Include/GameNetwork/GenOnline/GenOnlineGameFolder.h
    Include/GameNetwork/GenOnline/GenOnlineCrashReport.h
    Include/GameNetwork/GenOnline/GenOnlinePluginRoles.h
    Include/GameNetwork/GenOnline/GenOnlineSettings.h
    Include/GameNetwork/GenOnline/HTTP/HTTPManager.h
    Include/GameNetwork/GenOnline/HTTP/HTTPRequest.h
    Include/GameNetwork/GenOnline/GenOnlineTransport.h
    Include/GameNetwork/GenOnline/AntiCheat/GenOnlineAntiCheat.h
    Include/GameNetwork/GenOnline/Provider/GenOnlineGameHooks.h
    Include/GameNetwork/GenOnline/Provider/GenOnlineNetworkOverlay.h
    Include/GameNetwork/GenOnline/GenOnlineLocalApiPipe.h
    Include/GameNetwork/GenOnline/Provider/GenOnlinePluginHost.h
    Include/GameNetwork/GenOnline/Provider/GenOnlinePluginKeys.h
    Include/GameNetwork/GenOnline/Provider/GenOnlinePluginPlatform.h
    Include/GameNetwork/GenOnline/Provider/GenOnlinePluginTrust.h
    Include/GameNetwork/GenOnline/Provider/GenOnlineProviderFactory.h
    Include/GameNetwork/GenOnline/Provider/GenOnlineResults.h
    Include/GameNetwork/GenOnline/Realtime/RealtimeHubSession.h
    Include/GameNetwork/GenOnline/Realtime/RealtimeMessages.h
    Include/GameNetwork/GenOnline/Realtime/RealtimeProtocol.h
    Include/GameNetwork/GenOnline/Realtime/RealtimeSignIn.h
    Include/GameNetwork/GenOnline/GenOnlineSignIn.h
    Include/GameNetwork/GenOnline/GenOnlineRealtimeBridge.h
    Include/GameNetwork/GenOnline/WifiLowLatency.h
    Source/GameNetwork/GenOnline/CredentialStore.cpp
    Source/GameNetwork/GenOnline/GenOnlineHelpers.cpp
    Source/GameNetwork/GenOnline/GenOnlineGame.cpp
    Source/GameNetwork/GenOnline/ProxyLogin.cpp
    Source/GameNetwork/GenOnline/ServiceConnectionPolicy.cpp
    Source/GameNetwork/GenOnline/ServiceEndpointPolicy.cpp
    Source/GameNetwork/GenOnline/GenOnlineClientDescription.cpp
    Source/GameNetwork/GenOnline/GenOnlineClientFile.cpp
    Source/GameNetwork/GenOnline/GenOnlineGameFolder.cpp
    Source/GameNetwork/GenOnline/GenOnlineChatFilterList.cpp
    Source/GameNetwork/GenOnline/GenOnlineOptionValues.cpp
    Source/GameNetwork/GenOnline/GenOnlineRegionPing.cpp
    Source/GameNetwork/GenOnline/GenOnlinePluginRoles.cpp
    Source/GameNetwork/GenOnline/GenOnlineSettings.cpp
    Source/GameNetwork/GenOnline/HTTP/HTTPManager.cpp
    Source/GameNetwork/GenOnline/HTTP/HTTPRequest.cpp
    Source/GameNetwork/GenOnline/ConnectionRating.cpp
    Source/GameNetwork/GenOnline/MatchKeys.cpp
    Source/GameNetwork/GenOnline/NetworkMesh.cpp
    Source/GameNetwork/GenOnline/PacketFeedback.cpp
    Source/GameNetwork/GenOnline/GenOnlineInit.cpp
    Source/GameNetwork/GenOnline/GenOnlineAnticheatKind.cpp
    Source/GameNetwork/GenOnline/GenOnlineAuth.cpp
    Source/GameNetwork/GenOnline/GenOnlineSignIn.cpp
    Source/GameNetwork/GenOnline/GenOnlineRealtimeBridge.cpp
    Source/GameNetwork/GenOnline/GenOnlineLobbyInterface.cpp
    Source/GameNetwork/GenOnline/GenOnlineMainMenuUtils.cpp
    Source/GameNetwork/GenOnline/GenOnlineModeration.cpp
    Source/GameNetwork/GenOnline/GenOnlineRoomsInterface.cpp
    Source/GameNetwork/GenOnline/GenOnlineStatsInterface.cpp
    Source/GameNetwork/GenOnline/GenOnlineSocialInterface.cpp
    Source/GameNetwork/GenOnline/GenOnlineMatchmakingInterface.cpp
    Source/GameNetwork/GenOnline/GenOnlineTransport.cpp
    Source/GameNetwork/GenOnline/Provider/GenOnlineGameHooks.cpp
    Source/GameNetwork/GenOnline/Provider/GenOnlineNetworkOverlay.cpp
    Source/GameNetwork/GenOnline/AntiCheat/GenOnlineAntiCheat.cpp
    Source/GameNetwork/GenOnline/GenOnlineLocalApiPipe.cpp
    Source/GameNetwork/GenOnline/Provider/GenOnlinePluginHost.cpp
    Source/GameNetwork/GenOnline/Provider/GenOnlinePluginTrust.cpp
    Source/GameNetwork/GenOnline/Provider/GenOnlineProviderFactory.cpp
    Source/GameNetwork/GenOnline/WifiLowLatency.cpp
    Source/GameNetwork/GenOnline/Provider/GenOnlinePluginPlatformPosix.cpp
)
    list(APPEND FLUX_GENONLINE_CORE_SRC "${CMAKE_SOURCE_DIR}/Core/GameEngine/${_flux_go_src}")
endforeach()
unset(_flux_go_src)
# GeneralsX @build Flux Build 05/12/2026 GO port: this file runs in Core/GameEngine's directory scope, which
# GeneralsMD/Code/GameEngine does not see; a global property carries the list there (zerohour-gameengine.cmake).
# Without it CI built none of GO's own sources and libmain.so failed to link (GenOnlineServicesManager, UDPTransport ...).
set_property(GLOBAL PROPERTY FLUX_GENONLINE_CORE_SRC "${FLUX_GENONLINE_CORE_SRC}")
