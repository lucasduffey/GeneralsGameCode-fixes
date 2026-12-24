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

#include "WW3D2/Backend/FixedFunctionLight.h"
#include "WW3D2/Backend/GPUDevice.h"
#include "WW3D2/Backend/ImageConversion.h"
#include "WW3D2/RenderResources.h"
#include "WW3D2/renderstate.h"

#include <SDL3/SDL.h>

#include <cmath>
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

struct LitVertex
{
    float x, y, z;
    float nx, ny, nz;
    std::uint32_t diffuse;
    std::uint32_t specular;
};

// A white light that is on, but does nothing yet.
RenderLightState Make_Test_Light(RenderLightType type)
{
    RenderLightState light = {};
    light.type = type;
    light.direction[2] = 1.0f;
    light.range = 1000.0f;
    light.attenuation[0] = 1.0f;
    return light;
}

void Set_Color(float (&color)[4], float red, float green, float blue, float alpha = 1.0f)
{
    color[0] = red;
    color[1] = green;
    color[2] = blue;
    color[3] = alpha;
}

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

    void Clear(std::uint32_t color, float depth = 1.0f, unsigned stencil = 0)
    {
        const float rgba[4] = {(color >> 16 & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color & 255) / 255.0f, (color >> 24) / 255.0f};
        m_device->Clear(true, true, rgba, depth, stencil);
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
        return To_Pixels(bytes, WIDTH * HEIGHT);
    }

    // What a window of this size shows of the last finished picture.
    std::vector<std::uint32_t> Read_Presented(unsigned width, unsigned height)
    {
        std::vector<unsigned char> bytes;
        EXPECT_TRUE(m_device->Read_Presented_Pixels(width, height, bytes));
        return To_Pixels(bytes, width * height);
    }

    static std::vector<std::uint32_t> To_Pixels(const std::vector<unsigned char> & bytes, std::size_t count)
    {
        std::vector<std::uint32_t> pixels(count);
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

    // Like Make_Draw, for a surface at 0, 0, 10 in view space that faces the camera. The material only has a black
    // color and full opacity.
    static GPUDraw Make_Lit_Draw()
    {
        GPUDraw draw = Make_Draw();
        draw.pipeline.layout = VertexLayout();
        draw.pipeline.layout.size = sizeof(LitVertex);
        draw.pipeline.layout.position = offsetof(LitVertex, x);
        draw.pipeline.layout.normal = offsetof(LitVertex, nx);
        draw.pipeline.layout.diffuse = offsetof(LitVertex, diffuse);
        draw.pipeline.layout.specular = offsetof(LitVertex, specular);
        // The whole picture shows the same point, because all corners have nearly the same position in view space.
        Matrix4x4 world_view(true);
        world_view[0][0] = world_view[1][1] = 1.0e-6f;
        world_view[2][3] = 9.5f;
        Set_World_View(draw.vertex_state, world_view);
        for (int row = 0; row < 3; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                draw.vertex_state.normal_transform[row][column] = row == column ? 1.0f : 0.0f;
            }
        }
        draw.vertex_state.lighting_enable = 1;
        draw.vertex_state.material.color.diffuse[3] = 1.0f;
        draw.vertex_state.material.color.power = 1.0f;
        return draw;
    }

    static void Set_Light(GPUDraw & draw, unsigned index, const RenderLightState & light)
    {
        draw.vertex_state.light[index] = Make_Light(light, Matrix4x4(true));
    }

    // Returns the color of a surface with this normal.
    std::uint32_t Draw_Lit(GPUDraw draw, const Vector3 & normal = Vector3(0.0f, 0.0f, -1.0f), std::uint32_t diffuse = WHITE, std::uint32_t specular = 0)
    {
        Clear(BLACK);
        std::vector<LitVertex> vertices;
        for (const auto & corner : {Vector2(0, 0), Vector2(0, HEIGHT), Vector2(WIDTH, 0), Vector2(WIDTH, HEIGHT)})
        {
            vertices.push_back({corner.X, corner.Y, 0.5f, normal.X, normal.Y, normal.Z, diffuse, specular});
        }
        draw.pipeline.is_strip = 1;
        draw.vertices = vertices.data();
        draw.vertex_count = unsigned(vertices.size());
        m_device->Draw(draw);
        return At(Finish(), 8, 4);
    }

    // A draw call that changes only the stencil buffer.
    static GPUDraw Make_Stencil_Draw(RenderStencilOp op, unsigned reference = 0)
    {
        GPUDraw draw = Make_Draw();
        draw.pipeline.color_write_mask = RenderColorWrite_None;
        draw.pipeline.depth_write = 0;
        draw.pipeline.stencil_enable = 1;
        draw.pipeline.stencil_pass = op;
        draw.stencil_reference = reference;
        return draw;
    }

    // Colors the pixels that have this value in the stencil buffer.
    void Show_Stencil(unsigned value, std::uint32_t color)
    {
        GPUDraw draw = Make_Draw();
        draw.pipeline.depth_test = 0;
        draw.pipeline.stencil_enable = 1;
        draw.pipeline.stencil_compare = RenderCompare_Equal;
        draw.stencil_reference = value;
        Draw_Picture(draw, color);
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

// The texture shows its own coordinates: 0 to 1 is 0 to 255 in red for u and in green for v.
TEST_F(GPUDeviceTest, GeneratesTextureCoordinates)
{
    std::vector<std::uint32_t> texels(256 * 256);
    for (std::uint32_t i = 0; i < texels.size(); ++i)
    {
        texels[i] = 0xff000000 | (i & 255) << 16 | (i & 0xff00);
    }
    GPUDraw draw = Make_Lit_Draw(); // At 0, 0, 10 in view space.
    draw.vertex_state.lighting_enable = 0;
    draw.textures[0] = Create_Texture(256, 256, texels);
    draw.pixel_state.color_stage[0].operation = StageOperation_SelectArg1;
    draw.vertex_state.world_view[0][3] = 6.0f;
    draw.vertex_state.world_view[1][3] = -3.0f;
    draw.vertex_state.world_view[2][3] = 5.5f; // 6, -3, 6 with the 0.5 from the vertices.
    draw.vertex_state.normal_transform[0][0] = 0.5f;

    // No transform. The coordinates of the vertices are missing, which makes them 0.
    const Vector3 normal(0.5f, 0.75f, 0.0f);
    Expect_Color(Draw_Lit(draw, normal), 0xff000000);
    TextureCoordinate & coordinate = draw.vertex_state.texture_coordinate[0];
    coordinate.source = RenderTexcoordSource_CameraSpaceNormal;
    Expect_Color(Draw_Lit(draw, normal), 0xff40c000);

    // The fourth column holds the offset, unlike with coordinates from the vertices.
    const auto set_transform = [&draw](float scale, float offset)
    {
        for (int row = 0; row < 2; ++row)
        {
            draw.vertex_state.texture_transform[0][row][row] = scale;
            draw.vertex_state.texture_transform[0][row][3] = offset;
        }
    };
    coordinate.transform_count = 2;
    set_transform(0.5f, 0.25f);
    Expect_Color(Draw_Lit(draw, normal), 0xff60a000);

    coordinate.source = RenderTexcoordSource_CameraSpacePosition;
    set_transform(0.0625f, 0.5f);
    Expect_Color(Draw_Lit(draw, normal), 0xffe05000);

    // Divided by the third one, which is 6 * 2 here.
    draw.vertex_state.texture_transform[0][2][2] = 2.0f;
    set_transform(1.0f, 4.5f);
    coordinate.transform_count = 3;
    coordinate.projected = 1;
    Expect_Color(Draw_Lit(draw, normal), 0xffe02000);

    // The view direction 2/3, -1/3, 2/3 comes back from a surface that faces the camera with its z reversed, and from
    // one that faces to the left with its x reversed.
    coordinate = TextureCoordinate();
    coordinate.source = RenderTexcoordSource_CameraSpaceReflection;
    coordinate.transform_count = 2;
    set_transform(0.5f, 0.5f);
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, -1.0f)), 0xffd55500);
    Expect_Color(Draw_Lit(draw, Vector3(-2.0f, 0.0f, 0.0f)), 0xff2a5500);
    draw.vertex_state.normalize_normals = 1;
    Expect_Color(Draw_Lit(draw, Vector3(-7.0f, 0.0f, 0.0f)), 0xff2a5500);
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

