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

#include "MiniaudioDevice/MiniaudioManager.h"

#include "Common/AudioAffect.h"
#include "Common/AudioSettings.h"
#include "Common/file.h"
#include "Common/FileSystem.h"
#include "Common/AudioQueue.h"
#include "Common/GlobalData.h"
#include "StdDevice/Common/AudioFileReader.h"

#include <miniaudio.h>

#include <algorithm>
#include <chrono>
#include <mutex>

static const char *const PROVIDER_NAME = "miniaudio";

// The Miles Sound System also needs some milliseconds to notice that a sound has ended.
static const std::chrono::milliseconds COMPLETION_INTERVAL(5);

// The filter for muffled sounds. It takes away 12 decibels for each octave above its frequency.
static const ma_uint32 MUFFLE_FILTER_ORDER = 2;
static const Real MIN_MUFFLE_FREQUENCY = 1.0f; // Hertz

// The delay that the sound of a movie may have, in seconds. The sound card asks for samples some time before it plays them,
// often before the movie has given them, so without a delay each part would leave a gap.
static const Real MAX_QUEUE_DELAY = 0.15f;

struct MiniaudioEngine
{
	ma_engine m_engine;
};

namespace
{
// The samples of a sound file, ready to play.
struct DecodedSample
{
	UnsignedInt m_channelCount;
	UnsignedInt m_sampleRate;
	std::vector<Short> m_samples;
};

// A source of samples that plays in the engine.
class Voice
{
public:
	Voice() : m_isOpen(FALSE), m_isMuffled(FALSE), m_hasFailed(FALSE), m_isEndTaken(FALSE) {}
	~Voice() { close(); }

	Bool open(ma_engine& engine, ma_data_source *source, Bool isPositional)
	{
		close();

		const ma_uint32 flags = isPositional ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION;
		if (ma_sound_init_from_data_source(&engine, source, flags, nullptr, &m_sound) != MA_SUCCESS)
			return FALSE;

		m_isOpen = TRUE;
		return TRUE;
	}

	// The mixer does not use the source any more when this returns.
	void close()
	{
		if (m_isOpen)
			ma_sound_uninit(&m_sound);
		if (m_isMuffled)
			ma_lpf_node_uninit(&m_muffler, nullptr);

		m_isOpen = FALSE;
		m_isMuffled = FALSE;
		m_hasFailed = FALSE;
		m_isEndTaken = FALSE;
	}

	// Takes away what is above the frequency. Must be called before the sound starts.
	void muffle(ma_engine& engine, Real maxFrequency)
	{
		const ma_uint32 sampleRate = ma_engine_get_sample_rate(&engine);
		if (!m_isOpen || m_isMuffled || !(maxFrequency < sampleRate * 0.5f))
			return;

		const ma_lpf_node_config config = ma_lpf_node_config_init(ma_engine_get_channels(&engine), sampleRate,
			std::max(maxFrequency, MIN_MUFFLE_FREQUENCY), MUFFLE_FILTER_ORDER);
		if (ma_lpf_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &m_muffler) != MA_SUCCESS)
			return;

		m_isMuffled = TRUE;
		ma_node_attach_output_bus(&m_muffler, 0, ma_engine_get_endpoint(&engine), 0);
		ma_node_attach_output_bus(&m_sound, 0, &m_muffler, 0);
	}

	Bool isOpen() const { return m_isOpen; }
	ma_sound& getSound() { return m_sound; }

	void start()
	{
		m_isEndTaken = FALSE;
		ma_sound_start(&m_sound);
	}

	void pause()
	{
		if (m_isOpen)
			ma_sound_stop(&m_sound);
	}

	void resume()
	{
		// The library would play a sound that has ended from its start.
		if (m_isOpen && !ma_sound_at_end(&m_sound))
			ma_sound_start(&m_sound);
	}

	void setVolume(Real volume)
	{
		if (m_isOpen)
			ma_sound_set_volume(&m_sound, volume);
	}

	// The library sets its mark when the mixer has taken all samples of the sound.
	Bool hasEnded() const { return m_hasFailed || (m_isOpen && ma_sound_at_end(&m_sound)); }

