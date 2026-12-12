// GeneralsX @feature Flux Build 12/12/2026 2.0 community (owner): the Community build keeps its own INI checksum.
//
// The INI checksum is hashed raw, as GeneralsOnline's PC client does, so a phone with the same data reports
// the same number as a PC and the join check lets it into PC rooms. The Community build is meant to meet
// other Community players only. It therefore mixes one fixed constant into the checksum it computes, so
// every Community player with the same data pack reports the same number, and that number is not a PC's.
//
// This is this client's own, honest identity, derived from its own data; it is never a PC client's number,
// and nothing here touches the exe checksum, the join check, GeneralsOnline's checks or the anti-cheat.
// The Personal build (private tests) does not mix it, so it still reports the PC's number.
// XOR is its own inverse: m_iniCRC ^ gxIniCrcSalt() gives the raw number again (join messages use that).
#pragma once

#include "Common/GXAndroidPackage.h"

#if defined(__ANDROID__)
#include <cstring>
#endif

inline unsigned int gxIniCrcSalt()
{
#if defined(__ANDROID__)
	static const unsigned int kCommunitySalt = 0x464C5558u; // "FLUX"
	return strcmp(gxAndroidPackageName(), "com.generalsx.flux.community") == 0 ? kCommunitySalt : 0u;
#else
	return 0u;
#endif
}
