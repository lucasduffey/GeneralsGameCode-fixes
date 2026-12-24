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

#include <string>
#include <vector>

#include "../../../GameEngine/Common/FileSystemTestFixture.h"
#include "ToneFiles.h"

#include "Common/GameMemory.h"
#include "StdDevice/Common/AudioFileReader.h"
#include "StdDevice/Common/StdAudioManagerDummy.h"

#include <Utility/endian_compat.h>

namespace
{
void append16(std::string& data, unsigned value)
{
	data += static_cast<char>(value & 0xff);
	data += static_cast<char>(value >> 8 & 0xff);
}

void append32(std::string& data, unsigned value)
{
	append16(data, value & 0xffff);
	append16(data, value >> 16);
}

// Returns a WAV file with 16 bit samples.
std::string makeWav(unsigned channelCount, unsigned sampleRate, const std::vector<short>& samples)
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

template <size_t Size>
std::string toString(const unsigned char (&data)[Size])
{
	return std::string(reinterpret_cast<const char *>(data), Size);
}
}

class AudioFileReaderTest : public FileSystemTestFixture
{
protected:
	// Reads the whole file in small steps, like playback does.
	static std::vector<Short> readAll(AudioFileReader& reader)
	{
		std::vector<Short> all;
		std::vector<Short> part(100 * reader.getChannelCount());
		while (const UnsignedInt count = reader.read(part.data(), 100))
			all.insert(all.end(), part.begin(), part.begin() + count * reader.getChannelCount());
		return all;
	}

	// A 1000 Hz tone goes from negative to positive once in 22.05 samples. The tone of FFmpeg has a peak of 4096.
	// Looks at 40 periods from the first sample on.
	static void expectTone(const std::vector<Short>& samples, size_t first)
	{
		ASSERT_GE(samples.size(), first + 882);
		int rises = 0;
		int peak = 0;
		for (size_t i = first + 1; i < first + 882; ++i)
		{
			rises += samples[i - 1] < 0 && samples[i] >= 0;
			peak = std::max<int>(peak, samples[i]);
		}
		EXPECT_NEAR(40, rises, 1);
		EXPECT_NEAR(4096, peak, 250);
	}
};

TEST_F(AudioFileReaderTest, ReadsStereoWav)
{
	const std::vector<short> samples = { 1, -1, 200, -200, 32767, -32768, 0, 5 };
	writeLooseFile("Data/Audio/Sounds/test.wav", makeWav(2, 44100, samples));

	AudioFileReader reader;
	ASSERT_TRUE(reader.open("Data\\Audio\\Sounds\\test.wav"));
	EXPECT_TRUE(reader.isOpen());
	EXPECT_EQ(2u, reader.getChannelCount());
	EXPECT_EQ(44100u, reader.getSampleRate());
	EXPECT_EQ(4u, reader.getFrameCount());
	EXPECT_EQ(samples, readAll(reader));

	ASSERT_TRUE(reader.rewind());
	EXPECT_EQ(samples, readAll(reader));
}

TEST_F(AudioFileReaderTest, RoundsLengthDown)
{
	// One frame less than two seconds, one frame less than a second and exactly a second.
	writeLooseFile("a.wav", makeWav(1, 8000, std::vector<short>(8000 * 2 - 1)));
	writeLooseFile("b.wav", makeWav(2, 22050, std::vector<short>(2 * 22049)));
	writeLooseFile("c.wav", makeWav(2, 22050, std::vector<short>(2 * 22050)));

	AudioFileReader reader;
	ASSERT_TRUE(reader.open("a.wav"));
	EXPECT_EQ(1999u, reader.getLengthMS());
	ASSERT_TRUE(reader.open("b.wav"));
	EXPECT_EQ(999u, reader.getLengthMS());
	ASSERT_TRUE(reader.open("c.wav"));
	EXPECT_EQ(1000u, reader.getLengthMS());
}

TEST_F(AudioFileReaderTest, ReadsImaAdpcmWav)
{
	writeLooseFile("tone.wav", toString(ToneImaAdpcmWav));

	AudioFileReader reader;
	ASSERT_TRUE(reader.open("tone.wav"));
	EXPECT_EQ(1u, reader.getChannelCount());
	EXPECT_EQ(22050u, reader.getSampleRate());
	// The length counts whole blocks. This file has 5 with 505 samples each, and the end of the last one is silent.
	EXPECT_EQ(2525u, reader.getFrameCount());
	EXPECT_EQ(114u, reader.getLengthMS());
	const std::vector<Short> samples = readAll(reader);
	EXPECT_EQ(2525u, samples.size());
	expectTone(samples, 700);
}

TEST_F(AudioFileReaderTest, ReadsMsAdpcmWav)
{
	writeLooseFile("tone.wav", toString(ToneMsAdpcmWav));

	AudioFileReader reader;
	ASSERT_TRUE(reader.open("tone.wav"));
	EXPECT_EQ(2205u, reader.getFrameCount());
	EXPECT_EQ(100u, reader.getLengthMS());
	const std::vector<Short> samples = readAll(reader);
	EXPECT_EQ(2205u, samples.size());
	expectTone(samples, 700);
}