TEST_F(GPUDeviceTest, StencilLimitsDrawing)
{
    Draw_Rectangle(Make_Stencil_Draw(RenderStencilOp_Replace, 5), 2, 1, 9, 5, WHITE);
    Show_Stencil(5, RED);
    Show_Stencil(4, GREEN); // There is no such pixel.
    Expect_Rectangle(Finish(), 2, 1, 9, 5, RED, BLACK);
}

TEST_F(GPUDeviceTest, StencilOperations)
{
    const struct
    {
        RenderStencilOp op;
        unsigned before;
        unsigned after;
    } cases[] = {
        {RenderStencilOp_Keep, 7, 7},
        {RenderStencilOp_Zero, 7, 0},
        {RenderStencilOp_Replace, 7, 0x42},
        {RenderStencilOp_IncrementSaturate, 7, 8},
        {RenderStencilOp_IncrementSaturate, 255, 255},
        {RenderStencilOp_DecrementSaturate, 7, 6},
        {RenderStencilOp_DecrementSaturate, 0, 0},
        {RenderStencilOp_Invert, 7, 0xf8},
        {RenderStencilOp_Increment, 7, 8},
        {RenderStencilOp_Increment, 255, 0},
        {RenderStencilOp_Decrement, 7, 6},
        {RenderStencilOp_Decrement, 0, 255},
    };
    for (const auto & test : cases)
    {
        Clear(BLACK, 1.0f, test.before);
        Draw_Picture(Make_Stencil_Draw(test.op, 0x42), WHITE);
        Show_Stencil(test.after, GREEN);
        EXPECT_EQ(At(Finish(), 5, 5), GREEN) << "Operation " << test.op << " on " << test.before;
    }
}

