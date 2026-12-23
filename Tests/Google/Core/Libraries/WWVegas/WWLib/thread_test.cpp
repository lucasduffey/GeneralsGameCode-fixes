/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include <gtest/gtest.h>
#include <atomic>

#include "WWLib/mutex.h"
#include "WWLib/thread.h"

namespace
{
const int IncrementCount = 20000;

class IncrementThread : public ThreadClass
{
public:
	IncrementThread(MutexClass &mutex, CriticalSectionClass &section, int &mutex_counter, int &section_counter) :
		Mutex(mutex), Section(section), MutexCounter(mutex_counter), SectionCounter(section_counter) {}
	virtual ~IncrementThread() override { Stop(); }

protected:
	virtual void Thread_Function() override
	{
		for (int i = 0; i < IncrementCount; ++i)
		{
			{
				MutexClass::LockClass lock(Mutex);
				MutexClass::LockClass same_thread_lock(Mutex);
				++MutexCounter;
			}
			{
				CriticalSectionClass::LockClass lock(Section);
				CriticalSectionClass::LockClass same_thread_lock(Section);
				++SectionCounter;
			}
		}
	}

private:
	MutexClass &Mutex;
	CriticalSectionClass &Section;
	int &MutexCounter;
	int &SectionCounter;
};

class LoopThread : public ThreadClass
{
public:
	LoopThread() : ThreadClass("Loop"), Started(0), Finished(0), Id(0) {}
	virtual ~LoopThread() override { Stop(); }

	std::atomic<int> Started;
	std::atomic<int> Finished;
	std::atomic<unsigned> Id;

protected:
	virtual void Thread_Function() override
	{
		Id = _Get_Current_Thread_ID();
		++Started;
		while (running)
			Switch_Thread();
		++Finished;
	}
};

class TryLockThread : public ThreadClass
{
public:
	TryLockThread(MutexClass &mutex) : Failed(false), Mutex(mutex) {}
	virtual ~TryLockThread() override { Stop(); }

	std::atomic<bool> Failed;

protected:
	virtual void Thread_Function() override
	{
		MutexClass::LockClass lock(Mutex, 10);
		Failed = lock.Failed();
	}

private:
	MutexClass &Mutex;
};

void Wait_For(ThreadClass &thread)
{
	while (thread.Is_Running())
		ThreadClass::Sleep_Ms(1);
}
}

TEST(Thread, LocksExcludeOtherThreads)
{
	MutexClass mutex;
	CriticalSectionClass section;
	int mutex_counter = 0;
	int section_counter = 0;
	IncrementThread thread1(mutex, section, mutex_counter, section_counter);
	IncrementThread thread2(mutex, section, mutex_counter, section_counter);

	thread1.Execute();
	thread2.Execute();
	Wait_For(thread1);
	Wait_For(thread2);

	MutexClass::LockClass mutex_lock(mutex);
	CriticalSectionClass::LockClass section_lock(section);
	EXPECT_EQ(mutex_counter, 2 * IncrementCount);
	EXPECT_EQ(section_counter, 2 * IncrementCount);
}

TEST(Thread, StopsAndRunsAgain)
{
	LoopThread thread;
	EXPECT_FALSE(thread.Is_Running());

	for (int run = 1; run <= 2; ++run)
	{
		thread.Execute();
		while (thread.Started < run)
			ThreadClass::Sleep_Ms(1);
		EXPECT_TRUE(thread.Is_Running());
		EXPECT_NE(thread.Id, 0u);
		EXPECT_NE(thread.Id, ThreadClass::_Get_Current_Thread_ID());

		thread.Stop();
		EXPECT_FALSE(thread.Is_Running());
		EXPECT_EQ(thread.Finished, run);
	}
}

#ifndef _WIN32
// On Windows, a thread that did not start yet misses the stop and is killed after the timeout.
TEST(Thread, StopIsNotLostBeforeThreadStarts)
{
	for (int i = 0; i < 200; ++i)
	{
		LoopThread thread;
		thread.Execute();
		thread.Stop();
		ASSERT_EQ(thread.Finished, 1);
	}
}
#endif

TEST(Thread, MutexLockTimesOut)
{
	MutexClass mutex;
	TryLockThread thread(mutex);
	{
		MutexClass::LockClass lock(mutex);
		thread.Execute();
		Wait_For(thread);
	}
	EXPECT_TRUE(thread.Failed);

	thread.Execute();
	Wait_For(thread);
	EXPECT_FALSE(thread.Failed);
}
