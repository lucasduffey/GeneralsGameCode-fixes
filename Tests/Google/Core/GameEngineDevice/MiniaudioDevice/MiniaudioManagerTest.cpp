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
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "../../GameEngine/Common/FileSystemTestFixture.h"
#include "../StdDevice/Common/WavFile.h"

#include "Common/AudioAffect.h"
#include "Common/AudioEventInfo.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/AudioQueue.h"
#include "Common/AudioSettings.h"
#include "Common/GameMemory.h"
#include "Common/GameMusic.h"
#include "Common/GameSounds.h"
#include "Common/GlobalData.h"
#include "GameClient/View.h"
#include "MiniaudioDevice/MiniaudioManager.h"

namespace
{
const Int RATE = 8000;

// Plays events of the game without the INI files and the players.
class TestAudioManager : public MiniaudioManager
{
public:
	explicit TestAudioManager(Output output) : MiniaudioManager(output)
	{
		m_music = NEW MusicManager;
		m_sound = NEW SoundManager;
		setVolume(1.0f, static_cast<AudioAffect>(AudioAffect_All | AudioAffect_SystemSetting));
		setVolume(1.0f, AudioAffect_All);
	}

	void stopEverything() { stopAllAudioImmediately(); }
	void setCacheSize(UnsignedInt size) { m_audioCache->setMaxSize(size); }
	UnsignedInt getCacheUse() const { return m_audioCache->getCurrentlyUsedSize(); }

	void setSoundVolume(Real volume)
	{
		m_soundVolume = volume;
		m_volumeHasChanged = true;
	}

	virtual Bool shouldPlayLocally(const AudioEventRTS *) override { return TRUE; }
};

// A camera that sees everything or nothing.
class TestView : public ViewDummy
{
public:
	virtual WorldToScreenReturn worldToScreenTriReturn(const Coord3D *, ICoord2D *) override
	{
		return m_seesEverything ? WTS_INSIDE_FRUSTUM : WTS_OUTSIDE_FRUSTUM;
	}

	Bool m_seesEverything = TRUE;
};

struct Level
{
	float left;
	float right;
};
}

class MiniaudioManagerTest : public FileSystemTestFixture
{
protected:
	virtual void SetUp() override
	{
		FileSystemTestFixture::SetUp();
		m_audioWasOn = TheGlobalData->m_audioOn;
		TheWritableGlobalData->m_audioOn = TRUE;
		m_previousView = TheTacticalView;
		TheTacticalView = &m_view;
		create(MiniaudioManager::OUTPUT_NONE);
	}

	virtual void TearDown() override
	{
		delete TheAudio;
		TheAudio = nullptr;
		TheTacticalView = m_previousView;
		TheWritableGlobalData->m_audioOn = m_audioWasOn;
		FileSystemTestFixture::TearDown();
	}

	void create(MiniaudioManager::Output output)
	{
		delete TheAudio;
		m_audio = NEW TestAudioManager(output);
		TheAudio = m_audio;

		AudioSettings *settings = m_audio->friend_getAudioSettings();
		settings->m_audioRoot = "Audio";
		settings->m_soundsFolder = "Sounds";
		settings->m_musicFolder = "Tracks";
		settings->m_streamingFolder = "Speech";
		settings->m_soundsExtension = "wav";
		settings->m_outputRate = RATE;
		settings->m_outputChannels = 2;
		settings->m_sampleCount2D = 2;
		settings->m_sampleCount3D = 2;
		settings->m_streamCount = 3;
		settings->m_use3DSoundRangeVolumeFade = FALSE;
		settings->m_globalMinRange = 100;
		settings->m_globalMaxRange = 10000;
		settings->m_fadeAudioFrames = 4;
		settings->m_minVolume = 0.0f;

		// The listener is where the camera looks at.
		settings->m_microphoneDesiredHeightAboveTerrain = 0.0f;
		settings->m_microphoneMaxPercentageBetweenGroundAndCamera = 0.0f;
		settings->m_zoomSoundVolumePercentageAmount = 0.0f;
		m_audio->setCacheSize(1000000);
		m_audio->openDevice();
	}

	// Writes a sound that has the same value all the time, so its volume is easy to see.
	static void writeSound(const char *path, Int frameCount, Int value, Int channelCount = 1)
	{
		writeLooseFile(path, makeWav(channelCount, RATE, std::vector<short>(frameCount * channelCount, value)));
	}

