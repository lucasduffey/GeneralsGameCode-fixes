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

#include "MemoryResources.h"

#include "WW3D2/bitmaphandler.h"
#include "WWDebug/wwdebug.h"

#include <algorithm>
#include <cstring>

using namespace MemoryResources;

namespace
{

bool Contains(const Image & image, const RenderRect & rect)
{
    return rect.left >= 0 && rect.top >= 0 && rect.left <= rect.right && rect.top <= rect.bottom
        && unsigned(rect.right) <= image.width && unsigned(rect.bottom) <= image.height;
}

IDirect3DBaseTexture8 * New_Texture(TextureKind kind, const Image & top_level, MipCountType mip_level_count)
{
    WWASSERT(top_level.width != 0 && top_level.height != 0 && top_level.depth != 0);

    unsigned level_count = 1;
    for (unsigned extent = std::max({top_level.width, top_level.height, top_level.depth}); extent > 1; extent /= 2)
    {
        ++level_count;
    }
    if (mip_level_count != MIP_LEVELS_ALL)
    {
        level_count = std::min(level_count, unsigned(mip_level_count));
    }

    IDirect3DBaseTexture8 * texture = new IDirect3DBaseTexture8;
    texture->kind = kind;
    texture->level_count = level_count;

    const unsigned face_count = kind == TextureKind_Cube ? CUBE_FACE_COUNT : 1;
    for (unsigned face = 0; face < face_count; ++face)
    {
        for (unsigned level = 0; level < level_count; ++level)
        {
            std::shared_ptr<Image> image = std::make_shared<Image>(top_level);
            image->width = std::max(top_level.width >> level, 1u);
            image->height = std::max(top_level.height >> level, 1u);
            image->depth = std::max(top_level.depth >> level, 1u);
            texture->images.push_back(image);
        }
    }
    return texture;
}

Image Make_Image(unsigned width, unsigned height, unsigned depth, WW3DFormat format, WW3DZFormat depth_format)
{
    Image image;
    image.format = format;
    image.depth_format = depth_format;
    image.width = width;
    image.height = height;
    image.depth = depth;
    return image;
}

// Takes the nearest pixel when the size differs. Nothing decodes or encodes compressed images here, so those
// keep their content.
void Convert_Image(Image & source, const RenderRect & source_rect, Image & destination, const RenderRect & destination_rect)
{
    WWASSERT(Contains(source, source_rect));
    WWASSERT(Contains(destination, destination_rect));

    if (source.Is_Compressed() || destination.Is_Compressed())
    {
        WWDEBUG_SAY(("RenderResources: Cannot convert a compressed image without a graphics device"));
        return;
    }

    BitmapHandlerClass::Copy_Image(
        destination.Pixels_At(destination_rect.left, destination_rect.top),
        destination_rect.right - destination_rect.left,
        destination_rect.bottom - destination_rect.top,
        destination.Pitch(),
        destination.format,
        source.Pixels_At(source_rect.left, source_rect.top),
        source_rect.right - source_rect.left,
        source_rect.bottom - source_rect.top,
        source.Pitch(),
        source.format,
        nullptr,
        0,
        false);
    ++destination.revision;
}

RenderRect Whole_Image(const Image & image)
{
    RenderRect rect;
    rect.left = 0;
    rect.top = 0;
    rect.right = int(image.width);
    rect.bottom = int(image.height);
    return rect;
}

template<typename Buffer>
void * Lock_Buffer(Buffer * buffer, unsigned offset, unsigned size)
{
    if (offset > buffer->data.size() || size > buffer->data.size() - offset)
    {
        WWASSERT_PRINT(0, "The lock is outside the buffer");
        return nullptr;
    }
    return buffer->data.data() + offset;
}

template<typename Object>
void Release_Object(Object * object)
{
    if (object->Release())
    {
        delete object;
    }
}

} // namespace

IDirect3DVertexBuffer8 * RenderResources::Create_Vertex_Buffer(unsigned size, unsigned /*vertex_format*/, RenderBufferUsage /*usage*/)
{
    IDirect3DVertexBuffer8 * buffer = new IDirect3DVertexBuffer8;
    buffer->data.resize(size);
    return buffer;
}

void * RenderResources::Lock_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer, unsigned offset, unsigned size, unsigned /*flags*/)
{
    return Lock_Buffer(buffer, offset, size);
}

void RenderResources::Unlock_Vertex_Buffer(IDirect3DVertexBuffer8 * /*buffer*/)
{
}

void RenderResources::Release_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer)
{
    Release_Object(buffer);
}

