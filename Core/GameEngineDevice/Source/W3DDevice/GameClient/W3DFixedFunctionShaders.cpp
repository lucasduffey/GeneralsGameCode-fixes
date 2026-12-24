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

#include "W3DDevice/GameClient/W3DFixedFunctionShaders.h"

#include "Common/GlobalData.h"
#include "W3DDevice/GameClient/HeightMap.h"
#include "W3DDevice/GameClient/W3DShroud.h"
#include "WW3D2/vertmaterial.h"
#include "WW3D2/ww3d.h"

W3DShaderInterface *W3DShaders[W3DShaderManager::ST_MAX];
Int W3DShadersPassCount[W3DShaderManager::ST_MAX];
TextureClass *W3DShaderManager::m_Textures[8];
W3DShaderManager::ShaderTypes W3DShaderManager::m_currentShader;
Int W3DShaderManager::m_currentShaderPass;

TerrainShader2Stage terrainShader2Stage;
FlatTerrainShader2Stage flatTerrainShader2Stage;
ShroudTextureShader shroudTextureShader;
CloudTextureShader cloudTextureShader;
RoadShader2Stage roadShader2Stage;

static Matrix4x4 getInverseView()
{
	Matrix4x4 view;
	Renderer::Get_Transform(RenderTransform_View, view);
	return view.Inverse();
}

Matrix4x4 W3DGetGroundTextureTransform(float scale, float uOffset, float vOffset)
{
	Matrix4x4 scaling;
	scaling.Make_Scale(scale, scale, 1.0f);
	Matrix4x4 offset;
	offset.Make_Translation(uOffset, vOffset, 0.0f);
	return offset * (scaling * getInverseView());
}

Matrix4x4 W3DGetNoiseTextureTransform()
{
	const float STRETCH_FACTOR = (float)(1/(63.0*MAP_XY_FACTOR/2)); /* covers 63/2 tiles */

	Matrix4x4 scale;
	scale.Make_Scale(STRETCH_FACTOR, STRETCH_FACTOR, 1.0f);
	return scale * getInverseView();
}

Matrix4x4 W3DGetCloudTextureTransform()
{
	Matrix4x4 offset;
	offset.Make_Translation(terrainShader2Stage.m_xOffset, terrainShader2Stage.m_yOffset, 0.0f);
	return offset * W3DGetNoiseTextureTransform();
}

Matrix4x4 W3DGetShroudTextureTransform(W3DShroud &shroud)
{
	///@todo: All this code really only need to be done once per camera/view.  Find a way to optimize it out.

	//We need to make all world coordinates be relative to the heightmap data origin since that
	//is where the shroud begins.
	float xoffset = 0;
	float yoffset = 0;
	Real width=shroud.getCellWidth();
	Real height=shroud.getCellHeight();

	if (TheTerrainRenderObject->getMap())
	{
		//subtract origin position from all coordinates.  Origin is shifted by 1 cell width/height to allow for unused border texels.
		xoffset = -(float)shroud.getDrawOriginX() + width;
		yoffset = -(float)shroud.getDrawOriginY() + height;
	}

	Matrix4x4 offset;
	offset.Make_Translation(xoffset, yoffset, 0.0f);

	//We need to scale so shroud texel stretches over one full terrain cell.  Each texel
	//is 1/128 the size of full texture. (assuming 128x128 vid-mem texture).
	width = 1.0f/(width*shroud.getTextureWidth());
	height = 1.0f/(height*shroud.getTextureHeight());
	Matrix4x4 scale;
	scale.Make_Scale(width, height, 1.0f);

	return scale * (offset * getInverseView());
}

Int ShroudTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_SHROUD_TEXTURE]=&shroudTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_SHROUD_TEXTURE]=1;

	return TRUE;
}

//Setup a texture projection in the given stage that applies our shroud.
Int ShroudTextureShader::set(Int stage)
{
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	Renderer::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
	Renderer::Set_Texture(stage, W3DShaderManager::getShaderTexture(0));	//shroud always stored in texture 0

	if (stage == 0)
	{
#if defined(RTS_DEBUG)
	if (TheGlobalData && TheGlobalData->m_fogOfWarOn)
		Renderer::Set_Shader(ShaderClass::_PresetAlphaSpriteShader);
	else
		Renderer::Set_Shader(ShaderClass::_PresetMultiplicativeSpriteShader);
#else
	Renderer::Set_Shader(ShaderClass::_PresetMultiplicativeSpriteShader);
#endif
	}
	Renderer::Apply_Render_State_Changes();

	Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(stage, 2);
	Renderer::Set_Depth_Compare(RenderCompare_Equal);

	W3DShroud *shroud;
	if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
	{
		Renderer::Set_Texture_Transform(stage, W3DGetShroudTextureTransform(*shroud));
	}
	m_stageOfSet=stage;
	return TRUE;
}