	// For a sound that cannot play. It counts as one that has ended, so it does not keep its channel.
	void setFailed() { m_hasFailed = TRUE; }

	// Returns whether the sound has ended since the last call.
	Bool takeEnd()
	{
		if (m_isEndTaken || !hasEnded())
			return FALSE;

		m_isEndTaken = TRUE;
		return TRUE;
	}

private:
	ma_sound m_sound;
	ma_lpf_node m_muffler; // Between the sound and the mix
	Bool m_isOpen;
	Bool m_isMuffled;
	Bool m_hasFailed;
	Bool m_isEndTaken;
};

// Plays samples that are in memory.
class SampleVoice
{
public:
	Bool open(ma_engine& engine, const void *data, Bool isPositional, const SampleSettings& settings)
	{
		m_voice.close();

		const DecodedSample& sample = *static_cast<const DecodedSample *>(data);
		if (ma_audio_buffer_ref_init(ma_format_s16, sample.m_channelCount, sample.m_samples.data(),
			sample.m_samples.size() / sample.m_channelCount, &m_buffer) != MA_SUCCESS)
			return FALSE;
		m_buffer.sampleRate = sample.m_sampleRate;

		if (!m_voice.open(engine, &m_buffer, isPositional))
			return FALSE;

		ma_sound_set_volume(&m_voice.getSound(), settings.m_volume);
		ma_sound_set_pitch(&m_voice.getSound(), settings.m_pitch);
		return TRUE;
	}

	Voice m_voice;

private:
	ma_audio_buffer_ref m_buffer;
};
}

struct AudioSample : public SampleVoice
{
	SampleSettings m_settings;
	Int m_channel;
};

struct AudioSample3D : public SampleVoice
{
	Int m_channel;
};

// Unpacks a file while it plays. The file stays in memory as it is, so the thread of the sound card never has to wait
// for the disk.
struct AudioStream
{
	AudioStream() : m_data(nullptr), m_isSourceOpen(FALSE), m_loopForever(FALSE), m_completedLoopCount(0) {}

	~AudioStream()
	{
		m_voice.close();
		if (m_isSourceOpen)
			ma_data_source_uninit(&m_source);
		m_reader.close();
		delete [] m_data;
	}

	Bool open(ma_engine& engine, const AsciiString& filename)
	{
		File *file = TheFileSystem->openFile(filename.str(), File::READ | File::BINARY);
		if (file == nullptr)
			return FALSE;

		const Int size = file->size();
		m_data = file->readEntireAndClose();
		if (m_data == nullptr || size <= 0 || !m_reader.open(m_data, size))
			return FALSE;

		ma_data_source_config config = ma_data_source_config_init();
		config.vtable = &s_functions;
		if (ma_data_source_init(&config, &m_source) != MA_SUCCESS)
			return FALSE;
		m_isSourceOpen = TRUE;

		return m_voice.open(engine, this, FALSE);
	}

	ma_data_source_base m_source; // Must be the first member, miniaudio sees the stream as this
	char *m_data;
	AudioFileReader m_reader;
	Voice m_voice;
	Bool m_isSourceOpen;
	std::atomic<bool> m_loopForever;
	std::atomic<Int> m_completedLoopCount;

private:
	static AudioStream& get(ma_data_source *source) { return *static_cast<AudioStream *>(source); }

	// Runs on the thread of the sound card.
	static ma_result read(ma_data_source *source, void *samples, ma_uint64 frameCount, ma_uint64 *framesRead)
	{
		AudioStream& stream = get(source);
		Short *next = static_cast<Short *>(samples);
		ma_uint64 remaining = frameCount;
		Bool isAtStart = FALSE;

		while (remaining != 0)
		{
			const UnsignedInt count = stream.m_reader.read(next, static_cast<UnsignedInt>(remaining));
			remaining -= count;
			next += count * stream.m_reader.getChannelCount();

			if (count != 0)
			{
				isAtStart = FALSE;
				continue;
			}

			// Give up on a file that has no sound at all, it would loop here forever.
			if (!stream.m_loopForever || isAtStart || !stream.m_reader.rewind())
				break;

			isAtStart = TRUE;
			++stream.m_completedLoopCount;
		}

		*framesRead = frameCount - remaining;
		return *framesRead == 0 ? MA_AT_END : MA_SUCCESS;
	}

