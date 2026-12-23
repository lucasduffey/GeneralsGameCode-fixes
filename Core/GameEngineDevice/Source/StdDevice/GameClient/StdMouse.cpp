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

#include "StdDevice/GameClient/StdMouse.h"

#include "Common/Debug.h"

void StdMouse::init()
{
	Mouse::init();
	DEBUG_LOG(("The mouse is not available on this platform yet"));
}

void StdMouse::initCursorResources()
{
}

// The window system draws the cursor itself. The game draws the text next to it.
void StdMouse::draw()
{
	drawCursorText();
	if (m_visible)
		drawTooltip();
}

void StdMouse::setCursor(MouseCursor cursor)
{
	Mouse::setCursor(cursor);
	m_currentCursor = cursor;
}

// The mouse only counts as captured after a call to onCursorCaptured, so without a window it never does.
void StdMouse::capture()
{
}

void StdMouse::releaseCapture()
{
}

UnsignedByte StdMouse::getMouseEvent(MouseIO *result, Bool flush)
{
	return MOUSE_NONE;
}
