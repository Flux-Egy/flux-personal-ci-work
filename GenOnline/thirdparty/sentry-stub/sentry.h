// GeneralsX @build Flux Build 05/12/2026 GO port: no-op stand-in for sentry-native's <sentry.h>.
// GeneralsOnline's client turns crash reports off on POSIX (GenOnlineInit.cpp InitSentry), but a few
// calls (tags, close, message events) are still compiled. Flux sends no crash reports to GO's server,
// so these do nothing. Only the parts of the API the GO sources use are declared.
#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdint>

typedef struct sentry_options_s sentry_options_t;
typedef struct sentry_value_s { uint64_t _bits; } sentry_value_t;

typedef enum sentry_level_e
{
	SENTRY_LEVEL_DEBUG = -1,
	SENTRY_LEVEL_INFO = 0,
	SENTRY_LEVEL_WARNING = 1,
	SENTRY_LEVEL_ERROR = 2,
	SENTRY_LEVEL_FATAL = 3,
} sentry_level_t;

typedef enum sentry_crash_reporting_mode_e
{
	SENTRY_CRASH_REPORTING_MODE_MINIDUMP = 0,
	SENTRY_CRASH_REPORTING_MODE_NATIVE = 1,
	SENTRY_CRASH_REPORTING_MODE_NATIVE_WITH_MINIDUMP = 2,
} sentry_crash_reporting_mode_t;

typedef void (*sentry_logger_function_t)(sentry_level_t level, const char *message, va_list args, void *userdata);

inline sentry_options_t *sentry_options_new(void) { return nullptr; }
inline void sentry_options_set_dsn(sentry_options_t *, const char *) {}
inline void sentry_options_set_database_pathw(sentry_options_t *, const wchar_t *) {}
inline void sentry_options_set_handler_pathw(sentry_options_t *, const wchar_t *) {}
inline void sentry_options_set_release(sentry_options_t *, const char *) {}
inline void sentry_options_set_environment(sentry_options_t *, const char *) {}
inline void sentry_options_set_shutdown_timeout(sentry_options_t *, uint64_t) {}
inline void sentry_options_set_crash_reporting_mode(sentry_options_t *, sentry_crash_reporting_mode_t) {}
inline void sentry_options_set_debug(sentry_options_t *, int) {}
inline void sentry_options_set_logger_level(sentry_options_t *, sentry_level_t) {}
inline void sentry_options_set_logger(sentry_options_t *, sentry_logger_function_t, void *) {}
inline int sentry_init(sentry_options_t *) { return 1; } // non-zero: "not started"
inline int sentry_close(void) { return 0; }
inline void sentry_set_tag(const char *, const char *) {}
inline void sentry_set_extra(const char *, sentry_value_t) {}
inline sentry_value_t sentry_value_new_string(const char *) { return sentry_value_t{0}; }
inline sentry_value_t sentry_value_new_message_event(sentry_level_t, const char *, const char *) { return sentry_value_t{0}; }
inline sentry_value_t sentry_capture_event(sentry_value_t) { return sentry_value_t{0}; }
