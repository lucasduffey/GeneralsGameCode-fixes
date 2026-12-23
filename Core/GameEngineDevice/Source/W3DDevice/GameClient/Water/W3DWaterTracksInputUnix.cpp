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

#include "Common/Debug.h"
#include "W3DDevice/GameClient/W3DWaterTracksInput.h"

// The game has no window on these platforms yet, so the editor cannot be turned on.
namespace WaterTracksInput
{

Bool isKeyPressed(Key key)
{
	static Bool logged = FALSE;
	if (!logged)
	{
		logged = TRUE;
		DEBUG_LOG(("The water tracks editor is not available on this platform"));
	}
	return FALSE;
}

Bool getMousePosition(ICoord2D* position)
{
	return FALSE;
}

} // namespace WaterTracksInput
