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

#include "WW3D2/fontfinder.h"
#include "WW3D2/glyphrasterizer.h"

#include <algorithm>
#include <cstdio>
#include <vector>

// These tests use the fonts of the system, so they only expect what is true for every font with Latin characters.
class GlyphRasterizerTest : public ::testing::Test
{
protected:
	void create(int emHeight, int averageWidth = 0, bool isBold = false)
	{
		ASSERT_TRUE(m_rasterizer.Create_Font("Arial", emHeight, averageWidth, isBold, m_metrics));
		m_bitmapWidth = m_metrics.MaxCharWidth + 1;
		ASSERT_TRUE(m_rasterizer.Create_Bitmap(m_bitmapWidth, m_metrics.Height));
	}

	std::vector<uint8> draw(unichar ch, int x = 0)
	{
		m_rasterizer.Draw_Char(ch, x, m_charWidth, m_charHeight);
		std::vector<uint8> pixels(m_bitmapWidth * m_metrics.Height);
		for (int row = 0; row < m_metrics.Height; ++row)
			m_rasterizer.Copy_Row(row, m_bitmapWidth, &pixels[row * m_bitmapWidth]);
		return pixels;
	}

	static int sum(const std::vector<uint8> &pixels)
	{
		int result = 0;
		for (uint8 pixel : pixels)
			result += pixel;
		return result;
	}

	GlyphRasterizerClass m_rasterizer;
	GlyphFontMetrics m_metrics = {};
	int m_bitmapWidth = 0;
	int m_charWidth = 0;
	int m_charHeight = 0;
};

TEST_F(GlyphRasterizerTest, findsReadableFile)
{
	for (const char *name : {"Arial", "Arial Unicode MS", "No Such Font 12345", ""})
	{
		FontFile file;
		ASSERT_TRUE(Find_Font_File(name, false, file)) << name;
		FILE *stream = fopen(file.path.c_str(), "rb");
		EXPECT_NE(stream, nullptr) << file.path;
		if (stream != nullptr)
			fclose(stream);
	}
}

TEST_F(GlyphRasterizerTest, reportsSizes)
{
	create(24);
	EXPECT_GE(m_metrics.Height, 24);
	EXPECT_LE(m_metrics.Height, 48);
	EXPECT_GT(m_metrics.Ascent, m_metrics.Height / 2);
	EXPECT_LT(m_metrics.Ascent, m_metrics.Height);
	draw('M');
	EXPECT_GT(m_charWidth, 0);
	EXPECT_LE(m_charWidth, m_metrics.MaxCharWidth);
	EXPECT_EQ(m_charHeight, m_metrics.Height);
}

TEST_F(GlyphRasterizerTest, drawsCharacterOnBaseline)
{
	create(24);
	const std::vector<uint8> pixels = draw('H');
	EXPECT_GT(*std::max_element(pixels.begin(), pixels.end()), 200);
	const auto rowSum = [&](int row) { return sum({pixels.begin() + row * m_bitmapWidth, pixels.begin() + (row + 1) * m_bitmapWidth}); };
	EXPECT_GT(rowSum(m_metrics.Ascent - 1), 0);
	EXPECT_EQ(rowSum(m_metrics.Ascent), 0);
	EXPECT_EQ(rowSum(0), 0);
}

TEST_F(GlyphRasterizerTest, clearsBitmapForEachCharacter)
{
	create(24);
	draw('H');
	EXPECT_EQ(sum(draw(' ')), 0);
	EXPECT_GT(m_charWidth, 0);
}

TEST_F(GlyphRasterizerTest, movesCharacter)
{
	create(24);
	const std::vector<uint8> pixels = draw('i');
	std::vector<uint8> moved = draw('i', 1);
	moved.erase(moved.begin());
	EXPECT_TRUE(std::equal(moved.begin(), moved.end(), pixels.begin()));
}

TEST_F(GlyphRasterizerTest, clipsCharacterToBitmap)
{
	create(24);
	m_bitmapWidth = 5;
	m_metrics.Height = 7;
	ASSERT_TRUE(m_rasterizer.Create_Bitmap(5, 7));
	draw('W', -3);
	draw('W', 3);
	draw('W', 100);
	EXPECT_EQ(sum(draw('W', -100)), 0);
}

TEST_F(GlyphRasterizerTest, drawsBoldThicker)
{
	create(24);
	const int normal = sum(draw('I'));
	create(24, 0, true);
	EXPECT_GT(sum(draw('I')), normal);
}

TEST_F(GlyphRasterizerTest, usesAverageWidth)
{
	create(24, 5);
	draw('M');
	const int narrow = m_charWidth;
	create(24, 20);
	draw('M');
	EXPECT_GT(m_charWidth, 2 * narrow);
	EXPECT_EQ(m_charHeight, m_metrics.Height);
}

TEST_F(GlyphRasterizerTest, drawsNothingWithoutFont)
{
	ASSERT_TRUE(m_rasterizer.Create_Bitmap(4, 4));
	m_rasterizer.Draw_Char('A', 0, m_charWidth, m_charHeight);
	EXPECT_EQ(m_charWidth, 0);
	EXPECT_EQ(m_charHeight, 0);
}
