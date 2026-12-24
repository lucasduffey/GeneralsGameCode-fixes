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

// The state of the fixed function pipeline that the parts of the GPU backend share.

#pragma once

#include "FixedFunctionState.h"

namespace GPUBackend
{

extern FixedFunction::PipelineState Pipeline;
extern FixedFunction::VertexState Vertex;
extern FixedFunction::PixelState Pixel;
extern bool Alpha_Test_Enabled;

// The fog of the scene. The shader of a mesh decides whether the mesh uses it.
extern bool Scene_Fog_Enabled;
extern unsigned Scene_Fog_Color; // ARGB

} // namespace GPUBackend
