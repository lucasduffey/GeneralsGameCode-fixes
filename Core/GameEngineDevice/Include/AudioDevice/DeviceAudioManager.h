/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// FILE: DeviceAudioManager.h //////////////////////////////////////////////////////////////////////////
// Author: John K. McDonald, July 2002

#pragma once

#include "Common/AsciiString.h"
#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include "WWLib/mutex.h"

#include <Utility/atomic_adapter.h>

// The channels of the device. Only the class of the device knows what they are.
struct AudioSample;
struct AudioSample3D;
struct AudioStream;

enum PlayingAudioType CPP_11(: Int)
{
	PAT_Sample,
	PAT_3DSample,
	PAT_Stream,
	PAT_INVALID
};

enum PlayingStatus CPP_11(: Int)
{
	PS_Playing,
	PS_Stopping, ///< Is about to be stopped
	PS_Stopped, ///< Is about to be released
};

enum PlayingWhich CPP_11(: Int)
{
	PW_Attack,
	PW_Sound,
	PW_Decay,
	PW_INVALID
};

struct PlayingAudio
{
	union
	{
		AudioSample *m_sample;
		AudioSample3D *m_3DSample;
		AudioStream *m_stream;
	};

	RefCountPtr<DynamicAudioEventRTS> m_audioEventRTS;
	void *m_file; // The file that was opened to play this
	PlayingAudioType m_type;
	std::atomic<PlayingStatus> m_status; // This member is adjusted by another running thread.
	Short m_framesFaded;
	Bool m_fade;
	volatile Bool m_rerequestOnNextUpdate;
	volatile Bool m_requestStop; // Let the audio finish but stop looping if it is looping

	PlayingAudio()
		: m_sample(nullptr)
		, m_audioEventRTS(nullptr)
		, m_file(nullptr)
		, m_type(PAT_INVALID)
		, m_status(PS_Playing)
		, m_framesFaded(0)
		, m_fade(false)
		, m_rerequestOnNextUpdate(false)
		, m_requestStop(false)
	{}

	Bool isPlaying() const
	{
		return m_status == PS_Playing;
	}

	Bool isPlayingOrRequested() const
	{
		return m_status == PS_Playing || m_rerequestOnNextUpdate;
	}

	// Changes the status if it is the expected one. Returns whether it was.
	Bool advanceStatus(PlayingStatus from, PlayingStatus to)
	{
		return m_status.compare_exchange_strong(from, to);
	}
};

// How the device plays a sound.
struct SampleSettings
{
	SampleSettings() : m_volume(1.0f), m_pitch(1.0f), m_delay(0.0f) {}

	Real m_volume; // 0 to 1
	Real m_pitch; // Factor for the playback rate
	Real m_delay; // In milliseconds
};

struct Sample3DSettings : public SampleSettings
{
	Sample3DSettings() : m_minDistance(0.0f), m_maxDistance(0.0f), m_isOccluded(FALSE), m_occlusion(0.0f) { m_position.zero(); }

	Coord3D m_position;
	Real m_minDistance; // The sound has its full volume up to here
	Real m_maxDistance;
	Bool m_isOccluded; // If not, m_occlusion has no meaning
	Real m_occlusion; // How much of the sound is blocked, 0 to 1
};

struct OpenAudioFile
{
	void *m_file;
	UnsignedInt m_openCount;
	UnsignedInt m_fileSize;

	Bool m_decoded;	// The device made m_file from the content of the file, so the device must free it.

	// Note: OpenAudioFile does not own this m_eventInfo, and should not delete it.
	const AudioEventInfo *m_eventInfo;	// Not mutable, unlike the one on AudioEventRTS.
};

typedef std::hash_map< AsciiString, OpenAudioFile, rts::hash<AsciiString>, rts::equal_to<AsciiString>/**/> OpenFilesHash;
typedef OpenFilesHash::iterator OpenFilesHashIt;

class DeviceAudioManager;

class AudioFileCache
{
	public:
		AudioFileCache( DeviceAudioManager *audioManager );

		// Protected by critical section
		virtual ~AudioFileCache();
		void *openFile( AudioEventRTS *eventToOpenFrom );
		void closeFile( void *fileToClose );
		void setMaxSize( UnsignedInt size );
		// End Protected by critical section

		// Note: These functions should be used for informational purposes only. For speed reasons,
		// they are not protected by the critical section, so they are not guaranteed to be valid if called from
		// outside the audio cache. They should be used as a rough estimate only.
		UnsignedInt getCurrentlyUsedSize() const { return m_currentlyUsedSize; }
		UnsignedInt getMaxSize() const { return m_maxSize; }

	protected:
		void releaseOpenAudioFile( OpenAudioFile *fileToRelease );

		// This function will return TRUE if it was able to free enough space, and FALSE otherwise.
		Bool freeEnoughSpaceForSample(const OpenAudioFile& sampleThatNeedsSpace);

		CriticalSectionClass m_criticalSection;
		DeviceAudioManager *m_audioManager;
		OpenFilesHash m_openFiles;
		UnsignedInt m_currentlyUsedSize;
		UnsignedInt m_maxSize;
};

