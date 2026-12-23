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

#include "W3DDevice/GameClient/W3DWaterTracksInput.h"

extern HWND ApplicationHWnd; ///< our application window handle

namespace WaterTracksInput
{

static int getVirtualKey(Key key)
{
	switch (key)
	{
	case KEY_TOGGLE_EDITOR:
		return VK_F5;
	case KEY_ADD_POINT:
		return VK_F6;
	case KEY_SAVE_TRACKS:
		return VK_F7;
	case KEY_LOAD_TRACKS:
		return VK_F8;
	case KEY_DELETE_TRACK:
		return VK_DELETE;
	case KEY_CHANGE_TYPE:
		return VK_INSERT;
	}
	return 0;
}

Bool isKeyPressed(Key key)
{
	return (::GetAsyncKeyState(getVirtualKey(key)) & 0x8001) != 0;
}

Bool getMousePosition(ICoord2D* position)
{
	POINT point;
	if (!::GetCursorPos(&point))
		return FALSE;

	::ScreenToClient(ApplicationHWnd, &point);
	position->x = point.x;
	position->y = point.y;
	return TRUE;
}

} // namespace WaterTracksInput
