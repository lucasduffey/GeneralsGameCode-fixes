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
#include <vector>

#include "Compression.h"

// The game compresses map and save data chunks and transferred map previews with the preferred compression.
TEST(CompressionManager, PreferredCompressionRoundTrips)
{
	std::vector<unsigned char> source(4096);
	for (size_t i = 0; i < source.size(); ++i)
	{
		source[i] = static_cast<unsigned char>(i % 61);
	}
	const Int sourceSize = static_cast<Int>(source.size());

	const CompressionType type = CompressionManager::getPreferredCompression();
	std::vector<unsigned char> compressed(CompressionManager::getMaxCompressedSize(sourceSize, type));
	const Int compressedSize = CompressionManager::compressData(type, source.data(), sourceSize, compressed.data(), static_cast<Int>(compressed.size()));
	ASSERT_GT(compressedSize, 0);
	EXPECT_LT(compressedSize, sourceSize);
	EXPECT_TRUE(CompressionManager::isDataCompressed(compressed.data(), compressedSize));
	EXPECT_EQ(CompressionManager::getUncompressedSize(compressed.data(), compressedSize), sourceSize);

	std::vector<unsigned char> decompressed(source.size());
	EXPECT_EQ(CompressionManager::decompressData(compressed.data(), compressedSize, decompressed.data(), sourceSize), sourceSize);
	EXPECT_EQ(decompressed, source);
}

TEST(CompressionManager, EveryCompressionRoundTrips)
{
	std::vector<unsigned char> source(4096);
	for (size_t i = 0; i < source.size(); ++i)
	{
		source[i] = static_cast<unsigned char>(i % 61);
	}
	const Int sourceSize = static_cast<Int>(source.size());

	for (Int i = COMPRESSION_NONE + 1; i <= COMPRESSION_MAX; ++i)
	{
		const CompressionType type = static_cast<CompressionType>(i);
		SCOPED_TRACE(CompressionManager::getCompressionNameByType(type));
		std::vector<unsigned char> compressed(CompressionManager::getMaxCompressedSize(sourceSize, type));
		const Int compressedSize = CompressionManager::compressData(type, source.data(), sourceSize, compressed.data(), static_cast<Int>(compressed.size()));
		ASSERT_GT(compressedSize, 0);
		EXPECT_EQ(CompressionManager::getCompressionType(compressed.data(), compressedSize), type);

		std::vector<unsigned char> decompressed(source.size());
		EXPECT_EQ(CompressionManager::decompressData(compressed.data(), compressedSize, decompressed.data(), sourceSize), sourceSize);
		EXPECT_EQ(decompressed, source);
	}
}

// Map and save files are shared between platforms, so the header must have the same bytes everywhere.
TEST(CompressionManager, RefPackHeaderIsTheSameOnEveryPlatform)
{
	std::vector<unsigned char> source(4096);
	std::vector<unsigned char> compressed(CompressionManager::getMaxCompressedSize(4096, COMPRESSION_REFPACK));
	ASSERT_GT(CompressionManager::compressData(COMPRESSION_REFPACK, source.data(), 4096, compressed.data(), static_cast<Int>(compressed.size())), 13);

	const unsigned char expected[] = {'E', 'A', 'R', 0, 0x00, 0x10, 0x00, 0x00, 0x10, 0xFB, 0x00, 0x10, 0x00};
	EXPECT_EQ(std::vector<unsigned char>(compressed.begin(), compressed.begin() + sizeof(expected)), std::vector<unsigned char>(expected, expected + sizeof(expected)));
}
