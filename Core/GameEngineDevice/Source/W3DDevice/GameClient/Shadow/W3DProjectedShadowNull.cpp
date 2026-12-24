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

// Projected shadows and terrain decals for builds without Direct3D. No shadow or decal is ever created.

#include "Common/Debug.h"
#include "GameClient/Color.h"
#include "WW3D2/camera.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/texture.h"
#include "W3DDevice/GameClient/W3DProjectedShadow.h"

W3DProjectedShadowManager *TheW3DProjectedShadowManager=nullptr;
ProjectedShadowManager *TheProjectedShadowManager=nullptr;

W3DProjectedShadowManager::W3DProjectedShadowManager()
{
	m_shadowList=nullptr;
	m_decalList=nullptr;
	m_dynamicRenderTarget=nullptr;
	m_renderTargetHasAlpha=FALSE;
	m_shadowCamera=nullptr;
	m_shadowContext=nullptr;
	m_W3DShadowTextureManager=nullptr;
	m_numDecalShadows=0;
	m_numProjectionShadows=0;
	m_drawEdgeX=0;
	m_drawEdgeY=0;
	m_drawStartX=0;
	m_drawStartY=0;
}

W3DProjectedShadowManager::~W3DProjectedShadowManager()
{
}

Bool W3DProjectedShadowManager::init()
{
	DEBUG_LOG(("Projected shadows and terrain decals are not supported on this platform"));
	return TRUE;
}

void W3DProjectedShadowManager::reset()
{
}

void W3DProjectedShadowManager::prepareShadows()
{
}

Int W3DProjectedShadowManager::renderShadows(RenderInfoClass & rinfo)
{
	return 0;
}

void W3DProjectedShadowManager::ReleaseResources()
{
}

Bool W3DProjectedShadowManager::ReAcquireResources()
{
	return TRUE;
}

void W3DProjectedShadowManager::invalidateCachedLightPositions()
{
}

Shadow* W3DProjectedShadowManager::addDecal(RenderObjClass *robj, Shadow::ShadowTypeInfo *shadowInfo)
{
	return nullptr;
}

Shadow* W3DProjectedShadowManager::addDecal(Shadow::ShadowTypeInfo *shadowInfo)
{
	return nullptr;
}

W3DProjectedShadow* W3DProjectedShadowManager::addShadow(RenderObjClass *robj, Shadow::ShadowTypeInfo *shadowInfo, Drawable *draw)
{
	return nullptr;
}

W3DProjectedShadow* W3DProjectedShadowManager::createDecalShadow(Shadow::ShadowTypeInfo *shadowInfo)
{
	return nullptr;
}

void W3DProjectedShadowManager::removeShadow(W3DProjectedShadow *shadow)
{
}

void W3DProjectedShadowManager::removeAllShadows()
{
}

void W3DProjectedShadowManager::updateRenderTargetTextures()
{
}

void W3DProjectedShadowManager::queueDecal(W3DProjectedShadow *shadow)
{
}

void W3DProjectedShadowManager::queueSimpleDecal(W3DProjectedShadow *shadow)
{
}

void W3DProjectedShadowManager::flushDecals(W3DShadowTexture *texture, ShadowType type)
{
}

// Callers may delete a shadow, although there never is one.
W3DProjectedShadow::~W3DProjectedShadow()
{
}

#if defined(RTS_DEBUG)
void W3DProjectedShadow::getRenderCost(RenderCost & rc) const
{
}
#endif
