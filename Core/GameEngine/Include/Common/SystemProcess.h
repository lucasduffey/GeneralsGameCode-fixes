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

// Information about the running game process. These work before main and do not use the memory manager of the game.
namespace SystemProcess
{

/// Returns FALSE when the path is unknown or does not fit the buffer.
Bool getExecutablePath(Char* path, size_t pathSize);

/// Gives the command line arguments. The first one is the executable.
void getArguments(int& count, char**& arguments);

} // namespace SystemProcess
