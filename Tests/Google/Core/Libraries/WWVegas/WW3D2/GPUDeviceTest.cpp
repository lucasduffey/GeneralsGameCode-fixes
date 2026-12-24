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

#include "WW3D2/Backend/GPUDevice.h"
#include "WW3D2/Backend/ImageConversion.h"
#include "WW3D2/RenderResources.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <ostream>
#include <vector>

using namespace FixedFunction;

namespace
{

const unsigned WIDTH = 16;
const unsigned HEIGHT = 8;

const std::uint32_t BLACK = 0xff000000;
const std::uint32_t WHITE = 0xffffffff;
const std::uint32_t RED = 0xffff0000;
const std::uint32_t GREEN = 0xff00ff00;
const std::uint32_t BLUE = 0xff0000ff;

// The same order in memory as the vertices with one set of texture coordinates of the engine.
struct Vertex
{
    float x, y, z;
    std::uint32_t diffuse; // ARGB
    float u, v;
};

} // namespace

// Draws into a picture without a window and reads the pixels back.
class GPUDeviceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // The dummy driver of SDL has no graphics. Metal comes with Cocoa.
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "cocoa,offscreen", SDL_HINT_OVERRIDE);
        const bool has_video = SDL_InitSubSystem(SDL_INIT_VIDEO);
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        if (has_video)
        {
            m_device = GPUDevice::Create(nullptr);
        }
        if (m_device == nullptr)
        {
            // Set this where a graphics driver must be present, so that these tests cannot be left out unnoticed.
            ASSERT_EQ(std::getenv("GENERALS_TEST_REQUIRES_GPU"), nullptr) << SDL_GetError();
            GTEST_SKIP() << "There is no graphics driver: " << SDL_GetError();
        }
        ASSERT_TRUE(m_device->Set_Size(WIDTH, HEIGHT));
        Clear(BLACK);
    }

    void TearDown() override
    {
        m_device.reset();
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    void Clear(std::uint32_t color, float depth = 1.0f)
    {
        const float rgba[4] = {(color >> 16 & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color & 255) / 255.0f, (color >> 24) / 255.0f};
        m_device->Clear(true, true, rgba, depth);
    }

    // Draws with the diffuse color of the vertices. As in the 2D code of the engine, the projection moves everything by
    // half a pixel to the left and up, which puts the corners of a rectangle between the pixels.
    static GPUDraw Make_Draw()
    {
        GPUDraw draw = {};
        draw.pipeline.layout.size = sizeof(Vertex);
        draw.pipeline.layout.position = offsetof(Vertex, x);
        draw.pipeline.layout.diffuse = offsetof(Vertex, diffuse);
        draw.pipeline.layout.texcoord[0] = offsetof(Vertex, u);
        draw.vertex_state.world_view_projection[0][0] = 2.0f / WIDTH;
        draw.vertex_state.world_view_projection[0][3] = -1.0f - 1.0f / WIDTH;
        draw.vertex_state.world_view_projection[1][1] = -2.0f / HEIGHT;
        draw.vertex_state.world_view_projection[1][3] = 1.0f + 1.0f / HEIGHT;
        draw.vertex_state.world_view_projection[2][2] = 1.0f;
        draw.vertex_state.world_view_projection[3][3] = 1.0f;
        return draw;
    }

    static GPUDraw Make_Textured_Draw(const std::shared_ptr<GPUTexture> & texture)
    {
        GPUDraw draw = Make_Draw();
        draw.textures[0] = texture;
        draw.pixel_state.color_stage[0].operation = StageOperation_SelectArg1;
        draw.pixel_state.alpha_stage[0].operation = StageOperation_SelectArg1;
        return draw;
    }

    // Covers the pixels from left and top up to right and bottom, which are not included.
    void Draw_Rectangle(GPUDraw draw, float left, float top, float right, float bottom, std::uint32_t color, float z = 0.5f)
    {
        const Vertex vertices[] = {
            {left, top, z, color, 0.0f, 0.0f},
            {left, bottom, z, color, 0.0f, 1.0f},
            {right, top, z, color, 1.0f, 0.0f},
            {right, bottom, z, color, 1.0f, 1.0f},
        };
        const unsigned short indices[] = {0, 1, 2, 2, 1, 3}; // Counterclockwise
        draw.vertices = vertices;
        draw.vertex_count = 4;
        draw.indices = indices;
        draw.index_count = 6;
        m_device->Draw(draw);
    }

    void Draw_Picture(const GPUDraw & draw, std::uint32_t color, float z = 0.5f) { Draw_Rectangle(draw, 0, 0, WIDTH, HEIGHT, color, z); }

    std::shared_ptr<GPUTexture> Create_Texture(unsigned width, unsigned height, const std::vector<std::uint32_t> & pixels)
    {
        return m_device->Create_Texture(GPUTextureFormat_BGRA8, {{pixels.data(), pixels.size() * 4, width, height}});
    }

    // Draws the frame and returns the picture as ARGB.
    std::vector<std::uint32_t> Finish()
    {
        std::vector<unsigned char> bytes;
        EXPECT_TRUE(m_device->End_Frame());
        EXPECT_TRUE(m_device->Read_Pixels(bytes));
        std::vector<std::uint32_t> pixels(WIDTH * HEIGHT);
        EXPECT_EQ(bytes.size(), pixels.size() * 4);
        for (std::size_t i = 0; i < pixels.size() && i * 4 + 3 < bytes.size(); ++i)
        {
            pixels[i] = bytes[i * 4] | bytes[i * 4 + 1] << 8 | bytes[i * 4 + 2] << 16 | std::uint32_t(bytes[i * 4 + 3]) << 24;
        }
        return pixels;
    }

    static std::uint32_t At(const std::vector<std::uint32_t> & pixels, unsigned x, unsigned y) { return pixels[y * WIDTH + x]; }

    // Every pixel in the rectangle has one color, and every other pixel has another.
    static void Expect_Rectangle(const std::vector<std::uint32_t> & pixels, unsigned left, unsigned top, unsigned right, unsigned bottom, std::uint32_t inside, std::uint32_t outside)
    {
        for (unsigned y = 0; y < HEIGHT; ++y)
        {
            for (unsigned x = 0; x < WIDTH; ++x)
            {
                const bool is_inside = x >= left && x < right && y >= top && y < bottom;
                EXPECT_EQ(At(pixels, x, y), is_inside ? inside : outside) << std::hex << "at " << x << ", " << y << ": " << At(pixels, x, y);
            }
        }
    }

    static void Expect_Color(std::uint32_t actual, std::uint32_t expected, int tolerance = 1)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            EXPECT_NEAR(int(actual >> shift & 255), int(expected >> shift & 255), tolerance) << std::hex << actual << " instead of " << expected;
        }
    }

    // Combines a texture, the diffuse color and the constant color in the first stage.
    std::uint32_t Combine(StageOperation operation, std::uint32_t texel, std::uint32_t diffuse, std::uint32_t constant = 0)
    {
        Clear(BLACK);
        GPUDraw draw = Make_Textured_Draw(Create_Texture(1, 1, {texel}));
        for (Stage * stage : {&draw.pixel_state.color_stage[0], &draw.pixel_state.alpha_stage[0]})
        {
            *stage = {operation, StageArgument_Texture, StageArgument_Diffuse, StageArgument_Constant};
        }
        const float rgba[4] = {(constant >> 16 & 255) / 255.0f, (constant >> 8 & 255) / 255.0f, (constant & 255) / 255.0f, (constant >> 24) / 255.0f};
        std::copy(rgba, rgba + 4, draw.pixel_state.constant_color);
        Draw_Picture(draw, diffuse);
        return At(Finish(), 3, 3);
    }

    std::unique_ptr<GPUDevice> m_device;
};

