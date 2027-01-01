/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

#include "mutex.h"
#include "WWDebug/wwdebug.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <chrono>
#include <mutex>
#endif

// ----------------------------------------------------------------------------

MutexClass::MutexClass(const char* name) : handle(nullptr), locked(false)
{
	#ifndef _WIN32
		WWASSERT(name == nullptr); // Mutexes that are shared with other processes are not implemented.
		handle=new std::recursive_timed_mutex;
	#else
		handle=CreateMutex(nullptr,false,name);
		WWASSERT(handle);
	#endif
}

MutexClass::~MutexClass()
{
	#ifndef _WIN32
		WWASSERT(!locked); // Can't delete locked mutex!
		delete static_cast<std::recursive_timed_mutex*>(handle);
	#else
		WWASSERT(!locked); // Can't delete locked mutex!
		CloseHandle(handle);
	#endif
}

bool MutexClass::Lock(int time)
{
	#ifndef _WIN32
		std::recursive_timed_mutex& mutex=*static_cast<std::recursive_timed_mutex*>(handle);
		if (time==WAIT_INFINITE) {
			mutex.lock();
		} else if (!mutex.try_lock_for(std::chrono::milliseconds(time))) {
			return false;
		}
		locked++;
		return true;
	#else
		int res = WaitForSingleObject(handle,time==WAIT_INFINITE ? INFINITE : time);
		if (res!=WAIT_OBJECT_0) return false;
		locked++;
		return true;
	#endif
}

void MutexClass::Unlock()
{
	#ifndef _WIN32
		WWASSERT(locked);
		locked--;
		static_cast<std::recursive_timed_mutex*>(handle)->unlock();
	#else
		WWASSERT(locked);
		locked--;
		int res=ReleaseMutex(handle);
		res;	// silence compiler warnings
		WWASSERT(res);
	#endif
}

// ----------------------------------------------------------------------------

MutexClass::LockClass::LockClass(MutexClass& mutex_,int time) : mutex(mutex_)
{
	failed=!mutex.Lock(time);
}

MutexClass::LockClass::~LockClass()
{
	if (!failed) mutex.Unlock();
}







// ----------------------------------------------------------------------------

CriticalSectionClass::CriticalSectionClass() : handle(nullptr), locked(false)
{
	#ifndef _WIN32
		handle=new std::recursive_mutex;
	#else
		handle=W3DNEWARRAY char[sizeof(CRITICAL_SECTION)];
		InitializeCriticalSection((CRITICAL_SECTION*)handle);
	#endif
}

CriticalSectionClass::~CriticalSectionClass()
{
	#ifndef _WIN32
		WWASSERT(!locked); // Can't delete locked mutex!
		delete static_cast<std::recursive_mutex*>(handle);
	#else
		WWASSERT(!locked); // Can't delete locked mutex!
		DeleteCriticalSection((CRITICAL_SECTION*)handle);
		delete[] handle;
	#endif
}

void CriticalSectionClass::Lock()
{
	#ifndef _WIN32
		static_cast<std::recursive_mutex*>(handle)->lock();
		locked++;
	#else
		EnterCriticalSection((CRITICAL_SECTION*)handle);
		locked++;
	#endif
}

void CriticalSectionClass::Unlock()
{
	#ifndef _WIN32
		WWASSERT(locked);
		locked--;
		static_cast<std::recursive_mutex*>(handle)->unlock();
	#else
		WWASSERT(locked);
		locked--;
		LeaveCriticalSection((CRITICAL_SECTION*)handle);
	#endif
}

// ----------------------------------------------------------------------------

CriticalSectionClass::LockClass::LockClass(CriticalSectionClass& critical_section) : CriticalSection(critical_section)
{
	CriticalSection.Lock();
}

CriticalSectionClass::LockClass::~LockClass()
{
	CriticalSection.Unlock();
}


