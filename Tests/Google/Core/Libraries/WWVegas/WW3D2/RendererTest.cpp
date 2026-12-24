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

#include "RendererTestFixture.h"

#include "WW3D2/light.h"
#include "WW3D2/lightenvironment.h"
#include "WW3D2/matrixmapper.h"
#include "WW3D2/RenderResources.h"

#include <algorithm>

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
    m_texture = Create_Gradient();
    m_texture->Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    m_texture->Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_NONE);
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

TEST_F(RendererTest, GeneratesTextureLevels)
{
    // The average is rounded for every channel on its own. One row is halved in only one direction.
    TextureClass * texture = NEW_REF(TextureClass, (4, 1, WW3D_FORMAT_A1R5G5B5, MIP_LEVELS_ALL));
    IDirect3DBaseTexture8 * image = texture->Peek_D3D_Base_Texture();
    ASSERT_EQ(RenderResources::Get_Texture_Level_Count(image), 3u);
    const std::uint16_t pixels[4] = {0x8000 | 31 << 10 | 1, 0x8000 | 2, 0x8000 | 31 << 5, 10 << 5};
    RenderLockedImage locked;
    RenderResources::Lock_Texture(image, 0, locked);
    std::memcpy(locked.bits, pixels, sizeof(pixels));
    RenderResources::Unlock_Texture(image, 0);

    RenderResources::Generate_Texture_Levels(image);

    std::uint16_t half[2];
    RenderResources::Lock_Texture(image, 1, locked);
    std::memcpy(half, locked.bits, sizeof(half));
    RenderResources::Unlock_Texture(image, 1);
    EXPECT_EQ(half[0], 0x8000 | 16 << 10 | 2);
    EXPECT_EQ(half[1], 0x8000 | 21 << 5);
    std::uint16_t quarter;
    RenderResources::Lock_Texture(image, 2, locked);
    std::memcpy(&quarter, locked.bits, sizeof(quarter));
    RenderResources::Unlock_Texture(image, 2);
    EXPECT_EQ(quarter, 0x8000 | 8 << 10 | 11 << 5 | 1);
    REF_PTR_RELEASE(texture);
}

// The option for the texture quality leaves out the largest levels.
TEST_F(RendererTest, DrawsFromFirstLevel)
{
    m_texture = NEW_REF(TextureClass, (4, 4, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_ALL));
    IDirect3DBaseTexture8 * image = m_texture->Peek_D3D_Base_Texture();
    const std::uint32_t colors[3] = {0xffff0000, 0xff00ff00, 0xff0000ff};
    for (unsigned level = 0; level < 3; ++level)
    {
        RenderLockedImage locked;
        RenderResources::Lock_Texture(image, level, locked);
        std::uint32_t * pixels = static_cast<std::uint32_t *>(locked.bits);
        std::fill(pixels, pixels + (4 >> level) * (4 >> level), colors[level]);
        RenderResources::Unlock_Texture(image, level);
    }
    m_shader.Set_Texturing(ShaderClass::TEXTURING_ENABLE);
    m_material->Set_Lighting(false);
    Expect_Color(Draw(), 0xffff0000);
    RenderResources::Set_Texture_First_Level(image, 1);
    Expect_Color(Draw(), 0xff00ff00);
    RenderResources::Set_Texture_First_Level(image, 100);
    Expect_Color(Draw(), 0xff0000ff);
    RenderResources::Set_Texture_First_Level(image, 0);
    Expect_Color(Draw(), 0xffff0000);
}

