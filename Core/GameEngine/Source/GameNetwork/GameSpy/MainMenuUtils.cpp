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

///////////////////////////////////////////////////////////////////////////////////////
// FILE: MainMenuUtils.cpp
// Author: Matthew D. Campbell, Sept 2002
// Description: GameSpy pre-online config/MOTD fetch, stats utils
///////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

//#include "Common/Registry.h"
#include "Common/UserPreferences.h"
#include "Common/version.h"
#include "GameClient/GameText.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Shell.h"
#include "GameLogic/ScriptEngine.h"

#include "GameClient/ShellHooks.h"

#include "gamespy/ghttp/ghttp.h"

#include "GameNetwork/GameSpy/BuddyThread.h"
#include "GameNetwork/GameSpy/MainMenuUtils.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/PeerThread.h"

#include "WWDownload/urlBuilder.h"


///////////////////////////////////////////////////////////////////////////////////////

static Bool checkingBeforeGameSpy = FALSE;
static Int checksLeftBeforeOnline = 0;
static Int timeThroughOnline = 0; // used to avoid having old callbacks cause problems
static Bool cantConnectBeforeOnline = FALSE;

static char *MOTDBuffer = nullptr;
static char *configBuffer = nullptr;
GameWindow *onlineCancelWindow = nullptr;

///////////////////////////////////////////////////////////////////////////////////////

static void startOnline();

///////////////////////////////////////////////////////////////////////////////////////

// TheSuperHackers @security The in-game patch check and patch download are removed.
// Going online never contacts the patch server for a patch list and never downloads
// or queues a patch. Only the GameSpy config and MOTD are fetched before going online.

// the config could not be fetched, so we cannot go online
static void cantConnectBeforeOnlineCallback()
{
	// go back to normal
	HandleCanceledDownload();
}

///////////////////////////////////////////////////////////////////////////////////////

static void startOnline()
{
	checkingBeforeGameSpy = FALSE;

	DEBUG_ASSERTCRASH(checksLeftBeforeOnline==0, ("starting online with pending callbacks"));
	if (onlineCancelWindow)
	{
		TheWindowManager->winDestroy(onlineCancelWindow);
		onlineCancelWindow = nullptr;
	}

	if (cantConnectBeforeOnline)
	{
		MessageBoxOk(TheGameText->fetch("GUI:CannotConnectToServservTitle"),
			TheGameText->fetch("GUI:CannotConnectToServserv"),
			cantConnectBeforeOnlineCallback);
		return;
	}

	TheScriptEngine->signalUIInteract(TheShellHookNames[SHELL_SCRIPT_HOOK_MAIN_MENU_ONLINE_SELECTED]);

	DEBUG_ASSERTCRASH( !TheGameSpyBuddyMessageQueue, ("TheGameSpyBuddyMessageQueue exists!") );
	DEBUG_ASSERTCRASH( !TheGameSpyPeerMessageQueue, ("TheGameSpyPeerMessageQueue exists!") );
	DEBUG_ASSERTCRASH( !TheGameSpyInfo, ("TheGameSpyInfo exists!") );
	SetUpGameSpy(MOTDBuffer, configBuffer);

	delete[] MOTDBuffer;
	MOTDBuffer = nullptr;

	delete[] configBuffer;
	configBuffer = nullptr;

#ifdef ALLOW_NON_PROFILED_LOGIN
	UserPreferences pref;
	pref.load("GameSpyLogin.ini");
	UserPreferences::const_iterator it = pref.find("useProfiles");
	if (it != pref.end() && it->second.compareNoCase("yes") == 0)
#endif // ALLOW_NON_PROFILED_LOGIN
		TheShell->push( "Menus/GameSpyLoginProfile.wnd" );
#ifdef ALLOW_NON_PROFILED_LOGIN
	else
		TheShell->push( "Menus/GameSpyLoginQuick.wnd" );
#endif // ALLOW_NON_PROFILED_LOGIN
}

///////////////////////////////////////////////////////////////////////////////////////

