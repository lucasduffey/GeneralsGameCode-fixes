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
#include "PlainMap.h"
#include "PlainPictureManager.h"

#include "Common/GlobalData.h"
#include "Common/MapObject.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/Water.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/SidesList.h"
#include "W3DDevice/GameClient/FlatHeightMap.h"
#include "W3DDevice/GameClient/W3DScene.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"
#include "W3DDevice/GameClient/W3DShroud.h"
#include "W3DDevice/GameClient/W3DWater.h"
#include "WW3D2/camera.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/ww3d.h"

#include <cmath>

namespace
{

// The shroud only covers places with positive coordinates.
constexpr int CENTER = MAP_WIDTH * 10 / 2;

class WaterTerrain : public FlatHeightMapRenderObjClass
{
public:
    WaterTerrain() { m_map = NEW_REF(PlainMap, (0)); }

    // Makes every place as bright as the level, where 255 is not covered.
    void Create_Shroud(W3DShroudLevel level, CameraClass & camera)
    {
        m_shroud = NEW W3DShroud;
        m_shroud->init(m_map, MAP_XY_FACTOR, MAP_XY_FACTOR);
        m_shroud->setBorderShroudLevel(level);
        m_shroud->fillShroudData(level);
        m_shroud->render(&camera);
    }
};

} // namespace

// A camera 50 units above the middle of the map looks straight down, and one pixel is about 3.4 units wide. The water is 30 units wide
// in the middle of the picture. The ground is white.
class W3DWaterTest : public RendererTest
{
protected:
    static constexpr std::uint32_t WHITE = 0xffffffff;
    // The picture ffff8040 in the color ffff80, half transparent over white.
    static constexpr std::uint32_t WATER = 0xffffbf8f;
    // The same with the water as bright as SHROUD_LEVEL.
    static constexpr std::uint32_t SHADED_WATER = 0xffc1a187;
    static constexpr W3DShroudLevel SHROUD_LEVEL = 132; // The shroud has 16 bit colors, which can be this bright.
    static constexpr float PIXEL_WIDTH = 3.414f; // 2 * 50 * tan(0.5) / 16
    static constexpr int NEAR_SIDE = 5;
    static constexpr int FAR_SIDE = 11;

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
        ASSERT_NE(TheGlobalData, nullptr);
        ASSERT_EQ(TheTerrainRenderObject, nullptr);
        ASSERT_EQ(WW3DAssetManager::Get_Instance(), nullptr);
        ASSERT_EQ(PolygonTrigger::getFirstPolygonTrigger(), nullptr);
        ASSERT_TRUE(TheWaterTransparency == nullptr);
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        W3DShaderManager::init();
        m_pictures = NEW PlainPictureManager(Create_Plain_Texture(0xffff8040));
        Set_Sparkles(0xff000000, 0xffffffff, 0x80000000);
        m_scene = NEW_REF(RTS3DScene, ());
        m_camera = NEW_REF(CameraClass, ());
        m_camera->Set_Transform(Matrix3D(Vector3(CENTER, CENTER, 50)));
        m_camera->Set_View_Plane(1.0f, 1.0f);
        m_camera->Set_Clip_Planes(1.0f, 200.0f);
        m_camera->Set_User_Data(m_scene);

        const Bool was_headless = TheGlobalData->m_headless;
        TheWritableGlobalData->m_headless = TRUE;
        m_terrain = NEW_REF(WaterTerrain, ());
        TheTerrainRenderObject = m_terrain;
        TheWritableGlobalData->m_headless = was_headless;

        m_showed_soft_edge = TheGlobalData->m_showSoftWaterEdge;
        TheWritableGlobalData->m_showSoftWaterEdge = FALSE;

