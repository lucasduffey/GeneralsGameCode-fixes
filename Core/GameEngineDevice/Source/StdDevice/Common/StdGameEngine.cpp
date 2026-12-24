/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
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

#include "StdDevice/Common/StdGameEngine.h"

#include "Common/AudioManagerDummy.h"
#include "Common/BIGFileSystem.h"
#include "Common/Debug.h"
#include "Common/GameMemory.h"
#include "StdDevice/Common/StdLocalFileSystem.h"
#include "W3DDevice/Common/W3DFunctionLexicon.h"
#include "W3DDevice/Common/W3DModuleFactory.h"
#include "W3DDevice/Common/W3DRadar.h"
#include "W3DDevice/Common/W3DThingFactory.h"
#include "W3DDevice/GameClient/W3DGameClient.h"
#include "W3DDevice/GameClient/W3DParticleSys.h"
#include "W3DDevice/GameLogic/W3DGameLogic.h"

#include <signal.h>

static volatile sig_atomic_t s_quitRequested = 0;

void StdGameEngine::requestQuit()
{
	s_quitRequested = 1;
}

void StdGameEngine::update()
{
	GameEngine::update();
	serviceWindowsOS();
}

// This is the only place where events of the window system enter the game. The engine calls it once for each update,
// and also while it loads a map or plays a movie, so it must handle all waiting events and return without a wait.
// There is no window yet, so there are no events. A window must do here what WndProc and Win32GameEngine::update do:
// - give key and mouse events to the keyboard and the mouse, which keep them until their next update
// - tell the engine, the keyboard, the mouse and the audio when the window gains or loses the focus
// - ask the player to quit when the window is closed
// - keep the network alive, but not the drawing, while the window is minimized
void StdGameEngine::serviceWindowsOS()
{
	if (s_quitRequested)
		setQuitting(TRUE);
}

GameLogic *StdGameEngine::createGameLogic()
{
	return NEW W3DGameLogic;
}

GameClient *StdGameEngine::createGameClient()
{
	return NEW W3DGameClient;
}

ModuleFactory *StdGameEngine::createModuleFactory()
{
	return NEW W3DModuleFactory;
}

ThingFactory *StdGameEngine::createThingFactory()
{
	return NEW W3DThingFactory;
}

FunctionLexicon *StdGameEngine::createFunctionLexicon()
{
	return NEW W3DFunctionLexicon;
}

LocalFileSystem *StdGameEngine::createLocalFileSystem()
{
	return NEW StdLocalFileSystem;
}

ArchiveFileSystem *StdGameEngine::createArchiveFileSystem()
{
	return NEW BIGFileSystem;
}

Radar *StdGameEngine::createRadar(Bool dummy)
{
	if (dummy)
		return NEW RadarDummy;
	return NEW W3DRadar;
}

AudioManager *StdGameEngine::createAudioManager(Bool)
{
	// There is no sound yet, so both cases get the stand-in.
	return NEW AudioManagerDummy;
}

ParticleSystemManager *StdGameEngine::createParticleSystemManager(Bool dummy)
{
	if (dummy)
		return NEW ParticleSystemManagerDummy;
	return NEW W3DParticleSystemManager;
}
