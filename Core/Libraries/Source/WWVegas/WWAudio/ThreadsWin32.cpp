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

#include "WWLib/always.h"
#include "Threads.h"
#include <windows.h>
#include <process.h>

static HANDLE DelayedReleaseThread	= (HANDLE)-1;
static HANDLE DelayedReleaseEvent	= (HANDLE)-1;


///////////////////////////////////////////////////////////////////////////////////////////
//
//	Create_Delayed_Release_Thread
//
///////////////////////////////////////////////////////////////////////////////////////////
void
WWAudioThreadsClass::Create_Delayed_Release_Thread ()
{
	//
	//	If the thread isn't already running, then
	//
	if (DelayedReleaseThread == (HANDLE)-1) {
		DelayedReleaseEvent	= ::CreateEvent (nullptr, FALSE, FALSE, nullptr);
		DelayedReleaseThread = (HANDLE)::_beginthread (Delayed_Release_Thread_Proc, 0, nullptr);
	}
}


///////////////////////////////////////////////////////////////////////////////////////////
//
//	End_Delayed_Release_Thread
//
///////////////////////////////////////////////////////////////////////////////////////////
void
WWAudioThreadsClass::End_Delayed_Release_Thread (unsigned timeout)
{
	m_IsShuttingDown = true;

	//
	//	If the thread is running, then wait for it to finish
	//
	if (DelayedReleaseThread != (HANDLE)-1) {
		::SetEvent (DelayedReleaseEvent);
		::WaitForSingleObject (DelayedReleaseThread, timeout);

		DelayedReleaseEvent	= (HANDLE)-1;
		DelayedReleaseThread	= (HANDLE)-1;
	}
}


///////////////////////////////////////////////////////////////////////////////////////////
//
//	Delayed_Release_Thread_Proc
//
///////////////////////////////////////////////////////////////////////////////////////////
void __cdecl
WWAudioThreadsClass::Delayed_Release_Thread_Proc (void * /*param*/)
{
	//
	//	Keep looping forever until we are singalled to quit (or an error occurs)
	//
	while (::WaitForSingleObject (DelayedReleaseEvent, Get_Release_Interval ()) == WAIT_TIMEOUT) {
		Release_Expired_Objects ();
	}

	Flush_Delayed_Release_Objects ();
}
