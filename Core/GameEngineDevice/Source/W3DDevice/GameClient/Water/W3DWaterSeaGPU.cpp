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

// What W3DWaterSea.cpp does on platforms without Direct3D 8. There is no reflecting sea, so water type 2 looks like type 0.

#include "W3DDevice/GameClient/W3DWater.h"
#include "WW3D2/PixelProgram.h"

void WaterRenderObjClass::createDeviceResources()
{
	m_riverWaterPixelShader = PixelProgram::RiverWater;
	m_trapezoidWaterPixelShader = PixelProgram::LakeWater;
}

void WaterRenderObjClass::releaseDeviceResources()
{
	m_riverWaterPixelShader = 0;
	m_trapezoidWaterPixelShader = 0;
}

void WaterRenderObjClass::releaseBumpTextures()
{
}

void WaterRenderObjClass::bindPixelShader(DWORD pixelShader)
{
	PixelProgram::Set(static_cast<PixelProgram::Type>(pixelShader));
}

void WaterRenderObjClass::setTimeOfDay(TimeOfDay tod)
{
	m_tod=tod;
}

void WaterRenderObjClass::drawSea(RenderInfoClass & rinfo)
{
}