IDirect3DIndexBuffer8 * RenderResources::Create_Index_Buffer(unsigned size, RenderBufferUsage /*usage*/)
{
    IDirect3DIndexBuffer8 * buffer = new IDirect3DIndexBuffer8;
    buffer->data.resize(size);
    return buffer;
}

void * RenderResources::Lock_Index_Buffer(IDirect3DIndexBuffer8 * buffer, unsigned offset, unsigned size, unsigned /*flags*/)
{
    return Lock_Buffer(buffer, offset, size);
}

void RenderResources::Unlock_Index_Buffer(IDirect3DIndexBuffer8 * /*buffer*/)
{
}

void RenderResources::Release_Index_Buffer(IDirect3DIndexBuffer8 * buffer)
{
    Release_Object(buffer);
}

IDirect3DBaseTexture8 * RenderResources::Create_Texture(unsigned width, unsigned height, WW3DFormat format, MipCountType mip_level_count, RenderPool /*pool*/, bool /*render_target*/)
{
    return New_Texture(TextureKind_Flat, Make_Image(width, height, 1, format, WW3D_ZFORMAT_UNKNOWN), mip_level_count);
}

IDirect3DBaseTexture8 * RenderResources::Create_Texture_From_Surface(IDirect3DSurface8 * surface, MipCountType mip_level_count)
{
    Image & source = *surface->image;
    IDirect3DBaseTexture8 * texture = Create_Texture(source.width, source.height, source.format, mip_level_count);
    for (unsigned level = 0; level < texture->level_count; ++level)
    {
        Image & destination = texture->Get_Image(TextureKind_Flat, 0, level);
        if (level == 0)
        {
            std::memcpy(destination.Pixels_At(0, 0), source.Pixels_At(0, 0), source.Size());
            ++destination.revision;
        }
        else
        {
            Convert_Image(source, Whole_Image(source), destination, Whole_Image(destination));
        }
    }
    return texture;
}

IDirect3DBaseTexture8 * RenderResources::Create_Depth_Texture(unsigned width, unsigned height, WW3DZFormat format, MipCountType mip_level_count, RenderPool /*pool*/)
{
    return New_Texture(TextureKind_Flat, Make_Image(width, height, 1, WW3D_FORMAT_UNKNOWN, format), mip_level_count);
}

IDirect3DBaseTexture8 * RenderResources::Create_Cube_Texture(unsigned width, unsigned height, WW3DFormat format, MipCountType mip_level_count, RenderPool /*pool*/, bool /*render_target*/)
{
    return New_Texture(TextureKind_Cube, Make_Image(width, height, 1, format, WW3D_ZFORMAT_UNKNOWN), mip_level_count);
}

IDirect3DBaseTexture8 * RenderResources::Create_Volume_Texture(unsigned width, unsigned height, unsigned depth, WW3DFormat format, MipCountType mip_level_count, RenderPool /*pool*/)
{
    return New_Texture(TextureKind_Volume, Make_Image(width, height, depth, format, WW3D_ZFORMAT_UNKNOWN), mip_level_count);
}

void RenderResources::Add_Texture_Ref(IDirect3DBaseTexture8 * texture)
{
    texture->Add_Ref();
}

void RenderResources::Release_Texture(IDirect3DBaseTexture8 * texture)
{
    Release_Object(texture);
}

unsigned RenderResources::Get_Texture_Priority(IDirect3DBaseTexture8 * texture)
{
    return texture->priority;
}

unsigned RenderResources::Set_Texture_Priority(IDirect3DBaseTexture8 * texture, unsigned priority)
{
    const unsigned previous = texture->priority;
    texture->priority = priority;
    return previous;
}

unsigned RenderResources::Get_Texture_Level_Count(IDirect3DBaseTexture8 * texture)
{
    return texture->level_count;
}

void RenderResources::Get_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description)
{
    texture->Get_Image(TextureKind_Flat, 0, level).Get_Description(description);
}

void RenderResources::Lock_Texture(IDirect3DBaseTexture8 * texture, unsigned level, RenderLockedImage & image)
{
    texture->Get_Image(TextureKind_Flat, 0, level).Lock(0, 0, image);
}

void RenderResources::Unlock_Texture(IDirect3DBaseTexture8 * texture, unsigned level)
{
    ++texture->Get_Image(TextureKind_Flat, 0, level).revision;
}

