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

#include "Common/AsciiString.h"
#include "Lib/BaseType.h"

struct ma_decoder;

// Reads the samples of a WAV or MP3 file through the file system of the game, so the file can be in a BIG archive.
// The samples are 16 bit and interleaved. Compressed WAV files (ADPCM) are unpacked too.
//
// A reader belongs to one thread at a time.
class AudioFileReader
{
public:
	AudioFileReader();
	~AudioFileReader();

	// Returns FALSE if the file does not exist or is not a sound file that this class can read.
	Bool open(const AsciiString& filename);

	// Reads a file that is in memory already. The data must stay there until the reader is closed.
	Bool open(const void *data, UnsignedInt size);

	void close();
	Bool isOpen() const { return m_decoder != nullptr; }

	UnsignedInt getChannelCount() const { return m_channelCount; }
	UnsignedInt getSampleRate() const { return m_sampleRate; }

	// Returns the number of frames in the file. A frame has one sample for each channel.
	// This walks through a whole MP3 file, because the format does not store the number.
	UnsignedInt64 getFrameCount();

	// Returns the length in whole milliseconds, rounded down.
	UnsignedInt getLengthMS();

	// Reads up to frameCount frames and returns how many it read. Returns less only at the end of the file.
	UnsignedInt read(Short *samples, UnsignedInt frameCount);

	Bool rewind();

private:
	Bool finishOpening(ma_decoder *decoder, Bool success);

	AudioFileReader(const AudioFileReader&);
	AudioFileReader& operator=(const AudioFileReader&);

	ma_decoder *m_decoder;
	UnsignedInt m_channelCount;
	UnsignedInt m_sampleRate;
};
