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

// TheSuperHackers @refactor bobtista 08/10/2026 Static rendering interface so WW3D2
// rendering can be re-targeted to other backends. The build links exactly one
// backend, and that backend defines the methods below. The DX8 backend is the
// reference implementation.

#pragma once

#include "WW3D2/ww3dformat.h"

// Forward declarations keep this header includable without pulling in the full
// WW3D2 header graph. All W3D classes below are passed by pointer or reference.

class DX8_CleanupHook;
class DynamicIBAccessClass;
class DynamicVBAccessClass;
class DX8IndexBufferClass;
class DX8VertexBufferClass;
class IndexBufferClass;
class LightClass;
class LightEnvironmentClass;
class Matrix3D;
class Matrix4x4;
class RenderDeviceDescClass;
class ShaderClass;
class SurfaceClass;
class TextureBaseClass;
class TextureClass;
class Vector3;
class VertexBufferClass;
class VertexMaterialClass;
class ZTextureClass;

struct RenderLightState;
struct RenderStateStruct;

struct RenderViewport
{
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    float min_z;
    float max_z;
};

enum RenderDeviceStatus
{
    RenderDeviceStatus_None, // There is no device, for example in headless mode.
    RenderDeviceStatus_Ready,
    RenderDeviceStatus_NotReady // The device was lost and must be reset before it can draw.
};

struct RenderTextureLimits
{
    unsigned max_width;
    unsigned max_height;
    unsigned max_volume_extent;
    unsigned max_aspect_ratio; // 0 means no limit.
};

enum RenderTransform
{
    RenderTransform_World,
    RenderTransform_View,
    RenderTransform_Projection
};

struct RenderMaterialState
{
    float diffuse[4];
    float ambient[4];
    float specular[4];
    float emissive[4];
    float power;
};

// The values are part of the checksum of a vertex material.
enum RenderMaterialColorSource
{
    RenderMaterialColorSource_Material = 0,
    RenderMaterialColorSource_Color1 = 1,
    RenderMaterialColorSource_Color2 = 2
};

// Which triangles are not drawn, by the order of their corners on the screen.
enum RenderCullMode
{
    RenderCullMode_None,
    RenderCullMode_Clockwise,
    RenderCullMode_CounterClockwise
};

enum RenderFillMode
{
    RenderFillMode_Point,
    RenderFillMode_Wireframe,
    RenderFillMode_Solid
};

typedef unsigned int RenderColorWriteMask;
enum RenderColorWriteMask_ CPP_11(: RenderColorWriteMask)
{
    RenderColorWrite_None = 0,
    RenderColorWrite_Red = 1 << 0,
    RenderColorWrite_Green = 1 << 1,
    RenderColorWrite_Blue = 1 << 2,
    RenderColorWrite_Alpha = 1 << 3,
    RenderColorWrite_RGB = RenderColorWrite_Red | RenderColorWrite_Green | RenderColorWrite_Blue
};

enum RenderTexcoordSource
{
    RenderTexcoordSource_MeshUV,
    RenderTexcoordSource_CameraSpaceNormal,
    RenderTexcoordSource_CameraSpacePosition,
    RenderTexcoordSource_CameraSpaceReflection
};

// How a texture stage combines its two arguments.
enum RenderStageOp
{
    RenderStageOp_Disable, // For the color, this also turns off all later stages.
    RenderStageOp_SelectArg1,
    RenderStageOp_SelectArg2,
    RenderStageOp_Modulate,
    RenderStageOp_Add,
    RenderStageOp_BlendCurrentAlpha // Mixes both by the alpha of the previous stage, where 1 is all of the first.
};

enum RenderStageArg
{
    RenderStageArg_Current, // The result of the previous stage. In stage 0 this is the diffuse color.
    RenderStageArg_Diffuse,
    RenderStageArg_DiffuseAlpha, // The alpha of the diffuse color in all channels.
    RenderStageArg_Texture
};

enum RenderCompare
{
    RenderCompare_Never,
    RenderCompare_Less,
    RenderCompare_Equal,
    RenderCompare_LessEqual,
    RenderCompare_Greater,
    RenderCompare_NotEqual,
    RenderCompare_GreaterEqual,
    RenderCompare_Always
};