static GHTTPBool motdCallback( GHTTPRequest request, GHTTPResult result,
															char * buffer, GHTTPByteCount bufferLen, void * param )
{
	Int run = (Int)(intptr_t)param;
	if (run != timeThroughOnline)
	{
		DEBUG_CRASH(("Old callback being called!"));
		return GHTTPTrue;
	}

	delete[] MOTDBuffer;
	MOTDBuffer = nullptr;

	// TheSuperHackers @bugfix A failed or empty MOTD reply has no buffer to copy, and
	// bufferLen 0 would write before the allocation. Go online without a MOTD instead.
	if (result == GHTTPSuccess && buffer && bufferLen > 0)
	{
		MOTDBuffer = NEW char[bufferLen];
		memcpy(MOTDBuffer, buffer, bufferLen);
		MOTDBuffer[bufferLen-1] = 0;
	}

	--checksLeftBeforeOnline;
	DEBUG_ASSERTCRASH(checksLeftBeforeOnline>=0, ("Too many callbacks"));
	if (onlineCancelWindow && !checksLeftBeforeOnline)
	{
		TheWindowManager->winDestroy(onlineCancelWindow);
		onlineCancelWindow = nullptr;
	}

	DEBUG_LOG(("------- Got MOTD before going online -------"));
	DEBUG_LOG(("%s", (MOTDBuffer)?MOTDBuffer:""));
	DEBUG_LOG(("--------------------------------------------"));

	if (!checksLeftBeforeOnline)
		startOnline();

	return GHTTPTrue;
}

///////////////////////////////////////////////////////////////////////////////////////

static GHTTPBool configCallback( GHTTPRequest request, GHTTPResult result,
																char * buffer, GHTTPByteCount bufferLen, void * param )
{
	Int run = (Int)(intptr_t)param;
	if (run != timeThroughOnline)
	{
		DEBUG_CRASH(("Old callback being called!"));
		return GHTTPTrue;
	}

	delete[] configBuffer;
	configBuffer = nullptr;

	if (result != GHTTPSuccess || bufferLen < 100)
	{
		if (!checkingBeforeGameSpy)
			return GHTTPTrue;
		--checksLeftBeforeOnline;
		if (onlineCancelWindow && !checksLeftBeforeOnline)
		{
			TheWindowManager->winDestroy(onlineCancelWindow);
			onlineCancelWindow = nullptr;
		}
		cantConnectBeforeOnline = TRUE;
		if (!checksLeftBeforeOnline)
		{
			startOnline();
		}
		return GHTTPTrue;
	}

	configBuffer = NEW char[bufferLen];
	memcpy(configBuffer, buffer, bufferLen);
	configBuffer[bufferLen-1] = 0;

	AsciiString fname;
	fname.format("%sGeneralsOnline\\Config.txt", TheGlobalData->getPath_UserData().str());
	FILE *fp = fopen(fname.str(), "wb");
	if (fp)
	{
		fwrite(configBuffer, bufferLen, 1, fp);
		fclose(fp);
	}

	--checksLeftBeforeOnline;
	DEBUG_ASSERTCRASH(checksLeftBeforeOnline>=0, ("Too many callbacks"));
	if (onlineCancelWindow && !checksLeftBeforeOnline)
	{
		TheWindowManager->winDestroy(onlineCancelWindow);
		onlineCancelWindow = nullptr;
	}

	DEBUG_LOG(("Got Config before going online"));

	if (!checksLeftBeforeOnline)
		startOnline();

	return GHTTPTrue;
}

///////////////////////////////////////////////////////////////////////////////////////

