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

// The part of W3DShaderManager for platforms without Direct3D 8. There are no pixel shaders, so it uses the shaders of
// W3DFixedFunctionShaders.cpp and the filters of W3DScreenFilters.cpp.

#include "Common/Debug.h"
#include "Common/INI.h"
#include "Common/GameLOD.h"
#include "Common/GlobalData.h"
#include "GameClient/CommandXlat.h"
#include "W3DDevice/GameClient/W3DCustomScene.h"
#include "W3DDevice/GameClient/W3DFixedFunctionShaders.h"

ChipsetType W3DShaderManager::m_currentChipset=DC_UNKNOWN;
GraphicsVenderID W3DShaderManager::m_currentVendor;
__int64 W3DShaderManager::m_driverVersion=0;

W3DShaderManager::W3DShaderManager()
{
}

void W3DShaderManager::init()
{
	W3DShaderInterface *const shaders[] = {&terrainShader2Stage, &flatTerrainShader2Stage, &shroudTextureShader, &cloudTextureShader, &roadShader2Stage, &maskTextureShader};
	for (W3DShaderInterface *shader : shaders)
	{
		shader->init();
	}
	m_renderTexture = Renderer::Create_Screen_Render_Target();
	initFilters();
}

void W3DShaderManager::shutdown()
{
	m_currentShader=ST_INVALID;
	shutdownFilters();
}

ChipsetType W3DShaderManager::getChipset()
{
	//check if globaldata has an override for current chipset
	if (TheGlobalData && TheGlobalData->m_chipSetType != DC_UNKNOWN)
		return (ChipsetType)TheGlobalData->m_chipSetType;

	return DC_UNKNOWN;
}

HRESULT W3DShaderManager::LoadAndCreateD3DShader(const char* strFilePath, const DWORD* pDeclaration, DWORD Usage, Bool ShaderType, DWORD* pHandle)
{
	return E_FAIL;
}

Bool W3DShaderManager::canReadRenderTextureWhileDrawing()
{
	return FALSE;
}
