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

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

#include "../../GameEngine/Common/FileSystemTestFixture.h"
#include "AviFile.h"

#include "Common/AudioAffect.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioSettings.h"
#include "Common/GameMemory.h"
#include "Common/GameMusic.h"
#include "Common/GameSounds.h"
#include "Common/GlobalData.h"
#include "MiniaudioDevice/MiniaudioManager.h"
#include "VideoDevice/FFmpeg/FFmpegVideoPlayer.h"

namespace
{
const Int RATE = 8000;

class TestAudioManager : public MiniaudioManager
{
public:
	TestAudioManager() : MiniaudioManager(OUTPUT_NONE)
	{
		m_music = NEW MusicManager;
		m_sound = NEW SoundManager;
		setVolume(1.0f, static_cast<AudioAffect>(AudioAffect_All | AudioAffect_SystemSetting));
		setVolume(1.0f, AudioAffect_All);
	}
};

// Keeps the picture in memory of exactly its size, so a write beyond it is found.
class TestVideoBuffer : public VideoBuffer
{
public:
	explicit TestVideoBuffer(Type format = TYPE_X8R8G8B8) : VideoBuffer(format) {}

	virtual Bool allocate(UnsignedInt width, UnsignedInt height) override
	{
		m_width = m_textureWidth = width;
		m_height = m_textureHeight = height;
		m_pitch = width * (m_format == TYPE_X8R8G8B8 ? 4 : 2);
		m_data.assign(m_pitch * height, 0xEE);
		return TRUE;
	}
	virtual void free() override { m_data.clear(); }
	virtual void *lock() override { return m_data.data(); }
	virtual void unlock() override {}
	virtual Bool valid() override { return !m_data.empty(); }

	UnsignedInt getColor(UnsignedInt x, UnsignedInt y) const
	{
		const UnsignedByte *pixel = &m_data[y * m_pitch + x * 4];
		return pixel[0] | pixel[1] << 8 | pixel[2] << 16;
	}

	UnsignedInt get16BitColor(UnsignedInt x, UnsignedInt y) const
	{
		const UnsignedByte *pixel = &m_data[y * m_pitch + x * 2];
		return pixel[0] | pixel[1] << 8;
	}

private:
	std::vector<UnsignedByte> m_data;
};

const std::vector<unsigned> COLORS = { 0xFF0000, 0x00FF00, 0x0000FF, 0x204060, 0xFFFFFF, 0x102030 };
}

class FFmpegVideoPlayerTest : public FileSystemTestFixture
{
protected:
	virtual void SetUp() override
	{
		FileSystemTestFixture::SetUp();
		m_audioWasOn = TheGlobalData->m_audioOn;
		TheWritableGlobalData->m_audioOn = TRUE;

		m_audio = NEW TestAudioManager;
		TheAudio = m_audio;
		AudioSettings *settings = m_audio->friend_getAudioSettings();
		settings->m_outputRate = RATE;
		settings->m_outputChannels = 2;
		settings->m_sampleCount2D = 1;
		settings->m_sampleCount3D = 1;
		settings->m_streamCount = 1;
		m_audio->openDevice();

		m_player = NEW FFmpegVideoPlayer;
		Video video;
		video.m_internalName = "Clip";
		video.m_filename = "clip";
		m_player->addVideo(&video);
	}

	virtual void TearDown() override
	{
		m_player->closeAllStreams();
		delete m_player;
		delete TheAudio;
		TheAudio = nullptr;
		TheWritableGlobalData->m_audioOn = m_audioWasOn;
		FileSystemTestFixture::TearDown();
	}

	VideoStreamInterface *open(const std::string& content)
	{
		writeLooseFile("Data/Movies/clip.bik", content);
		return m_player->open("Clip");
	}

	static UnsignedInt getPicture(VideoStreamInterface *stream)
	{
		TestVideoBuffer buffer;
		buffer.allocate(stream->width(), stream->height());
		stream->frameDecompress();
		stream->frameRender(&buffer);
		const UnsignedInt color = buffer.getColor(0, 0);
		EXPECT_EQ(color, buffer.getColor(buffer.width() - 1, buffer.height() - 1));
		return color;
	}

