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

// Draws to a texture that is larger than the picture.
class RenderTargetTest : public RendererTest
{
protected:
    static constexpr int TARGET_SIZE = 32;
    static constexpr std::uint32_t RED = 0xffff0000;
    static constexpr std::uint32_t GREEN = 0xff00ff00;
    static constexpr std::uint32_t BLUE = 0xff0000ff;

    void SetUp() override
    {
        RendererTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        m_target = Renderer::Create_Render_Target(TARGET_SIZE, TARGET_SIZE, WW3D_FORMAT_A8R8G8B8);
        ASSERT_NE(m_target, nullptr);
        m_target->Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_NONE);
        m_target->Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_NONE);

        // Fills the picture. The first row of the texture is at the top.
        m_screen = NEW_REF(DX8VertexBufferClass, (DX8_FVF_XYZUV1, 4));
        const Vector3 corners[4] = {Vector3(-1, -1, 0), Vector3(1, -1, 0), Vector3(-1, 1, 0), Vector3(1, 1, 0)};
        const Vector2 coordinates[4] = {Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0)};
        m_screen->Copy(corners, coordinates, 0, 4);
        m_material->Set_Lighting(false);
        Renderer::Begin_Scene();
        Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
    }

    void TearDown() override
    {
        if (Renderer::Is_Initialized())
        {
            Renderer::Set_Default_Render_Target();
            Renderer::End_Scene(false);
        }
        REF_PTR_RELEASE(m_screen);
        REF_PTR_RELEASE(m_target);
        RendererTest::TearDown();
    }

    static void Clear(std::uint32_t color, float alpha = 1.0f)
    {
        Renderer::Clear(true, true, Vector3((color >> 16 & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color & 255) / 255.0f), alpha);
    }

    static void Clear_Part(unsigned x, unsigned y, unsigned size, std::uint32_t color)
    {
        Renderer::Set_Viewport({x, y, size, size, 0.0f, 1.0f});
        Clear(color);
    }

    // The top left of the target becomes red, the top right green and the bottom left blue.
    void Draw_Corners()
    {
        const unsigned half = TARGET_SIZE / 2;
        Renderer::Set_Render_Target_With_Z(m_target);
        Clear(BLACK);
        Clear_Part(0, 0, half, RED);
        Clear_Part(half, 0, half, GREEN);
        Clear_Part(0, half, half, BLUE);
        Renderer::Set_Default_Render_Target();
    }

    void Draw_Screen(TextureClass * texture, float z = 0.5f)
    {
        Matrix4x4 world(true);
        world[2][3] = z;
        m_shader.Set_Texturing(ShaderClass::TEXTURING_ENABLE);
        Renderer::Set_Transform(RenderTransform_Projection, Matrix4x4(true));
        Renderer::Set_Transform(RenderTransform_World, world);
        Renderer::Set_Transform(RenderTransform_View, Matrix4x4(true));
        Renderer::Set_Shader(m_shader);
        Renderer::Set_Material(m_material);
        Renderer::Set_Texture(0, texture);
        Renderer::Set_Vertex_Buffer(m_screen);
        Renderer::Set_Index_Buffer(m_indices, 0);
        Renderer::Draw_Triangles(0, 2, 0, 4);
    }

    // Reads the target as the engine does. This keeps the alpha.
    std::uint32_t Read_Target(int x, int y)
    {
        SurfaceClass * surface = m_target->Get_Surface_Level();
        SurfaceClass * copy = NEW_REF(SurfaceClass, (TARGET_SIZE, TARGET_SIZE, m_target->Get_Texture_Format()));
        copy->Copy(0, 0, 0, 0, TARGET_SIZE, TARGET_SIZE, surface);
        int pitch = 0;
        const unsigned char * bytes = static_cast<const unsigned char *>(copy->Lock(&pitch));
        std::uint32_t color = 0;
        std::memcpy(&color, bytes + y * pitch + x * 4, sizeof(color));
        copy->Unlock();
        REF_PTR_RELEASE(copy);
        REF_PTR_RELEASE(surface);
        return color;
    }

    TextureClass * m_target = nullptr;
    DX8VertexBufferClass * m_screen = nullptr;
};

TEST_F(RenderTargetTest, ShowsTextureOnScreen)
{
    Draw_Corners();
    Draw_Screen(m_target);
    Expect_Color(Finish(3, 3), RED);
    Expect_Color(Finish(12, 3), GREEN);
    Expect_Color(Finish(3, 12), BLUE);
    Expect_Color(Finish(12, 12), BLACK);
}