static GHTTPBool configHeadCallback( GHTTPRequest request, GHTTPResult result,
																		char * buffer, GHTTPByteCount bufferLen, void * param )
{
	Int run = (Int)(intptr_t)param;
	if (run != timeThroughOnline)
	{
		DEBUG_CRASH(("Old callback being called!"));
		return GHTTPTrue;
	}

	DEBUG_LOG(("HTTP head resp: res=%d, len=%d, buf=[%s]", result, bufferLen, buffer));

	if (result == GHTTPSuccess)
	{
		DEBUG_LOG(("Headers are [%s]", ghttpGetHeaders( request )));

		AsciiString headers(ghttpGetHeaders( request ));
		AsciiString line;
		while (headers.nextToken(&line, "\n\r"))
		{
			AsciiString key, val;
			line.nextToken(&key, ": ");
			line.nextToken(&val, ": \r\n");

			if (key.compare("Content-Length") == 0 && val.isNotEmpty())
			{
				Int serverLen = atoi(val.str());
				Int fileLen = 0;
				AsciiString fname;
				fname.format("%sGeneralsOnline\\Config.txt", TheGlobalData->getPath_UserData().str());
				FILE *fp = fopen(fname.str(), "rb");
				if (fp)
				{
					fseek(fp, 0, SEEK_END);
					fileLen = ftell(fp);
					fclose(fp);
				}

				// TheSuperHackers @bugfix An empty cached config has nothing to read back.
				if (serverLen == fileLen && fileLen > 0)
				{
					// we don't need to download the MOTD again
					--checksLeftBeforeOnline;
					DEBUG_ASSERTCRASH(checksLeftBeforeOnline>=0, ("Too many callbacks"));
					if (onlineCancelWindow && !checksLeftBeforeOnline)
					{
						TheWindowManager->winDestroy(onlineCancelWindow);
						onlineCancelWindow = nullptr;
					}

					delete[] configBuffer;
					configBuffer = nullptr;

					AsciiString fname;
					fname.format("%sGeneralsOnline\\Config.txt", TheGlobalData->getPath_UserData().str());
					FILE *fp = fopen(fname.str(), "rb");
					if (fp)
					{
						configBuffer = NEW char[fileLen];
						fread(configBuffer, fileLen, 1, fp);
						configBuffer[fileLen-1] = 0;
						fclose(fp);

						DEBUG_LOG(("Got Config before going online"));

						if (!checksLeftBeforeOnline)
							startOnline();

						return GHTTPTrue;
					}
				}
			}
		}
	}

	// we need to download the MOTD again
	std::string gameURL, mapURL;
	std::string configURL, motdURL;
	FormatURLFromRegistry(gameURL, mapURL, configURL, motdURL);
	ghttpGet( configURL.c_str(), GHTTPFalse, configCallback, param );

	return GHTTPTrue;
}

///////////////////////////////////////////////////////////////////////////////////////

void CancelOnlineChecksCallbackAndReopenDropdown()
{
	HandleCanceledDownload();
	CancelOnlineChecksCallback();
}

void CancelOnlineChecksCallback()
{
	HandleCanceledDownload(FALSE); // don't dropdown
	checkingBeforeGameSpy = FALSE;
	checksLeftBeforeOnline = 0;
	if (onlineCancelWindow)
	{
		TheWindowManager->winDestroy(onlineCancelWindow);
		onlineCancelWindow = nullptr;
	}

	delete[] MOTDBuffer;
	MOTDBuffer = nullptr;

	delete[] configBuffer;
	configBuffer = nullptr;
}

///////////////////////////////////////////////////////////////////////////////////////

static GHTTPBool overallStatsCallback( GHTTPRequest request, GHTTPResult result, char * buffer, GHTTPByteCount bufferLen, void * param )
{
	DEBUG_LOG(("overallStatsCallback() - Result=%d, len=%d", result, bufferLen));
	if (result != GHTTPSuccess)
	{
		return GHTTPTrue;
	}

#if RTS_GENERALS
	OverallStats USA, China, GLA;
	AsciiString message = buffer;

	Int state = STATS_MAX; // STATS_MAX == none
	AsciiString line;
	OverallStats *stats = nullptr;
	while (message.nextToken(&line, "\n"))
	{
		line.trim();
		line.toLower();
		if (strstr(line.str(), "today"))
		{
			state = STATS_TODAY;
		}
		else if (strstr(line.str(), "yesterday"))
		{
			state = STATS_YESTERDAY;
		}
		else if (strstr(line.str(), "all time"))
		{
			state = STATS_ALLTIME;
		}
		else if (strstr(line.str(), "last week"))
		{
			state = STATS_LASTWEEK;
		}
		else if (state != STATS_MAX && strstr(line.str(), "usa"))
		{
			stats = &USA;
		}
		else if (state != STATS_MAX && strstr(line.str(), "china"))
		{
			stats = &China;
		}
		else if (state != STATS_MAX && strstr(line.str(), "gla"))
		{
			stats = &GLA;
		}

		if (stats)
		{
			AsciiString totalLine, winsLine, lossesLine;
			message.nextToken(&totalLine, "\n");
			message.nextToken(&winsLine, "\n");
			message.nextToken(&lossesLine, "\n");
			while (totalLine.isNotEmpty() && !isdigit(totalLine.getCharAt(0)))
			{
				totalLine = totalLine.str()+1;
			}
			while (winsLine.isNotEmpty() && !isdigit(winsLine.getCharAt(0)))
			{
				winsLine = winsLine.str()+1;
			}
			while (lossesLine.isNotEmpty() && !isdigit(lossesLine.getCharAt(0)))
			{
				lossesLine = lossesLine.str()+1;
			}
			if (totalLine.isNotEmpty() && winsLine.isNotEmpty() && lossesLine.isNotEmpty())
			{
				stats->wins[state] = atoi(winsLine.str());
				stats->losses[state] = atoi(lossesLine.str());
			}

			stats = nullptr;
		}
	}

	HandleOverallStats(USA, China, GLA);
#elif RTS_ZEROHOUR
	HandleOverallStats( buffer, bufferLen );
#endif

	return GHTTPTrue;
}

