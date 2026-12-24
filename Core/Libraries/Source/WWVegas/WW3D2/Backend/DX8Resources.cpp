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

// The Direct3D 8 implementation of RenderResources.h.

#include "WW3D2/RenderResources.h"

#include "WW3D2/dx8caps.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/formconv.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/texture.h"
#include "WW3D2/ww3d.h"
#include "WWLib/thread.h"

#include <d3dx8.h>

static_assert_cpp98(int(RenderBufferUsage_Dynamic) == int(DX8VertexBufferClass::USAGE_DYNAMIC), "Buffer usage value mismatch");
static_assert_cpp98(int(RenderBufferUsage_SoftwareProcessing) == int(DX8VertexBufferClass::USAGE_SOFTWAREPROCESSING), "Buffer usage value mismatch");
static_assert_cpp98(int(RenderBufferUsage_NPatches) == int(DX8VertexBufferClass::USAGE_NPATCHES), "Buffer usage value mismatch");
static_assert_cpp98(int(RenderBufferUsage_Points) == int(DX8VertexBufferClass::USAGE_POINTS), "Buffer usage value mismatch");
static_assert_cpp98(int(RenderBufferUsage_Dynamic) == int(DX8IndexBufferClass::USAGE_DYNAMIC), "Buffer usage value mismatch");
static_assert_cpp98(int(RenderBufferUsage_SoftwareProcessing) == int(DX8IndexBufferClass::USAGE_SOFTWAREPROCESSING), "Buffer usage value mismatch");
static_assert_cpp98(int(RenderBufferUsage_NPatches) == int(DX8IndexBufferClass::USAGE_NPATCHES), "Buffer usage value mismatch");
static_assert_cpp98(int(RENDER_LOCK_NOSYSLOCK) == int(D3DLOCK_NOSYSLOCK), "Lock flag value mismatch");

static D3DPOOL To_D3D_Pool(RenderPool pool)
{
    switch (pool)
    {
    case RenderPool_Default:
        return D3DPOOL_DEFAULT;
    case RenderPool_Managed:
        return D3DPOOL_MANAGED;
    case RenderPool_SystemMemory:
        return D3DPOOL_SYSTEMMEM;
    }
    WWASSERT(0);
    return D3DPOOL_DEFAULT;
}

static RECT To_RECT(const RenderRect & rect)
{
    RECT result;
    result.left = rect.left;
    result.top = rect.top;
    result.right = rect.right;
    result.bottom = rect.bottom;
    return result;
}

static void To_Description(const D3DSURFACE_DESC & desc, RenderImageDescription & description)
{
    description.format = D3DFormat_To_WW3DFormat(desc.Format);
    description.depth_format = D3DFormat_To_WW3DZFormat(desc.Format);
    description.width = desc.Width;
    description.height = desc.Height;
    description.depth = 1;
    description.size = desc.Size;
}

static void To_Locked_Image(const D3DLOCKED_RECT & rect, RenderLockedImage & image)
{
    image.bits = rect.pBits;
    image.pitch = rect.Pitch;
    image.slice_pitch = 0;
}

static IDirect3DTexture8 * As_Texture(IDirect3DBaseTexture8 * texture)
{
    return static_cast<IDirect3DTexture8 *>(texture);
}

static IDirect3DCubeTexture8 * As_Cube_Texture(IDirect3DBaseTexture8 * texture)
{
    return static_cast<IDirect3DCubeTexture8 *>(texture);
}

static IDirect3DVolumeTexture8 * As_Volume_Texture(IDirect3DBaseTexture8 * texture)
{
    return static_cast<IDirect3DVolumeTexture8 *>(texture);
}

static DWORD To_D3D_Usage(RenderBufferUsage usage)
{
    DWORD usage_flags =
        D3DUSAGE_WRITEONLY |
        ((usage & RenderBufferUsage_Dynamic) ? D3DUSAGE_DYNAMIC : 0) |
        ((usage & RenderBufferUsage_NPatches) ? D3DUSAGE_NPATCHES : 0) |
        ((usage & RenderBufferUsage_Points) ? D3DUSAGE_POINTS : 0) |
        ((usage & RenderBufferUsage_SoftwareProcessing) ? D3DUSAGE_SOFTWAREPROCESSING : 0);
    if (!DX8Wrapper::Get_Current_Caps()->Support_TnL())
    {
        usage_flags |= D3DUSAGE_SOFTWAREPROCESSING;
    }
    return usage_flags;
}