// The rules of the game for playing sounds: which sound may play, which one must stop for it, how loud it is, how it
// loops and fades. It knows no sound library. A class for each library derives from it and implements the functions
// for the device at the end: MilesAudioManager on Windows and MiniaudioManager elsewhere.
//
// The device calls notifyOfAudioCompletion when a sound has reached its end. It may do that on a thread of its own.
class DeviceAudioManager : public AudioManager
{

	public:
#if defined(RTS_DEBUG)
		virtual void audioDebugDisplay(DebugDisplayInterface *dd, void *, FILE *fp = nullptr ) override;
		virtual AudioHandle addAudioEvent( const AudioEventRTS *eventToAdd ) override; ///< Add an audio event (event must be declared in an INI file)
#endif

		// from AudioDevice
		virtual void init() override;
		virtual void postProcessLoad() override;
		virtual void reset() override;
		virtual void update() override;

		DeviceAudioManager();
		virtual ~DeviceAudioManager() override;

		virtual AsciiString nextMusicTrack() override;
		virtual AsciiString prevMusicTrack() override;
		virtual Bool isMusicPlaying() const override;
		virtual Bool hasMusicTrackCompleted( const AsciiString& trackName, Int numberOfTimes ) const override;

		virtual void stopAudio( AudioAffect which ) override;
		virtual void pauseAudio( AudioAffect which ) override;
		virtual void resumeAudio( AudioAffect which ) override;
		virtual void pauseAmbient( Bool shouldPause ) override;

		virtual void killAudioEventImmediately( AudioHandle audioEvent ) override;

		///< Return whether the current audio is playing or not.
		///< NOTE NOTE NOTE !!DO NOT USE THIS IN FOR GAMELOGIC PURPOSES!! NOTE NOTE NOTE
		virtual Bool isCurrentlyPlaying( AudioHandle handle ) override;

		virtual void notifyOfAudioCompletion( void *handle, UnsignedInt flags ) override; ///< Can be called on a thread of the device
		virtual PlayingAudio *findPlayingAudioFrom( void *handle, UnsignedInt flags );

		virtual void friend_forcePlayAudioEventRTS(const AudioEventRTS* eventToPlay) override;

		virtual UnsignedInt getNum2DSamples() const override;
		virtual UnsignedInt getNum3DSamples() const override;
		virtual UnsignedInt getNumStreams() const override;
		virtual UnsignedInt getNumAvailable2DSamples() const override;
		virtual UnsignedInt getNumAvailable3DSamples() const override;

		virtual Bool doesViolateLimit( AudioEventRTS *event ) const override;
		virtual Bool isPlayingLowerPriority( AudioEventRTS *event ) const override;
		virtual Bool isPlayingAlready( AudioEventRTS *event ) const override;
		virtual Bool isObjectPlayingVoice( UnsignedInt objID ) const override;
		Bool killLowestPrioritySoundImmediately( AudioEventRTS *event );
		AudioEventRTS* findLowestPrioritySound( AudioEventRTS *event );

		virtual void adjustVolumeOfPlayingAudio(AsciiString eventName, Real newVolume) override;

		virtual void removePlayingAudio( AsciiString eventName ) override;
		virtual void removeAllDisabledAudio() override;

		virtual void processRequestList() override;
		virtual void processPlayingList();
		virtual void processFadingList();

		Bool shouldProcessRequestThisFrame( AudioRequest *req ) const;
		void adjustRequest( AudioRequest *req );
		Bool checkForSample( AudioRequest *req );

		virtual void closeAnySamplesUsingFile( const void *fileToClose ) override;

	protected:
		// 3-D functions
		const Coord3D *getCurrentPositionFromEvent( AudioEventRTS *event );
		Bool isOnScreen( const Coord3D *pos ) const;
		Real getEffectiveVolume(AudioEventRTS *event) const;

		// Looping functions
		Bool startNextLoop( PlayingAudio *playing );

		void playStream( AudioEventRTS *event, AudioStream *stream );
		// Returns the file handle for attachment to the PlayingAudio structure
		void *playSample( AudioEventRTS *event, AudioSample *sample );
		void *playSample3D( AudioEventRTS *event, AudioSample3D *sample3D );

		void processRequest( AudioRequest *req );

		void playAudioEvent( AudioRequest* req );
		void stopAudioEvent( AudioHandle handle );
		void pauseAudioEvent( AudioHandle handle );

		void *loadFileForRead( AudioEventRTS *eventToLoadFrom );
		void closeFile( void *fileRead );

		PlayingAudio *allocatePlayingAudio();
		void releaseDeviceHandles( PlayingAudio *playing );
		void releasePlayingAudio( PlayingAudio *playing );
		void stopPlayingAudio( PlayingAudio *playing );
		void rerequestPlayingAudio( PlayingAudio *playing );
		void rerequestPlayingAudioWhenSignalled( PlayingAudio *playing );
		void fadePlayingAudio( PlayingAudio *playing );

		PlayingAudio *findActiveMusic( const AsciiString *trackName = nullptr );
		const PlayingAudio *findActiveMusic( const AsciiString* trackName = nullptr ) const;