TEST_F(AudioFileReaderTest, ReadsMp3)
{
	writeLooseFile("tone.mp3", toString(ToneMp3));

	AudioFileReader reader;
	ASSERT_TRUE(reader.open("tone.mp3"));
	EXPECT_EQ(1u, reader.getChannelCount());
	EXPECT_EQ(22050u, reader.getSampleRate());

	// The length does not move the read position.
	const UnsignedInt64 frameCount = reader.getFrameCount();
	EXPECT_EQ(0u, frameCount % 576); // An MP3 at this sample rate has blocks of 576.
	const std::vector<Short> samples = readAll(reader);
	EXPECT_EQ(frameCount, samples.size());
	EXPECT_GE(samples.size(), 2205u);
	// The encoder puts 1105 samples of silence before the tone.
	expectTone(samples, 1105 + 700);
}

// Music files often have a tag of 128 bytes at the end. It is not sound, whatever its bytes look like.
TEST_F(AudioFileReaderTest, IgnoresTagAtEndOfMp3)
{
	const std::string tone = toString(ToneMp3);
	const std::string tag = "TAG" + tone.substr(0, 125);
	writeLooseFile("tone.mp3", tone);
	writeLooseFile("tagged.mp3", tone + tag);

	AudioFileReader reader;
	ASSERT_TRUE(reader.open("tone.mp3"));
	const UnsignedInt64 frameCount = reader.getFrameCount();
	ASSERT_TRUE(reader.open("tagged.mp3"));
	EXPECT_EQ(frameCount, reader.getFrameCount());
}

TEST_F(AudioFileReaderTest, RejectsWhatIsNotSound)
{
	writeLooseFile("empty.wav", "");
	writeLooseFile("text.wav", std::string(5000, 'x'));
	writeLooseFile("header.wav", makeWav(1, 22050, { 1, 2, 3 }).substr(0, 30));

	AudioFileReader reader;
	EXPECT_FALSE(reader.open(""));
	EXPECT_FALSE(reader.open("missing.wav"));
	EXPECT_FALSE(reader.open("empty.wav"));
	EXPECT_FALSE(reader.open("text.wav"));
	EXPECT_FALSE(reader.open("header.wav"));
	EXPECT_FALSE(reader.isOpen());
	EXPECT_EQ(0u, reader.getFrameCount());
	EXPECT_EQ(0u, reader.getLengthMS());
	Short sample = 0;
	EXPECT_EQ(0u, reader.read(&sample, 1));
	EXPECT_FALSE(reader.rewind());
}

TEST_F(AudioFileReaderTest, ReadsFileInArchive)
{
	const std::string tone = toString(ToneMp3);
	const std::string name = "Data\\Audio\\Tracks\\tone.mp3";
	const unsigned headerSize = static_cast<unsigned>(16 + 8 + name.size() + 1);

	// The numbers of a BIG file are big endian, except the size of the archive.
	std::string big = "BIGF";
	append32(big, headerSize + static_cast<unsigned>(tone.size()));
	for (const unsigned value : { 1u, headerSize, headerSize, static_cast<unsigned>(tone.size()) })
		append32(big, htobe32(value));
	big += name + '\0' + tone;
	writeLooseFile("Audio.big", big);
	ASSERT_TRUE(TheArchiveFileSystem->loadArchiveFilesFromDirectory("", "*.big"));

	writeLooseFile("tone.mp3", tone);
	AudioFileReader loose;
	ASSERT_TRUE(loose.open("tone.mp3"));

	AudioFileReader reader;
	ASSERT_TRUE(reader.open(name.c_str()));
	EXPECT_EQ(loose.getLengthMS(), reader.getLengthMS());
	EXPECT_EQ(readAll(loose), readAll(reader));
}

// Scripts ask the audio manager how long a sound lasts.
TEST_F(AudioFileReaderTest, AudioManagerWithoutSoundKnowsLength)
{
	writeLooseFile("Data/Audio/Speech/test.wav", makeWav(1, 22050, std::vector<short>(33075)));

	TheAudio = NEW StdAudioManagerDummy;
	EXPECT_EQ(1500.0f, TheAudio->getFileLengthMS("Data\\Audio\\Speech\\test.wav"));
	EXPECT_EQ(0.0f, TheAudio->getFileLengthMS("Data\\Audio\\Speech\\missing.wav"));
	EXPECT_EQ(0.0f, TheAudio->getFileLengthMS(""));
	delete TheAudio;
	EXPECT_EQ(nullptr, TheAudio);
}

// Damaged files must not crash or hang. Mods and downloaded maps can bring them.
TEST_F(AudioFileReaderTest, SurvivesDamagedFiles)
{
	const std::string files[] = {
		toString(ToneImaAdpcmWav), toString(ToneMsAdpcmWav), toString(ToneMp3), makeWav(2, 22050, std::vector<short>(200))
	};

	std::mt19937 random(1);
	for (int i = 0; i < 2000; ++i)
	{
		std::string data = files[i % 4];
		for (int change = 0; change < 3; ++change)
			data[random() % (change == 0 ? 60 : data.size())] = static_cast<char>(random());
		if (i % 3 == 0)
			data.resize(random() % data.size());
		writeLooseFile("damaged.wav", data);

		AudioFileReader reader;
		if (!reader.open("damaged.wav"))
			continue;

		reader.getLengthMS();
		std::vector<Short> part(100 * reader.getChannelCount());
		for (int step = 0; step < 100 && reader.read(part.data(), 100) != 0; ++step)
		{
		}
	}
}
