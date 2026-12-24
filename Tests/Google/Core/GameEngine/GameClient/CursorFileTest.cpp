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

#include "GameClient/CursorFile.h"

#include <string>

namespace
{

std::string u16(unsigned value)
{
	return std::string(1, char(value)) + char(value >> 8);
}

std::string u32(unsigned value)
{
	return u16(value & 0xFFFF) + u16(value >> 16);
}

std::string chunk(const std::string& tag, const std::string& data)
{
	return tag + u32(data.size()) + data + std::string(data.size() % 2, '\0');
}

std::string bitmap(int width, int height, int bitsPerPixel, const std::string& data)
{
	return u32(40) + u32(width) + u32(height * 2) + u16(1) + u16(bitsPerPixel) + std::string(24, '\0') + data;
}

std::string cursor(const std::string& bitmap, int width = 32, int hotSpotX = 0, int hotSpotY = 0)
{
	return u16(0) + u16(2) + u16(1) + std::string(1, char(width)) + std::string(3, '\0') + u16(hotSpotX) + u16(hotSpotY)
		+ u32(bitmap.size()) + u32(22) + bitmap;
}

// One pixel with 32 bits and its mask.
std::string dot(unsigned color)
{
	return cursor(bitmap(1, 1, 32, u32(color) + u32(0)), 1);
}

std::string header(unsigned jiffies, unsigned flags)
{
	return chunk("anih", u32(36) + std::string(24, '\0') + u32(jiffies) + u32(flags));
}

std::string animated(const std::string& chunks)
{
	return chunk("RIFF", "ACON" + chunks);
}

std::string frames(const std::string& icons)
{
	return chunk("LIST", "fram" + icons);
}

// The data ends where the memory ends, so that the address sanitizer sees each access past the end.
Bool read(const std::string& file, CursorAnimation& animation)
{
	const std::vector<char> data(file.begin(), file.end());
	return readCursorFile(data.data(), data.size(), animation);
}

std::vector<UnsignedInt> pixelsOf(const std::string& file)
{
	CursorAnimation animation;
	return read(file, animation) ? animation.images[0].pixels : std::vector<UnsignedInt>();
}

typedef std::vector<UnsignedInt> Pixels;

} // namespace

TEST(CursorFileTest, readsRowsFromBottomToTop)
{
	const std::string file = cursor(bitmap(1, 2, 32, u32(0xFF0000FF) + u32(0x80FF0000) + u32(0) + u32(0)), 1);
	EXPECT_EQ(pixelsOf(file), Pixels({0x80FF0000, 0xFF0000FF}));
}

TEST(CursorFileTest, usesMaskWithoutAlpha)
{
	// The mask hides the second pixel. The third one would invert the screen.
	const std::string file = cursor(bitmap(3, 1, 32, u32(0x00102030) + u32(0) + u32(0x00FFFFFF) + u32(0x60)), 3);
	EXPECT_EQ(pixelsOf(file), Pixels({0xFF102030, 0, 0xFF000000}));
}

TEST(CursorFileTest, readsAllDepths)
{
	const std::string mask = u32(0);
	const std::string two = u32(0x00112233) + u32(0x00445566);
	const Pixels expected = {0xFF445566, 0xFF112233};
	EXPECT_EQ(pixelsOf(cursor(bitmap(2, 1, 1, two + u32(0x80) + mask))), expected);
	EXPECT_EQ(pixelsOf(cursor(bitmap(2, 1, 4, two + std::string(14 * 4, '\0') + u32(0x10) + mask))), expected);
	EXPECT_EQ(pixelsOf(cursor(bitmap(2, 1, 8, two + std::string(254 * 4, '\0') + u32(0x0001) + mask))), expected);
	EXPECT_EQ(pixelsOf(cursor(bitmap(2, 1, 16, u16(0x7C00) + u16(0x03FF) + mask))), Pixels({0xFFFF0000, 0xFF00FFFF}));
	EXPECT_EQ(pixelsOf(cursor(bitmap(2, 1, 24, std::string("\x66\x55\x44\x33\x22\x11\0\0", 8) + mask))), expected);
}

