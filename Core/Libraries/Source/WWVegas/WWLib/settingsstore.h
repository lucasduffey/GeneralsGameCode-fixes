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

#include <stddef.h>

// Settings that the installer or another program can share with the game. A setting has a path, whose parts are
// separated by backslashes, and a name, which can be empty. Neither depends on upper and lower case.
// This is the registry on Windows and a text file of the user on the other platforms.
class SettingsStoreClass
{
public:
	enum RootType
	{
		USER,
		MACHINE // Settings of all users. Only Windows has them.
	};

	// These return false and leave the value alone when there is no such setting or it does not fit.
	static bool Read_String(RootType root, const char *path, const char *name, char *value, size_t value_size);
	static bool Read_Int(RootType root, const char *path, const char *name, unsigned int &value);

	// These write settings of the user.
	static bool Write_String(const char *path, const char *name, const char *value);
	static bool Write_Int(const char *path, const char *name, unsigned int value);
};
