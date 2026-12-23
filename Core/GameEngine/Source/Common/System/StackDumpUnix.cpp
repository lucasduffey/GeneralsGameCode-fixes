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

#include "Common/StackDump.h"

#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>

AsciiString g_LastErrorDump;

static void StackDumpDefaultHandler(const char* line)
{
	DEBUG_LOG(("%s", line));
}

void StackDump(void (*callback)(const char*))
{
	void* addresses[64];
	FillStackAddresses(addresses, ARRAY_SIZE(addresses), 1);
	StackDumpFromAddresses(addresses, ARRAY_SIZE(addresses), callback);
}

void FillStackAddresses(void** addresses, unsigned int count, unsigned int skip)
{
	void* all[128];
	// Skips this function as well.
	const unsigned int first = skip + 1;
	const int found = backtrace(all, (int)std::min<size_t>((size_t)count + first, ARRAY_SIZE(all)));
	for (unsigned int i = 0; i < count; ++i)
		addresses[i] = (int)(first + i) < found ? all[first + i] : nullptr;
}

void StackDumpFromAddresses(void** addresses, unsigned int count, void (*callback)(const char*))
{
	if (callback == nullptr)
		callback = StackDumpDefaultHandler;

	for (; count > 0 && *addresses != nullptr; --count, ++addresses)
	{
		char name[256];
		char filename[256];
		unsigned int lineNumber;
		unsigned int offset;
		GetFunctionDetails(*addresses, name, filename, &lineNumber, &offset);

		char line[640];
		snprintf(line, ARRAY_SIZE(line), "  %s : %s + 0x%x, 0x%p", filename, name, offset, *addresses);
		callback(line);
	}
}

// The name and the file name must have space for 256 characters. The file is the program or library, and there is no
// line number, because these platforms do not give the source position to the program itself.
void GetFunctionDetails(void* pointer, char* name, char* filename, unsigned int* linenumber, unsigned int* address)
{
	strcpy(name, "<Unknown>");
	strcpy(filename, "<Unknown>");
	if (linenumber != nullptr)
		*linenumber = 0;
	if (address != nullptr)
		*address = 0;

	Dl_info info;
	if (dladdr(pointer, &info) == 0)
		return;

	if (info.dli_fname != nullptr)
		strlcpy(filename, info.dli_fname, 256);
	if (info.dli_sname != nullptr)
	{
		int status = 0;
		char* readableName = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, &status);
		strlcpy(name, readableName != nullptr ? readableName : info.dli_sname, 256);
		free(readableName);
	}
	// Without a name, the offset in the file still finds the function with a symbol tool.
	const void* start = info.dli_sname != nullptr ? info.dli_saddr : info.dli_fbase;
	if (address != nullptr)
		*address = (unsigned int)((const char*)pointer - (const char*)start);
}