TEST_F(GPUDeviceTest, NewPictureIsEmpty)
{
    ASSERT_TRUE(m_device->Set_Size(WIDTH, HEIGHT));
    Expect_Rectangle(Finish(), 0, 0, 0, 0, 0, 0);
}

TEST_F(GPUDeviceTest, ClearsPicture)
{
    Clear(0x80ff4020);
    Expect_Rectangle(Finish(), 0, 0, 0, 0, 0, 0x80ff4020);
}

TEST_F(GPUDeviceTest, ClearsOnlyViewport)
{
    m_device->Set_Viewport({3, 2, 5, 4, 0.0f, 1.0f});
    Clear(GREEN);
    Expect_Rectangle(Finish(), 3, 2, 8, 6, GREEN, BLACK);
}

TEST_F(GPUDeviceTest, PictureStaysUntilCleared)
{
    Draw_Rectangle(Make_Draw(), 1, 1, 4, 3, RED);
    Finish();
    Expect_Rectangle(Finish(), 1, 1, 4, 3, RED, BLACK);
}

TEST_F(GPUDeviceTest, DrawsExactPixels)
{
    Draw_Rectangle(Make_Draw(), 2, 1, 9, 5, RED);
    Expect_Rectangle(Finish(), 2, 1, 9, 5, RED, BLACK);
}