static void Release_Old_Assets()
{
    // Free all textures that haven't been used in the last 5 seconds
    TextureClass::Invalidate_Old_Unused_Textures(5000);

    // Invalidate the mesh cache
    WW3D::_Invalidate_Mesh_Cache();
}

IDirect3DVertexBuffer8 * RenderResources::Create_Vertex_Buffer(unsigned size, unsigned vertex_format, RenderBufferUsage usage)
{
    DX8_THREAD_ASSERT();
    const DWORD usage_flags = To_D3D_Usage(usage);
    const D3DPOOL pool = (usage & RenderBufferUsage_Dynamic) ? D3DPOOL_DEFAULT : D3DPOOL_MANAGED;

    IDirect3DVertexBuffer8 * buffer = nullptr;
    HRESULT ret = DX8Wrapper::_Get_D3D_Device8()->CreateVertexBuffer(size, usage_flags, vertex_format, pool, &buffer);
    if (SUCCEEDED(ret))
    {
        return buffer;
    }

    WWDEBUG_SAY(("Vertex buffer creation failed, trying to release assets..."));
    Release_Old_Assets();

    //@todo: Find some way to invalidate the textures too
    DX8Wrapper::_Get_D3D_Device8()->ResourceManagerDiscardBytes(0);

    // Try again...
    ret = DX8Wrapper::_Get_D3D_Device8()->CreateVertexBuffer(size, usage_flags, vertex_format, pool, &buffer);
    if (SUCCEEDED(ret))
    {
        WWDEBUG_SAY(("...Vertex buffer creation successful"));
    }

    // If it still fails it is fatal
    DX8_ErrorCode(ret);
    return buffer;
}

void * RenderResources::Lock_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer, unsigned offset, unsigned size, unsigned flags)
{
    DX8_THREAD_ASSERT();
    DX8_Assert();
    unsigned char * data = nullptr;
    DX8_ErrorCode(buffer->Lock(offset, size, &data, flags));
    return data;
}

void RenderResources::Unlock_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer)
{
    DX8_THREAD_ASSERT();
    DX8_Assert();
    DX8_ErrorCode(buffer->Unlock());
}

void RenderResources::Release_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer)
{
    buffer->Release();
}

IDirect3DIndexBuffer8 * RenderResources::Create_Index_Buffer(unsigned size, RenderBufferUsage usage)
{
    DX8_THREAD_ASSERT();
    const DWORD usage_flags = To_D3D_Usage(usage);
    const D3DPOOL pool = (usage & RenderBufferUsage_Dynamic) ? D3DPOOL_DEFAULT : D3DPOOL_MANAGED;

    IDirect3DIndexBuffer8 * buffer = nullptr;
    HRESULT ret = DX8Wrapper::_Get_D3D_Device8()->CreateIndexBuffer(size, usage_flags, D3DFMT_INDEX16, pool, &buffer);
    if (SUCCEEDED(ret))
    {
        return buffer;
    }

    WWDEBUG_SAY(("Index buffer creation failed, trying to release assets..."));
    Release_Old_Assets();

    // Try again...
    ret = DX8Wrapper::_Get_D3D_Device8()->CreateIndexBuffer(size, usage_flags, D3DFMT_INDEX16, pool, &buffer);
    if (SUCCEEDED(ret))
    {
        WWDEBUG_SAY(("...Index buffer creation successful"));
    }

    // If it still fails it is fatal
    DX8_ErrorCode(ret);
    return buffer;
}

void * RenderResources::Lock_Index_Buffer(IDirect3DIndexBuffer8 * buffer, unsigned offset, unsigned size, unsigned flags)
{
    DX8_THREAD_ASSERT();
    DX8_Assert();
    unsigned char * data = nullptr;
    DX8_ErrorCode(buffer->Lock(offset, size, &data, flags));
    return data;
}

void RenderResources::Unlock_Index_Buffer(IDirect3DIndexBuffer8 * buffer)
{
    DX8_THREAD_ASSERT();
    DX8_Assert();
    DX8_ErrorCode(buffer->Unlock());
}

void RenderResources::Release_Index_Buffer(IDirect3DIndexBuffer8 * buffer)
{
    buffer->Release();
}

IDirect3DBaseTexture8 * RenderResources::Create_Texture(unsigned width, unsigned height, WW3DFormat format, MipCountType mip_level_count, RenderPool pool, bool render_target)
{
    return DX8Wrapper::_Create_DX8_Texture(width, height, format, mip_level_count, To_D3D_Pool(pool), render_target);
}

