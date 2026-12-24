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

#pragma once

#include "Lib/BaseType.h"

// Keyboard and mouse of the water tracks editor (-waterTrackEditor). The editor reads them directly because
// its keys must work while the game also uses them.
namespace WaterTracksInput
{

enum Key
{
	KEY_TOGGLE_EDITOR, ///< F5
	KEY_ADD_POINT, ///< F6
	KEY_SAVE_TRACKS, ///< F7
	KEY_LOAD_TRACKS, ///< F8
	KEY_DELETE_TRACK, ///< Delete
	KEY_CHANGE_TYPE ///< Insert
};

/// Returns TRUE when the key is down or was pressed since the last call.
Bool isKeyPressed(Key key);

/// Gets the mouse position in the window. Returns FALSE when it is unknown.
Bool getMousePosition(ICoord2D* position);

} // namespace WaterTracksInput
