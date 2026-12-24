/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: TerrainTex.cpp ////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:   RTS3
//
// File name: TerrainTex.cpp
//
// Created:   John Ahlquist, April 2001
//
// Desc:      TextureClass overrides to perform custom texturing for the terrain.
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
//         Includes
//-----------------------------------------------------------------------------
#include <stdlib.h>

#include "W3DDevice/GameClient/TerrainTex.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"
#include "W3DDevice/GameClient/TileData.h"
#include "Common/GlobalData.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/RenderResources.h"
#include "WW3D2/ww3d.h"

/******************************************************************************
						TerrainTextureClass
******************************************************************************/
//-----------------------------------------------------------------------------
//         Public Functions
//-----------------------------------------------------------------------------

//=============================================================================
// TerrainTextureClass::TerrainTextureClass
//=============================================================================
/** Constructor. Calls parent constructor to create a 16 bit per pixel D3D
texture of the desired height and mip level. */
//=============================================================================
TerrainTextureClass::TerrainTextureClass(int height) :
	TextureClass(TEXTURE_WIDTH, height,
		WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_3 )
{
}

//=============================================================================
// TerrainTextureClass::TerrainTextureClass
//=============================================================================
/** Constructor. Calls parent constructor to create a 16 bit per pixel D3D
texture of the desired height and mip level. */
//=============================================================================
TerrainTextureClass::TerrainTextureClass(int height, int width) :
	TextureClass(width, height,
		WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_ALL )
{
}


//=============================================================================
// TerrainTextureClass::update
//=============================================================================
/** Sets the tile bitmap data into the texture.  The tiles are placed with 4
	pixel borders around them, so that when the tiles are scaled and bilinearly
	interpolated, you don't get seams between the tiles.  */
//=============================================================================
int TerrainTextureClass::update(WorldHeightMap *htMap)
{
	RenderImageDescription surface_desc;
	RenderLockedImage locked_rect;
	RenderResources::Get_Texture_Description(Peek_D3D_Base_Texture(), 0, surface_desc);
	if (surface_desc.width < TEXTURE_WIDTH) {
		return 0;
	}

	RenderResources::Lock_Texture(Peek_D3D_Base_Texture(), 0, locked_rect);

	Int tilePixelExtent = TILE_PIXEL_EXTENT;
	Int tilesPerRow = surface_desc.width/(2*TILE_PIXEL_EXTENT+TILE_OFFSET);
	tilesPerRow *= 2;
//	Int numRows = surface_desc.height/(tilePixelExtent+TILE_OFFSET);
#ifdef RTS_DEBUG
	//DEBUG_ASSERTCRASH(tilesPerRow*numRows >= htMap->m_numBitmapTiles, ("Too many tiles."));
	DEBUG_ASSERTCRASH((Int)surface_desc.width >= tilePixelExtent*tilesPerRow, ("Bitmap too small."));
#endif
	if (locked_rect.bits != nullptr && surface_desc.format == WW3D_FORMAT_A1R5G5B5) {
		Int tileNdx;
		Int pixelBytes = 2;
		for (tileNdx=0; tileNdx < htMap->m_numBitmapTiles; tileNdx++) {
			TileData *pTile = htMap->getSourceTile(tileNdx);
			if (!pTile) continue;
			ICoord2D position = pTile->m_tileLocationInTexture;
			if (position.x<=0) continue; // all real tile offsets start at 2.  jba.

			Int i,j;
			for (j=0; j<tilePixelExtent; j++) {
				UnsignedByte *pBGR = pTile->getRGBDataForWidth(tilePixelExtent);
				pBGR += (tilePixelExtent-1-j)*TILE_BYTES_PER_PIXEL*tilePixelExtent; // invert to match.
				Int row = position.y+j;
				UnsignedByte *pBGRX = ((UnsignedByte*)locked_rect.bits) +
							(row)*surface_desc.width*pixelBytes;

				Int column = position.x;
				pBGRX += column*pixelBytes;
				for (i=0; i<tilePixelExtent; i++) {
					*((Short*)pBGRX) = 0x8000 + ((pBGR[2]>>3)<<10) + ((pBGR[1]>>3)<<5) + (pBGR[0]>>3);
					pBGRX +=pixelBytes;
					pBGR +=TILE_BYTES_PER_PIXEL;
				}
			}
		}
		// Now draw the 4 pixel border around each tile class.
		Int texClass;
		for (texClass=0; texClass<htMap->m_numTextureClasses; texClass++) {
			Int width = htMap->m_textureClasses[texClass].width;
			ICoord2D origin = htMap->m_textureClasses[texClass].positionInTexture;
			if (origin.x<=0) continue;
			width *= TILE_PIXEL_EXTENT;
			// Duplicate 4 columns of pixels before and after.
			Int j;
			for (j=0; j<width; j++) {
				Int row = origin.y+j;
				UnsignedByte *pBGRX = ((UnsignedByte*)locked_rect.bits) +
							(row)*surface_desc.width*pixelBytes;

				Int column = origin.x;
				pBGRX += column*pixelBytes;
				// copy before
				memcpy(pBGRX-(4)*pixelBytes, pBGRX+(width-4)*pixelBytes, 4*pixelBytes);
				// copy after
				memcpy(pBGRX+(width*pixelBytes), pBGRX, 4*pixelBytes);
			}

			// Duplicate 4 rows of pixels before and after.
			for (j=0; j<4; j++) {
				// copy before.
				Int row = origin.y-j-1;
				UnsignedByte *pBGRX = ((UnsignedByte*)locked_rect.bits) +
							(row)*surface_desc.width*pixelBytes;
				UnsignedByte *target = pBGRX+(origin.x-4)*pixelBytes;
				memcpy(target, target+width*surface_desc.width*pixelBytes, (width+8)*pixelBytes);
				// copy after.
				row = origin.y+j;
				pBGRX = ((UnsignedByte*)locked_rect.bits) +
							(row)*surface_desc.width*pixelBytes;
				target = pBGRX+(origin.x-4)*pixelBytes;
				memcpy(target+width*surface_desc.width*pixelBytes, target, (width+8)*pixelBytes);
			}

		}

	}
	RenderResources::Unlock_Texture(Peek_D3D_Base_Texture(), 0);
	RenderResources::Generate_Texture_Levels(Peek_D3D_Base_Texture());
	if (WW3D::Get_Texture_Reduction()) {
		RenderResources::Set_Texture_First_Level(Peek_D3D_Base_Texture(), WW3D::Get_Texture_Reduction());
	}
	return(surface_desc.height);
}


