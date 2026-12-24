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

#include "PreRTS.h"

#include "GameClient/CursorFile.h"

#include <algorithm>
#include <cstdlib>

namespace
{

const UnsignedInt MAX_CURSOR_SIZE = 256;
const UnsignedInt DEFAULT_CURSOR_SIZE = 32;

// A part of the file. All numbers in it are little endian. Reading past the end gives 0, and has() tells in advance.
class Bytes
{
public:
	Bytes(const UnsignedByte* data, size_t size) : m_data(data), m_size(size) {}

	size_t size() const { return m_size; }
	Bool has(size_t offset, size_t size) const { return offset <= m_size && size <= m_size - offset; }

	UnsignedInt u8(size_t offset) const { return offset < m_size ? m_data[offset] : 0; }
	UnsignedInt u16(size_t offset) const { return u8(offset) | u8(offset + 1) << 8; }
	UnsignedInt u32(size_t offset) const { return u16(offset) | u16(offset + 2) << 16; }

	Bool isTag(size_t offset, const char* tag) const { return has(offset, 4) && memcmp(m_data + offset, tag, 4) == 0; }

	/// Ends at the end of the file when the size is too large.
	Bytes part(size_t offset, size_t size) const
	{
		offset = std::min(offset, m_size);
		return Bytes(m_data + offset, std::min(size, m_size - offset));
	}

private:
	const UnsignedByte* m_data;
	size_t m_size;
};

// The bits of a row start at the highest bit of the first byte.
UnsignedInt getBits(const Bytes& row, UnsignedInt x, UnsignedInt bitsPerPixel)
{
	const UnsignedInt bit = x * bitsPerPixel;
	return row.u8(bit / 8) >> (8 - bitsPerPixel - bit % 8) & ((1 << bitsPerPixel) - 1);
}

// A bitmap without a file header. The colors come first, and then a mask with one bit for each pixel, where 1 shows the
// screen behind the cursor. Both have their lowest row first.
Bool readBitmap(const Bytes& bitmap, CursorImage& image)
{
	const UnsignedInt headerSize = bitmap.u32(0);
	const UnsignedInt width = bitmap.u32(4);
	const UnsignedInt doubleHeight = bitmap.u32(8);
	const UnsignedInt bitsPerPixel = bitmap.u16(14);
	const UnsignedInt compression = bitmap.u32(16);
	const UnsignedInt height = doubleHeight / 2;
	UnsignedInt colorCount = bitmap.u32(32);

	if (!bitmap.has(0, 40) || headerSize < 40 || compression != 0)
		return FALSE;
	if (width == 0 || width > MAX_CURSOR_SIZE || height == 0 || height > MAX_CURSOR_SIZE)
		return FALSE;

	switch (bitsPerPixel)
	{
	case 1:
	case 4:
	case 8:
		if (colorCount == 0 || colorCount > 1u << bitsPerPixel)
			colorCount = 1 << bitsPerPixel;
		break;
	case 16:
	case 24:
	case 32:
		if (colorCount > 256)
			return FALSE;
		break;
	default:
		return FALSE;
	}

	const size_t colorStride = (width * bitsPerPixel + 31) / 32 * 4;
	const size_t maskStride = (width + 31) / 32 * 4;
	if (!bitmap.has(headerSize, colorCount * 4 + (colorStride + maskStride) * height))
		return FALSE;

	const Bytes palette = bitmap.part(headerSize, colorCount * 4);
	const Bytes colors = bitmap.part(headerSize + palette.size(), colorStride * height);
	const Bytes mask = bitmap.part(headerSize + palette.size() + colors.size(), maskStride * height);

	image.width = width;
	image.height = height;
	image.pixels.resize(width * height);
	Bool hasAlpha = FALSE;

	for (UnsignedInt y = 0; y < height; ++y)
	{
		const Bytes row = colors.part((height - 1 - y) * colorStride, colorStride);
		for (UnsignedInt x = 0; x < width; ++x)
		{
			UnsignedInt color;
			switch (bitsPerPixel)
			{
			case 16:
			{
				const UnsignedInt value = row.u16(x * 2);
				const UnsignedInt red = value >> 10 & 31;
				const UnsignedInt green = value >> 5 & 31;
				const UnsignedInt blue = value & 31;
				color = (red << 3 | red >> 2) << 16 | (green << 3 | green >> 2) << 8 | (blue << 3 | blue >> 2);
				break;
			}
			case 24:
				color = row.u8(x * 3) | row.u16(x * 3 + 1) << 8;
				break;
			case 32:
				color = row.u32(x * 4);
				hasAlpha = hasAlpha || color >> 24 != 0;
				break;
			default:
				color = palette.u32(getBits(row, x, bitsPerPixel) * 4) & 0x00FFFFFF;
				break;
			}
			image.pixels[y * width + x] = color;
		}
	}

	// Only images with 32 bits can have alpha, and then the mask does not count.
	if (hasAlpha)
		return TRUE;

	for (UnsignedInt y = 0; y < height; ++y)
	{
		const Bytes row = mask.part((height - 1 - y) * maskStride, maskStride);
		for (UnsignedInt x = 0; x < width; ++x)
		{
			UnsignedInt& pixel = image.pixels[y * width + x];
			const UnsignedInt color = pixel & 0x00FFFFFF;
			if (getBits(row, x, 1) == 0)
				pixel = color | 0xFF000000;
			else
				// Windows inverts the screen where a masked pixel has a color. Other systems cannot, so it becomes black.
				pixel = color != 0 ? 0xFF000000 : 0;
		}
	}
	return TRUE;
}

// A file can have the same image in several sizes.
Bool readCursor(const Bytes& file, CursorImage& image)
{
	const size_t HEADER_SIZE = 6;
	const size_t ENTRY_SIZE = 16;
	const UnsignedInt TYPE_CURSOR = 2;

	const UnsignedInt count = file.u16(4);
	if (file.u16(0) != 0 || file.u16(2) != TYPE_CURSOR || count == 0 || !file.has(HEADER_SIZE, count * ENTRY_SIZE))
		return FALSE;

	size_t best = HEADER_SIZE;
	Int bestDifference = INT_MAX;
	for (UnsignedInt i = 0; i < count; ++i)
	{
		const size_t entry = HEADER_SIZE + i * ENTRY_SIZE;
		const Int width = file.u8(entry) != 0 ? file.u8(entry) : 256;
		const Int difference = std::abs(width - Int(DEFAULT_CURSOR_SIZE));
		if (difference < bestDifference)
		{
			best = entry;
			bestDifference = difference;
		}
	}

	if (!readBitmap(file.part(file.u32(best + 12), file.u32(best + 8)), image))
		return FALSE;

	image.hotSpot.x = std::min<Int>(file.u16(best + 4), image.width - 1);
	image.hotSpot.y = std::min<Int>(file.u16(best + 6), image.height - 1);
	return TRUE;
}

// Durations in the file are in 1/60 seconds.
UnsignedInt toMilliseconds(UnsignedInt jiffies)
{
	const UnsignedInt MAX_JIFFIES = 60 * 60;
	return std::max(1u, std::min(jiffies, MAX_JIFFIES)) * 1000 / 60;
}

// Finds the parts of an animation in the chunks of the file. Each has a name, a size, and data with an even length.
class AnimationReader
{
public:
	AnimationReader() : m_header(nullptr, 0), m_rates(nullptr, 0), m_sequence(nullptr, 0) {}