	AudioEventInfo *addInfo(const char *name, AudioType soundType, const char *file)
	{
		AudioEventInfo *info = m_audio->newAudioEventInfo(name);
		info->m_audioName = name;
		info->m_soundType = soundType;
		info->m_volume = 1.0f;
		info->m_volumeShift = 0.0f;
		info->m_minVolume = 0.0f;
		info->m_pitchShiftMin = info->m_pitchShiftMax = 1.0f;
		info->m_delayMin = info->m_delayMax = 0;
		info->m_limit = 0;
		info->m_loopCount = 1;
		info->m_priority = AP_CRITICAL; // Skips the shroud, which does not exist here
		info->m_type = ST_UI | ST_EVERYONE;
		info->m_control = 0;
		info->m_lowPassFreq = 0.0f;
		info->m_minDistance = 100.0f;
		info->m_maxDistance = 1000.0f;
		if (soundType == AT_SoundEffect)
			info->m_sounds.push_back(file);
		else
			info->m_filename = file;
		return info;
	}

	AudioHandle play(const char *name)
	{
		AudioEventRTS event{AsciiString(name)};
		const AudioHandle handle = m_audio->addAudioEvent(&event);
		m_audio->update();
		return handle;
	}

	AudioHandle playAt(const char *name, Real x, Real y)
	{
		Coord3D position;
		position.set(x, y, 0.0f);
		AudioEventRTS event(name, &position);
		const AudioHandle handle = m_audio->addAudioEvent(&event);
		m_audio->update();
		return handle;
	}

	// Lets time pass, and looks for the end of sounds every 5 ms like the thread does.
	std::vector<float> mix(Int frameCount)
	{
		std::vector<float> samples(frameCount * 2);
		for (Int i = 0; i < frameCount; i += 40)
		{
			m_audio->mix(&samples[i * 2], std::min(40, frameCount - i));
			m_audio->notifyOfCompletions();
		}
		return samples;
	}

	// The level at the end of the time, when changes of the volume have settled.
	Level mixLevel(Int frameCount = 800)
	{
		const std::vector<float> samples = mix(frameCount);
		return { samples[samples.size() - 2], samples[samples.size() - 1] };
	}

	// Plays a tone in front of the listener and returns its level in the mix.
	double playTone(Real frequency)
	{
		std::vector<short> wave(8000);
		for (size_t i = 0; i < wave.size(); ++i)
			wave[i] = static_cast<short>(16384 * std::sin(2.0 * PI * frequency * i / RATE));
		const std::string name = "tone" + std::to_string(static_cast<Int>(frequency));
		writeLooseFile(("Audio/Sounds/" + name + ".wav").c_str(), makeWav(1, RATE, wave));

		AudioEventInfo *info = m_audio->findAudioEventInfo("Tone");
		info->m_sounds.assign(1, name.c_str());
		const AudioHandle handle = playAt("Tone", 0.0f, 50.0f);
		const std::vector<float> samples = mix(4000);
		m_audio->killAudioEventImmediately(handle);
		m_audio->update();
		mix(400);

		double sum = 0.0;
		for (size_t i = samples.size() / 2; i < samples.size(); i += 2)
			sum += samples[i] * samples[i];
		return std::sqrt(sum / (samples.size() / 4));
	}

	static Int countLoudFrames(const std::vector<float>& samples)
	{
		Int count = 0;
		for (size_t i = 0; i < samples.size(); i += 2)
			count += std::fabs(samples[i]) > 0.01f;
		return count;
	}

	TestAudioManager *m_audio = nullptr;
	TestView m_view;
	View *m_previousView = nullptr;
	Bool m_audioWasOn = FALSE;
};

TEST_F(MiniaudioManagerTest, PlaysSoundOnceAndFreesChannel)
{
	writeSound("Audio/Sounds/click.wav", 1000, 8192);
	addInfo("Click", AT_SoundEffect, "click");

	EXPECT_EQ(2u, m_audio->getNum2DSamples());
	const AudioHandle handle = play("Click");
	EXPECT_TRUE(m_audio->isCurrentlyPlaying(handle));
	EXPECT_EQ(1u, m_audio->getNumAvailable2DSamples());

	const std::vector<float> samples = mix(2000);
	EXPECT_NEAR(1000, countLoudFrames(samples), 2);
	EXPECT_NEAR(0.25f, samples[1000], 0.001f);
	EXPECT_NEAR(0.25f, samples[1001], 0.001f);
	EXPECT_EQ(0.0f, samples[3000]);

	m_audio->update();
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(handle));
	EXPECT_EQ(2u, m_audio->getNumAvailable2DSamples());
}

