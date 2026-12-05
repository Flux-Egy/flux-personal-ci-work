#pragma once

#include "NGMP_include.h"
#if defined(_WIN32)
#include <ws2ipdef.h>
#endif
#include <steam/steamnetworkingsockets.h>
#include "GameNetwork/PeerTransport/GnsPeerTransport.h" // GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2 (from GeneralsOnline genonline-client, GPL)
#include <set>
#include <deque> // GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224
#include <map>
#if defined(GX_MATCHKEYS)
#include "GameNetwork/MatchKeys.h"
#endif
#include "GameNetwork/PacketFeedback.h"
#include <chrono>
#include <utility>
#include <vector>
// GeneralsX @bugfix Android port 12/07/2026 - EConnectionState used to be
// defined locally right here (this file is from the older go_int 32ae5135
// snapshot); it's now canonically declared in PluginInterfaces.h (ported
// later from go_client/main for the anticheat plugin interface, which
// AnticheatPlugInterface::StartSignalling/DisconnectPlayer/etc. -- called
// from NetworkMesh.cpp -- already take as a parameter type). Two same-named
// enum classes in one translation unit is a hard redefinition error, so this
// now just includes the one true definition instead of shadowing it.
#include "GameNetwork/GeneralsOnline/PluginInterfaces.h"

class NetRoom_ChatMessagePacket;

// trivial signalling client interface
class ISignalingClient
{
public:
	virtual ISteamNetworkingConnectionSignaling* CreateSignalingForConnection(const SteamNetworkingIdentity& identityPeer, SteamNetworkingErrMsg& errMsg) = 0;

	virtual void Poll() = 0;

	/// Disconnect from the server and close down our polling thread.
	virtual void Release() = 0;
};

class NetworkMesh;
class PlayerConnection
{
public:
	PlayerConnection()
	{
		
	}

	PlayerConnection(int64_t userID, HSteamNetConnection hSteamConnection);

	EConnectionState GetState() const { return m_State; }

	int SendGamePacket(void* pBuffer, uint32_t totalDataSize);

	void UpdateLatencyHistogram();

	bool IsIPV4();
	bool IsDirect()
	{
		std::string strConnectionType = GetConnectionType();
		return strConnectionType.find("Relayed") == std::string::npos;
	}

	int Recv(SteamNetworkingMessage_t** pMsg);

	// GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2 (from GeneralsOnline genonline-client, GPL): the link goes through the
	// ported GnsPeerTransport. The mesh still owns the handle (m_hSteamConnection); Gns() keeps the transport's copy in step.
	GnsPeerTransport& Gns()
	{
		m_gns.SetHandle(m_hSteamConnection);
		return m_gns;
	}
	bool CanSend() { return Gns().CanSend(); }
	/// Sends one message that already starts with its channel byte.
	int SendFramed(const uint8_t* data, size_t len, int sendFlags) { return Gns().SendFramed(data, len, sendFlags); }
	/// Hands the received messages (channel byte first) to handler, -1 without a connection.
	int ReceiveFrames(int maxFrames, const PeerFrameHandler& handler);

	// netv2 handshake state (channel HELLO): 0 = the peer has not said, 1 = old Flux, >= 2 = netv2 peer.
	int m_peerProtocol = 0;
	uint32_t m_peerBuildTag = 0;
	bool m_helloSent = false;
	int64_t m_lastHelloMs = 0;
	int64_t m_connectedSinceMs = 0;	///< steady ms when the link was first seen up, 0 while it is down
	bool m_peerLegacy = false;		///< connected long enough without a HELLO: an old Flux (or one in gx_netv1 mode)
	bool IsPeerV2() const { return m_peerProtocol >= 2; }
	// // GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2 (from GeneralsOnline genonline-client, GPL): the packet envelope of netv2 (GAME_V2 channel): sequence numbers out, loss feedback in
	size_t ConsumeEnvelope(const uint8_t* data, size_t len);
	int SendEnveloped(const uint8_t* payload, size_t len, int sendFlags);
	bool GetOutgoingLoss(int windowMs, PacketFeedback::Summary& summary);	///< how the packets to the peer fared, from the peer's reports
	bool GetIncomingLoss(int windowMs, PacketFeedback::Summary& summary);	///< how the packets of the peer arrived here
	PacketFeedback m_feedback;
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 Before the match transport reads the link (the lobby), the mesh reads it: HELLO and KEYS
	// are handled at once, anything else is held here, in order, for the transport's first ReceiveFrames.
	struct HeldFrame { std::vector<uint8_t> data; int64_t arrivalMs; };
	std::deque<HeldFrame> m_heldFrames;
	void ResetHandshake()
	{
		m_peerProtocol = 0;
		m_peerBuildTag = 0;
		m_helloSent = false;
		m_lastHelloMs = 0;
		m_connectedSinceMs = 0;
		m_peerLegacy = false;
		m_feedback.Reset();
		m_heldFrames.clear(); // GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 nothing of a closed link reaches the next match
	}

	int GetHighestHistoricalLatency()
	{
		int highestLatency = 0;
		for (int latencyHistory : m_vecLatencyHistory)
		{
			if (latencyHistory > highestLatency)
			{
				highestLatency = latencyHistory;
			}
		}

		return highestLatency;
	}

	std::vector<int> m_vecLatencyHistory;
	std::string GetStats();

	std::string GetConnectionType();

	void UpdateState(EConnectionState newState, NetworkMesh* pOwningMesh);
	void SetDisconnected(bool bWasError, NetworkMesh* pOwningMesh, bool bIsRetrying);
	
	int64_t m_userID = -1;