TEST_F(GPUDeviceTest, DrawsPositionsInPixels)
{
    GPUDraw draw = Make_Draw();
    const float vertices[][5] = {{1.5f, 0.5f, 0, 1}, {1.5f, 3.5f, 0, 1}, {6.5f, 0.5f, 0, 1}, {6.5f, 3.5f, 0, 1}};
    draw.pipeline.layout = VertexLayout();
    draw.pipeline.layout.size = sizeof(vertices[0]);
    draw.pipeline.layout.position_has_w = 1;
    draw.pipeline.is_strip = 1;
    draw.vertex_state.position_in_pixels = 1.0f;
    draw.vertices = vertices;
    draw.vertex_count = 4;
    m_device->Draw(draw);
    // The center of a pixel is at whole numbers. A missing diffuse color is white.
    Expect_Rectangle(Finish(), 2, 1, 7, 4, WHITE, BLACK);
}

TEST_F(GPUDeviceTest, KeepsDrawingInViewport)
{
    m_device->Set_Viewport({4, 2, 8, 4, 0.0f, 1.0f});
    Draw_Rectangle(Make_Draw(), -100, -100, 100, 100, RED);
    Expect_Rectangle(Finish(), 4, 2, 12, 6, RED, BLACK);
}

TEST_F(GPUDeviceTest, CullsByWinding)
{
    GPUDraw draw = Make_Draw();
    draw.pipeline.cull_mode = CullMode_Clockwise;
    Draw_Rectangle(draw, 0, 0, 4, 4, RED);
    draw.pipeline.cull_mode = CullMode_CounterClockwise;
    Draw_Rectangle(draw, 8, 0, 12, 4, RED);
    Expect_Rectangle(Finish(), 0, 0, 4, 4, RED, BLACK);
}

TEST_F(GPUDeviceTest, NearerPixelsWin)
{
    Draw_Rectangle(Make_Draw(), 0, 0, 8, 8, RED, 0.3f);
    Draw_Rectangle(Make_Draw(), 0, 0, 16, 8, BLUE, 0.6f);
    Expect_Rectangle(Finish(), 0, 0, 8, 8, RED, BLUE);
}

TEST_F(GPUDeviceTest, DrawsOverWithoutDepthTest)
{
    GPUDraw draw = Make_Draw();
    Draw_Picture(draw, RED, 0.3f);
    draw.pipeline.depth_compare = RenderCompare_Always;
    Draw_Picture(draw, BLUE, 0.6f);
    Expect_Rectangle(Finish(), 0, 0, 0, 0, 0, BLUE);
}

TEST_F(GPUDeviceTest, BlendsWithAlpha)
{
    Clear(BLUE);
    GPUDraw draw = Make_Draw();
    draw.pipeline.blend_enable = 1;
    draw.pipeline.blend_source = RenderBlend_SrcAlpha;
    draw.pipeline.blend_destination = RenderBlend_InvSrcAlpha;
    Draw_Picture(draw, 0x40ff0000);
    Expect_Color(At(Finish(), 5, 5) | 0xff000000, 0xff4000bf);
}

TEST_F(GPUDeviceTest, BlendsAdditively)
{
    Clear(0xff102030);
    GPUDraw draw = Make_Draw();
    draw.pipeline.blend_enable = 1;
    draw.pipeline.blend_source = RenderBlend_One;
    draw.pipeline.blend_destination = RenderBlend_One;
    Draw_Picture(draw, 0x000102f0);
    Expect_Color(At(Finish(), 5, 5), 0xff1122ff);
}

TEST_F(GPUDeviceTest, WritesOnlyMaskedChannels)
{
    GPUDraw draw = Make_Draw();
    draw.pipeline.color_write_mask = RenderColorWrite_Green;
    Draw_Picture(draw, 0x00ffffff);
    Expect_Rectangle(Finish(), 0, 0, 0, 0, 0, GREEN);
}

TEST_F(GPUDeviceTest, AlphaTestDropsPixels)
{
    GPUDraw draw = Make_Textured_Draw(Create_Texture(2, 1, {0x5fff0000, 0x60ff0000}));
    draw.pixel_state.alpha_compare = RenderCompare_GreaterEqual;
    draw.pixel_state.alpha_reference = 0x60;
    Draw_Picture(draw, WHITE);
    Expect_Rectangle(Finish(), 8, 0, 16, 8, 0x60ff0000, BLACK);
}

