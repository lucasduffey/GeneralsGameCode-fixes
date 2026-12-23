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

// The part of W3DTreeBuffer that needs Direct3D, for builds without it. The trees sway, topple and sink,
// but are not drawn.

#include "W3DDevice/GameClient/W3DTreeBuffer.h"

int W3DTreeBuffer::W3DTreeTextureClass::update(W3DTreeBuffer *buffer)
{
	Get_Filter().Set_U_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_CLAMP);
	Get_Filter().Set_V_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_CLAMP);

	return Get_Height();
}

void W3DTreeBuffer::W3DTreeTextureClass::setLOD(Int LOD) const
{
}

void W3DTreeBuffer::freeTreeShaders()
{
}

void W3DTreeBuffer::loadTreeShaders()
{
}

void W3DTreeBuffer::drawTreeBuffers(const Vector3 *swayFactor)
{
}
