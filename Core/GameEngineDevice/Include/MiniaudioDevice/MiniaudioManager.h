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

#include "AudioDevice/DeviceAudioManager.h"

#include <atomic>
#include <list>
#include <memory>
#include <thread>
#include <vector>

class MiniaudioQueue;
struct MiniaudioEngine;

// Plays the sounds of the game with the miniaudio library, on the platforms without the Miles Sound System.
//
// Three threads take part:
// - The thread of the sound card mixes. The library marks the sounds that have ended.
// - A thread of this class looks for these marks and calls notifyOfAudioCompletion, which can start the next part.
// - The main thread does the rest.
// m_deviceLock keeps the last two apart. The lists of the DeviceAudioManager and its file cache have locks of their own.
// To avoid a deadlock, a thread that needs m_deviceLock too must take it first.
class MiniaudioManager : public DeviceAudioManager
{
public:
	enum Output
	{
		OUTPUT_SOUND_CARD,
		OUTPUT_NONE, // Nothing plays by itself. The owner calls mix and notifyOfCompletions.
	};

	explicit MiniaudioManager(Output output = OUTPUT_SOUND_CARD);
	virtual ~MiniaudioManager() override;

	virtual void reset() override;
	virtual void update() override;

	virtual void openDevice() override;
	virtual void closeDevice() override;
	virtual void *getDevice() override;

	// The library has a single way to place sounds around the listener, so there is one provider.
	virtual UnsignedInt getProviderCount() const override { return 1; }
	virtual AsciiString getProviderName(UnsignedInt providerNum) const override;
	virtual UnsignedInt getProviderIndex(AsciiString providerName) const override;
	virtual void selectProvider(UnsignedInt providerNdx) override {}
	virtual void unselectProvider() override {}
	virtual UnsignedInt getSelectedProvider() const override { return 0; }

	// The operating system knows the speakers. The type is only remembered for the options.
	virtual void setSpeakerType(UnsignedInt speakerType) override { m_speakerType = speakerType; }
	virtual UnsignedInt getSpeakerType() override { return m_speakerType; }
	virtual void setPreferredProvider(AsciiString provider) override {}
	virtual void setPreferredSpeaker(AsciiString speakerType) override { m_preferredSpeaker = speakerType; }

	// Bink exists only on Windows.
	virtual void *getHandleForBink() override { return nullptr; }
	virtual void releaseHandleForBink() override {}

	virtual AudioQueue *createQueue(UnsignedInt channelCount, UnsignedInt sampleRate) override;

	virtual Real getFileLengthMS(AsciiString strToLoad) const override;

	virtual Bool decodeSampleFile(OpenAudioFile& file, Bool isPositional, const AsciiString& filename) override;
	virtual void freeDecodedSample(void *data) override;

	// Writes the next frames of the sound, 32 bit and interleaved. Only for OUTPUT_NONE.
	void mix(float *samples, UnsignedInt frameCount);

	// Calls notifyOfAudioCompletion for the sounds that have ended.
	void notifyOfCompletions();

protected:
	virtual void setDeviceListenerPosition() override;

	virtual void prepareSample(AudioSample *sample, const SampleSettings& settings) override;
	virtual void startSample(AudioSample *sample, const void *data) override;
	virtual void stopSample(AudioSample *sample) override;
	virtual void pauseSample(AudioSample *sample) override;
	virtual void resumeSample(AudioSample *sample) override;
	virtual void setSampleVolume(AudioSample *sample, Real volume) override;
	virtual void releaseSample(AudioSample *sample) override;

	virtual void startSample(AudioSample3D *sample, const void *data, const Sample3DSettings& settings) override;
	virtual void stopSample(AudioSample3D *sample) override;
	virtual void pauseSample(AudioSample3D *sample) override;
	virtual void resumeSample(AudioSample3D *sample) override;
	virtual void setSampleVolume(AudioSample3D *sample, Real volume) override;
	virtual void setSamplePosition(AudioSample3D *sample, const Coord3D& position) override;
	virtual void releaseSample(AudioSample3D *sample) override;

	virtual AudioStream *openStream(const AsciiString& filename) override;
	virtual void startStream(AudioStream *stream, Bool loopForever) override;
	virtual void pauseStream(AudioStream *stream) override;
	virtual void resumeStream(AudioStream *stream) override;
	virtual void setStreamVolume(AudioStream *stream, Real volume) override;
	virtual Int getStreamCompletedLoopCount(const AudioStream *stream) const override;
	virtual void closeStream(AudioStream *stream) override;

	virtual void playForcedAudio(const AsciiString& filename, Real volume) override;
	virtual void stopForcedAudio() override;

#if defined(RTS_DEBUG)
	virtual AsciiString getDeviceName() const override;
	virtual Int getDeviceLatency() const override;
	virtual Int getSampleChannel(AudioSample *sample) const override;
	virtual Int getSampleChannel(AudioSample3D *sample) const override;
#endif

private:
	friend class MiniaudioQueue;

	void initSamplePools();
	void runCompletionThread();

	const Output m_output;
	UnsignedInt m_speakerType;
	AsciiString m_preferredSpeaker;

	mutable CriticalSectionClass m_deviceLock;
	std::unique_ptr<MiniaudioEngine> m_engine; // Exists while the device is open

	std::vector<std::unique_ptr<AudioSample>> m_samples;
	std::vector<std::unique_ptr<AudioSample3D>> m_samples3D;
	std::list<std::unique_ptr<AudioStream>> m_streams;
	std::list<std::unique_ptr<AudioStream>> m_forcedStreams;
	std::list<MiniaudioQueue *> m_queues; // Not owned

	std::thread m_completionThread;
	std::atomic<bool> m_stopCompletionThread;
};
