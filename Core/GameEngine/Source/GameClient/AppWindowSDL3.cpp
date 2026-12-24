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

#include "PreRTS.h"

#include "GameClient/AppWindow.h"

#include <ICU/utf8.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <string>
#include <vector>

// This is the only file of the engine that uses SDL.
namespace AppWindow
{

static SDL_Window* s_window = nullptr;
static Int s_displayWidth = 0;
static Int s_displayHeight = 0;
static Bool s_windowed = TRUE;

static std::string toUtf8(const UnicodeString& text)
{
	const size_t length = text.getLength();
	std::string result(Wide_To_Utf8_Len(text.str(), length), '\0');
	Wide_To_Utf8(&result[0], result.size(), text.str(), length);
	return result;
}

static UnicodeString fromUtf8(const char* text)
{
	const size_t length = strlen(text);
	const size_t wideLength = Utf8_To_Wide_Len(text, length);
	if (wideLength == UTF8_INVALID)
		return UnicodeString::TheEmptyString;

	std::vector<WideChar> wide(wideLength + 1);
	Utf8_To_Wide(wide.data(), wide.size(), text, length);
	return UnicodeString(wide.data());
}

// SDL names a key by its place on the keyboard, and so does the game. The user sees the letters of the own layout only
// in typed text, as on Windows.
static KeyDefType toGameKey(SDL_Scancode scancode)
{
	switch (scancode)
	{
	case SDL_SCANCODE_A: return KEY_A;
	case SDL_SCANCODE_B: return KEY_B;
	case SDL_SCANCODE_C: return KEY_C;
	case SDL_SCANCODE_D: return KEY_D;
	case SDL_SCANCODE_E: return KEY_E;
	case SDL_SCANCODE_F: return KEY_F;
	case SDL_SCANCODE_G: return KEY_G;
	case SDL_SCANCODE_H: return KEY_H;
	case SDL_SCANCODE_I: return KEY_I;
	case SDL_SCANCODE_J: return KEY_J;
	case SDL_SCANCODE_K: return KEY_K;
	case SDL_SCANCODE_L: return KEY_L;
	case SDL_SCANCODE_M: return KEY_M;
	case SDL_SCANCODE_N: return KEY_N;
	case SDL_SCANCODE_O: return KEY_O;
	case SDL_SCANCODE_P: return KEY_P;
	case SDL_SCANCODE_Q: return KEY_Q;
	case SDL_SCANCODE_R: return KEY_R;
	case SDL_SCANCODE_S: return KEY_S;
	case SDL_SCANCODE_T: return KEY_T;
	case SDL_SCANCODE_U: return KEY_U;
	case SDL_SCANCODE_V: return KEY_V;
	case SDL_SCANCODE_W: return KEY_W;
	case SDL_SCANCODE_X: return KEY_X;
	case SDL_SCANCODE_Y: return KEY_Y;
	case SDL_SCANCODE_Z: return KEY_Z;

	case SDL_SCANCODE_1: return KEY_1;
	case SDL_SCANCODE_2: return KEY_2;
	case SDL_SCANCODE_3: return KEY_3;
	case SDL_SCANCODE_4: return KEY_4;
	case SDL_SCANCODE_5: return KEY_5;
	case SDL_SCANCODE_6: return KEY_6;
	case SDL_SCANCODE_7: return KEY_7;
	case SDL_SCANCODE_8: return KEY_8;
	case SDL_SCANCODE_9: return KEY_9;
	case SDL_SCANCODE_0: return KEY_0;

	case SDL_SCANCODE_RETURN: return KEY_ENTER;
	case SDL_SCANCODE_ESCAPE: return KEY_ESC;
	case SDL_SCANCODE_BACKSPACE: return KEY_BACKSPACE;
	case SDL_SCANCODE_TAB: return KEY_TAB;
	case SDL_SCANCODE_SPACE: return KEY_SPACE;
	case SDL_SCANCODE_MINUS: return KEY_MINUS;
	case SDL_SCANCODE_EQUALS: return KEY_EQUAL;
	case SDL_SCANCODE_LEFTBRACKET: return KEY_LBRACKET;
	case SDL_SCANCODE_RIGHTBRACKET: return KEY_RBRACKET;
	case SDL_SCANCODE_BACKSLASH: return KEY_BACKSLASH;
	case SDL_SCANCODE_NONUSHASH: return KEY_BACKSLASH;
	case SDL_SCANCODE_SEMICOLON: return KEY_SEMICOLON;
	case SDL_SCANCODE_APOSTROPHE: return KEY_APOSTROPHE;
	case SDL_SCANCODE_GRAVE: return KEY_TICK;
	case SDL_SCANCODE_COMMA: return KEY_COMMA;
	case SDL_SCANCODE_PERIOD: return KEY_PERIOD;
	case SDL_SCANCODE_SLASH: return KEY_SLASH;
	case SDL_SCANCODE_NONUSBACKSLASH: return KEY_102;

	case SDL_SCANCODE_F1: return KEY_F1;
	case SDL_SCANCODE_F2: return KEY_F2;
	case SDL_SCANCODE_F3: return KEY_F3;
	case SDL_SCANCODE_F4: return KEY_F4;
	case SDL_SCANCODE_F5: return KEY_F5;
	case SDL_SCANCODE_F6: return KEY_F6;
	case SDL_SCANCODE_F7: return KEY_F7;
	case SDL_SCANCODE_F8: return KEY_F8;
	case SDL_SCANCODE_F9: return KEY_F9;
	case SDL_SCANCODE_F10: return KEY_F10;
	case SDL_SCANCODE_F11: return KEY_F11;
	case SDL_SCANCODE_F12: return KEY_F12;

	case SDL_SCANCODE_PRINTSCREEN: return KEY_SYSREQ;
	case SDL_SCANCODE_CAPSLOCK: return KEY_CAPS;
	case SDL_SCANCODE_NUMLOCKCLEAR: return KEY_NUM;
	case SDL_SCANCODE_SCROLLLOCK: return KEY_SCROLL;
	case SDL_SCANCODE_LCTRL: return KEY_LCTRL;
	case SDL_SCANCODE_RCTRL: return KEY_RCTRL;
	case SDL_SCANCODE_LSHIFT: return KEY_LSHIFT;
	case SDL_SCANCODE_RSHIFT: return KEY_RSHIFT;
	case SDL_SCANCODE_LALT: return KEY_LALT;
	case SDL_SCANCODE_RALT: return KEY_RALT;

	case SDL_SCANCODE_UP: return KEY_UP;
	case SDL_SCANCODE_DOWN: return KEY_DOWN;
	case SDL_SCANCODE_LEFT: return KEY_LEFT;
	case SDL_SCANCODE_RIGHT: return KEY_RIGHT;
	case SDL_SCANCODE_HOME: return KEY_HOME;
	case SDL_SCANCODE_END: return KEY_END;
	case SDL_SCANCODE_PAGEUP: return KEY_PGUP;
	case SDL_SCANCODE_PAGEDOWN: return KEY_PGDN;
	case SDL_SCANCODE_INSERT: return KEY_INS;
	case SDL_SCANCODE_DELETE: return KEY_DEL;

	case SDL_SCANCODE_KP_0: return KEY_KP0;
	case SDL_SCANCODE_KP_1: return KEY_KP1;
	case SDL_SCANCODE_KP_2: return KEY_KP2;
	case SDL_SCANCODE_KP_3: return KEY_KP3;
	case SDL_SCANCODE_KP_4: return KEY_KP4;
	case SDL_SCANCODE_KP_5: return KEY_KP5;
	case SDL_SCANCODE_KP_6: return KEY_KP6;
	case SDL_SCANCODE_KP_7: return KEY_KP7;
	case SDL_SCANCODE_KP_8: return KEY_KP8;
	case SDL_SCANCODE_KP_9: return KEY_KP9;
	case SDL_SCANCODE_KP_PERIOD: return KEY_KPDEL;
	case SDL_SCANCODE_KP_MULTIPLY: return KEY_KPSTAR;
	case SDL_SCANCODE_KP_MINUS: return KEY_KPMINUS;
	case SDL_SCANCODE_KP_PLUS: return KEY_KPPLUS;
	case SDL_SCANCODE_KP_ENTER: return KEY_KPENTER;
	case SDL_SCANCODE_KP_DIVIDE: return KEY_KPSLASH;

	case SDL_SCANCODE_INTERNATIONAL2: return KEY_KANA;
	case SDL_SCANCODE_INTERNATIONAL3: return KEY_YEN;
	case SDL_SCANCODE_INTERNATIONAL4: return KEY_CONVERT;
	case SDL_SCANCODE_INTERNATIONAL5: return KEY_NOCONVERT;

	default: return KEY_NONE;
	}
}

// The window can have another size than the picture of the game, for example when it fills the screen.
static ICoord2D toDisplayPosition(float x, float y)
{
	int width = 0;
	int height = 0;
	SDL_GetWindowSize(s_window, &width, &height);

	ICoord2D pos;
	pos.x = width > 0 ? (Int)(x * s_displayWidth / width) : 0;
	pos.y = height > 0 ? (Int)(y * s_displayHeight / height) : 0;

	// A captured mouse can still report positions outside of the window while a button is held down.
	pos.x = std::clamp(pos.x, 0, std::max(s_displayWidth - 1, 0));
	pos.y = std::clamp(pos.y, 0, std::max(s_displayHeight - 1, 0));
	return pos;
}

static void handleMouseButton(EventHandler& handler, const SDL_MouseButtonEvent& event)
{
	MouseButton button;
	switch (event.button)
	{
	case SDL_BUTTON_LEFT: button = MOUSE_BUTTON_LEFT; break;
	case SDL_BUTTON_MIDDLE: button = MOUSE_BUTTON_MIDDLE; break;
	case SDL_BUTTON_RIGHT: button = MOUSE_BUTTON_RIGHT; break;
	default: return;
	}

	// SDL counts on after the second click. Windows starts again, so the third click is a single click.
	MouseButtonState state = MBS_Up;
	if (event.down)
		state = event.clicks > 0 && event.clicks % 2 == 0 ? MBS_DoubleClick : MBS_Down;

	handler.onMouseButton(button, state, toDisplayPosition(event.x, event.y));
}

static void handleMouseWheel(EventHandler& handler, const SDL_MouseWheelEvent& event)
{
	// Trackpads scroll in small steps. The game only knows whole numbers, so the rest is kept for the next event.
	static float s_rest = 0.0f;

	const float steps = event.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.y : event.y;
	if (steps * s_rest < 0.0f)
		s_rest = 0.0f;

	s_rest += steps * MOUSE_WHEEL_DELTA;
	const Int delta = (Int)s_rest;
	if (delta == 0)
		return;

	s_rest -= delta;
	handler.onMouseWheel(delta, toDisplayPosition(event.mouse_x, event.mouse_y));
}

Bool open(const Char* title, Int width, Int height, Bool windowed)
{
	DEBUG_ASSERTCRASH(s_window == nullptr, ("The window is already open"));

	// Main handles the signals.
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	// Without this, closing the window would ask to quit twice.
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
	// The game must also see the click that activates the window, as on Windows.
	SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");

	if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
	{
		DEBUG_LOG(("AppWindow::open - cannot start SDL: %s", SDL_GetError()));
		return FALSE;
	}

	s_displayWidth = width;
	s_displayHeight = height;
	s_windowed = windowed;

	s_window = SDL_CreateWindow(title, width, height, windowed ? 0 : SDL_WINDOW_FULLSCREEN);
	if (s_window == nullptr)
	{
		DEBUG_LOG(("AppWindow::open - cannot create the window: %s", SDL_GetError()));
		SDL_QuitSubSystem(SDL_INIT_VIDEO);
		return FALSE;
	}

	DEBUG_LOG(("AppWindow::open - opened a window of %dx%d with the driver '%s'", width, height, SDL_GetCurrentVideoDriver()));
	return TRUE;
}

void close()
{
	if (s_window == nullptr)
		return;

	SDL_DestroyWindow(s_window);
	s_window = nullptr;
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

Bool isOpen()
{
	return s_window != nullptr;
}

void processEvents(EventHandler& handler)
{
	SDL_Event event;
	while (s_window != nullptr && SDL_PollEvent(&event))
	{
		switch (event.type)
		{
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
		{
			const KeyDefType key = toGameKey(event.key.scancode);
			if (key != KEY_NONE && !event.key.repeat)
				handler.onKey(key, event.key.down);
			break;
		}

		case SDL_EVENT_TEXT_INPUT:
			handler.onText(fromUtf8(event.text.text));
			break;

		case SDL_EVENT_MOUSE_MOTION:
			handler.onMouseMoved(toDisplayPosition(event.motion.x, event.motion.y));
			break;

		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
			handleMouseButton(handler, event.button);
			break;

		case SDL_EVENT_MOUSE_WHEEL:
			handleMouseWheel(handler, event.wheel);
			break;

		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			handler.onMouseLeft();
			break;

		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			handler.onFocusChanged(TRUE);
			break;

		case SDL_EVENT_WINDOW_FOCUS_LOST:
			handler.onFocusChanged(FALSE);
			break;

		case SDL_EVENT_WINDOW_MOVED:
		case SDL_EVENT_WINDOW_RESIZED:
			handler.onPlacementChanged();
			break;

		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		case SDL_EVENT_QUIT:
			handler.onCloseRequested();
			break;
		}
	}
}

void setDisplayMode(Int width, Int height, Bool windowed)
{
	if (s_window == nullptr || (width == s_displayWidth && height == s_displayHeight && windowed == s_windowed))
		return;

	s_displayWidth = width;
	s_displayHeight = height;

	if (windowed != s_windowed)
	{
		s_windowed = windowed;
		if (!SDL_SetWindowFullscreen(s_window, !windowed))
			DEBUG_LOG(("AppWindow::setDisplayMode - cannot change to %s: %s", windowed ? "a window" : "the full screen", SDL_GetError()));
	}

	if (windowed)
	{
		SDL_SetWindowSize(s_window, width, height);
		SDL_SetWindowPosition(s_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
	}
}

void setTitle(const UnicodeString& title)
{
	if (s_window != nullptr)
		SDL_SetWindowTitle(s_window, toUtf8(title).c_str());
}

void hide()
{
	if (s_window != nullptr)
		SDL_HideWindow(s_window);
}

Bool isMinimized()
{
	return s_window != nullptr && (SDL_GetWindowFlags(s_window) & SDL_WINDOW_MINIMIZED) != 0;
}

void* getHandle()
{
	return s_window;
}

Bool setMouseCaptured(Bool captured)
{
	return s_window != nullptr && SDL_SetWindowMouseGrab(s_window, captured);
}

void setCursorVisible(Bool visible)
{
	if (s_window == nullptr)
		return;

	if (visible)
		SDL_ShowCursor();
	else
		SDL_HideCursor();
}

Cursor* createCursor(const CursorAnimation& animation)
{
	if (s_window == nullptr || animation.images.empty() || animation.steps.empty())
		return nullptr;

	// The surfaces only point to the pixels. SDL makes a copy of them for the cursor.
	std::vector<SDL_Surface*> surfaces;
	for (const CursorImage& image : animation.images)
		surfaces.push_back(SDL_CreateSurfaceFrom(image.width, image.height, SDL_PIXELFORMAT_ARGB8888, const_cast<UnsignedInt*>(image.pixels.data()), image.width * 4));

	std::vector<SDL_CursorFrameInfo> frames;
	for (const CursorStep& step : animation.steps)
	{
		const SDL_CursorFrameInfo frame = { surfaces[step.image], step.milliseconds };
		frames.push_back(frame);
	}

	const ICoord2D& hotSpot = animation.images[animation.steps[0].image].hotSpot;
	SDL_Cursor* cursor = SDL_CreateAnimatedCursor(frames.data(), int(frames.size()), hotSpot.x, hotSpot.y);
	if (cursor == nullptr)
		DEBUG_LOG(("AppWindow::createCursor - cannot create the cursor: %s", SDL_GetError()));

	for (SDL_Surface* surface : surfaces)
		SDL_DestroySurface(surface);
	return reinterpret_cast<Cursor*>(cursor);
}

void destroyCursor(Cursor* cursor)
{
	if (s_window != nullptr)
		SDL_DestroyCursor(reinterpret_cast<SDL_Cursor*>(cursor));
}

void setCursor(Cursor* cursor)
{
	if (s_window != nullptr)
		SDL_SetCursor(cursor != nullptr ? reinterpret_cast<SDL_Cursor*>(cursor) : SDL_GetDefaultCursor());
}

Bool isCapsLockOn()
{
	return s_window != nullptr && (SDL_GetModState() & SDL_KMOD_CAPS) != 0;
}

void startTextInput(const IRegion2D& area)
{
	if (s_window == nullptr)
		return;

	int width = 0;
	int height = 0;
	SDL_GetWindowSize(s_window, &width, &height);

	if (s_displayWidth > 0 && s_displayHeight > 0)
	{
		SDL_Rect rect;
		rect.x = area.lo.x * width / s_displayWidth;
		rect.y = area.lo.y * height / s_displayHeight;
		rect.w = (area.hi.x - area.lo.x) * width / s_displayWidth;
		rect.h = (area.hi.y - area.lo.y) * height / s_displayHeight;
		SDL_SetTextInputArea(s_window, &rect, 0);
	}

	SDL_StartTextInput(s_window);
}

void stopTextInput()
{
	if (s_window != nullptr)
		SDL_StopTextInput(s_window);
}

Bool showErrorMessage(const UnicodeString& title, const UnicodeString& text)
{
	return s_window != nullptr
		&& SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, toUtf8(title).c_str(), toUtf8(text).c_str(), s_window);
}

} // namespace AppWindow