TEST_F(RenderTargetTest, ReadsTextureBack)
{
    Draw_Corners();
    EXPECT_EQ(Read_Target(3, 3), RED);
    EXPECT_EQ(Read_Target(TARGET_SIZE - 4, 3), GREEN);
    EXPECT_EQ(Read_Target(3, TARGET_SIZE - 4), BLUE);
    EXPECT_EQ(Read_Target(TARGET_SIZE - 4, TARGET_SIZE - 4), BLACK);

    // The pixels in memory are not older than the drawing.
    Renderer::Set_Render_Target_With_Z(m_target);
    Clear(GREEN);
    EXPECT_EQ(Read_Target(3, 3), GREEN);
    Clear(BLUE);
    Renderer::Set_Default_Render_Target();
    EXPECT_EQ(Read_Target(3, 3), BLUE);
}

TEST_F(RenderTargetTest, KeepsScreen)
{
    TextureClass * red = Create_Plain_Texture(RED);
    TextureClass * green = Create_Plain_Texture(GREEN);
    Draw_Screen(red, 0.5f);
    Renderer::Set_Viewport({0, 0, SIZE / 2, SIZE, 0.0f, 1.0f});
    Renderer::Set_Render_Target_With_Z(m_target);
    int width = 0;
    int height = 0;
    int bits = 0;
    bool windowed = false;
    Renderer::Get_Render_Target_Resolution(width, height, bits, windowed);
    EXPECT_TRUE(Renderer::Is_Render_To_Texture());
    EXPECT_EQ(width, TARGET_SIZE);
    EXPECT_EQ(height, TARGET_SIZE);
    // The texture has its own depth buffer, which starts empty.
    Draw_Screen(green, 0.9f);
    Renderer::Set_Default_Render_Target();
    EXPECT_FALSE(Renderer::Is_Render_To_Texture());
    // This is behind what the screen shows. The viewport is the whole screen again.
    Draw_Screen(green, 0.7f);
    Expect_Color(Finish(3, 3), RED);
    Expect_Color(Finish(12, 3), RED);
    Draw_Screen(green, 0.3f);
    Expect_Color(Finish(12, 3), GREEN);
    EXPECT_EQ(Read_Target(3, 3), GREEN);
    REF_PTR_RELEASE(red);
    REF_PTR_RELEASE(green);
}

// The pixels that the engine writes into a target stay where nothing is drawn.
TEST_F(RenderTargetTest, DrawsOverWrittenPixels)
{
    Draw_Corners();
    Fill(m_target, [](std::uint32_t, std::uint32_t) { return GREEN; });
    Renderer::Set_Render_Target_With_Z(m_target);
    Clear_Part(0, 0, 8, RED);
    Renderer::Set_Default_Render_Target();
    EXPECT_EQ(Read_Target(3, 3), RED);
    EXPECT_EQ(Read_Target(20, 20), GREEN);
    Draw_Screen(m_target);
    Expect_Color(Finish(1, 1), RED);
    Expect_Color(Finish(12, 12), GREEN);
}

TEST_F(RenderTargetTest, KeepsAlphaOnlyIfFormatHasIt)
{
    Renderer::Set_Render_Target_With_Z(m_target);
    Clear(RED, 0.0f);
    Renderer::Set_Default_Render_Target();
    EXPECT_EQ(Read_Target(3, 3), RED & 0x00ffffff);

    REF_PTR_RELEASE(m_target);
    m_target = Renderer::Create_Render_Target(TARGET_SIZE, TARGET_SIZE, WW3D_FORMAT_X8R8G8B8);
    ASSERT_NE(m_target, nullptr);
    TextureClass * clear_green = Create_Plain_Texture(GREEN & 0x00ffffff);
    Renderer::Set_Render_Target_With_Z(m_target);
    Clear(RED, 0.0f);
    EXPECT_EQ(Read_Target(3, 3), RED);
    Draw_Screen(clear_green);
    Renderer::Set_Default_Render_Target();
    EXPECT_EQ(Read_Target(3, 3), GREEN);
    REF_PTR_RELEASE(clear_green);
}

// Direct3D does not define this, and a graphics card may fail.
TEST_F(RenderTargetTest, ReadsBlackFromItself)
{
    Renderer::Set_Render_Target_With_Z(m_target);
    Clear(RED);
    Draw_Screen(m_target);
    Renderer::Set_Default_Render_Target();
    EXPECT_EQ(Read_Target(3, 3), BLACK);
}

TEST_F(RenderTargetTest, SurvivesNewResolution)
{
    Draw_Corners();
    Renderer::Set_Render_Target_With_Z(m_target);
    ASSERT_TRUE(Renderer::Set_Device_Resolution(SIZE, SIZE, 32, 1, false));
    EXPECT_FALSE(Renderer::Is_Render_To_Texture());
    Draw_Screen(m_target);
    Expect_Color(Finish(3, 3), RED);
    EXPECT_EQ(Read_Target(TARGET_SIZE - 4, 3), GREEN);
}

TEST_F(RenderTargetTest, RefusesOtherFormats)
{
    EXPECT_EQ(Renderer::Create_Render_Target(TARGET_SIZE, TARGET_SIZE, WW3D_FORMAT_DXT1), nullptr);
}

