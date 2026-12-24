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

#include <gtest/gtest.h>

#include "WW3D2/Renderer.h"

#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/light.h"
#include "WW3D2/lightenvironment.h"
#include "WW3D2/matrixmapper.h"
#include "WW3D2/shader.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/vertmaterial.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace
{

const int SIZE = 16;
const std::uint32_t BLACK = 0xff000000;

} // namespace

// Draws a surface that faces the camera as the engine does, and reads the picture back. The window has no screen.
class RendererTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "cocoa,offscreen", SDL_HINT_OVERRIDE);
        const bool has_video = SDL_InitSubSystem(SDL_INIT_VIDEO);
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        if (has_video)
        {
            m_window = SDL_CreateWindow("Test", SIZE, SIZE, SDL_WINDOW_HIDDEN);
        }
        if (m_window == nullptr || !Renderer::Init(m_window, false))
        {
            ASSERT_EQ(std::getenv("GENERALS_TEST_REQUIRES_GPU"), nullptr) << SDL_GetError();
            GTEST_SKIP() << "There is no graphics driver: " << SDL_GetError();
        }
        m_is_ready = true;
        ASSERT_TRUE(Renderer::Set_Render_Device(Renderer::Get_Render_Device_Name(0), SIZE, SIZE, 32, 1, false));

        m_vertices = NEW_REF(DX8VertexBufferClass, (DX8_FVF_XYZN, 4));
        m_indices = NEW_REF(DX8IndexBufferClass, (6));
        const Vector3 corners[4] = {Vector3(-20, -20, -10), Vector3(20, -20, -10), Vector3(-20, 20, -10), Vector3(20, 20, -10)};
        const Vector3 normals[4] = {Vector3(0, 0, 1), Vector3(0, 0, 1), Vector3(0, 0, 1), Vector3(0, 0, 1)};
        unsigned short indices[6] = {0, 1, 2, 2, 1, 3};
        m_vertices->Copy(corners, normals, 0, 4);
        m_indices->IndexBufferClass::Copy(indices, 0, 6);

        m_material = NEW_REF(VertexMaterialClass, ());
        m_material->Set_Lighting(true);
        m_material->Set_Ambient(1.0f, 1.0f, 1.0f);
        m_material->Set_Diffuse(1.0f, 1.0f, 1.0f);
        m_shader = ShaderClass::_PresetOpaqueShader;
        m_shader.Set_Texturing(ShaderClass::TEXTURING_DISABLE);
        m_shader.Set_Cull_Mode(ShaderClass::CULL_MODE_DISABLE);

        // Every test starts from the same state, whatever ran before.
        Renderer::Set_Ambient(Vector3(0, 0, 0));
        Renderer::Set_Fog(false, Vector3(0, 0, 0), 0.0f, 1.0f);
        for (unsigned i = 0; i < 4; ++i)
        {
            Renderer::Clear_Light(i);
        }
    }

    void TearDown() override
    {
        REF_PTR_RELEASE(m_texture);
        REF_PTR_RELEASE(m_material);
        REF_PTR_RELEASE(m_vertices);
        REF_PTR_RELEASE(m_indices);
        if (m_is_ready)
        {
            Renderer::Shutdown();
        }
        if (m_window != nullptr)
        {
            SDL_DestroyWindow(m_window);
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    std::uint32_t Draw(const Matrix4x4 & view = Matrix4x4(true))
    {
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        Matrix4x4 projection(true);
        projection.Init_Perspective(1.0f, 1.0f, 1.0f, 100.0f);
        Renderer::Set_Transform(RenderTransform_Projection, projection);
        Renderer::Set_Transform(RenderTransform_World, Matrix4x4(true));
        Renderer::Set_Transform(RenderTransform_View, view);
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Texture(0, m_texture);
        Renderer::Set_Vertex_Buffer(m_vertices);
        Renderer::Set_Index_Buffer(m_indices, 0);
        Renderer::Draw_Triangles(0, 2, 0, 4);
        const std::uint32_t color = Finish();
        Renderer::End_Scene(false);
        return color;
    }

    // Returns the color in the middle of the picture so far.
    static std::uint32_t Finish()
    {
        SurfaceClass * picture = Renderer::Get_Back_Buffer();
        int pitch = 0;
        const unsigned char * bytes = static_cast<const unsigned char *>(picture->Lock(&pitch));
        std::uint32_t color = 0;
        std::memcpy(&color, bytes + SIZE / 2 * pitch + SIZE / 2 * 4, sizeof(color));
        picture->Unlock();
        REF_PTR_RELEASE(picture);
        return color | 0xff000000;
    }

    static void Expect_Color(std::uint32_t actual, std::uint32_t expected)
    {
        for (int shift = 0; shift < 24; shift += 8)
        {
            EXPECT_NEAR(int(actual >> shift & 255), int(expected >> shift & 255), 2) << std::hex << actual << " instead of " << expected;
        }
    }

    SDL_Window * m_window = nullptr;
    bool m_is_ready = false;
    DX8VertexBufferClass * m_vertices = nullptr;
    DX8IndexBufferClass * m_indices = nullptr;
    VertexMaterialClass * m_material = nullptr;
    TextureClass * m_texture = nullptr;
    ShaderClass m_shader;
};

TEST_F(RendererTest, SceneLightsStayUntilCleared)
{
    Expect_Color(Draw(), BLACK);
    Renderer::Set_Ambient(Vector3(0.0f, 0.0f, 0.4f));
    LightClass * sun = NEW_REF(LightClass, (LightClass::DIRECTIONAL));
    sun->Set_Spot_Direction(Vector3(0, 0, -1));
    sun->Set_Ambient(Vector3(0, 0, 0));
    sun->Set_Diffuse(Vector3(1.0f, 0.5f, 0.0f));
    sun->Set_Intensity(0.8f);
    Renderer::Set_Light(0, *sun);
    REF_PTR_RELEASE(sun);
    Expect_Color(Draw(), 0xffcc6666);
    Expect_Color(Draw(), 0xffcc6666);
    Renderer::Clear_Light(0);
    Expect_Color(Draw(), 0xff000066);
}

TEST_F(RendererTest, LightEnvironmentReplacesLights)
{
    LightClass * sun = NEW_REF(LightClass, (LightClass::DIRECTIONAL));
    sun->Set_Spot_Direction(Vector3(0, 0, -1));
    sun->Set_Diffuse(Vector3(1, 1, 1));
    for (unsigned i = 0; i < 4; ++i)
    {
        Renderer::Set_Light(i, *sun);
    }
    REF_PTR_RELEASE(sun);
    Expect_Color(Draw(), 0xffffffff);

    LightClass * lamp = NEW_REF(LightClass, (LightClass::DIRECTIONAL));
    Matrix3D transform(true);
    transform.Rotate_X(WWMATH_PI); // The light goes along the z axis of the object.
    lamp->Set_Transform(transform);
    lamp->Set_Ambient(Vector3(0, 0, 0));
    lamp->Set_Diffuse(Vector3(0.0f, 0.6f, 0.0f));
    LightEnvironmentClass environment;
    environment.Reset(Vector3(0, 0, -10), Vector3(0.2f, 0.0f, 0.0f));
    environment.Add_Light(*lamp);
    REF_PTR_RELEASE(lamp);
    environment.Pre_Render_Update(Matrix3D(true));
    Renderer::Set_Light_Environment(&environment);
    Expect_Color(Draw(), 0xff339900);
    Renderer::Set_Light_Environment(nullptr);
    Expect_Color(Draw(), 0xff339900);
}

// The shader of the mesh decides how the fog of the scene looks.
TEST_F(RendererTest, ShaderSelectsFog)
{
    m_material->Set_Lighting(false); // White
    // The surface is near the middle of the fog, which leaves half of it visible.
    Renderer::Set_Fog(true, Vector3(1.0f, 0.0f, 0.0f), -10000.0f, 10020.0f);
    m_shader.Set_Fog_Func(ShaderClass::FOG_DISABLE);
    Expect_Color(Draw(), 0xffffffff);
    m_shader.Set_Fog_Func(ShaderClass::FOG_ENABLE);
    Expect_Color(Draw(), 0xffff8080);
    m_shader.Set_Fog_Func(ShaderClass::FOG_SCALE_FRAGMENT);
    Expect_Color(Draw(), 0xff808080);
    m_shader.Set_Fog_Func(ShaderClass::FOG_WHITE);
    Expect_Color(Draw(), 0xffffffff);
    m_shader.Set_Fog_Func(ShaderClass::FOG_ENABLE);
    Renderer::Set_Fog(false, Vector3(1.0f, 0.0f, 0.0f), -10000.0f, 10020.0f);
    Expect_Color(Draw(), 0xffffffff);
}

// The way in which W3DScene.cpp shows units behind buildings: every pixel remembers the player whose unit it hides, and
// a rectangle over the whole screen then adds the color of the player.
TEST_F(RendererTest, ShowsUnitsBehindBuildings)
{
    const unsigned player = 3 << 3;
    Renderer::Set_Ambient(Vector3(1.0f, 1.0f, 1.0f)); // Everything is white.
    Expect_Color(Draw(), 0xffffffff);

    const auto draw_surface = [this](float distance)
    {
        Matrix4x4 world(true);
        world[2][3] = -distance;
        Renderer::Set_Transform(RenderTransform_World, world);
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Vertex_Buffer(m_vertices);
        Renderer::Set_Index_Buffer(m_indices, 0);
        Renderer::Draw_Triangles(0, 2, 0, 4);
    };

    Renderer::Begin_Scene();
    Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
    draw_surface(0.0f); // The building
    Renderer::Set_Stencil_Enable(true);
    Renderer::Set_Stencil_Ref(player);
    Renderer::Set_Stencil_Mask(0xffffffff);
    Renderer::Set_Stencil_Write_Mask(0xffffffff);
    Renderer::Set_Stencil_Compare(RenderCompare_Always);
    Renderer::Set_Stencil_Fail_Op(RenderStencilOp_Keep);
    Renderer::Set_Stencil_ZFail_Op(RenderStencilOp_Replace);
    Renderer::Set_Stencil_Pass_Op(RenderStencilOp_Keep);
    draw_surface(20.0f); // The unit

    RenderScreenVertex corners[4];
    corners[0].Set(SIZE, SIZE, 0.0f, 1.0f, 0x80ff0000);
    corners[1].Set(SIZE, 0, 0.0f, 1.0f, 0x80ff0000);
    corners[2].Set(0, SIZE, 0.0f, 1.0f, 0x80ff0000);
    corners[3].Set(0, 0, 0.0f, 1.0f, 0x80ff0000);
    VertexMaterialClass * prelit = VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
    Renderer::Set_Material(prelit);
    REF_PTR_RELEASE(prelit);
    Renderer::Apply_Render_State_Changes();
    Renderer::Set_Stencil_Compare(RenderCompare_Equal);
    Renderer::Set_Stencil_ZFail_Op(RenderStencilOp_Keep);
    Renderer::Set_Alpha_Blend_Enable(true);
    Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
    Renderer::Set_Stencil_Ref(player + 8);
    Renderer::Draw_Screen_Space_Strip(corners, 4); // Another player
    Expect_Color(Finish(), 0xffffffff);
    Renderer::Set_Stencil_Ref(player);
    Renderer::Draw_Screen_Space_Strip(corners, 4);
    Expect_Color(Finish(), 0xffff7f7f);

    Renderer::Set_Stencil_Enable(false);
    Renderer::Set_Alpha_Blend_Enable(false);
    Renderer::Set_Blend_Factors(RenderBlend_One, RenderBlend_Zero);
    Renderer::End_Scene(false);
}

// The fog of war and the shadows of clouds lie on the ground like this: the inverse of the view turns the position in
// view space into the one in the world, so the picture stays in its place when the camera moves.
TEST_F(RendererTest, ProjectsTextureOnGround)
{
    m_texture = NEW_REF(TextureClass, (256, 256, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
    m_texture->Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    m_texture->Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    SurfaceClass * surface = m_texture->Get_Surface_Level();
    int pitch = 0;
    unsigned char * bytes = static_cast<unsigned char *>(surface->Lock(&pitch));
    for (std::uint32_t y = 0; y < 256; ++y)
    {
        for (std::uint32_t x = 0; x < 256; ++x)
        {
            const std::uint32_t color = 0xff000000 | x << 16 | y << 8;
            std::memcpy(bytes + y * pitch + x * 4, &color, sizeof(color));
        }
    }
    surface->Unlock();
    REF_PTR_RELEASE(surface);
    m_shader.Set_Texturing(ShaderClass::TEXTURING_ENABLE);
    m_material->Set_Lighting(false);

    const Vector2 camera_positions[] = {Vector2(0, 0), Vector2(5, 0), Vector2(-4, 6)};
    for (const Vector2 & position : camera_positions)
    {
        Matrix4x4 view(true);
        view[0][3] = -position.X;
        view[1][3] = -position.Y;
        // The texture covers -16 to 16. The mapper turns it upside down.
        Matrix4x4 to_texture(true);
        to_texture[0][0] = to_texture[1][1] = 1.0f / 16.0f;
        Matrix4x4 to_world(true);
        to_world[0][3] = position.X;
        to_world[1][3] = position.Y;
        Matrix4x4 transform;
        Matrix4x4::Multiply(to_texture, to_world, &transform);

        // The mapper of a material sets the coordinates when the material is applied.
        MatrixMapperClass * mapper = NEW_REF(MatrixMapperClass, (0));
        mapper->Set_Type(MatrixMapperClass::ORTHO_PROJECTION);
        mapper->Set_Texture_Transform(transform, 256.0f);
        m_material->Set_Mapper(mapper, 0);
        REF_PTR_RELEASE(mapper);

        // The pixel right below the middle is up to one unit away.
        const std::uint32_t color = Draw(view);
        EXPECT_NEAR(int(color >> 16 & 255), 128 + position.X * 8, 9) << position.X << ", " << position.Y;
        EXPECT_NEAR(int(color >> 8 & 255), 128 - position.Y * 8, 9) << position.X << ", " << position.Y;
    }
}
