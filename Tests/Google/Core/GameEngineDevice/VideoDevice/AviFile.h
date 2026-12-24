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

#pragma once

#include <string>
#include <vector>

// The content of a movie file without compression, 24 bit colors and optional 16 bit sound.
// Each frame has a single color, given as 0xRRGGBB. The samples of the sound are spread evenly over the frames.
inline std::string makeAvi(int width, int height, int framesPerSecond, const std::vector<unsigned>& colors,
	int channelCount = 0, int sampleRate = 0, const std::vector<short>& samples = std::vector<short>(),
	int claimedFrameCount = -1)
{
	struct Writer
	{
		std::string data;

		Writer& number(unsigned value, int size)
		{
			for (int i = 0; i < size; ++i)
				data += static_cast<char>(value >> (8 * i));
			return *this;
		}
		Writer& u16(unsigned value) { return number(value, 2); }
		Writer& u32(unsigned value) { return number(value, 4); }
		Writer& chunk(const char *id, const std::string& content)
		{
			data.append(id, 4);
			u32(static_cast<unsigned>(content.size()));
			data += content;
			if (content.size() % 2 != 0)
				data += '\0';
			return *this;
		}
		Writer& list(const char *type, const std::string& content) { return chunk("LIST", type + content); }
	};

	const bool hasSound = channelCount != 0;
	const unsigned frameCount = static_cast<unsigned>(colors.size());
	const unsigned claimedCount = claimedFrameCount >= 0 ? claimedFrameCount : frameCount;
	const unsigned lineSize = (width * 3 + 3) / 4 * 4;
	const unsigned sampleFrameCount = hasSound ? static_cast<unsigned>(samples.size()) / channelCount : 0;

	Writer mainHeader;
	mainHeader.u32(1000000 / framesPerSecond).u32(0).u32(0).u32(0x10).u32(claimedCount).u32(0).u32(hasSound ? 2 : 1).u32(0)
		.u32(width).u32(height).u32(0).u32(0).u32(0).u32(0);

	Writer videoHeader;
	videoHeader.data = "vids";
	videoHeader.u32(0).u32(0).u32(0).u32(0).u32(1).u32(framesPerSecond).u32(0).u32(claimedCount).u32(lineSize * height)
		.u32(0xFFFFFFFF).u32(0).u16(0).u16(0).u16(width).u16(height);
	Writer videoFormat;
	videoFormat.u32(40).u32(width).u32(height).u16(1).u16(24).u32(0).u32(lineSize * height).u32(0).u32(0).u32(0).u32(0);

	Writer headers;
	headers.chunk("avih", mainHeader.data);
	headers.list("strl", Writer().chunk("strh", videoHeader.data).chunk("strf", videoFormat.data).data);
	if (hasSound)
	{
		const unsigned frameSize = channelCount * 2;
		Writer soundHeader;
		soundHeader.data = "auds";
		soundHeader.u32(0).u32(0).u32(0).u32(0).u32(1).u32(sampleRate).u32(0).u32(sampleFrameCount).u32(0)
			.u32(0xFFFFFFFF).u32(frameSize).u16(0).u16(0).u16(0).u16(0);
		Writer soundFormat;
		soundFormat.u16(1).u16(channelCount).u32(sampleRate).u32(sampleRate * frameSize).u16(frameSize).u16(16);
		headers.list("strl", Writer().chunk("strh", soundHeader.data).chunk("strf", soundFormat.data).data);
	}

	Writer movie;
	Writer index;
	const auto addPart = [&](const char *id, const std::string& content)
	{
		index.data.append(id, 4);
		index.u32(0x10).u32(static_cast<unsigned>(movie.data.size()) + 4).u32(static_cast<unsigned>(content.size()));
		movie.chunk(id, content);
	};
	for (unsigned i = 0; i < frameCount; ++i)
	{
		if (hasSound)
		{
			Writer part;
			for (unsigned j = sampleFrameCount * i / frameCount * channelCount; j < sampleFrameCount * (i + 1) / frameCount * channelCount; ++j)
				part.u16(static_cast<unsigned short>(samples[j]));
			addPart("01wb", part.data);
		}

		Writer line;
		for (int x = 0; x < width; ++x)
			line.number(colors[i], 3);
		line.data.resize(lineSize);
		std::string picture;
		for (int y = 0; y < height; ++y)
			picture += line.data;
		addPart("00db", picture);
	}

	Writer content;
	content.list("hdrl", headers.data).list("movi", movie.data).chunk("idx1", index.data);
	return Writer().chunk("RIFF", "AVI " + content.data).data;
}
