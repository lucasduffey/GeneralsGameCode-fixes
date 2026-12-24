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

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "GameClient/AppWindow.h"

#include <SDL3/SDL.h>

// Opens a window without a screen and gives it events as the system would.
class AppWindowTest : public ::testing::Test, protected AppWindow::EventHandler
{
protected:
	virtual void SetUp() override
	{
		SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
		ASSERT_TRUE(AppWindow::open("Test", 800, 600, TRUE));

		// Opening the window causes events, for example for the focus.
		AppWindow::processEvents(*this);
		m_events.clear();
	}

	virtual void TearDown() override
	{
		AppWindow::close();
		SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
	}

	std::vector<std::string> process(SDL_Event event)
	{
		SDL_PushEvent(&event);
		m_events.clear();
		AppWindow::processEvents(*this);
		return m_events;
	}

	std::vector<std::string> pressKey(SDL_Scancode scancode, bool down, bool repeat = false)
	{
		SDL_Event event = {};
		event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
		event.key.scancode = scancode;
		event.key.down = down;
		event.key.repeat = repeat;
		return process(event);
	}

	std::vector<std::string> pressButton(Uint8 button, bool down, Uint8 clicks)
	{
		SDL_Event event = {};
		event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
		event.button.button = button;
		event.button.down = down;
		event.button.clicks = clicks;
		event.button.x = 10;
		event.button.y = 20;
		return process(event);
	}

	std::vector<std::string> moveMouse(float x, float y)
	{
		SDL_Event event = {};
		event.type = SDL_EVENT_MOUSE_MOTION;
		event.motion.x = x;
		event.motion.y = y;
		return process(event);
	}

	std::vector<std::string> turnWheel(float y, bool flipped = false)
	{
		SDL_Event event = {};
		event.type = SDL_EVENT_MOUSE_WHEEL;
		event.wheel.y = y;
		event.wheel.direction = flipped ? SDL_MOUSEWHEEL_FLIPPED : SDL_MOUSEWHEEL_NORMAL;
		return process(event);
	}

	std::vector<std::string> send(SDL_EventType type)
	{
		SDL_Event event = {};
		event.type = type;
		return process(event);
	}

	typedef std::vector<std::string> Events;

private:
	static std::string at(const ICoord2D& pos) { return " at " + std::to_string(pos.x) + "," + std::to_string(pos.y); }
	void add(const std::string& event) { m_events.push_back(event); }

	virtual void onKey(KeyDefType key, Bool down) override { add("key " + std::to_string(key) + (down ? " down" : " up")); }
	virtual void onText(const UnicodeString& text) override
	{
		std::string units = "text";
		for (Int i = 0; i < text.getLength(); ++i)
			units += " " + std::to_string((unsigned)text.getCharAt(i));
		add(units);
	}
	virtual void onMouseMoved(const ICoord2D& pos) override { add("move" + at(pos)); }
	virtual void onMouseButton(AppWindow::MouseButton button, MouseButtonState state, const ICoord2D& pos) override
	{
		add("button " + std::to_string(button) + " state " + std::to_string(state) + at(pos));
	}
	virtual void onMouseWheel(Int delta, const ICoord2D&) override { add("wheel " + std::to_string(delta)); }
	virtual void onMouseLeft() override { add("left"); }
	virtual void onFocusChanged(Bool focused) override { add(focused ? "focus" : "no focus"); }
	virtual void onPlacementChanged() override { add("placement"); }
	virtual void onCloseRequested() override { add("close"); }

	Events m_events;
};

TEST_F(AppWindowTest, keysAreNamedByTheirPlaceAndDoNotRepeat)
{
	EXPECT_EQ(pressKey(SDL_SCANCODE_Q, true), Events({"key 16 down"}));
	EXPECT_EQ(pressKey(SDL_SCANCODE_Q, true, true), Events());
	EXPECT_EQ(pressKey(SDL_SCANCODE_Q, false), Events({"key 16 up"}));
	EXPECT_EQ(pressKey(SDL_SCANCODE_UP, true), Events({"key 200 down"}));
	EXPECT_EQ(pressKey(SDL_SCANCODE_KP_ENTER, true), Events({"key 156 down"}));
	EXPECT_EQ(pressKey(SDL_SCANCODE_LGUI, true), Events());
}

TEST_F(AppWindowTest, textArrivesAsUtf16)
{
	SDL_Event event = {};
	event.type = SDL_EVENT_TEXT_INPUT;
	event.text.text = "a\xC3\xA9\xF0\x9F\x98\x80"; // a, e with acute accent, an emoji
	EXPECT_EQ(process(event), Events({"text 97 233 55357 56832"}));
}