//=============================================================================
// TerrainTextureClass::setLOD
//=============================================================================
/** Sets the lod of the texture to be loaded into the video card.  */
//=============================================================================
void TerrainTextureClass::setLOD(Int LOD)
{
	if (Peek_D3D_Base_Texture()) RenderResources::Set_Texture_First_Level(Peek_D3D_Base_Texture(), LOD);
}
//=============================================================================
// TerrainTextureClass::update
//=============================================================================
/** Sets the tile bitmap data into the texture.  The tiles are placed with 4
	pixel borders around them, so that when the tiles are scaled and bilinearly
	interpolated, you don't get seams between the tiles.  */
//=============================================================================
Bool TerrainTextureClass::updateFlat(WorldHeightMap *htMap, Int xCell, Int yCell, Int cellWidth, Int pixelsPerCell)
{
	RenderImageDescription surface_desc;
	RenderLockedImage locked_rect;
	RenderResources::Get_Texture_Description(Peek_D3D_Base_Texture(), 0, surface_desc);
	DEBUG_ASSERTCRASH((Int)surface_desc.width == cellWidth*pixelsPerCell, ("Bitmap too small."));
	DEBUG_ASSERTCRASH((Int)surface_desc.height == cellWidth*pixelsPerCell, ("Bitmap too small."));
	if (surface_desc.width != cellWidth*pixelsPerCell) {
		return false;
	}

	RenderResources::Lock_Texture(Peek_D3D_Base_Texture(), 0, locked_rect);


	if (locked_rect.bits != nullptr && surface_desc.format == WW3D_FORMAT_A1R5G5B5) {

		Int pixelBytes = 2;
		Int cellX, cellY;
		for (cellX = 0; cellX < cellWidth; cellX++) {
			for (cellY = 0; cellY < cellWidth; cellY++) {
				UnsignedByte *pBGRX_data = ((UnsignedByte*)locked_rect.bits);
				UnsignedByte *pBGR = htMap->getPointerToTileData(xCell+cellX, yCell+cellY, pixelsPerCell);
				if (pBGR == nullptr) continue; // past end of defined terrain. [3/24/2003]
				Int k, l;
				for (k=pixelsPerCell-1; k>=0; k--) {
					UnsignedByte *pBGRX = pBGRX_data + (pixelsPerCell*(cellWidth-cellY-1)+k)*surface_desc.width*pixelBytes +
						cellX*pixelsPerCell*pixelBytes;
					for (l=0; l<pixelsPerCell; l++) {
						*((Short*)pBGRX) = 0x8000 + ((pBGR[2]>>3)<<10) + ((pBGR[1]>>3)<<5) + (pBGR[0]>>3);
						pBGRX +=pixelBytes;
						pBGR +=TILE_BYTES_PER_PIXEL;
					}
				}
			}
		}
	}

	RenderResources::Unlock_Texture(Peek_D3D_Base_Texture(), 0);
	RenderResources::Generate_Texture_Levels(Peek_D3D_Base_Texture());
	return(surface_desc.height);
}

