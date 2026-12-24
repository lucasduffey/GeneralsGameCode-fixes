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

// Heat smudges for builds without Direct3D. The effect is reported as not supported by the hardware,
// so that the particle system does not create any smudges.

#include "Common/Debug.h"
#include "W3DDevice/GameClient/W3DSmudge.h"

SmudgeManager *TheSmudgeManager=nullptr;

W3DSmudgeManager::W3DSmudgeManager()
{
	m_smudgeGroup=nullptr;
	m_posBuffer=nullptr;
	m_RGBABuffer=nullptr;
	m_sizeBuffer=nullptr;
	m_backgroundTexture=nullptr;
	m_indexBuffer=nullptr;
	m_backBufferWidth=0;
	m_backBufferHeight=0;
}

W3DSmudgeManager::~W3DSmudgeManager()
{
}

void W3DSmudgeManager::init()
{
	SmudgeManager::init();
	m_hardwareSupportStatus=SMUDGE_SUPPORT_NO;
	DEBUG_LOG(("Heat smudges are not supported on this platform"));
}

void W3DSmudgeManager::reset()
{
	SmudgeManager::reset();
}

void W3DSmudgeManager::ReleaseResources()
{
}

void W3DSmudgeManager::ReAcquireResources()
{
}

void W3DSmudgeManager::render(RenderInfoClass &rinfo)
{
}