TEST_F(AppWindowTest, everySecondClickIsADoubleClick)
{
	const std::string down = "button 0 state 1 at 10,20";
	const std::string up = "button 0 state 0 at 10,20";
	const std::string doubleClick = "button 0 state 2 at 10,20";
	EXPECT_EQ(pressButton(SDL_BUTTON_LEFT, true, 1), Events({down}));
	EXPECT_EQ(pressButton(SDL_BUTTON_LEFT, false, 1), Events({up}));
	EXPECT_EQ(pressButton(SDL_BUTTON_LEFT, true, 2), Events({doubleClick}));
	EXPECT_EQ(pressButton(SDL_BUTTON_LEFT, false, 2), Events({up}));
	EXPECT_EQ(pressButton(SDL_BUTTON_LEFT, true, 3), Events({down}));
}

TEST_F(AppWindowTest, onlyTheThreeButtonsOfTheGameAreReported)
{
	EXPECT_EQ(pressButton(SDL_BUTTON_MIDDLE, true, 1), Events({"button 1 state 1 at 10,20"}));
	EXPECT_EQ(pressButton(SDL_BUTTON_RIGHT, true, 1), Events({"button 2 state 1 at 10,20"}));
	EXPECT_EQ(pressButton(SDL_BUTTON_X1, true, 1), Events());
}

TEST_F(AppWindowTest, wheelKeepsSmallSteps)
{
	EXPECT_EQ(turnWheel(1.0f), Events({"wheel 120"}));
	EXPECT_EQ(turnWheel(-2.0f), Events({"wheel -240"}));
	EXPECT_EQ(turnWheel(1.0f, true), Events({"wheel -120"}));

	EXPECT_EQ(turnWheel(0.00625f), Events());            // 0.75 units
	EXPECT_EQ(turnWheel(0.00625f), Events({"wheel 1"})); // 1.5 units
	EXPECT_EQ(turnWheel(-0.00625f), Events());           // A new direction forgets the rest.
}

TEST_F(AppWindowTest, positionsStayInsideTheDisplay)
{
	EXPECT_EQ(moveMouse(400.0f, 300.0f), Events({"move at 400,300"}));
	EXPECT_EQ(moveMouse(-5.0f, 900.0f), Events({"move at 0,599"}));
}

TEST_F(AppWindowTest, positionsAreScaledWhenTheWindowHasAnotherSize)
{
	int count = 0;
	SDL_Window **windows = SDL_GetWindows(&count);
	ASSERT_EQ(count, 1);
	SDL_SetWindowSize(windows[0], 1600, 1200);
	SDL_SyncWindow(windows[0]);
	SDL_free(windows);

	EXPECT_EQ(moveMouse(800.0f, 300.0f).back(), "move at 400,150");
}

TEST_F(AppWindowTest, displayModeResizesTheWindow)
{
	AppWindow::setDisplayMode(1024, 768, TRUE);
	EXPECT_EQ(moveMouse(1023.0f, 767.0f).back(), "move at 1023,767");
}

TEST_F(AppWindowTest, windowEventsAreReported)
{
	EXPECT_EQ(send(SDL_EVENT_WINDOW_FOCUS_LOST), Events({"no focus"}));
	EXPECT_EQ(send(SDL_EVENT_WINDOW_FOCUS_GAINED), Events({"focus"}));
	EXPECT_EQ(send(SDL_EVENT_WINDOW_MOUSE_LEAVE), Events({"left"}));
	EXPECT_EQ(send(SDL_EVENT_WINDOW_MOVED), Events({"placement"}));
	EXPECT_EQ(send(SDL_EVENT_WINDOW_CLOSE_REQUESTED), Events({"close"}));
	EXPECT_EQ(send(SDL_EVENT_QUIT), Events({"close"}));
	EXPECT_TRUE(AppWindow::isOpen());
}

TEST(AppWindow, nothingHappensWithoutAWindow)
{
	EXPECT_FALSE(AppWindow::isOpen());
	EXPECT_FALSE(AppWindow::isMinimized());
	EXPECT_FALSE(AppWindow::isCapsLockOn());
	EXPECT_FALSE(AppWindow::setMouseCaptured(TRUE));
	EXPECT_EQ(AppWindow::getHandle(), nullptr);
	AppWindow::setDisplayMode(640, 480, FALSE);
	AppWindow::setTitle(UnicodeString::TheEmptyString);
	AppWindow::hide();
	AppWindow::stopTextInput();
	AppWindow::close();
}