void ShroudTextureShader::reset()
{
	Renderer::Set_Texture(m_stageOfSet,nullptr);
	Renderer::Set_Depth_Compare(RenderCompare_LessEqual);
	Renderer::Set_Texture_Coord_Source(m_stageOfSet, RenderTexcoordSource_MeshUV, m_stageOfSet);
	Renderer::Set_Texture_Transform_Count(m_stageOfSet, 0);
}

Int TerrainShader2Stage::init()
{
	//initialize settings for uv animated clouds
	m_xSlidePerSecond = -0.02f;
	m_ySlidePerSecond =  1.50f * m_xSlidePerSecond;
	m_xOffset = 0;
	m_yOffset = 0;

	//no special device validation needed - anything in our min spec should handle this.

	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE]=2;
	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=3;
	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=3;
	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=3;

	return TRUE;
}

void TerrainShader2Stage::reset()
{
	ShaderClass::Invalidate();

	//Free references to textures
	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
}

void TerrainShader2Stage::updateCloud()
{
	const float frame_time = WW3D::Get_Logic_Frame_Time_Seconds();
	m_xOffset += m_xSlidePerSecond * frame_time;
	m_yOffset += m_ySlidePerSecond * frame_time;

	// This moves offsets towards zero when smaller -1.0 or larger 1.0
	m_xOffset -= (Int)m_xOffset;
	m_yOffset -= (Int)m_yOffset;
}

Int TerrainShader2Stage::set(Int pass)
{
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();

	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Point, RenderTextureFilter_Point);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	}

	switch (pass)
	{
		case 0:
			Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(0));
			Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
			Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_Modulate);
			Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Disable);
			Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
			Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
			Renderer::Set_Alpha_Blend_Enable(false);
			break;
		case 1:
			Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(1));
			Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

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
			break;
		case 2:
			// Noise/cloud pass

			//these states apply to all noise/cloud combination passes
			Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
			Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_SelectArg1);
			Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Disable);

			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(0, 2);
			Renderer::Set_Texture_Address(0, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

			//blend into frame buffer
			Renderer::Set_Alpha_Blend_Enable(true);
			Renderer::Set_Blend_Factors(RenderBlend_DestColor, RenderBlend_Zero);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_TERRAIN_BASE_NOISE12)
			{
				//setup cloud pass
				Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));

				Renderer::Set_Texture_Transform(0, W3DGetCloudTextureTransform());
				//clouds always need bilinear filtering
				Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

				//setup noise pass
				Renderer::Bind_Texture_Raw(1, W3DShaderManager::getShaderTexture(3));

				Renderer::Set_Texture_Transform(1, W3DGetNoiseTextureTransform());
				//noise always needs point/linear filtering.  Why point!?
				Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);

				Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
				Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Modulate);
				Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
				Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
				// Two output coordinates are used.
				Renderer::Set_Texture_Transform_Count(1, 2);

				Renderer::Set_Texture_Address(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
			}
			else
			{
				//only 1 noise or cloud texture
				// Now setup the texture pipeline.
				if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_TERRAIN_BASE_NOISE1)
				{
					//setup cloud pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));
					Renderer::Set_Texture_Transform(0, W3DGetCloudTextureTransform());
					Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				}
				else
				{
					//setup noise pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(3));
					Renderer::Set_Texture_Transform(0, W3DGetNoiseTextureTransform());
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);
				}

				Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
				Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
			}
			break;
	}

	return TRUE;
}

Int FlatTerrainShader2Stage::init()
{
	//no special device validation needed - anything in our min spec should handle this.

	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE]=1;
	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1]=2;
	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2]=2;
	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12]=2;

	return TRUE;
}

void FlatTerrainShader2Stage::reset()
{
	ShaderClass::Invalidate();

	//Free references to textures
	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
}

