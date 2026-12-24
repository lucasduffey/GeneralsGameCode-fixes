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

#include "W3DDevice/GameClient/W3DAssetManager.h"
#include "WW3D2/texture.h"

// Every picture is the same plain one.
class PlainPictureManager : public W3DAssetManager
{
public:
    explicit PlainPictureManager(TextureClass * picture) : m_picture(picture) {}
    ~PlainPictureManager() override { REF_PTR_RELEASE(m_picture); }
    TextureClass * Get_Texture(const char *, MipCountType, WW3DFormat, bool, TextureBaseClass::TexAssetType, bool) override
    {
        m_picture->Add_Ref();
        return m_picture;
    }

private:
    TextureClass * m_picture;
};