// The picture has three parts: the stencil test fails, only the depth test fails, and both pass.
TEST_F(GPUDeviceTest, StencilKnowsWhyPixelsFail)
{
    Clear(BLACK, 1.0f, 1);
    Draw_Rectangle(Make_Stencil_Draw(RenderStencilOp_Replace, 9), 0, 0, 4, 8, WHITE);
    Draw_Rectangle(Make_Draw(), 4, 0, 8, 8, BLACK, 0.2f);

    GPUDraw draw = Make_Stencil_Draw(RenderStencilOp_Replace, 1);
    draw.pipeline.stencil_compare = RenderCompare_Equal;
    draw.pipeline.stencil_fail = RenderStencilOp_Zero;
    draw.pipeline.stencil_depth_fail = RenderStencilOp_Invert;
    draw.pipeline.stencil_pass = RenderStencilOp_Increment;
    Draw_Picture(draw, WHITE);
    Show_Stencil(0, RED);
    Show_Stencil(0xfe, GREEN);
    Show_Stencil(2, BLUE);
    const std::vector<std::uint32_t> pixels = Finish();
    EXPECT_EQ(At(pixels, 2, 4), RED);
    EXPECT_EQ(At(pixels, 6, 4), GREEN);
    EXPECT_EQ(At(pixels, 12, 4), BLUE);
}

TEST_F(GPUDeviceTest, StencilMasksSelectBits)
{
    Clear(BLACK, 1.0f, 0x3a);
    GPUDraw draw = Make_Stencil_Draw(RenderStencilOp_Replace, 0xff);
    draw.pipeline.stencil_write_mask = 0x81;
    Draw_Picture(draw, WHITE);
    Show_Stencil(0xbb, RED);
    EXPECT_EQ(At(Finish(), 5, 5), RED);

    // The mask applies to the reference as well. The reference is on the left side of the comparison.
    draw = Make_Draw();
    draw.pipeline.stencil_enable = 1;
    draw.pipeline.stencil_read_mask = 0x38;
    draw.pipeline.stencil_compare = RenderCompare_Less;
    draw.stencil_reference = 0x80;
    Draw_Picture(draw, GREEN);
    EXPECT_EQ(At(Finish(), 5, 5), GREEN);
    draw.stencil_reference = 0x38;
    Draw_Picture(draw, BLUE);
    EXPECT_EQ(At(Finish(), 5, 5), GREEN);
}