        WaterTransparencySetting * transparency = newInstance(WaterTransparencySetting);
        transparency->m_standingWaterColor.blue = 0.5f;
        TheWaterTransparency = transparency;
        for (WaterSetting & setting : WaterSettings)
        {
            setting.m_waterRepeatCount = 1;
            setting.m_waterDiffuseColor = {255, 255, 255, 128};
        }
    }

    void TearDown() override
    {
        REF_PTR_RELEASE(m_water); // Deletes the transparency too.
        PolygonTrigger::deleteTriggers();
        TheTerrainRenderObject = nullptr;
        REF_PTR_RELEASE(m_terrain);
        REF_PTR_RELEASE(m_camera);
        REF_PTR_RELEASE(m_scene);
        if (m_pictures != nullptr)
        {
            W3DShaderManager::shutdown();
        }
        delete m_pictures;
        if (m_is_ready)
        {
            TheWritableGlobalData->m_showSoftWaterEdge = m_showed_soft_edge;
        }
        RendererTest::TearDown();
    }

    bool Init_Renderer() override { return WW3D::Init(m_window) == WW3D_ERROR_OK; }
    void Shutdown_Renderer() override { WW3D::Shutdown(); }

    // The alpha of the edge makes a river transparent.
    void Set_Sparkles(std::uint32_t sparkles, std::uint32_t noise, std::uint32_t river_edge)
    {
        m_pictures->Set_Picture("WaterSurfaceBubbles.tga", Create_Plain_Texture(sparkles));
        m_pictures->Set_Picture("Noise0000.tga", Create_Plain_Texture(noise));
        m_pictures->Set_Picture("TWAlphaEdge.tga", Create_Plain_Texture(river_edge));
    }

    static void Create_Area(bool is_river)
    {
        PolygonTrigger * area = newInstance(PolygonTrigger)(4);
        const ICoord2D corners[4] = {{-15, -15}, {15, -15}, {15, 15}, {-15, 15}};
        for (const ICoord2D & corner : corners)
        {
            const ICoord3D point = {CENTER + corner.x, CENTER + corner.y, 0};
            area->addPoint(point);
        }
        area->setWaterArea(TRUE);
        area->setRiver(is_river);
        area->setRiverStart(0);
        PolygonTrigger::addPolygonTrigger(area);
    }

    void Create_Water(WaterRenderObjClass::WaterType type = WaterRenderObjClass::WATER_TYPE_0_TRANSLUCENT)
    {
        m_water = NEW_REF(WaterRenderObjClass, ());
        m_water->init(0.0f, 100.0f, 100.0f, m_scene, type);
        m_water->Set_Sort_Level(SORT_LEVEL_NONE); // Draw it at once.
        m_water->enableWaterGrid(FALSE);
    }

    // A grid that covers the same place as the other water.
    void Create_Grid(int cell_count)
    {
        WaterSettings[TIME_OF_DAY_AFTERNOON].m_waterDiffuseColor.alpha = 128 + 32; // The grid is more transparent by 32.
        WaterSettings[TIME_OF_DAY_AFTERNOON].m_waterDiffuseColor.blue = 128;
        Create_Water();
        m_water->setGridResolution(cell_count, cell_count, 30.0f / cell_count);
        m_water->setGridTransform(0.0f, CENTER - 15.0f, CENTER - 15.0f, 0.0f);
        m_water->enableWaterGrid(TRUE);
    }

    void Draw_Water(float ground_alpha = 0.0f, const Vector3 & ground = Vector3(1, 1, 1))
    {
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, ground, ground_alpha);
        m_camera->Apply();
        RenderInfoClass info(*m_camera);
        m_water->Render(info);
        Renderer::End_Scene(false);
    }

    static void Expect_Water(std::uint32_t water, std::uint32_t ground = WHITE)
    {
        Expect_Color(Finish(8, 8), water);
        for (int y : {NEAR_SIDE, FAR_SIDE})
        {
            for (int x : {NEAR_SIDE, FAR_SIDE})
            {
                Expect_Color(Finish(x, y), water);
            }
        }
        Expect_Color(Finish(2, 8), ground);
        Expect_Color(Finish(14, 8), ground);
        Expect_Color(Finish(8, 2), ground);
        Expect_Color(Finish(8, 14), ground);
    }

    PlainPictureManager * m_pictures = nullptr;
    RTS3DScene * m_scene = nullptr;
    CameraClass * m_camera = nullptr;
    WaterTerrain * m_terrain = nullptr;
    WaterRenderObjClass * m_water = nullptr;
    Bool m_showed_soft_edge = FALSE;
};