TEST_F(MiniaudioManagerTest, AppliesVolume)
{
	writeSound("Audio/Sounds/tone.wav", 8000, 16384);
	addInfo("Tone", AT_SoundEffect, "tone")->m_volume = 0.5f;

	play("Tone");
	EXPECT_NEAR(0.25f, mixLevel().left, 0.001f);

	m_audio->setSoundVolume(0.5f);
	m_audio->update();
	EXPECT_NEAR(0.125f, mixLevel().left, 0.001f);

	m_audio->adjustVolumeOfPlayingAudio("Tone", 0.1f);
	EXPECT_NEAR(0.025f, mixLevel().left, 0.001f);
}

TEST_F(MiniaudioManagerTest, AppliesPitch)
{
	writeSound("Audio/Sounds/tone.wav", 4000, 8192);
	AudioEventInfo *info = addInfo("Tone", AT_SoundEffect, "tone");
	info->m_pitchShiftMin = info->m_pitchShiftMax = 2.0f;

	play("Tone");
	EXPECT_NEAR(2000, countLoudFrames(mix(6000)), 5);
}

TEST_F(MiniaudioManagerTest, PlacesSoundAroundListener)
{
	writeSound("Audio/Sounds/shot.wav", 8000, 16384);
	addInfo("Shot", AT_SoundEffect, "shot")->m_type = ST_WORLD | ST_EVERYONE;

	// The camera looks along the y axis, so x points to the right.
	Coord3D listener;
	listener.set(5000.0f, 5000.0f, 0.0f);
	m_view.setPosition(listener);

	AudioHandle handle = playAt("Shot", 5050.0f, 5000.0f);
	const Level right = mixLevel();
	EXPECT_GT(right.right, right.left * 2.0f);
	m_audio->killAudioEventImmediately(handle);
	m_audio->update();

	handle = playAt("Shot", 4950.0f, 5000.0f);
	const Level left = mixLevel();
	EXPECT_NEAR(right.right, left.left, 0.001f);
	EXPECT_NEAR(right.left, left.right, 0.001f);
	m_audio->killAudioEventImmediately(handle);
	m_audio->update();

	// Ahead it is in the middle. Twice as far as the minimum distance it has half the volume.
	handle = playAt("Shot", 5000.0f, 5100.0f);
	const Level near = mixLevel();
	EXPECT_NEAR(near.left, near.right, 0.001f);
	m_audio->killAudioEventImmediately(handle);
	m_audio->update();

	handle = playAt("Shot", 5000.0f, 5200.0f);
	EXPECT_NEAR(near.left * 0.5f, mixLevel().left, 0.002f);

	// The camera turns to the right.
	m_view.setAngle(-PI / 2.0f);
	m_audio->update();
	const Level turned = mixLevel();
	EXPECT_GT(turned.left, turned.right * 1.5f);
}

// LowPassCutoff = 25% of the 4000 Hz that a file with 8000 samples per second can hold.
TEST_F(MiniaudioManagerTest, MufflesSoundsOffScreen)
{
	AudioEventInfo *info = addInfo("Tone", AT_SoundEffect, "tone");
	info->m_type = ST_WORLD | ST_EVERYONE;
	info->m_lowPassFreq = 0.25f;

	const double low = playTone(100.0f);
	const double middle = playTone(1000.0f);
	const double high = playTone(3000.0f);
	EXPECT_NEAR(low, middle, low * 0.01);
	EXPECT_NEAR(low, high, low * 0.01);

	m_view.m_seesEverything = FALSE;
	EXPECT_NEAR(low, playTone(100.0f), low * 0.01);
	EXPECT_NEAR(middle * std::sqrt(0.5), playTone(1000.0f), middle * 0.02);
	EXPECT_LT(playTone(3000.0f), high * 0.05);

	// The pitch also raises the frequencies that can be heard.
	info->m_pitchShiftMin = info->m_pitchShiftMax = 2.0f;
	EXPECT_NEAR(low, playTone(500.0f), low * 0.05);
	info->m_pitchShiftMin = info->m_pitchShiftMax = 1.0f;

	// The channel that was muffled plays the next sound in full.
	m_view.m_seesEverything = TRUE;
	EXPECT_NEAR(high, playTone(3000.0f), high * 0.01);

	m_view.m_seesEverything = FALSE;
	info->m_lowPassFreq = 0.0f; // Not set
	EXPECT_NEAR(high, playTone(3000.0f), high * 0.01);
	info->m_lowPassFreq = 2.0f; // More than there is
	EXPECT_NEAR(high, playTone(3000.0f), high * 0.01);
	info->m_lowPassFreq = 0.00001f;
	EXPECT_LT(playTone(100.0f), low * 0.01);
	EXPECT_EQ(2u, m_audio->getNumAvailable3DSamples());
}

