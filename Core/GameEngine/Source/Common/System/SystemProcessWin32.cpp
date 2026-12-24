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

#include "Common/SystemProcess.h"

namespace SystemProcess
{

Bool getExecutablePath(Char* path, size_t pathSize)
{
	const DWORD length = ::GetModuleFileName(nullptr, path, (DWORD)pathSize);
	return length > 0 && length < pathSize;
}

Bool getExecutablePath(WideChar* path, size_t pathSize)
{
	const DWORD length = ::GetModuleFileNameW(nullptr, path, (DWORD)pathSize);
	return length > 0 && length < pathSize;
}

void getArguments(int& count, char**& arguments)
{
	count = __argc;
	arguments = __argv;
}

Bool getComputerName(Char* name, size_t nameSize)
{
	DWORD size = (DWORD)nameSize;
	return ::GetComputerNameA(name, &size) != 0;
}

Bool getUserName(Char* name, size_t nameSize)
{
	DWORD size = (DWORD)nameSize;
	return ::GetUserNameA(name, &size) != 0;
}

Bool startProgram(const Char* path)
{
	return _spawnl(_P_NOWAIT, path, path, nullptr) != -1;
}

FreeMemory getFreeMemory()
{
	MEMORYSTATUS status;
	::GlobalMemoryStatus(&status);

	FreeMemory memory;
	memory.pageFile = (UnsignedInt)(status.dwAvailPageFile / 1024);
	memory.physical = (UnsignedInt)(status.dwAvailPhys / 1024);
	memory.addressSpace = (UnsignedInt)(status.dwAvailVirtual / 1024);
	return memory;
}

} // namespace SystemProcess
