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

#include "PreRTS.h"

#include "GameClient/SystemDesktop.h"

extern HWND ApplicationHWnd; ///< our application window handle

namespace SystemDesktop
{

UnsignedInt getDoubleClickTime()
{
	return ::GetDoubleClickTime();
}

Bool isFrenchKeyboardLayout()
{
	const Int language = (Int)(uintptr_t)::GetKeyboardLayout(0) & 0xFFFF;
	return language == 0x040c
		|| language == 0x080c
		|| language == 0x0c0c
		|| language == 0x100c
		|| language == 0x140c;
}

Bool addFontFile(const Char* path)
{
	return ::AddFontResource(path) != 0;
}

void removeFontFile(const Char* path)
{
	::RemoveFontResource(path);
}

Bool isLimitedToSystemLanguageText()
{
	// Windows 95, 98 and ME
	OSVERSIONINFO info;
	info.dwOSVersionInfoSize = sizeof(info);
	return ::GetVersionEx(&info) && info.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS;
}

void setWindowTitle(const UnicodeString& title)
{
	if (ApplicationHWnd)
	{
		AsciiString titleA;
		titleA.translate(title); //get ASCII version for Win 9x

		//Set it twice because Win 9x does not support SetWindowTextW.
		::SetWindowText(ApplicationHWnd, titleA.str());
		::SetWindowTextW(ApplicationHWnd, title.str());
	}
}

void hideWindow()
{
	if (ApplicationHWnd)
		::ShowWindow(ApplicationHWnd, SW_HIDE);
}

Bool isWindowMinimized()
{
	return ApplicationHWnd && ::IsIconic(ApplicationHWnd);
}

void* getWindow()
{
	return ApplicationHWnd;
}

void showErrorMessage(const Char* title, const Char* text)
{
	::MessageBox(nullptr, text, title, MB_OK | MB_SYSTEMMODAL | MB_ICONERROR);
}

void showErrorMessage(const UnicodeString& title, const UnicodeString& text)
{
	::MessageBoxW(nullptr, text.str(), title.str(), MB_OK | MB_SYSTEMMODAL | MB_ICONERROR);
}

} // namespace SystemDesktop