TEST_F(W3DWaterTest, DrawsLake)
{
    Create_Area(false);
    Create_Water();
    Draw_Water();
    Expect_Water(WATER);
}

TEST_F(W3DWaterTest, DrawsRiver)
{
    Create_Area(true);
    Create_Water();
    Draw_Water();
    Expect_Water(WATER);
}

TEST_F(W3DWaterTest, DrawsGrid)
{
    Create_Grid(4);
    Draw_Water();
    Expect_Water(WATER);

    m_water->enableWaterGrid(FALSE);
    Draw_Water();
    Expect_Water(WHITE);
}

// This grid has more triangles than one draw call takes. Every place must still be drawn once.
TEST_F(W3DWaterTest, DrawsFineGrid)
{
    Create_Grid(250);
    Draw_Water();
    for (int y = NEAR_SIDE; y <= FAR_SIDE; ++y)
    {
        Expect_Color(Finish(8, y), WATER);
    }
    Expect_Water(WATER);
}

TEST_F(W3DWaterTest, GridHasWaves)
{
    Create_Grid(30);
    m_water->setGridHeightClamps(-1000.0f, 1000.0f);
    m_water->setGridChangeAttenuationFactors(1.0f, 0.0f, 0.0f, 2.0f);
    // This part of the water comes closer than the camera sees.
    m_water->changeGridHeight(CENTER, CENTER, 49.5f);
    Draw_Water();
    Expect_Color(Finish(NEAR_SIDE, NEAR_SIDE), WATER);
    EXPECT_NE(Finish(8, 8), Finish(NEAR_SIDE, NEAR_SIDE));
}

TEST_F(W3DWaterTest, ShroudDarkensWater)
{
    Create_Area(false);
    Create_Water();
    m_terrain->Create_Shroud(255, *m_camera);
    Draw_Water();
    Expect_Water(WATER);
    delete m_terrain->getShroud();

    m_terrain->Create_Shroud(SHROUD_LEVEL, *m_camera);
    Draw_Water();
    // The water is darker, not the ground below.
    Expect_Water(SHADED_WATER);
}

TEST_F(W3DWaterTest, ShroudDarkensRiver)
{
    Create_Area(true);
    Create_Water();
    m_terrain->Create_Shroud(SHROUD_LEVEL, *m_camera);
    Draw_Water();
    Expect_Water(SHADED_WATER);
}

TEST_F(W3DWaterTest, ShroudDarkensGrid)
{
    Create_Grid(4);
    m_terrain->Create_Shroud(SHROUD_LEVEL, *m_camera);
    Draw_Water();
    Expect_Water(SHADED_WATER);
}

// Half of the sparkles 404040 pass the noise, which adds 202020 to the color of the water.
TEST_F(W3DWaterTest, LakeSparkles)
{
    Set_Sparkles(0xff404040, 0xff808080, 0x80000000);
    Create_Area(false);
    Create_Water();
    Draw_Water();
    Expect_Water(0xffffcf9f);

    // The fog of war covers the sparkles too. Red is above 1 before it: 1.125 * 0.514, half transparent on white.
    m_terrain->Create_Shroud(SHROUD_LEVEL, *m_camera);
    Draw_Water();
    Expect_Water(0xffc9a990);
}

TEST_F(W3DWaterTest, GridSparkles)
{
    Set_Sparkles(0xff404040, 0xff808080, 0x80000000);
    Create_Grid(4);
    Draw_Water();
    Expect_Water(0xffffcf9f);
}

// The river is half transparent, and so are its sparkles and the color of its edge. Together they add 202020.
TEST_F(W3DWaterTest, RiverSparkles)
{
    Set_Sparkles(0xff404040, 0xff808080, 0x80202020);
    Create_Area(true);
    Create_Water();
    Draw_Water();
    Expect_Water(0xffffcf9f);
}

