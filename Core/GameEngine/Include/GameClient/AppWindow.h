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

#include "Common/UnicodeString.h"
#include "GameClient/CursorFile.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Mouse.h"

// The window of the game on the platforms without Win32, with the keyboard and the mouse that belong to it.
// The library behind it must stay out of this header. To replace it, write another AppWindow*.cpp.
// Call all functions from the main thread. They do nothing when the window is not open, as in a headless game.
namespace AppWindow
{

enum MouseButton CPP_11(: Int)
{
	MOUSE_BUTTON_LEFT,
	MOUSE_BUTTON_MIDDLE,
	MOUSE_BUTTON_RIGHT,
};

/// Receives the events of the window. All positions are in pixels of the display mode, see setDisplayMode.
class EventHandler
{
public:
	/// Does not report the repeats of a key that is held down.
	virtual void onKey(KeyDefType key, Bool down) = 0;

	/// Reports typed text as the user expects it from the keyboard layout. Only between startTextInput and stopTextInput.
	virtual void onText(const UnicodeString& text) = 0;

	virtual void onMouseMoved(const ICoord2D& pos) = 0;
	virtual void onMouseButton(MouseButton button, MouseButtonState state, const ICoord2D& pos) = 0;

	/// One notch of the wheel is MOUSE_WHEEL_DELTA. Positive is away from the user.
	virtual void onMouseWheel(Int delta, const ICoord2D& pos) = 0;
	virtual void onMouseLeft() = 0;

	virtual void onFocusChanged(Bool focused) = 0;

	/// The window has moved or has another size.
	virtual void onPlacementChanged() = 0;

	/// The user wants to close the window or to quit the program. The window stays open.
	virtual void onCloseRequested() = 0;

protected:
	~EventHandler() {}
};

/// Returns FALSE and logs the reason when the system cannot open a window.
Bool open(const Char* title, Int width, Int height, Bool windowed);
void close();
Bool isOpen();

/// Gives all waiting events to the handler and returns without a wait.
void processEvents(EventHandler& handler);

/// Sets the size of the picture of the game. In windowed mode the window gets this size.
/// Otherwise it fills the screen, and the picture is scaled to it.
void setDisplayMode(Int width, Int height, Bool windowed);

void setTitle(const UnicodeString& title);
void hide();
Bool isMinimized();

/// The object of the window library, for the renderer. Null when the window is not open.
void* getHandle();

/// Keeps the mouse inside the window. Returns FALSE when this is not possible.
Bool setMouseCaptured(Bool captured);
void setCursorVisible(Bool visible);

/// A cursor that the system draws and animates by itself. Destroy all cursors before the window closes.
struct Cursor;

/// Returns null and logs the reason when the system cannot show the cursor. All images must have the same size.
Cursor* createCursor(const CursorAnimation& animation);
void destroyCursor(Cursor* cursor);

/// Null is the arrow of the system.
void setCursor(Cursor* cursor);

Bool isCapsLockOn();

/// The area is where the text appears. The system shows its list of candidates for Asian text next to it.
void startTextInput(const IRegion2D& area);
void stopTextInput();

/// Shows a message and waits until the user closes it. Returns FALSE when that is not possible.
Bool showErrorMessage(const UnicodeString& title, const UnicodeString& text);

} // namespace AppWindow