enum RenderBlend
{
    RenderBlend_Zero,
    RenderBlend_One,
    RenderBlend_SrcColor,
    RenderBlend_InvSrcColor,
    RenderBlend_SrcAlpha,
    RenderBlend_InvSrcAlpha,
    RenderBlend_DestAlpha,
    RenderBlend_InvDestAlpha,
    RenderBlend_DestColor,
    RenderBlend_InvDestColor,
    RenderBlend_SrcAlphaSat
};

enum RenderBlendOp
{
    RenderBlendOp_Add,
    RenderBlendOp_Subtract,
    RenderBlendOp_RevSubtract,
    RenderBlendOp_Min,
    RenderBlendOp_Max
};

enum RenderTextureFilterCapability
{
    RenderTextureFilterCapability_MinLinear,
    RenderTextureFilterCapability_MagLinear,
    RenderTextureFilterCapability_MipLinear,
    RenderTextureFilterCapability_MinAnisotropic,
    RenderTextureFilterCapability_MagAnisotropic
};

enum RenderTextureFilter
{
    RenderTextureFilter_None,
    RenderTextureFilter_Point,
    RenderTextureFilter_Linear,
    RenderTextureFilter_Anisotropic
};

enum RenderTextureAddress
{
    RenderTextureAddress_Wrap,
    RenderTextureAddress_Clamp
};

enum RenderStencilOp
{
    RenderStencilOp_Keep,
    RenderStencilOp_Zero,
    RenderStencilOp_Replace,
    RenderStencilOp_IncrementSaturate,
    RenderStencilOp_DecrementSaturate,
    RenderStencilOp_Invert,
    RenderStencilOp_Increment,
    RenderStencilOp_Decrement
};

// Flags for locking a dynamic vertex or index buffer. The DX8 backend passes them to Direct3D
// unchanged, and DX8Backend.cpp checks that they have the same values there.
enum RenderLockFlags
{
    RENDER_LOCK_NOSYSLOCK = 0x0800, // Other programs keep running during a long lock.
    RENDER_LOCK_NOOVERWRITE = 0x1000, // The caller only writes to parts that are not used for drawing yet.
    RENDER_LOCK_DISCARD = 0x2000 // The caller does not need the old content.
};

// A vertex in pixels of the render target, with a color in ARGB format.
struct RenderScreenVertex
{
    float x;
    float y;
    float z;
    float rhw;
    unsigned int color;

    void Set(float x_, float y_, float z_, float rhw_, unsigned int color_)
    {
        x = x_;
        y = y_;
        z = z_;
        rhw = rhw_;
        color = color_;
    }
};

// As above, with coordinates for the textures of stage 0 and 1.
struct RenderScreenTexturedVertex
{
    float x;
    float y;
    float z;
    float rhw;
    unsigned int color;
    struct
    {
        float u;
        float v;
    } uv[2];
};

// The interface holds only the methods that callers route through. The rest of
// the DX8Wrapper API is called directly.

class Renderer
{
public:
    // Initialized in WW3D::Init and shut down in WW3D::Shutdown.
    static bool Init(void * window, bool lite);
    static void Shutdown();
    static bool Is_Initialized();
    // Only the thread that called Init may use the device.
    static bool Is_Render_Thread();

    static RenderDeviceStatus Get_Device_Status();
    // Call before a frame. Returns false when the device was lost and nothing can be drawn. When a lost device is
    // available again, this resets it.
    static bool Recover_Device();
    // The hook is told to release its resources before a device reset and to create them again after it.
    static void Set_Cleanup_Hook(DX8_CleanupHook * hook);

    // True when the graphics API runs with its own error checks, which cost speed.
    static bool Is_Debug_Runtime();

    static int Get_Render_Device_Count();
    static int Get_Render_Device();
    static const char * Get_Render_Device_Name(int device_index);
    // A device_index of -1 is the current device.
    static const RenderDeviceDescClass & Get_Render_Device_Desc(int device_index);