	static ma_result seek(ma_data_source *source, ma_uint64 frame)
	{
		return frame == 0 && get(source).m_reader.rewind() ? MA_SUCCESS : MA_NOT_IMPLEMENTED;
	}

	static ma_result getFormat(ma_data_source *source, ma_format *format, ma_uint32 *channelCount, ma_uint32 *sampleRate,
		ma_channel *channelMap, size_t channelMapCapacity)
	{
		const AudioFileReader& reader = get(source).m_reader;
		*format = ma_format_s16;
		*channelCount = reader.getChannelCount();
		*sampleRate = reader.getSampleRate();
		ma_channel_map_init_standard(ma_standard_channel_map_default, channelMap, channelMapCapacity, *channelCount);
		return MA_SUCCESS;
	}

	static const ma_data_source_vtable s_functions;
};

const ma_data_source_vtable AudioStream::s_functions = { read, seek, getFormat, nullptr, nullptr, nullptr, 0 };

class MiniaudioQueue : public AudioQueue
{
public:
	MiniaudioQueue(MiniaudioManager& owner, UnsignedInt channelCount, UnsignedInt sampleRate)
		: m_owner(&owner)
		, m_isSourceOpen(FALSE)
		, m_channelCount(channelCount)
		, m_sampleRate(sampleRate)
		, m_playedCount(0)
		, m_delay(0)
	{
		m_source.queue = this;
	}

	virtual ~MiniaudioQueue() override
	{
		if (m_owner == nullptr)
			return;

		CriticalSectionClass::LockClass lock(m_owner->m_deviceLock);
		m_owner->m_queues.remove(this);
		close();
	}

	Bool open(ma_engine& engine)
	{
		ma_data_source_config config = ma_data_source_config_init();
		config.vtable = &s_functions;
		if (ma_data_source_init(&config, &m_source.base) != MA_SUCCESS)
			return FALSE;
		m_isSourceOpen = TRUE;

		return m_voice.open(engine, &m_source, FALSE);
	}

	// The device goes away before the queue does.
	void detach()
	{
		close();
		m_owner = nullptr;
	}

	virtual void add(const float *samples, UnsignedInt frameCount) override
	{
		if (m_owner == nullptr)
			return;

		std::lock_guard<std::mutex> lock(m_samplesLock);
		const ma_uint64 maxDelay = static_cast<ma_uint64>(m_sampleRate * MAX_QUEUE_DELAY);
		const ma_uint64 excessDelay = m_delay > maxDelay ? m_delay - maxDelay : 0;
		const UnsignedInt lateFrameCount = static_cast<UnsignedInt>(std::min<ma_uint64>(excessDelay, frameCount));
		m_delay -= lateFrameCount;

		// The thread of the sound card must not wait for the memory manager, so what has played is removed here.
		m_samples.erase(m_samples.begin(), m_samples.begin() + m_playedCount);
		m_playedCount = 0;
		m_samples.insert(m_samples.end(), samples + lateFrameCount * m_channelCount, samples + frameCount * m_channelCount);
	}

	virtual void start() override
	{
		if (m_owner == nullptr)
			return;

		CriticalSectionClass::LockClass lock(m_owner->m_deviceLock);
		m_voice.start();
	}

	virtual void clear() override
	{
		std::lock_guard<std::mutex> lock(m_samplesLock);
		m_samples.clear();
		m_playedCount = 0;
		m_delay = 0;
	}

	virtual void setVolume(Real volume) override
	{
		if (m_owner == nullptr)
			return;

		CriticalSectionClass::LockClass lock(m_owner->m_deviceLock);
		m_voice.setVolume(volume);
	}

private:
	struct Source
	{
		ma_data_source_base base; // Must be the first member, miniaudio sees the source as this
		MiniaudioQueue *queue;
	};

