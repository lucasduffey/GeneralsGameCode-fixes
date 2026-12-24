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
#include "PlainPictureManager.h"

#include "Common/GameMemory.h"
#include "Common/GlobalData.h"
#include "GameClient/CommandXlat.h"
#include "GameClient/Display.h"
#include "GameClient/View.h"
#include "GameClient/Water.h"
#include "GameLogic/AI.h"
#include "GameLogic/GameLogic.h"
#include "W3DDevice/GameClient/W3DCustomScene.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"
#include "WW3D2/ww3d.h"

namespace
{

// Only has a size.
class PlainDisplay : public Display
{
public:
    void doSmartAssetPurgeAndPreload(const char *) override {}
#if defined(RTS_DEBUG)
    void dumpAssetUsage(const char *) override {}
    void dumpModelAssets(const char *) override {}
#endif
    VideoBuffer * createVideoBuffer() override { return nullptr; }
    void setClipRegion(IRegion2D *) override {}
    Bool isClippingEnabled() override { return FALSE; }
    void enableClipping(Bool) override {}
    void setTimeOfDay(TimeOfDay) override {}
    void createLightPulse(const Coord3D *, const RGBColor *, Real, Real, UnsignedInt, UnsignedInt) override {}
    void drawLine(Int, Int, Int, Int, Real, UnsignedInt) override {}
    void drawLine(Int, Int, Int, Int, Real, UnsignedInt, UnsignedInt) override {}
    void drawOpenRect(Int, Int, Int, Int, Real, UnsignedInt) override {}
    void drawFillRect(Int, Int, Int, Int, UnsignedInt) override {}
    void drawRectClock(Int, Int, Int, Int, Int, UnsignedInt) override {}
    void drawRemainingRectClock(Int, Int, Int, Int, Int, UnsignedInt) override {}
    void drawImage(const Image *, Int, Int, Int, Int, Color, DrawImageMode) override {}
    void drawScaledVideoBuffer(VideoBuffer *, VideoStreamInterface *) override {}
    void drawVideoBuffer(VideoBuffer *, Int, Int, Int, Int) override {}
    void setShroudLevel(Int, Int, CellShroudStatus) override {}
    void clearShroud() override {}
    void setBorderShroudLevel(UnsignedByte) override {}
    void preloadModelAssets(AsciiString) override {}
    void preloadTextureAssets(AsciiString) override {}
    void takeScreenShot(ScreenshotFormat, Int) override {}
    void toggleMovieCapture() override {}
    void toggleLetterBox() override {}
    void enableLetterBox(Bool) override {}
    Real getAverageFPS() override { return 0; }
    Real getLow1PercentFPS() override { return 0; }
    Real getCurrentFPS() override { return 0; }
    Int getLastFrameDrawCalls() override { return 0; }
};

// Only GameLogic::update, which needs a whole game, changes the frame. An explicit instantiation may name a private member.
UnsignedInt & Get_Frame(GameLogic & logic);
template <UnsignedInt GameLogic::* Frame>
struct FrameAccess
{
    friend UnsignedInt & Get_Frame(GameLogic & logic) { return logic.*Frame; }
};
template struct FrameAccess<&GameLogic::m_frame>;

// Remembers the filter that the filters themselves choose.
class FilteredView : public ViewDummy
{
public:
    Bool setViewFilter(FilterTypes filter) override
    {
        m_last_filter = filter;
        return TRUE;
    }

    FilterTypes m_last_filter = FT_MAX;
};

} // namespace

class W3DScreenFiltersTest : public RendererTest
{
protected:
    static constexpr std::uint32_t RED = 0xffff0000;
    static constexpr std::uint32_t GREEN = 0xff00ff00;
    static constexpr std::uint32_t BLUE = 0xff0000ff;
    static constexpr std::uint32_t WHITE = 0xffffffff;

