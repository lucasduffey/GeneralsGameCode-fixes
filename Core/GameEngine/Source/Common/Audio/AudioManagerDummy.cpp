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

#include "PreRTS.h"

#include "Common/AudioManagerDummy.h"

//-------------------------------------------------------------------------------------------------
AudioManagerDummy::~AudioManagerDummy()
{
	removeAllAudioRequests();

	DEBUG_ASSERTCRASH(this == TheAudio, ("Umm..."));
	TheAudio = nullptr;
}

//-------------------------------------------------------------------------------------------------
void AudioManagerDummy::init()
{
	AudioManager::init();
	openDevice();
}

//-------------------------------------------------------------------------------------------------
void AudioManagerDummy::openDevice()
{
	DEBUG_LOG(("AudioManagerDummy::openDevice - sound is not available. The game runs without it."));
}

//-------------------------------------------------------------------------------------------------
void AudioManagerDummy::reset()
{
	AudioManager::reset();

	// The requests can point to the level specific infos, so they must go first.
	removeAllAudioRequests();
	removeLevelSpecificAudioEventInfos();
}

//-------------------------------------------------------------------------------------------------
void AudioManagerDummy::update()
{
	AudioManager::update();
	processRequestList();
}

//-------------------------------------------------------------------------------------------------
void AudioManagerDummy::processRequestList()
{
	removeAllAudioRequests();
}
