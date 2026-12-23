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

#include <ICU/utf8.h>

#include <spawn.h>
#include <stdio.h>
#include <unistd.h>

#ifdef __APPLE__
#include <crt_externs.h>
#include <mach/mach.h>
#include <mach-o/dyld.h>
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

Bool getExecutablePath(WideChar* path, size_t pathSize)
{
	Char utf8Path[4096];
	if (!getExecutablePath(utf8Path, ARRAY_SIZE(utf8Path)))
		return FALSE;
	// This is larger than any buffer when the path is not valid UTF-8.
	const size_t length = Utf8_To_Wide(path, pathSize, utf8Path, strlen(utf8Path));
	return length > 0 && length < pathSize;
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

Bool getComputerName(Char* name, size_t nameSize)
{
	if (gethostname(name, nameSize) != 0)
		return FALSE;
	// A name that is too long can miss its end.
	return memchr(name, '\0', nameSize) != nullptr;
}

Bool getUserName(Char* name, size_t nameSize)
{
	return getlogin_r(name, nameSize) == 0;
}

Bool startProgram(const Char* path)
{
#ifdef __APPLE__
	char** environment = *_NSGetEnviron();
#else
	char** environment = environ;
#endif
	char* arguments[] = { const_cast<Char*>(path), nullptr };
	pid_t process;
	return posix_spawn(&process, path, nullptr, nullptr, arguments, environment) == 0;
}

FreeMemory getFreeMemory()
{
	FreeMemory memory = {};
#ifdef __APPLE__
	vm_statistics64_data_t statistics;
	mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
	if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&statistics, &count) == KERN_SUCCESS)
		memory.physical = (UnsignedInt)((uint64_t)statistics.free_count * (sysconf(_SC_PAGESIZE) / 1024));
#else
	const long pages = sysconf(_SC_AVPHYS_PAGES);
	if (pages > 0)
		memory.physical = (UnsignedInt)((uint64_t)pages * (sysconf(_SC_PAGESIZE) / 1024));
#endif
	return memory;
}

} // namespace SystemProcess