    void SetUp() override
    {
        ASSERT_NE(TheGlobalData, nullptr);
        ASSERT_EQ(TheDisplay, nullptr);
        ASSERT_EQ(TheTacticalView, nullptr);
        ASSERT_EQ(TheGameLogic, nullptr);
        ASSERT_EQ(TheAI, nullptr);
        ASSERT_TRUE(TheWaterTransparency == nullptr);
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        TheAI = NEW AI;
        TheGameLogic = NEW GameLogic;
        TheDisplay = NEW PlainDisplay;
        TheDisplay->setWidth(SIZE);
        TheDisplay->setHeight(SIZE);
        m_view = NEW FilteredView;
        TheTacticalView = m_view;
        TheTacticalView->setWidth(SIZE);
        TheTacticalView->setHeight(SIZE);
        m_showed_soft_edge = TheGlobalData->m_showSoftWaterEdge;
        TheWritableGlobalData->m_showSoftWaterEdge = FALSE;

        // The pattern for cross-fading: the left half shows the old picture and the right one the new picture.
        TextureClass * pattern = NEW_REF(TextureClass, (128, 128, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
        Fill(pattern, [](std::uint32_t x, std::uint32_t) { return x < 64 ? WHITE : 0x00ffffff; });
        m_pictures = NEW PlainPictureManager(pattern);
        W3DShaderManager::init();
        ASSERT_TRUE(W3DShaderManager::canRenderToTexture());
    }

    void TearDown() override
    {
        if (m_pictures != nullptr)
        {
            W3DShaderManager::shutdown();
            TheWritableGlobalData->m_showSoftWaterEdge = m_showed_soft_edge;
            ScreenBWFilter::setFadeParameters(0, 0);
            ScreenCrossFadeFilter::setFadeParameters(0, 0);
        }
        delete m_pictures;
        delete TheTacticalView;
        TheTacticalView = nullptr;
        delete TheDisplay;
        TheDisplay = nullptr;
        delete TheGameLogic;
        TheGameLogic = nullptr;
        delete TheAI;
        TheAI = nullptr;
        RendererTest::TearDown();
    }

    bool Init_Renderer() override { return WW3D::Init(m_window) == WW3D_ERROR_OK; }
    void Shutdown_Renderer() override { WW3D::Shutdown(); }

    static void Fill_Rectangle(unsigned x, unsigned y, unsigned width, unsigned height, std::uint32_t color)
    {
        Renderer::Set_Viewport({x, y, width, height, 0.0f, 1.0f});
        Renderer::Clear(true, false, Vector3((color >> 16 & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color & 255) / 255.0f), (color >> 24) / 255.0f);
        Renderer::Set_Viewport({0, 0, SIZE, SIZE, 0.0f, 1.0f});
    }

    static void Draw_Quarters()
    {
        Fill_Rectangle(0, 0, SIZE / 2, SIZE / 2, RED);
        Fill_Rectangle(SIZE / 2, 0, SIZE / 2, SIZE / 2, GREEN);
        Fill_Rectangle(0, SIZE / 2, SIZE / 2, SIZE / 2, BLUE);
        Fill_Rectangle(SIZE / 2, SIZE / 2, SIZE / 2, SIZE / 2, WHITE);
    }

    static void Expect_Quarters()
    {
        Expect_Color(Finish(1, 1), RED);
        Expect_Color(Finish(7, 7), RED);
        Expect_Color(Finish(8, 7), GREEN);
        Expect_Color(Finish(14, 1), GREEN);
        Expect_Color(Finish(7, 8), BLUE);
        Expect_Color(Finish(8, 8), WHITE);
        Expect_Color(Finish(15, 15), WHITE);
    }

    // Draws one frame as W3DView::draw does. Returns whether the effect goes on.
    template <typename Function>
    bool Draw_Frame(FilterTypes filter, FilterModes mode, Function draw_scene, Coord2D scroll = {0, 0})
    {
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        m_skipped = FALSE;
        Bool draw_again = FALSE;
        CustomScenePassModes pass = SCENE_PASS_DEFAULT;
        EXPECT_TRUE(W3DShaderManager::filterPreRender(filter, m_skipped, pass));
        if (!m_skipped)
        {
            draw_scene(pass);
        }
        Bool goes_on = W3DShaderManager::filterPostRender(filter, mode, scroll, draw_again);
        EXPECT_FALSE(W3DShaderManager::isRenderingToTexture());
        if (draw_again)
        {
            draw_scene(SCENE_PASS_DEFAULT);
            W3DShaderManager::filterPostRender(filter, mode, scroll, draw_again);
        }
        return goes_on;
    }

    FilteredView * m_view = nullptr;
    PlainPictureManager * m_pictures = nullptr;
    Bool m_showed_soft_edge = FALSE;
    Bool m_skipped = FALSE;
};

TEST_F(W3DScreenFiltersTest, BlackAndWhite)
{
    ScreenBWFilter::setFadeParameters(1, 1);
    EXPECT_TRUE(Draw_Frame(FT_VIEW_BW_FILTER, FM_VIEW_BW_BLACK_AND_WHITE, [](CustomScenePassModes) { Draw_Quarters(); }));
    // 30 % of red, 59 % of green and 11 % of blue.
    const std::uint32_t red = Finish(1, 1);
    const std::uint32_t green = Finish(14, 1);
    const std::uint32_t blue = Finish(1, 14);
    for (std::uint32_t color : {red, green, blue, Finish(14, 14)})
    {
        EXPECT_EQ(color & 255, color >> 8 & 255);
        EXPECT_EQ(color & 255, color >> 16 & 255);
    }
    EXPECT_NEAR(int(red & 255), 77, 6);
    EXPECT_NEAR(int(green & 255), 150, 6);
    EXPECT_NEAR(int(blue & 255), 28, 6);
    EXPECT_NEAR(int(Finish(14, 14) & 255), 255, 6);
    Renderer::End_Scene(false);
}

TEST_F(W3DScreenFiltersTest, BlackAndWhiteFades)
{
    const auto draw_red = [](CustomScenePassModes) { Fill_Rectangle(0, 0, SIZE, SIZE, RED); };
    ScreenBWFilter::setFadeParameters(4, 1);
    int last_red = 255;
    for (int i = 0; i < 4; ++i)
    {
        Draw_Frame(FT_VIEW_BW_FILTER, FM_VIEW_BW_BLACK_AND_WHITE, draw_red);
        const std::uint32_t color = Finish();
        EXPECT_NEAR(int(color >> 16 & 255), 255 - (255 - 77) * (i + 1) / 4, 8);
        EXPECT_NEAR(int(color & 255), 77 * (i + 1) / 4, 8);
        EXPECT_LT(int(color >> 16 & 255), last_red);
        last_red = color >> 16 & 255;
        Renderer::End_Scene(false);
    }
    EXPECT_EQ(m_view->m_last_filter, FT_MAX);

    ScreenBWFilter::setFadeParameters(1, -1);
    Draw_Frame(FT_VIEW_BW_FILTER, FM_VIEW_BW_BLACK_AND_WHITE, [](CustomScenePassModes) { Draw_Quarters(); });
    Expect_Quarters();
    EXPECT_EQ(m_view->m_last_filter, FT_NULL_FILTER);
    Renderer::End_Scene(false);
}

// The control bar covers the lower part of the screen, so the view is smaller.
TEST_F(W3DScreenFiltersTest, ChangesOnlyView)
{
    TheTacticalView->setHeight(SIZE / 2);
    TheTacticalView->setOrigin(4, 2);
    TheTacticalView->setWidth(8);
    ScreenBWFilter::setFadeParameters(1, -1);
    Draw_Frame(FT_VIEW_BW_FILTER, FM_VIEW_BW_BLACK_AND_WHITE, [](CustomScenePassModes) { Draw_Quarters(); });
    Expect_Color(Finish(4, 2), RED);
    Expect_Color(Finish(7, 7), RED);
    Expect_Color(Finish(8, 7), GREEN);
    Expect_Color(Finish(7, 8), BLUE);
    Expect_Color(Finish(11, 9), WHITE);
    Expect_Color(Finish(3, 5), BLACK);
    Expect_Color(Finish(12, 5), BLACK);
    Expect_Color(Finish(5, 1), BLACK);
    Expect_Color(Finish(5, 10), BLACK);
    Renderer::End_Scene(false);
}

TEST_F(W3DScreenFiltersTest, MotionBlur)
{
    const FilterModes mode = FM_VIEW_MB_IN_ALPHA;
    // A white block in the middle, which grows while the view zooms in.
    const auto draw = [](CustomScenePassModes) {
        Fill_Rectangle(0, 0, SIZE, SIZE, BLACK);
        Fill_Rectangle(6, 6, 4, 4, WHITE);
    };
    ASSERT_TRUE(W3DShaderManager::filterSetup(FT_VIEW_MOTION_BLUR_FILTER, mode));
    ++Get_Frame(*TheGameLogic);
    EXPECT_TRUE(Draw_Frame(FT_VIEW_MOTION_BLUR_FILTER, mode, draw));
    EXPECT_FALSE(m_skipped);
    Expect_Color(Finish(), WHITE);
    Expect_Color(Finish(0, 0), BLACK);
    Expect_Color(Finish(3, 8), BLACK);
    Renderer::End_Scene(false);

    // The next frames only change the picture that is still in the texture, once for every frame of the game logic.
    int frames = 1;
    bool goes_on = true;
    while (goes_on && frames < 100)
    {
        ++Get_Frame(*TheGameLogic);
        goes_on = Draw_Frame(FT_VIEW_MOTION_BLUR_FILTER, mode, [](CustomScenePassModes) { ADD_FAILURE() << "Draws the scene again"; });
        EXPECT_TRUE(m_skipped);
        Expect_Color(Finish(), WHITE);
        ++frames;
        Renderer::End_Scene(false);
    }
    EXPECT_EQ(frames, 12); // The effect has 60 steps and takes 5 of them each time.
    // The block is now three times as wide.
    Expect_Color(Finish(3, 8), WHITE);
    // The streaks of the 30 copies drawn over it reach the edge of the picture. The value was calculated separately.
    Expect_Color(Finish(0, 8), 0xff8c8c8c);
}

TEST_F(W3DScreenFiltersTest, CrossFade)
{
    ScreenCrossFadeFilter::setFadeParameters(10, -1);
    int scenes = 0;
    const auto draw = [&scenes](CustomScenePassModes pass) {
        ++scenes;
        EXPECT_EQ(pass, scenes == 1 ? SCENE_PASS_ALPHA_MASK : SCENE_PASS_DEFAULT);
        Fill_Rectangle(0, 0, SIZE, SIZE, scenes == 1 ? RED : GREEN);
    };
    EXPECT_TRUE(Draw_Frame(FT_VIEW_CROSSFADE, FM_VIEW_CROSSFADE_CIRCLE, draw));
    EXPECT_EQ(scenes, 2);
    Expect_Color(Finish(2, 8), RED);
    Expect_Color(Finish(6, 8), RED);
    Expect_Color(Finish(9, 8), GREEN);
    Expect_Color(Finish(14, 8), GREEN);
    Renderer::End_Scene(false);
}

// The scene itself writes the pattern to the alpha of the picture.
TEST_F(W3DScreenFiltersTest, CrossFadeByAlpha)
{
    ScreenCrossFadeFilter::setFadeParameters(10, -1);
    const auto draw = [](CustomScenePassModes pass) {
        if (pass == SCENE_PASS_ALPHA_MASK)
        {
            Fill_Rectangle(0, 0, SIZE, SIZE, 0x00ff0000);
            Fill_Rectangle(0, 0, SIZE, 4, 0x80ff0000);
            Fill_Rectangle(0, 4, SIZE, 4, RED);
        }
        else
        {
            Fill_Rectangle(0, 0, SIZE, SIZE, GREEN);
        }
    };
    EXPECT_TRUE(Draw_Frame(FT_VIEW_CROSSFADE, FM_VIEW_CROSSFADE_FB_MASK, draw));
    Expect_Color(Finish(8, 1), 0xff807f00);
    Expect_Color(Finish(8, 5), RED);
    Expect_Color(Finish(8, 10), GREEN);
    Renderer::End_Scene(false);
}

// Motion blur needs the last picture, so only the alpha gets the value for soft water edges.
TEST_F(W3DScreenFiltersTest, SoftWaterEdgeKeepsPicture)
{
    WaterTransparencySetting * transparency = newInstance(WaterTransparencySetting);
    transparency->m_minWaterOpacity = 1.0f;
    TheWaterTransparency = transparency;
    TheWritableGlobalData->m_showSoftWaterEdge = TRUE;
    const FilterModes mode = FM_VIEW_MB_IN_ALPHA;
    ASSERT_TRUE(W3DShaderManager::filterSetup(FT_VIEW_MOTION_BLUR_FILTER, mode));
    for (int i = 0; i < 2; ++i)
    {
        ++Get_Frame(*TheGameLogic);
        Draw_Frame(FT_VIEW_MOTION_BLUR_FILTER, mode, [](CustomScenePassModes) { Fill_Rectangle(0, 0, SIZE, SIZE, RED); });
        EXPECT_EQ(m_skipped, i == 1);
        Expect_Color(Finish(), RED);
        Renderer::End_Scene(false);
        Renderer::Set_Color_Write_Mask(RenderColorWrite_RGB | RenderColorWrite_Alpha);
    }
    deleteInstance(transparency);
    TheWaterTransparency = nullptr;
}
