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

// Lets trees and bushes sway in the wind on the graphics card, so that their vertices stay the same.
//
// Only the backend without Direct3D has this. With Direct3D the engine loads shaders\Trees.vso, which does the same.

#pragma once

class Vector3;

namespace VertexSway
{

const unsigned MAX_COUNT = 10;

// Until Clear, vertices hold three other values in place of a normal, and are not lit:
//   x: which offset to use, from 1 to count. With 0 the vertex does not move.
//   y: a factor for the diffuse color.
//   z: the height of the ground below the plant.
// A vertex moves by its offset times its height above the ground.
void Set(const Vector3 * offsets, unsigned count);
void Clear();

} // namespace VertexSway
