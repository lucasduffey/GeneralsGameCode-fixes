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
#include "WWLib/widestring.h"

#include <algorithm>
#include <langinfo.h>
#include <locale.h>
#include <sys/time.h>
#ifdef __APPLE__
#include <xlocale.h>
#endif

namespace
{

// Reads the regional settings of the user without changing the locale of the game, which would change how it reads numbers.
class UserTimeLocale
{
public:
	UserTimeLocale() : m_locale(newlocale(LC_TIME_MASK | LC_CTYPE_MASK, "", nullptr))
	{
		if (m_locale == nullptr)
			m_locale = newlocale(LC_TIME_MASK | LC_CTYPE_MASK, "C", nullptr);
	}

	~UserTimeLocale()
	{
		if (m_locale != nullptr)
			freelocale(m_locale);
	}

	const char* getTimeFormatWithoutSeconds() const
	{
		const char* format = nl_langinfo_l(T_FMT, m_locale);
		const Bool is12Hours = strstr(format, "%r") || strstr(format, "%I") || strstr(format, "%l") || strstr(format, "%p");
		return is12Hours ? "%I:%M %p" : "%H:%M";
	}

	UnicodeString format(const char* format, const LocalTime& localTime) const
	{
		tm time = {};
		time.tm_year = localTime.year - 1900;
		time.tm_mon = localTime.month - 1;
		time.tm_wday = localTime.dayOfWeek;
		time.tm_mday = localTime.day;
		time.tm_hour = localTime.hour;
		time.tm_min = localTime.minute;
		time.tm_sec = localTime.second;
		time.tm_isdst = -1;

		// The date can come from a replay or save game file. Like on Windows, an invalid one gives no text.
		if (localTime.month < 1 || localTime.month > 12 || localTime.day < 1 || localTime.day > 31 || localTime.dayOfWeek > 6
			|| localTime.hour > 23 || localTime.minute > 59 || localTime.second > 59)
		{
			return UnicodeString::TheEmptyString;
		}

		char text[256];
		if (m_locale == nullptr || strftime_l(text, sizeof(text), format, &time, m_locale) == 0)
			return UnicodeString::TheEmptyString;

		WideStringClass wideText;
		wideText.Convert_From(text);
		return UnicodeString(wideText.Peek_Buffer());
	}

private:
	UserTimeLocale(const UserTimeLocale&);
	UserTimeLocale& operator=(const UserTimeLocale&);

	locale_t m_locale;
};

} // namespace

LocalTime getCurrentLocalTime()
{
	timeval now;
	gettimeofday(&now, nullptr);
	tm time;
	localtime_r(&now.tv_sec, &time);

	LocalTime localTime;
	localTime.year = time.tm_year + 1900;
	localTime.month = time.tm_mon + 1;
	localTime.dayOfWeek = time.tm_wday;
	localTime.day = time.tm_mday;
	localTime.hour = time.tm_hour;
	localTime.minute = time.tm_min;
	localTime.second = std::min(time.tm_sec, 59); // Windows has no leap seconds.
	localTime.milliseconds = now.tv_usec / 1000;
	return localTime;
}

UnicodeString getUnicodeDateBuffer(const LocalTime& localTime)
{
	return UserTimeLocale().format("%x", localTime);
}

UnicodeString getUnicodeTimeBuffer(const LocalTime& localTime)
{
	const UserTimeLocale locale;
	return locale.format(locale.getTimeFormatWithoutSeconds(), localTime);
}