	void close()
	{
		m_voice.close();
		if (m_isSourceOpen)
			ma_data_source_uninit(&m_source.base);
		m_isSourceOpen = FALSE;
	}

	static MiniaudioQueue& get(ma_data_source *source) { return *static_cast<Source *>(source)->queue; }

	// Runs on the thread of the sound card. The queue never ends, it is silent while it is empty.
	static ma_result read(ma_data_source *source, void *samples, ma_uint64 frameCount, ma_uint64 *framesRead)
	{
		MiniaudioQueue& queue = get(source);
		float *next = static_cast<float *>(samples);
		const std::size_t sampleCount = static_cast<std::size_t>(frameCount) * queue.m_channelCount;

		std::lock_guard<std::mutex> lock(queue.m_samplesLock);
		const std::size_t availableCount = std::min(sampleCount, queue.m_samples.size() - queue.m_playedCount);
		if (next != nullptr)
		{
			std::copy_n(queue.m_samples.begin() + queue.m_playedCount, availableCount, next);
			std::fill_n(next + availableCount, sampleCount - availableCount, 0.0f);
		}
		queue.m_playedCount += availableCount;
		queue.m_delay += (sampleCount - availableCount) / queue.m_channelCount;

		*framesRead = frameCount;
		return MA_SUCCESS;
	}

	static ma_result seek(ma_data_source *, ma_uint64) { return MA_NOT_IMPLEMENTED; }

	static ma_result getFormat(ma_data_source *source, ma_format *format, ma_uint32 *channelCount, ma_uint32 *sampleRate,
		ma_channel *channelMap, size_t channelMapCapacity)
	{
		const MiniaudioQueue& queue = get(source);
		*format = ma_format_f32;
		*channelCount = queue.m_channelCount;
		*sampleRate = queue.m_sampleRate;
		ma_channel_map_init_standard(ma_standard_channel_map_default, channelMap, channelMapCapacity, *channelCount);
		return MA_SUCCESS;
	}

	static const ma_data_source_vtable s_functions;

	MiniaudioManager *m_owner;
	Source m_source;
	Voice m_voice;
	Bool m_isSourceOpen;
	const UnsignedInt m_channelCount;
	const UnsignedInt m_sampleRate;

	std::mutex m_samplesLock;
	std::vector<float> m_samples;
	std::size_t m_playedCount; // Samples at the start of m_samples that have played
	ma_uint64 m_delay; // Frames that were silent, because the samples were not there yet
};

const ma_data_source_vtable MiniaudioQueue::s_functions = { read, seek, getFormat, nullptr, nullptr, nullptr, 0 };

//-------------------------------------------------------------------------------------------------
MiniaudioManager::MiniaudioManager(Output output)
	: m_output(output)
	, m_speakerType(0)
	, m_stopCompletionThread(false)
{
}

