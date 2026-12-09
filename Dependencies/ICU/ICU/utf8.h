/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#pragma once

#include <stddef.h>
#include <wchar.h>

#if !defined(GENONLINE_UNICHAR_DEFINED)
#define GENONLINE_UNICHAR_DEFINED 1
typedef wchar_t unichar;
#endif

// Returned by the decoding functions when the source is not well-formed UTF-8. A return of 0 means
// an empty result, which is a success and must not be confused with a decoding failure.
const size_t UTF8_INVALID = (size_t)-1;

size_t Wide_To_Utf8_Len(const unichar* src, size_t srcLen);
size_t Utf8_To_Wide_Len(const char* src, size_t srcLen);
size_t Wide_To_Utf8(char* dest, size_t destLen, const unichar* src, size_t srcLen);
size_t Utf8_To_Wide(unichar* dest, size_t destLen, const char* src, size_t srcLen);
size_t Utf8_Truncate_Len(const char* src, size_t srcLen, size_t maxLen);
