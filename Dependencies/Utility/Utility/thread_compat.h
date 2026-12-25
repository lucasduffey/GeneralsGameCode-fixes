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

// This file contains thread related functions for compatibility with non-windows platforms.
#pragma once
#include <pthread.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif

// pthread_self does not fit, because it is an opaque pointer sized value.
inline unsigned int GetCurrentThreadId()
{
#if defined(__APPLE__)
  __uint64_t id = 0;
  pthread_threadid_np(nullptr, &id);
  return (unsigned int)id;
#elif defined(__linux__)
  static thread_local const unsigned int id = (unsigned int)syscall(SYS_gettid);
  return id;
#else
#error "No implementation for GetCurrentThreadId"
#endif
}

inline void Sleep(int ms)
{
  usleep(ms * 1000);
}