IDirect3DSurface8 * RenderResources::Get_Texture_Surface(IDirect3DBaseTexture8 * texture, unsigned level)
{
    WWASSERT(texture->kind == TextureKind_Flat);
    IDirect3DSurface8 * surface = new IDirect3DSurface8;
    surface->image = texture->images.at(level);
    return surface;
}

void RenderResources::Get_Cube_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description)
{
    texture->Get_Image(TextureKind_Cube, 0, level).Get_Description(description);
}

void RenderResources::Lock_Cube_Texture(IDirect3DBaseTexture8 * texture, unsigned face, unsigned level, RenderLockedImage & image)
{
    texture->Get_Image(TextureKind_Cube, face, level).Lock(0, 0, image);
}

void RenderResources::Unlock_Cube_Texture(IDirect3DBaseTexture8 * texture, unsigned face, unsigned level)
{
    ++texture->Get_Image(TextureKind_Cube, face, level).revision;
}

void RenderResources::Get_Volume_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description)
{
    texture->Get_Image(TextureKind_Volume, 0, level).Get_Description(description);
}

void RenderResources::Lock_Volume_Texture(IDirect3DBaseTexture8 * texture, unsigned level, RenderLockedImage & image)
{
    Image & volume = texture->Get_Image(TextureKind_Volume, 0, level);
    volume.Lock(0, 0, image);
    image.slice_pitch = int(volume.Slice_Pitch());
}

void RenderResources::Unlock_Volume_Texture(IDirect3DBaseTexture8 * texture, unsigned level)
{
    ++texture->Get_Image(TextureKind_Volume, 0, level).revision;
}

IDirect3DSurface8 * RenderResources::Create_Surface(unsigned width, unsigned height, WW3DFormat format)
{
    IDirect3DSurface8 * surface = new IDirect3DSurface8;
    surface->image = std::make_shared<Image>(Make_Image(width, height, 1, format, WW3D_ZFORMAT_UNKNOWN));
    return surface;
}

void RenderResources::Add_Surface_Ref(IDirect3DSurface8 * surface)
{
    surface->Add_Ref();
}

void RenderResources::Release_Surface(IDirect3DSurface8 * surface)
{
    Release_Object(surface);
}

void RenderResources::Get_Surface_Description(IDirect3DSurface8 * surface, RenderImageDescription & description)
{
    surface->image->Get_Description(description);
}

void RenderResources::Lock_Surface(IDirect3DSurface8 * surface, const RenderRect * rect, bool read_only, RenderLockedImage & image)
{
    surface->locked_for_writing = !read_only;
    if (rect == nullptr)
    {
        surface->image->Lock(0, 0, image);
        return;
    }

    if (!Contains(*surface->image, *rect))
    {
        WWASSERT_PRINT(0, "The lock is outside the surface");
        image.bits = nullptr;
        image.pitch = 0;
        image.slice_pitch = 0;
        return;
    }
    surface->image->Lock(rect->left, rect->top, image);
}

void RenderResources::Unlock_Surface(IDirect3DSurface8 * surface)
{
    if (surface->locked_for_writing)
    {
        ++surface->image->revision;
        surface->locked_for_writing = false;
    }
}

void RenderResources::Copy_Surface(IDirect3DSurface8 * source, const RenderRect * source_rect, IDirect3DSurface8 * destination, int destination_x, int destination_y)
{
    Image & from = *source->image;
    Image & to = *destination->image;
    const RenderRect rect = source_rect != nullptr ? *source_rect : Whole_Image(from);

    RenderRect destination_rect;
    destination_rect.left = destination_x;
    destination_rect.top = destination_y;
    destination_rect.right = destination_x + rect.right - rect.left;
    destination_rect.bottom = destination_y + rect.bottom - rect.top;

    if (from.format != to.format || from.depth_format != to.depth_format || !Contains(from, rect) || !Contains(to, destination_rect))
    {
        WWASSERT_PRINT(0, "The surfaces do not match");
        return;
    }

    const unsigned extent = from.Block_Extent();
    const std::size_t row_size = std::size_t(rect.right - rect.left + extent - 1) / extent * from.Block_Size();
    for (int y = 0; y < rect.bottom - rect.top; y += extent)
    {
        std::memmove(to.Pixels_At(destination_x, destination_y + y), from.Pixels_At(rect.left, rect.top + y), row_size);
    }
    ++to.revision;
}

void RenderResources::Convert_Surface(IDirect3DSurface8 * source, const RenderRect & source_rect, IDirect3DSurface8 * destination, const RenderRect & destination_rect, bool /*filter*/)
{
    Convert_Image(*source->image, source_rect, *destination->image, destination_rect);
}