TEST_F(GPUDeviceTest, ClearsStencilWithDepth)
{
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    Clear(BLACK, 1.0f, 3);
    m_device->Clear(true, false, black, 1.0f, 9); // Only the color.
    m_device->Set_Viewport({3, 2, 5, 4, 0.0f, 1.0f});
    m_device->Clear(false, true, black, 1.0f, 7);
    m_device->Set_Viewport({0, 0, WIDTH, HEIGHT, 0.0f, 1.0f});
    Show_Stencil(7, RED);
    Show_Stencil(3, GREEN);
    Expect_Rectangle(Finish(), 3, 2, 8, 6, RED, GREEN);
}

TEST_F(GPUDeviceTest, LightsWithAmbientAndEmissiveColor)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.ambient, 0.5f, 0.25f, 1.0f);
    Set_Color(draw.vertex_state.material.color.ambient, 0.4f, 0.8f, 1.0f);
    Set_Color(draw.vertex_state.material.color.emissive, 0.1f, 0.0f, 0.5f);
    // The emissive color, and the product of the other two: 0.3, 0.2, and 1.5, which is too much.
    Expect_Color(Draw_Lit(draw), 0xff4d33ff);
}

TEST_F(GPUDeviceTest, LightsWithDirectionalLight)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.diffuse, 1.0f, 0.5f, 0.25f, 0.5f);
    RenderLightState light = Make_Test_Light(RenderLightType_Directional);
    Set_Color(light.diffuse, 0.8f, 0.8f, 0.8f);
    Set_Color(light.ambient, 1.0f, 1.0f, 1.0f); // The material has no ambient color.
    light.range = 0.0f; // Has no meaning here.
    Set_Light(draw, 0, light);

    // The opacity comes from the material.
    Expect_Color(Draw_Lit(draw), 0x80cc6633);
    // At 60 degrees half of the light remains.
    Expect_Color(Draw_Lit(draw, Vector3(0.8660254f, 0.0f, -0.5f)), 0x80663319);
    // From behind there is none. A vertex without a normal gets none either.
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, 1.0f)), 0x80000000);
    draw.pipeline.layout.normal = NO_VERTEX_ATTRIBUTE;
    Expect_Color(Draw_Lit(draw), 0x80000000);
}

TEST_F(GPUDeviceTest, AddsAllLights)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.diffuse, 1.0f, 1.0f, 1.0f);
    for (unsigned i = 0; i < LIGHT_COUNT; ++i)
    {
        RenderLightState light = Make_Test_Light(RenderLightType_Directional);
        Set_Color(light.diffuse, 0.1f, i == 3 ? 0.2f : 0.0f, 0.5f);
        Set_Light(draw, i, light);
    }
    Expect_Color(Draw_Lit(draw), 0xff6633ff);
    draw.vertex_state.light[3] = Light(); // Off
    Expect_Color(Draw_Lit(draw), 0xff4d00ff);
}

TEST_F(GPUDeviceTest, PointLightFadesWithDistance)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.diffuse, 1.0f, 0.0f, 0.0f);
    Set_Color(draw.vertex_state.material.color.ambient, 0.0f, 1.0f, 0.0f);
    RenderLightState light = Make_Test_Light(RenderLightType_Point);
    Set_Color(light.diffuse, 1.0f, 1.0f, 1.0f);
    Set_Color(light.ambient, 1.0f, 1.0f, 1.0f);
    light.position[2] = 6.0f; // 4 away from the surface.
    light.attenuation[0] = 0.5f;
    light.attenuation[1] = 0.25f;
    light.attenuation[2] = 0.03125f;
    Set_Light(draw, 0, light);
    // 1 / (0.5 + 4 * 0.25 + 16 * 0.03125). The ambient light does not depend on the normal.
    Expect_Color(Draw_Lit(draw), 0xff808000);
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, 1.0f)), 0xff008000);

    light.range = 4.1f;
    Set_Light(draw, 0, light);
    Expect_Color(Draw_Lit(draw), 0xff808000);
    light.range = 3.9f;
    Set_Light(draw, 0, light);
    Expect_Color(Draw_Lit(draw), BLACK);
}

