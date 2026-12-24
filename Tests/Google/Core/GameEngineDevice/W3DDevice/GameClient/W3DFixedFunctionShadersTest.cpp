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

#include "Lib/BaseType.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"

// Draws a piece of ground with the custom shaders, in as many passes as the shader needs.
class W3DFixedFunctionShadersTest : public RendererTest
{
protected:
    static constexpr float X = 100.0f;
    static constexpr float Y = 50.0f;

    void SetUp() override
    {
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        W3DShaderManager::init();
        m_shader.Set_Texturing(ShaderClass::TEXTURING_ENABLE);
        m_material->Set_Lighting(false);
        m_ground = NEW_REF(DX8VertexBufferClass, (dynamic_fvf_type, 4));
    }

    void TearDown() override
    {
        for (TextureClass *& texture : m_textures)
        {
            REF_PTR_RELEASE(texture);
        }
        if (m_ground != nullptr)
        {
            W3DShaderManager::shutdown();
        }
        REF_PTR_RELEASE(m_ground);
        RendererTest::TearDown();
    }

    std::uint32_t Draw_Ground(W3DShaderManager::ShaderTypes shader, std::uint32_t diffuse)
    {
        {
            VertexBufferClass::WriteLockClass lock(m_ground);
            VertexFormatXYZNDUV2 * vertices = static_cast<VertexFormatXYZNDUV2 *>(lock.Get_Vertex_Array());
            for (int i = 0; i < 4; ++i)
            {
                VertexFormatXYZNDUV2 vertex = {};
                vertex.x = X + ((i & 1) != 0 ? 20.0f : -20.0f);
                vertex.y = Y + ((i & 2) != 0 ? 20.0f : -20.0f);
                vertex.nz = 1.0f;
                vertex.diffuse = diffuse;
                vertices[i] = vertex;
            }
        }
        for (int i = 0; i < 4; ++i)
        {
            W3DShaderManager::setTexture(i, m_textures[i]);
        }

        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(1.0f, 1.0f, 1.0f), 1.0f);
        Matrix4x4 projection(true);
        projection.Init_Perspective(1.0f, 1.0f, 1.0f, 100.0f);
        Matrix4x4 view(true);
        view[0][3] = -X;
        view[1][3] = -Y;
        view[2][3] = -10.0f;
        Renderer::Set_Transform(RenderTransform_Projection, projection);
        Renderer::Set_Transform(RenderTransform_World, Matrix4x4(true));
        Renderer::Set_Transform(RenderTransform_View, view);
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Vertex_Buffer(m_ground);
        Renderer::Set_Index_Buffer(m_indices, 0);
        for (int pass = 0; pass < W3DShaderManager::getShaderPasses(shader); ++pass)
        {
            W3DShaderManager::setShader(shader, pass);
            Renderer::Draw_Triangles(0, 2, 0, 4);
        }
        W3DShaderManager::resetShader(shader);
        const std::uint32_t color = Finish();
        Renderer::End_Scene(false);
        return color;
    }

    DX8VertexBufferClass * m_ground = nullptr;
    TextureClass * m_textures[4] = {};
};

// The ground, a second layer that its alpha blends over it, and then the clouds and the light map, which make it darker.
TEST_F(W3DFixedFunctionShadersTest, DrawsTerrain)
{
    m_textures[0] = Create_Plain_Texture(0xffff8000);
    m_textures[1] = Create_Plain_Texture(0x800000ff);
    m_textures[2] = Create_Plain_Texture(0xff80ffff);
    m_textures[3] = Create_Plain_Texture(0xffffff80);

    EXPECT_EQ(W3DShaderManager::getShaderPasses(W3DShaderManager::ST_TERRAIN_BASE), 2);
    EXPECT_EQ(W3DShaderManager::getShaderPasses(W3DShaderManager::ST_TERRAIN_BASE_NOISE12), 3);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE, 0x00ffffff), 0xffff8000); // No second layer
    Expect_Color(Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE, 0xffffffff), 0xff7f4080);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE, 0xff808080), 0xff402040); // Half the light
    Expect_Color(Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE_NOISE1, 0xffffffff), 0xff404080);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE_NOISE2, 0xffffffff), 0xff7f4040);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE_NOISE12, 0xffffffff), 0xff404040);
}

// A road is as transparent as its texture. The light map must not make the ground darker where the road is transparent.
TEST_F(W3DFixedFunctionShadersTest, DrawsRoad)
{
    m_textures[1] = Create_Plain_Texture(0xff80ffff);
    m_textures[2] = Create_Plain_Texture(0xffffff80);

    m_textures[0] = Create_Plain_Texture(0xffff8040);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE, 0xffffffff), 0xffff8040);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE, 0x80ffffff), 0xffffbf9f);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE_NOISE1, 0xffffffff), 0xff808040);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE_NOISE2, 0xffffffff), 0xffff8020);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE_NOISE12, 0xffffffff), 0xff808020);
    REF_PTR_RELEASE(m_textures[0]);

    m_textures[0] = Create_Plain_Texture(0x00ff8040);
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE_NOISE12, 0xffffffff), 0xffffffff);
    // The second pass multiplies with the alpha of the vertex, not with its color.
    Expect_Color(Draw_Ground(W3DShaderManager::ST_ROAD_BASE_NOISE12, 0x80ff0000), 0xff808080);
}

// The light map repeats every 315 units, wherever the camera is.
TEST_F(W3DFixedFunctionShadersTest, LightMapLiesOnGround)
{
    m_textures[0] = Create_Plain_Texture(0xffffffff);
    m_textures[1] = Create_Plain_Texture(0x00000000);
    m_textures[3] = Create_Gradient();
    const std::uint32_t color = Draw_Ground(W3DShaderManager::ST_TERRAIN_BASE_NOISE2, 0xffffffff);
    EXPECT_NEAR(int(color >> 16 & 255), X / 315 * 256, 2);
    EXPECT_NEAR(int(color >> 8 & 255), Y / 315 * 256, 2);
}
