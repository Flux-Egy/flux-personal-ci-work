// GeneralsX @build Flux Build 05/12/2026 GO port: the Win32 calls GeneralsOnline's client code makes that
// Flux's compat layer (windows_compat.h + DXVK's windows_base.h) does not provide yet. Taken from GeneralsOnline's
// POSIX shim (Core/Libraries/Source/WWVegas/compat/win32_shims/windows.h, genonline-client posix branch, GPL),
// each guarded so nothing Flux already defines is replaced. Included at the end of windows_compat.h, GENONLINE only.
// ShellExecuteA opens links through SDL_OpenURL instead of GO's xdg-open, which Android does not have.
#pragma once

#if defined(GENONLINE) && !defined(_WIN32)

#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <chrono>
// GeneralsX @build Flux Build 05/12/2026 SYSTEMTIME and LoadLibrary: DXVK's windows_base.h can reach this file before
// windows_compat.h has included them. Search path (Generals/Code/CompatLib first, as everywhere in Zero Hour), one copy.
#include <time_compat.h>
#include <module_compat.h>

// The Windows CRT declares these in stdlib.h; Core/Main/SDL3Main.cpp defines them on POSIX.
extern int __argc;
extern char **__argv;

#ifndef ERROR_INVALID_DATA
#define ERROR_INVALID_DATA 13
#endif

inline DWORD GetModuleFileNameW(HMODULE, wchar_t *filename, DWORD size)
{
	if (filename != nullptr && size > 0)
		filename[0] = L'\0';
	return 0;
}

#ifndef _GX_MONITORINFO_DEFINED
#define _GX_MONITORINFO_DEFINED
typedef struct tagMONITORINFO {
	DWORD cbSize;
	RECT rcMonitor;
	RECT rcWork;
	DWORD dwFlags;
} MONITORINFO;
#endif
#ifndef MONITOR_DEFAULTTONULL
#define MONITOR_DEFAULTTONULL 0x00000000
#endif
#ifndef MONITOR_DEFAULTTOPRIMARY
#define MONITOR_DEFAULTTOPRIMARY 0x00000001
#endif
#ifndef MONITOR_DEFAULTTONEAREST
#define MONITOR_DEFAULTTONEAREST 0x00000002
#endif
static inline HMONITOR MonitorFromWindow(HWND, DWORD) { return nullptr; }
// Callers on Flux size the game to the device screen elsewhere; this only answers "a 1920x1080 screen".
static inline BOOL GetMonitorInfo(HMONITOR, MONITORINFO *info)
{
	if (info == nullptr)
		return FALSE;
	info->rcMonitor.left = 0;
	info->rcMonitor.top = 0;
	info->rcMonitor.right = 1920;
	info->rcMonitor.bottom = 1080;
	info->rcWork = info->rcMonitor;
	info->dwFlags = 1;
	return TRUE;
}

static inline void SecureZeroMemory(void *ptr, size_t size)
{
	volatile unsigned char *bytes = static_cast<volatile unsigned char *>(ptr);
	while (size--)
		*bytes++ = 0;
}

#ifndef IS_HIGH_SURROGATE
#define IS_HIGH_SURROGATE(wch) (((wch) & 0xFC00) == 0xD800)
#endif
#ifndef IS_LOW_SURROGATE
#define IS_LOW_SURROGATE(wch) (((wch) & 0xFC00) == 0xDC00)
#endif

#ifndef DeleteFileA
#define DeleteFileA DeleteFile
#endif
#ifndef MOVEFILE_REPLACE_EXISTING
#define MOVEFILE_REPLACE_EXISTING 0x00000001
#endif
#ifndef MOVEFILE_WRITE_THROUGH
#define MOVEFILE_WRITE_THROUGH 0x00000008
#endif
// rename() replaces the target atomically on POSIX, which is what MOVEFILE_REPLACE_EXISTING asks for.
static inline BOOL MoveFileExA(const char *from, const char *to, DWORD)
{
	return ::rename(from, to) == 0 ? TRUE : FALSE;
}