	EConnectionState m_State = EConnectionState::NOT_CONNECTED;
	
	int64_t pingSent = -1;

	int m_SignallingAttempts = 0;
	
	int GetLatency();
	int GetJitter();
	float GetConnectionQuality();
	int ComputeConnectionScore();

	HSteamNetConnection m_hSteamConnection = k_HSteamNetConnection_Invalid;

private:
	GnsPeerTransport m_gns{ -1, k_HSteamNetConnection_Invalid };	// GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2
};

struct LobbyMemberEntry;

struct QueuedGamePacket
{
	CBitStream* m_bs = nullptr;
	int64_t m_userID = -1;
};

class NetworkMesh
{
public:
	NetworkMesh();

	~NetworkMesh()
	{
		if (m_pSignaling != nullptr)
		{
			delete m_pSignaling;
			m_pSignaling = nullptr;
		}
	}

	void Flush();

	void RegisterConnectivity(int64_t userID);
	void UpdateConnectivity(PlayerConnection* connection);

	std::function<void(int64_t, std::wstring, PlayerConnection*)> m_cbOnConnected = nullptr;
	void RegisterForConnectionEvents(std::function<void(int64_t, std::wstring, PlayerConnection*)> cb)
	{
		m_cbOnConnected = cb;
	}

	void DeregisterForConnectionEvents()
	{
		m_cbOnConnected = nullptr;
	}

	int getMaximumLatency()
	{
		int highestLatency = 0;

		for (auto& kvPair : m_mapConnections)
		{
			PlayerConnection& conn = kvPair.second;
			if (conn.GetLatency() > highestLatency)
			{
				highestLatency = conn.GetLatency();
			}
		}

		return highestLatency;
	}

	Real getMaximumHistoricalLatency()
	{
		int highestLatency = 0;

		for (auto& kvPair : m_mapConnections)
		{
			PlayerConnection& conn = kvPair.second;
			if (conn.GetHighestHistoricalLatency() > highestLatency)
			{
				highestLatency = conn.GetHighestHistoricalLatency();
			}
		}

		return Real(highestLatency);
	}


	std::queue<QueuedGamePacket> m_queueQueuedGamePackets;

	bool HasGamePacket();
	QueuedGamePacket RecvGamePacket();
	int SendGamePacket(void* pBuffer, uint32_t totalDataSize, int64_t userID);

	void StartConnectionSignalling(int64_t remoteUserID, uint16_t preferredPort);

	// GeneralsX @bugfix Android port 02/10/2026 A joining player's mesh is built before the
	// join response that carries its TURN credentials (see JoinLobby). Until they are applied,
	// signalling in both directions is held back, so no connection is ever negotiated without
	// a relay to fall back on.
	void AwaitTurnCredentials();
	void ApplyTurnCredentials(const std::string& strUsername, const std::string& strToken);

	void DisconnectUser(int64_t remoteUserID);
	void Disconnect();

	void Tick();

	// GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2: the protocol gate. HELLO says which Flux a peer runs; a peer that
	// never says is an old Flux. The host will not start a match while a peer is old or not yet known.
	void OnHello(int64_t userID, const uint8_t* data, size_t len);
	struct StartBlocker { int64_t userID; bool legacy; };	///< legacy: an old Flux, otherwise not known yet
	void GetVersionBlockers(std::vector<StartBlocker>& blockers);

	// GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2: MatchKeys. Peers swap Ed25519 public keys on channel 3 (KEYS, the
	// GeneralsOnline layout) once both said HELLO v2. This commit only exchanges, logs and counts; no peer is ever refused,
	// kicked or blocked because of a key, and the game packets are not signed yet.
	void OnKeyAnnouncement(int64_t userID, const uint8_t* data, size_t len);
	size_t GetKeyPeerCount() const;
	uint32_t GetKeyRejectCount() const { return m_keyRejects; }

	HSteamListenSocket GetListenSocketHandle() const { return m_hListenSock; }

	std::map<int64_t, PlayerConnection>& GetAllConnections()
	{
		return m_mapConnections;
	}

	PlayerConnection* GetConnectionForUser(int64_t user_id)
	{
		if (m_mapConnections.contains(user_id))
		{
			return &m_mapConnections[user_id];
		}

		return nullptr;
	}


private:
	std::map<int64_t, PlayerConnection> m_mapConnections;

	ISignalingClient* m_pSignaling = nullptr;

	HSteamListenSocket m_hListenSock = k_HSteamListenSocket_Invalid;

	std::string m_strTurnUsername;
	std::string m_strTurnToken;
	std::string m_strTurnUsernameString;
	std::string m_strTurnTokenString;

	void ReleaseDeferredSignalling();

	void SendHello(PlayerConnection& connection);
	void TickKeys(int64_t nowMs);
	uint32_t m_keyRejects = 0;
	struct KeySync { int64_t nextAnnounceMs = 0; int64_t nextStatusMs = 0; std::vector<uint8_t> lastStatus; };
	std::map<int64_t, KeySync> m_keySync;
#if defined(GX_MATCHKEYS)
	MatchKeys m_matchKeys;
#endif
	void UpdatePeerCompat();
	void NotifyLegacyPeer(int64_t userID);
	std::set<int64_t> m_setAnnouncedLegacy;	///< the host told the lobby about these old peers already, once each
	void ReadControlFrames(); // GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 HELLO/KEYS while no match transport reads the links

	bool m_bAwaitingTurnCredentials = false;
	std::chrono::steady_clock::time_point m_timeAwaitingTurnSince;
	std::vector<std::pair<int64_t, uint16_t>> m_vecDeferredSignalling;
};
