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

#pragma once

#include "GameClient/AppWindow.h"
#include "GameClient/Mouse.h"

#include <deque>

/** The mouse for the platforms without Win32. It gets its events from the window, see AppWindow.h. */
class StdMouse : public Mouse
{
public:
	StdMouse();
	virtual ~StdMouse() override;

	virtual void init() override;
	virtual void initCursorResources() override;
	virtual void draw() override;
	virtual void setCursor(MouseCursor cursor) override;
	virtual void setVisibility(Bool visible) override;

	/// Keep an event for the next update of the mouse.
	void addMove(const ICoord2D& pos);
	void addButton(AppWindow::MouseButton button, MouseButtonState state, const ICoord2D& pos);
	void addWheel(Int delta, const ICoord2D& pos);

protected:
	virtual void capture() override;
	virtual void releaseCapture() override;
	virtual UnsignedByte getMouseEvent(MouseIO *result, Bool flush) override;

private:
	AppWindow::Cursor* m_cursors[NUM_MOUSE_CURSORS][MAX_2D_CURSOR_DIRECTIONS]; ///< Null where the game has no file
	std::deque<MouseIO> m_waitingEvents;
	Int m_eventsThisUpdate;
};
