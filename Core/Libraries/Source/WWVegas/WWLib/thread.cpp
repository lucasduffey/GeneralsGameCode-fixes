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


#include "thread.h"
#include "Except.h"
#include "WWDebug/wwdebug.h"
#pragma warning ( push )
#pragma warning ( disable : 4201 )
#include "systimer.h"
#pragma warning ( pop )

#ifdef _WIN32
#include <process.h>
#include <windows.h>
#else
#include <system_error>
#endif

ThreadClass::ThreadClass(const char *thread_name, ExceptionHandlerType exception_handler) : handle(0), running(false), thread_priority(0)
{
	if (thread_name) {
		size_t nameLen = strlcpy(ThreadName, thread_name, ARRAY_SIZE(ThreadName));
		(void)nameLen; assert(nameLen < ARRAY_SIZE(ThreadName));
	} else {
		strcpy(ThreadName, "No name");
	}

	ExceptionHandler = exception_handler;
}

ThreadClass::~ThreadClass()
{
	Stop();
}

void __cdecl ThreadClass::Internal_Thread_Function(void* params)
{
	ThreadClass* tc=reinterpret_cast<ThreadClass*>(params);
#ifdef _WIN32
	// The other platforms set this before the thread starts, so that a Stop() that comes earlier is not lost.
	tc->running=true;
#endif
	tc->ThreadID = GetCurrentThreadId();

#ifdef _WIN32
	Register_Thread_ID(tc->ThreadID, tc->ThreadName);

#if defined(_MSC_VER)
	// MSVC supports structured exception handling (__try/__except)
	if (tc->ExceptionHandler != nullptr) {
		__try {
			tc->Thread_Function();
		} __except(tc->ExceptionHandler(GetExceptionCode(), GetExceptionInformation())) {};
	} else {
		tc->Thread_Function();
	}
#elif defined(__GNUC__) && defined(_WIN32)
	// GCC/MinGW-w64 doesn't support MSVC's __try/__except syntax
	// Call Thread_Function directly without SEH support
	tc->Thread_Function();
#else
	#error "ThreadClass::Internal_Thread_Function: Unsupported compiler. This code requires MSVC or GCC/MinGW-w64 targeting Windows."
#endif

#else //_WIN32
	tc->Thread_Function();
#endif //_WIN32

#ifdef _WIN32
	Unregister_Thread_ID(tc->ThreadID, tc->ThreadName);
#endif // _WIN32
#ifdef _WIN32
	tc->handle=0;
	tc->ThreadID = 0;
#else
	tc->ThreadID = 0;
	tc->handle=false; // Must be last, because the owner of the thread may continue now.
#endif
}

void ThreadClass::Execute()
{
	WWASSERT(!handle);	// Only one thread at a time!
	#ifndef _WIN32
		if (native_thread.joinable()) {
			native_thread.join(); // The previous run has returned already.
		}
		running=true;
		handle=true;
		native_thread=std::thread(&Internal_Thread_Function,this);
	#else
		handle=_beginthread(&Internal_Thread_Function,0,this);
		SetThreadPriority((HANDLE)handle,THREAD_PRIORITY_NORMAL+thread_priority);
		WWDEBUG_SAY(("ThreadClass::Execute: Started thread %s, thread ID is %X", ThreadName, handle));
	#endif
}

void ThreadClass::Set_Priority(int priority)
{
	#ifndef _WIN32
		thread_priority=priority;
	#else
		thread_priority=priority;
		if (handle) SetThreadPriority((HANDLE)handle,THREAD_PRIORITY_NORMAL+thread_priority);
	#endif
}

void ThreadClass::Stop(unsigned ms)
{
	#ifndef _WIN32
		running=false;
		if (!native_thread.joinable()) {
			return;
		}
		const unsigned time=TIMEGETTIME();
		while (handle) {
			if ((TIMEGETTIME()-time)>ms) {
				WWDEBUG_SAY(("ThreadClass::Stop: Thread %s does not respond, waiting for it", ThreadName));
				break;
			}
			Sleep(1);
		}
		native_thread.join();
	#else
		running=false;
		unsigned time=TIMEGETTIME();
		while (handle) {
			if ((TIMEGETTIME()-time)>ms) {
				int res=TerminateThread((HANDLE)handle,0);
				res;	// just to silence compiler warnings
				WWASSERT(res);	// Thread still not killed!
				handle=0;
			}
			Sleep(0);
		}
	#endif
}

void ThreadClass::Sleep_Ms(unsigned ms)
{
	Sleep(ms);
}

#ifdef _WIN32
HANDLE test_event = ::CreateEvent (nullptr, FALSE, FALSE, "");
#endif

void ThreadClass::Switch_Thread()
{
	#ifndef _WIN32
		Sleep(1);
	#else
		//	::SwitchToThread ();
		::WaitForSingleObject (test_event, 1);
		//	Sleep(1);	// Note! Parameter can not be 0 (or the thread switch doesn't occur)
	#endif
}

struct DetachedCall
{
	void (*function)(void *);
	void *parameter;
};

#ifdef _WIN32
static DWORD WINAPI Detached_Thread_Function(LPVOID parameter)
#else
static void Detached_Thread_Function(void *parameter)
#endif
{
	const DetachedCall call = *static_cast<DetachedCall *>(parameter);
	delete static_cast<DetachedCall *>(parameter);
	call.function(call.parameter);
#ifdef _WIN32
	return 0;
#endif
}

bool ThreadClass::Run_Detached(void (*function)(void *), void *parameter)
{
	DetachedCall *call = new DetachedCall;
	call->function = function;
	call->parameter = parameter;
	#ifndef _WIN32
		try {
			std::thread(&Detached_Thread_Function, call).detach();
			return true;
		} catch (const std::system_error &) {
		}
	#else
		const HANDLE thread = CreateThread(nullptr, 0, &Detached_Thread_Function, call, 0, nullptr);
		if (thread != nullptr) {
			CloseHandle(thread);
			return true;
		}
	#endif
	delete call;
	return false;
}

// Return calling thread's unique thread id
unsigned ThreadClass::_Get_Current_Thread_ID()
{
	return GetCurrentThreadId();
}

bool ThreadClass::Is_Running()
{
	return !!handle;
}
