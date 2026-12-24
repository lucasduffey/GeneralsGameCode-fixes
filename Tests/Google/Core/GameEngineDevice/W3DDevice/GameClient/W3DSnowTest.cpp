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

#include "Common/GlobalData.h"
#include "GameClient/View.h"
#include "W3DDevice/GameClient/FlatHeightMap.h"
#include "W3DDevice/GameClient/W3DSnow.h"
#include "WW3D2/assetmgr.h"
#include "WW3D2/camera.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/ww3d.h"

#include <algorithm>

namespace
{

constexpr float CAMERA_HEIGHT = 50.0f;
constexpr float BOX_SIZE = 200.0f;

class SnowView : public ViewDummy
{
public:
    Coord3D get3DCameraPosition() const override
    {
        Coord3D position = {0.0f, 0.0f, CAMERA_HEIGHT};
        return position;
    }
};

// The snowflake is a white square.
class SnowflakeManager : public WW3DAssetManager
{
public:
    explicit SnowflakeManager(TextureClass * snowflake) : m_snowflake(snowflake) {}
    ~SnowflakeManager() override { REF_PTR_RELEASE(m_snowflake); }
    TextureClass * Get_Texture(const char *, MipCountType, WW3DFormat, bool, TextureBaseClass::TexAssetType, bool) override
    {
        m_snowflake->Add_Ref();
        return m_snowflake;
    }

private:
    TextureClass * m_snowflake;
};

// All snowflakes are at the same height, which is 0 at the start.
class EvenSnow : public W3DSnowManager
{
public:
    void init() override
    {
        W3DSnowManager::init();
        std::fill_n(m_startingHeights, int(SNOW_NOISE_X) * int(SNOW_NOISE_Y), BOX_SIZE / 2);
    }
    void Fall(float distance) { m_time += distance / m_velocity; }
};

} // namespace

// A camera 50 units above the ground looks straight down, and one pixel is about 3.4 units wide there. There is a snowflake
// every 20 units, and one is in the middle of the picture. The parameter tells whether the snow uses point sprites.
class W3DSnowTest : public RendererTest, public ::testing::WithParamInterface<bool>
{
protected:
    static constexpr std::uint32_t WHITE = 0xffffffff;

    void SetUp() override
    {
        ASSERT_NE(TheGlobalData, nullptr);
        ASSERT_EQ(TheTerrainRenderObject, nullptr);
        ASSERT_EQ(TheTacticalView, nullptr);
        ASSERT_EQ(WW3DAssetManager::Get_Instance(), nullptr);
        ASSERT_TRUE(TheWeatherSetting == nullptr);
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        m_textures = NEW SnowflakeManager(Create_Plain_Texture(WHITE));
        TheTacticalView = NEW SnowView;
        const Bool was_headless = TheGlobalData->m_headless;
        TheWritableGlobalData->m_headless = TRUE;
        TheTerrainRenderObject = NEW_REF(FlatHeightMapRenderObjClass, ());
        TheWritableGlobalData->m_headless = was_headless;
        m_camera = NEW_REF(CameraClass, ());
        m_camera->Set_Transform(Matrix3D(Vector3(0, 0, CAMERA_HEIGHT)));
        m_camera->Set_View_Plane(1.0f, 1.0f);
        m_camera->Set_Clip_Planes(1.0f, 200.0f);

        WeatherSetting * weather = newInstance(WeatherSetting);
        weather->m_snowEnabled = TRUE;
        weather->m_usePointSprites = GetParam();
        weather->m_snowAmplitude = 0.0f;
        weather->m_snowBoxDimensions = BOX_SIZE;
        weather->m_snowBoxDensity = 1.0f / 20.0f;
        // Both are about two pixels on the ground.
        weather->m_snowPointSize = 6.25f;
        weather->m_snowQuadSize = 7.0f;
        TheWeatherSetting = weather;
    }

    void TearDown() override
    {
        delete m_snow; // Deletes the weather too.
        REF_PTR_RELEASE(m_camera);
        REF_PTR_RELEASE(TheTerrainRenderObject);
        delete TheTacticalView;
        TheTacticalView = nullptr;
        delete m_textures;
        RendererTest::TearDown();
    }

    bool Init_Renderer() override { return WW3D::Init(m_window) == WW3D_ERROR_OK; }
    void Shutdown_Renderer() override { WW3D::Shutdown(); }

    void Create_Snow()
    {
        m_snow = NEW EvenSnow;
        m_snow->init();
    }

    void Draw_Snow()
    {
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        m_camera->Apply();
        RenderInfoClass info(*m_camera);
        m_snow->render(info);
        Renderer::End_Scene(false);
    }

    WeatherSetting & Get_Weather() { return *const_cast<WeatherSetting *>(TheWeatherSetting.getNonOverloadedPointer()); }

    SnowflakeManager * m_textures = nullptr;
    CameraClass * m_camera = nullptr;
    EvenSnow * m_snow = nullptr;
};

TEST_P(W3DSnowTest, DrawsSnowflakes)
{
    Create_Snow();
    Draw_Snow();
    Expect_Color(Finish(7, 7), WHITE);
    Expect_Color(Finish(8, 8), WHITE);
    Expect_Color(Finish(10, 8), BLACK);
    Expect_Color(Finish(5, 8), BLACK);
    Expect_Color(Finish(8, 10), BLACK);
    Expect_Color(Finish(2, 8), WHITE); // The next one to the left.
}

TEST_P(W3DSnowTest, SnowFalls)
{
    Create_Snow();
    m_snow->Fall(30.0f);
    Draw_Snow();
    // Further away the snowflakes are closer together.
    Expect_Color(Finish(4, 8), WHITE);
    Expect_Color(Finish(1, 8), WHITE);
    Expect_Color(Finish(2, 8), BLACK);
}

// More snowflakes than one draw call takes cover everything.
TEST_P(W3DSnowTest, DrawsDenseSnow)
{
    Get_Weather().m_snowBoxDensity = 1.0f;
    Create_Snow();
    Draw_Snow();
    for (int y = 0; y < SIZE; ++y)
    {
        for (int x = 0; x < SIZE; ++x)
        {
            Expect_Color(Finish(x, y), WHITE);
        }
    }
}

TEST_P(W3DSnowTest, HidesSnow)
{
    Create_Snow();
    m_snow->setVisible(FALSE);
    Draw_Snow();
    Expect_Color(Finish(7, 7), BLACK);

    // The resources come back on their own.
    m_snow->setVisible(TRUE);
    m_snow->ReleaseResources();
    Draw_Snow();
    Expect_Color(Finish(7, 7), WHITE);
}

INSTANTIATE_TEST_SUITE_P(Snow, W3DSnowTest, ::testing::Bool(), [](const ::testing::TestParamInfo<bool> & info) { return info.param ? "PointSprites" : "Quads"; });