TEST_F(MiniaudioManagerTest, PlaysAttackSoundAndDecay)
{
	writeSound("Audio/Sounds/a.wav", 400, 4096);
	writeSound("Audio/Sounds/b.wav", 400, 8192);
	writeSound("Audio/Sounds/c.wav", 400, 16384);
	AudioEventInfo *info = addInfo("Engine", AT_SoundEffect, "b");
	info->m_attackSounds.push_back("a");
	info->m_decaySounds.push_back("c");

	const AudioHandle handle = play("Engine");
	const std::vector<float> samples = mix(2000);
	EXPECT_NEAR(1200, countLoudFrames(samples), 5);
	EXPECT_NEAR(0.125f, samples[2 * 200], 0.001f);
	EXPECT_NEAR(0.25f, samples[2 * 650], 0.001f);
	EXPECT_NEAR(0.5f, samples[2 * 1100], 0.001f);

	m_audio->update();
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(handle));
}

TEST_F(MiniaudioManagerTest, LoopsUntilStopped)
{
	writeSound("Audio/Sounds/loop.wav", 200, 8192);
	AudioEventInfo *info = addInfo("Loop", AT_SoundEffect, "loop");
	info->m_control = AC_LOOP;
	info->m_loopCount = 3;

	play("Loop");
	EXPECT_NEAR(600, countLoudFrames(mix(2000)), 5);
	m_audio->update();
	EXPECT_EQ(2u, m_audio->getNumAvailable2DSamples());

	info->m_loopCount = 0; // Forever
	const AudioHandle handle = play("Loop");
	// Between the loops it takes a moment until the end has been noticed.
	EXPECT_GE(countLoudFrames(mix(4000)), 4000 * 4 / 5);
	EXPECT_TRUE(m_audio->isCurrentlyPlaying(handle));

	// A stopped loop plays to its end.
	m_audio->removeAudioEvent(handle);
	m_audio->update();
	EXPECT_LE(countLoudFrames(mix(1000)), 200);
	m_audio->update();
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(handle));
}

TEST_F(MiniaudioManagerTest, WaitsBetweenLoops)
{
	writeSound("Audio/Sounds/bird.wav", 200, 8192);
	AudioEventInfo *info = addInfo("Bird", AT_SoundEffect, "bird");
	info->m_control = AC_LOOP;
	info->m_loopCount = 3;
	info->m_delayMin = info->m_delayMax = 100; // Three frames of the game
	info->m_attackSounds.push_back("bird");

	// The time goes on for longer than the sound before the game updates again.
	play("Bird");
	Int loudFrames = 0;
	Int playCount = 0;
	for (Int i = 0; i < 40; ++i)
	{
		const Int count = countLoudFrames(mix(400));
		loudFrames += count;
		playCount += count != 0;
		m_audio->update();
	}
	EXPECT_EQ(3, playCount);
	EXPECT_NEAR(3 * 200, loudFrames, 10);
	EXPECT_EQ(2u, m_audio->getNumAvailable2DSamples());
}

TEST_F(MiniaudioManagerTest, PausesAndResumes)
{
	writeSound("Audio/Sounds/tone.wav", 1000, 8192);
	writeSound("Audio/Tracks/song.wav", 8000, 4096);
	addInfo("Tone", AT_SoundEffect, "tone");
	addInfo("Song", AT_Music, "song.wav");

	play("Tone");
	play("Song");
	EXPECT_NEAR(0.375f, mixLevel(400).left, 0.001f);

	m_audio->pauseAudio(AudioAffect_All);
	EXPECT_EQ(0, countLoudFrames(mix(2000)));

	m_audio->resumeAudio(AudioAffect_All);
	const std::vector<float> samples = mix(2000);
	EXPECT_NEAR(0.375f, samples[2 * 400], 0.001f);
	EXPECT_NEAR(0.125f, samples[2 * 1000], 0.001f);
}

