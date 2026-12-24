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

// Static interface for the memory objects of the graphics device: vertex and index buffers, textures and
// surfaces. The build links exactly one implementation, next to the matching implementation of Renderer.h.
//
// The IDirect3D types are names only here. Shared code keeps pointers to them, but only the implementation
// knows what they point to. Textures and surfaces are reference counted, and every function that returns one
// gives the caller a reference to release. All functions must be called from the main thread.

#pragma once

#include "WW3D2/texturefilter.h"
#include "WW3D2/ww3dformat.h"

struct IDirect3DBaseTexture8;
struct IDirect3DIndexBuffer8;
struct IDirect3DSurface8;
struct IDirect3DVertexBuffer8;

// The values are the same as in DX8VertexBufferClass::UsageType and DX8IndexBufferClass::UsageType.
typedef unsigned int RenderBufferUsage;
enum RenderBufferUsage_ CPP_11(: RenderBufferUsage)
{
    RenderBufferUsage_Default = 0,
    RenderBufferUsage_Dynamic = 1 << 0,
    RenderBufferUsage_SoftwareProcessing = 1 << 1,
    RenderBufferUsage_NPatches = 1 << 2,
    RenderBufferUsage_Points = 1 << 3 // For Renderer::Draw_Point_Sprites. Only for vertex buffers.
};

enum RenderPool
{
    RenderPool_Default, // Lives on the device and is lost when the device is reset.
    RenderPool_Managed, // Survives a device reset.
    RenderPool_SystemMemory // Not usable for drawing.
};

struct RenderRect
{
    int left;
    int top;
    int right;
    int bottom;
};

struct RenderLockedImage
{
    void * bits; // Null when the lock failed.
    int pitch; // Bytes from one row to the next.
    int slice_pitch; // Bytes from one slice to the next in a volume texture.
};

struct RenderImageDescription
{
    WW3DFormat format;
    WW3DZFormat depth_format; // The format of a depth texture.
    unsigned width;
    unsigned height;
    unsigned depth; // 1 for everything but volume textures.
    unsigned size; // In bytes.
};

class RenderResources
{
public:
    // Running out of memory releases old assets and tries again. A second failure is fatal.
    static IDirect3DVertexBuffer8 * Create_Vertex_Buffer(unsigned size, unsigned vertex_format, RenderBufferUsage usage);
    // The flags are RenderLockFlags. A size of 0 locks the whole buffer.
    static void * Lock_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer, unsigned offset, unsigned size, unsigned flags);
    static void Unlock_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer);
    static void Release_Vertex_Buffer(IDirect3DVertexBuffer8 * buffer);

    // As above, for a buffer of 16 bit indices.
    static IDirect3DIndexBuffer8 * Create_Index_Buffer(unsigned size, RenderBufferUsage usage);
    static void * Lock_Index_Buffer(IDirect3DIndexBuffer8 * buffer, unsigned offset, unsigned size, unsigned flags);
    static void Unlock_Index_Buffer(IDirect3DIndexBuffer8 * buffer);
    static void Release_Index_Buffer(IDirect3DIndexBuffer8 * buffer);

    // These return null when the texture cannot be created. The device can choose another format, size or
    // level count than asked for.
    static IDirect3DBaseTexture8 * Create_Texture(unsigned width, unsigned height, WW3DFormat format, MipCountType mip_level_count,
                                                  RenderPool pool = RenderPool_Managed, bool render_target = false);
    static IDirect3DBaseTexture8 * Create_Texture_From_Surface(IDirect3DSurface8 * surface, MipCountType mip_level_count);
    static IDirect3DBaseTexture8 * Create_Depth_Texture(unsigned width, unsigned height, WW3DZFormat format, MipCountType mip_level_count, RenderPool pool);
    static IDirect3DBaseTexture8 * Create_Cube_Texture(unsigned width, unsigned height, WW3DFormat format, MipCountType mip_level_count,
                                                       RenderPool pool = RenderPool_Managed, bool render_target = false);
    static IDirect3DBaseTexture8 * Create_Volume_Texture(unsigned width, unsigned height, unsigned depth, WW3DFormat format, MipCountType mip_level_count,
                                                         RenderPool pool = RenderPool_Managed);

    static void Add_Texture_Ref(IDirect3DBaseTexture8 * texture);
    static void Release_Texture(IDirect3DBaseTexture8 * texture);
    static unsigned Get_Texture_Priority(IDirect3DBaseTexture8 * texture);
    static unsigned Set_Texture_Priority(IDirect3DBaseTexture8 * texture, unsigned priority);
    static unsigned Get_Texture_Level_Count(IDirect3DBaseTexture8 * texture);
    // Draws with the given level as the largest one. The larger levels keep their pixels.
    static void Set_Texture_First_Level(IDirect3DBaseTexture8 * texture, unsigned level);

    // Each kind of texture has its own functions. Calling the wrong kind is an error.
    static void Get_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description);
    static void Lock_Texture(IDirect3DBaseTexture8 * texture, unsigned level, RenderLockedImage & image);
    static void Unlock_Texture(IDirect3DBaseTexture8 * texture, unsigned level);
    // Makes every level from the one before it, by averaging blocks of 2x2 pixels. Compressed formats are not supported.
    static void Generate_Texture_Levels(IDirect3DBaseTexture8 * texture);
    static IDirect3DSurface8 * Get_Texture_Surface(IDirect3DBaseTexture8 * texture, unsigned level);

    static void Get_Cube_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description);
    static void Lock_Cube_Texture(IDirect3DBaseTexture8 * texture, unsigned face, unsigned level, RenderLockedImage & image);
    static void Unlock_Cube_Texture(IDirect3DBaseTexture8 * texture, unsigned face, unsigned level);

    static void Get_Volume_Texture_Description(IDirect3DBaseTexture8 * texture, unsigned level, RenderImageDescription & description);
    static void Lock_Volume_Texture(IDirect3DBaseTexture8 * texture, unsigned level, RenderLockedImage & image);
    static void Unlock_Volume_Texture(IDirect3DBaseTexture8 * texture, unsigned level);

    static IDirect3DSurface8 * Create_Surface(unsigned width, unsigned height, WW3DFormat format);
    static void Add_Surface_Ref(IDirect3DSurface8 * surface);
    static void Release_Surface(IDirect3DSurface8 * surface);
    static void Get_Surface_Description(IDirect3DSurface8 * surface, RenderImageDescription & description);
    // Locks the whole surface when there is no rectangle.
    static void Lock_Surface(IDirect3DSurface8 * surface, const RenderRect * rect, bool read_only, RenderLockedImage & image);
    static void Unlock_Surface(IDirect3DSurface8 * surface);

    // Copies pixels between surfaces of the same format. No rectangle copies the whole surface to the same place.
    static void Copy_Surface(IDirect3DSurface8 * source, const RenderRect * source_rect, IDirect3DSurface8 * destination, int destination_x, int destination_y);
    // Copies pixels between surfaces of any format and size. The filter smooths the image when the size differs.
    static void Convert_Surface(IDirect3DSurface8 * source, const RenderRect & source_rect, IDirect3DSurface8 * destination, const RenderRect & destination_rect, bool filter);
};
