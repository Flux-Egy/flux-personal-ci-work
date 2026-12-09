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

bool Bidi_Get_Paragraph_Level(const unichar* text, size_t length, int* level);
bool Bidi_Shape_Arabic(unichar* dest, size_t* destLength, const unichar* text, size_t length);
bool Bidi_Reorder_Line(unichar* dest, int* logicalIndex, const unichar* paragraph, size_t paragraphLength,
	size_t lineStart, size_t lineLength, int level);
