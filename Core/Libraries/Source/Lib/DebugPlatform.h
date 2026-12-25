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

// Operating system functions that Debug.cpp needs. DebugPlatformWin32.cpp and DebugPlatformUnix.cpp implement them.

#pragma once

#include <stddef.h>

namespace DebugPlatform
{
	enum CrashBoxResult
	{
		CRASH_BOX_ABORT,
		CRASH_BOX_RETRY,
		CRASH_BOX_IGNORE,
		CRASH_BOX_FAILED // The box could not be shown.
	};

	// The window is the native handle of the window that owns the box. It can be null.
	// Without a user interface, the text goes to the error output and the default answer is returned.
	CrashBoxResult showCrashBox(void *window, const char *text, const char *caption);
	bool showYesNoBox(void *window, const char *text);
	void showMessageBox(void *window, const char *text);

	void breakIntoDebugger();
	void writeToConsole(const char *text);

	unsigned long getCurrentThreadId();
	unsigned long getTickCount();

	// Writes an empty string if the path is not available.
	void getExecutablePath(char *path, size_t size);

	// The lock that serializes the log functions. The same thread can enter it more than once.
	// It is not a RAII type, because DebugInit can be called before static objects are constructed.
	void initLogLock();
	void enterLogLock();
	void leaveLogLock();
}