	std::vector<float> mix(Int frameCount)
	{
		std::vector<float> samples(frameCount * 2);
		m_audio->mix(samples.data(), frameCount);
		return samples;
	}

	TestAudioManager *m_audio = nullptr;
	FFmpegVideoPlayer *m_player = nullptr;
	Bool m_audioWasOn = FALSE;
};

TEST_F(FFmpegVideoPlayerTest, ShowsAllFramesAndStartsAgain)
{
	VideoStreamInterface *stream = open(makeAvi(33, 17, 25, COLORS));
	ASSERT_NE(nullptr, stream);
	EXPECT_EQ(33, stream->width());
	EXPECT_EQ(17, stream->height());
	ASSERT_EQ(6, stream->frameCount());

	for (Int round = 0; round < 3; ++round)
	{
		for (Int i = 0; i < 6; ++i)
		{
			EXPECT_EQ(i, stream->frameIndex());
			EXPECT_EQ(COLORS[i], getPicture(stream)) << i;
			stream->frameNext();
		}
	}
	EXPECT_EQ(0, stream->frameIndex());
}

TEST_F(FFmpegVideoPlayerTest, WritesOtherSizesAndFormats)
{
	VideoStreamInterface *stream = open(makeAvi(33, 17, 25, COLORS));
	ASSERT_NE(nullptr, stream);

	TestVideoBuffer larger;
	larger.allocate(101, 63);
	stream->frameRender(&larger);
	EXPECT_EQ(0xFF0000u, larger.getColor(0, 0));
	EXPECT_EQ(0xFF0000u, larger.getColor(100, 62));

	TestVideoBuffer rgb565(VideoBuffer::TYPE_R5G6B5);
	rgb565.allocate(34, 17);
	stream->frameRender(&rgb565);
	EXPECT_EQ(0xF800u, rgb565.get16BitColor(33, 16));

	TestVideoBuffer rgb555(VideoBuffer::TYPE_X1R5G5B5);
	rgb555.allocate(34, 17);
	stream->frameRender(&rgb555);
	EXPECT_EQ(0x7C00u, rgb555.get16BitColor(33, 16) & 0x7FFF);

	stream->frameRender(nullptr);
}

TEST_F(FFmpegVideoPlayerTest, FramesAreReadyOnTime)
{
	const auto start = std::chrono::steady_clock::now();
	VideoStreamInterface *stream = open(makeAvi(16, 16, 20, COLORS));
	ASSERT_NE(nullptr, stream);
	EXPECT_TRUE(stream->isFrameReady());

	// Past the end, to see that the last frame has its time too.
	for (Int i = 1; i < 8; ++i)
	{
		stream->frameNext();
		while (!stream->isFrameReady())
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;
		EXPECT_GE(time.count(), i * 0.05);
	}
}

// Loops of the game wait for the last frame, so it must come.
TEST_F(FFmpegVideoPlayerTest, EndsWhenFileIsShorterThanItClaims)
{
	VideoStreamInterface *stream = open(makeAvi(16, 16, 25, COLORS, 0, 0, std::vector<short>(), 100));
	ASSERT_NE(nullptr, stream);
	EXPECT_EQ(100, stream->frameCount());

	Int steps = 0;
	while (stream->frameIndex() < stream->frameCount() - 1 && steps < 200)
	{
		stream->frameNext();
		++steps;
	}
	EXPECT_EQ(6, stream->frameCount());
	EXPECT_EQ(COLORS[5], getPicture(stream));
	stream->frameNext();
	EXPECT_EQ(0, stream->frameIndex());
	EXPECT_EQ(COLORS[0], getPicture(stream));
}

TEST_F(FFmpegVideoPlayerTest, GoesToFrame)
{
	VideoStreamInterface *stream = open(makeAvi(16, 16, 1, COLORS, 1, RATE, std::vector<short>(6 * RATE, 8192)));
	ASSERT_NE(nullptr, stream);

	for (const Int index : { 4, 1, 1, 5, 0 })
	{
		stream->frameGoto(index);
		EXPECT_EQ(index, stream->frameIndex());
		EXPECT_EQ(COLORS[index], getPicture(stream));
		EXPECT_TRUE(stream->isFrameReady());
	}

	// The game asks for one more than there is.
	stream->frameGoto(stream->frameCount());
	EXPECT_EQ(5, stream->frameIndex());
	EXPECT_TRUE(stream->isFrameReady());

	// Nobody wants to hear what has been skipped.
	const std::vector<float> samples = mix(4000);
	EXPECT_NEAR(0.0f, samples.back(), 0.001f);
}

