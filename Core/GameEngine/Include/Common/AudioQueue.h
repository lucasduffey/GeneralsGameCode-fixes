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

// Plays samples that arrive in parts, such as the sound of a movie. The AudioManager creates it, the caller deletes it.
class AudioQueue
{
public:
	virtual ~AudioQueue() {}

	// Adds samples at the end, with the channels of a frame next to each other. If they come late, they play with a delay.
	// If the delay becomes long enough to notice, some of them are left out.
	virtual void add(const float *samples, UnsignedInt frameCount) = 0;

	// Time runs from here on, even while there are no samples.
	virtual void start() = 0;

	// Takes away what has not played yet. What comes next plays at once.
	virtual void clear() = 0;

	virtual void setVolume(Real volume) = 0;
};
