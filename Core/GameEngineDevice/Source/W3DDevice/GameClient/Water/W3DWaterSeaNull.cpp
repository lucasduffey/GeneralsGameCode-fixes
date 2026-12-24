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

// What W3DWaterSea.cpp does on platforms without Direct3D 8. There is no reflecting sea, so water type 2 looks like type 0,
// and there are no pixel shaders, so water has no sparkles, as on graphics cards without them.

#include "W3DDevice/GameClient/W3DWater.h"

void WaterRenderObjClass::createDeviceResources()
{
}

void WaterRenderObjClass::releaseDeviceResources()
{
}

void WaterRenderObjClass::releaseBumpTextures()
{
}

void WaterRenderObjClass::bindPixelShader(DWORD pixelShader)
{
}

void WaterRenderObjClass::setTimeOfDay(TimeOfDay tod)
{
	m_tod=tod;
}

void WaterRenderObjClass::drawSea(RenderInfoClass & rinfo)
{
}
