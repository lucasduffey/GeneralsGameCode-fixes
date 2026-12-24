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

// Brings the texture formats of Direct3D 8 into a format that the graphics card reads.

#pragma once

#include "WW3D2/ww3dformat.h"

#include <memory>

class GPUDevice;
class GPUTexture;
struct IDirect3DBaseTexture8;

namespace MemoryResources
{
struct Image;
}

namespace ImageConversion
{

bool Is_Supported(const GPUDevice & device, WW3DFormat format);
// Only the formats that the graphics card draws in, so that nothing has to be converted when the pixels are read back.
bool Is_Supported_Render_Target(WW3DFormat format);

// Returns null when the format is not supported.
std::shared_ptr<GPUTexture> Create_GPU_Texture(GPUDevice & device, IDirect3DBaseTexture8 & texture);

} // namespace ImageConversion
