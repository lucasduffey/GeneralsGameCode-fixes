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

#include "GameClient/AppWindow.h"
#include "GameClient/SystemDesktop.h"

namespace SystemDesktop
{

UnsignedInt getDoubleClickTime()
{
	return 500; // The default of Windows and macOS.
}

Bool isFrenchKeyboardLayout()
{
	return FALSE;
}

Bool addFontFile(const Char* path)
{
	DEBUG_LOG(("SystemDesktop::addFontFile - fonts are not supported yet, ignoring '%s'", path));
	return TRUE;
}

void removeFontFile(const Char* path)
{
}

Bool isLimitedToSystemLanguageText()
{
	return FALSE;
}

void setWindowTitle(const UnicodeString& title)
{
	AppWindow::setTitle(title);
}

void hideWindow()
{
	AppWindow::hide();
}

Bool isWindowMinimized()
{
	return AppWindow::isMinimized();
}

void* getWindow()
{
	return AppWindow::getHandle();
}

void showErrorMessage(const Char* title, const Char* text)
{
	fprintf(stderr, "%s\n%s\n", title, text);

	UnicodeString titleW;
	UnicodeString textW;
	titleW.translate(title);
	textW.translate(text);
	AppWindow::showErrorMessage(titleW, textW);
}

void showErrorMessage(const UnicodeString& title, const UnicodeString& text)
{
	AsciiString titleA;
	AsciiString textA;
	titleA.translate(title);
	textA.translate(text);
	fprintf(stderr, "%s\n%s\n", titleA.str(), textA.str());

	AppWindow::showErrorMessage(title, text);
}

} // namespace SystemDesktop