//=============================================================================
// TerrainTextureClass::Apply
//=============================================================================
/** Sets the texture as the current D3D texture, and does some custom setup
(standard D3D setup, but beyond the scope of W3D).  */
//=============================================================================
void TerrainTextureClass::Apply(unsigned int stage)
{
	// Do the base apply.
	TextureClass::Apply(stage);
}

/******************************************************************************
						AlphaTerrainTextureClass
******************************************************************************/
//-----------------------------------------------------------------------------
//         Public Functions
//-----------------------------------------------------------------------------

//=============================================================================
// AlphaTerrainTextureClass::AlphaTerrainTextureClass
//=============================================================================
/** Constructor. Calls parent constructor to creat a throw away 8x8 texture,
then uses the base texture's D3D texture. This way the base tiles pass, drawn
using TerrainTextureClass shares the same texture with the blended edges pass,
saving lots of texture memory, and preventing seams between blended tiles. */
//=============================================================================
AlphaTerrainTextureClass::AlphaTerrainTextureClass( TextureClass *pBaseTex ):
	TextureClass(8, 8,
		WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_1 )
{
	// Attach the base texture's d3d texture.
	Set_D3D_Base_Texture(pBaseTex->Peek_D3D_Base_Texture());
}


//=============================================================================
// AlphaTerrainTextureClass::Apply
//=============================================================================
/** Sets the texture as the current D3D texture, and does some custom setup.
This is only applied to stage 0, in a pass of its own that blends onto the
base texture.
(standard D3D setup, but beyond the scope of W3D). */
//=============================================================================
void AlphaTerrainTextureClass::Apply(unsigned int stage)
{
	// Do the base apply.
	TextureClass::Apply(stage);

	// Set the bilinear or trilinear filtering.
	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(stage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(stage, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(stage, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(stage, RenderTextureFilter_Point);
	}
	// Since we are using multiple distinct tiles, the textures doesn't wrap, so clamp it.
	Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
	// Now setup the texture pipeline.
	if (stage==0) {
		// Modulate the diffuse color with the texture as lighting comes from diffuse.
		Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
		Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_Modulate);
		Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Modulate);
		Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 1);
		// Blend the result using the alpha. (came from diffuse mod texture)
		Renderer::Set_Alpha_Blend_Enable(true);
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
		// Disable stage 2.
		Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
		Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
	}
}


/******************************************************************************
						LightMapTerrainTextureClass
******************************************************************************/
//-----------------------------------------------------------------------------
//         Public Functions
//-----------------------------------------------------------------------------

//=============================================================================
// LightMapTerrainTextureClass::LightMapTerrainTextureClass
//=============================================================================
/** Constructor. Calls parent constructor to load the .tga texture. */
//=============================================================================
LightMapTerrainTextureClass::LightMapTerrainTextureClass(AsciiString name, MipCountType mipLevelCount) :
TextureClass(name.isEmpty()?"TSNoiseUrb.tga":name.str(),name.isEmpty()?"TSNoiseUrb.tga":name.str(), mipLevelCount )
{
	Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_BEST);
	Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_BEST);
	Get_Filter().Set_U_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_REPEAT);
	Get_Filter().Set_V_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_REPEAT);
}

//=============================================================================
// LightMapTerrainTextureClass::Apply
//=============================================================================
/** Sets the texture as the current D3D texture, and does some custom setup.
The LightMapTerrainTextureClass may be applied by itself, or with the
CloudMapTerrainTextureClass.  This may be applied in either single pass,
as the second texture in the pipe,
or multipass.  If stage==0, we are doing multipass and we set up the pipe
for a single texture.  If stage==1, then we are doing a single pass, and we
set up the pipe so that we blend onto the cloud map texture in stage 0.
Also, texture is mapped using the x/y coordinates of the map, saving us
yet another set of uv coordinates.
(standard D3D setup, but beyond the scope of W3D). */
//=============================================================================
void LightMapTerrainTextureClass::Apply(unsigned int stage)
{
	TextureClass::Apply(stage);
}


