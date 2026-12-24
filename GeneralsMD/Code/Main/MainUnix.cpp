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

// The entry point of the game on the platforms without Win32. WinMain.cpp has the one for Windows.

#include "Common/CommandLine.h"
#include "Common/CriticalSection.h"
#include "Common/Debug.h"
#include "Common/GameEngine.h"
#include "Common/GameMemory.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/version.h"
#include "GameClient/AppWindow.h"
#include "GameClient/ClientInstance.h"
#include "StdDevice/Common/StdGameEngine.h"
#include "BuildVersion.h"
#include "GeneratedVersion.h"

#include <signal.h>
#include <stdio.h>

const Char *g_strFile = "data\\Generals.str";
const Char *g_csfFile = "data\\%s\\Generals.csf";
const char *gAppPrefix = ""; /// So WB can have a different debug log file name.

// Necessary to allow memory managers and such to have useful critical sections
static CriticalSection critSec1, critSec2, critSec3, critSec4;

static void onQuitSignal(int)
{
	StdGameEngine::requestQuit();
}

// Ctrl+C and a normal kill shut the game down like a quit from the menu. The second signal ends it at once.
static void installQuitSignals()
{
	struct sigaction action = {};
	action.sa_handler = onQuitSignal;
	action.sa_flags = SA_RESETHAND | SA_RESTART;
	sigemptyset(&action.sa_mask);
	sigaction(SIGINT, &action, nullptr);
	sigaction(SIGTERM, &action, nullptr);
}

static Int runGame()
{
	// initialize the memory manager early
	initMemoryManager();

	// This also sets the working directory. It reads the arguments of the process, so main does not pass them on.
	CommandLine::parseCommandLineForStartup();

	TheVersion = NEW Version;
	TheVersion->setVersion(VERSION_MAJOR, VERSION_MINOR, VERSION_BUILDNUM, VERSION_LOCALBUILDNUM,
		AsciiString(VERSION_BUILDUSER), AsciiString(VERSION_BUILDLOC),
		AsciiString(__TIME__), AsciiString(__DATE__));

	Int exitcode = 1;
	if (rts::ClientInstance::initialize())
	{
		DEBUG_LOG(("CRC message is %d", GameMessage::MSG_LOGIC_CRC));

		installQuitSignals();

		if (TheGlobalData->m_headless
			|| AppWindow::open("Command and Conquer Generals", DEFAULT_DISPLAY_WIDTH, DEFAULT_DISPLAY_HEIGHT, TheGlobalData->m_windowed))
		{
			// run the game main loop
			exitcode = GameMain();
			AppWindow::close();
		}
		else
		{
			fprintf(stderr, "The game cannot open a window. Use -headless to run without one.\n");
		}
	}
	else
	{
		fprintf(stderr, "The game is already running.\n");
	}

	delete TheVersion;
	TheVersion = nullptr;

#ifdef MEMORYPOOL_DEBUG
	TheMemoryPoolFactory->debugMemoryReport(REPORT_POOLINFO | REPORT_POOL_OVERFLOW | REPORT_SIMPLE_LEAKS, 0, 0);
#endif
#if defined(RTS_DEBUG)
	TheMemoryPoolFactory->memoryPoolUsageReport("AAAMemStats");
#endif

	shutdownMemoryManager();
	return exitcode;
}

int main(int, char **)
{
	Int exitcode = 1;

	TheAsciiStringCriticalSection = &critSec1;
	TheUnicodeStringCriticalSection = &critSec2;
	TheDmaCriticalSection = &critSec3;
	TheMemoryPoolCriticalSection = &critSec4;

	try
	{
		exitcode = runGame();
	}
	catch (...)
	{
		// The engine reports its errors itself before it throws them this far.
	}

	TheAsciiStringCriticalSection = nullptr;
	TheUnicodeStringCriticalSection = nullptr;
	TheDmaCriticalSection = nullptr;
	TheMemoryPoolCriticalSection = nullptr;

	return exitcode;
}

GameEngine *CreateGameEngine()
{
	// The engine starts as inactive. The window activates it when it reports the focus.
	return NEW StdGameEngine;
}
