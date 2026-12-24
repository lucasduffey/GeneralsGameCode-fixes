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

// The buffers, textures and surfaces of RenderResources.h on the platforms without Direct3D. They are plain memory,
// so that shared code can fill them and read them back as usual. The device copies them to the graphics card when it
// draws with them. The memory of an image is allocated when it is first locked, because most images are only created.

#pragma once

#include "WW3D2/RenderResources.h"

#include <atomic>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

class GPUTexture;

namespace MemoryResources
{

// The count starts at 1 for the caller that created the object.
class RefCounted
{
public:
    void Add_Ref() { m_refs.fetch_add(1, std::memory_order_relaxed); }
    bool Release() { return m_refs.fetch_sub(1, std::memory_order_acq_rel) == 1; }

private:
    std::atomic<unsigned> m_refs{1};
};

// One level of a texture, or a surface.
struct Image
{
    WW3DFormat format = WW3D_FORMAT_UNKNOWN;
    WW3DZFormat depth_format = WW3D_ZFORMAT_UNKNOWN;
    unsigned width = 0;
    unsigned height = 0;
    unsigned depth = 1;
    unsigned revision = 0; // Grows with every change of the pixels.
    std::vector<unsigned char> pixels; // Empty until the image is first locked.
    // Set while the graphics card has newer pixels, because it drew to this image. Copies them to the given memory.
    std::function<void(std::vector<unsigned char> &)> read_back;

    bool Is_Compressed() const { return format >= WW3D_FORMAT_DXT1 && format <= WW3D_FORMAT_DXT5; }

    // A block is 4x4 pixels in a compressed image and 1 pixel in all others.
    unsigned Block_Extent() const { return Is_Compressed() ? 4 : 1; }

    unsigned Block_Size() const
    {
        if (Is_Compressed())
        {
            return format == WW3D_FORMAT_DXT1 ? 8 : 16;
        }
        if (depth_format != WW3D_ZFORMAT_UNKNOWN)
        {
            return (Get_Num_Depth_Bits(depth_format) + Get_Num_Stencil_Bits(depth_format)) <= 16 ? 2 : 4;
        }
        return Get_Bytes_Per_Pixel(format);
    }

    unsigned Pitch() const { return (width + Block_Extent() - 1) / Block_Extent() * Block_Size(); }
    unsigned Slice_Pitch() const { return (height + Block_Extent() - 1) / Block_Extent() * Pitch(); }
    unsigned Size() const { return Slice_Pitch() * depth; }

    unsigned char * Pixels_At(unsigned x, unsigned y)
    {
        if (pixels.empty())
        {
            pixels.resize(Size());
        }
        if (read_back != nullptr)
        {
            std::exchange(read_back, nullptr)(pixels);
        }
        return pixels.data() + y / Block_Extent() * Pitch() + x / Block_Extent() * Block_Size();
    }

    void Get_Description(RenderImageDescription & description) const
    {
        description.format = format;
        description.depth_format = depth_format;
        description.width = width;
        description.height = height;
        description.depth = depth;
        description.size = Size();
    }

    void Lock(unsigned x, unsigned y, RenderLockedImage & image)
    {
        image.bits = Pixels_At(x, y);
        image.pitch = int(Pitch());
        image.slice_pitch = depth > 1 ? int(Slice_Pitch()) : 0;
    }
};

enum TextureKind
{
    TextureKind_Flat,
    TextureKind_Cube,
    TextureKind_Volume
};

const unsigned CUBE_FACE_COUNT = 6;

} // namespace MemoryResources

struct IDirect3DVertexBuffer8 : MemoryResources::RefCounted
{
    std::vector<unsigned char> data;
};

struct IDirect3DIndexBuffer8 : MemoryResources::RefCounted
{
    std::vector<unsigned char> data;
};

struct IDirect3DSurface8 : MemoryResources::RefCounted
{
    std::shared_ptr<MemoryResources::Image> image; // Shared with the texture that the surface belongs to.
    bool locked_for_writing = false;
};

struct IDirect3DBaseTexture8 : MemoryResources::RefCounted
{
    MemoryResources::TextureKind kind = MemoryResources::TextureKind_Flat;
    unsigned level_count = 0;
    unsigned priority = 0;
    bool is_render_target = false;
    unsigned first_level = 0; // The graphics card gets no larger level than this one.
    std::vector<std::shared_ptr<MemoryResources::Image>> images; // All levels of the first face, then those of the next face.

    // The copy on the graphics card, and the revision of the images that it was made from. Only the render thread
    // uses these.
    std::shared_ptr<GPUTexture> gpu_texture;
    unsigned gpu_revision = 0;
    unsigned gpu_first_level = 0;

    MemoryResources::Image & Get_Image(MemoryResources::TextureKind expected_kind, unsigned face, unsigned level)
    {
        WWASSERT(kind == expected_kind);
        WWASSERT(level < level_count);
        return *images.at(face * level_count + level);
    }

    unsigned Get_Revision() const
    {
        unsigned revision = 0;
        for (const std::shared_ptr<MemoryResources::Image> & image : images)
        {
            revision += image->revision;
        }
        return revision;
    }
};