TEST_F(GPUDeviceTest, TextureMatchesPixels)
{
    std::vector<std::uint32_t> texels(WIDTH * HEIGHT);
    for (std::uint32_t i = 0; i < texels.size(); ++i)
    {
        texels[i] = 0xff000000 | i * 0x010203;
    }
    GPUDraw draw = Make_Textured_Draw(Create_Texture(WIDTH, HEIGHT, texels));
    Draw_Picture(draw, WHITE);
    EXPECT_EQ(Finish(), texels);

    Clear(BLACK);
    draw.samplers[0].min_filter = draw.samplers[0].mag_filter = RenderTextureFilter_Linear;
    Draw_Picture(draw, WHITE);
    const std::vector<std::uint32_t> pixels = Finish();
    for (std::size_t i = 0; i < pixels.size(); ++i)
    {
        Expect_Color(pixels[i], texels[i]);
    }
}

TEST_F(GPUDeviceTest, ReadsCompressedTextures)
{
    if (!m_device->Supports_Format(GPUTextureFormat_BC1))
    {
        GTEST_SKIP() << "The graphics card has no compressed textures";
    }
    // A block in which every pixel has the first color, which is red in 5:6:5 bits.
    const unsigned char block[8] = {0x00, 0xf8, 0x00, 0x00, 0, 0, 0, 0};
    Draw_Picture(Make_Textured_Draw(m_device->Create_Texture(GPUTextureFormat_BC1, {{block, sizeof(block), 4, 4}})), WHITE);
    Expect_Rectangle(Finish(), 0, 0, 0, 0, 0, RED);
}

TEST_F(GPUDeviceTest, StageWithoutTextureReadsBlack)
{
    Clear(WHITE);
    Draw_Picture(Make_Textured_Draw(nullptr), WHITE);
    Expect_Rectangle(Finish(), 0, 0, 0, 0, 0, BLACK);
}

TEST_F(GPUDeviceTest, RepeatsOrClampsTexture)
{
    GPUDraw draw = Make_Textured_Draw(Create_Texture(2, 1, {RED, GREEN}));
    draw.vertex_state.texture_coordinate[0].transform_count = 2;
    draw.vertex_state.texture_transform[0][0][0] = 2.0f;
    draw.vertex_state.texture_transform[0][1][1] = 1.0f;
    Draw_Picture(draw, WHITE);
    std::vector<std::uint32_t> pixels = Finish();
    EXPECT_EQ(At(pixels, 2, 2), RED);
    EXPECT_EQ(At(pixels, 6, 2), GREEN);
    EXPECT_EQ(At(pixels, 10, 2), RED);
    EXPECT_EQ(At(pixels, 14, 2), GREEN);

    Clear(BLACK);
    draw.samplers[0].u_address = RenderTextureAddress_Clamp;
    Draw_Picture(draw, WHITE);
    pixels = Finish();
    EXPECT_EQ(At(pixels, 10, 2), GREEN);
    EXPECT_EQ(At(pixels, 14, 2), GREEN);
}

// No part of the vertex is missing, which some drivers treat differently.
TEST_F(GPUDeviceTest, UsesSecondTextureCoordinates)
{
    struct FullVertex
    {
        Vertex first;
        float u2, v2;
    };
    // The first coordinates only reach the red half of the texture, and the second ones only the green half.
    const FullVertex vertices[] = {
        {{0, 0, 0.5f, WHITE, 0.0f, 0.0f}, 1.0f, 0.0f},
        {{0, HEIGHT, 0.5f, WHITE, 0.0f, 1.0f}, 1.0f, 1.0f},
        {{WIDTH, 0, 0.5f, WHITE, 0.0f, 0.0f}, 1.0f, 0.0f},
        {{WIDTH, HEIGHT, 0.5f, WHITE, 0.0f, 1.0f}, 1.0f, 1.0f},
    };
    GPUDraw draw = Make_Textured_Draw(Create_Texture(2, 1, {RED, GREEN}));
    draw.samplers[0].u_address = RenderTextureAddress_Clamp;
    draw.pipeline.layout.size = sizeof(FullVertex);
    draw.pipeline.layout.texcoord[1] = offsetof(FullVertex, u2);
    draw.pipeline.is_strip = 1;
    draw.vertices = vertices;
    draw.vertex_count = 4;
    m_device->Draw(draw);
    Expect_Rectangle(Finish(), 0, 0, WIDTH, HEIGHT, RED, BLACK);

    Clear(BLACK);
    draw.vertex_state.texture_coordinate[0].set = 1;
    m_device->Draw(draw);
    Expect_Rectangle(Finish(), 0, 0, WIDTH, HEIGHT, GREEN, BLACK);
}