IDirect3DBaseTexture8 * RenderResources::Create_Texture_From_Surface(IDirect3DSurface8 * surface, MipCountType mip_level_count)
{
    return DX8Wrapper::_Create_DX8_Texture(surface, mip_level_count);
}

IDirect3DBaseTexture8 * RenderResources::Create_Depth_Texture(unsigned width, unsigned height, WW3DZFormat format, MipCountType mip_level_count, RenderPool pool)
{
    return DX8Wrapper::_Create_DX8_ZTexture(width, height, format, mip_level_count, To_D3D_Pool(pool));
}

IDirect3DBaseTexture8 * RenderResources::Create_Cube_Texture(unsigned width, unsigned height, WW3DFormat format, MipCountType mip_level_count, RenderPool pool, bool render_target)
{
    return DX8Wrapper::_Create_DX8_Cube_Texture(width, height, format, mip_level_count, To_D3D_Pool(pool), render_target);
}

IDirect3DBaseTexture8 * RenderResources::Create_Volume_Texture(unsigned width, unsigned height, unsigned depth, WW3DFormat format, MipCountType mip_level_count, RenderPool pool)
{
    return DX8Wrapper::_Create_DX8_Volume_Texture(width, height, depth, format, mip_level_count, To_D3D_Pool(pool));
}

void RenderResources::Add_Texture_Ref(IDirect3DBaseTexture8 * texture)
{
    texture->AddRef();
}

void RenderResources::Release_Texture(IDirect3DBaseTexture8 * texture)
{
    texture->Release();
}

unsigned RenderResources::Get_Texture_Priority(IDirect3DBaseTexture8 * texture)
{
    return texture->GetPriority();
}

unsigned RenderResources::Set_Texture_Priority(IDirect3DBaseTexture8 * texture, unsigned priority)
{
    return texture->SetPriority(priority);
}

unsigned RenderResources::Get_Texture_Level_Count(IDirect3DBaseTexture8 * texture)
{
    return texture->GetLevelCount();
}

void RenderResources::Set_Texture_First_Level(IDirect3DBaseTexture8 * texture, unsigned level)
{
    As_Texture(texture)->SetLOD(level);
}

void RenderResources::Get_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description)
{
    D3DSURFACE_DESC desc;
    ::ZeroMemory(&desc, sizeof(desc));
    DX8_ErrorCode(As_Texture(texture)->GetLevelDesc(level, &desc));
    To_Description(desc, description);
}

void RenderResources::Lock_Texture(IDirect3DBaseTexture8 * texture, unsigned level, RenderLockedImage & image)
{
    D3DLOCKED_RECT locked_rect;
    ::ZeroMemory(&locked_rect, sizeof(locked_rect));
    DX8_ErrorCode(As_Texture(texture)->LockRect(level, &locked_rect, nullptr, 0));
    To_Locked_Image(locked_rect, image);
}

void RenderResources::Unlock_Texture(IDirect3DBaseTexture8 * texture, unsigned level)
{
    DX8_ErrorCode(As_Texture(texture)->UnlockRect(level));
}

void RenderResources::Generate_Texture_Levels(IDirect3DBaseTexture8 * texture)
{
    DX8_ErrorCode(D3DXFilterTexture(As_Texture(texture), nullptr, 0, D3DX_FILTER_BOX));
}

IDirect3DSurface8 * RenderResources::Get_Texture_Surface(IDirect3DBaseTexture8 * texture, unsigned level)
{
    IDirect3DSurface8 * surface = nullptr;
    DX8_ErrorCode(As_Texture(texture)->GetSurfaceLevel(level, &surface));
    return surface;
}

void RenderResources::Get_Cube_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description)
{
    D3DSURFACE_DESC desc;
    ::ZeroMemory(&desc, sizeof(desc));
    DX8_ErrorCode(As_Cube_Texture(texture)->GetLevelDesc(level, &desc));
    To_Description(desc, description);
}

void RenderResources::Lock_Cube_Texture(IDirect3DBaseTexture8 * texture, unsigned face, unsigned level, RenderLockedImage & image)
{
    D3DLOCKED_RECT locked_rect;
    ::ZeroMemory(&locked_rect, sizeof(locked_rect));
    DX8_ErrorCode(As_Cube_Texture(texture)->LockRect((D3DCUBEMAP_FACES)face, level, &locked_rect, nullptr, 0));
    To_Locked_Image(locked_rect, image);
}

