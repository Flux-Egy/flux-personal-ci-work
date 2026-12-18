/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// FILE: BaseType.h ///////////////////////////////////////////////////////////
//
// Project:  RTS3
//
// Basic types and constants
// Author: Michael S. Booth, January 1995, September 2000
//
///////////////////////////////////////////////////////////////////////////////

// tell the compiler to only load this file once

#pragma once

#include "Lib/BaseTypeCore.h"
#include <string.h>
#include <math.h>
#include <type_traits>

//-----------------------------------------------------------------------------
typedef wchar_t WideChar;  ///< multi-byte character representations

//-----------------------------------------------------------------------------
template <typename NUM>
inline NUM sqr(NUM x)
{
	return x*x;
}

template <typename NUM>
inline NUM clamp(NUM lo, NUM val, NUM hi)
{
	if (val < lo) return lo;
	else if (val > hi) return hi;
	else return val;
}

template <typename NUM>
inline int sign(NUM x)
{
	if (x > 0) return 1;
	else if (x < 0) return -1;
	else return 0;
}

template <typename NUM>
inline NUM highestBit(NUM x)
{
	static_assert(sizeof(NUM) <= 8, "NUM must be 8 bytes or less");
	UnsignedInt64 y = static_cast<UnsignedInt64>(x);

	y |= (y >> 1);
	y |= (y >> 2);
	y |= (y >> 4);
	y |= (y >> 8);
	y |= (y >> 16);
	y |= (y >> 32);

	return static_cast<NUM>(y & ~(y >> 1));
}

template <typename PTR>
inline PTR maxPtr(PTR x, PTR y) noexcept
{
	static_assert(std::is_pointer<PTR>::value, "maxPtr is for pointer types only!");

	if (x == nullptr)
		return y;

	if (y == nullptr)
		return x;

	if (x > y)
		return x;

	return y;
}

template <typename PTR>
inline PTR minPtr(PTR x, PTR y) noexcept
{
	static_assert(std::is_pointer<PTR>::value, "minPtr is for pointer types only!");

	if (x == nullptr)
		return y;

	if (y == nullptr)
		return x;

	if (x < y)
		return x;

	return y;
}

// TheSuperHackers @refactor JohnsterID 24/01/2026 Add lowercase min/max templates for GameEngine layer.
// GameEngine code typically uses BaseType.h, but may include WWVegas headers (which define min/max in always.h).
// Header guard prevents duplicate definitions. VC6's <algorithm> lacks std::min/std::max.
#ifndef _MIN_MAX_TEMPLATES_DEFINED_
#define _MIN_MAX_TEMPLATES_DEFINED_

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

template <typename T>
inline T min(T a, T b) { return (a < b) ? a : b; }

template <typename T>
inline T max(T a, T b) { return (a > b) ? a : b; }

#endif // _MIN_MAX_TEMPLATES_DEFINED_

//-----------------------------------------------------------------------------

// GeneralsX @feature Flux Build 12/12/2026 GO 12.3 sim port: IABS as GO's Precompiled/BaseAlgorithm.h has it
// (GO force-includes that header in every file; this tree does not).
inline Int IABS(Int x)
{
	if (x >= 0)
		return x;

	return -x;
}

//-----------------------------------------------------------------------------
// For twiddling bits
//-----------------------------------------------------------------------------
// TheSuperHackers @build xezon 17/03/2025 Renames BitTest to BitIsSet to prevent conflict with BitTest macro from winnt.h
#define BitIsSet( x, i ) ( ( (x) & (i) ) != 0 )
#define BitsAreSet( x, i ) ( ( (x) & (i) ) == (i) )
#define BitSet( x, i ) ( (x) |= (i) )
#define BitClear( x, i ) ( (x ) &= ~(i) )
#define BitToggle( x, i ) ( (x) ^= (i) )

//-------------------------------------------------------------------------------------------------
#define REAL_TO_INT(x)						((Int)(x))
#define REAL_TO_UNSIGNEDINT(x)		((UnsignedInt)(x))
#define REAL_TO_SHORT(x)					((Short)(x))
#define REAL_TO_UNSIGNEDSHORT(x)	((UnsignedShort)(x))
#define REAL_TO_BYTE(x)						((Byte)(x))
#define REAL_TO_UNSIGNEDBYTE(x)		((UnsignedByte)(x))
#define REAL_TO_CHAR(x)						((Char)(x))
#define DOUBLE_TO_REAL(x)					((Real)(x))
#define DOUBLE_TO_INT(x)					((Int)(x))
#define INT_TO_REAL(x)						((Real)(x))

// GeneralsX @feature Flux Build 12/12/2026 GO 12.3 sim port: the rest of this header is GeneralsOnline client
// v2026.12.3's Lib/BaseType.h (TheSuperHackers split the base types into one header each). The float helpers,
// REAL_TO_INT_CEIL/FLOOR and the coordinate types now compute exactly as GO's PC client does (GameMath when
// USE_DETERMINISTIC_MATH); Lib/BaseFunctions.h keeps the port's UCRT-compatible lroundf and realToIntTruncRef.
#include "Lib/BaseFunctions.h"
#include "Lib/RealRange.h"

#include "Lib/trig.h"

#include "Lib/ICoord2D.h"
#include "Lib/ICoord3D.h"
#include "Lib/Coord2D.h"
#include "Lib/Coord3D.h"

#include "Lib/IRegion2D.h"
#include "Lib/IRegion3D.h"
#include "Lib/Region2D.h"
#include "Lib/Region3D.h"

#include "Lib/RGBColor.h"