/******************************************************************************
						AlphaEdgeTextureClass
******************************************************************************/
//-----------------------------------------------------------------------------
//         Public Functions
//-----------------------------------------------------------------------------

/**
* AlphaEdgeTextureClass - Generates the alpha edge blending for terrain.
*
*/
AlphaEdgeTextureClass::AlphaEdgeTextureClass( int height, MipCountType mipLevelCount) :
//	TextureClass("EdgingTemplate.tga","EdgingTemplate.tga", mipLevelCount )
	TextureClass(TEXTURE_WIDTH, height, WW3D_FORMAT_A8R8G8B8, mipLevelCount )
{

}

int AlphaEdgeTextureClass::update256(WorldHeightMap *htMap)
{
	return 1;
}

int AlphaEdgeTextureClass::update(WorldHeightMap *htMap)
{
	RenderImageDescription surface_desc;
	RenderLockedImage locked_rect;
	RenderResources::Lock_Texture(Peek_D3D_Base_Texture(), 0, locked_rect);
	RenderResources::Get_Texture_Description(Peek_D3D_Base_Texture(), 0, surface_desc);

	Int tilePixelExtent = TILE_PIXEL_EXTENT; // blend tiles are 1/4 tiles.
//	Int tilesPerRow = surface_desc.width / (tilePixelExtent+8);

//	Int numRows = surface_desc.height/(tilePixelExtent+8);

	if (locked_rect.bits != nullptr && surface_desc.format == WW3D_FORMAT_A8R8G8B8) {
		Int cellX, cellY;
		for (cellX = 0; (UnsignedInt)cellX < surface_desc.width; cellX++) {
			for (cellY = 0; cellY < surface_desc.height; cellY++) {
				UnsignedByte *pBGR = ((UnsignedByte *)locked_rect.bits)+(cellY*surface_desc.width+cellX)*4;
				pBGR[2] = 255-cellY/2;
				pBGR[0] = cellX/2;
				pBGR[3] = cellX/2;  // alpha.
				pBGR[3] = 128;  // alpha.
			}
		}
		Int tileNdx;
		Int pixelBytes = 4;
		for (tileNdx=0; tileNdx < htMap->m_numEdgeTiles; tileNdx++) {
			TileData *pTile = htMap->getEdgeTile(tileNdx);
			if (!pTile) continue;
			ICoord2D position = pTile->m_tileLocationInTexture;
			if (position.x<=0) continue; // all real edge offsets start at 4.  jba.
			Int i,j;
			Int column = position.x;
			for (j=0; j<tilePixelExtent; j++) {
				Int row = position.y+j;
				UnsignedByte *pBGR = htMap->getEdgeTile(tileNdx)->getRGBDataForWidth(tilePixelExtent);
				pBGR += (tilePixelExtent-1-j)*TILE_BYTES_PER_PIXEL*tilePixelExtent; // invert to match.
				UnsignedByte *pBGRX = ((UnsignedByte*)locked_rect.bits) +
							(row)*surface_desc.width*pixelBytes;
				pBGRX += column*pixelBytes;

				for (i=0; i<tilePixelExtent; i++) {
					pBGRX[0] = pBGR[0];  //r
					pBGRX[1] = pBGR[1];	//g
					pBGRX[2] = pBGR[2];	//b
					if (pBGR[0]==0 && pBGR[1]==0 && pBGR[2]==0) {
						pBGRX[3] = 0x80;
					} else if (pBGR[0]==0xff && pBGR[1]==0xff && pBGR[2]==0xff) {
						pBGRX[3] = 0x00;
					}	else {
						pBGRX[3] = 0xff;
					}

					pBGRX += pixelBytes;
					pBGR += TILE_BYTES_PER_PIXEL;
				}
			}
		}
	}
	RenderResources::Unlock_Texture(Peek_D3D_Base_Texture(), 0);
	RenderResources::Generate_Texture_Levels(Peek_D3D_Base_Texture());
	return(surface_desc.height);
}

void AlphaEdgeTextureClass::Apply(unsigned int stage)
{
	// Do the base apply.
	TextureClass::Apply(stage);
}


/******************************************************************************
						CloudMapTerrainTextureClass
******************************************************************************/
//-----------------------------------------------------------------------------
//         Public Functions
//-----------------------------------------------------------------------------