TEST_F(GPUDeviceTest, SpotLightHasCone)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.ambient, 1.0f, 1.0f, 1.0f);
    RenderLightState light = Make_Test_Light(RenderLightType_Spot);
    Set_Color(light.ambient, 1.0f, 1.0f, 1.0f);
    light.theta = 2.0f * std::acos(0.9f);
    light.phi = 2.0f * std::acos(0.5f);
    light.falloff = 2.0f;

    // The cosine of the angle between the axis of the light and the surface, and the color.
    const float cases[][2] = {{1.0f, 1.0f}, {0.92f, 1.0f}, {0.7f, 0.25f}, {0.6f, 0.0625f}, {0.48f, 0.0f}, {-1.0f, 0.0f}};
    for (const auto & test : cases)
    {
        light.direction[0] = 3.0f * std::sqrt(1.0f - test[0] * test[0]); // The length has no meaning.
        light.direction[2] = 3.0f * test[0];
        Set_Light(draw, 0, light);
        const std::uint32_t gray = std::uint32_t(test[1] * 255.0f + 0.5f);
        Expect_Color(Draw_Lit(draw), BLACK | gray * 0x010101);
    }
}

TEST_F(GPUDeviceTest, AddsSpecularColor)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.diffuse, 0.2f, 0.2f, 0.2f);
    Set_Color(draw.vertex_state.material.color.specular, 1.0f, 0.5f, 0.0f);
    draw.vertex_state.material.color.power = 3.0f;
    RenderLightState light = Make_Test_Light(RenderLightType_Directional);
    Set_Color(light.diffuse, 1.0f, 1.0f, 1.0f);
    Set_Color(light.specular, 0.8f, 0.8f, 0.8f);
    Set_Light(draw, 0, light);
    Expect_Color(Draw_Lit(draw), 0xff333333);

    draw.vertex_state.specular_enable = 1;
    Expect_Color(Draw_Lit(draw), 0xffff9933);
    // The light and the camera are in the same direction, at 60 degrees from the normal: 0.1 + 0.8 * 0.5 ^ 3.
    Expect_Color(Draw_Lit(draw, Vector3(0.8660254f, 0.0f, -0.5f)), 0xff332619);

    // It comes on top of the textures.
    draw.pixel_state.color_stage[0] = {StageOperation_SelectArg1, StageArgument_Texture, StageArgument_Diffuse, StageArgument_Current};
    draw.textures[0] = Create_Texture(1, 1, {0xff000040});
    Expect_Color(Draw_Lit(draw), 0xffcc6640);
}

// The camera is in another direction than the light, which moves the highlight between the two.
TEST_F(GPUDeviceTest, HighlightDependsOnCamera)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.specular, 1.0f, 1.0f, 1.0f);
    draw.vertex_state.material.color.power = 20.0f;
    draw.vertex_state.specular_enable = 1;
    RenderLightState light = Make_Test_Light(RenderLightType_Directional);
    Set_Color(light.specular, 1.0f, 1.0f, 1.0f);
    light.direction[0] = -1.0f; // Comes from the side.
    light.direction[2] = 0.0f;
    Set_Light(draw, 0, light);
    Expect_Color(Draw_Lit(draw, Vector3(0.70710678f, 0.0f, -0.70710678f)), WHITE);
    // The cosine of 15 degrees to the power of 20.
    Expect_Color(Draw_Lit(draw, Vector3(0.5f, 0.0f, -0.8660254f)), 0xff808080, 2);
}

TEST_F(GPUDeviceTest, TakesMaterialColorsFromVertices)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.ambient, 1.0f, 1.0f, 1.0f);
    Material & material = draw.vertex_state.material;
    Set_Color(material.color.ambient, 0.2f, 0.2f, 0.2f);
    const Vector3 away(0.0f, 0.0f, 1.0f);
    const std::uint32_t diffuse = 0x40102030;
    const std::uint32_t specular = 0x80405060;
    Expect_Color(Draw_Lit(draw, away, diffuse, specular), 0xff333333);
    material.ambient_source = RenderMaterialColorSource_Color1;
    Expect_Color(Draw_Lit(draw, away, diffuse, specular), 0xff102030);
    material.emissive_source = RenderMaterialColorSource_Color2;
    Expect_Color(Draw_Lit(draw, away, diffuse, specular), 0xff507090);
    material.diffuse_source = RenderMaterialColorSource_Color1;
    Expect_Color(Draw_Lit(draw, away, diffuse, specular), 0x40507090);
}