TEST_F(MiniaudioManagerTest, DoesNotReplaySoundThatEndedBeforePause)
{
	writeSound("Audio/Sounds/tone.wav", 100, 8192);
	addInfo("Tone", AT_SoundEffect, "tone");

	play("Tone");
	std::vector<float> samples(400);
	m_audio->mix(samples.data(), 200);
	m_audio->mix(samples.data(), 200); // Ended, but the game has not noticed
	m_audio->pauseAudio(AudioAffect_All);
	m_audio->resumeAudio(AudioAffect_All);
	EXPECT_EQ(0, countLoudFrames(mix(400)));
}

TEST_F(MiniaudioManagerTest, PlaysMusicForever)
{
	writeSound("Audio/Tracks/song.wav", 1000, 8192, 2);
	addInfo("Song", AT_Music, "song.wav");

	EXPECT_FALSE(m_audio->isMusicPlaying());
	play("Song");
	EXPECT_TRUE(m_audio->isMusicPlaying());
	// The mixer reads a little ahead, less than 500 frames.
	EXPECT_NEAR(400, countLoudFrames(mix(400)), 2);
	EXPECT_FALSE(m_audio->hasMusicTrackCompleted("Song", 1));

	EXPECT_NEAR(1700, countLoudFrames(mix(1700)), 2);
	EXPECT_TRUE(m_audio->hasMusicTrackCompleted("Song", 2));
	EXPECT_FALSE(m_audio->hasMusicTrackCompleted("Song", 3));
	EXPECT_FALSE(m_audio->hasMusicTrackCompleted("Other", 1));

	m_audio->removeAudioEvent(AHSV_StopTheMusic);
	m_audio->update();
	EXPECT_FALSE(m_audio->isMusicPlaying());
	EXPECT_EQ(0, countLoudFrames(mix(400)));
}

TEST_F(MiniaudioManagerTest, FadesMusicOut)
{
	writeSound("Audio/Tracks/song.wav", 1000, 16384);
	addInfo("Song", AT_Music, "song.wav");
	play("Song");
	EXPECT_NEAR(0.5f, mixLevel().left, 0.001f);

	m_audio->removeAudioEvent(AHSV_StopTheMusicFade);
	const float expected[] = { 0.375f, 0.25f, 0.125f, 0.0f };
	for (float level : expected)
	{
		m_audio->update();
		EXPECT_NEAR(level, mixLevel().left, 0.001f);
	}
}

TEST_F(MiniaudioManagerTest, PlaysSpeechOnce)
{
	writeSound("Audio/Speech/hello.wav", 1000, 8192);
	addInfo("Hello", AT_Streaming, "hello.wav");

	const AudioHandle handle = play("Hello");
	EXPECT_EQ(1000.0f / RATE * 1000.0f, m_audio->getFileLengthMS("Audio\\Speech\\hello.wav"));
	EXPECT_NEAR(1000, countLoudFrames(mix(3000)), 2);
	m_audio->update();
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(handle));
}

// The data of the game can ask for this, but only effects can loop.
TEST_F(MiniaudioManagerTest, SpeechDoesNotLoop)
{
	writeSound("Audio/Speech/hello.wav", 1000, 8192);
	AudioEventInfo *info = addInfo("Hello", AT_Streaming, "hello.wav");
	info->m_control = AC_LOOP;
	info->m_loopCount = 3;

	const AudioHandle handle = play("Hello");
	EXPECT_NEAR(1000, countLoudFrames(mix(5000)), 2);
	m_audio->update();
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(handle));
}

TEST_F(MiniaudioManagerTest, PlaysForcedAudio)
{
	writeSound("Audio/Sounds/brief.wav", 1000, 8192);
	addInfo("Brief", AT_SoundEffect, "brief");

	AudioEventRTS event{AsciiString("Brief")};
	m_audio->friend_forcePlayAudioEventRTS(&event);
	EXPECT_EQ(2u, m_audio->getNumAvailable2DSamples());
	EXPECT_NEAR(1000, countLoudFrames(mix(2000)), 2);

	m_audio->friend_forcePlayAudioEventRTS(&event);
	m_audio->stopEverything();
	EXPECT_EQ(0, countLoudFrames(mix(400)));
}