		void releasePlayingAudioInListIfStopped(std::list<PlayingAudio *> &list, CriticalSectionClass &cs);
		void stopAllAudioImmediately();
		void freeAllDeviceHandles();

		AudioSample *getAvailable2DSample( AudioEventRTS *event );
		AudioSample3D *getAvailable3DSample( AudioEventRTS *event );

		void adjustPlayingVolume( PlayingAudio *audio );

		void stopAllSpeech();

		void getSampleSettings( AudioEventRTS *event, SampleSettings& settings ) const;

		// The class of the device must call this in its destructor, after it has closed the device.
		void deleteAudioCache();

	public:
		// Functions of the device. A stopped or closed channel does not call notifyOfAudioCompletion any more.

		// Takes the content of a sound file for playing samples. The device can replace m_file and m_fileSize with data of
		// its own and set m_decoded. Returns FALSE, without a change, if it cannot play the file.
		// A positional sound must have one channel.
		virtual Bool decodeSampleFile( OpenAudioFile& file, Bool isPositional, const AsciiString& filename ) = 0;
		virtual void freeDecodedSample( void *data ) = 0;

	protected:
		// Sounds without a position
		virtual void prepareSample( AudioSample *sample, const SampleSettings& settings ) = 0; ///< Is called before startSample
		virtual void startSample( AudioSample *sample, const void *data ) = 0;
		virtual void stopSample( AudioSample *sample ) = 0;
		virtual void pauseSample( AudioSample *sample ) = 0;
		virtual void resumeSample( AudioSample *sample ) = 0;
		virtual void setSampleVolume( AudioSample *sample, Real volume ) = 0;
		virtual void releaseSample( AudioSample *sample ) = 0;

		// Sounds with a position
		virtual void startSample( AudioSample3D *sample, const void *data, const Sample3DSettings& settings ) = 0;
		virtual void stopSample( AudioSample3D *sample ) = 0;
		virtual void pauseSample( AudioSample3D *sample ) = 0;
		virtual void resumeSample( AudioSample3D *sample ) = 0;
		virtual void setSampleVolume( AudioSample3D *sample, Real volume ) = 0;
		virtual void setSamplePosition( AudioSample3D *sample, const Coord3D& position ) = 0;
		virtual void releaseSample( AudioSample3D *sample ) = 0;

		// Music and speech, which the device reads while it plays them
		virtual AudioStream *openStream( const AsciiString& filename ) = 0; ///< Returns nullptr if it cannot play the file
		virtual void startStream( AudioStream *stream, Bool loopForever ) = 0;
		virtual void pauseStream( AudioStream *stream ) = 0;
		virtual void resumeStream( AudioStream *stream ) = 0;
		virtual void setStreamVolume( AudioStream *stream, Real volume ) = 0;
		virtual Int getStreamCompletedLoopCount( const AudioStream *stream ) const = 0;
		virtual void closeStream( AudioStream *stream ) = 0;

		// Sounds that play on their own until they end or stopForcedAudio is called
		virtual void playForcedAudio( const AsciiString& filename, Real volume ) = 0;
		virtual void stopForcedAudio() = 0;

#if defined(RTS_DEBUG)
		virtual AsciiString getDeviceName() const = 0;
		virtual Int getDeviceLatency() const = 0; ///< In milliseconds
		virtual Int getSampleChannel( AudioSample *sample ) const = 0; ///< Counts from 1
		virtual Int getSampleChannel( AudioSample3D *sample ) const = 0;
#endif


	protected:
		// Available handles for play. Note that there aren't handles open in advance for
		// streaming things, only 2-D and 3-D sounds.
		std::vector<AudioSample *> m_availableSamples;
		std::vector<AudioSample3D *> m_available3DSamples;

		// Currently Playing audio. Useful if we have to preempt it.
		// This should rarely if ever happen, as we mirror this in Sounds, and attempt to
		// keep preemption from taking place here.
		std::list<PlayingAudio *> m_playingSounds;
		std::list<PlayingAudio *> m_playing3DSounds;
		std::list<PlayingAudio *> m_playingStreams;

		// Currently fading music. We just let it finish fading, then release it.
		std::list<PlayingAudio *> m_fadingAudio;

		// TheSuperHackers @fix Erasing from PlayingAudio lists on main thread is not safe when the thread of the device
		// needs to iterate the same lists. The critical sections are used to guard writes that will invalidate iterators.
		CriticalSectionClass m_playingSoundsCS;
		CriticalSectionClass m_playing3DSoundsCS;
		CriticalSectionClass m_playingStreamsCS;
		CriticalSectionClass m_fadingAudioCS;

		AudioFileCache *m_audioCache;
		UnsignedInt m_num2DSamples;
		UnsignedInt m_num3DSamples;
		UnsignedInt m_numStreams;

#if defined(RTS_DEBUG)
		typedef std::set<AsciiString> SetAsciiString;
		typedef SetAsciiString::iterator SetAsciiStringIt;
		SetAsciiString m_allEventsLoaded;
		void dumpAllAssetsUsed();
#endif

};

