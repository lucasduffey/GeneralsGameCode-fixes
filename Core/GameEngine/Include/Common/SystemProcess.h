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

// Information about the running game process and who runs it. These work before main and do not use the memory manager of the game.
namespace SystemProcess
{

/// Memory that this process can still use, in kilobytes. A value is 0 when the system does not tell it.
struct FreeMemory
{
	UnsignedInt pageFile;
	UnsignedInt physical;
	UnsignedInt addressSpace;
};

/// Returns FALSE when the path is unknown or does not fit the buffer.
Bool getExecutablePath(Char* path, size_t pathSize);
Bool getExecutablePath(WideChar* path, size_t pathSize);

/// Gives the command line arguments. The first one is the executable.
void getArguments(int& count, char**& arguments);

/// The name of the computer in the network, and of the user who runs the game.
/// They return FALSE when the name is unknown or does not fit the buffer.
Bool getComputerName(Char* name, size_t nameSize);
Bool getUserName(Char* name, size_t nameSize);

/// Starts another program without arguments and does not wait for it.
Bool startProgram(const Char* path);

FreeMemory getFreeMemory();

} // namespace SystemProcess