TEST_F(GPUDeviceTest, StageOperations)
{
    const std::uint32_t a = 0x80c04020;
    const std::uint32_t b = 0x40602080;
    Expect_Color(Combine(StageOperation_Disable, a, b), b);
    Expect_Color(Combine(StageOperation_SelectArg1, a, b), a);
    Expect_Color(Combine(StageOperation_SelectArg2, a, b), b);
    Expect_Color(Combine(StageOperation_Modulate, a, b), 0x20480810);
    Expect_Color(Combine(StageOperation_Modulate2X, a, b), 0x40911020);
    Expect_Color(Combine(StageOperation_Add, a, b), 0xc0ff60a0);
    Expect_Color(Combine(StageOperation_AddSigned, a, b), 0x40a00020);
    Expect_Color(Combine(StageOperation_AddSigned2X, a, b), 0x81ff0041);
    Expect_Color(Combine(StageOperation_AddSmooth, a, b), 0xa0d85890);
    Expect_Color(Combine(StageOperation_Subtract, a, b), 0x40602000);
    Expect_Color(Combine(StageOperation_BlendTextureAlpha, a, b), 0x60903050);
    Expect_Color(Combine(StageOperation_BlendCurrentAlpha, a, b), 0x50782868);
    Expect_Color(Combine(StageOperation_MultiplyAdd, a, b, 0x01020304), 0x214a0b14);
    // 4 * ((r1 - 0.5) * (r2 - 0.5) + ...), where half of 255 is 127.5.
    Expect_Color(Combine(StageOperation_DotProduct3, 0xffff8080, 0xffc08080), 0x81818181, 2);
}

TEST_F(GPUDeviceTest, StagesFollowEachOther)
{
    GPUDraw draw = Make_Textured_Draw(Create_Texture(1, 1, {0xff804020}));
    draw.textures[1] = Create_Texture(1, 1, {0xff010203});
    draw.pixel_state.color_stage[1] = {StageOperation_Add, StageArgument_Texture, StageArgument_Current, StageArgument_Current};
    draw.pixel_state.alpha_stage[1] = {StageOperation_SelectArg2, StageArgument_Texture, StageArgument_Current, StageArgument_Current};
    Draw_Picture(draw, WHITE);
    Expect_Color(At(Finish(), 5, 5), 0xff814223);
}

// Every format of the engine arrives with the right colors.
TEST_F(GPUDeviceTest, ConvertsTextureFormats)
{
    const struct
    {
        WW3DFormat format;
        std::uint32_t texel;
        std::uint32_t expected;
    } cases[] = {
        {WW3D_FORMAT_R8G8B8, 0x123456, 0xff123456},
        {WW3D_FORMAT_A8R8G8B8, 0x78123456, 0x78123456},
        {WW3D_FORMAT_X8R8G8B8, 0x00123456, 0xff123456},
        {WW3D_FORMAT_R5G6B5, 0xfc10, 0xffff8284},
        {WW3D_FORMAT_X1R5G5B5, 0x7c10, 0xffff0084},
        {WW3D_FORMAT_A1R5G5B5, 0x03e0, 0x0000ff00},
        {WW3D_FORMAT_A1R5G5B5, 0xfc00, 0xffff0000},
        {WW3D_FORMAT_A4R4G4B4, 0x8f41, 0x88ff4411},
        {WW3D_FORMAT_X4R4G4B4, 0x0f41, 0xffff4411},
        {WW3D_FORMAT_A8, 0x42, 0x42000000},
        {WW3D_FORMAT_L8, 0x42, 0xff424242},
        {WW3D_FORMAT_A8L8, 0x4221, 0x42212121},
        {WW3D_FORMAT_A4L4, 0x8f, 0x88ffffff},
    };
    for (const auto & test : cases)
    {
        IDirect3DBaseTexture8 * texture = RenderResources::Create_Texture(1, 1, test.format, MIP_LEVELS_1);
        RenderLockedImage image;
        RenderResources::Lock_Texture(texture, 0, image);
        std::memcpy(image.bits, &test.texel, Get_Bytes_Per_Pixel(test.format));
        RenderResources::Unlock_Texture(texture, 0);

        EXPECT_TRUE(ImageConversion::Is_Supported(*m_device, test.format));
        Clear(BLACK);
        Draw_Picture(Make_Textured_Draw(ImageConversion::Create_GPU_Texture(*m_device, *texture)), WHITE);
        Expect_Color(At(Finish(), 3, 3), test.expected);
        RenderResources::Release_Texture(texture);
    }
}

// A program may keep a texture longer than the device.
TEST_F(GPUDeviceTest, TextureOutlivesDevice)
{
    const std::shared_ptr<GPUTexture> texture = Create_Texture(1, 1, {RED});
    m_device.reset();
    EXPECT_NE(texture, nullptr);
}
