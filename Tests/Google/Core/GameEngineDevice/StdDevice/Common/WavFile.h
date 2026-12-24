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

inline void append16(std::string& data, unsigned value)
{
	data += static_cast<char>(value & 0xff);
	data += static_cast<char>(value >> 8 & 0xff);
}

inline void append32(std::string& data, unsigned value)
{
	append16(data, value & 0xffff);
	append16(data, value >> 16);
}

// Returns a WAV file with 16 bit samples.
inline std::string makeWav(unsigned channelCount, unsigned sampleRate, const std::vector<short>& samples)
{
	const unsigned dataSize = static_cast<unsigned>(samples.size() * 2);

	std::string wav = "RIFF";
	append32(wav, 36 + dataSize);
	wav += "WAVEfmt ";
	append32(wav, 16);
	append16(wav, 1);
	append16(wav, channelCount);
	append32(wav, sampleRate);
	append32(wav, sampleRate * channelCount * 2);
	append16(wav, channelCount * 2);
	append16(wav, 16);
	wav += "data";
	append32(wav, dataSize);
	for (short sample : samples)
		append16(wav, static_cast<unsigned short>(sample));
	return wav;
}
