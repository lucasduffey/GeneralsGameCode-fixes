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

#include "WWLib/mpsc_intrusive_queue.h"
#include "WWLib/mutex.h"
#include "WWLib/thread.h"

// These tests never run two ThreadClass objects at once, and wait for the work of a thread instead of its end.
// On Windows, the thread list in Except.cpp has no lock and mixes up threads of the same name, and Execute()
// overwrites the handle of a thread that ends before Execute() returns.

namespace
{
const int IncrementCount = 20000;

class WorkerThread : public ThreadClass
{
public:
	WorkerThread() : Started(0), WorkDone(0), Finished(0), Id(0) {}

	void Wait_For_Work(int run = 1)
	{
		while (WorkDone < run)
			Sleep_Ms(1);
	}

	std::atomic<int> Started;
	std::atomic<int> WorkDone;
	std::atomic<int> Finished;
	std::atomic<unsigned> Id;

protected:
	virtual void Work() {}

	virtual void Thread_Function() override
	{
		Id = _Get_Current_Thread_ID();
		++Started;
		Work();
		++WorkDone;
		while (running)
			Switch_Thread();
		++Finished;
	}
};

void Increment(MutexClass &mutex, CriticalSectionClass &section, int &mutex_counter, int &section_counter)
{
	for (int i = 0; i < IncrementCount; ++i)
	{
		{
			MutexClass::LockClass lock(mutex);
			MutexClass::LockClass same_thread_lock(mutex);
			++mutex_counter;
		}
		{
			CriticalSectionClass::LockClass lock(section);
			CriticalSectionClass::LockClass same_thread_lock(section);
			++section_counter;
		}
	}
}

class IncrementThread : public WorkerThread
{
public:
	IncrementThread(MutexClass &mutex, CriticalSectionClass &section, int &mutex_counter, int &section_counter) :
		Mutex(mutex), Section(section), MutexCounter(mutex_counter), SectionCounter(section_counter) {}
	virtual ~IncrementThread() override { Stop(); }

protected:
	virtual void Work() override { Increment(Mutex, Section, MutexCounter, SectionCounter); }

private:
	MutexClass &Mutex;
	CriticalSectionClass &Section;
	int &MutexCounter;
	int &SectionCounter;
};

class LoopThread : public WorkerThread
{
public:
	virtual ~LoopThread() override { Stop(); }
};

class TryLockThread : public WorkerThread
{
public:
	TryLockThread(MutexClass &mutex) : Failed(false), Mutex(mutex) {}
	virtual ~TryLockThread() override { Stop(); }

	std::atomic<bool> Failed;

protected:
	virtual void Work() override
	{
		MutexClass::LockClass lock(Mutex, 10);
		Failed = lock.Failed();
	}

private:
	MutexClass &Mutex;
};
}

TEST(Thread, LocksExcludeOtherThreads)
{
	MutexClass mutex;
	CriticalSectionClass section;
	int mutex_counter = 0;
	int section_counter = 0;
	IncrementThread thread(mutex, section, mutex_counter, section_counter);

	thread.Execute();
	while (thread.Started == 0)
		ThreadClass::Sleep_Ms(1);
	Increment(mutex, section, mutex_counter, section_counter);
	thread.Wait_For_Work();

	EXPECT_EQ(mutex_counter, 2 * IncrementCount);
	EXPECT_EQ(section_counter, 2 * IncrementCount);
}

TEST(Thread, RunsAndStops)
{
	LoopThread thread;
	EXPECT_FALSE(thread.Is_Running());

	thread.Execute();
	thread.Wait_For_Work();
	EXPECT_TRUE(thread.Is_Running());
	EXPECT_NE(thread.Id, 0u);
	EXPECT_NE(thread.Id, ThreadClass::_Get_Current_Thread_ID());

	thread.Stop();
	EXPECT_FALSE(thread.Is_Running());
	EXPECT_EQ(thread.Finished, 1);
}

TEST(Thread, MutexLockTimesOut)
{
	MutexClass mutex;
	{
		MutexClass::LockClass lock(mutex);
		TryLockThread thread(mutex);
		thread.Execute();
		thread.Wait_For_Work();
		EXPECT_TRUE(thread.Failed);
	}

	TryLockThread thread(mutex);
	thread.Execute();
	thread.Wait_For_Work();
	EXPECT_FALSE(thread.Failed);
}

#ifndef _WIN32
// On Windows, the end of the previous run can still clear the thread id of the new run.
TEST(Thread, RunsAgainAfterStop)
{
	LoopThread thread;
	for (int run = 1; run <= 50; ++run)
	{
		thread.Execute();
		thread.Wait_For_Work(run);
		thread.Stop();
		ASSERT_FALSE(thread.Is_Running());
		ASSERT_EQ(thread.Finished, run);
	}
}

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

namespace
{
struct QueuedNumber
{
	QueuedNumber* next;
	int producer;
	int number;
};

struct Producer
{
	MPSCIntrusiveQueue<QueuedNumber>* queue;
	int index;
};

void Produce(void* parameter)
{
	const Producer& producer = *static_cast<const Producer*>(parameter);
	for (int i = 0; i < IncrementCount; ++i)
	{
		QueuedNumber* node = new QueuedNumber;
		node->producer = producer.index;
		node->number = i;
		producer.queue->Push(node);
	}
}
} // namespace

TEST(Thread, DetachedThreadsFillQueue)
{
	const int count = 4;
	MPSCIntrusiveQueue<QueuedNumber> queue;
	Producer producers[count];
	for (int i = 0; i < count; ++i)
	{
		producers[i].queue = &queue;
		producers[i].index = i;
		ASSERT_TRUE(ThreadClass::Run_Detached(&Produce, &producers[i]));
	}

	// Each thread adds its numbers in order, and none may get lost.
	int next_numbers[count] = {};
	for (int received = 0; received < count * IncrementCount;)
	{
		QueuedNumber* node = queue.Flush();
		if (node == nullptr)
			ThreadClass::Sleep_Ms(1);
		while (node != nullptr)
		{
			QueuedNumber* next = node->next;
			EXPECT_EQ(node->number, next_numbers[node->producer]++);
			delete node;
			node = next;
			++received;
		}
	}
	EXPECT_EQ(queue.Flush(), nullptr);
}
