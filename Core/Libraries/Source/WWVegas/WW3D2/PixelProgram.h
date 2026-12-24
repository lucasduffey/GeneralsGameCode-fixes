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

// What Direct3D pixel shaders of the engine do that the texture stages cannot.
//
// Only the backend without Direct3D has this. With Direct3D the engine creates the pixel shaders itself.

#pragma once

namespace PixelProgram
{

enum Type
{
    None, // The texture stages.
    // Texture 0 is the water, 1 the sparkles, 2 a noise that lets only some of them through.
    RiverWater, // Texture 3 is the edge of the river. Its alpha makes the water transparent, its color is added.
    LakeWater // Texture 3 is the fog of war.
};

// A program replaces the texture stages and the specular color until the next call. Fog and alpha test stay.
void Set(Type type);

} // namespace PixelProgram
