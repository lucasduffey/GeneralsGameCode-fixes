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

#include <Utility/socket_compat.h>

#include "always.h"
#include "asynchostlookup.h"

#include <Utility/atomic_adapter.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <process.h>
#else
#include <system_error>
#include <thread>
#endif

// The thread and the class own this together, so that neither has to wait for the other.
struct LookupStruct
{
	std::atomic<int> OwnerCount;
	std::atomic<int> Status;
	unsigned int Address;
	char HostName[256];
};

// This does not use the memory manager of the game, because the thread can end after the memory manager.
static LookupStruct *Create_Lookup(const char *host_name)
{
	void *memory = malloc(sizeof(LookupStruct));
	if (memory == nullptr) {
		return nullptr;
	}
	LookupStruct *lookup = ::new (memory) LookupStruct;
	lookup->OwnerCount = 2;
	lookup->Status = AsyncHostLookupClass::IN_PROGRESS;
	lookup->Address = 0;
	strlcpy(lookup->HostName, host_name, ARRAY_SIZE(lookup->HostName));
	return lookup;
}

static void Release_Lookup(LookupStruct *lookup)
{
	if (lookup->OwnerCount.fetch_sub(1) == 1) {
		lookup->~LookupStruct();
		free(lookup);
	}
}

static void __cdecl Lookup_Thread_Function(void *parameter)
{
	LookupStruct *lookup = static_cast<LookupStruct *>(parameter);
	const hostent *host = gethostbyname(lookup->HostName);
	if (host != nullptr && host->h_addrtype == AF_INET && host->h_addr_list[0] != nullptr) {
		memcpy(&lookup->Address, host->h_addr_list[0], sizeof(lookup->Address));
		lookup->Status = AsyncHostLookupClass::SUCCEEDED;
	} else {
		lookup->Status = AsyncHostLookupClass::FAILED;
	}
	Release_Lookup(lookup);
}

static bool Start_Lookup_Thread(LookupStruct *lookup)
{
#ifdef _WIN32
	const uintptr_t handle = _beginthread(&Lookup_Thread_Function, 0, lookup);
	return handle != static_cast<uintptr_t>(-1);
#else
	try {
		std::thread(&Lookup_Thread_Function, lookup).detach();
		return true;
	} catch (const std::system_error &) {
		return false;
	}
#endif
}

AsyncHostLookupClass::AsyncHostLookupClass() : Lookup(nullptr)
{
}

AsyncHostLookupClass::~AsyncHostLookupClass()
{
	Cancel();
}

bool AsyncHostLookupClass::Start(const char *host_name)
{
	Cancel();

	LookupStruct *lookup = Create_Lookup(host_name);
	if (lookup == nullptr) {
		return false;
	}
	if (!Start_Lookup_Thread(lookup)) {
		Release_Lookup(lookup);
		Release_Lookup(lookup);
		return false;
	}
	Lookup = lookup;
	return true;
}

void AsyncHostLookupClass::Cancel()
{
	if (Lookup != nullptr) {
		Release_Lookup(Lookup);
		Lookup = nullptr;
	}
}

AsyncHostLookupClass::StatusType AsyncHostLookupClass::Get_Status() const
{
	return Lookup != nullptr ? static_cast<StatusType>(Lookup->Status.load()) : IDLE;
}

unsigned int AsyncHostLookupClass::Get_Address() const
{
	return Get_Status() == SUCCEEDED ? Lookup->Address : 0;
}
