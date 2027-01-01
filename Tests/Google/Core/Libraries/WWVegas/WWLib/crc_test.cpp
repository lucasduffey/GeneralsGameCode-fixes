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

#include "WWLib/CRC.h"

// The expected values were calculated with a separate 32-bit model of the algorithm. Files and network messages rely on
// them, so they must not depend on the size of long.
static void Expect_Engine_CRC(const char *text, int length, int32_t expected)
{
	CRCEngine whole;
	EXPECT_EQ(whole(text, length), expected);

	CRCEngine bytes;
	for (int i = 0; i < length; ++i)
		bytes(text[i]);
	EXPECT_EQ(bytes(), expected);

	// The blocks start and end inside of the 32-bit elements.
	CRCEngine blocks;
	blocks(text, 3);
	blocks(text + 3, length - 3);
	EXPECT_EQ(static_cast<long>(blocks), expected);
}

TEST(CRC, EngineMatches32BitModel)
{
	Expect_Engine_CRC("GeneralsGameCode", 16, 0x2963e1d2);
	Expect_Engine_CRC("Command & Conquer Generals", 26, static_cast<int32_t>(0xdfc8ead3));
	Expect_Engine_CRC("\xff\xfe\xfd\xfc\xfb\xfa\xf9\xf8\xf7", 9, static_cast<int32_t>(0xe5ebf2ec));
}

TEST(CRC, MemoryMatchesStandardCrc32)
{
	EXPECT_EQ(CRC::String("Command & Conquer Generals"), 0x1cd1e99bu);
}
