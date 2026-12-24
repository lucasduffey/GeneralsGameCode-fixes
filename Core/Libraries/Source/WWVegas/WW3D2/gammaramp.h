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

// Makes the picture on the screen darker or brighter.

#pragma once

const int GAMMA_RAMP_SIZE = 256;

// Calculates what the screen shows for each of the 256 values of a color, from 0 to 65535.
// The gamma is limited to 0.6 to 6, the brightness to -0.5 to 0.5 and the contrast to 0.5 to 2.
void Calculate_Gamma_Ramp(unsigned short (&ramp)[GAMMA_RAMP_SIZE], float gamma, float bright, float contrast, bool uselimit);
