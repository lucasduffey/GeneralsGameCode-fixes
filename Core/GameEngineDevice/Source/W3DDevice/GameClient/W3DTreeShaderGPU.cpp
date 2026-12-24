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

// The version of W3DTreeShader for the platforms without Direct3D.

#include "W3DDevice/GameClient/W3DTreeShader.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/VertexSway.h"

W3DTreeShader::W3DTreeShader() :
	m_vertexShader(0)
{
}

void W3DTreeShader::load()
{
}

void W3DTreeShader::release()
{
}

void W3DTreeShader::begin(const Vector3 *swayFactors, Int count)
{
	VertexSway::Set(swayFactors, count);
}

void W3DTreeShader::apply()
{
}

void W3DTreeShader::end()
{
	VertexSway::Clear();
	// W3DShaderManager::setShroudTex changed these.
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
	Renderer::Set_Texture_Transform_Count(1, 0);
}
