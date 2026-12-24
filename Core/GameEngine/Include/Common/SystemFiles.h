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
#include "Common/STLTypedefs.h"

#include <stdio.h>

// Direct access to files and folders on the disk of the user. It works before the file systems of the game exist
// and never looks into archives. Use TheFileSystem to read game data.
// Paths can use either path separator on every platform.
namespace SystemFiles
{

/// Same as fopen.
FILE* open(const Char* path, const Char* mode);

Bool exists(const Char* path);
Bool isDirectory(const Char* path);

/// Creates one folder. Its parent must exist.
Bool createDirectory(const Char* path);

/// When these fail and errorText is given, it gets a message for the user in the language of the system.
Bool deleteFile(const Char* path, UnicodeString* errorText = nullptr);
Bool copyFile(const Char* fromPath, const Char* toPath, Bool failIfExists, UnicodeString* errorText = nullptr);

/// Appends the names of the files in a folder, without its subfolders. Returns FALSE when the folder cannot be read.
Bool getFileNamesInDirectory(const Char* path, std::vector<AsciiString>& names);

/// Returns FALSE when the path does not fit the buffer. Does not allocate memory.
Bool getCurrentDirectory(Char* path, size_t pathSize);
Bool setCurrentDirectory(const Char* path);

/// The folder of the user that contains the user data folder of the game. Empty when it is unknown.
AsciiString getUserDataParentDirectory();
/// The folder that the user sees as the desktop. Empty when it is unknown.
AsciiString getDesktopDirectory();

/// Changes the path separators for functions that need a native path, such as fopen. Does not allocate memory.
void makeNativePath(Char* path);

} // namespace SystemFiles