TEST_F(FFmpegVideoPlayerTest, PlaysSound)
{
	// Left and right differ, and each frame has a level of its own.
	std::vector<short> sound;
	for (Int i = 0; i < 6 * 800; ++i)
	{
		sound.push_back(static_cast<short>((i / 800 + 1) * 1000));
		sound.push_back(static_cast<short>(-(i / 800 + 1) * 2000));
	}
	VideoStreamInterface *stream = open(makeAvi(16, 16, 10, COLORS, 2, RATE, sound));
	ASSERT_NE(nullptr, stream);

	const float volume = m_audio->getVolume(AudioAffect_Speech) * 0.8f;
	for (Int i = 0; i < 6; ++i)
	{
		const std::vector<float> samples = mix(800);
		EXPECT_NEAR((i + 1) * 1000 / 32768.0f * volume, samples[2 * 600], 0.001f) << i;
		EXPECT_NEAR((i + 1) * -2000 / 32768.0f * volume, samples[2 * 600 + 1], 0.001f) << i;
		if (i < 5)
			stream->frameNext();
	}

	// It is silent after the end, and starts again with the movie.
	mix(800);
	EXPECT_NEAR(0.0f, mix(800).back(), 0.001f);
	stream->frameNext();
	EXPECT_NEAR(1000 / 32768.0f * volume, mix(800)[2 * 600], 0.001f);

	m_player->setVolume(0.0f);
	mix(800);
	stream->frameNext();
	EXPECT_NEAR(0.0f, mix(800)[2 * 600], 0.001f);
}

TEST_F(FFmpegVideoPlayerTest, SurvivesDeviceThatClosesFirst)
{
	VideoStreamInterface *stream = open(makeAvi(16, 16, 10, COLORS, 1, RATE, std::vector<short>(4800, 1000)));
	ASSERT_NE(nullptr, stream);
	m_audio->closeDevice();
	stream->frameNext();
	m_player->setVolume(0.5f);
	EXPECT_EQ(COLORS[1], getPicture(stream));
	stream->close();

	// Without a device the movie is silent.
	stream = open(makeAvi(16, 16, 10, COLORS, 1, RATE, std::vector<short>(4800, 1000)));
	ASSERT_NE(nullptr, stream);
	stream->frameNext();
	EXPECT_EQ(COLORS[1], getPicture(stream));
}

TEST_F(FFmpegVideoPlayerTest, RefusesFilesWithoutPicture)
{
	EXPECT_EQ(nullptr, m_player->open("Clip")); // No file
	EXPECT_EQ(nullptr, m_player->open("Unknown"));
	EXPECT_EQ(nullptr, open(""));
	EXPECT_EQ(nullptr, open(std::string(5000, 'x')));
	EXPECT_EQ(nullptr, open(makeAvi(16, 16, 10, std::vector<unsigned>())));
}

// Damage must not crash the game. The content of the pictures does not matter.
TEST_F(FFmpegVideoPlayerTest, SurvivesDamagedFiles)
{
	const std::string movie = makeAvi(16, 16, 10, COLORS, 1, RATE, std::vector<short>(4800, 1000));
	unsigned random = 1;
	for (Int i = 0; i < 300; ++i)
	{
		std::string damaged = movie;
		for (Int j = 0; j < 1 + i % 5; ++j)
		{
			random = random * 1103515245 + 12345;
			damaged[(random >> 8) % (i % 2 == 0 ? 400 : damaged.size())] = static_cast<char>(random >> 24);
		}
		if (i % 7 == 0)
			damaged.resize((random >> 4) % damaged.size());

		VideoStreamInterface *stream = open(damaged);
		if (stream == nullptr)
			continue;

		TestVideoBuffer buffer;
		buffer.allocate(16, 16);
		for (Int j = 0; j < 20; ++j)
		{
			stream->frameRender(&buffer);
			stream->frameNext();
		}
		mix(400);
		stream->close();
	}
}
