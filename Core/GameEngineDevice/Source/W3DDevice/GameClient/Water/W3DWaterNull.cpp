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

// The part of WaterRenderObjClass that needs Direct3D, for builds without it. No water surface is drawn.

#include "W3DDevice/GameClient/W3DWater.h"
#include "W3DDevice/GameClient/W3DWaterTracks.h"

void WaterRenderObjClass::ReleaseResources()
{
	if (m_waterTrackSystem)
		m_waterTrackSystem->ReleaseResources();
}

void WaterRenderObjClass::ReAcquireResources()
{
	if (m_waterTrackSystem)
		m_waterTrackSystem->ReAcquireResources();
}

void WaterRenderObjClass::releaseBumpTextures()
{
}

void WaterRenderObjClass::allocateGridBuffers()
{
}

void WaterRenderObjClass::fillWhiteTexture()
{
}

void WaterRenderObjClass::setTimeOfDay(TimeOfDay tod)
{
	m_tod=tod;
}

void WaterRenderObjClass::updateRenderTargetTextures(CameraClass *cam)
{
}

void WaterRenderObjClass::renderWater()
{
}

void WaterRenderObjClass::renderWaterMesh()
{
}

void WaterRenderObjClass::drawSea(RenderInfoClass & rinfo)
{
}
