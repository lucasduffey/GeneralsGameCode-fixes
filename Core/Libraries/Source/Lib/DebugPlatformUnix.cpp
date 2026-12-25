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

#include "DebugPlatform.h"

#include <Utility/compat.h>
#include <Utility/intrin_compat.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

static pthread_mutex_t theLogMutex;

namespace DebugPlatform
{

CrashBoxResult showCrashBox(void *, const char *text, const char *caption)
{
	fprintf(stderr, "%s: %s\n", caption, text);
	return CRASH_BOX_IGNORE;
}

bool showYesNoBox(void *, const char *)
{
	return true;
}

void showMessageBox(void *, const char *text)
{
	fprintf(stderr, "%s\n", text);
}

void breakIntoDebugger()
{
	__debugbreak();
}

void writeToConsole(const char *text)
{
	fputs(text, stdout);
}

unsigned long getCurrentThreadId()
{
	return ::GetCurrentThreadId();
}

unsigned long getTickCount()
{
	return ::GetTickCount();
}

void getExecutablePath(char *path, size_t size)
{
#ifdef __APPLE__
	uint32_t length = (uint32_t)size;
	if (_NSGetExecutablePath(path, &length) != 0)
		path[0] = 0;
#else
	const ssize_t length = readlink("/proc/self/exe", path, size - 1);
	path[length > 0 ? length : 0] = 0;
#endif
}

void initLogLock()
{
	pthread_mutexattr_t attributes;
	pthread_mutexattr_init(&attributes);
	pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&theLogMutex, &attributes);
	pthread_mutexattr_destroy(&attributes);
}

void enterLogLock()
{
	pthread_mutex_lock(&theLogMutex);
}

void leaveLogLock()
{
	pthread_mutex_unlock(&theLogMutex);
}

}
