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

#include <windows.h>

static CRITICAL_SECTION theLogCriticalSection;

namespace DebugPlatform
{

CrashBoxResult showCrashBox(void *window, const char *text, const char *caption)
{
	const int result = ::MessageBox((HWND)window, text, caption, MB_ABORTRETRYIGNORE|MB_TASKMODAL|MB_ICONWARNING|MB_DEFBUTTON3);
	switch (result)
	{
		case IDABORT:
			return CRASH_BOX_ABORT;
		case IDRETRY:
			return CRASH_BOX_RETRY;
		case IDIGNORE:
			return CRASH_BOX_IGNORE;
		default:
			return CRASH_BOX_FAILED;
	}
}

bool showYesNoBox(void *window, const char *text)
{
	return ::MessageBox((HWND)window, text, "", MB_YESNO|MB_TASKMODAL) == IDYES;
}

void showMessageBox(void *window, const char *text)
{
	::MessageBox((HWND)window, text, "", MB_OK|MB_TASKMODAL);
}

void breakIntoDebugger()
{
	::DebugBreak();
}

void writeToConsole(const char *text)
{
	::OutputDebugString(text);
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
	path[0] = 0;
	::GetModuleFileName(nullptr, path, (DWORD)size);
}

void initLogLock()
{
	::InitializeCriticalSection(&theLogCriticalSection);
}

void enterLogLock()
{
	::EnterCriticalSection(&theLogCriticalSection);
}

void leaveLogLock()
{
	::LeaveCriticalSection(&theLogCriticalSection);
}

}
