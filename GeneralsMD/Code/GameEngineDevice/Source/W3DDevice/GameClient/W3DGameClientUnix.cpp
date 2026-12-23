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

// The input and video devices of the game client on the platforms without Win32.

#include "Common/Debug.h"
#include "Common/GameMemory.h"
#include "GameClient/VideoPlayer.h"
#include "StdDevice/GameClient/StdKeyboard.h"
#include "StdDevice/GameClient/StdMouse.h"
#include "W3DDevice/GameClient/W3DGameClient.h"

Keyboard *W3DGameClient::createKeyboard()
{
	return NEW StdKeyboard;
}

Mouse *W3DGameClient::createMouse()
{
	return NEW StdMouse;
}

VideoPlayerInterface *W3DGameClient::createVideoPlayer()
{
	// Bink exists for Windows only. This player knows the list of the movies but cannot open one, so they are skipped.
	DEBUG_LOG(("Movies are not available on this platform yet"));
	return NEW NullVideoPlayer;
}
