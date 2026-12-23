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

#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#else
#include <stdio.h>
#include <unistd.h>
#endif

namespace SystemProcess
{

Bool getExecutablePath(Char* path, size_t pathSize)
{
#ifdef __APPLE__
	uint32_t size = (uint32_t)pathSize;
	return _NSGetExecutablePath(path, &size) == 0;
#else
	const ssize_t length = readlink("/proc/self/exe", path, pathSize);
	if (length <= 0 || (size_t)length >= pathSize)
		return FALSE;
	path[length] = '\0';
	return TRUE;
#endif
}

#ifdef __APPLE__

void getArguments(int& count, char**& arguments)
{
	count = *_NSGetArgc();
	arguments = *_NSGetArgv();
}

#else

namespace
{

struct Arguments
{
	Arguments() : count(0)
	{
		if (FILE* file = fopen("/proc/self/cmdline", "rb"))
		{
			const size_t length = fread(text, 1, sizeof(text) - 1, file);
			fclose(file);
			text[length] = '\0';
			for (size_t i = 0; i < length && count < MAX_ARGUMENTS; i += strlen(text + i) + 1)
				pointers[count++] = text + i;
		}
		pointers[count] = nullptr;
	}

	enum { MAX_ARGUMENTS = 1024 };
	char text[128 * 1024];
	char* pointers[MAX_ARGUMENTS + 1];
	int count;
};

} // namespace

void getArguments(int& count, char**& arguments)
{
	static Arguments s_arguments;
	count = s_arguments.count;
	arguments = s_arguments.pointers;
}

#endif

} // namespace SystemProcess
