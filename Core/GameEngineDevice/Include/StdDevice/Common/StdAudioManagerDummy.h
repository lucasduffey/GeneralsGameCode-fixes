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

#include "Common/AudioManagerDummy.h"

// Audio manager without sound that knows the real length of the sound files. Scripts can wait for the end of a sound,
// and that is part of the CRC computation, so the length matters even when nothing plays.
class StdAudioManagerDummy : public AudioManagerDummy
{
public:
	virtual Real getFileLengthMS(AsciiString strToLoad) const override;
};
