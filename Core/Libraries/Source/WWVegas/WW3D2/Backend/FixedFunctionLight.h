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

// Prepares light for the vertex shader, which calculates it in view space as Direct3D 8 does.

#pragma once

#include "FixedFunctionState.h"

struct RenderLightState;

namespace FixedFunction
{

// Sets the transforms of the positions and the normals.
void Set_World_View(VertexState & state, const Matrix4x4 & world_view);

Light Make_Light(const RenderLightState & light, const Matrix4x4 & view);

} // namespace FixedFunction
