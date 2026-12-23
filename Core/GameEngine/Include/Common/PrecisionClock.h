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

#pragma once

#ifndef _WIN32
#include <time.h>
#endif

// Clock for measuring short times. It never goes backwards and has no relation to the time of day.
namespace PrecisionClock
{

inline Int64 getTicks()
{
#ifdef _WIN32
	LARGE_INTEGER ticks;
	QueryPerformanceCounter(&ticks);
	return ticks.QuadPart;
#else
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<Int64>(now.tv_sec) * 1000000000 + now.tv_nsec;
#endif
}

inline Int64 getTicksPerSecond()
{
#ifdef _WIN32
	LARGE_INTEGER frequency;
	QueryPerformanceFrequency(&frequency);
	return frequency.QuadPart;
#else
	return 1000000000;
#endif
}

} // namespace PrecisionClock
