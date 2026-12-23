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

#include "PreRTS.h"

#include "Common/LocalTime.h"

// The date can come from a replay or save game file. Windows does not format an invalid one, which gives no text.
static SYSTEMTIME toSystemTime(const LocalTime& localTime)
{
	SYSTEMTIME systemTime;
	systemTime.wYear = localTime.year;
	systemTime.wMonth = localTime.month;
	systemTime.wDayOfWeek = localTime.dayOfWeek;
	systemTime.wDay = localTime.day;
	systemTime.wHour = localTime.hour;
	systemTime.wMinute = localTime.minute;
	systemTime.wSecond = localTime.second;
	systemTime.wMilliseconds = localTime.milliseconds;
	return systemTime;
}

LocalTime getCurrentLocalTime()
{
	SYSTEMTIME systemTime;
	GetLocalTime(&systemTime);

	LocalTime localTime;
	localTime.year = systemTime.wYear;
	localTime.month = systemTime.wMonth;
	localTime.dayOfWeek = systemTime.wDayOfWeek;
	localTime.day = systemTime.wDay;
	localTime.hour = systemTime.wHour;
	localTime.minute = systemTime.wMinute;
	localTime.second = systemTime.wSecond;
	localTime.milliseconds = systemTime.wMilliseconds;
	return localTime;
}

// TheSuperHackers @tweak Use the user's default locale instead of the system default to match Windows regional settings.
// This allows regional formats such as Europe (English) to use 24-hour and DD/MM/YYYY formats in-game.
UnicodeString getUnicodeDateBuffer(const LocalTime& localTime)
{
	const SYSTEMTIME timeVal = toSystemTime(localTime);

	// setup date buffer for local region date format
	#define DATE_BUFFER_SIZE 256
	OSVERSIONINFO	osvi;
	osvi.dwOSVersionInfoSize=sizeof(OSVERSIONINFO);
	UnicodeString displayDateBuffer;
	if (GetVersionEx(&osvi))
	{
		//check if we're running Win9x variant since they may need different characters
		if (osvi.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS)
		{
			char dateBuffer[ DATE_BUFFER_SIZE ] = { 0 };
			GetDateFormat( LOCALE_USER_DEFAULT,
										 DATE_SHORTDATE,
										 &timeVal,
										 nullptr,
										 dateBuffer, sizeof(dateBuffer) );
			displayDateBuffer.translate(dateBuffer);
			return displayDateBuffer;
		}
	}
	WideChar dateBuffer[ DATE_BUFFER_SIZE ] = { 0 };
	GetDateFormatW( LOCALE_USER_DEFAULT,
								 DATE_SHORTDATE,
								 &timeVal,
								 nullptr,
								 dateBuffer, ARRAY_SIZE(dateBuffer) );
	displayDateBuffer.set(dateBuffer);
	return displayDateBuffer;
}

UnicodeString getUnicodeTimeBuffer(const LocalTime& localTime)
{
	const SYSTEMTIME timeVal = toSystemTime(localTime);

	// setup time buffer for local region time format
	UnicodeString displayTimeBuffer;
	OSVERSIONINFO	osvi;
	osvi.dwOSVersionInfoSize=sizeof(OSVERSIONINFO);
	if (GetVersionEx(&osvi))
	{
		//check if we're running Win9x variant since they may need different characters
		if (osvi.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS)
		{
			char timeBuffer[ DATE_BUFFER_SIZE ] = { 0 };
			GetTimeFormat( LOCALE_USER_DEFAULT,
										 TIME_NOSECONDS|TIME_FORCE24HOURFORMAT|TIME_NOTIMEMARKER,
										 &timeVal,
										 nullptr,
										 timeBuffer, sizeof(timeBuffer) );
			displayTimeBuffer.translate(timeBuffer);
			return displayTimeBuffer;
		}
	}
	// setup time buffer for local region time format
	#define TIME_BUFFER_SIZE 256
	WideChar timeBuffer[ TIME_BUFFER_SIZE ] = { 0 };
	GetTimeFormatW( LOCALE_USER_DEFAULT,
								 TIME_NOSECONDS,
								 &timeVal,
								 nullptr,
								 timeBuffer,
								 ARRAY_SIZE(timeBuffer) );
	displayTimeBuffer.set(timeBuffer);
	return displayTimeBuffer;
}
