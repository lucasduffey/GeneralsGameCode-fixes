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

#include "WWLib/INI.h"
#include "WWLib/widestring.h"
#include <limits.h>
#include <time.h>

TEST(WideString, ConvertsNarrowText)
{
	WideStringClass wide("Tank 42");
	EXPECT_EQ(wide.Get_Length(), 7);
	EXPECT_TRUE(wide == UNITEXT("Tank 42"));

	StringClass narrow;
	EXPECT_TRUE(wide.Convert_To(narrow));
	EXPECT_STREQ(narrow.str(), "Tank 42");
	EXPECT_EQ(narrow.Get_Length(), 7);
}

TEST(WideString, ComparesAndChangesText)
{
	WideStringClass wide(UNITEXT("  Alpha "));
	wide.Trim();
	EXPECT_TRUE(wide == UNITEXT("Alpha"));
	EXPECT_EQ(wide.Compare_No_Case(UNITEXT("aLPHA")), 0);
	EXPECT_TRUE(wide < UNITEXT("Beta"));
	EXPECT_TRUE(wide > UNITEXT("Aa"));

	wide += UNITEXT(" Bravo");
	EXPECT_TRUE(wide == UNITEXT("Alpha Bravo"));
	wide.Erase(0, 6);
	EXPECT_TRUE(wide == UNITEXT("Bravo"));
}

#ifndef _WIN32
TEST(WideString, NarrowTextIsUtf8)
{
	WideStringClass wide("\xC3\xBC\xF0\x9F\x98\x80");
	EXPECT_EQ(wide.Get_Length(), 3);
	EXPECT_TRUE(wide == u"\u00FC\U0001F600");

	StringClass narrow;
	EXPECT_TRUE(wide.Convert_To(narrow));
	EXPECT_STREQ(narrow.str(), "\xC3\xBC\xF0\x9F\x98\x80");

	EXPECT_FALSE(wide.Convert_From("\xC3"));
}
#endif

// The INI file stores the 16-bit characters as Base64.
TEST(WideString, IniFileKeepsWideText)
{
	INIClass ini;
	ASSERT_TRUE(ini.Put_Wide_String("Section", "Entry", UNITEXT("\u00FCber")));

	StringClass encoded;
	ini.Get_String(encoded, "Section", "Entry");
	EXPECT_STREQ(encoded.str(), "/ABiAGUAcgAAAA==");

	WideStringClass wide;
	ini.Get_Wide_String(wide, "Section", "Entry");
	EXPECT_TRUE(wide == UNITEXT("\u00FCber"));

	ini.Get_Wide_String(wide, "Section", "Missing", UNITEXT("Default"));
	EXPECT_TRUE(wide == UNITEXT("Default"));
}

TEST(WideString, FormatsNumbersAndText)
{
	WideStringClass wide;
	EXPECT_EQ(wide.Format(UNITEXT("%d|%5d|%-5d|%05d|%2.2d|%u"), -7, 42, 42, 42, 3, 4000000000u), 34);
	EXPECT_TRUE(wide == UNITEXT("-7|   42|42   |00042|03|4000000000"));

	wide.Format(UNITEXT("%8.8X %02x %.2f %g %%"), 0xBEEFu, 10u, 2.5, 0.25);
	EXPECT_TRUE(wide == UNITEXT("0000BEEF 0a 2.50 0.25 %"));

	wide.Format(UNITEXT("[%ls] [%hs] [%6ls] [%-6hs] [%.2ls]"), UNITEXT("\u00FCber"), "narrow", UNITEXT("abc"), "abc", UNITEXT("abc"));
	EXPECT_TRUE(wide == UNITEXT("[\u00FCber] [narrow] [   abc] [abc   ] [ab]"));

	wide.Format(UNITEXT("%*d|%-*d|%.*f"), 4, 1, 4, 1, 1, 0.5);
	EXPECT_TRUE(wide == UNITEXT("   1|1   |0.5"));
}

#ifndef _WIN32
// In a wide format, Windows reads %s as wide text and %S as narrow text.
TEST(WideString, FormatFollowsWindowsTextConversions)
{
	WideStringClass wide;
	wide.Format(u"%s %S %c%C", u"wide", "narrow", u'\u00FC', 'n');
	EXPECT_TRUE(wide == u"wide narrow \u00FCn");
}

TEST(WideString, FormatReportsTextThatDoesNotFit)
{
	unichar buffer[4];
	EXPECT_EQ(swprintf(buffer, 4, u"%s", u"abc"), 3);
	EXPECT_EQ(swprintf(buffer, 4, u"%s", u"abcd"), -1);
	EXPECT_TRUE(wcscmp(buffer, u"abc") == 0);
	EXPECT_EQ(swprintf(buffer, 4, u"%n", nullptr), -1);
}

TEST(WideString, SearchFunctionsMatchTheStandardOnes)
{
	const unichar* text = u"one two one";
	EXPECT_EQ(wcschr(text, u'o'), text);
	EXPECT_EQ(wcschr(text, u'\0'), text + 11);
	EXPECT_EQ(wcschr(text, u'x'), nullptr);
	EXPECT_EQ(wcsrchr(text, u'o'), text + 8);
	EXPECT_EQ(wcsstr(text, u"two"), text + 4);
	EXPECT_EQ(wcsstr(text, u""), text);
	EXPECT_EQ(wcsstr(text, u"three"), nullptr);
	EXPECT_EQ(wcspbrk(text, u"wt"), text + 4);
	EXPECT_EQ(wcspbrk(text, u"xyz"), nullptr);
	EXPECT_EQ(wcsspn(text, u"eno"), 3u);
	EXPECT_EQ(wcscspn(text, u" "), 3u);

	unichar buffer[6] = u"abcde";
	wcsncpy(buffer, u"xy", 4);
	EXPECT_EQ(buffer[1], u'y');
	EXPECT_EQ(buffer[3], u'\0');
	EXPECT_EQ(buffer[4], u'e');
}

TEST(WideString, NumbersMatchTheWindowsFunctions)
{
	EXPECT_EQ(_wtoi(u" -42x"), -42);
	EXPECT_EQ(_wtoi(u"+7"), 7);
	EXPECT_EQ(_wtoi(u"abc"), 0);
	EXPECT_EQ(_wtoi(u"-2147483648"), INT_MIN);
	EXPECT_EQ(_wtoi(u"99999999999999999999"), INT_MAX);

	char text[33];
	EXPECT_STREQ(itoa(0, text, 10), "0");
	EXPECT_STREQ(itoa(INT_MIN, text, 10), "-2147483648");
	EXPECT_STREQ(itoa(-1, text, 16), "ffffffff");
	EXPECT_STREQ(itoa(5, text, 2), "101");
}

TEST(WideString, FormatsTime)
{
	tm time = {};
	time.tm_year = 125;
	time.tm_mon = 9;
	time.tm_mday = 17;
	time.tm_hour = 13;
	unichar text[20];
	EXPECT_EQ(wcsftime(text, 20, u"%Y-%m-%d %H:%M:%S", &time), 19u);
	EXPECT_TRUE(wcscmp(text, u"2025-10-17 13:00:00") == 0);
	EXPECT_EQ(wcsftime(text, 19, u"%Y-%m-%d %H:%M:%S", &time), 0u);
}
#endif
