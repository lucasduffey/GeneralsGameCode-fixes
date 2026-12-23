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

#include "Common/Debug.h"

void StdKeyboard::init()
{
	Keyboard::init();
	DEBUG_LOG(("The keyboard is not available on this platform yet"));
}

Bool StdKeyboard::getCapsState()
{
	return FALSE;
}

void StdKeyboard::getKey(KeyboardIO *key)
{
	key->key = KEY_NONE; // The keyboard asks for keys until it gets this one.
}