//=============================================================================
// CloudMapTerrainTextureClass::CloudMapTerrainTextureClass
//=============================================================================
/** Constructor. Calls parent constructor to load the .tga texture, and sets
up the "sliding" parameters for the clouds to slide over the terrain. */
//=============================================================================
//@todo - Allow adjustment of the cloud slide rate, and lose the hard coded "cloudmap.tga"
CloudMapTerrainTextureClass::CloudMapTerrainTextureClass(MipCountType mipLevelCount) :
	TextureClass("TSCloudMed.tga","TSCloudMed.tga", mipLevelCount )
{
	Get_Filter().Set_Mip_Mapping( TextureFilterClass::FILTER_TYPE_FAST );
	m_xSlidePerSecond = -0.02f;
	m_ySlidePerSecond =  1.50f * m_xSlidePerSecond;
	m_curTick = 0;
	m_xOffset = 0;
	m_yOffset = 0;

}

//=============================================================================
// CloudMapTerrainTextureClass::Apply
//=============================================================================
/** Sets the texture as the current D3D texture, and does some custom setup.
The CloudMapTerrainTextureClass may be applied by itself, or with the
LightMapTerrainTexture.  This may be applied in either single pass,
as the first texture in the pipe with LightMapTerrainTextureClass as the
second stage of the pape, or multipass.  We setup for stage 0, assuming that
we are the only texture, as LightMapTerrainTexture will adjust for multitexture
if it is applied to stage 1.
Also, texture is mapped using the x/y coordinates of the map, saving us
yet another set of uv coordinates.
(standard D3D setup, but beyond the scope of W3D). */
//=============================================================================
void CloudMapTerrainTextureClass::Apply(unsigned int stage)
{
	// Do the base apply.
	TextureClass::Apply(stage);
}

//=============================================================================
// CloudMapTerrainTextureClass::restore
//=============================================================================
/** Cleans up any custom settings to the texturing pipeline that may not be
understood by w3d. */
//=============================================================================
void CloudMapTerrainTextureClass::restore()
{
	Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
	Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_Modulate);
	Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Disable);

	Renderer::Set_Texture_Address(0, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Texture_Transform_Count(0, 0);

	Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Diffuse);
	Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Modulate);
	Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);

	Renderer::Set_Texture_Address(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Alpha_Blend_Enable(false);
	Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);


	if (TheGlobalData && !TheGlobalData->m_multiPassTerrain)
	{
		///@todo: Remove 8-Stage Nvidia hack after drivers are fixed.
		//This method is a backdoor specific to Nvidia based cards.  It will fail on
		//other hardware.  Allows single pass blend of 2 textures and post modulate diffuse.
		Int i;
		for (i=0; i<8; i++) {
			Renderer::Set_Texture_Stage_Color_Op(i, RenderStageOp_Disable);
			Renderer::Set_Texture_Coord_Source(i, RenderTexcoordSource_MeshUV, i);
			Renderer::Set_Texture_Stage_Color_Args(i, RenderStageArg_Texture, RenderStageArg_Diffuse);
			Renderer::Set_Texture_Stage_Alpha_Op(i, RenderStageOp_Disable);
			Renderer::Set_Texture_Stage_Alpha_Args(i, RenderStageArg_Texture, RenderStageArg_Diffuse);

			Renderer::Apply_Texture(i, nullptr);
		}
	}
}

/******************************************************************************
						ScorchTextureClass
******************************************************************************/
//-----------------------------------------------------------------------------
//         Public Functions
//-----------------------------------------------------------------------------

//=============================================================================
// ScorchTextureClass::ScorchTextureClass
//=============================================================================
/** Constructor. Calls parent constructor to load the .tga texture. */
//=============================================================================
/// @todo - get "EXScorch01.tga" from not hard coded location.
ScorchTextureClass::ScorchTextureClass(MipCountType mipLevelCount) :
	TextureClass("EXScorch01.tga","EXScorch01.tga", mipLevelCount )
// Hack to disable texture reduction.
//	TextureClass("EXScorch01.tga","EXScorch01.tga", mipLevelCount,WW3D_FORMAT_UNKNOWN,true,false)
{
}

//=============================================================================
// ScorchTextureClass::Apply
//=============================================================================
/** Sets the texture as the current D3D texture, and does some custom setup.
The ScorchTextureClass is applied by iteself, as it's mesh is a subset of the
terrain mesh.
(standard D3D setup, but beyond the scope of W3D). */
//=============================================================================
void ScorchTextureClass::Apply(unsigned int stage)
{
	// Do the base apply.
	TextureClass::Apply(stage);
	// Setup bilinear or trilinear filtering as specified in global data.
	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(stage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(stage, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(stage, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(stage, RenderTextureFilter_Point);
	}

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
	// Now setup the texture pipeline.

	Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
	Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_Modulate);
	Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_SelectArg1);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Alpha_Blend_Enable(true);
	Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);

	Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
	Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
}


