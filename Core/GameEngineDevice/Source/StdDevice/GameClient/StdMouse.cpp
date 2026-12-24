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

#include "Common/file.h"
#include "Common/FileSystem.h"
#include "Common/GlobalData.h"
#include "StdDevice/GameClient/StdMouse.h"

#include <algorithm>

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

static AppWindow::Cursor* loadCursor(const AsciiString& path)
{
	File* file = TheFileSystem->openFile(path.str(), File::READ | File::BINARY);
	if (file == nullptr)
		return nullptr;

	const Int size = file->size();
	const char* data = file->readEntireAndClose();
	CursorAnimation animation;
	const Bool isValid = readCursorFile(data, size, animation);
	delete[] data;

	if (!isValid)
	{
		DEBUG_LOG(("StdMouse - cannot read the cursor '%s'", path.str()));
		return nullptr;
	}
	return AppWindow::createCursor(animation);
}

StdMouse::StdMouse()
	: m_cursors()
	, m_eventsThisUpdate(0)
{
}

StdMouse::~StdMouse()
{
	for (Int cursor = 0; cursor < NUM_MOUSE_CURSORS; ++cursor)
	{
		for (Int direction = 0; direction < MAX_2D_CURSOR_DIRECTIONS; ++direction)
			AppWindow::destroyCursor(m_cursors[cursor][direction]);
	}
}

void StdMouse::init()
{
	Mouse::init();

	// The window reports positions and not distances.
	m_inputMovesAbsolute = TRUE;
}

// Uses the same files as Win32Mouse. A cursor without a file is the arrow of the system.
void StdMouse::initCursorResources()
{
	for (Int cursor = FIRST_CURSOR; cursor < NUM_MOUSE_CURSORS; ++cursor)
	{
		const CursorInfo& info = m_cursorInfo[cursor];
		if (info.textureName.isEmpty())
			continue;

		const Int directions = std::min(info.numDirections, MAX_2D_CURSOR_DIRECTIONS);
		for (Int direction = 0; direction < directions; ++direction)
		{
			if (m_cursors[cursor][direction] != nullptr)
				continue;

			AsciiString path;
			if (info.numDirections > 1)
				path.format("Data\\Cursors\\%s%d.ANI", info.textureName.str(), direction);
			else
				path.format("Data\\Cursors\\%s.ANI", info.textureName.str());

			// A mod can replace a cursor.
			if (TheGlobalData->m_modDir.isNotEmpty())
			{
				AsciiString modPath = TheGlobalData->m_modDir;
				modPath.concat(path);
				m_cursors[cursor][direction] = loadCursor(modPath);
			}

			if (m_cursors[cursor][direction] == nullptr)
				m_cursors[cursor][direction] = loadCursor(path);

			if (m_cursors[cursor][direction] == nullptr)
				DEBUG_LOG(("StdMouse - no cursor '%s'", path.str()));
		}
	}
}

// The window system draws the cursor itself. The game draws the text next to it.
void StdMouse::draw()
{
	// The direction of the cursor follows the scrolling.
	StdMouse::setCursor(getMouseCursor());

	drawCursorText();
	if (m_visible)
		drawTooltip();
}

void StdMouse::setCursor(MouseCursor cursor)
{
	Mouse::setCursor(cursor);
	m_currentCursor = cursor;

	const Bool isVisible = cursor != NONE && m_visible;
	if (isVisible)
		AppWindow::setCursor(m_cursors[cursor][std::min(getCursorDirection(cursor), MAX_2D_CURSOR_DIRECTIONS - 1)]);
	AppWindow::setCursorVisible(isVisible);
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