void RenderResources::Unlock_Cube_Texture(IDirect3DBaseTexture8 * texture, unsigned face, unsigned level)
{
    DX8_ErrorCode(As_Cube_Texture(texture)->UnlockRect((D3DCUBEMAP_FACES)face, level));
}

void RenderResources::Get_Volume_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description)
{
    D3DVOLUME_DESC desc;
    ::ZeroMemory(&desc, sizeof(desc));
    DX8_ErrorCode(As_Volume_Texture(texture)->GetLevelDesc(level, &desc));
    description.format = D3DFormat_To_WW3DFormat(desc.Format);
    description.depth_format = WW3D_ZFORMAT_UNKNOWN;
    description.width = desc.Width;
    description.height = desc.Height;
    description.depth = desc.Depth;
    description.size = desc.Size;
}

void RenderResources::Lock_Volume_Texture(IDirect3DBaseTexture8 * texture, unsigned level, RenderLockedImage & image)
{
    D3DLOCKED_BOX locked_box;
    ::ZeroMemory(&locked_box, sizeof(locked_box));
    DX8_ErrorCode(As_Volume_Texture(texture)->LockBox(level, &locked_box, nullptr, 0));
    image.bits = locked_box.pBits;
    image.pitch = locked_box.RowPitch;
    image.slice_pitch = locked_box.SlicePitch;
}

void RenderResources::Unlock_Volume_Texture(IDirect3DBaseTexture8 * texture, unsigned level)
{
    DX8_ErrorCode(As_Volume_Texture(texture)->UnlockBox(level));
}

IDirect3DSurface8 * RenderResources::Create_Surface(unsigned width, unsigned height, WW3DFormat format)
{
    return DX8Wrapper::_Create_DX8_Surface(width, height, format);
}

void RenderResources::Add_Surface_Ref(IDirect3DSurface8 * surface)
{
    surface->AddRef();
}

void RenderResources::Release_Surface(IDirect3DSurface8 * surface)
{
    surface->Release();
}

void RenderResources::Get_Surface_Description(IDirect3DSurface8 * surface, RenderImageDescription & description)
{
    D3DSURFACE_DESC desc;
    ::ZeroMemory(&desc, sizeof(desc));
    DX8_ErrorCode(surface->GetDesc(&desc));
    To_Description(desc, description);
}

void RenderResources::Lock_Surface(IDirect3DSurface8 * surface, const RenderRect * rect, bool read_only, RenderLockedImage & image)
{
    D3DLOCKED_RECT locked_rect;
    ::ZeroMemory(&locked_rect, sizeof(locked_rect));
    RECT d3d_rect;
    if (rect != nullptr)
    {
        d3d_rect = To_RECT(*rect);
    }
    DX8_ErrorCode(surface->LockRect(&locked_rect, (rect != nullptr) ? &d3d_rect : nullptr, read_only ? D3DLOCK_READONLY : 0));
    To_Locked_Image(locked_rect, image);
}

void RenderResources::Unlock_Surface(IDirect3DSurface8 * surface)
{
    DX8_ErrorCode(surface->UnlockRect());
}

void RenderResources::Copy_Surface(IDirect3DSurface8 * source, const RenderRect * source_rect, IDirect3DSurface8 * destination, int destination_x, int destination_y)
{
    if (source_rect == nullptr)
    {
        WWASSERT(destination_x == 0 && destination_y == 0);
        DX8Wrapper::_Copy_DX8_Rects(source, nullptr, 0, destination, nullptr);
        return;
    }

    const RECT rect = To_RECT(*source_rect);
    POINT point;
    point.x = destination_x;
    point.y = destination_y;
    DX8Wrapper::_Copy_DX8_Rects(source, &rect, 1, destination, &point);
}

void RenderResources::Convert_Surface(IDirect3DSurface8 * source, const RenderRect & source_rect, IDirect3DSurface8 * destination, const RenderRect & destination_rect, bool filter)
{
    const RECT src = To_RECT(source_rect);
    const RECT dest = To_RECT(destination_rect);
    DX8_ErrorCode(D3DXLoadSurfaceFromSurface(destination, nullptr, &dest, source, nullptr, &src, filter ? D3DX_FILTER_TRIANGLE : D3DX_FILTER_NONE, 0));
}
