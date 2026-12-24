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

#include "WW3D2/RenderSubsystems.h"

#include "WW3D2/boxrobj.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8renderer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/missingtexture.h"
#include "WW3D2/pointgr.h"
#include "WW3D2/shattersystem.h"
#include "WW3D2/shdlib.h"
#include "WW3D2/sortingrenderer.h"
#include "WW3D2/texturefilter.h"
#include "WW3D2/textureloader.h"
#include "WW3D2/vertmaterial.h"
#include "WW3D2/ww3d.h"

namespace RenderSubsystems
{

void Init()
{
    MissingTexture::_Init();
    TextureFilterClass::_Init_Filters(
        (TextureFilterClass::TextureFilterMode)WW3D::Get_Texture_Filter(),
        (TextureFilterClass::AnisotropicFilterMode)WW3D::Get_Anisotropy_Level()
    );
    TheDX8MeshRenderer.Init();
    SHD_INIT;
    BoxRenderObjClass::Init();
    VertexMaterialClass::Init();
    PointGroupClass::_Init(); // This needs the VertexMaterialClass to be initted
    ShatterSystem::Init();
    TextureLoader::Init();
}

void Shutdown()
{
    TextureLoader::Deinit();
    SortingRendererClass::Deinit();
    DynamicVBAccessClass::_Deinit();
    DynamicIBAccessClass::_Deinit();
    ShatterSystem::Shutdown();
    PointGroupClass::_Shutdown();
    VertexMaterialClass::Shutdown();
    BoxRenderObjClass::Shutdown();
    SHD_SHUTDOWN;
    TheDX8MeshRenderer.Shutdown();
    MissingTexture::_Deinit();
}

} // namespace RenderSubsystems
