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

#pragma once

#include "Lib/BaseType.h"

class Vector3;

//-----------------------------------------------------------------------------
/** Lets the vertices of W3DTreeBuffer sway in the wind. Each platform has its own version: W3DTreeShaderDX8.cpp
	runs shaders\Trees.vso, and W3DTreeShaderGPU.cpp uses the shader of the renderer. */
//-----------------------------------------------------------------------------
class W3DTreeShader
{
public:
	W3DTreeShader();

	void load();	///< Without the hardware or the file for it, the trees are drawn without sway.
	void release();

	void begin(const Vector3 *swayFactors, Int count);	///< Call after the textures are applied.
	void apply();	///< Call before every draw call, after the render state is applied.
	void end();

private:
	UnsignedInt m_vertexShader;	///< Handle of Direct3D, or 0.
};