    // These create or change the device. A value of -1 keeps the current value.
    static bool Set_Any_Render_Device();
    static bool Set_Next_Render_Device();
    static bool Set_Render_Device(const char * device_name, int width, int height, int bits, int windowed, bool resize_window);
    static bool Set_Render_Device(int device, int width, int height, int bits, int windowed, bool resize_window, bool reset_device, bool restore_assets);
    static bool Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window);
    static bool Toggle_Windowed();

    // The device settings of the user, stored under the given key.
    static bool Save_Render_Device_Settings(const char * sub_key);
    static bool Save_Render_Device_Settings(const char * sub_key, int device, int width, int height, int depth, bool windowed, int texture_depth);
    static bool Load_Render_Device_Settings(const char * sub_key, bool resize_window);
    static bool Load_Render_Device_Settings(const char * sub_key, char * device, int device_len, int & width, int & height, int & depth, int & windowed, int & texture_depth);

    static void Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed);
    static void Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed);
    static int Get_Device_Resolution_Width();
    static int Get_Device_Resolution_Height();
    static bool Is_Windowed();
    static int Get_Texture_Bitdepth();
    static void Set_Texture_Bitdepth(int bitdepth);
    static int Get_Swap_Interval();
    static void Set_Swap_Interval(int swap);
    // Samples per pixel. 1 is no anti-aliasing. Takes effect when the device is created or reset.
    static int Get_Multisample_Count();
    static void Set_Multisample_Count(int count);
    static bool Has_Stencil();
    static WW3DFormat Get_Back_Buffer_Format();
    // Returns a reference that the caller releases, or null.
    static SurfaceClass * Get_Back_Buffer();
    // Copies the picture of the screen, as far as it is drawn, to a render target texture of the same size and format.
    // The alpha of the copy is undefined. Returns false when the copy is not possible.
    static bool Copy_Back_Buffer(TextureClass * texture);

    static bool Supports_Texture_Format(WW3DFormat format);
    static bool Supports_DXTC();
    static bool Supports_Dot3();
    static bool Supports_Point_Sprites();
    static bool Supports_NPatches();
    static bool Supports_Bump_Envmap();
    static bool Supports_Bump_Envmap_Luminance();
    static bool Supports_ZBias();
    static bool Supports_Color_Write_Mask();
    static int Get_Max_Textures_Per_Pass();
    static void Get_Texture_Limits(RenderTextureLimits & limits);
    static bool Supports_Texture_Filter(RenderTextureFilterCapability capability);

    // The counters of the backend for one frame.
    static void Begin_Statistics();
    static void End_Statistics();

    static void Set_Gamma(float gamma, float bright, float contrast, bool calibrate = true, bool uselimit = true);

    static void Begin_Scene();
    static void End_Scene(bool flip_frame = true);
    static void Flip_To_Primary();
    static void Clear(bool clear_color, bool clear_z_stencil,
                      const Vector3 & color,
                      float dest_alpha = 0.0f, float z = 1.0f, unsigned int stencil = 0);
    static void Set_Viewport(const RenderViewport & viewport);
    static void Invalidate_Cached_Render_States();

    // Creates a square texture that can be drawn to. The device may choose another size. Without a format it has that of
    // the screen. Returns a reference that the caller releases, or null when the format is not supported.
    static TextureClass * Create_Render_Target(int width, int height, WW3DFormat format = WW3D_FORMAT_UNKNOWN);
    // The viewport becomes the whole texture. Without a ztexture the content of the depth buffer is undefined.
    static void Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * ztexture = nullptr);
    static void Set_Default_Render_Target();
    static bool Is_Render_To_Texture();
    // For effects on the whole picture: a render target texture of the size and format of the screen. Returns a reference
    // that the caller releases, or null when the device cannot draw to one with the depth buffer of the screen.
    static TextureClass * Create_Screen_Render_Target();
    // Draws to such a texture in place of the screen, with the depth buffer of the screen. The picture that the texture
    // holds stays. Null is the screen. The viewport becomes the whole target. Is_Render_To_Texture does not report this.
    static bool Set_Screen_Render_Target(TextureClass * texture);

    static void Set_Shader(const ShaderClass & shader);
    static void Set_Material(const VertexMaterialClass * material);
    static void Apply_Material_State(const RenderMaterialState & material);
    static void Set_Material_Color_Source(RenderMaterialColorSource ambient_source, RenderMaterialColorSource diffuse_source, RenderMaterialColorSource emissive_source);
    static void Set_Texture(unsigned stage, TextureBaseClass * texture);
    // Changes the texture on the device at once, unless it is set already. TextureBaseClass::Apply uses this.
    static void Apply_Texture(unsigned stage, TextureBaseClass * texture);
    // As above, but does not remember the texture. The caller restores the previous one.
    static void Bind_Texture_Raw(unsigned int stage, TextureBaseClass * texture);
    static void Apply_Render_State_Changes();
    // Copy the complete draw state, to draw with it later. The copy holds references to its resources.
    static void Get_Render_State(RenderStateStruct & state);
    static void Set_Render_State(const RenderStateStruct & state);
    // Drops the references that the current draw state holds.
    static void Release_Render_State();
    static void Set_Lighting_Enable(bool enable);
    static void Set_Specular_Enable(bool enable);
    // Scales normals to length 1 after the world transform. Necessary for scaled objects.
    static void Set_Normalize_Normals_Enable(bool enable);

    // Set_Depth_Compare, Set_Depth_Test_Enable and Set_Depth_Write_Enable override the depth state
    // of the applied shader. The shader state cache does not track the override, so the caller
    // restores the previous depth state.
    static void Set_Depth_Compare(RenderCompare compare);
    static void Set_Depth_Test_Enable(bool enable);
    static void Set_Depth_Write_Enable(bool enable);

    // Moves pixels closer to the viewer in the depth test. 0 is the default, 16 the most.
    static void Set_Z_Bias(unsigned bias);

    static void Set_Fill_Mode(RenderFillMode mode);
    // Overrides the cull mode of the applied shader, so the caller invalidates the shader after drawing.
    static void Set_Cull_Mode(RenderCullMode mode);
    // The cull mode of the device, so call Apply_Render_State_Changes first to get that of the current shader.
    static RenderCullMode Get_Cull_Mode();
    static void Set_Color_Write_Mask(RenderColorWriteMask mask);
    static RenderColorWriteMask Get_Color_Write_Mask();
    static void Set_Alpha_Blend_Enable(bool enable);
    static void Set_Blend_Factors(RenderBlend src, RenderBlend dest);
    static void Set_Blend_Op(RenderBlendOp op);

    static void Set_Stencil_Enable(bool enable);
    static void Set_Stencil_Compare(RenderCompare compare);
    static void Set_Stencil_Ref(unsigned ref);
    static void Set_Stencil_Mask(unsigned mask);
    static void Set_Stencil_Write_Mask(unsigned mask);
    static void Set_Stencil_Fail_Op(RenderStencilOp op);
    static void Set_Stencil_ZFail_Op(RenderStencilOp op);
    static void Set_Stencil_Pass_Op(RenderStencilOp op);

    static void Set_Alpha_Test_Enable(bool enable);
    static void Set_Alpha_Test_Compare(RenderCompare compare);
    static void Set_Alpha_Test_Reference(unsigned ref);

    // While disabled, draw calls apply their state but draw no triangles.
    static void Set_Triangle_Draw_Enable(bool enable);
    static bool Is_Triangle_Draw_Enabled();

    // Returns null when the buffer cannot be locked. Every successful lock needs an unlock.
    static void * Lock_Vertices(DX8VertexBufferClass * vb, unsigned start_vertex, unsigned vertex_count, RenderLockFlags flags);
    static void Unlock_Vertices(DX8VertexBufferClass * vb);
    static unsigned short * Lock_Indices(DX8IndexBufferClass * ib, unsigned start_index, unsigned index_count, RenderLockFlags flags);
    static void Unlock_Indices(DX8IndexBufferClass * ib);

    static void Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream = 0);
    static void Set_Vertex_Buffer(const DynamicVBAccessClass & vba);
    static void Set_Index_Buffer(const IndexBufferClass * ib, unsigned int index_base_offset);
    static void Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned int index_base_offset);
    static void Set_Index_Buffer_Index_Offset(unsigned offset);

    static void Draw_Triangles(unsigned int buffer_type, unsigned int start_index, unsigned int polygon_count,
                               unsigned int min_vertex_index, unsigned int vertex_count);
    static void Draw_Triangles(unsigned int start_index, unsigned int polygon_count,
                               unsigned int min_vertex_index, unsigned int vertex_count);
    static void Draw_Strip(unsigned int start_index, unsigned int polygon_count,
                           unsigned int min_vertex_index, unsigned int vertex_count);

    // Draws each vertex of the vertex buffer as a square that faces the viewer and shows the whole texture. The square is
    // size * viewport height / distance to the viewer pixels wide, within the given limits in pixels. The buffer needs
    // USAGE_POINTS. Only for devices where Supports_Point_Sprites is true.
    static void Draw_Point_Sprites(unsigned int start_vertex, unsigned int vertex_count, float size, float min_pixels, float max_pixels);

    // Draws a triangle strip with the applied shader and textures. The caller applies the render state changes.
    static void Draw_Screen_Space_Strip(const RenderScreenVertex * vertices, unsigned int vertex_count);
    static void Draw_Screen_Space_Strip(const RenderScreenTexturedVertex * vertices, unsigned int vertex_count);

    static void Set_Transform(RenderTransform transform, const Matrix4x4 & m);
    static void Set_Transform(RenderTransform transform, const Matrix3D & m);
    // Changes the transforms on the device at once. The current draw state does not track them.
    static void Apply_World_And_View_Transform(const Matrix4x4 & world, const Matrix4x4 & view);
    static void Get_Transform(RenderTransform transform, Matrix4x4 & m);
    static void Set_Texture_Transform(unsigned stage, const Matrix4x4 & m);
    static void Set_Texture_Coord_Source(unsigned stage, RenderTexcoordSource source, unsigned uv_array_index = 0);
    // A coord_count of 0 disables the texture transform of the stage.
    static void Set_Texture_Transform_Count(unsigned stage, unsigned coord_count);
    // As above, and divides the coordinates by the last one.
    static void Set_Texture_Transform_Count_Projected(unsigned stage, unsigned coord_count);
    static void Set_Texture_Min_Mag_Filter(unsigned stage, RenderTextureFilter min_filter, RenderTextureFilter mag_filter);
    static void Set_Texture_Mip_Filter(unsigned stage, RenderTextureFilter mip_filter);
    static void Set_Texture_Max_Anisotropy(unsigned stage, unsigned max_anisotropy);
    static void Set_Texture_Address(unsigned stage, RenderTextureAddress u_address, RenderTextureAddress v_address);
    // Texture coordinates outside the texture read the given color.
    static void Set_Texture_Border_Address(unsigned stage, unsigned argb);
    // These override what the applied shader does in a stage, so the caller invalidates the shader after drawing.
    static void Set_Texture_Stage_Color_Op(unsigned stage, RenderStageOp op);
    static void Set_Texture_Stage_Color_Args(unsigned stage, RenderStageArg arg1, RenderStageArg arg2);
    static void Set_Texture_Stage_Alpha_Op(unsigned stage, RenderStageOp op);
    static void Set_Texture_Stage_Alpha_Args(unsigned stage, RenderStageArg arg1, RenderStageArg arg2);
    // Multiplies the texture of the stage with the result of the previous stage.
    static void Set_Texture_Stage_Modulate(unsigned stage);
    // Makes the constant color the second color argument of the stage.
    static void Set_Texture_Color_Arg2_Constant(unsigned stage);
    static void Set_Constant_Color(unsigned argb);
    // The 2x2 matrix that a bump map in this stage applies to its offsets.
    static void Set_Texture_Bump_Matrix(unsigned stage, float m00, float m01, float m10, float m11);
    // Draws the texture of stage 0 in shades of gray. Overrides the texture stages of the applied shader,
    // so the caller invalidates the shader after drawing.
    static void Set_Texture_Stages_Grayscale();
    static void Set_World_Identity();
    static void Set_View_Identity();
    static void Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar);

    static void Set_Ambient(const Vector3 & color);
    static void Set_Light_Environment(LightEnvironmentClass * light_env);
    static void Set_Light(unsigned index, const LightClass & light);
    static void Clear_Light(unsigned index);
    // Changes a light on the device at once. The current draw state does not track it. Null turns the light off.
    static void Apply_Light(unsigned index, const RenderLightState * light);
    static void Set_Fog(bool enable, const Vector3 & color, float start, float end);
    static void Set_Fog_Enable(bool enable);
    static void Set_Fog_Color(unsigned argb);
};
