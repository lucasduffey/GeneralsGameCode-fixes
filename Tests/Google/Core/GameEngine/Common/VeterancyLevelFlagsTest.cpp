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

#include "Common/GameCommon.h"

// These values decide which units a death module applies to, so they must be the same on every system.
TEST(VeterancyLevelFlagsTest, EveryLevelHasItsOwnBit)
{
	EXPECT_EQ(0x80000000u, setVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_NONE, LEVEL_REGULAR));
	EXPECT_EQ(0x00000001u, setVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_NONE, LEVEL_VETERAN));
	EXPECT_EQ(0x00000002u, setVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_NONE, LEVEL_ELITE));
	EXPECT_EQ(0x00000004u, setVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_NONE, LEVEL_HEROIC));
}

TEST(VeterancyLevelFlagsTest, AllAndNone)
{
	for (Int i = LEVEL_FIRST; i <= LEVEL_LAST; ++i)
	{
		EXPECT_TRUE(getVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_ALL, (VeterancyLevel)i)) << i;
		EXPECT_FALSE(getVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_NONE, (VeterancyLevel)i)) << i;
	}
}

TEST(VeterancyLevelFlagsTest, ClearRemovesOnlyThatLevel)
{
	for (Int i = LEVEL_FIRST; i <= LEVEL_LAST; ++i)
	{
		const VeterancyLevelFlags flags = clearVeterancyLevelFlag(VETERANCY_LEVEL_FLAGS_ALL, (VeterancyLevel)i);
		for (Int j = LEVEL_FIRST; j <= LEVEL_LAST; ++j)
		{
			EXPECT_EQ(i != j, getVeterancyLevelFlag(flags, (VeterancyLevel)j) != FALSE) << i << " " << j;
		}
	}
}
