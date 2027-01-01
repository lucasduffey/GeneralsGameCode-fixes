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
#include <stddef.h>

#include "WWLib/TARGA.h"

// The Targa 2.0 specification sets these sizes. The structures are read from and written to files as they are.
TEST(Targa, StructuresHaveFileLayout)
{
	EXPECT_EQ(sizeof(TGAHeader), 18u);
	EXPECT_EQ(sizeof(TGA2Footer), 26u);
	EXPECT_EQ(offsetof(TGA2Footer, Signature), 8u);
	EXPECT_EQ(sizeof(TGA2Extension), 495u);
	EXPECT_EQ(offsetof(TGA2Extension, Attributes), 494u);
}
