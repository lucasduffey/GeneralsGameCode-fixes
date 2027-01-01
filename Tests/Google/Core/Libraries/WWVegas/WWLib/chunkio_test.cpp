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

#include "WWLib/bittype.h"
#include "WWLib/chunkio.h"

// W3D files consist of chunks that start with this header.
TEST(ChunkIO, HeadersHaveFileLayout)
{
	EXPECT_EQ(sizeof(uint32), 4u);
	EXPECT_EQ(sizeof(sint32), 4u);
	EXPECT_EQ(sizeof(ChunkHeader), 8u);
	EXPECT_EQ(sizeof(MicroChunkHeader), 2u);
}
