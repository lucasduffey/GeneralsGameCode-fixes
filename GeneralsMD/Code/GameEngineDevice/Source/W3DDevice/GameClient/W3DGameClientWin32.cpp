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

// The input and video devices of the game client on Windows.

#include "Common/GameMemory.h"
#include "W3DDevice/GameClient/W3DGameClient.h"
#include "W3DDevice/GameClient/W3DMouse.h"
#include "VideoDevice/Bink/BinkVideoPlayer.h"
#ifdef RTS_HAS_FFMPEG
#include "VideoDevice/FFmpeg/FFmpegVideoPlayer.h"
#endif
#include "Win32Device/GameClient/Win32DIKeyboard.h"
#include "Win32Device/GameClient/Win32Mouse.h"

extern Win32Mouse *TheWin32Mouse;

Keyboard *W3DGameClient::createKeyboard()
{
	return NEW DirectInputKeyboard;
}

Mouse *W3DGameClient::createMouse()
{
	Win32Mouse * mouse = NEW W3DMouse;
	TheWin32Mouse = mouse;   ///< global cheat for the WndProc()
	return mouse;
}

VideoPlayerInterface *W3DGameClient::createVideoPlayer()
{
#ifdef RTS_HAS_FFMPEG
	return NEW FFmpegVideoPlayer;
#else
	return NEW BinkVideoPlayer;
#endif
}
