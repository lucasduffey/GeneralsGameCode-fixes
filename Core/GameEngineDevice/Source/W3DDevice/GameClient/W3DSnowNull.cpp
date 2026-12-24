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

// Snow for builds without Direct3D. The snow still falls in time, but is not drawn.

#include "Common/Debug.h"
#include "W3DDevice/GameClient/W3DSnow.h"
#include "WW3D2/ww3d.h"
#include <math.h>

W3DSnowManager::W3DSnowManager()
{
	m_indexBuffer=nullptr;
	m_snowTexture=nullptr;
	m_VertexBufferD3D=nullptr;
}

W3DSnowManager::~W3DSnowManager()
{
}

void W3DSnowManager::init()
{
	SnowManager::init();
	DEBUG_LOG(("Snow is not drawn on this platform"));
}

void W3DSnowManager::ReleaseResources()
{
}

Bool W3DSnowManager::ReAcquireResources()
{
	return TRUE;
}

void W3DSnowManager::updateIniSettings()
{
	SnowManager::updateIniSettings();
}

void W3DSnowManager::reset()
{
	SnowManager::reset();
}

void W3DSnowManager::update()
{
	m_time += WW3D::Get_Logic_Frame_Time_Seconds();

	//find current time offset, adjusting for overflow
	m_time=fmod(m_time,m_fullTimePeriod);
}

void W3DSnowManager::render(RenderInfoClass &rinfo)
{
}