// Without light, the vertices have their final colors.
TEST_F(GPUDeviceTest, UsesVertexColorsWithoutLight)
{
    GPUDraw draw = Make_Lit_Draw();
    draw.vertex_state.lighting_enable = 0;
    Set_Color(draw.vertex_state.material.color.emissive, 1.0f, 1.0f, 1.0f);
    const Vector3 normal(0.0f, 0.0f, -1.0f);
    Expect_Color(Draw_Lit(draw, normal, 0x80102030, 0x00010203), 0x80102030);
    draw.vertex_state.specular_enable = 1;
    Expect_Color(Draw_Lit(draw, normal, 0x80102030, 0x00010203), 0x80112233);
    draw.pipeline.layout.specular = NO_VERTEX_ATTRIBUTE;
    Expect_Color(Draw_Lit(draw, normal, 0x80102030, 0x00010203), 0x80102030);
}

TEST_F(GPUDeviceTest, NormalizesNormalsOnRequest)
{
    GPUDraw draw = Make_Lit_Draw();
    Set_Color(draw.vertex_state.material.color.diffuse, 1.0f, 1.0f, 1.0f);
    RenderLightState light = Make_Test_Light(RenderLightType_Directional);
    Set_Color(light.diffuse, 0.4f, 0.4f, 0.4f);
    Set_Light(draw, 0, light);
    // As with Direct3D 8, a long normal makes the surface brighter.
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, -2.0f)), 0xffcccccc);
    draw.vertex_state.normalize_normals = 1;
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, -2.0f)), 0xff666666);
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, 0.0f)), BLACK);
}

TEST_F(GPUDeviceTest, FogHidesDistance)
{
    GPUDraw draw = Make_Lit_Draw(); // At a distance of 10.
    draw.vertex_state.lighting_enable = 0;
    draw.vertex_state.fog_enable = 1;
    Set_Color(draw.pixel_state.fog_color, 0.0f, 0.0f, 1.0f, 0.0f);
    const float cases[][3] = {{0.0f, 40.0f, 0.75f}, {5.0f, 15.0f, 0.5f}, {12.0f, 20.0f, 1.0f}, {1.0f, 8.0f, 0.0f}, {8.0f, 8.0f, 0.0f}, {12.0f, 12.0f, 1.0f}};
    for (const auto & test : cases)
    {
        draw.vertex_state.fog_start = test[0];
        draw.vertex_state.fog_end = test[1];
        const std::uint32_t red = std::uint32_t(test[2] * 255.0f + 0.5f);
        // The opacity stays.
        Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, -1.0f), 0x80ff0000), 0x80000000 | red << 16 | (255 - red));
    }

    // It also hides the specular color.
    draw.vertex_state.specular_enable = 1;
    draw.vertex_state.fog_start = 5.0f;
    draw.vertex_state.fog_end = 15.0f;
    Expect_Color(Draw_Lit(draw, Vector3(0.0f, 0.0f, -1.0f), RED, GREEN), 0xff808080);
}

// The distance to the camera counts, and not the depth.
TEST_F(GPUDeviceTest, FogDependsOnDistanceToCamera)
{
    GPUDraw draw = Make_Lit_Draw();
    draw.vertex_state.lighting_enable = 0;
    draw.vertex_state.fog_enable = 1;
    draw.vertex_state.fog_end = 20.0f;
    draw.vertex_state.world_view[0][3] = 6.0f;
    draw.vertex_state.world_view[2][3] = 7.5f; // And 0.5 from the vertices.
    Expect_Color(Draw_Lit(draw), 0xff808080);
}

// Normals stay perpendicular to a surface that is scaled, and turn with it.
TEST(FixedFunctionLightTest, TransformsNormals)
{
    // Stretches along x and turns by 90 degrees around z.
    Matrix4x4 world_view(Vector4(0, -1, 0, 5), Vector4(4, 0, 0, 6), Vector4(0, 0, 1, 7), Vector4(0, 0, 0, 1));
    VertexState state = {};
    Set_World_View(state, world_view);
    const float expected[3][4] = {{0, -1, 0, 0}, {0.25f, 0, 0, 0}, {0, 0, 1, 0}};
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            EXPECT_FLOAT_EQ(state.normal_transform[row][column], expected[row][column]) << row << ", " << column;
            EXPECT_FLOAT_EQ(state.world_view[row][column], world_view[row][column]);
        }
    }
}