//-------------------------------------------------------------------------------------------------
MiniaudioManager::~MiniaudioManager()
{
	closeDevice();
	deleteAudioCache();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::reset()
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	DeviceAudioManager::reset();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::update()
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	DeviceAudioManager::update();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::openDevice()
{
	if (!TheGlobalData->m_audioOn || m_engine)
		return;

	m_speakerType = translateSpeakerTypeToUnsignedInt(m_preferredSpeaker);

	const AudioSettings *settings = getAudioSettings();
	ma_engine_config config = ma_engine_config_init();
	config.channels = std::max(settings->m_outputChannels, 0); // 0 lets the sound card decide
	config.sampleRate = std::max(settings->m_outputRate, 0);
	config.noDevice = m_output == OUTPUT_NONE;

	std::unique_ptr<MiniaudioEngine> engine(new MiniaudioEngine);
	const ma_result result = ma_engine_init(&config, &engine->m_engine);
	if (result != MA_SUCCESS)
	{
		// if we couldn't initialize any devices, turn sound off (fail silently)
		DEBUG_LOG(("MiniaudioManager::openDevice - %s. Audio will be turned off.", ma_result_description(result)));
		setOn(false, AudioAffect_All);
		return;
	}

	m_engine = std::move(engine);

	// The height of the world is z.
	ma_engine_listener_set_world_up(&m_engine->m_engine, 0, 0.0f, 0.0f, 1.0f);

	initSamplePools();
	refreshCachedVariables();

	if (m_output == OUTPUT_SOUND_CARD)
	{
		m_stopCompletionThread = false;
		m_completionThread = std::thread(&MiniaudioManager::runCompletionThread, this);
	}
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::closeDevice()
{
	if (!m_engine)
		return;

	if (m_completionThread.joinable())
	{
		m_stopCompletionThread = true;
		m_completionThread.join();
	}

	{
		CriticalSectionClass::LockClass lock(m_deviceLock);
		for (MiniaudioQueue *queue : m_queues)
			queue->detach();
		m_queues.clear();
	}

	freeAllDeviceHandles();
	m_samples.clear();
	m_samples3D.clear();
	m_streams.clear();

	ma_engine_uninit(&m_engine->m_engine);
	m_engine.reset();
}

//-------------------------------------------------------------------------------------------------
void *MiniaudioManager::getDevice()
{
	return m_engine ? &m_engine->m_engine : nullptr;
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::initSamplePools()
{
	const AudioSettings *settings = getAudioSettings();

	for (Int i = 0; i < settings->m_sampleCount2D; ++i)
	{
		m_samples.push_back(std::unique_ptr<AudioSample>(new AudioSample));
		m_samples.back()->m_channel = i + 1;
		m_availableSamples.push_back(m_samples.back().get());
	}

	for (Int i = 0; i < settings->m_sampleCount3D; ++i)
	{
		m_samples3D.push_back(std::unique_ptr<AudioSample3D>(new AudioSample3D));
		m_samples3D.back()->m_channel = i + 1;
		m_available3DSamples.push_back(m_samples3D.back().get());
	}

	m_num2DSamples = static_cast<UnsignedInt>(m_samples.size());
	m_num3DSamples = static_cast<UnsignedInt>(m_samples3D.size());
	m_numStreams = settings->m_streamCount;
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::runCompletionThread()
{
	while (!m_stopCompletionThread)
	{
		std::this_thread::sleep_for(COMPLETION_INTERVAL);
		notifyOfCompletions();
	}
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::notifyOfCompletions()
{
	CriticalSectionClass::LockClass lock(m_deviceLock);

	for (const std::unique_ptr<AudioSample>& sample : m_samples)
	{
		if (sample->m_voice.takeEnd())
			notifyOfAudioCompletion(sample.get(), PAT_Sample);
	}

	for (const std::unique_ptr<AudioSample3D>& sample : m_samples3D)
	{
		if (sample->m_voice.takeEnd())
			notifyOfAudioCompletion(sample.get(), PAT_3DSample);
	}

	for (const std::unique_ptr<AudioStream>& stream : m_streams)
	{
		if (stream->m_voice.takeEnd())
			notifyOfAudioCompletion(stream.get(), PAT_Stream);
	}

	m_forcedStreams.remove_if([](const std::unique_ptr<AudioStream>& stream) { return stream->m_voice.hasEnded(); });
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::mix(float *samples, UnsignedInt frameCount)
{
	DEBUG_ASSERTCRASH(m_output == OUTPUT_NONE, ("The sound card does the mixing"));

	if (m_engine)
		ma_engine_read_pcm_frames(&m_engine->m_engine, samples, frameCount, nullptr);
}

//-------------------------------------------------------------------------------------------------
AsciiString MiniaudioManager::getProviderName(UnsignedInt providerNum) const
{
	return providerNum == 0 ? AsciiString(PROVIDER_NAME) : AsciiString::TheEmptyString;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniaudioManager::getProviderIndex(AsciiString providerName) const
{
	return providerName == PROVIDER_NAME ? 0 : PROVIDER_ERROR;
}

//-------------------------------------------------------------------------------------------------
AudioQueue *MiniaudioManager::createQueue(UnsignedInt channelCount, UnsignedInt sampleRate)
{
	if (!m_engine || channelCount == 0 || channelCount > MA_MAX_CHANNELS || sampleRate < ma_standard_sample_rate_min
		|| sampleRate > ma_standard_sample_rate_max)
		return nullptr;

	CriticalSectionClass::LockClass lock(m_deviceLock);
	std::unique_ptr<MiniaudioQueue> queue(new MiniaudioQueue(*this, channelCount, sampleRate));
	m_queues.push_back(queue.get());
	if (!queue->open(m_engine->m_engine))
		return nullptr;

	return queue.release();
}

//-------------------------------------------------------------------------------------------------
Real MiniaudioManager::getFileLengthMS(AsciiString strToLoad) const
{
	AudioFileReader reader;
	if (!reader.open(strToLoad))
		return 0.0f;

	return INT_TO_REAL(reader.getLengthMS());
}

//-------------------------------------------------------------------------------------------------
Bool MiniaudioManager::decodeSampleFile(OpenAudioFile& file, Bool isPositional, const AsciiString& filename)
{
	AudioFileReader reader;
	if (!reader.open(file.m_file, file.m_fileSize))
	{
		DEBUG_CRASH(("Unexpected file format in '%s'", filename.str()));
		return FALSE;
	}

	const UnsignedInt channelCount = reader.getChannelCount();
	if (isPositional && channelCount > 1)
	{
		DEBUG_CRASH(("Requested Positional Play of audio '%s', but it is in stereo.", filename.str()));
		return FALSE;
	}

	std::unique_ptr<DecodedSample> sample(new DecodedSample);
	sample->m_channelCount = channelCount;
	sample->m_sampleRate = reader.getSampleRate();

	// Read in parts, because a damaged file can claim any length.
	const UnsignedInt partFrameCount = 16384;
	std::size_t size = 0;
	UnsignedInt count;
	do
	{
		sample->m_samples.resize(size + partFrameCount * channelCount);
		count = reader.read(&sample->m_samples[size], partFrameCount);
		size += count * channelCount;
	}
	while (count == partFrameCount);

	sample->m_samples.resize(size);
	sample->m_samples.shrink_to_fit();

	delete [] static_cast<char *>(file.m_file);
	file.m_fileSize = static_cast<UnsignedInt>(size * sizeof(Short));
	file.m_file = sample.release();
	file.m_decoded = TRUE;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::freeDecodedSample(void *data)
{
	delete static_cast<DecodedSample *>(data);
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::setDeviceListenerPosition()
{
	if (!m_engine)
		return;

	ma_engine *engine = &m_engine->m_engine;
	ma_engine_listener_set_position(engine, 0, m_listenerPosition.x, m_listenerPosition.y, m_listenerPosition.z);
	ma_engine_listener_set_direction(engine, 0, m_listenerOrientation.x, m_listenerOrientation.y, m_listenerOrientation.z);
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::prepareSample(AudioSample *sample, const SampleSettings& settings)
{
	stopSample(sample);
	sample->m_settings = settings;
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::startSample(AudioSample *sample, const void *data)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);

	if (sample->open(m_engine->m_engine, data, FALSE, sample->m_settings))
		sample->m_voice.start();
	else
		sample->m_voice.setFailed();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::startSample(AudioSample3D *sample, const void *data, const Sample3DSettings& settings)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);

	if (!sample->open(m_engine->m_engine, data, TRUE, settings))
	{
		sample->m_voice.setFailed();
		return;
	}

	// The volume falls with the distance as in Direct3D and OpenAL: at twice the minimum distance it is half.
	// The library divides by the minimum distance, so it cannot be 0.
	const Real minDistance = std::max(settings.m_minDistance, 1.0f);
	ma_sound *sound = &sample->m_voice.getSound();
	ma_sound_set_attenuation_model(sound, ma_attenuation_model_inverse);
	ma_sound_set_min_distance(sound, minDistance);
	ma_sound_set_max_distance(sound, std::max(settings.m_maxDistance, minDistance));
	ma_sound_set_position(sound, settings.m_position.x, settings.m_position.y, settings.m_position.z);

	// What is not blocked is the share of the frequencies in the file that can be heard, see AudioEventInfo::m_lowPassFreq.
	if (settings.m_isOccluded)
	{
		const UnsignedInt sampleRate = static_cast<const DecodedSample *>(data)->m_sampleRate;
		const Real highestFrequency = sampleRate * 0.5f * settings.m_pitch;
		sample->m_voice.muffle(m_engine->m_engine, highestFrequency * (1.0f - settings.m_occlusion));
	}

	sample->m_voice.start();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::stopSample(AudioSample *sample)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.close();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::stopSample(AudioSample3D *sample)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.close();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::pauseSample(AudioSample *sample)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.pause();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::pauseSample(AudioSample3D *sample)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.pause();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::resumeSample(AudioSample *sample)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.resume();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::resumeSample(AudioSample3D *sample)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.resume();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::setSampleVolume(AudioSample *sample, Real volume)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.setVolume(volume);
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::setSampleVolume(AudioSample3D *sample, Real volume)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	sample->m_voice.setVolume(volume);
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::setSamplePosition(AudioSample3D *sample, const Coord3D& position)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);

	if (sample->m_voice.isOpen())
		ma_sound_set_position(&sample->m_voice.getSound(), position.x, position.y, position.z);
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::releaseSample(AudioSample *sample)
{
	// closeDevice deletes the samples.
	stopSample(sample);
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::releaseSample(AudioSample3D *sample)
{
	stopSample(sample);
}

//-------------------------------------------------------------------------------------------------
AudioStream *MiniaudioManager::openStream(const AsciiString& filename)
{
	if (!m_engine)
		return nullptr;

	std::unique_ptr<AudioStream> stream(new AudioStream);
	if (!stream->open(m_engine->m_engine, filename))
		return nullptr;

	CriticalSectionClass::LockClass lock(m_deviceLock);
	m_streams.push_back(std::move(stream));
	return m_streams.back().get();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::startStream(AudioStream *stream, Bool loopForever)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	stream->m_loopForever = loopForever;
	stream->m_voice.start();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::pauseStream(AudioStream *stream)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	stream->m_voice.pause();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::resumeStream(AudioStream *stream)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	stream->m_voice.resume();
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::setStreamVolume(AudioStream *stream, Real volume)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	stream->m_voice.setVolume(volume);
}

//-------------------------------------------------------------------------------------------------
Int MiniaudioManager::getStreamCompletedLoopCount(const AudioStream *stream) const
{
	return stream->m_completedLoopCount;
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::closeStream(AudioStream *stream)
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	m_streams.remove_if([stream](const std::unique_ptr<AudioStream>& other) { return other.get() == stream; });
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::playForcedAudio(const AsciiString& filename, Real volume)
{
	if (!m_engine)
		return;

	std::unique_ptr<AudioStream> stream(new AudioStream);
	if (!stream->open(m_engine->m_engine, filename))
		return;

	stream->m_voice.setVolume(volume);
	stream->m_voice.start();

	CriticalSectionClass::LockClass lock(m_deviceLock);
	m_forcedStreams.push_back(std::move(stream));
}

//-------------------------------------------------------------------------------------------------
void MiniaudioManager::stopForcedAudio()
{
	CriticalSectionClass::LockClass lock(m_deviceLock);
	m_forcedStreams.clear();
}

#if defined(RTS_DEBUG)
//-------------------------------------------------------------------------------------------------
AsciiString MiniaudioManager::getDeviceName() const
{
	AsciiString name("miniaudio version: ");
	name.concat(ma_version_string());
	return name;
}

//-------------------------------------------------------------------------------------------------
Int MiniaudioManager::getDeviceLatency() const
{
	const ma_device *device = m_engine ? ma_engine_get_device(&m_engine->m_engine) : nullptr;
	if (device == nullptr || device->playback.internalSampleRate == 0)
		return 0;

	return device->playback.internalPeriodSizeInFrames * device->playback.internalPeriods * 1000 / device->playback.internalSampleRate;
}

//-------------------------------------------------------------------------------------------------
Int MiniaudioManager::getSampleChannel(AudioSample *sample) const
{
	return sample->m_channel;
}

//-------------------------------------------------------------------------------------------------
Int MiniaudioManager::getSampleChannel(AudioSample3D *sample) const
{
	return sample->m_channel;
}
#endif
