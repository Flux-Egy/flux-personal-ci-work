// GeneralsX @build Flux Build 05/12/2026 GO port: GeneralsOnline's POSIX code includes <winsock.h> (GO ships a shim
// of that name); on Flux the Win32 socket names come from socket_compat.h (through windows.h), so this maps to it.
#pragma once

#include <windows.h>
// GeneralsX @build Flux Build 05/12/2026 search path, not this folder: Generals/Code/CompatLib comes first for Zero Hour
// too, and windows.h above already brought in that copy (two copies redefine WSADATA etc.).
#include <socket_compat.h>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

typedef struct hostent HOSTENT;
typedef HOSTENT *PHOSTENT;
typedef HOSTENT *LPHOSTENT;

#ifndef SD_SEND
#define SD_SEND SHUT_WR
#endif
#ifndef WSAEINTR
#define WSAEINTR EINTR
#endif
