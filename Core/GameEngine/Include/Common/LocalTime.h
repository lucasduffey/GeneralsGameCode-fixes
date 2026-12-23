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

#include "Common/UnicodeString.h"

// A date and time in the time zone of the user.
// Replay files contain this struct as is. It has the layout of the Win32 SYSTEMTIME and must keep it.
struct LocalTime
{
	UnsignedShort year;
	UnsignedShort month; ///< 1 to 12
	UnsignedShort dayOfWeek; ///< 0 to 6, starts on Sunday
	UnsignedShort day; ///< 1 to 31
	UnsignedShort hour;
	UnsignedShort minute;
	UnsignedShort second;
	UnsignedShort milliseconds;
};

static_assert(sizeof(LocalTime) == 16, "LocalTime does not match the replay file format");

LocalTime getCurrentLocalTime();

// These format for display, in the regional format of the user.
UnicodeString getUnicodeDateBuffer(const LocalTime& localTime);
UnicodeString getUnicodeTimeBuffer(const LocalTime& localTime);
