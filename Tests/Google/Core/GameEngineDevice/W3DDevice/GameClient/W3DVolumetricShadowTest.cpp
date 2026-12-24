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
#include "W3DDevice/GameClient/W3DShadow.h"
#include "W3DDevice/GameClient/W3DVolumetricShadow.h"
#include "WW3D2/camera.h"
#include "WW3D2/mesh.h"
#include "WW3D2/meshmdl.h"

extern const FrustumClass * shadowCameraFrustum;

namespace
{

constexpr float BOX_EXTENT = 6.0f;

class BoxModel : public MeshModelClass
{
public:
    BoxModel()
    {
        // The corners of every triangle are counterclockwise when seen from outside.
        static const TriIndex triangles[12] = {
            TriIndex(0, 2, 1), TriIndex(1, 2, 3), TriIndex(4, 5, 6), TriIndex(5, 7, 6),
            TriIndex(0, 1, 4), TriIndex(1, 5, 4), TriIndex(2, 6, 3), TriIndex(3, 6, 7),
            TriIndex(0, 4, 2), TriIndex(2, 4, 6), TriIndex(1, 3, 5), TriIndex(3, 7, 5)};
        Reset(12, 8, 1);
        std::memcpy(get_polys(), triangles, sizeof(triangles));
        for (int i = 0; i < 8; ++i)
        {
            Get_Vertex_Array()[i].Set((i & 1) != 0 ? BOX_EXTENT : -BOX_EXTENT, (i & 2) != 0 ? BOX_EXTENT : -BOX_EXTENT, (i & 4) != 0 ? BOX_EXTENT : -BOX_EXTENT);
        }
        Compute_Bounds(nullptr);
        Set_Name("Box");
    }
};

class BoxMesh : public MeshClass
{
public:
    BoxMesh() { Model = NEW_REF(BoxModel, ()); }
};

} // namespace

// A camera 50 units above a white ground looks straight down, and one pixel is about 3.4 units wide. A box floats 14 units
// above the ground. The light comes from the left at 45 degrees, so the shadow lies as far to the right of the box.
class W3DVolumetricShadowTest : public RendererTest
{
protected:
    static constexpr std::uint32_t WHITE = 0xffffffff;
    static constexpr std::uint32_t SHADOW = 0xffa0a0a0;
    static constexpr int UNDER_BOX = 4;
    static constexpr int IN_SHADOW = 8;
    static constexpr int BEHIND_SHADOW = 12;

    void SetUp() override
    {
        ASSERT_NE(TheGlobalData, nullptr);
        ASSERT_EQ(TheTacticalView, nullptr);
        ASSERT_EQ(TheTerrainRenderObject, nullptr);
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        m_used_shadow_volumes = TheGlobalData->m_useShadowVolumes;
        TheWritableGlobalData->m_useShadowVolumes = TRUE;
        m_is_ready_for_shadows = true;
        TheTacticalView = NEW ViewDummy;
        TheTacticalView->setWidth(SIZE);
        TheTacticalView->setHeight(SIZE);
        // The terrain only tells how deep the ground is, and a headless one needs no pictures.
        const Bool was_headless = TheGlobalData->m_headless;
        TheWritableGlobalData->m_headless = TRUE;
        TheTerrainRenderObject = NEW_REF(FlatHeightMapRenderObjClass, ());
        TheWritableGlobalData->m_headless = was_headless;

        m_camera = NEW_REF(CameraClass, ());
        m_camera->Set_Transform(Matrix3D(Vector3(0, 0, 50)));
        shadowCameraFrustum = &m_camera->Get_Frustum();

        TheW3DShadowManager = NEW W3DShadowManager;
        ASSERT_TRUE(TheW3DShadowManager->init());
        TheW3DShadowManager->setLightPosition(0, -10000, 0, 10000);

        m_box = NEW_REF(BoxMesh, ());
        m_box->Set_Transform(Matrix3D(Vector3(-14, -3, 14)));
        Shadow::ShadowTypeInfo info = {};
        info.m_type = SHADOW_VOLUME;
        m_shadow = TheW3DShadowManager->addShadow(m_box, &info);
        ASSERT_NE(m_shadow, nullptr);
    }