// The noise is black on one half and white on the other. It repeats every 16 units on the ground, whatever the shape of the water.
// The transparency of a river halves its sparkles once more.
TEST_F(W3DWaterTest, NoiseLiesOnGround)
{
    TextureClass * noise = NEW_REF(TextureClass, (64, 64, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
    Fill(noise, [](std::uint32_t x, std::uint32_t) { return x < 32 ? 0xff000000 : 0xffffffff; });
    Set_Sparkles(0xff404040, 0xffffffff, 0x80000000);
    m_pictures->Set_Picture("Noise0000.tga", noise);
    Create_Water();
    for (bool is_river : {false, true})
    {
        PolygonTrigger::deleteTriggers();
        Create_Area(is_river);
        Draw_Water();
        for (int x = NEAR_SIDE; x <= FAR_SIDE; ++x)
        {
            const float place = CENTER + (x - 8) * PIXEL_WIDTH;
            const bool has_sparkles = std::fmod(place, 16.0f) >= 8.0f;
            SCOPED_TRACE(x);
            Expect_Color(Finish(x, 7), !has_sparkles ? WATER : is_river ? 0xffffcf9f : 0xffffdfaf);
        }
    }
}

// The picture of the edge goes once across the river, here from left to right. One half of it is transparent.
TEST_F(W3DWaterTest, RiverHasTransparentEdge)
{
    TextureClass * edge = NEW_REF(TextureClass, (64, 64, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
    Fill(edge, [](std::uint32_t x, std::uint32_t) { return x < 32 ? 0x00000000 : 0x80000000; });
    m_pictures->Set_Picture("TWAlphaEdge.tga", edge);
    Create_Area(true);
    Create_Water();
    Draw_Water();
    for (int y : {NEAR_SIDE, 8, FAR_SIDE})
    {
        Expect_Color(Finish(NEAR_SIDE, y), WHITE);
        Expect_Color(Finish(FAR_SIDE, y), WATER);
    }
}

TEST_F(W3DWaterTest, NoiseHidesSparkles)
{
    Set_Sparkles(0xffffffff, 0xff000000, 0x80000000);
    Create_Area(false);
    Create_Water();
    Draw_Water();
    Expect_Water(WATER);
}

// Bright water adds its color to the ground.
TEST_F(W3DWaterTest, AddsWater)
{
    const_cast<WaterTransparencySetting *>(TheWaterTransparency.getNonOverloadedPointer())->m_additiveBlend = TRUE;
    Create_Area(false);
    Create_Water();
    Draw_Water(0.0f, Vector3(0, 0, 0.5f));
    Expect_Water(0xffff80a0, 0xff000080);
}

// The ground has written how deep the water is into the alpha of the picture.
TEST_F(W3DWaterTest, WaterHasSoftEdge)
{
    TheWritableGlobalData->m_showSoftWaterEdge = TRUE;
    Create_Area(false);
    Create_Water();
    Draw_Water(0.0f);
    Expect_Water(WHITE);
    Draw_Water(0.25f);
    Expect_Water(0xffffdfc7);
    Draw_Water(1.0f);
    Expect_Water(0xffff8020);
}

// The reflecting sea needs Direct3D 8. Without it there is normal water.
TEST_F(W3DWaterTest, SeaFallsBackToLake)
{
    Create_Area(false);
    Create_Water(WaterRenderObjClass::WATER_TYPE_2_PVSHADER);
    m_water->updateRenderTargetTextures(m_camera);
    m_water->setTimeOfDay(TIME_OF_DAY_MORNING);
    Draw_Water();
    Expect_Water(WATER);
}

TEST_F(W3DWaterTest, ResourcesComeBack)
{
    Create_Area(false);
    Create_Grid(4);
    m_water->ReleaseResources();
    m_water->ReAcquireResources();
    Draw_Water();
    const std::uint32_t both = Finish(8, 8);
    PolygonTrigger::deleteTriggers();
    Draw_Water();
    Expect_Water(WATER);
    EXPECT_NE(both, Finish(8, 8));
}
