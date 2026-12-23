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

#include "WWLib/always.h"
#include "Threads.h"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace
{

struct ReleaseThreadState
{
	std::mutex mutex;
	std::condition_variable changed;
	bool running = false;
	bool stop_requested = false;
};

// Is never deleted, because the thread keeps running until the process ends when nobody stops it, like on Windows.
ReleaseThreadState &Get_State ()
{
	static ReleaseThreadState *state = new ReleaseThreadState;
	return *state;
}

} // namespace


void
WWAudioThreadsClass::Create_Delayed_Release_Thread ()
{
	ReleaseThreadState &state = Get_State ();
	std::lock_guard<std::mutex> lock (state.mutex);

	if (!state.running) {
		state.running = true;
		std::thread (Delayed_Release_Thread_Proc, nullptr).detach ();
	}
}


void
WWAudioThreadsClass::End_Delayed_Release_Thread (unsigned timeout)
{
	m_IsShuttingDown = true;

	ReleaseThreadState &state = Get_State ();
	std::unique_lock<std::mutex> lock (state.mutex);

	state.stop_requested = true;
	state.changed.notify_all ();
	state.changed.wait_for (lock, std::chrono::milliseconds (timeout), [&state] { return !state.running; });
}


void
WWAudioThreadsClass::Delayed_Release_Thread_Proc (void * /*param*/)
{
	ReleaseThreadState &state = Get_State ();
	std::unique_lock<std::mutex> lock (state.mutex);

	while (!state.changed.wait_for (lock, std::chrono::milliseconds (Get_Release_Interval ()), [&state] { return state.stop_requested; })) {
		// Releasing an object can add another one, which takes the lock again.
		lock.unlock ();
		Release_Expired_Objects ();
		lock.lock ();
	}

	lock.unlock ();
	Flush_Delayed_Release_Objects ();
	lock.lock ();

	state.running = false;
	state.changed.notify_all ();
}