TEST(CursorFileTest, keepsHotSpotInside)
{
	CursorAnimation animation;
	const std::string image = bitmap(2, 2, 32, std::string(4 * 4 + 2 * 4, '\1'));
	ASSERT_TRUE(read(cursor(image, 2, 1, 0), animation));
	EXPECT_EQ(animation.images[0].hotSpot.x, 1);
	EXPECT_EQ(animation.images[0].hotSpot.y, 0);
	ASSERT_TRUE(read(cursor(image, 2, 65535, 2), animation));
	EXPECT_EQ(animation.images[0].hotSpot.x, 1);
	EXPECT_EQ(animation.images[0].hotSpot.y, 1);
}

TEST(CursorFileTest, readsAnimation)
{
	CursorAnimation animation;
	const std::string icons = chunk("icon", dot(0xFF000001)) + chunk("icon", dot(0xFF000002));
	ASSERT_TRUE(read(animated(header(6, 1) + chunk("LIST", "INFO") + frames(icons)), animation));
	ASSERT_EQ(animation.steps.size(), 2u);
	EXPECT_EQ(animation.images[animation.steps[1].image].pixels, Pixels({0xFF000002}));
	EXPECT_EQ(animation.steps[1].milliseconds, 100u);
}

TEST(CursorFileTest, readsSequenceAndRates)
{
	CursorAnimation animation;
	const std::string icons = chunk("icon", dot(0xFF000001)) + chunk("icon", dot(0xFF000002));
	const std::string rates = chunk("rate", u32(3) + u32(0));
	ASSERT_TRUE(read(animated(header(6, 3) + rates + chunk("seq ", u32(1) + u32(0) + u32(1)) + frames(icons)), animation));
	ASSERT_EQ(animation.steps.size(), 3u);
	EXPECT_EQ(animation.steps[0].image, 1u);
	EXPECT_EQ(animation.steps[1].image, 0u);
	EXPECT_EQ(animation.steps[0].milliseconds, 50u);
	EXPECT_EQ(animation.steps[1].milliseconds, 16u); // Never 0, which would stop the animation.
	EXPECT_EQ(animation.steps[2].milliseconds, 100u);
}

TEST(CursorFileTest, rejectsDamagedFiles)
{
	CursorAnimation animation;
	const std::string icon = chunk("icon", dot(0xFF000001));
	EXPECT_FALSE(read("", animation));
	EXPECT_FALSE(read(animated(frames(icon)), animation));
	EXPECT_FALSE(read(animated(header(6, 1)), animation));
	EXPECT_FALSE(read(animated(header(6, 0) + frames(icon)), animation));
	EXPECT_FALSE(read(animated(header(6, 3) + chunk("seq ", u32(1)) + frames(icon)), animation));
	EXPECT_FALSE(read(cursor(bitmap(0, 1, 32, u32(0))), animation));
	EXPECT_FALSE(read(cursor(bitmap(1, -1, 32, u32(0))), animation));
	EXPECT_FALSE(read(cursor(bitmap(257, 1, 1, std::string(1000, '\0'))), animation));
	EXPECT_FALSE(read(cursor(bitmap(1, 1, 7, std::string(1000, '\0'))), animation));
	EXPECT_FALSE(read(cursor("\x89PNG" + std::string(100, '\0')), animation));
	EXPECT_TRUE(animation.images.empty());
	EXPECT_TRUE(animation.steps.empty());
}

// Every shorter version of a file, and every version with one changed byte, is either read or rejected without a crash.
TEST(CursorFileTest, survivesEveryChange)
{
	const std::string image = cursor(bitmap(2, 2, 4, std::string(16 * 4 + 8 + 8, '\x21')), 2, 1, 1);
	const std::string file = animated(header(6, 3) + chunk("rate", u32(1) + u32(2)) + chunk("seq ", u32(0) + u32(1))
		+ frames(chunk("icon", image) + chunk("icon", image)));
	CursorAnimation animation;
	ASSERT_TRUE(read(file, animation));

	for (size_t i = 0; i < file.size(); ++i)
	{
		read(file.substr(0, i), animation);
		for (int value = 0; value < 256; ++value)
		{
			std::string changed = file;
			changed[i] = char(value);
			if (!read(changed, animation))
				continue;
			for (const CursorStep& step : animation.steps)
				ASSERT_LT(step.image, animation.images.size());
			for (const CursorImage& result : animation.images)
				ASSERT_EQ(result.pixels.size(), size_t(result.width * result.height));
		}
	}
}
