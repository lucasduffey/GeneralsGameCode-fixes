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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: MilesAudioManager.cpp
/*---------------------------------------------------------------------------*/
/* EA Pacific                                                                */
/* Confidential Information	                                                 */
/* Copyright (C) 2001 - All Rights Reserved                                  */
/* DO NOT DISTRIBUTE                                                         */
/*---------------------------------------------------------------------------*/
/* Project:    RTS3                                                          */
/* File name:  MilesAudioManager.cpp                                         */
/* Created:    John K. McDonald, Jr., 3/21/2002                              */
/* Desc:       This is the implementation for the MilesAudioManager, which   */
/*						 interfaces with the Miles Sound System.                       */
/* Revision History:                                                         */
/*		7/18/2002 : Initial creation                                           */
/*---------------------------------------------------------------------------*/

#include "Lib/BaseType.h"
#include "MilesAudioDevice/MilesAudioManager.h"

#include "Common/AudioAffect.h"
#include "Common/AudioSettings.h"
#include "Common/AsciiString.h"
#include "Common/FileSystem.h"
#include "Common/GameCommon.h"
#include "Common/GlobalData.h"

#include "GameClient/VideoPlayer.h"

#include "Common/file.h"

#include "MilesLoader.h"

#include <dsound.h>

enum { INFINITE_LOOP_COUNT = 1000000 };

static const Real CENTER_PAN = 0.5f; // 0.0 is full left, 1.0 is full right

// The channels of the DeviceAudioManager are the handles of Miles.
static inline HSAMPLE toMiles( AudioSample *sample ) { return reinterpret_cast<HSAMPLE>(sample); }
static inline H3DSAMPLE toMiles( AudioSample3D *sample ) { return reinterpret_cast<H3DSAMPLE>(sample); }
static inline HSTREAM toMiles( AudioStream *stream ) { return reinterpret_cast<HSTREAM>(stream); }

// Callback functions useful for Miles ////////////////////////////////////////////////////////////
static void AILCALLBACK setSampleCompleted( HSAMPLE sampleCompleted );
static void AILCALLBACK set3DSampleCompleted( H3DSAMPLE sample3DCompleted );
static void AILCALLBACK setStreamCompleted( HSTREAM streamCompleted );

static U32 AILCALLBACK streamingFileOpen(char const *fileName, void **file_handle);
static void AILCALLBACK streamingFileClose(void *fileHandle);
static S32 AILCALLBACK streamingFileSeek(void *fileHandle, S32 offset, U32 type);
static U32 AILCALLBACK streamingFileRead(void *fileHandle, void *buffer, U32 bytes);

//-------------------------------------------------------------------------------------------------
MilesAudioManager::MilesAudioManager() :
	m_providerCount(0),
	m_selectedProvider(PROVIDER_ERROR),
	m_lastProvider(PROVIDER_ERROR),
	m_selectedSpeakerType(0),
	m_pref3DProvider(AsciiString::TheEmptyString),
	m_prefSpeaker(AsciiString::TheEmptyString),
	m_digitalHandle(nullptr),
	m_listener(nullptr),
	m_delayFilter(nullptr),
	m_binkHandle(nullptr),
	m_deviceOpened(false),
	m_milesLoaded(false)
{
}

