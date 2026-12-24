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

// Terrain textures for builds without Direct3D. The textures have their real sizes,
// because the texture coordinates of the terrain depend on them, but get no pixels.

#include "Common/MapObject.h"
#include "W3DDevice/GameClient/TerrainTex.h"
#include "W3DDevice/GameClient/TileData.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"

TerrainTextureClass::TerrainTextureClass(int height) :
	TextureClass(TEXTURE_WIDTH, height, WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_3)
{
}

TerrainTextureClass::TerrainTextureClass(int height, int width) :
	TextureClass(width, height, WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_ALL)
{
}

int TerrainTextureClass::update(WorldHeightMap *htMap)
{
	return Get_Height();
}

Bool TerrainTextureClass::updateFlat(WorldHeightMap *htMap, Int xCell, Int yCell, Int cellWidth, Int pixelsPerCell)
{
	return FALSE;
}

void TerrainTextureClass::setLOD(Int LOD)
{
}

void TerrainTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}

AlphaTerrainTextureClass::AlphaTerrainTextureClass(TextureClass *pBaseTex) :
	TextureClass(8, 8, WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_1)
{
}

void AlphaTerrainTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}

AlphaEdgeTextureClass::AlphaEdgeTextureClass(int height, MipCountType mipLevelCount) :
	TextureClass(TEXTURE_WIDTH, height, WW3D_FORMAT_A8R8G8B8, mipLevelCount)
{
}

int AlphaEdgeTextureClass::update256(WorldHeightMap *htMap)
{
	return 1;
}

int AlphaEdgeTextureClass::update(WorldHeightMap *htMap)
{
	return Get_Height();
}

void AlphaEdgeTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}

LightMapTerrainTextureClass::LightMapTerrainTextureClass(AsciiString name, MipCountType mipLevelCount) :
	TextureClass(name.isEmpty() ? "TSNoiseUrb.tga" : name.str(), name.isEmpty() ? "TSNoiseUrb.tga" : name.str(), mipLevelCount)
{
}

void LightMapTerrainTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}

ScorchTextureClass::ScorchTextureClass(MipCountType mipLevelCount) :
	TextureClass("EXScorch01.tga", "EXScorch01.tga", mipLevelCount)
{
}

void ScorchTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}

CloudMapTerrainTextureClass::CloudMapTerrainTextureClass(MipCountType mipLevelCount) :
	TextureClass("TSCloudMed.tga", "TSCloudMed.tga", mipLevelCount)
{
	m_xSlidePerSecond = 0;
	m_ySlidePerSecond = 0;
	m_curTick = 0;
	m_xOffset = 0;
	m_yOffset = 0;
}

void CloudMapTerrainTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}

void CloudMapTerrainTextureClass::restore()
{
}