// The samples rise all the time, so their value tells their place. The mixer reads up to 512 frames ahead.
TEST_F(MiniaudioManagerTest, PlaysQueueInTime)
{
	const Int READ_AHEAD = 512;
	std::vector<float> samples(8000);
	for (size_t i = 0; i < samples.size(); ++i)
		samples[i] = i / 8000.0f;

	std::unique_ptr<AudioQueue> queue(m_audio->createQueue(1, RATE));
	ASSERT_NE(nullptr, queue);
	queue->add(samples.data(), 1000);
	EXPECT_EQ(0, countLoudFrames(mix(400))); // Not started
	queue->start();
	std::vector<float> mixed = mix(1400);
	EXPECT_NEAR(samples[500], mixed[2 * 500], 0.001f);
	EXPECT_EQ(0.0f, mixed[2 * 1300]);

	// If the next samples are only a little late, all of them play.
	queue->add(&samples[1000], 1000);
	mixed = mix(1000 + READ_AHEAD);
	EXPECT_NEAR(1000, std::count_if(mixed.begin(), mixed.end(), [](float value) { return value > 0.124f; }) / 2, 2);

	// After a long pause, samples are left out until the delay is 150 ms, or 1200 frames.
	queue.reset(m_audio->createQueue(1, RATE));
	queue->start();
	mix(4000);
	for (Int i = 0; i < 8; ++i)
		queue->add(&samples[i * 1000], 1000);
	mixed = mix(1000);
	const float first = *std::find_if(mixed.begin(), mixed.end(), [](float value) { return value > 0.1f; }) * 8000.0f;
	EXPECT_GE(first, 4000 - 1200 - 10);
	EXPECT_LE(first, 4000 - 1200 + READ_AHEAD);

	queue->clear();
	mix(400);
	queue->clear();
	queue->add(samples.data(), 4000);
	mixed = mix(1000);
	EXPECT_NEAR(samples[800], mixed[2 * 800], READ_AHEAD / 8000.0f);
	const float position = mixed[2 * 800] * 8000.0f;
	queue->setVolume(0.5f);
	mixed = mix(1000);
	EXPECT_NEAR((position + 1000) / 8000.0f * 0.5f, mixed[2 * 800], 0.001f);

	EXPECT_EQ(nullptr, m_audio->createQueue(0, RATE));
	EXPECT_EQ(nullptr, m_audio->createQueue(1, 0));
	EXPECT_EQ(nullptr, m_audio->createQueue(1, 4000000000u));
}

TEST_F(MiniaudioManagerTest, ReplacesOldestSoundAtLimit)
{
	writeSound("Audio/Sounds/tone.wav", 8000, 8192);
	AudioEventInfo *info = addInfo("Tone", AT_SoundEffect, "tone");
	info->m_limit = 1;

	const AudioHandle first = play("Tone");
	EXPECT_EQ(static_cast<AudioHandle>(AHSV_NoSound), play("Tone"));
	EXPECT_TRUE(m_audio->isCurrentlyPlaying(first));

	info->m_control = AC_INTERRUPT;
	const AudioHandle second = play("Tone");
	EXPECT_TRUE(m_audio->isCurrentlyPlaying(second));
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(first));
	EXPECT_NEAR(0.25f, mixLevel().left, 0.001f);
}

TEST_F(MiniaudioManagerTest, TakesChannelOfLowerPriority)
{
	writeSound("Audio/Sounds/tone.wav", 8000, 8192);
	addInfo("Low", AT_SoundEffect, "tone")->m_priority = AP_LOW;
	addInfo("High", AT_SoundEffect, "tone")->m_priority = AP_HIGH;

	const AudioHandle low1 = play("Low");
	play("Low");
	EXPECT_EQ(static_cast<AudioHandle>(AHSV_NoSound), play("Low"));
	const AudioHandle high = play("High");
	EXPECT_TRUE(m_audio->isCurrentlyPlaying(high));
	EXPECT_FALSE(m_audio->isCurrentlyPlaying(low1));
	EXPECT_EQ(0u, m_audio->getNumAvailable2DSamples());
}

