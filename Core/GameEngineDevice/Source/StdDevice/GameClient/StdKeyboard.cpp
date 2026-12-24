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

#include "StdDevice/GameClient/StdKeyboard.h"

#include "GameClient/AppWindow.h"

StdKeyboard::StdKeyboard()
	: m_keysThisUpdate(0)
{
}

Bool StdKeyboard::getCapsState()
{
	return AppWindow::isCapsLockOn();
}

void StdKeyboard::addKey(KeyDefType key, Bool down)
{
	KeyboardIO event;
	event.key = key;
	event.status = KeyboardIO::STATUS_UNUSED;
	event.state = down ? KEY_STATE_DOWN : KEY_STATE_UP;
	m_waitingKeys.push_back(event);
}

void StdKeyboard::removeWaitingKeys()
{
	m_waitingKeys.clear();
}

void StdKeyboard::getKey(KeyboardIO *key)
{
	// The keyboard asks for keys until it gets KEY_NONE and does not check the size of its list.
	// The list also needs space for KEY_NONE and for one repeated key. Other keys wait for the next update.
	if (m_waitingKeys.empty() || m_keysThisUpdate >= NUM_KEYS - 2)
	{
		m_keysThisUpdate = 0;
		key->key = KEY_NONE;
		return;
	}

	*key = m_waitingKeys.front();
	m_waitingKeys.pop_front();
	++m_keysThisUpdate;
}