    void TearDown() override
    {
        if (TheW3DShadowManager != nullptr)
        {
            TheW3DShadowManager->removeAllShadows();
            TheW3DShadowManager->Reset();
            delete TheW3DShadowManager;
            TheW3DShadowManager = nullptr;
        }
        shadowCameraFrustum = nullptr;
        REF_PTR_RELEASE(m_box);
        REF_PTR_RELEASE(m_camera);
        REF_PTR_RELEASE(TheTerrainRenderObject);
        delete TheTacticalView;
        TheTacticalView = nullptr;
        if (m_is_ready_for_shadows)
        {
            TheWritableGlobalData->m_useShadowVolumes = m_used_shadow_volumes;
        }
        RendererTest::TearDown();
    }

    void Draw_Ground()
    {
        m_material->Set_Lighting(true);
        Renderer::Set_Ambient(Vector3(1, 1, 1));
        Matrix4x4 projection(true);
        projection.Init_Perspective(1.0f, 1.0f, 1.0f, 100.0f);
        Renderer::Set_Transform(RenderTransform_Projection, projection);
        Renderer::Set_Transform(RenderTransform_World, Matrix3D(Vector3(0, 0, 10)));
        Renderer::Set_Transform(RenderTransform_View, Matrix3D(Vector3(0, 0, -50)));
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Texture(0, nullptr);
        Renderer::Set_Vertex_Buffer(m_vertices);
        Renderer::Set_Index_Buffer(m_indices, 0);
        Renderer::Draw_Triangles(0, 2, 0, 4);
    }

    // The shadow has the expected color, and the ground on both sides of it is white.
    void Expect_Shadow(std::uint32_t expected, unsigned int stencil = 0)
    {
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f, 1.0f, stencil);
        Draw_Ground();
        TheW3DVolumetricShadowManager->renderShadows(FALSE);
        Expect_Color(Finish(IN_SHADOW), expected);
        Expect_Color(Finish(UNDER_BOX), WHITE);
        Expect_Color(Finish(BEHIND_SHADOW), WHITE);
        // The shadows leave no state behind that hides what comes next.
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        Draw_Ground();
        Expect_Color(Finish(IN_SHADOW), WHITE);
        Renderer::End_Scene(false);
    }

    CameraClass * m_camera = nullptr;
    BoxMesh * m_box = nullptr;
    Shadow * m_shadow = nullptr;
    Bool m_used_shadow_volumes = FALSE;
    bool m_is_ready_for_shadows = false;
};

// The first picture draws the shadow from the buffers that several still objects share.
TEST_F(W3DVolumetricShadowTest, DarkensGroundOfStillObject)
{
    Expect_Shadow(SHADOW);
    Expect_Shadow(SHADOW);
}

// The shadow of an object that turns is made anew for each picture.
TEST_F(W3DVolumetricShadowTest, DarkensGroundOfTurningObject)
{
    for (int i = 0; i < 4; ++i)
    {
        Matrix3D transform(Vector3(-14, -3, 14));
        transform.Rotate_Z(0.1f * float(i));
        m_box->Set_Transform(transform);
        Expect_Shadow(SHADOW);
    }
}

TEST_F(W3DVolumetricShadowTest, FollowsObject)
{
    Expect_Shadow(SHADOW);
    m_box->Set_Transform(Matrix3D(Vector3(-14, 30, 14)));
    Expect_Shadow(WHITE);
}

TEST_F(W3DVolumetricShadowTest, EndsWithObject)
{
    Expect_Shadow(SHADOW);
    TheW3DShadowManager->removeShadow(m_shadow);
    m_shadow = nullptr;
    Expect_Shadow(WHITE);
}

// The highest bit marks units that are hidden behind a building. There the ground is not visible.
TEST_F(W3DVolumetricShadowTest, SparesHiddenUnits)
{
    TheW3DShadowManager->setStencilShadowMask(0x80808080);
    Expect_Shadow(SHADOW);
    Expect_Shadow(WHITE, 0x80);
}

TEST_F(W3DVolumetricShadowTest, SurvivesDeviceReset)
{
    Expect_Shadow(SHADOW);
    TheW3DShadowManager->ReleaseResources();
    ASSERT_TRUE(TheW3DShadowManager->ReAcquireResources());
    Expect_Shadow(SHADOW);
}
