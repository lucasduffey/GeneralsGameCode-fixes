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

static MouseIO makeEvent(const ICoord2D& pos)
{
	MouseIO event = {};
	event.pos = pos;
	event.time = timeGetTime();
	event.leftState = MBS_None;
	event.middleState = MBS_None;
	event.rightState = MBS_None;
	return event;
}

StdMouse::StdMouse()
	: m_eventsThisUpdate(0)
{
}

void StdMouse::init()
{
	Mouse::init();

	// The window reports positions and not distances.
	m_inputMovesAbsolute = TRUE;
}

// TheSuperHackers @todo Load the animated cursors of the game. Until then the cursor is the arrow of the system.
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
	AppWindow::setCursorVisible(cursor != NONE && m_visible);
}

void StdMouse::setVisibility(Bool visible)
{
	Mouse::setVisibility(visible);
	StdMouse::setCursor(getMouseCursor());
}

void StdMouse::addMove(const ICoord2D& pos)
{
	m_waitingEvents.push_back(makeEvent(pos));
}

void StdMouse::addButton(AppWindow::MouseButton button, MouseButtonState state, const ICoord2D& pos)
{
	MouseIO event = makeEvent(pos);
	switch (button)
	{
	case AppWindow::MOUSE_BUTTON_LEFT: event.leftState = state; break;
	case AppWindow::MOUSE_BUTTON_MIDDLE: event.middleState = state; break;
	case AppWindow::MOUSE_BUTTON_RIGHT: event.rightState = state; break;
	}
	m_waitingEvents.push_back(event);
}

void StdMouse::addWheel(Int delta, const ICoord2D& pos)
{
	MouseIO event = makeEvent(pos);
	event.wheelPos = delta;
	m_waitingEvents.push_back(event);
}

void StdMouse::capture()
{
	if (AppWindow::setMouseCaptured(TRUE))
		onCursorCaptured(TRUE);
}

void StdMouse::releaseCapture()
{
	if (AppWindow::setMouseCaptured(FALSE))
		onCursorCaptured(FALSE);
}

UnsignedByte StdMouse::getMouseEvent(MouseIO *result, Bool flush)
{
	// The mouse drops the last event when its list is full, so other events wait for the next update.
	if (m_waitingEvents.empty() || m_eventsThisUpdate >= NUM_MOUSE_EVENTS - 1)
	{
		m_eventsThisUpdate = 0;
		return MOUSE_NONE;
	}

	*result = m_waitingEvents.front();
	m_waitingEvents.pop_front();
	++m_eventsThisUpdate;
	return MOUSE_OK;
}
