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

// Draws with the graphics interface of SDL, which uses Metal on macOS and Vulkan on Linux. No SDL type appears here.
//
// Draw calls are only recorded. End_Frame sends all vertices and textures to the graphics card and then draws
// everything in one go, because these two steps cannot be mixed on a modern graphics card.

#pragma once

#include "FixedFunctionState.h"

#include <cstddef>
#include <memory>
#include <vector>

class GPUTexture;

struct GPUImage
{
    const void * pixels; // Without gaps between the rows.
    std::size_t size;
    unsigned width;
    unsigned height;
};

enum GPUTextureFormat
{
    GPUTextureFormat_BGRA8,
    GPUTextureFormat_BC1,
    GPUTextureFormat_BC2,
    GPUTextureFormat_BC3
};

struct GPUDraw
{
    FixedFunction::PipelineState pipeline;
    FixedFunction::VertexState vertex_state;
    FixedFunction::PixelState pixel_state;
    // A stage without a texture reads opaque black.
    std::shared_ptr<GPUTexture> textures[FixedFunction::STAGE_COUNT];
    FixedFunction::SamplerState samplers[FixedFunction::STAGE_COUNT];
    // The device copies the vertices and the indices. An index of 0 is the first of these vertices.
    const void * vertices;
    unsigned vertex_count;
    const unsigned short * indices; // Null draws the vertices in order.
    unsigned index_count;
    int index_offset; // Added to every index.
    unsigned stencil_reference;
};

class GPUDevice
{
public:
    // The window is the one of SystemDesktop::getWindow. Without a window the picture can only be read back.
    // Returns null when there is no suitable graphics card.
    static std::unique_ptr<GPUDevice> Create(void * window);
    ~GPUDevice();

    GPUDevice(const GPUDevice &) = delete;
    GPUDevice & operator=(const GPUDevice &) = delete;

    const char * Get_Driver_Name() const;
    bool Supports_Format(GPUTextureFormat format) const;

    // The samples per pixel of the picture: 1, 2, 4 or 8, where 1 is no anti-aliasing. Takes effect with the next Set_Size.
    // Returns the count that will be used, which is lower when the graphics card does not support so many.
    unsigned Set_Sample_Count(unsigned count);
    // The size of the picture. The window shows it scaled to its own size. This drops the current picture and makes
    // the new one the target.
    bool Set_Size(unsigned width, unsigned height);
    // Waits for the screen before it shows a picture, which avoids tearing.
    void Set_Vertical_Sync(bool enable);

    // The images are the mip levels, the largest first. Returns null when the texture cannot be created.
    std::shared_ptr<GPUTexture> Create_Texture(GPUTextureFormat format, const std::vector<GPUImage> & levels);
    // As above, for a texture with one level that the device can also draw to.
    std::shared_ptr<GPUTexture> Create_Target_Texture(const GPUImage & image);

    // Everything that follows is drawn to this texture, which Create_Target_Texture made. Null is the picture.
    // The viewport becomes the whole target. A texture has its own depth and stencil buffer, which starts cleared, or uses
    // that of the picture, which must have the same size and one sample per pixel.
    // While a texture is the target, draw calls that also read it read opaque black.
    bool Set_Target(const std::shared_ptr<GPUTexture> & texture, bool use_picture_depth = false);
    void Set_Viewport(const RenderViewport & viewport);
    // The viewport within the limits of the target.
    const RenderViewport & Get_Viewport() const;
    // Clears the viewport. The color is RGBA. The stencil buffer is cleared together with the depth.
    void Clear(bool clear_color, bool clear_depth, const float (&color)[4], float depth, unsigned stencil);
    void Draw(const GPUDraw & draw);

    // Copies the picture, with everything drawn to it so far, to a texture of the same size that Create_Target_Texture
    // made. The target stays the same.
    bool Copy_Picture(const std::shared_ptr<GPUTexture> & texture);

    // Draws everything since the last call.
    bool End_Frame();
    // Changes the colors that the window shows, but not the picture. The ramp has 256 values from 0 to 65535, for the color
    // values 0 to 255. Null shows the colors of the picture.
    void Set_Gamma_Ramp(const unsigned short * ramp);
    // Shows the picture in the window.
    bool Present();
    // Reads what Present shows in a window of this size, in the same way as Read_Pixels.
    bool Read_Presented_Pixels(unsigned width, unsigned height, std::vector<unsigned char> & pixels);
    // Reads the picture back, as BGRA with 4 bytes per pixel and without gaps. This waits for the graphics card.
    bool Read_Pixels(std::vector<unsigned char> & pixels);
    // As above, for a texture that Create_Target_Texture made.
    bool Read_Pixels(const GPUTexture & texture, std::vector<unsigned char> & pixels);

private:
    struct Data;
    explicit GPUDevice(std::unique_ptr<Data> data);

    std::unique_ptr<Data> m_data;
};