TEST(FixedFunctionLightTest, MovesLightToViewSpace)
{
    const Matrix4x4 view(Vector4(0, -1, 0, 5), Vector4(1, 0, 0, 6), Vector4(0, 0, 1, 7), Vector4(0, 0, 0, 1));
    RenderLightState light = Make_Test_Light(RenderLightType_Spot);
    light.position[0] = 1.0f;
    light.position[1] = 2.0f;
    light.position[2] = 3.0f;
    light.direction[0] = 2.0f;
    light.direction[2] = 0.0f;
    const Light result = Make_Light(light, view);
    EXPECT_FLOAT_EQ(result.position[0], 3.0f);
    EXPECT_FLOAT_EQ(result.position[1], 7.0f);
    EXPECT_FLOAT_EQ(result.position[2], 10.0f);
    EXPECT_FLOAT_EQ(result.direction[0], 0.0f);
    EXPECT_FLOAT_EQ(result.direction[1], 1.0f);
    EXPECT_FLOAT_EQ(result.direction[2], 0.0f);
    EXPECT_EQ(result.type, RenderLightType_Spot);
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

// Every color channel goes through the ramp on its own. The picture itself stays the same.
TEST_F(GPUDeviceTest, PresentsWithGammaRamp)
{
    std::vector<std::uint32_t> colors(WIDTH * HEIGHT);
    unsigned short ramp[256];
    for (std::uint32_t i = 0; i < 256; ++i)
    {
        ramp[i] = static_cast<unsigned short>((i * 7 & 255) * 257);
    }
    // The blue values cover all even numbers, the green ones all odd numbers.
    for (std::uint32_t i = 0; i < colors.size(); ++i)
    {
        colors[i] = 0xff000000 | (255 - i) << 16 | (i * 2 + 1) << 8 | i * 2;
    }
    Draw_Picture(Make_Textured_Draw(Create_Texture(WIDTH, HEIGHT, colors)), WHITE);
    EXPECT_EQ(Finish(), colors);
    EXPECT_EQ(Read_Presented(WIDTH, HEIGHT), colors);

    m_device->Set_Gamma_Ramp(ramp);
    const std::vector<std::uint32_t> screen = Read_Presented(WIDTH, HEIGHT);
    for (std::size_t i = 0; i < colors.size(); ++i)
    {
        std::uint32_t expected = 0xff000000;
        for (int shift = 0; shift < 24; shift += 8)
        {
            expected |= ((colors[i] >> shift & 255) * 7 & 255) << shift;
        }
        Expect_Color(screen[i], expected, 0);
    }
    EXPECT_EQ(Finish(), colors);

    m_device->Set_Gamma_Ramp(nullptr);
    EXPECT_EQ(Read_Presented(WIDTH, HEIGHT), colors);
}

// A window of another size shows the same places with a ramp as without one.
TEST_F(GPUDeviceTest, GammaRampKeepsPlaceInLargerWindow)
{
    unsigned short ramp[256];
    for (int i = 0; i < 256; ++i)
    {
        ramp[i] = static_cast<unsigned short>(i * 257);
    }
    Draw_Rectangle(Make_Draw(), 0, 0, 5, 3, RED);
    Draw_Rectangle(Make_Draw(), 5, 0, 16, 3, GREEN);
    Draw_Rectangle(Make_Draw(), 0, 3, 5, 8, BLUE);
    Finish();
    const std::vector<std::uint32_t> without_ramp = Read_Presented(WIDTH * 3, HEIGHT * 2);
    EXPECT_EQ(without_ramp.front(), RED);
    EXPECT_EQ(without_ramp.back(), BLACK);
    m_device->Set_Gamma_Ramp(ramp);
    const std::vector<std::uint32_t> with_ramp = Read_Presented(WIDTH * 3, HEIGHT * 2);
    ASSERT_EQ(with_ramp.size(), without_ramp.size());
    for (std::size_t i = 0; i < with_ramp.size(); ++i)
    {
        Expect_Color(with_ramp[i], without_ramp[i], 2);
    }
}

// The edge of the rectangle goes through the middle of the pixels in column 4.
TEST_F(GPUDeviceTest, SmoothsEdges)
{
    const std::shared_ptr<GPUTexture> copy = m_device->Create_Target_Texture({std::vector<std::uint32_t>(WIDTH * HEIGHT, RED).data(), WIDTH * HEIGHT * 4, WIDTH, HEIGHT});
    unsigned previous = 1;
    for (unsigned wanted : {2, 4, 8})
    {
        SCOPED_TRACE(wanted);
        const unsigned count = m_device->Set_Sample_Count(wanted);
        EXPECT_TRUE(count == wanted || count == previous) << count;
        EXPECT_GE(count, wanted == 4 ? 4u : 1u); // Every graphics card with Metal or Vulkan supports 4.
        previous = count;
        if (count == 1)
        {
            continue;
        }
        ASSERT_TRUE(m_device->Set_Size(WIDTH, HEIGHT));
        Clear(BLACK);
        Draw_Rectangle(Make_Draw(), 0, 0, 4.5f, HEIGHT, WHITE);
        // The samples must survive a copy in between.
        EXPECT_TRUE(m_device->Copy_Picture(copy));
        Draw_Rectangle(Make_Draw(), 8, 2, 12, 4, GREEN);
        const std::vector<std::uint32_t> pixels = Finish();
        EXPECT_EQ(At(pixels, 3, 3), WHITE);
        Expect_Color(At(pixels, 4, 3), 0xff808080);
        EXPECT_EQ(At(pixels, 5, 3), BLACK);
        // Edges between the pixels stay sharp.
        EXPECT_EQ(At(pixels, 7, 2), BLACK);
        EXPECT_EQ(At(pixels, 8, 2), GREEN);
        EXPECT_EQ(At(pixels, 11, 3), GREEN);
        EXPECT_EQ(At(pixels, 12, 3), BLACK);

        std::vector<unsigned char> bytes;
        ASSERT_TRUE(m_device->Read_Pixels(*copy, bytes));
        const std::vector<std::uint32_t> copied = To_Pixels(bytes, WIDTH * HEIGHT);
        Expect_Color(At(copied, 4, 3), 0xff808080);
        EXPECT_EQ(At(copied, 8, 2), BLACK);

        // The next frame continues with the same samples: the other half of the pixels becomes white.
        Draw_Rectangle(Make_Draw(), 4.5f, 0, 6, HEIGHT, WHITE);
        EXPECT_EQ(At(Finish(), 4, 3), WHITE);
    }

    EXPECT_EQ(m_device->Set_Sample_Count(1), 1u);
    ASSERT_TRUE(m_device->Set_Size(WIDTH, HEIGHT));
    Clear(BLACK);
    Draw_Rectangle(Make_Draw(), 0, 0, 4.25f, HEIGHT, WHITE);
    EXPECT_EQ(At(Finish(), 4, 3), BLACK);
}

// A texture has one sample per pixel, also when the picture has more.
TEST_F(GPUDeviceTest, DrawsToTextureBesideSmoothPicture)
{
    ASSERT_EQ(m_device->Set_Sample_Count(4), 4u);
    ASSERT_TRUE(m_device->Set_Size(WIDTH, HEIGHT));
    const std::shared_ptr<GPUTexture> target = m_device->Create_Target_Texture({std::vector<std::uint32_t>(WIDTH * HEIGHT, RED).data(), WIDTH * HEIGHT * 4, WIDTH, HEIGHT});
    EXPECT_FALSE(m_device->Set_Target(target, true));

    ASSERT_TRUE(m_device->Set_Target(target));
    Draw_Rectangle(Make_Draw(), 0, 0, 4.75f, HEIGHT, BLUE);
    ASSERT_TRUE(m_device->Set_Target(nullptr));
    Clear(BLACK);
    Draw_Picture(Make_Textured_Draw(target), WHITE);
    Expect_Rectangle(Finish(), 0, 0, 5, HEIGHT, BLUE, RED);
}

// A program may keep a texture longer than the device.
TEST_F(GPUDeviceTest, TextureOutlivesDevice)
{
    const std::shared_ptr<GPUTexture> texture = Create_Texture(1, 1, {RED});
    m_device.reset();
    EXPECT_NE(texture, nullptr);
}
