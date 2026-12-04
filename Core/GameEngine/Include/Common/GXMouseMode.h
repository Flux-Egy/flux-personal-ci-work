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


// GeneralsX @feature Android port 05/10/2026 The launcher's "Mouse and touchpad" switch (issue #39).
//
// Off by default: the game is played by touch, read natively by the touch layer
// (SDL3GameEngine.cpp, TouchInput.cpp), and there is no pointer. Turned on, it drops an empty file
// named mouse_mode into the app's own files directory (SetupActivity.MOUSE_MODE_MARKER), and the
// game has a pointer instead: a connected mouse drives it exactly as on a PC (SDL3Mouse feeds the
// message stream), and a finger moves it like a laptop touchpad (SDL3GameEngine.cpp,
// handleTouchpadEvent), with the cursor drawn by the game. Read the same way as GXLogging.h, once
// per process. Always FALSE off Android.
#pragma once

#if defined(__ANDROID__)
#include <cstdio>
#include "Common/GXAndroidPackage.h"
#include <unistd.h>
#endif

// GeneralsX @feature Flux Build 29/11/2026 v1.5 12219 The mouse cursor's size, in percent (50-300): the content
// of the launcher's "cursor_size" file (SetupActivity.CURSOR_SIZE_FILE), its own setting now. 100 when there is
// no file or it is unreadable. Scales the cursor a connected mouse moves (SDL3Mouse.cpp, gxStyleCursorFrame).
inline int GXMouseCursorPercent()
{
#if defined(__ANDROID__)
	static int percent = -1;
	if (percent < 0)
	{
		percent = 100;
		char path[256];
		const char *home = getenv("HOME");
		if (home != nullptr && *home != '\0') {
			snprintf(path, sizeof(path), "%s/cursor_size", home);
		} else {
			const int userId = (int)(getuid() / 100000);
			snprintf(path, sizeof(path), "/data/user/%d/%s/files/cursor_size", userId, gxAndroidPackageName());
		}
		FILE *fp = fopen(path, "r");
		if (fp != nullptr)
		{
			int value = 0;
			if (fscanf(fp, "%d", &value) == 1 && value >= 50 && value <= 300)
				percent = value;
			fclose(fp);
		}
	}
	return percent;
#else
	return 100;
#endif
}

// GeneralsX @feature Flux Build 29/11/2026 v1.5 12219 The touchpad / pointer mode is gone (owner: no cursor with
// touch, ever): a finger always plays by touch, and a connected mouse works through SDL3Mouse's hardware-mouse
// path, which never needed this mode. The launcher deletes the old marker; this answers FALSE whatever is there.
inline bool GXMouseModeEnabled()
{
	return false;
}

// GeneralsX @feature Flux Build 10/11/2026 The last pointer input came from a real (hardware) mouse:
// set by SDL3Mouse on its events, cleared by a finger-down. Core code (GameWindow's touch padding)
// reads it to treat a mouse as exact, like pointer mode.
#include <atomic>
inline std::atomic<bool> &GXHardwarePointerActive()
{
	static std::atomic<bool> s_active{false};
	return s_active;
}