Int FlatTerrainShader2Stage::set(Int pass)
{
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();

	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Point, RenderTextureFilter_Point);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);
	}

	switch (pass)
	{
		case 0:

			Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
			if (W3DShaderManager::getShaderTexture(0)) {
				Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(0));
				Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Current);
				Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_Modulate);
				Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Disable);

				Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
				Renderer::Set_Texture_Transform_Count(0, 2);

				W3DShroud *shroud;
				if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
				{
					Renderer::Set_Texture_Transform(0, W3DGetShroudTextureTransform(*shroud));
				}
			}	else {
				Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_SelectArg2);
				Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
			}
			Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Disable);

			Renderer::Set_Texture_Address(1, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
			Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Modulate);
			Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 0);
			Renderer::Set_Texture_Transform_Count(1, 0);
			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 0);
			Renderer::Set_Alpha_Blend_Enable(false);
			break;
		case 1:
			// Noise/cloud pass

			//these states apply to all noise/cloud combination passes
			Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
			Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_SelectArg1);
			Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Disable);

			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(0, 2);
			Renderer::Set_Texture_Address(0, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

			//blend into frame buffer
			Renderer::Set_Alpha_Blend_Enable(true);
			Renderer::Set_Blend_Factors(RenderBlend_DestColor, RenderBlend_Zero);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12)
			{
				//setup cloud pass

				Renderer::Set_Texture_Transform(0, W3DGetCloudTextureTransform());
				//clouds always need bilinear filtering
				Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));

				//setup noise pass

				Renderer::Set_Texture_Transform(1, W3DGetNoiseTextureTransform());
				//noise always needs point/linear filtering.  Why point!?
				Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);

				Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
				Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Modulate);
				Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
				Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
				// Two output coordinates are used.
				Renderer::Set_Texture_Transform_Count(1, 2);

				Renderer::Set_Texture_Address(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
				Renderer::Bind_Texture_Raw(1, W3DShaderManager::getShaderTexture(3));
			}
			else
			{
				//only 1 noise or cloud texture
				// Now setup the texture pipeline.
				if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1)
				{
					//setup cloud pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));
					Renderer::Set_Texture_Transform(0, W3DGetCloudTextureTransform());
					Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				}
				else
				{
					//setup noise pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(3));
					Renderer::Set_Texture_Transform(0, W3DGetNoiseTextureTransform());
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);
				}

				Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
				Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
			}
			break;
	}

	return TRUE;
}

Int CloudTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_CLOUD_TEXTURE]=&cloudTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_CLOUD_TEXTURE]=1;

	return TRUE;
}

/**Setup a certain texture stage to project our cloud texture*/
Int CloudTextureShader::set(Int stage)
{
	//Get a texture matrix that applies the current cloud position
	Renderer::Set_Texture_Transform(stage, W3DGetCloudTextureTransform());

	Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(stage, 2);
	Renderer::Set_Texture_Min_Mag_Filter(stage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	Renderer::Set_Texture_Address(stage, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

	Renderer::Set_Texture_Stage_Color_Args(stage, RenderStageArg_Texture, RenderStageArg_Current);
	Renderer::Set_Texture_Stage_Color_Op(stage, RenderStageOp_Modulate);
	Renderer::Set_Texture_Stage_Alpha_Args(stage, RenderStageArg_Texture, RenderStageArg_Current);
	Renderer::Set_Texture_Stage_Alpha_Op(stage, RenderStageOp_Modulate);

	Renderer::Bind_Texture_Raw(stage, W3DShaderManager::getShaderTexture(stage));

	m_stageOfSet=stage;
	return TRUE;
}

void CloudTextureShader::reset()
{
	//Free reference to texture
	Renderer::Bind_Texture_Raw(m_stageOfSet, nullptr);
	//Turn off texture projection
	Renderer::Set_Texture_Transform_Count(m_stageOfSet, 0);
	Renderer::Set_Texture_Coord_Source(m_stageOfSet, RenderTexcoordSource_MeshUV, m_stageOfSet);

	Renderer::Set_Texture_Stage_Color_Op(m_stageOfSet, RenderStageOp_Disable);
	Renderer::Set_Texture_Stage_Alpha_Op(m_stageOfSet, RenderStageOp_Disable);
}

Int RoadShader2Stage::init()
{
	//no special device validation needed - anything in our min spec should handle this.
	W3DShaders[W3DShaderManager::ST_ROAD_BASE]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE]=1;
	W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE1]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE1]=1;
	W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE2]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE2]=1;
	W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE12]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE12]=2;

	return TRUE;
}

