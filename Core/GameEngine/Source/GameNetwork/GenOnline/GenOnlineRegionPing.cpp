#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <winsock.h>
#include <fcntl.h>
#include <cstring>
#endif

#include "GameNetwork/GenOnline/GenOnlineRegionPing.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameLogic/GameLogic.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#if defined(_WIN32)
#pragma comment(lib, "ws2_32.lib")
#endif

using namespace GenOnlineRealtime;

namespace GenOnlineRegionPing
{

namespace
{

struct Measurement
{
	std::vector<PingBeacon> beacons;
	std::atomic<bool> bCancel{ false };
	std::atomic<bool> bDone{ false };
	// Written by the worker before bDone is set.
	LatencyMap result;
};

struct Target
{
	sockaddr_storage address = {};
	socklen_t addressLen = 0;
	int family = 0;
	bool bResolved = false;
	std::vector<int> samples;
};

bool MatchesEndpoint(const sockaddr_storage& a, const sockaddr_storage& b)
{
	if (a.ss_family != b.ss_family)
	{
		return false;
	}
	if (a.ss_family == AF_INET)
	{
		const auto* sa = reinterpret_cast<const sockaddr_in*>(&a);
		const auto* sb = reinterpret_cast<const sockaddr_in*>(&b);
		return sa->sin_addr.s_addr == sb->sin_addr.s_addr && sa->sin_port == sb->sin_port;
	}
	if (a.ss_family == AF_INET6)
	{
		const auto* sa = reinterpret_cast<const sockaddr_in6*>(&a);
		const auto* sb = reinterpret_cast<const sockaddr_in6*>(&b);
		return sa->sin6_port == sb->sin6_port && memcmp(&sa->sin6_addr, &sb->sin6_addr, sizeof(sa->sin6_addr)) == 0;
	}
	return false;
}

void SetSocketNonBlocking(SOCKET sock)
{
#if defined(_WIN32)
	u_long nonBlocking = 1;
	ioctlsocket(sock, FIONBIO, &nonBlocking);
#else
	const int flags = fcntl(sock, F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(sock, F_SETFL, flags | O_NONBLOCK);
	}
#endif
}

SOCKET OpenPingSocket(int family)
{
	SOCKET sock = socket(family, SOCK_DGRAM, IPPROTO_UDP);
	if (sock == INVALID_SOCKET)
	{
		return INVALID_SOCKET;
	}
	if (family == AF_INET6)
	{
		int v6Only = 1;
		setsockopt(sock, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6Only), sizeof(v6Only));
	}
	SetSocketNonBlocking(sock);
	return sock;
}

std::vector<PingBeacon> s_beacons;
bool s_bReadyPending = false;
int64_t s_lastMeasureMs = -1;
LatencyMap s_lastSent;
std::shared_ptr<Measurement> s_pRunning;

int64_t NowMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool IsMatchRunning()
{
	return TheGameLogic != nullptr && ((TheGameLogic->isInGame() && !TheGameLogic->isInShellGame()) || TheGameLogic->isLoadingMap());
}

// Dual-stack IPv4 + IPv6 / NAT64 UDP region ping so carrier 4G/5G IPv6 networks measure accurately.
void Measure(const std::shared_ptr<Measurement>& pMeasurement)
{
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
	{
		pMeasurement->bDone = true;
		return;
	}

	std::vector<Target> targets(pMeasurement->beacons.size());
	bool needV4 = false;
	bool needV6 = false;
	for (size_t i = 0; i < targets.size() && !pMeasurement->bCancel; ++i)
	{
		addrinfo hints = {};
		hints.ai_family = AF_UNSPEC;
		hints.ai_socktype = SOCK_DGRAM;
		addrinfo* pResult = nullptr;
		const std::string port = std::to_string(pMeasurement->beacons[i].port);
		if (getaddrinfo(pMeasurement->beacons[i].host.c_str(), port.c_str(), &hints, &pResult) == 0 && pResult != nullptr)
		{
			for (addrinfo* rp = pResult; rp != nullptr; rp = rp->ai_next)
			{
				if ((rp->ai_family == AF_INET || rp->ai_family == AF_INET6) && rp->ai_addrlen <= sizeof(sockaddr_storage))
				{
					memcpy(&targets[i].address, rp->ai_addr, rp->ai_addrlen);
					targets[i].addressLen = static_cast<socklen_t>(rp->ai_addrlen);
					targets[i].family = rp->ai_family;
					targets[i].bResolved = true;
					if (rp->ai_family == AF_INET6)
					{
						needV6 = true;
					}
					else
					{
						needV4 = true;
					}
					break;
				}
			}
		}
		if (pResult != nullptr)
			freeaddrinfo(pResult);
	}

	SOCKET sock4 = needV4 ? OpenPingSocket(AF_INET) : INVALID_SOCKET;
	SOCKET sock6 = needV6 ? OpenPingSocket(AF_INET6) : INVALID_SOCKET;
	if (sock4 != INVALID_SOCKET || sock6 != INVALID_SOCKET)
	{
		const size_t count = targets.size();
		// The sequence is round * count + target index.
		std::vector<int64_t> sentAt(PINGS_PER_REGION * count, -1);
		const int64_t start = NowMs();
		const int64_t deadline = start + (int64_t)(PINGS_PER_REGION - 1) * PING_SPACING_MS + REPLY_TIMEOUT_MS;
		int round = 0;
		while (!pMeasurement->bCancel)
		{
			int64_t now = NowMs();
			if (now >= deadline)
				break;
			if (round < PINGS_PER_REGION && now >= start + (int64_t)round * PING_SPACING_MS)
			{
				for (size_t i = 0; i < count; ++i)
				{
					if (!targets[i].bResolved)
						continue;
					SOCKET sendSock = targets[i].family == AF_INET6 ? sock6 : sock4;
					if (sendSock == INVALID_SOCKET)
						continue;
					const uint32_t sequence = (uint32_t)(round * count + i);
					const std::string payload = Payload(sequence);
					sentAt[sequence] = NowMs();
					sendto(sendSock, payload.data(), (int)payload.size(), 0, (const sockaddr*)&targets[i].address, targets[i].addressLen);
				}
				++round;
			}

			const int64_t nextEvent = round < PINGS_PER_REGION ? (std::min)(deadline, start + (int64_t)round * PING_SPACING_MS) : deadline;
			// A short wait keeps a cancel quick.
			const int64_t waitMs = (std::max)((int64_t)0, (std::min)(nextEvent - NowMs(), (int64_t)50));
			fd_set readable;
			FD_ZERO(&readable);
			int maxFd = 0;
			if (sock4 != INVALID_SOCKET)
			{
				FD_SET(sock4, &readable);
#if !defined(_WIN32)
				if ((int)sock4 >= maxFd) maxFd = (int)sock4 + 1;
#endif
			}
			if (sock6 != INVALID_SOCKET)
			{
				FD_SET(sock6, &readable);
#if !defined(_WIN32)
				if ((int)sock6 >= maxFd) maxFd = (int)sock6 + 1;
#endif
			}
#if defined(_WIN32)
			timeval timeout = { 0, (long)(waitMs * 1000) };
			if (select(0, &readable, nullptr, nullptr, &timeout) <= 0)
				continue;
#else
			// POSIX select checks the descriptors below its first argument.
			timeval timeout = { 0, (suseconds_t)(waitMs * 1000) };
			if (select(maxFd, &readable, nullptr, nullptr, &timeout) <= 0)
				continue;
#endif

			SOCKET sockets[2] = { sock4, sock6 };
			for (SOCKET recvSock : sockets)
			{
				if (recvSock == INVALID_SOCKET || !FD_ISSET(recvSock, &readable))
					continue;
				char buffer[64];
				sockaddr_storage from = {};
				socklen_t fromLength = sizeof(from);
				int received;
				while ((received = recvfrom(recvSock, buffer, sizeof(buffer), 0, (sockaddr*)&from, &fromLength)) > 0)
				{
					now = NowMs();
					uint32_t sequence = 0;
					if (ParsePayload(buffer, (size_t)received, sequence) && sequence < sentAt.size() && sentAt[sequence] >= 0)
					{
						Target& target = targets[sequence % count];
						if (MatchesEndpoint(from, target.address) && now - sentAt[sequence] <= REPLY_TIMEOUT_MS)
						{
							target.samples.push_back((int)(std::max)((int64_t)1, now - sentAt[sequence]));
							// A duplicated reply counts once.
							sentAt[sequence] = -1;
						}
					}
					fromLength = sizeof(from);
				}
			}
		}
		if (sock4 != INVALID_SOCKET)
			closesocket(sock4);
		if (sock6 != INVALID_SOCKET)
			closesocket(sock6);
	}
	WSACleanup();

	for (size_t i = 0; i < targets.size(); ++i)
	{
		const int median = Median(targets[i].samples);
		if (median >= 0)
			pMeasurement->result[pMeasurement->beacons[i].region] = median;
	}
	pMeasurement->bDone = true;
}

void Report(const LatencyMap& measured)
{
	ReportRegionLatencyRequest request;
	for (const auto& entry : measured)
	{
		RegionLatency latency;
		latency.region = entry.first;
		latency.rtt_ms = entry.second;
		request.regions.push_back(latency);
	}
	InvokeRealtimeHub(request, [measured](const InvokeOutcome& outcome)
		{
			if (outcome.Succeeded())
			{
				s_lastSent = measured;
				return;
			}
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[RegionPing] Report failed: %s", outcome.delivered ? outcome.result.code.value_or("unknown").c_str() : outcome.transportError.c_str());
		});
}

} // namespace

