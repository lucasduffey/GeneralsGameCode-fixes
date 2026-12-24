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

// The Direct3D version of W3DTreeShader. The source of the shader is Shaders/Trees.nvv in Zero Hour.

#include "W3DDevice/GameClient/BaseHeightMap.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"
#include "W3DDevice/GameClient/W3DShroud.h"
#include "W3DDevice/GameClient/W3DTreeShader.h"
#include "WW3D2/dx8wrapper.h"
#include "d3dx8math.h"

W3DTreeShader::W3DTreeShader() :
	m_vertexShader(0)
{
}

void W3DTreeShader::load()
{
	// The parts of a vertex and their registers in the shader.
	// DX8_FVF_XYZNDUV1
	DWORD Declaration[] =
	{
		D3DVSD_STREAM( 0 ),
		D3DVSD_REG( 0, D3DVSDT_FLOAT3 ),  // Position
		D3DVSD_REG( 1, D3DVSDT_FLOAT3 ),  // Normal
		D3DVSD_REG( 2, D3DVSDT_D3DCOLOR), // Diffuse color
		D3DVSD_REG( 7, D3DVSDT_FLOAT2 ),  // Tex coord
		D3DVSD_END()
	};

	DWORD vertexShader = 0;
	if (SUCCEEDED(W3DShaderManager::LoadAndCreateD3DShader("shaders\\Trees.vso", &Declaration[0], 0, true, &vertexShader)))
		m_vertexShader = vertexShader;
}

void W3DTreeShader::release()
{
	if (m_vertexShader)
		DX8Wrapper::_Get_D3D_Device8()->DeleteVertexShader(m_vertexShader);
	m_vertexShader = 0;
}

void W3DTreeShader::begin(const Vector3 *swayFactors, Int count)
{
	if (!m_vertexShader) {
		DX8Wrapper::Set_Vertex_Shader(DX8_FVF_XYZNDUV1);
		return;
	}

	D3DXMATRIX matProj, matView, matWorld;
	DX8Wrapper::_Get_DX8_Transform(D3DTS_WORLD, matWorld);
	DX8Wrapper::_Get_DX8_Transform(D3DTS_VIEW, matView);
	DX8Wrapper::_Get_DX8_Transform(D3DTS_PROJECTION, matProj);
	D3DXMATRIX mat;
	D3DXMatrixMultiply( &mat, &matView, &matProj );
	D3DXMatrixMultiply( &mat, &matWorld, &mat );
	D3DXMatrixTranspose( &mat, &mat );

	// c4  - Composite World-View-Projection Matrix
	DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  4, &mat,  4 );
	Vector4 noSway(0,0,0,0);
	DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  8, &noSway,  1 );

	// c8 - c8+count - the sway amount.
	for	(Int i=0; i<count; i++) {
		Vector4 sway4(swayFactors[i].X, swayFactors[i].Y, swayFactors[i].Z, 0);
		DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  9+i, &sway4,  1 );
	}

	W3DShroud *shroud;
	if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr) {
		// Setup shroud texture info [6/6/2003]
		float xoffset = 0;
		float yoffset = 0;
		Real width=shroud->getCellWidth();
		Real height=shroud->getCellHeight();

		xoffset = -(float)shroud->getDrawOriginX() + width;
		yoffset = -(float)shroud->getDrawOriginY() + height;
		Vector4 offset(xoffset, yoffset, 0, 0);
		DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  32, &offset,  1 );
		width = 1.0f/(width*shroud->getTextureWidth());
		height = 1.0f/(height*shroud->getTextureHeight());
		offset.Set(width, height, 1, 1);
		DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  33, &offset,  1 );

	} else {
		Vector4 offset(0,0,0,0);
		DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  32, &offset,  1 );
		DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(  33, &offset,  1 );
	}

	DX8Wrapper::Set_Vertex_Shader(m_vertexShader);
}

void W3DTreeShader::apply()
{
	if (m_vertexShader) {
		DX8Wrapper::_Get_D3D_Device8()->SetVertexShader(m_vertexShader);
		DX8Wrapper::_Get_D3D_Device8()->SetTextureStageState(0,  D3DTSS_TEXCOORDINDEX, 0);
		DX8Wrapper::_Get_D3D_Device8()->SetTextureStageState(1,  D3DTSS_TEXCOORDINDEX, 1);
		DX8Wrapper::_Get_D3D_Device8()->SetTextureStageState(1,  D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
	}
}

void W3DTreeShader::end()
{
	DX8Wrapper::Set_Vertex_Shader(DX8_FVF_XYZNDUV1);
	DX8Wrapper::Set_Pixel_Shader(0);
}
