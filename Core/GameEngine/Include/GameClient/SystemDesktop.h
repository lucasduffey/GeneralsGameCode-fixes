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

#pragma once

#include "Common/AsciiString.h"
#include "Common/UnicodeString.h"

// What the client needs from the desktop of the user: its input settings, its fonts and the title of our window.
namespace SystemDesktop
{

/// The longest time between the two clicks of a double click, in milliseconds. Works before main.
UnsignedInt getDoubleClickTime();

Bool isFrenchKeyboardLayout();

/// Makes the fonts of a font file available to this process.
Bool addFontFile(const Char* path);
void removeFontFile(const Char* path);

/// Returns TRUE on systems that can only show text in the language of the system.
Bool isLimitedToSystemLanguageText();

/// These do nothing when there is no window.
void setWindowTitle(const UnicodeString& title);
void hideWindow();

/// Returns FALSE when there is no window.
Bool isWindowMinimized();

/// The native window or null.
void* getWindow();

/// Shows an error on top of everything and waits until the user closes it.
void showErrorMessage(const Char* title, const Char* text);
void showErrorMessage(const UnicodeString& title, const UnicodeString& text);

} // namespace SystemDesktop
