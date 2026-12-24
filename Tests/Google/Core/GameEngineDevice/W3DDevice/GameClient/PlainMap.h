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

#pragma once

#include "Lib/BaseType.h"
#include "Common/GameMemory.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"

#include <cstring>

inline constexpr int MAP_WIDTH = 21;

// A flat map. It needs TheNameKeyGenerator and TheSidesList. The point (0, 0) is in the middle of the map, or at
// its corner if it has no border.
class PlainMap : public WorldHeightMap
{
public:
    explicit PlainMap(int border_size = MAP_WIDTH / 2)
    {
        m_numEdgeTextureClasses = 0;
        m_numEdgeTiles = 0;
        m_alphaEdgeTex = nullptr;
        m_width = MAP_WIDTH;
        m_height = MAP_WIDTH;
        m_borderSize = border_size;
        m_dataSize = m_width * m_height;
        m_data = MSGNEW("WorldHeightMap") UnsignedByte[m_dataSize];
        m_flipStateWidth = (m_width + 7) / 8;
        m_cellFlipState = MSGNEW("WorldHeightMap") UnsignedByte[m_flipStateWidth * m_height];
        std::memset(m_cellFlipState, 0x55, m_flipStateWidth * m_height);
        m_drawWidthX = m_width;
        m_drawHeightY = m_height;
        Set_Height(0);
    }

    void Set_Height(UnsignedByte height) { std::memset(m_data, height, m_dataSize); }
};