//-------------------------------------------------------------------------------------------------
MilesAudioManager::~MilesAudioManager()
{
	DEBUG_ASSERTCRASH(m_binkHandle == nullptr, ("Leaked a Bink handle. Chuybregts"));
	releaseHandleForBink();
	closeDevice();
	deleteAudioCache();
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::init()
{
	DeviceAudioManager::init();

	// Now, set the file callbacks to load the streams from Biggie files
	AIL_set_file_callbacks(streamingFileOpen, streamingFileClose, streamingFileSeek, streamingFileRead);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::openDevice()
{
	if (!TheGlobalData->m_audioOn) {
		return;
	}

	m_deviceOpened = true;

	// Load the Miles Sound System on runtime here instead of importing it into the executable.
	if (!MilesLoader::load())
	{
		DEBUG_LOG(("Failed to load mss32.dll (error %d). Audio will be turned off.", MilesLoader::getLastError()));
		setOn(false, AudioAffect_All);
		return;
	}

	m_milesLoaded = true;

	AIL_set_redist_directory("MSS\\");
	AIL_startup();
	Int retval = 0;

	// AIL_quick_startup should be replaced later with a call to actually pick which device to use, etc
	const AudioSettings *audioSettings = getAudioSettings();
	m_selectedSpeakerType = TheAudio->translateSpeakerTypeToUnsignedInt(m_prefSpeaker);

	retval = AIL_quick_startup(audioSettings->m_useDigital, audioSettings->m_useMidi, audioSettings->m_outputRate, audioSettings->m_outputBits, audioSettings->m_outputChannels);

	// Quick handles tells us where to store the various devices. For now, we're only interested in the digital handle.
	AIL_quick_handles(&m_digitalHandle, nullptr, nullptr);

	if (retval) {
		buildProviderList();
	} else {
		// if we couldn't initialize any devices, turn sound off (fail silently)
		setOn( false, AudioAffect_All );
	}

	selectProvider(TheAudio->getProviderIndex(m_pref3DProvider));

	// Now that we're all done, update the cached variables so that everything is in sync.
	TheAudio->refreshCachedVariables();

	if (!isValidProvider()) {
		return;
	}

	initDelayFilter();
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::closeDevice()
{
	if (m_deviceOpened)
	{
		if (m_milesLoaded)
		{
			freeAllDeviceHandles();
			unselectProvider();
			AIL_shutdown();
			m_milesLoaded = false;
		}
		MilesLoader::unload();
		m_deviceOpened = false;
	}
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MilesAudioManager::getProviderCount() const
{
	return m_providerCount;
}

//-------------------------------------------------------------------------------------------------
AsciiString MilesAudioManager::getProviderName( UnsignedInt providerNum ) const
{
	if (isOn(AudioAffect_Sound3D) && providerNum < m_providerCount) {
		return m_provider3D[providerNum].name;
	}

	return AsciiString::TheEmptyString;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MilesAudioManager::getProviderIndex( AsciiString providerName ) const
{
	for (UnsignedInt i = 0; i < m_providerCount; ++i) {
		if (providerName == m_provider3D[i].name) {
			return i;
		}
	}

	return PROVIDER_ERROR;
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::selectProvider( UnsignedInt providerNdx )
{
	if (!isOn(AudioAffect_Sound3D))
	{
		return;
	}

	if (providerNdx == m_selectedProvider)
	{
		return;
	}

	if (isValidProvider())
	{
		freeAllDeviceHandles();
		unselectProvider();
	}

	LPDIRECTSOUND lpDirectSoundInfo;
	AIL_get_DirectSound_info( nullptr, (void**)&lpDirectSoundInfo, nullptr );
	Bool useDolby = FALSE;
	if( lpDirectSoundInfo )
	{
		DWORD speakerConfig;
		lpDirectSoundInfo->GetSpeakerConfig( &speakerConfig );
		switch( DSSPEAKER_CONFIG( speakerConfig ) )
		{
			case DSSPEAKER_DIRECTOUT:
				m_selectedSpeakerType = AIL_3D_2_SPEAKER;
				break;
			case DSSPEAKER_MONO:
				m_selectedSpeakerType = AIL_3D_2_SPEAKER;
				break;
			case DSSPEAKER_STEREO:
				m_selectedSpeakerType = AIL_3D_2_SPEAKER;
				break;
			case DSSPEAKER_HEADPHONE:
				m_selectedSpeakerType = AIL_3D_HEADPHONE;
				useDolby = TRUE;
				break;
			case DSSPEAKER_QUAD:
				m_selectedSpeakerType = AIL_3D_4_SPEAKER;
				useDolby = TRUE;
				break;
			case DSSPEAKER_SURROUND:
				m_selectedSpeakerType = AIL_3D_SURROUND;
				useDolby = TRUE;
				break;
			case DSSPEAKER_5POINT1:
				m_selectedSpeakerType = AIL_3D_51_SPEAKER;
				useDolby = TRUE;
				break;
			case DSSPEAKER_7POINT1:
				m_selectedSpeakerType = AIL_3D_71_SPEAKER;
				useDolby = TRUE;
				break;
		}
	}

	Bool success = FALSE;
	if( useDolby )
	{
		providerNdx = getProviderIndex( "Dolby Surround" );
	}
	else
	{
		providerNdx = getProviderIndex( "Miles Fast 2D Positional Audio" );
	}
	success = providerNdx < m_providerCount && AIL_open_3D_provider( m_provider3D[providerNdx].id ) == 0;

	//if (providerNdx < m_providerCount)
	//{
	//	failed = AIL_open_3D_provider(m_provider3D[providerNdx].id);
	//}



	if( !success )
	{
		m_selectedProvider = PROVIDER_ERROR;
		// try to select a failsafe
		providerNdx = getProviderIndex( "Miles Fast 2D Positional Audio" );
		success = providerNdx < m_providerCount && AIL_open_3D_provider( m_provider3D[providerNdx].id ) == 0;
	}

	if ( success )
	{
		m_selectedProvider = providerNdx;

		initSamplePools();

		createListener();
		setSpeakerType(m_selectedSpeakerType);
		if (TheVideoPlayer)
		{
			TheVideoPlayer->notifyVideoPlayerOfNewProvider(TRUE);
		}
	}
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::unselectProvider()
{
	if (!(isOn(AudioAffect_Sound3D) && isValidProvider())) {
		return;
	}

	if (TheVideoPlayer) {
		TheVideoPlayer->notifyVideoPlayerOfNewProvider(FALSE);
	}
	AIL_close_3D_listener(m_listener);
	m_listener = nullptr;

	AIL_close_3D_provider(m_provider3D[m_selectedProvider].id);
	m_lastProvider = m_selectedProvider;

	m_selectedProvider = PROVIDER_ERROR;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MilesAudioManager::getSelectedProvider() const
{
	return m_selectedProvider;
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setSpeakerType( UnsignedInt speakerType )
{
	if (!isValidProvider()) {
		return;
	}

	AIL_set_3D_speaker_type( m_provider3D[m_selectedProvider].id, speakerType );
	m_selectedSpeakerType = speakerType;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MilesAudioManager::getSpeakerType()
{
	if (!isValidProvider()) {
		return 0;
	}

	return m_selectedSpeakerType;
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setHardwareAccelerated(Bool accel)
{
	// Extends
	Bool retEarly = (accel == m_hardwareAccel);
	AudioManager::setHardwareAccelerated(accel);

	if (retEarly) {
		return;
	}

	if (m_hardwareAccel) {
		for (Int i = 0; i < MAX_HW_PROVIDERS; ++i) {
			UnsignedInt providerNdx = TheAudio->getProviderIndex(TheAudio->getAudioSettings()->m_preferred3DProvider[i]);
			TheAudio->selectProvider(providerNdx);
			if (getSelectedProvider() == providerNdx) {
				return;
			}
		}
	}

	// set it false
	AudioManager::setHardwareAccelerated(FALSE);
	UnsignedInt providerNdx = TheAudio->getProviderIndex(TheAudio->getAudioSettings()->m_preferred3DProvider[MAX_HW_PROVIDERS]);
	TheAudio->selectProvider(providerNdx);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setSpeakerSurround(Bool surround)
{
	// Extends
	Bool retEarly = (surround == m_surroundSpeakers);
	AudioManager::setSpeakerSurround(surround);

	if (retEarly) {
		return;
	}

	UnsignedInt speakerType;
	if (m_surroundSpeakers) {
		speakerType = TheAudio->getAudioSettings()->m_defaultSpeakerType3D;
	} else {
		speakerType = TheAudio->getAudioSettings()->m_defaultSpeakerType2D;
	}

	TheAudio->setSpeakerType(speakerType);
}

//-------------------------------------------------------------------------------------------------
Real MilesAudioManager::getFileLengthMS( AsciiString strToLoad ) const
{
	if (strToLoad.isEmpty()) {
		return 0.0f;
	}

	// Load it as a stream to get the file info without actually opening the file.
	HSTREAM stream = AIL_open_stream(m_digitalHandle, strToLoad.str(), 0);
	if (!stream) {
		return 0.0f;
	}

	long retVal;
	AIL_stream_ms_position(stream, &retVal, nullptr);
	// Now close the stream
	AIL_close_stream(stream);

	return INT_TO_REAL(retVal);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setDeviceListenerPosition()
{
	if (m_listener) {
		AIL_set_3D_orientation(m_listener, m_listenerOrientation.x, m_listenerOrientation.y, m_listenerOrientation.z, 0, 0, -1);

		Real x = m_listenerPosition.x;
		Real y = m_listenerPosition.y;
		Real z = m_listenerPosition.z;
		AIL_set_3D_position( m_listener, x, y, z );
	}
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::buildProviderList()
{
   HPROENUM next = HPROENUM_FIRST;

	 char *name;
	 UnsignedInt index = 0;
	 while (index < MAXPROVIDERS && AIL_enumerate_3D_providers(&next, &m_provider3D[index].id, &name)) {
		 m_provider3D[index].name.set(name);	// set it to the AsciiString
		 ++index;
	 }

	 m_providerCount = index;
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::createListener()
{
	if (!(isOn(AudioAffect_Sound3D) && isValidProvider())) {
		return;
	}

	m_listener = AIL_open_3D_listener(m_provider3D[m_selectedProvider].id);
	// initial listener position will be (0, 0, 0)
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::initDelayFilter()
{
	if (m_delayFilter != nullptr) {
		return;
	}

	char* filterName;
	HPROENUM enumFLTs = HPROENUM_FIRST;
	HPROVIDER currentProvider;

	while (AIL_enumerate_filters(&enumFLTs, &currentProvider, &filterName )) {
		if (strcmp(filterName,"Mono Delay Filter") == 0) {
			m_delayFilter = currentProvider;
			break;
		}
	}
}

//-------------------------------------------------------------------------------------------------
Bool MilesAudioManager::isValidProvider()
{
	return (m_selectedProvider < m_providerCount);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::initSamplePools()
{
	if (!(isOn(AudioAffect_Sound3D) && isValidProvider())) {
		return;
	}

	m_availableSamples.reserve(getAudioSettings()->m_sampleCount2D);
	m_available3DSamples.reserve(getAudioSettings()->m_sampleCount3D);

	int i = 0;
	for (i = 0; i < getAudioSettings()->m_sampleCount2D; ++i) {
		HSAMPLE sample = AIL_allocate_sample_handle(m_digitalHandle);
		DEBUG_ASSERTCRASH(sample, ("Couldn't get %d 2D samples", i + 1));
		if (sample) {
			AIL_init_sample(sample);
			AIL_set_sample_user_data(sample, 0, i + 1);
			m_availableSamples.push_back(reinterpret_cast<AudioSample *>(sample));
			++m_num2DSamples;
		}
	}

	for (i = 0; i < getAudioSettings()->m_sampleCount3D; ++i) {
		H3DSAMPLE sample = AIL_allocate_3D_sample_handle(m_provider3D[m_selectedProvider].id);
		DEBUG_ASSERTCRASH(sample, ("Couldn't get %d 3D samples", i + 1));
		if (sample) {
			AIL_set_3D_user_data(sample, 0, i + 1);
			m_available3DSamples.push_back(reinterpret_cast<AudioSample3D *>(sample));
			++m_num3DSamples;
		}
	}

	// Streams are basically free, so we can just allocate the appropriate number
	m_numStreams = getAudioSettings()->m_streamCount;
}

//-------------------------------------------------------------------------------------------------
void *MilesAudioManager::getHandleForBink()
{
	if (m_binkHandle == nullptr) {
		PlayingAudio *playing = allocatePlayingAudio();
		playing->m_audioEventRTS.Assign_No_Add_Ref(newInstance(DynamicAudioEventRTS)("BinkHandle"));
		getInfoForAudioEvent(playing->m_audioEventRTS.Peek());
		playing->m_sample = getAvailable2DSample(playing->m_audioEventRTS.Peek());
		playing->m_type = PAT_Sample;

		if (!playing->m_sample) {
			stopPlayingAudio(playing);
			releasePlayingAudio(playing);
			return nullptr;
		}

		m_binkHandle = playing;
	}

	AILLPDIRECTSOUND lpDS;
	AIL_get_DirectSound_info(toMiles(m_binkHandle->m_sample), &lpDS, nullptr);
	return lpDS;
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::releaseHandleForBink()
{
	if (m_binkHandle) {
		stopPlayingAudio(m_binkHandle);
		releasePlayingAudio(m_binkHandle);
		m_binkHandle = nullptr;
	}
}

//-------------------------------------------------------------------------------------------------
Bool MilesAudioManager::decodeSampleFile( OpenAudioFile& file, Bool isPositional, const AsciiString& filename )
{
	AILSOUNDINFO soundInfo;
	AIL_WAV_info(file.m_file, &soundInfo);

	if (isPositional) {
		if (soundInfo.channels > 1) {
			DEBUG_CRASH(("Requested Positional Play of audio '%s', but it is in stereo.", filename.str()));
			return FALSE;
		}
	}

	if (soundInfo.format == WAVE_FORMAT_IMA_ADPCM) {
		void *decompressFileBuffer;
		U32 newFileSize;
		AIL_decompress_ADPCM(&soundInfo, &decompressFileBuffer, &newFileSize);
		delete [] static_cast<char *>(file.m_file);
		file.m_file = decompressFileBuffer;
		file.m_fileSize = newFileSize;
		file.m_decoded = TRUE;
		return TRUE;
	}

	if (soundInfo.format == WAVE_FORMAT_PCM) {
		return TRUE;
	}

	DEBUG_CRASH(("Unexpected compression type in '%s'", filename.str()));
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::freeDecodedSample( void *data )
{
	// Files read in via AIL_decompress_ADPCM must be freed with AIL_mem_free_lock.
	AIL_mem_free_lock(data);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::prepareSample( AudioSample *sample, const SampleSettings& settings )
{
	HSAMPLE milesSample = toMiles(sample);

	AIL_init_sample(milesSample);

	// Prep any sort of filtering, etc, here
	AIL_register_EOS_callback(milesSample, setSampleCompleted);

	// set the sample volume
	AIL_set_sample_volume_pan(milesSample, settings.m_volume, CENTER_PAN);

	// pitch shift
	AIL_set_sample_playback_rate(milesSample, REAL_TO_INT(AIL_sample_playback_rate(milesSample) * settings.m_pitch));

	// set up delay filter, if applicable
	if (settings.m_delay > 0.0f) {
		Real value;
		value = settings.m_delay;
		AIL_set_sample_processor(milesSample, DP_FILTER, m_delayFilter);
		AIL_set_filter_sample_preference(milesSample, "Mono Delay Time", &value);

		value = 0.0;
		AIL_set_filter_sample_preference(milesSample, "Mono Delay", &value);
		AIL_set_filter_sample_preference(milesSample, "Mono Delay Mix", &value);
	}
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::startSample( AudioSample *sample, const void *data )
{
	AIL_set_sample_file(toMiles(sample), data, 0);
	AIL_start_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::stopSample( AudioSample *sample )
{
	AIL_register_EOS_callback(toMiles(sample), nullptr);
	AIL_stop_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::pauseSample( AudioSample *sample )
{
	AIL_stop_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::resumeSample( AudioSample *sample )
{
	AIL_resume_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setSampleVolume( AudioSample *sample, Real volume )
{
	AIL_set_sample_volume_pan(toMiles(sample), volume, CENTER_PAN);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::releaseSample( AudioSample *sample )
{
	AIL_release_sample_handle(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::startSample( AudioSample3D *sample, const void *data, const Sample3DSettings& settings )
{
	H3DSAMPLE sample3D = toMiles(sample);

	AIL_set_3D_sample_file(sample3D, data);

	// Prep any sort of filtering, etc, here
	AIL_register_3D_EOS_callback(sample3D, set3DSampleCompleted);

	AIL_set_3D_sample_distances(sample3D, settings.m_minDistance, settings.m_maxDistance);
	setSamplePosition(sample, settings.m_position);

	// set the sample volume
	AIL_set_3D_sample_volume(sample3D, settings.m_volume);

	// pitch shift
	AIL_set_3D_sample_playback_rate(sample3D, REAL_TO_INT(AIL_3D_sample_playback_rate(sample3D) * settings.m_pitch));

	// Low pass filter
	if (settings.m_isOccluded) {
		AIL_set_3D_sample_occlusion(sample3D, settings.m_occlusion);
	}

	// Start playback
	AIL_start_3D_sample(sample3D);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::stopSample( AudioSample3D *sample )
{
	AIL_register_3D_EOS_callback(toMiles(sample), nullptr);
	AIL_stop_3D_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::pauseSample( AudioSample3D *sample )
{
	AIL_stop_3D_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::resumeSample( AudioSample3D *sample )
{
	AIL_resume_3D_sample(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setSampleVolume( AudioSample3D *sample, Real volume )
{
	AIL_set_3D_sample_volume(toMiles(sample), volume);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setSamplePosition( AudioSample3D *sample, const Coord3D& position )
{
	Real x = position.x;
	Real y = position.y;
	Real z = position.z;
	AIL_set_3D_position( toMiles(sample), x, y, z );
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::releaseSample( AudioSample3D *sample )
{
	AIL_release_3D_sample_handle(toMiles(sample));
}

//-------------------------------------------------------------------------------------------------
AudioStream *MilesAudioManager::openStream( const AsciiString& filename )
{
	return reinterpret_cast<AudioStream *>(AIL_open_stream(m_digitalHandle, filename.str(), 0));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::startStream( AudioStream *stream, Bool loopForever )
{
	// Force it to the beginning
	if (loopForever) {
		AIL_set_stream_loop_count(toMiles(stream), INFINITE_LOOP_COUNT);
	}

	AIL_register_stream_callback(toMiles(stream), setStreamCompleted);
	AIL_start_stream(toMiles(stream));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::pauseStream( AudioStream *stream )
{
	AIL_pause_stream(toMiles(stream), 1);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::resumeStream( AudioStream *stream )
{
	AIL_pause_stream(toMiles(stream), 0);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::setStreamVolume( AudioStream *stream, Real volume )
{
	AIL_set_stream_volume_pan(toMiles(stream), volume, CENTER_PAN);
}

//-------------------------------------------------------------------------------------------------
Int MilesAudioManager::getStreamCompletedLoopCount( const AudioStream *stream ) const
{
	return INFINITE_LOOP_COUNT - AIL_stream_loop_count(toMiles(const_cast<AudioStream *>(stream)));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::closeStream( AudioStream *stream )
{
	AIL_register_stream_callback(toMiles(stream), nullptr);
	AIL_close_stream(toMiles(stream));
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::playForcedAudio( const AsciiString& filename, Real volume )
{
	HAUDIO haud = AIL_quick_load_and_play(filename.str(), 1, 0);
	AIL_quick_set_volume(haud, volume, CENTER_PAN);
	m_audioForcePlayed.push_back(haud);
}

//-------------------------------------------------------------------------------------------------
void MilesAudioManager::stopForcedAudio()
{
	std::list<HAUDIO>::iterator hit;
	for (hit = m_audioForcePlayed.begin(); hit != m_audioForcePlayed.end(); ++hit) {
		if (*hit) {
			AIL_quick_unload(*hit);
		}
	}

	m_audioForcePlayed.clear();
}

#if defined(RTS_DEBUG)
//-------------------------------------------------------------------------------------------------
AsciiString MilesAudioManager::getDeviceName() const
{
	static char buffer[128] = { 0 };
	if (buffer[0] == 0) {
		AIL_MSS_version(buffer, 128);
	}

	AsciiString name("Miles Sound System version: ");
	name.concat(buffer);
	return name;
}

//-------------------------------------------------------------------------------------------------
Int MilesAudioManager::getDeviceLatency() const
{
	return AIL_get_timer_highest_delay();
}

//-------------------------------------------------------------------------------------------------
Int MilesAudioManager::getSampleChannel( AudioSample *sample ) const
{
	return (Int)AIL_sample_user_data(toMiles(sample), 0);
}

//-------------------------------------------------------------------------------------------------
Int MilesAudioManager::getSampleChannel( AudioSample3D *sample ) const
{
	return (Int)AIL_3D_user_data(toMiles(sample), 0);
}
#endif

//-------------------------------------------------------------------------------------------------
void AILCALLBACK setSampleCompleted( HSAMPLE sampleCompleted )
{
	TheAudio->notifyOfAudioCompletion(sampleCompleted, PAT_Sample);
}

//-------------------------------------------------------------------------------------------------
void AILCALLBACK set3DSampleCompleted( H3DSAMPLE sample3DCompleted )
{
	TheAudio->notifyOfAudioCompletion(sample3DCompleted, PAT_3DSample);
}

//-------------------------------------------------------------------------------------------------
void AILCALLBACK setStreamCompleted( HSTREAM streamCompleted )
{
	TheAudio->notifyOfAudioCompletion(streamCompleted, PAT_Stream);
}

//-------------------------------------------------------------------------------------------------
U32 AILCALLBACK streamingFileOpen(char const *fileName, void **file_handle)
{
#if defined(RTS_DEBUG)
	if (sizeof(U32) != sizeof(File*)) {
		RELEASE_CRASH(("streamingFileOpen - This function requires work in order to compile on non 32-bit platforms."));
	}
#endif

	(*file_handle) = (void *) TheFileSystem->openFile(fileName, File::READ | File::STREAMING);
	return ((*file_handle) != nullptr);
}

//-------------------------------------------------------------------------------------------------
void AILCALLBACK streamingFileClose(void *fileHandle)
{
	((File*) fileHandle)->close();
}

//-------------------------------------------------------------------------------------------------
S32 AILCALLBACK streamingFileSeek(void *fileHandle, S32 offset, U32 type)
{
	return ((File*) fileHandle)->seek(offset, (File::seekMode) type);
}

//-------------------------------------------------------------------------------------------------
U32 AILCALLBACK streamingFileRead(void *file_handle, void *buffer, U32 bytes)
{
	return ((File*) file_handle)->read(buffer, bytes);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
