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

#include "W3DDevice/GameClient/W3DTreeShader.h"

// Draws the picture of a plant as W3DTreeBuffer does, seen from above. It is 40 units wide and lies 2 units above its ground.
class W3DTreeShaderTest : public RendererTest
{
protected:
    static constexpr float HEIGHT = 2.0f;
    static constexpr int CENTER = 128;

    void SetUp() override
    {
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        m_shader.Set_Texturing(ShaderClass::TEXTURING_ENABLE);
        m_shader.Set_Primary_Gradient(ShaderClass::GRADIENT_MODULATE);
        m_texture = Create_Gradient();
        m_plant = NEW_REF(DX8VertexBufferClass, (DX8_FVF_XYZNDUV1, 4));
        m_offsets[2].Set(3.0f, -1.5f, 0.0f);
    }

    void TearDown() override
    {
        REF_PTR_RELEASE(m_plant);
        RendererTest::TearDown();
    }

    void Set_Plant(int sway_type, float brightness)
    {
        VertexBufferClass::WriteLockClass lock(m_plant);
        VertexFormatXYZNDUV1 * vertices = static_cast<VertexFormatXYZNDUV1 *>(lock.Get_Vertex_Array());
        for (int i = 0; i < 4; ++i)
        {
            VertexFormatXYZNDUV1 vertex = {};
            vertex.x = (i & 1) != 0 ? 20.0f : -20.0f;
            vertex.y = (i & 2) != 0 ? 20.0f : -20.0f;
            vertex.z = -10.0f;
            vertex.nx = float(sway_type);
            vertex.ny = brightness;
            vertex.nz = vertex.z - HEIGHT;
            vertex.diffuse = 0xffffffff;
            vertex.u1 = (i & 1) != 0 ? 1.0f : 0.0f;
            vertex.v1 = (i & 2) != 0 ? 1.0f : 0.0f;
            vertices[i] = vertex;
        }
    }

    std::uint32_t Draw_Plant(bool with_tree_shader = true)
    {
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        Matrix4x4 projection(true);
        projection.Init_Perspective(1.0f, 1.0f, 1.0f, 100.0f);
        Renderer::Set_Transform(RenderTransform_Projection, projection);
        Renderer::Set_Transform(RenderTransform_World, Matrix4x4(true));
        Renderer::Set_Transform(RenderTransform_View, Matrix4x4(true));
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Texture(0, m_texture);
        Renderer::Set_Vertex_Buffer(m_plant);
        Renderer::Set_Index_Buffer(m_indices, 0);
        Renderer::Apply_Render_State_Changes();
        W3DTreeShader shader;
        shader.load();
        if (with_tree_shader)
        {
            shader.begin(m_offsets, 10);
            shader.apply();
        }
        Renderer::Draw_Triangles(0, 2, 0, 4);
        if (with_tree_shader)
        {
            shader.end();
        }
        shader.release();
        const std::uint32_t color = Finish();
        Renderer::End_Scene(false);
        return color;
    }

    static int Red(std::uint32_t color) { return int(color >> 16 & 255); }
    static int Green(std::uint32_t color) { return int(color >> 8 & 255); }

    DX8VertexBufferClass * m_plant = nullptr;
    Vector3 m_offsets[10] = {};
};

// Offset 3 moves the plant by 6 units to the right and by 3 down, so the middle shows another part of the picture.
TEST_F(W3DTreeShaderTest, MovesPlantByItsHeight)
{
    Set_Plant(3, 1.0f);
    const std::uint32_t moved = Draw_Plant();
    EXPECT_NEAR(Red(moved), CENTER - 6 * 256 / 40, 2);
    EXPECT_NEAR(Green(moved), CENTER + 3 * 256 / 40, 2);

    // Other plants use other offsets, and with 0 there is none.
    for (const int sway_type : {0, 1, 10})
    {
        Set_Plant(sway_type, 1.0f);
        const std::uint32_t still = Draw_Plant();
        EXPECT_NEAR(Red(still), CENTER, 2);
        EXPECT_NEAR(Green(still), CENTER, 2);
    }
}

// A plant that a unit pushes aside gets darker. The material has lighting, which must not touch the plant.
TEST_F(W3DTreeShaderTest, DarkensPlant)
{
    Set_Plant(0, 0.5f);
    const std::uint32_t color = Draw_Plant();
    EXPECT_NEAR(Red(color), CENTER / 2, 2);
    EXPECT_NEAR(Green(color), CENTER / 2, 2);
}

// Everything after the trees is drawn with lighting again. The scene has no light, so it is black.
TEST_F(W3DTreeShaderTest, EndsWithTrees)
{
    Set_Plant(3, 1.0f);
    Draw_Plant();
    Expect_Color(Draw_Plant(false), BLACK);
}

// Every vertex keeps its part of the shroud while it sways, so the shroud moves together with the plant.
TEST_F(W3DTreeShaderTest, PlantKeepsItsShroud)
{
    REF_PTR_RELEASE(m_texture);
    m_texture = Create_Gradient();
    m_material->Set_Lighting(false);
    Matrix4x4 transform(true);
    transform[0][0] = transform[1][1] = 1.0f / 40.0f;
    transform[0][3] = transform[1][3] = 0.5f;

    for (const int sway_type : {0, 3})
    {
        Set_Plant(sway_type, 1.0f);
        Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
        Renderer::Set_Texture_Transform(0, transform);
        Renderer::Set_Texture_Transform_Count(0, 2);
        const std::uint32_t color = Draw_Plant();
        EXPECT_NEAR(Red(color), sway_type == 0 ? CENTER : CENTER - 6 * 256 / 40, 2);
    }
    Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV);
    Renderer::Set_Texture_Transform_Count(0, 0);
}
