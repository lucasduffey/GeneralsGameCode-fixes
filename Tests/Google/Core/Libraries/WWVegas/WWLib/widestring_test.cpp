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
