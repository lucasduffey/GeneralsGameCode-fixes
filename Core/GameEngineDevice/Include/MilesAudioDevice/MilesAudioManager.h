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

// FILE: MilesAudioManager.h //////////////////////////////////////////////////////////////////////////
// Author: John K. McDonald, July 2002

#pragma once

#include "AudioDevice/DeviceAudioManager.h"

#include "mss/mss.h"

enum { MAXPROVIDERS = 64 };

struct ProviderInfo
{
  AsciiString name;
  HPROVIDER id;
	Bool m_isValid;
};

// Plays the sounds of the game with the Miles Sound System.
class MilesAudioManager : public DeviceAudioManager
{
	public:
		MilesAudioManager();
		virtual ~MilesAudioManager() override;

		virtual void init() override;

		virtual void openDevice() override;
		virtual void closeDevice() override;
		virtual void *getDevice() override { return m_digitalHandle; }

		virtual UnsignedInt getProviderCount() const override;
		virtual AsciiString getProviderName( UnsignedInt providerNum ) const override;
		virtual UnsignedInt getProviderIndex( AsciiString providerName ) const override;
		virtual void selectProvider( UnsignedInt providerNdx ) override;
		virtual void unselectProvider() override;
		virtual UnsignedInt getSelectedProvider() const override;
		virtual void setSpeakerType( UnsignedInt speakerType ) override;
		virtual UnsignedInt getSpeakerType() override;

 		virtual void *getHandleForBink() override;
 		virtual void releaseHandleForBink() override;

		virtual void setHardwareAccelerated(Bool accel) override;
		virtual void setSpeakerSurround(Bool surround) override;

		virtual void setPreferredProvider(AsciiString provider) override { m_pref3DProvider = provider; }
		virtual void setPreferredSpeaker(AsciiString speakerType) override { m_prefSpeaker = speakerType; }

		virtual Real getFileLengthMS( AsciiString strToLoad ) const override;

		virtual Bool decodeSampleFile( OpenAudioFile& file, Bool isPositional, const AsciiString& filename ) override;
		virtual void freeDecodedSample( void *data ) override;

	protected:
		virtual void setDeviceListenerPosition() override;

		virtual void prepareSample( AudioSample *sample, const SampleSettings& settings ) override;
		virtual void startSample( AudioSample *sample, const void *data ) override;
		virtual void stopSample( AudioSample *sample ) override;
		virtual void pauseSample( AudioSample *sample ) override;
		virtual void resumeSample( AudioSample *sample ) override;
		virtual void setSampleVolume( AudioSample *sample, Real volume ) override;
		virtual void releaseSample( AudioSample *sample ) override;

		virtual void startSample( AudioSample3D *sample, const void *data, const Sample3DSettings& settings ) override;
		virtual void stopSample( AudioSample3D *sample ) override;
		virtual void pauseSample( AudioSample3D *sample ) override;
		virtual void resumeSample( AudioSample3D *sample ) override;
		virtual void setSampleVolume( AudioSample3D *sample, Real volume ) override;
		virtual void setSamplePosition( AudioSample3D *sample, const Coord3D& position ) override;
		virtual void releaseSample( AudioSample3D *sample ) override;

		virtual AudioStream *openStream( const AsciiString& filename ) override;
		virtual void startStream( AudioStream *stream, Bool loopForever ) override;
		virtual void pauseStream( AudioStream *stream ) override;
		virtual void resumeStream( AudioStream *stream ) override;
		virtual void setStreamVolume( AudioStream *stream, Real volume ) override;
		virtual Int getStreamCompletedLoopCount( const AudioStream *stream ) const override;
		virtual void closeStream( AudioStream *stream ) override;

		virtual void playForcedAudio( const AsciiString& filename, Real volume ) override;
		virtual void stopForcedAudio() override;

#if defined(RTS_DEBUG)
		virtual AsciiString getDeviceName() const override;
		virtual Int getDeviceLatency() const override;
		virtual Int getSampleChannel( AudioSample *sample ) const override;
		virtual Int getSampleChannel( AudioSample3D *sample ) const override;
#endif

		void buildProviderList();
		void createListener();
		void initDelayFilter();
		Bool isValidProvider();
		void initSamplePools();