// The picture is 16 pixels high, so a point at a distance of 50 is 16 / 50 pixels wide for every unit of its size.
TEST_F(RendererTest, DrawsPointSprites)
{
    const std::uint32_t RED = 0xffff0000;
    const std::uint32_t GREEN = 0xff00ff00;
    const std::uint32_t BLUE = 0xff0000ff;
    const std::uint32_t WHITE = 0xffffffff;
    m_texture = NEW_REF(TextureClass, (64, 64, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
    Fill(m_texture, [=](std::uint32_t x, std::uint32_t y) { return y < 32 ? (x < 32 ? RED : GREEN) : (x < 32 ? BLUE : WHITE); });
    m_texture->Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    m_texture->Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    m_material->Set_Lighting(false);
    m_shader.Set_Texturing(ShaderClass::TEXTURING_ENABLE);

    // The first point is not drawn. The second one is behind the viewer.
    DX8VertexBufferClass * points = NEW_REF(DX8VertexBufferClass, (DX8_FVF_XYZ, 3,
        DX8VertexBufferClass::UsageType(DX8VertexBufferClass::USAGE_DYNAMIC | DX8VertexBufferClass::USAGE_POINTS)));
    const Vector3 positions[] = {Vector3(0, 0, -25), Vector3(0, 0, 30), Vector3(0, 0, -30)};
    void * memory = Renderer::Lock_Vertices(points, 0, 3, RENDER_LOCK_DISCARD);
    ASSERT_NE(memory, nullptr);
    std::memcpy(memory, positions, sizeof(positions));
    Renderer::Unlock_Vertices(points);

    // The points move 20 units away from the viewer, so that the last one is at a distance of 50.
    Matrix4x4 world(true);
    world[2][3] = -20.0f;
    Matrix4x4 projection(true);
    projection.Init_Perspective(1.0f, 1.0f, 1.0f, 100.0f);
    const auto draw = [&](float size, float min_pixels, float max_pixels)
    {
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        Renderer::Set_Transform(RenderTransform_Projection, projection);
        Renderer::Set_Transform(RenderTransform_World, world);
        Renderer::Set_Transform(RenderTransform_View, Matrix4x4(true));
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Texture(0, m_texture);
        Renderer::Set_Vertex_Buffer(points);
        Renderer::Draw_Point_Sprites(1, 2, size, min_pixels, max_pixels);
    };
    // The width of the square, seen in the row above the middle.
    const auto expect_width = [](int width)
    {
        for (int x = 0; x < SIZE; ++x)
        {
            const bool is_inside = x >= SIZE / 2 - width / 2 && x < SIZE / 2 + width / 2;
            EXPECT_EQ(Finish(x, SIZE / 2 - 1) != BLACK, is_inside) << "pixel " << x << " for width " << width;
        }
    };

    Renderer::Begin_Scene();
    draw(25.0f, 0.0f, 64.0f);
    expect_width(8);
    Expect_Color(Finish(4, 4), RED);
    Expect_Color(Finish(11, 4), GREEN);
    Expect_Color(Finish(4, 11), BLUE);
    Expect_Color(Finish(11, 11), WHITE);
    Expect_Color(Finish(4, 3), BLACK);
    Expect_Color(Finish(4, 12), BLACK);
    draw(25.0f, 0.0f, 4.0f);
    expect_width(4);
    draw(25.0f, 12.0f, 64.0f);
    expect_width(12);
    draw(12.5f, 0.0f, 64.0f);
    expect_width(4);

    // A sprite has no back.
    for (RenderCullMode mode : {RenderCullMode_Clockwise, RenderCullMode_CounterClockwise})
    {
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
        Renderer::Set_Cull_Mode(mode);
        Renderer::Draw_Point_Sprites(1, 2, 25.0f, 0.0f, 64.0f);
        expect_width(8);
    }
    ShaderClass::Invalidate();

    // The state that the sprites change is as before.
    Renderer::Set_Vertex_Buffer(m_vertices);
    Renderer::Set_Index_Buffer(m_indices, 0);
    Renderer::Set_Transform(RenderTransform_World, Matrix4x4(true));
    Renderer::Set_Texture(0, nullptr);
    m_shader.Set_Texturing(ShaderClass::TEXTURING_DISABLE);
    Renderer::Set_Shader(m_shader);
    Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
    Renderer::Draw_Triangles(0, 2, 0, 4);
    Expect_Color(Finish(), WHITE);
    Renderer::End_Scene(false);
    REF_PTR_RELEASE(points);
}
