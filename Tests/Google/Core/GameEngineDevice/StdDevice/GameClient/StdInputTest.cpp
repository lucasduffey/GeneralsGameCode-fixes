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

#include "StdDevice/GameClient/StdKeyboard.h"
#include "StdDevice/GameClient/StdMouse.h"

namespace
{

// Gives access to the functions with which the engine reads the devices.
class TestKeyboard : public StdKeyboard
{
public:
	using StdKeyboard::getKey;

	Int countKeys()
	{
		KeyboardIO key;
		Int count = 0;
		for (getKey(&key); key.key != KEY_NONE; getKey(&key))
			++count;
		return count;
	}

	enum { MAX_KEYS = NUM_KEYS };
};

class TestMouse : public StdMouse
{
public:
	using StdMouse::getMouseEvent;

	Int countEvents()
	{
		MouseIO event;
		Int count = 0;
		while (getMouseEvent(&event, TRUE) != MOUSE_NONE)
			++count;
		return count;
	}

	enum { MAX_EVENTS = NUM_MOUSE_EVENTS };
};

} // namespace

TEST(StdKeyboardTest, reportsKeysInOrder)
{
	TestKeyboard keyboard;
	keyboard.addKey(KEY_A, TRUE);
	keyboard.addKey(KEY_A, FALSE);

	KeyboardIO key;
	keyboard.getKey(&key);
	EXPECT_EQ(key.key, KEY_A);
	EXPECT_EQ(key.state, KEY_STATE_DOWN);
	EXPECT_EQ(key.status, KeyboardIO::STATUS_UNUSED);
	keyboard.getKey(&key);
	EXPECT_EQ(key.key, KEY_A);
	EXPECT_EQ(key.state, KEY_STATE_UP);
	keyboard.getKey(&key);
	EXPECT_EQ(key.key, KEY_NONE);
}

// The keyboard writes all keys of one update to a list of fixed size without a check.
TEST(StdKeyboardTest, keepsKeysThatDoNotFitForTheNextUpdate)
{
	TestKeyboard keyboard;
	for (Int i = 0; i < 300; ++i)
		keyboard.addKey(KEY_A, i % 2 == 0);

	const Int first = keyboard.countKeys();
	EXPECT_LE(first + 2, (Int)TestKeyboard::MAX_KEYS);
	EXPECT_EQ(keyboard.countKeys(), 300 - first);
	EXPECT_EQ(keyboard.countKeys(), 0);
}

TEST(StdKeyboardTest, forgetsWaitingKeys)
{
	TestKeyboard keyboard;
	keyboard.addKey(KEY_A, TRUE);
	keyboard.removeWaitingKeys();
	EXPECT_EQ(keyboard.countKeys(), 0);
}

TEST(StdMouseTest, reportsOnlyWhatChanged)
{
	TestMouse mouse;
	ICoord2D pos;
	pos.x = 3;
	pos.y = 4;
	mouse.addButton(AppWindow::MOUSE_BUTTON_RIGHT, MBS_Down, pos);
	mouse.addWheel(-120, pos);

	MouseIO event;
	ASSERT_EQ(mouse.getMouseEvent(&event, TRUE), MOUSE_OK);
	EXPECT_EQ(event.pos.x, 3);
	EXPECT_EQ(event.pos.y, 4);
	EXPECT_EQ(event.leftState, MBS_None);
	EXPECT_EQ(event.middleState, MBS_None);
	EXPECT_EQ(event.rightState, MBS_Down);
	EXPECT_EQ(event.wheelPos, 0);

	ASSERT_EQ(mouse.getMouseEvent(&event, TRUE), MOUSE_OK);
	EXPECT_EQ(event.rightState, MBS_None);
	EXPECT_EQ(event.wheelPos, -120);
	EXPECT_EQ(mouse.getMouseEvent(&event, TRUE), MOUSE_NONE);
}

TEST(StdMouseTest, keepsEventsThatDoNotFitForTheNextUpdate)
{
	TestMouse mouse;
	ICoord2D pos;
	pos.x = 0;
	pos.y = 0;
	for (Int i = 0; i < 300; ++i)
		mouse.addMove(pos);

	const Int first = mouse.countEvents();
	EXPECT_LT(first, (Int)TestMouse::MAX_EVENTS);
	EXPECT_EQ(mouse.countEvents(), 300 - first);
	EXPECT_EQ(mouse.countEvents(), 0);
}
