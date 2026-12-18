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

// This file contains macros and functions to help with path handling.

#pragma once

#include "BaseType.h"
#include <string.h>

inline const char* getExtension(const char* path)
{
	const char* lastDot = strrchr(path, '.');

	if (!lastDot)
	{
		return nullptr;
	}

	const char* lastSeparator = maxPtr(strrchr(path, '/'), strrchr(path, '\\'));

	// Check if the dot is contained in the filename
	if (lastSeparator && lastDot < lastSeparator)
	{
		return nullptr;
	}

	return lastDot;
}

inline const wchar_t* getExtension(const wchar_t* path)
{
	const wchar_t* lastDot = wcsrchr(path, L'.');

	if (!lastDot)
	{
		return nullptr;
	}

	const wchar_t* lastSeparator = maxPtr(wcsrchr(path, L'/'), wcsrchr(path, L'\\'));

	// Check if the dot is contained in the filename
	if (lastSeparator && lastDot < lastSeparator)
	{
		return nullptr;
	}

	return lastDot;
}

// GeneralsX @build Flux Build 05/12/2026 GO port: helpers from TheSuperHackers' newer PathUtil.h that GeneralsOnline calls.
inline Char getNativePathSeparator()
{
#ifdef _WIN32
	return '\\';
#else
	return '/';
#endif
}

// Returns true for either separator. Game data paths carry '\\' on every platform.
template <typename T> Bool isPathSeparator(T ch)
{
	return ch == '/' || ch == '\\';
}

// Copies a game-data path using native separators. Output needs strlen(path) + 1 bytes.
inline void normalizePathSeparators(char* output, const char* path)
{
	const char separator = getNativePathSeparator();
	while (*path)
	{
		*output++ = isPathSeparator(*path) ? separator : *path;
		++path;
	}
	*output = 0;
}

// Returns a pointer to the last path separator of the given path.
template <typename T> T* getLastPathSeparator(T* path)
{
	T* last = nullptr;
	for (; *path; ++path)
	{
		if (isPathSeparator(*path))
			last = path;
	}
	return last;
}

// Returns the file name after the last path separator or the whole path as is if none was found.
template <typename T> T* getFileName(T* path)
{
	T* lastSeparator = getLastPathSeparator(path);
	return lastSeparator ? lastSeparator + 1 : path;
}