	protected:
		ProviderInfo m_provider3D[MAXPROVIDERS];
		UnsignedInt m_providerCount;
		UnsignedInt m_selectedProvider;
		UnsignedInt m_lastProvider;
		UnsignedInt m_selectedSpeakerType;

		AsciiString m_pref3DProvider;
		AsciiString m_prefSpeaker;

		HDIGDRIVER m_digitalHandle;
		H3DPOBJECT m_listener;
		HPROVIDER m_delayFilter;

		// This is a list of all handles that are forcibly played. They always play as UI sounds.
		std::list<HAUDIO> m_audioForcePlayed;

		PlayingAudio *m_binkHandle;

		Bool m_deviceOpened;
		Bool m_milesLoaded;
};

// TheSuperHackers @feature helmutbuhler 17/05/2025 AudioManager that does almost nothing. Useful for headless mode.
// @bugfix Caball009 26/03/2026 Scripts may require the actual audio file length to function properly, which is important for the CRC computation.
// The Miles AudioManager handles the device opening / closure, so that getFileLengthMS can function as intended.
class MilesAudioManagerDummy : public MilesAudioManager
{
#if defined(RTS_DEBUG)
	virtual void audioDebugDisplay(DebugDisplayInterface* dd, void* userData, FILE* fp) override {}
#endif
	virtual void stopAudio(AudioAffect which) override {}
	virtual void pauseAudio(AudioAffect which) override {}
	virtual void resumeAudio(AudioAffect which) override {}
	virtual void pauseAmbient(Bool shouldPause) override {}
	virtual void killAudioEventImmediately(AudioHandle audioEvent) override {}
	virtual AsciiString nextMusicTrack() override { return AsciiString::TheEmptyString; }
	virtual AsciiString prevMusicTrack() override { return AsciiString::TheEmptyString; }
	virtual Bool isMusicPlaying() const override { return false; }
	virtual Bool hasMusicTrackCompleted(const AsciiString& trackName, Int numberOfTimes) const override { return false; }
	//virtual void openDevice() override {}
	//virtual void closeDevice() override {}
	//virtual void* getDevice() override { return nullptr; }
	virtual void notifyOfAudioCompletion(void* audioCompleted, UnsignedInt flags) override {}
	virtual UnsignedInt getProviderCount() const override { return 0; };
	virtual AsciiString getProviderName(UnsignedInt providerNum) const override { return AsciiString::TheEmptyString; }
	virtual UnsignedInt getProviderIndex(AsciiString providerName) const override { return 0; }
	virtual void selectProvider(UnsignedInt providerNdx) override {}
	virtual void unselectProvider() override {}
	virtual UnsignedInt getSelectedProvider() const override { return 0; }
	virtual void setSpeakerType(UnsignedInt speakerType) override {}
	virtual UnsignedInt getSpeakerType() override { return 0; }
	virtual UnsignedInt getNum2DSamples() const override { return 0; }
	virtual UnsignedInt getNum3DSamples() const override { return 0; }
	virtual UnsignedInt getNumStreams() const override { return 0; }
	virtual UnsignedInt getNumAvailable2DSamples() const override { return 0; }
	virtual UnsignedInt getNumAvailable3DSamples() const override { return 0; }
	virtual Bool doesViolateLimit(AudioEventRTS* event) const override { return false; }
	virtual Bool isPlayingLowerPriority(AudioEventRTS* event) const override { return false; }
	virtual Bool isPlayingAlready(AudioEventRTS* event) const override { return false; }
	virtual Bool isObjectPlayingVoice(UnsignedInt objID) const override { return false; }
	virtual void adjustVolumeOfPlayingAudio(AsciiString eventName, Real newVolume) override {}
	virtual void removePlayingAudio(AsciiString eventName) override {}
	virtual void removeAllDisabledAudio() override {}
	virtual void* getHandleForBink() override { return nullptr; }
	virtual void releaseHandleForBink() override {}
	virtual void friend_forcePlayAudioEventRTS(const AudioEventRTS* eventToPlay) override {}
	virtual void setPreferredProvider(AsciiString providerNdx) override {}
	virtual void setPreferredSpeaker(AsciiString speakerType) override {}
	//virtual Real getFileLengthMS(AsciiString strToLoad) const override { return 0.0f; }
	virtual void closeAnySamplesUsingFile(const void* fileToClose) override {}
	virtual void setDeviceListenerPosition() override {}
};