#ifndef _set_se_translator
#define _set_se_translator(translator) ((void)(translator))
#endif

static inline unsigned long long GetTickCount64()
{
	return static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

inline int localtime_s(struct tm *result, const time_t *time) { return localtime_r(time, result) != nullptr ? 0 : EINVAL; }
inline int gmtime_s(struct tm *result, const time_t *time) { return gmtime_r(time, result) != nullptr ? 0 : EINVAL; }
inline time_t _mkgmtime(struct tm *time) { return timegm(time); }

#ifndef SW_SHOWNORMAL
#define SW_SHOWNORMAL 1
#endif
// Opens a link with the system browser (the GO sign-in page). Only the open verb is supported.
extern "C" bool SDL_OpenURL(const char *url);
inline HINSTANCE ShellExecuteA(HWND, const char *operation, const char *file, const char *, const char *, int)
{
	if (file == nullptr || (operation != nullptr && strcmp(operation, "open") != 0))
		return reinterpret_cast<HINSTANCE>(static_cast<intptr_t>(2));
	return reinterpret_cast<HINSTANCE>(static_cast<intptr_t>(SDL_OpenURL(file) ? 33 : 2));
}

// Converts with the time zone of the process. A given time zone is not supported.
inline BOOL SystemTimeToTzSpecificLocalTime(const void *timeZone, const SYSTEMTIME *utcTime, SYSTEMTIME *localTime)
{
	if (timeZone != nullptr || utcTime == nullptr || localTime == nullptr)
		return FALSE;
	struct tm utc = {};
	utc.tm_year = utcTime->wYear - 1900;
	utc.tm_mon = utcTime->wMonth - 1;
	utc.tm_mday = utcTime->wDay;
	utc.tm_hour = utcTime->wHour;
	utc.tm_min = utcTime->wMinute;
	utc.tm_sec = utcTime->wSecond;
	const time_t seconds = timegm(&utc);
	struct tm local = {};
	if (seconds == (time_t)-1 || localtime_r(&seconds, &local) == nullptr)
		return FALSE;
	localTime->wYear = (WORD)(local.tm_year + 1900);
	localTime->wMonth = (WORD)(local.tm_mon + 1);
	localTime->wDayOfWeek = (WORD)local.tm_wday;
	localTime->wDay = (WORD)local.tm_mday;
	localTime->wHour = (WORD)local.tm_hour;
	localTime->wMinute = (WORD)local.tm_min;
	localTime->wSecond = (WORD)local.tm_sec;
	localTime->wMilliseconds = utcTime->wMilliseconds;
	return TRUE;
}

// GO's startup load screen lets Esc skip its credits; Android has no Win32 key state, so they run to the end (a touch skip is phase 6 work).
#ifndef VK_ESCAPE
#define VK_ESCAPE 0x1B
#endif
#if !defined(GX_FLUXWB)	// GeneralsX @build Flux Build 06/12/2026 FluxWB keeps its own (Shift = add to selection), CI 12310
inline short GetAsyncKeyState(int) { return 0; }
#endif
inline HWND GetForegroundWindow() { return nullptr; }

#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
// POSIX file and text functions take UTF-8.
inline UINT GetACP() { return CP_UTF8; }

inline BOOL SetEnvironmentVariableA(const char *name, const char *value) { return (value != nullptr ? setenv(name, value, 1) : unsetenv(name)) == 0; }
// GO looks for steam_api.dll; on Android it is never there and GO goes on without Steam.
static inline HMODULE LoadLibraryA(const char *path) { return LoadLibrary(path); }

// An Android app has no login user: the call fails and leaves the buffer empty, so the caller's name field stays blank.
// Callers pass DWORD* or unsigned long*, so both are accepted (as in GO's shim).
template <typename SizeType>
static inline BOOL GetUserNameA(char *buffer, SizeType *size)
{
	if (buffer != nullptr && size != nullptr && *size > 0)
		buffer[0] = '\0';
	return FALSE;
}
template <typename SizeType>
static inline BOOL GetUserName(char *buffer, SizeType *size) { return GetUserNameA(buffer, size); }

// Only formats without %s, %c and %[ match: those take a buffer size argument under sscanf_s.
#ifndef sscanf_s
#define sscanf_s sscanf
#endif

// GeneralsX @build Flux Build 05/12/2026 GO port: Win32 pieces GO's LocalApi readers/exporter use (LocalApiLive.cpp,
// LocalApiReaders.cpp): first built for Android in 12306. CRITICAL_SECTION comes from threads_compat.h.
#include <threads_compat.h>
#include <sys/time.h>
#ifndef _FILETIME_DEFINED
#define _FILETIME_DEFINED
typedef struct _FILETIME { DWORD dwLowDateTime; DWORD dwHighDateTime; } FILETIME;
#endif
#ifndef _ULARGE_INTEGER_DEFINED
#define _ULARGE_INTEGER_DEFINED
typedef union _ULARGE_INTEGER {
	struct { DWORD LowPart; DWORD HighPart; };
	unsigned long long QuadPart;
} ULARGE_INTEGER;
#endif
// 100 ns ticks since 1601-01-01 (UTC), as Windows gives them.
static inline void GetSystemTimeAsFileTime(FILETIME *ft)
{
	struct timeval tv;
	gettimeofday(&tv, nullptr);
	const unsigned long long t = (unsigned long long)tv.tv_sec * 10000000ULL + (unsigned long long)tv.tv_usec * 10ULL + 116444736000000000ULL;
	ft->dwLowDateTime = (DWORD)(t & 0xFFFFFFFFULL);
	ft->dwHighDateTime = (DWORD)(t >> 32);
}
static inline DWORD GetCurrentProcessId() { return (DWORD)getpid(); }
static inline void *_aligned_malloc(size_t size, size_t alignment)
{
	void *p = nullptr;
	return posix_memalign(&p, alignment < sizeof(void *) ? sizeof(void *) : alignment, size) == 0 ? p : nullptr;
}
static inline void _aligned_free(void *p) { free(p); }

#ifndef LOCALE_USER_DEFAULT
#define LOCALE_USER_DEFAULT 0x0400
#endif
#ifndef DATE_SHORTDATE
#define DATE_SHORTDATE 0x00000001
#endif
#ifndef TIME_NOSECONDS
#define TIME_NOSECONDS 0x00000002
#endif
inline int GetDateFormatW(DWORD, DWORD, const SYSTEMTIME *lpDate, const wchar_t *, wchar_t *lpDateStr, int cchDate)
{
	if (lpDate == nullptr || lpDateStr == nullptr || cchDate <= 0)
		return 0;
	const int written = swprintf(lpDateStr, static_cast<size_t>(cchDate), L"%04u-%02u-%02u",
		static_cast<unsigned>(lpDate->wYear), static_cast<unsigned>(lpDate->wMonth), static_cast<unsigned>(lpDate->wDay));
	return written > 0 ? written + 1 : 0;
}
inline int GetTimeFormatW(DWORD, DWORD, const SYSTEMTIME *lpTime, const wchar_t *, wchar_t *lpTimeStr, int cchTime)
{
	if (lpTime == nullptr || lpTimeStr == nullptr || cchTime <= 0)
		return 0;
	const int written = swprintf(lpTimeStr, static_cast<size_t>(cchTime), L"%02u:%02u",
		static_cast<unsigned>(lpTime->wHour), static_cast<unsigned>(lpTime->wMinute));
	return written > 0 ? written + 1 : 0;
}

#endif // GENONLINE && !_WIN32
