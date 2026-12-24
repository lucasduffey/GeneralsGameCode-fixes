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

// Shadow volumes for builds without Direct3D. No shadow is ever created, as on hardware without a stencil buffer.

#include "Common/Debug.h"
#include "GameClient/Color.h"
#include "WWMath/aabox.h"
#include "W3DDevice/GameClient/W3DVolumetricShadow.h"

W3DVolumetricShadowManager *TheW3DVolumetricShadowManager=nullptr;

W3DVolumetricShadowManager::W3DVolumetricShadowManager()
{
	m_shadowList=nullptr;
	m_dynamicShadowVolumesToRender=nullptr;
	m_W3DShadowGeometryManager=nullptr;
}

W3DVolumetricShadowManager::~W3DVolumetricShadowManager()
{
}

Bool W3DVolumetricShadowManager::init()
{
	DEBUG_LOG(("Volumetric shadows are not supported on this platform"));
	return TRUE;
}

void W3DVolumetricShadowManager::reset()
{
}

W3DVolumetricShadow* W3DVolumetricShadowManager::addShadow(RenderObjClass *robj, Shadow::ShadowTypeInfo *shadowInfo, Drawable *draw)
{
	return nullptr;
}

void W3DVolumetricShadowManager::removeShadow(W3DVolumetricShadow *shadow)
{
}

void W3DVolumetricShadowManager::removeAllShadows()
{
}

void W3DVolumetricShadowManager::invalidateCachedLightPositions()
{
}

void W3DVolumetricShadowManager::loadTerrainShadows()
{
}

void W3DVolumetricShadowManager::renderShadows(Bool forceStencilFill)
{
}

void W3DVolumetricShadowManager::ReleaseResources()
{
}

Bool W3DVolumetricShadowManager::ReAcquireResources()
{
	return TRUE;
}
