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

// Custom shaders for builds without Direct3D. No shader and no screen filter is supported, and nothing can be
// rendered to a texture, as on hardware without these features.

#include "Common/Debug.h"
#include "Common/INI.h"
#include "Common/GameLOD.h"
#include "Common/GlobalData.h"
#include "GameClient/CommandXlat.h"
#include "W3DDevice/GameClient/W3DCustomScene.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"

TextureClass *W3DShaderManager::m_Textures[8];
W3DShaderManager::ShaderTypes W3DShaderManager::m_currentShader=ST_INVALID;
FilterTypes W3DShaderManager::m_currentFilter=FT_NULL_FILTER;
Int W3DShaderManager::m_currentShaderPass=0;
ChipsetType W3DShaderManager::m_currentChipset=DC_UNKNOWN;
GraphicsVenderID W3DShaderManager::m_currentVendor;
__int64 W3DShaderManager::m_driverVersion=0;

Bool W3DShaderManager::m_renderingToTexture=false;
IDirect3DSurface8 *W3DShaderManager::m_oldRenderSurface=nullptr;
IDirect3DTexture8 *W3DShaderManager::m_renderTexture=nullptr;
IDirect3DSurface8 *W3DShaderManager::m_newRenderSurface=nullptr;
IDirect3DSurface8 *W3DShaderManager::m_oldDepthSurface=nullptr;

Int ScreenBWFilter::m_fadeFrames;
Int ScreenBWFilter::m_curFadeFrame;
Real ScreenBWFilter::m_curFadeValue;
Int ScreenBWFilter::m_fadeDirection;

Int ScreenCrossFadeFilter::m_fadeFrames;
Int ScreenCrossFadeFilter::m_curFadeFrame;
Real ScreenCrossFadeFilter::m_curFadeValue;
Int ScreenCrossFadeFilter::m_fadeDirection;
TextureClass *ScreenCrossFadeFilter::m_fadePatternTexture=nullptr;
Bool ScreenCrossFadeFilter::m_skipRender=FALSE;

Coord3D ScreenMotionBlurFilter::m_zoomToPos;
Bool ScreenMotionBlurFilter::m_zoomToValid=false;

W3DShaderManager::W3DShaderManager()
{
}

void W3DShaderManager::init()
{
	DEBUG_LOG(("Custom shaders and screen filters are not supported on this platform"));
}

void W3DShaderManager::shutdown()
{
	m_currentShader=ST_INVALID;
	m_currentFilter=FT_NULL_FILTER;
}

void W3DShaderManager::updateCloud()
{
}

ChipsetType W3DShaderManager::getChipset()
{
	//check if globaldata has an override for current chipset
	if (TheGlobalData && TheGlobalData->m_chipSetType != DC_UNKNOWN)
		return (ChipsetType)TheGlobalData->m_chipSetType;

	return DC_UNKNOWN;
}

Int W3DShaderManager::getShaderPasses(ShaderTypes shader)
{
	return 0;
}

Int W3DShaderManager::setShader(ShaderTypes shader, Int pass)
{
	return FALSE;
}

Int W3DShaderManager::setShroudTex(Int stage)
{
	return FALSE;
}

void W3DShaderManager::resetShader(ShaderTypes shader)
{
}

HRESULT W3DShaderManager::LoadAndCreateD3DShader(const char* strFilePath, const DWORD* pDeclaration, DWORD Usage, Bool ShaderType, DWORD* pHandle)
{
	return E_FAIL;
}

Bool W3DShaderManager::filterPreRender(FilterTypes filter, Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	return FALSE;
}

Bool W3DShaderManager::filterPostRender(FilterTypes filter, FilterModes mode, Coord2D &scrollDelta, Bool &doExtraRender)
{
	return FALSE;
}

Bool W3DShaderManager::filterSetup(FilterTypes filter, FilterModes mode)
{
	return FALSE;
}

void W3DShaderManager::startRenderToTexture()
{
}

IDirect3DTexture8 *W3DShaderManager::endRenderToTexture()
{
	return nullptr;
}

IDirect3DTexture8 *W3DShaderManager::getRenderTexture()
{
	return nullptr;
}

void W3DShaderManager::drawViewport(Int color)
{
}
