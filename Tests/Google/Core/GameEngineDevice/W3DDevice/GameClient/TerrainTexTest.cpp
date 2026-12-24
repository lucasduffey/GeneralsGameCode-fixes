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

#include "../../../Libraries/WWVegas/WW3D2/RendererTestFixture.h"

#include "Common/MapObject.h"
#include "Common/NameKeyGenerator.h"
#include "GameLogic/SidesList.h"
#include "W3DDevice/GameClient/TerrainTex.h"
#include "W3DDevice/GameClient/TileData.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"
#include "WW3D2/RenderResources.h"

namespace
{

// A map without any ground. It has one picture of 2x2 tiles and one of a single tile.
class TileMap : public WorldHeightMap
{
public:
    TileMap()
    {
        m_numEdgeTextureClasses = 0;
        m_numEdgeTiles = 0;
        m_alphaEdgeTex = nullptr;
        Add_Picture(2);
        Add_Picture(1);
    }

    // Every tile has its own amount of red. Green and blue show the place in the tile.
    static unsigned Get_Color(int tile, int column, int row)
    {
        return 0x8000 | unsigned(tile + 1) << 10 | unsigned(column / 2) << 5 | unsigned(row / 2);
    }

private:
    void Add_Picture(int width)
    {
        TXTextureClass & picture = m_textureClasses[m_numTextureClasses++];
        picture.firstTile = m_numBitmapTiles;
        picture.numTiles = width * width;
        picture.width = width;
        for (int i = 0; i < width * width; ++i)
        {
            TileData * tile = NEW_REF(TileData, ());
            unsigned char * pixel = tile->getDataPtr();
            for (int row = 0; row < TILE_PIXEL_EXTENT; ++row)
            {
                for (int column = 0; column < TILE_PIXEL_EXTENT; ++column, pixel += TILE_BYTES_PER_PIXEL)
                {
                    pixel[0] = static_cast<unsigned char>(row / 2 * 8);
                    pixel[1] = static_cast<unsigned char>(column / 2 * 8);
                    pixel[2] = static_cast<unsigned char>((m_numBitmapTiles + 1) * 8);
                    pixel[3] = 255;
                }
            }
            m_sourceTiles[m_numBitmapTiles++] = tile;
        }
    }
};

} // namespace

class TerrainTexTest : public RendererTest
{
protected:
    // A map checks its players.
    static void SetUpTestSuite()
    {
        ASSERT_EQ(TheNameKeyGenerator, nullptr);
        ASSERT_EQ(TheSidesList, nullptr);
        TheNameKeyGenerator = NEW NameKeyGenerator;
        TheNameKeyGenerator->init();
        TheSidesList = NEW SidesList;
    }

    static void TearDownTestSuite()
    {
        delete TheSidesList;
        TheSidesList = nullptr;
        delete TheNameKeyGenerator;
        TheNameKeyGenerator = nullptr;
    }

    void SetUp() override
    {
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        m_map = NEW_REF(TileMap, ());
    }

    void TearDown() override
    {
        REF_PTR_RELEASE(m_map);
        RendererTest::TearDown();
    }

    static unsigned Read_Pixel(TextureClass * texture, unsigned level, int x, int y)
    {
        RenderLockedImage locked;
        RenderResources::Lock_Texture(texture->Peek_D3D_Base_Texture(), level, locked);
        std::uint16_t pixel;
        std::memcpy(&pixel, static_cast<const unsigned char *>(locked.bits) + y * locked.pitch + x * sizeof(pixel), sizeof(pixel));
        RenderResources::Unlock_Texture(texture->Peek_D3D_Base_Texture(), level);
        return pixel;
    }

    TileMap * m_map = nullptr;
};

// The files start with the lowest row, and the first row of a texture is the highest one.
TEST_F(TerrainTexTest, PlacesTiles)
{
    TextureClass * texture = m_map->getTerrainTexture();
    EXPECT_EQ(texture->Get_Width(), 2048);
    EXPECT_EQ(texture->Get_Height(), 256);
    EXPECT_EQ(Read_Pixel(texture, 0, 4, 4), TileMap::Get_Color(2, 0, 63));
    EXPECT_EQ(Read_Pixel(texture, 0, 4 + 64, 4), TileMap::Get_Color(3, 0, 63));
    EXPECT_EQ(Read_Pixel(texture, 0, 4 + 10, 4 + 127), TileMap::Get_Color(0, 10, 0));
    EXPECT_EQ(Read_Pixel(texture, 0, 4 + 127, 4 + 127), TileMap::Get_Color(1, 63, 0));
    EXPECT_EQ(Read_Pixel(texture, 0, 4 + 144, 4 + 63), TileMap::Get_Color(4, 0, 0));
    // The border repeats the other side of the picture, so that the pictures have no seams.
    EXPECT_EQ(Read_Pixel(texture, 0, 3, 4), TileMap::Get_Color(3, 63, 63));
    EXPECT_EQ(Read_Pixel(texture, 0, 4 + 128, 4), TileMap::Get_Color(2, 0, 63));
    EXPECT_EQ(Read_Pixel(texture, 0, 4, 3), TileMap::Get_Color(0, 0, 0));
    EXPECT_EQ(Read_Pixel(texture, 0, 4, 4 + 128), TileMap::Get_Color(2, 0, 63));
}

TEST_F(TerrainTexTest, MakesSmallerLevels)
{
    TextureClass * texture = m_map->getTerrainTexture();
    ASSERT_EQ(RenderResources::Get_Texture_Level_Count(texture->Peek_D3D_Base_Texture()), 3u);
    EXPECT_EQ(Read_Pixel(texture, 1, 2, 2), TileMap::Get_Color(2, 0, 63));
    EXPECT_EQ(Read_Pixel(texture, 1, 2 + 10, 2 + 20), TileMap::Get_Color(2, 20, 63 - 40));
}

// The second layer of the ground has the same pictures.
TEST_F(TerrainTexTest, LayersShareTexture)
{
    TextureClass * texture = m_map->getTerrainTexture();
    EXPECT_EQ(m_map->getAlphaTerrainTexture()->Peek_D3D_Base_Texture(), texture->Peek_D3D_Base_Texture());
}
