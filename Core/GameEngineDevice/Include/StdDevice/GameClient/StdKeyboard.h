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

#include "GameClient/Keyboard.h"

#include <deque>

/** The keyboard for the platforms without Win32. It gets its keys from the window, see AppWindow.h. */
class StdKeyboard : public Keyboard
{
public:
	StdKeyboard();

	virtual Bool getCapsState() override;

	/// Keeps a key for the next update of the keyboard.
	void addKey(KeyDefType key, Bool down);

	/// Forgets the keys that no update has used yet.
	void removeWaitingKeys();

protected:
	virtual void getKey(KeyboardIO *key) override;

private:
	std::deque<KeyboardIO> m_waitingKeys;
	Int m_keysThisUpdate;
};
