/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// This file contains macros to help upgrade the code for newer cpp standards.
// Must be C compliant

#pragma once

#if __cplusplus >= 201103L
#include <utility>
#include <string> // GeneralsX @build Flux Build 05/12/2026 GO port: stl::wstring below
#endif

#if __cplusplus >= 201103L
#define CPP_11(code) code
#define FUNCTION_DELETE = delete // GeneralsX @build Flux Build 05/12/2026 GO port (GeneralsOnline uses TheSuperHackers' newer CppMacros)
#else
#define CPP_11(code)
#define FUNCTION_DELETE
#define static_assert(expr, msg)
#define constexpr
#define noexcept
#define nullptr 0
#define override
#define final
#endif

#if __cplusplus >= 201703L
#define REGISTER
#define FALLTHROUGH [[fallthrough]]
#define MAYBE_UNUSED [[maybe_unused]]
#else
#define REGISTER register
#define FALLTHROUGH
#define MAYBE_UNUSED
#endif

// noexcept for methods of IUNKNOWN interface
#if defined(_MSC_VER)
#define IUNKNOWN_NOEXCEPT noexcept
#else
#define IUNKNOWN_NOEXCEPT
#endif

#if defined(_MSC_VER) && _MSC_VER >= 1300
#define NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define NOINLINE __attribute__((noinline))
#else
#define NOINLINE
#endif

#ifdef __cplusplus
namespace stl
{

// Helper to move-assign from reference: uses std::move in C++11, swap in C++98
template<typename T>
inline void move_or_swap(T& dest, T& src)
{
#if __cplusplus >= 201103L
	dest = std::move(src);
#else
	// C++03 fallback: mimic move semantics
	// dest gets src's value, src becomes empty
	T empty;
	dest.swap(src);
	src.swap(empty);
#endif
}

// GeneralsX @build Flux Build 05/12/2026 GO port: newer TheSuperHackers alias (Utility/string_adapter.h) that GeneralsOnline uses.
typedef std::wstring wstring;

} // namespace stl
#endif

// GeneralsX @build Flux Build 05/12/2026 GO port: libc++ (Android NDK) has no std::chrono::utc_clock, which the
// GeneralsOnline client uses for elapsed times and timestamps. Same stand-in as GO's own POSIX shim
// (genonline-client Core/Libraries/Source/WWVegas/compat/win32_shims/windows.h): the system clock, which runs
// without leap seconds (about 27 seconds behind utc_clock), i.e. Unix time like the GO service uses.
#if defined(GENONLINE) && defined(__cplusplus)
#include <chrono>
#if !defined(__cpp_lib_chrono) || __cpp_lib_chrono < 201907L
namespace std
{
namespace chrono
{
typedef system_clock utc_clock;
}
}
#endif
#endif