void OnReady(const std::vector<PingBeacon>& beacons)
{
	s_beacons = ValidBeacons(beacons);
	if (s_beacons.size() != beacons.size())
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[RegionPing] Dropped %d invalid beacons", (int)(beacons.size() - s_beacons.size()));
	}
	s_bReadyPending = !s_beacons.empty();
	// A new service session holds no measurement yet.
	s_lastSent.clear();
}

void Tick()
{
	const bool bMatchRunning = IsMatchRunning();
	if (s_pRunning != nullptr)
	{
		if (bMatchRunning)
		{
			s_pRunning->bCancel = true;
		}
		if (!s_pRunning->bDone)
			return;
		const bool bCancelled = s_pRunning->bCancel;
		const LatencyMap measured = s_pRunning->result;
		s_pRunning.reset();
		if (bCancelled)
		{
			s_bReadyPending = true;
			return;
		}
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[RegionPing] %d of %d regions answered", (int)measured.size(), (int)s_beacons.size());
		if (ShouldReport(s_lastSent, measured))
		{
			Report(measured);
		}
		return;
	}

	if (s_beacons.empty())
		return;
	const int64_t now = NowMs();
	if (!IsMeasurementDue(s_bReadyPending, now, s_lastMeasureMs, bMatchRunning))
		return;
	std::shared_ptr<WebSocket> pWS = GenOnlineServicesManager::GetWebSocket();
	if (pWS == nullptr || !pWS->IsHubReady())
		return;

	s_bReadyPending = false;
	s_lastMeasureMs = now;
	s_pRunning = std::make_shared<Measurement>();
	s_pRunning->beacons = s_beacons;
	// The worker owns its share of the measurement, so a shutdown never waits for DNS.
	std::thread(Measure, s_pRunning).detach();
}

void Shutdown()
{
	if (s_pRunning != nullptr)
	{
		s_pRunning->bCancel = true;
		s_pRunning.reset();
	}
	s_beacons.clear();
	s_bReadyPending = false;
	s_lastMeasureMs = -1;
	s_lastSent.clear();
}

} // namespace GenOnlineRegionPing
