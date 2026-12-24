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

#include "Common/GameMemory.h"
#include "GameClient/View.h"
#include "W3DDevice/GameClient/W3DSmudge.h"
#include "WW3D2/camera.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/ww3d.h"

// The left half of the picture is red and the right half green. A smudge in the middle moves what is behind it.
class W3DSmudgeTest : public RendererTest
{
protected:
    static constexpr std::uint32_t RED = 0xffff0000;
    static constexpr std::uint32_t GREEN = 0xff00ff00;

    void SetUp() override
    {
        ASSERT_EQ(TheTacticalView, nullptr);
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        TheTacticalView = NEW ViewDummy;
        TheTacticalView->setWidth(SIZE);
        TheTacticalView->setHeight(SIZE);
        m_camera = NEW_REF(CameraClass, ());
        m_camera->Set_View_Plane(1.0f, 1.0f);
        m_camera->Set_Clip_Planes(1.0f, 200.0f);
        m_smudges = NEW W3DSmudgeManager;
        m_smudges->init();
        m_set = m_smudges->addSmudgeSet();
    }

    void TearDown() override
    {
        delete m_smudges;
        REF_PTR_RELEASE(m_camera);
        delete TheTacticalView;
        TheTacticalView = nullptr;
        RendererTest::TearDown();
    }

    bool Init_Renderer() override { return WW3D::Init(m_window) == WW3D_ERROR_OK; }
    void Shutdown_Renderer() override { WW3D::Shutdown(); }

    // It is 40 units wide, which is about 12 pixels.
    Smudge * Add_Smudge(float offset, float opacity = 1.0f)
    {
        Smudge * smudge = m_set->addSmudgeToSet(m_next_identifier++);
        smudge->m_pos.Set(0, 0, -50);
        smudge->m_offset.Set(offset, 0);
        smudge->m_size = 40.0f;
        smudge->m_opacity = opacity;
        smudge->m_draw = TRUE;
        return smudge;
    }

    void Draw_Smudges()
    {
        Renderer::Begin_Scene();
        Renderer::Set_Viewport({0, 0, SIZE, SIZE, 0.0f, 1.0f});
        Renderer::Clear(true, true, Vector3(1, 0, 0), 1.0f);
        Renderer::Set_Viewport({SIZE / 2, 0, SIZE / 2, SIZE, 0.0f, 1.0f});
        Renderer::Clear(true, true, Vector3(0, 1, 0), 1.0f);
        m_camera->Apply();
        RenderInfoClass info(*m_camera);
        m_smudges->render(info);
        Renderer::End_Scene(false);
    }

    static bool Is_Greener_Than_Red(std::uint32_t color) { return (color >> 8 & 255) > (color >> 16 & 255); }

    CameraClass * m_camera = nullptr;
    W3DSmudgeManager * m_smudges = nullptr;
    SmudgeSet * m_set = nullptr;
    char * m_next_identifier = nullptr;
};

TEST_F(W3DSmudgeTest, MovesBackground)
{
    EXPECT_TRUE(m_smudges->getHardwareSupport());
    Add_Smudge(0.4f);
    Draw_Smudges();
    EXPECT_EQ(m_smudges->getSmudgeCountLastFrame(), 1);
    EXPECT_TRUE(Is_Greener_Than_Red(Finish(7, 8)));
    Expect_Color(Finish(1, 8), RED);
    Expect_Color(Finish(7, 1), RED);
    Expect_Color(Finish(8, 1), GREEN);

    // The next frame shows the new background and not the one before.
    m_smudges->reset();
    m_set = m_smudges->addSmudgeSet();
    Add_Smudge(-0.4f);
    Draw_Smudges();
    EXPECT_FALSE(Is_Greener_Than_Red(Finish(7, 8)));
    EXPECT_FALSE(Is_Greener_Than_Red(Finish(8, 8)));
    Expect_Color(Finish(14, 8), GREEN);
}

TEST_F(W3DSmudgeTest, LeavesOutHiddenSmudges)
{
    Add_Smudge(0.4f)->m_draw = FALSE;
    Draw_Smudges();
    EXPECT_EQ(m_smudges->getSmudgeCountLastFrame(), 0);
    Expect_Color(Finish(7, 8), RED);
}

// One draw call takes 500 smudges. Only the last one is visible.
TEST_F(W3DSmudgeTest, DrawsManySmudges)
{
    for (int i = 0; i < 500; ++i)
    {
        Add_Smudge(0.0f, 0.0f);
    }
    Add_Smudge(0.4f);
    Draw_Smudges();
    EXPECT_EQ(m_smudges->getSmudgeCountLastFrame(), 501);
    EXPECT_TRUE(Is_Greener_Than_Red(Finish(7, 8)));
}