	Bool read(const Bytes& chunks, CursorAnimation& animation)
	{
		if (!readChunks(chunks, FALSE, animation))
			return FALSE;

		const UnsignedInt FLAG_CURSORS = 1;
		const UnsignedInt FLAG_SEQUENCE = 2;
		const UnsignedInt flags = m_header.u32(32);
		if (!m_header.has(0, 36) || (flags & FLAG_CURSORS) == 0 || animation.images.empty())
			return FALSE;

		const Bool hasSequence = (flags & FLAG_SEQUENCE) != 0 && m_sequence.size() >= 4;
		const size_t stepCount = hasSequence ? m_sequence.size() / 4 : animation.images.size();
		for (size_t i = 0; i < stepCount; ++i)
		{
			CursorStep step;
			step.image = hasSequence ? m_sequence.u32(i * 4) : i;
			step.milliseconds = toMilliseconds(m_rates.has(i * 4, 4) ? m_rates.u32(i * 4) : m_header.u32(28));
			if (step.image >= animation.images.size())
				return FALSE;
			animation.steps.push_back(step);
		}
		return TRUE;
	}

private:
	Bool readChunks(const Bytes& chunks, Bool isFrameList, CursorAnimation& animation)
	{
		size_t offset = 0;
		while (chunks.has(offset, 8))
		{
			const size_t size = chunks.u32(offset + 4);
			const Bytes chunk = chunks.part(offset + 8, size);
			if (isFrameList)
			{
				if (chunks.isTag(offset, "icon"))
				{
					animation.images.emplace_back();
					if (!readCursor(chunk, animation.images.back()))
						return FALSE;
				}
			}
			else if (chunks.isTag(offset, "anih"))
				m_header = chunk;
			else if (chunks.isTag(offset, "rate"))
				m_rates = chunk;
			else if (chunks.isTag(offset, "seq "))
				m_sequence = chunk;
			else if (chunks.isTag(offset, "LIST") && chunk.isTag(0, "fram"))
			{
				if (!readChunks(chunk.part(4, chunk.size()), TRUE, animation))
					return FALSE;
			}

			if (!chunks.has(offset + 8, size))
				break;
			offset += 8 + size + (size & 1);
		}
		return TRUE;
	}

	Bytes m_header;
	Bytes m_rates;
	Bytes m_sequence;
};

} // namespace

Bool readCursorFile(const void* data, size_t size, CursorAnimation& animation)
{
	animation = CursorAnimation();
	const Bytes file(static_cast<const UnsignedByte*>(data), size);

	Bool isValid;
	if (file.isTag(0, "RIFF") && file.isTag(8, "ACON"))
	{
		isValid = AnimationReader().read(file.part(12, size), animation);
	}
	else
	{
		animation.images.resize(1);
		isValid = readCursor(file, animation.images[0]);
		const CursorStep step = {0, 1000};
		animation.steps.push_back(step);
	}

	if (!isValid)
		animation = CursorAnimation();
	return isValid;
}
