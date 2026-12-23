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

#include "localdisk.h"

#include "win.h"

bool LocalDiskClass::Get_Current_Directory(char *path, size_t path_size)
{
	const DWORD length = ::GetCurrentDirectory((DWORD)path_size, path);
	return length > 0 && length < path_size;
}

bool LocalDiskClass::Exists(const char *path)
{
	return ::GetFileAttributes(path) != 0xFFFFFFFF;
}