Int RoadShader2Stage::set(Int pass)
{
	//First stage always contains base texture.
	Renderer::Set_Texture(0,W3DShaderManager::getShaderTexture(0));
	//Force system to apply world/view transforms.
	Renderer::Apply_Render_State_Changes();

	Renderer::Set_Depth_Compare(RenderCompare_LessEqual);
	Renderer::Set_Depth_Write_Enable(false);
	Renderer::Set_Lighting_Enable(false);

	// Modulate the diffuse color with the texture as lighting comes from diffuse.
	Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
	Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_Modulate);
	Renderer::Set_Texture_Stage_Alpha_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
	Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_Modulate);

	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Alpha_Blend_Enable(true);	//blend roads into terrain

	if (pass == 0)
	{
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);

		if (W3DShaderManager::getCurrentShader() >= W3DShaderManager::ST_ROAD_BASE_NOISE1)
		{
			//second texture unit will contain a noise pass

			if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex)
				Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
			else
				Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);

			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(1, 2);

			Renderer::Set_Texture_Address(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

			Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
			Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Modulate);
			Renderer::Set_Texture_Stage_Alpha_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
			Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Modulate);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_ROAD_BASE_NOISE12)
			{
				//full shader, apply noise 1 in pass 0.
				Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(1));
				Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

				Renderer::Set_Texture_Transform(1, W3DGetCloudTextureTransform());
			}
			else
			{
				//single noise texture shader
				if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_ROAD_BASE_NOISE1)
				{
					//cloud map
					Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(1));
					Renderer::Set_Texture_Transform(1, W3DGetCloudTextureTransform());
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				}
				else
				{
					//light map
					Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(2));
					Renderer::Set_Texture_Transform(1, W3DGetNoiseTextureTransform());
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);
				}
			}
		}
		else
		{
			//just base texturing
			Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
			Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
		}
	}
	else
	{
		//pass 1, apply additional noise pass

		if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex)
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
		else
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);

		Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(2));

		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);

		Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
		// Two output coordinates are used.
		Renderer::Set_Texture_Transform_Count(1, 2);

		Renderer::Set_Texture_Address(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

		//Copy alpha channel into stage 1 but mask out color channel by replacing with white.
		Renderer::Set_Texture_Stage_Color_Args(0, RenderStageArg_Texture, RenderStageArg_DiffuseAlpha);
		Renderer::Set_Texture_Stage_Color_Op(0, RenderStageOp_SelectArg2);
		Renderer::Set_Texture_Stage_Alpha_Args(0, RenderStageArg_Texture, RenderStageArg_Diffuse);
		Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_SelectArg1);

		Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
		Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_BlendCurrentAlpha);
		Renderer::Set_Texture_Stage_Alpha_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
		Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);

		//Modulate into existing roads with clouds applied. - only apply where roads are transparent by
		//using road texture as a mask.
		Renderer::Set_Blend_Factors(RenderBlend_Zero, RenderBlend_SrcColor);

		//Stage 0 does not use this. Stage 1 keeps the transform of pass 0.
		Renderer::Set_Texture_Transform(0, W3DGetNoiseTextureTransform());
	}

	return TRUE;
}

void RoadShader2Stage::reset()
{
	ShaderClass::Invalidate();

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
}

void W3DShaderManager::updateCloud()
{
	terrainShader2Stage.updateCloud();
}

// W3DShaderManager::getShaderPasses =======================================================
/** Return number of renderig passes required in perform the desired shader on current
	hardware.  App will need to re-render the polygons this many times to complete the
	effect.
 */
//=============================================================================
Int W3DShaderManager::getShaderPasses(ShaderTypes shader)
{
	return W3DShadersPassCount[shader];
}

// W3DShaderManager::setShader =======================================================
/** Must call this method before each rendering pass in order to perform proper D3D
	setup for each shader.
 */
//=============================================================================
Int W3DShaderManager::setShader(ShaderTypes shader, Int pass)
{
	if (shader == m_currentShader && pass == m_currentShaderPass)
		return TRUE;	//shader is already set
	m_currentShader=shader;
	m_currentShaderPass = pass;
	if (W3DShaders[shader])
		return W3DShaders[shader]->set(pass);
	return FALSE;
}

// W3DShaderManager::resetShader =======================================================
/** Must call this method after all polygons and rendering passes have been submitted.
	This method allows D3D to reset itself to a default state that doesn't conflict
	with the WW3D2 Shader system.
 */
//=============================================================================
void W3DShaderManager::resetShader(ShaderTypes shader)
{
	if (m_currentShader == ST_INVALID)
		return;	//last shader is already reset.
	if (W3DShaders[shader])
		W3DShaders[shader]->reset();
	m_currentShader = ST_INVALID;
}

// W3DShaderManager::setShroudTex =======================================================
/** Puts the shroud texture into a texture stage.
 */
//=============================================================================
Int W3DShaderManager::setShroudTex(Int stage)
{
	W3DShroud *shroud;
	if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
	{
		Renderer::Set_Texture(stage, shroud->getShroudTexture());

		Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
		Renderer::Set_Texture_Transform_Count(stage, 2);
		Renderer::Set_Texture_Stage_Color_Args(stage, RenderStageArg_Texture, RenderStageArg_Current);
		Renderer::Set_Texture_Stage_Alpha_Args(stage, RenderStageArg_Texture, RenderStageArg_Current);
		Renderer::Set_Texture_Stage_Color_Op(stage, RenderStageOp_Modulate);
		Renderer::Set_Texture_Stage_Alpha_Op(stage, RenderStageOp_SelectArg2);


		Renderer::Set_Texture_Transform(stage, W3DGetShroudTextureTransform(*shroud));
		return TRUE;
	}
	return FALSE;
}