TEST_F(RenderTargetTest, CopiesBackBuffer)
{
    TextureClass * copy = NEW_REF(TextureClass, (SIZE, SIZE, Renderer::Get_Back_Buffer_Format(), MIP_LEVELS_1, TextureClass::POOL_DEFAULT, true));
    copy->Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    copy->Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    Clear(RED);
    Clear_Part(0, 0, SIZE / 2, GREEN);
    Renderer::Set_Viewport({0, 0, SIZE, SIZE, 0.0f, 1.0f});
    ASSERT_TRUE(Renderer::Copy_Back_Buffer(copy));

    // What is drawn later is not in the copy.
    Clear(BLUE);
    Expect_Color(Finish(), BLUE);
    Draw_Screen(copy);
    Expect_Color(Finish(2, 2), GREEN);
    Expect_Color(Finish(12, 2), RED);
    Expect_Color(Finish(2, 12), RED);

    // The copy is of the screen even while another target is set, and drawing goes on there.
    Clear(BLUE);
    Renderer::Set_Render_Target_With_Z(m_target);
    Clear(GREEN);
    ASSERT_TRUE(Renderer::Copy_Back_Buffer(copy));
    Clear_Part(0, 0, TARGET_SIZE / 2, RED);
    Renderer::Set_Default_Render_Target();
    Expect_Color(Read_Target(2, 2), RED);
    Expect_Color(Read_Target(20, 20), GREEN);
    Clear(RED);
    Draw_Screen(copy);
    Expect_Color(Finish(), BLUE);

    // The engine can read it.
    SurfaceClass * surface = copy->Get_Surface_Level();
    int pitch = 0;
    std::uint32_t color = 0;
    std::memcpy(&color, surface->Lock(&pitch), sizeof(color));
    surface->Unlock();
    REF_PTR_RELEASE(surface);
    Expect_Color(color, BLUE);
    REF_PTR_RELEASE(copy);

    EXPECT_FALSE(Renderer::Copy_Back_Buffer(m_target)) << "It has another size";
    TextureClass * plain = NEW_REF(TextureClass, (SIZE, SIZE, WW3D_FORMAT_X8R8G8B8, MIP_LEVELS_1));
    EXPECT_FALSE(Renderer::Copy_Back_Buffer(plain)) << "It is no render target";
    REF_PTR_RELEASE(plain);
}

// Effects on the whole picture draw the scene to a texture first.
TEST_F(RenderTargetTest, ScreenTargetTakesPlaceOfScreen)
{
    TextureClass * picture = Renderer::Create_Screen_Render_Target();
    ASSERT_NE(picture, nullptr);
    EXPECT_EQ(picture->Get_Width(), SIZE);
    EXPECT_EQ(picture->Get_Height(), SIZE);

    Clear(GREEN);
    ASSERT_TRUE(Renderer::Set_Screen_Render_Target(picture));
    EXPECT_FALSE(Renderer::Is_Render_To_Texture());
    Clear(RED);
    // A shadow that is drawn during the scene.
    Draw_Corners();
    EXPECT_FALSE(Renderer::Is_Render_To_Texture());
    Clear_Part(0, 0, SIZE / 2, BLUE);
    ASSERT_TRUE(Renderer::Set_Screen_Render_Target(nullptr));
    Expect_Color(Finish(2, 2), GREEN);
    Expect_Color(Finish(12, 12), GREEN);

    picture->Get_Filter().Set_Min_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    picture->Get_Filter().Set_Mag_Filter(TextureFilterClass::FILTER_TYPE_NONE);
    Draw_Screen(picture);
    Expect_Color(Finish(2, 2), BLUE);
    Expect_Color(Finish(12, 2), RED);
    Expect_Color(Finish(12, 12), RED);

    // The picture is still there the next time.
    ASSERT_TRUE(Renderer::Set_Screen_Render_Target(picture));
    ASSERT_TRUE(Renderer::Set_Screen_Render_Target(nullptr));
    Clear(GREEN);
    Draw_Screen(picture);
    Expect_Color(Finish(2, 2), BLUE);
    REF_PTR_RELEASE(picture);
}

TEST_F(RenderTargetTest, ScreenTargetSharesDepth)
{
    TextureClass * picture = Renderer::Create_Screen_Render_Target();
    ASSERT_NE(picture, nullptr);
    Draw_Corners();
    ASSERT_TRUE(Renderer::Set_Screen_Render_Target(picture));
    Clear(BLACK);
    Draw_Screen(m_target, 0.3f);
    ASSERT_TRUE(Renderer::Set_Screen_Render_Target(nullptr));
    Draw_Screen(m_target, 0.5f); // Behind
    Expect_Color(Finish(2, 2), BLACK);
    Draw_Screen(m_target, 0.1f);
    Expect_Color(Finish(2, 2), RED);
    REF_PTR_RELEASE(picture);
}