///////////////////////////////////////////////////////////////////////////////////////

static GHTTPBool numPlayersOnlineCallback( GHTTPRequest request, GHTTPResult result, char * buffer, GHTTPByteCount bufferLen, void * param )
{
	DEBUG_LOG(("numPlayersOnlineCallback() - Result=%d, buffer=[%s], len=%d", result, buffer, bufferLen));
	if (result != GHTTPSuccess)
	{
		return GHTTPTrue;
	}

	AsciiString message = buffer;
	message.trim();
	const char *s = message.reverseFind('\\');
	if (!s)
	{
		return GHTTPTrue;
	}

	if (*s == '\\')
		++s;

	DEBUG_LOG(("Message was '%s', trimmed to '%s'=%d", buffer, s, atoi(s)));
	HandleNumPlayersOnline(atoi(s));

	return GHTTPTrue;
}

///////////////////////////////////////////////////////////////////////////////////////

void CheckOverallStats()
{
#if RTS_GENERALS
	const char *const url = "http://gamestats.gamespy.com/ccgenerals/display.html";
#elif RTS_ZEROHOUR
	const char *const url = "http://gamestats.gamespy.com/ccgenzh/display.html";
#endif
	ghttpGet(url, GHTTPFalse, overallStatsCallback, nullptr);
}

///////////////////////////////////////////////////////////////////////////////////////

void CheckNumPlayersOnline()
{
#if RTS_GENERALS
	const char *const url = "http://launch.gamespyarcade.com/software/launch/arcadecount2.dll?svcname=ccgenerals";
#elif RTS_ZEROHOUR
	const char *const url = "http://launch.gamespyarcade.com/software/launch/arcadecount2.dll?svcname=ccgenzh";
#endif
	ghttpGet(url, GHTTPFalse, numPlayersOnlineCallback, nullptr);
}

///////////////////////////////////////////////////////////////////////////////////////

// GameSpy's HTTP SDK has had at least 1 crash bug, so we're going to just bail and
// never try again if they crash us.  We won't be able to get back online again (we'll
// time out) but at least we'll live.
static Bool isHttpOk = TRUE;

void HTTPThinkWrapper()
{
	if (isHttpOk)
	{
		try
		{
			ghttpThink();
		}
		catch (...)
		{
			isHttpOk = FALSE; // we can't abort the login, since we might be done with the
												// required checks and are fetching extras.  If it is a required
												// check, we'll time out normally.
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////

void StartOnlineChecks()
{
	checkingBeforeGameSpy = TRUE;
	cantConnectBeforeOnline = FALSE;
	timeThroughOnline++;
	checksLeftBeforeOnline = 2;

	onlineCancelWindow = MessageBoxCancel(TheGameText->fetch("GUI:CheckingForPatches"),
		TheGameText->fetch("GUI:CheckingForPatches"), CancelOnlineChecksCallbackAndReopenDropdown);

	std::string gameURL, mapURL;
	std::string configURL, motdURL;

	FormatURLFromRegistry(gameURL, mapURL, configURL, motdURL);

	// gameURL and mapURL are the patch list URLs; they are not fetched any more
	DEBUG_LOG(("Config: [%s]", configURL.c_str()));
	DEBUG_LOG(("MOTD: [%s]", motdURL.c_str()));
	ghttpHead(configURL.c_str(), GHTTPFalse, configHeadCallback, (void *)(intptr_t)timeThroughOnline);
	ghttpGet(motdURL.c_str(), GHTTPFalse, motdCallback, (void *)(intptr_t)timeThroughOnline);

	// check total game stats
	CheckOverallStats();

	// check the users online
	CheckNumPlayersOnline();
}

///////////////////////////////////////////////////////////////////////////////////////