TEST_F(MiniaudioManagerTest, FileCacheStaysInItsLimit)
{
	for (const char *name : { "a", "b", "c" })
	{
		writeSound((std::string("Audio/Sounds/") + name + ".wav").c_str(), 1000, 8192);
		addInfo(name, AT_SoundEffect, name);
	}
	m_audio->setCacheSize(4000); // Two of the sounds

	for (const char *name : { "a", "b", "c", "a", "c", "b" })
	{
		const AudioHandle handle = play(name);
		EXPECT_TRUE(m_audio->isCurrentlyPlaying(handle)) << name;
		EXPECT_NEAR(1000, countLoudFrames(mix(1200)), 2) << name;
		m_audio->update();
		EXPECT_LE(m_audio->getCacheUse(), 4000u);
	}
}

TEST_F(MiniaudioManagerTest, SoundsThatCannotPlayFreeTheirChannel)
{
	writeLooseFile("Audio/Sounds/empty.wav", makeWav(1, RATE, std::vector<short>()));
	addInfo("Empty", AT_SoundEffect, "empty");
	addInfo("Missing", AT_SoundEffect, "missing");
	addInfo("MissingSong", AT_Music, "missing.mp3");

	play("Empty");
	play("Missing");
	play("MissingSong");
	EXPECT_EQ(0, countLoudFrames(mix(400)));
	m_audio->update();
	EXPECT_EQ(2u, m_audio->getNumAvailable2DSamples());
	EXPECT_FALSE(m_audio->isMusicPlaying());
}

// An endless loop in the thread of the sound card would freeze the sound for good.
TEST_F(MiniaudioManagerTest, EmptyMusicDoesNotHang)
{
	writeLooseFile("Audio/Tracks/empty.wav", makeWav(1, RATE, std::vector<short>()));
	addInfo("Empty", AT_Music, "empty.wav");
	play("Empty");
	EXPECT_EQ(0, countLoudFrames(mix(400)));
}

// Uses the sound card, or the silent one that the library has for computers without any.
TEST_F(MiniaudioManagerTest, PlaysWithThreads)
{
	create(MiniaudioManager::OUTPUT_SOUND_CARD);
	ASSERT_NE(nullptr, m_audio->getDevice());

	writeSound("Audio/Sounds/loop.wav", 80, 100);
	writeSound("Audio/Sounds/shot.wav", 200, 100);
	writeSound("Audio/Tracks/song.wav", 300, 100);
	AudioEventInfo *loop = addInfo("Loop", AT_SoundEffect, "loop");
	loop->m_control = AC_LOOP;
	loop->m_loopCount = 0;
	AudioEventInfo *shot = addInfo("Shot", AT_SoundEffect, "shot");
	shot->m_type = ST_WORLD | ST_EVERYONE;
	shot->m_lowPassFreq = 0.5f;
	addInfo("Song", AT_Music, "song.wav");

	std::unique_ptr<AudioQueue> queue;
	const std::vector<float> movieSamples(400, 0.001f);

	const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
	for (Int i = 0; std::chrono::steady_clock::now() < end; ++i)
	{
		const AudioHandle handle = play("Loop");
		m_view.m_seesEverything = i % 2 == 0;
		playAt("Shot", Real(i % 100), 50.0f);
		if (i % 20 == 0)
			play("Song");
		if (i % 10 == 0)
		{
			queue.reset(m_audio->createQueue(2, RATE));
			ASSERT_NE(nullptr, queue);
			queue->start();
		}
		queue->add(movieSamples.data(), 200);
		queue->setVolume(Real(i % 5) / 5.0f);
		if (i % 7 == 0)
			queue->clear();
		std::this_thread::sleep_for(std::chrono::milliseconds(i % 23));

		if (i % 3 == 0)
			m_audio->removeAudioEvent(handle);
		else if (i % 3 == 1)
			m_audio->killAudioEventImmediately(handle);
		if (i % 7 == 0)
		{
			m_audio->pauseAudio(AudioAffect_All);
			m_audio->resumeAudio(AudioAffect_All);
		}
		if (i % 20 == 10)
			m_audio->removeAudioEvent(AHSV_StopTheMusicFade);
	}

	// Once everything has been stopped, the sounds end on their own and all channels are free.
	m_audio->stopAudio(AudioAffect_All);
	m_audio->update();
	EXPECT_EQ(2u, m_audio->getNumAvailable2DSamples());
	EXPECT_EQ(2u, m_audio->getNumAvailable3DSamples());
}
