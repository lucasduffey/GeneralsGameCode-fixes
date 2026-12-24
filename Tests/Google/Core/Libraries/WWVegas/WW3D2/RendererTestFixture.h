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

#pragma once

#include <gtest/gtest.h>

#include "WW3D2/Renderer.h"

#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/shader.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/vertmaterial.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

// Draws a surface that faces the camera as the engine does, and reads the picture back. The window has no screen.
class RendererTest : public ::testing::Test
{
protected:
    static constexpr int SIZE = 16;
    static constexpr std::uint32_t BLACK = 0xff000000;

    void SetUp() override
    {
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "cocoa,offscreen", SDL_HINT_OVERRIDE);
        const bool has_video = SDL_InitSubSystem(SDL_INIT_VIDEO);
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        if (has_video)
        {
            m_window = SDL_CreateWindow("Test", SIZE, SIZE, SDL_WINDOW_HIDDEN);
        }
        if (m_window == nullptr || !Init_Renderer())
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
            Shutdown_Renderer();
        }
        if (m_window != nullptr)
        {
            SDL_DestroyWindow(m_window);
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    virtual bool Init_Renderer() { return Renderer::Init(m_window, false); }
    virtual void Shutdown_Renderer() { Renderer::Shutdown(); }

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

    // Returns the color of a pixel of the picture so far. Without a place it is the middle.
    static std::uint32_t Finish(int x = SIZE / 2, int y = SIZE / 2)
    {
        SurfaceClass * picture = Renderer::Get_Back_Buffer();
        int pitch = 0;
        const unsigned char * bytes = static_cast<const unsigned char *>(picture->Lock(&pitch));
        std::uint32_t color = 0;
        std::memcpy(&color, bytes + y * pitch + x * 4, sizeof(color));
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

    // The green value grows downwards and the red one to the right, by one for every pixel.
    static TextureClass * Create_Gradient()
    {
        TextureClass * texture = NEW_REF(TextureClass, (256, 256, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
        Fill(texture, [](std::uint32_t x, std::uint32_t y) { return 0xff000000 | x << 16 | y << 8; });
        return texture;
    }

    static TextureClass * Create_Plain_Texture(std::uint32_t color)
    {
        TextureClass * texture = NEW_REF(TextureClass, (4, 4, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
        Fill(texture, [color](std::uint32_t, std::uint32_t) { return color; });
        return texture;
    }

    template <typename Function>
    static void Fill(TextureClass * texture, Function get_color)
    {
        SurfaceClass * surface = texture->Get_Surface_Level();
        int pitch = 0;
        unsigned char * bytes = static_cast<unsigned char *>(surface->Lock(&pitch));
        for (int y = 0; y < texture->Get_Height(); ++y)
        {
            for (int x = 0; x < texture->Get_Width(); ++x)
            {
                const std::uint32_t color = get_color(x, y);
                std::memcpy(bytes + y * pitch + x * 4, &color, sizeof(color));
            }
        }
        surface->Unlock();
        REF_PTR_RELEASE(surface);
    }

    SDL_Window * m_window = nullptr;
    bool m_is_ready = false;
    DX8VertexBufferClass * m_vertices = nullptr;
    DX8IndexBufferClass * m_indices = nullptr;
    VertexMaterialClass * m_material = nullptr;
    TextureClass * m_texture = nullptr;
    ShaderClass m_shader;
};
