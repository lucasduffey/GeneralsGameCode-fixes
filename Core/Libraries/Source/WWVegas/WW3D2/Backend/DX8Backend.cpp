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

// TheSuperHackers @refactor bobtista 08/10/2026 DX8 definition of the Renderer
// methods. Init and Shutdown own the DX8Wrapper lifecycle. The rendering methods
// are one-line trampolines to the existing DX8Wrapper static API.

#include "WW3D2/Renderer.h"

#include "WW3D2/dx8wrapper.h"
#include "WW3D2/dx8convert.h"
#include "WW3D2/formconv.h"
#include "WWLib/registry.h"
#include "WWMath/vector3.h"
#include "WW3D2/lightenvironment.h"
#include "WWDebug/wwdebug.h"
#include "Lib/BaseType.h"
#include <cstring>
#include "WW3D2/texture.h"
#include "WW3D2/vertexformat.h"

// The vertex formats are passed to Direct3D unchanged, so they must have the same values there.
static_assert_cpp98(int(VERTEX_FORMAT_POSITION_MASK) == int(D3DFVF_POSITION_MASK), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZ) == int(D3DFVF_XYZ), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZRHW) == int(D3DFVF_XYZRHW), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZB1) == int(D3DFVF_XYZB1), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZB2) == int(D3DFVF_XYZB2), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZB3) == int(D3DFVF_XYZB3), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZB4) == int(D3DFVF_XYZB4), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_XYZB5) == int(D3DFVF_XYZB5), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_NORMAL) == int(D3DFVF_NORMAL), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_PSIZE) == int(D3DFVF_PSIZE), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_DIFFUSE) == int(D3DFVF_DIFFUSE), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_SPECULAR) == int(D3DFVF_SPECULAR), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEXCOUNT_MASK) == int(D3DFVF_TEXCOUNT_MASK), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEXCOUNT_SHIFT) == int(D3DFVF_TEXCOUNT_SHIFT), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX1) == int(D3DFVF_TEX1), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX2) == int(D3DFVF_TEX2), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX3) == int(D3DFVF_TEX3), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX4) == int(D3DFVF_TEX4), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX5) == int(D3DFVF_TEX5), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX6) == int(D3DFVF_TEX6), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX7) == int(D3DFVF_TEX7), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEX8) == int(D3DFVF_TEX8), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_LASTBETA_UBYTE4) == int(D3DFVF_LASTBETA_UBYTE4), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_MAX_TEXCOORDS) == int(D3DDP_MAXTEXCOORD), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEXCOORDSIZE1(3)) == int(D3DFVF_TEXCOORDSIZE1(3)), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEXCOORDSIZE2(3)) == int(D3DFVF_TEXCOORDSIZE2(3)), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEXCOORDSIZE3(3)) == int(D3DFVF_TEXCOORDSIZE3(3)), "Vertex format value mismatch");
static_assert_cpp98(int(VERTEX_FORMAT_TEXCOORDSIZE4(3)) == int(D3DFVF_TEXCOORDSIZE4(3)), "Vertex format value mismatch");

static_assert_cpp98(int(RENDER_LOCK_NOOVERWRITE) == int(D3DLOCK_NOOVERWRITE), "Lock flag value mismatch");
static_assert_cpp98(int(RENDER_LOCK_DISCARD) == int(D3DLOCK_DISCARD), "Lock flag value mismatch");

static_assert_cpp98(int(RenderMaterialColorSource_Material) == int(D3DMCS_MATERIAL), "Material color source value mismatch");
static_assert_cpp98(int(RenderMaterialColorSource_Color1) == int(D3DMCS_COLOR1), "Material color source value mismatch");
static_assert_cpp98(int(RenderMaterialColorSource_Color2) == int(D3DMCS_COLOR2), "Material color source value mismatch");
static_assert_cpp98(sizeof(RenderMaterialState) == sizeof(D3DMATERIAL8), "Material state size mismatch");

static unsigned To_D3D_Texcoord_Index(RenderTexcoordSource source)
{
    switch (source)
    {
    case RenderTexcoordSource_MeshUV:
        return D3DTSS_TCI_PASSTHRU;
    case RenderTexcoordSource_CameraSpaceNormal:
        return D3DTSS_TCI_CAMERASPACENORMAL;
    case RenderTexcoordSource_CameraSpacePosition:
        return D3DTSS_TCI_CAMERASPACEPOSITION;
    case RenderTexcoordSource_CameraSpaceReflection:
        return D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR;
    }
    WWASSERT(0);
    return D3DTSS_TCI_PASSTHRU;
}

static unsigned To_D3D_Texture_Transform_Flags(unsigned coord_count)
{
    switch (coord_count)
    {
    case 0:
        return D3DTTFF_DISABLE;
    case 1:
        return D3DTTFF_COUNT1;
    case 2:
        return D3DTTFF_COUNT2;
    case 3:
        return D3DTTFF_COUNT3;
    case 4:
        return D3DTTFF_COUNT4;
    }
    WWASSERT(0);
    return D3DTTFF_DISABLE;
}

static D3DTEXTUREOP To_D3D_Stage_Op(RenderStageOp op)
{
    switch (op)
    {
    case RenderStageOp_Disable:
        return D3DTOP_DISABLE;
    case RenderStageOp_SelectArg1:
        return D3DTOP_SELECTARG1;
    case RenderStageOp_SelectArg2:
        return D3DTOP_SELECTARG2;
    case RenderStageOp_Modulate:
        return D3DTOP_MODULATE;
    case RenderStageOp_Add:
        return D3DTOP_ADD;
    case RenderStageOp_BlendCurrentAlpha:
        return D3DTOP_BLENDCURRENTALPHA;
    }
    WWASSERT(0);
    return D3DTOP_DISABLE;
}

static unsigned To_D3D_Stage_Arg(RenderStageArg arg)
{
    switch (arg)
    {
    case RenderStageArg_Current:
        return D3DTA_CURRENT;
    case RenderStageArg_Diffuse:
        return D3DTA_DIFFUSE;
    case RenderStageArg_DiffuseAlpha:
        return D3DTA_DIFFUSE | D3DTA_ALPHAREPLICATE;
    case RenderStageArg_Texture:
        return D3DTA_TEXTURE;
    }
    WWASSERT(0);
    return D3DTA_CURRENT;
}

static D3DCMPFUNC To_D3D_Compare(RenderCompare compare)
{
    switch (compare)
    {
    case RenderCompare_Never:
        return D3DCMP_NEVER;
    case RenderCompare_Less:
        return D3DCMP_LESS;
    case RenderCompare_Equal:
        return D3DCMP_EQUAL;
    case RenderCompare_LessEqual:
        return D3DCMP_LESSEQUAL;
    case RenderCompare_Greater:
        return D3DCMP_GREATER;
    case RenderCompare_NotEqual:
        return D3DCMP_NOTEQUAL;
    case RenderCompare_GreaterEqual:
        return D3DCMP_GREATEREQUAL;
    case RenderCompare_Always:
        return D3DCMP_ALWAYS;
    }
    WWASSERT(0);
    return D3DCMP_LESSEQUAL;
}

static D3DSTENCILOP To_D3D_Stencil_Op(RenderStencilOp op)
{
    switch (op)
    {
    case RenderStencilOp_Keep:
        return D3DSTENCILOP_KEEP;
    case RenderStencilOp_Zero:
        return D3DSTENCILOP_ZERO;
    case RenderStencilOp_Replace:
        return D3DSTENCILOP_REPLACE;
    case RenderStencilOp_IncrementSaturate:
        return D3DSTENCILOP_INCRSAT;
    case RenderStencilOp_DecrementSaturate:
        return D3DSTENCILOP_DECRSAT;
    case RenderStencilOp_Invert:
        return D3DSTENCILOP_INVERT;
    case RenderStencilOp_Increment:
        return D3DSTENCILOP_INCR;
    case RenderStencilOp_Decrement:
        return D3DSTENCILOP_DECR;
    }
    WWASSERT(0);
    return D3DSTENCILOP_KEEP;
}

static D3DCULL To_D3D_Cull_Mode(RenderCullMode mode)
{
    switch (mode)
    {
    case RenderCullMode_None:
        return D3DCULL_NONE;
    case RenderCullMode_Clockwise:
        return D3DCULL_CW;
    case RenderCullMode_CounterClockwise:
        return D3DCULL_CCW;
    }
    WWASSERT(0);
    return D3DCULL_NONE;
}

static D3DTRANSFORMSTATETYPE To_D3D_Transform(RenderTransform transform)
{
    switch (transform)
    {
    case RenderTransform_World:
        return D3DTS_WORLD;
    case RenderTransform_View:
        return D3DTS_VIEW;
    case RenderTransform_Projection:
        return D3DTS_PROJECTION;
    }
    WWASSERT(0);
    return D3DTS_WORLD;
}

static D3DMATERIALCOLORSOURCE To_D3D_Material_Color_Source(RenderMaterialColorSource source)
{
    switch (source)
    {
    case RenderMaterialColorSource_Material:
        return D3DMCS_MATERIAL;
    case RenderMaterialColorSource_Color1:
        return D3DMCS_COLOR1;
    case RenderMaterialColorSource_Color2:
        return D3DMCS_COLOR2;
    }
    WWASSERT(0);
    return D3DMCS_MATERIAL;
}

static D3DFILLMODE To_D3D_Fill_Mode(RenderFillMode mode)
{
    switch (mode)
    {
    case RenderFillMode_Point:
        return D3DFILL_POINT;
    case RenderFillMode_Wireframe:
        return D3DFILL_WIREFRAME;
    case RenderFillMode_Solid:
        return D3DFILL_SOLID;
    }
    WWASSERT(0);
    return D3DFILL_SOLID;
}

static unsigned int To_D3D_Color_Write_Mask(RenderColorWriteMask mask)
{
    WWASSERT((mask & ~(RenderColorWrite_RGB | RenderColorWrite_Alpha)) == 0);
    unsigned int d3dMask = 0;
    if (mask & RenderColorWrite_Red)
    {
        d3dMask |= D3DCOLORWRITEENABLE_RED;
    }
    if (mask & RenderColorWrite_Green)
    {
        d3dMask |= D3DCOLORWRITEENABLE_GREEN;
    }
    if (mask & RenderColorWrite_Blue)
    {
        d3dMask |= D3DCOLORWRITEENABLE_BLUE;
    }
    if (mask & RenderColorWrite_Alpha)
    {
        d3dMask |= D3DCOLORWRITEENABLE_ALPHA;
    }
    return d3dMask;
}

static D3DBLEND To_D3D_Blend(RenderBlend blend)
{
    switch (blend)
    {
    case RenderBlend_Zero:
        return D3DBLEND_ZERO;
    case RenderBlend_One:
        return D3DBLEND_ONE;
    case RenderBlend_SrcColor:
        return D3DBLEND_SRCCOLOR;
    case RenderBlend_InvSrcColor:
        return D3DBLEND_INVSRCCOLOR;
    case RenderBlend_SrcAlpha:
        return D3DBLEND_SRCALPHA;
    case RenderBlend_InvSrcAlpha:
        return D3DBLEND_INVSRCALPHA;
    case RenderBlend_DestAlpha:
        return D3DBLEND_DESTALPHA;
    case RenderBlend_InvDestAlpha:
        return D3DBLEND_INVDESTALPHA;
    case RenderBlend_DestColor:
        return D3DBLEND_DESTCOLOR;
    case RenderBlend_InvDestColor:
        return D3DBLEND_INVDESTCOLOR;
    case RenderBlend_SrcAlphaSat:
        return D3DBLEND_SRCALPHASAT;
    }
    WWASSERT(0);
    return D3DBLEND_ONE;
}

static D3DBLENDOP To_D3D_Blend_Op(RenderBlendOp op)
{
    switch (op)
    {
    case RenderBlendOp_Add:
        return D3DBLENDOP_ADD;
    case RenderBlendOp_Subtract:
        return D3DBLENDOP_SUBTRACT;
    case RenderBlendOp_RevSubtract:
        return D3DBLENDOP_REVSUBTRACT;
    case RenderBlendOp_Min:
        return D3DBLENDOP_MIN;
    case RenderBlendOp_Max:
        return D3DBLENDOP_MAX;
    }
    WWASSERT(0);
    return D3DBLENDOP_ADD;
}

static D3DTEXTUREFILTERTYPE To_D3D_Texture_Filter(RenderTextureFilter filter)
{
    switch (filter)
    {
    case RenderTextureFilter_None:
        return D3DTEXF_NONE;
    case RenderTextureFilter_Point:
        return D3DTEXF_POINT;
    case RenderTextureFilter_Linear:
        return D3DTEXF_LINEAR;
    case RenderTextureFilter_Anisotropic:
        return D3DTEXF_ANISOTROPIC;
    }
    WWASSERT(0);
    return D3DTEXF_LINEAR;
}

static D3DTEXTUREADDRESS To_D3D_Texture_Address(RenderTextureAddress address)
{
    switch (address)
    {
    case RenderTextureAddress_Wrap:
        return D3DTADDRESS_WRAP;
    case RenderTextureAddress_Clamp:
        return D3DTADDRESS_CLAMP;
    }
    WWASSERT(0);
    return D3DTADDRESS_WRAP;
}

static bool Initialized = false;
static bool Lite = false;

bool Renderer::Init(void * window, bool lite)
{
    WWASSERT(!Initialized);
    if (Initialized)
    {
        return true;
    }

    Init_D3D_To_WW3_Conversion();
    WWDEBUG_SAY(("Init DX8Wrapper"));
    if (!DX8Wrapper::Init(window, lite))
    {
        return false;
    }

    Initialized = true;
    Lite = lite;
    return true;
}

void Renderer::Shutdown()
{
    if (Initialized && !Lite)
    {
        DX8Wrapper::Shutdown();
    }
    Initialized = false;
}

bool Renderer::Is_Initialized()
{
    return DX8Wrapper::Is_Initted();
}

RenderDeviceStatus Renderer::Get_Device_Status()
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    if (device == nullptr)
    {
        return RenderDeviceStatus_None;
    }
    return device->TestCooperativeLevel() == D3D_OK ? RenderDeviceStatus_Ready : RenderDeviceStatus_NotReady;
}

bool Renderer::Is_Render_Thread()
{
    return ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID();
}

bool Renderer::Recover_Device()
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    if (device == nullptr)
    {
        return true;
    }

    const HRESULT hr = device->TestCooperativeLevel();
    if (hr == D3D_OK)
    {
        return true;
    }

    // With D3DERR_DEVICELOST another application has the device.
    if (hr == D3DERR_DEVICENOTRESET)
    {
        WWDEBUG_SAY(("Renderer::Recover_Device is resetting the device."));
        DX8Wrapper::Reset_Device();
    }
    return false;
}

void Renderer::Set_Cleanup_Hook(DX8_CleanupHook * hook)
{
    DX8Wrapper::SetCleanupHook(hook);
}

bool Renderer::Is_Debug_Runtime()
{
    RegistryClass registry("Software\\Microsoft\\Direct3d");
    return registry.Is_Valid() && registry.Get_Int("LoadDebugRuntime", 0) == 1;
}

const RenderDeviceDescClass & Renderer::Get_Render_Device_Desc(int device_index)
{
    return DX8Wrapper::Get_Render_Device_Desc(device_index);
}

bool Renderer::Set_Any_Render_Device()
{
    return DX8Wrapper::Set_Any_Render_Device();
}

bool Renderer::Set_Next_Render_Device()
{
    return DX8Wrapper::Set_Next_Render_Device();
}

bool Renderer::Set_Render_Device(const char * device_name, int width, int height, int bits, int windowed, bool resize_window)
{
    return DX8Wrapper::Set_Render_Device(device_name, width, height, bits, windowed, resize_window);
}

bool Renderer::Set_Render_Device(int device, int width, int height, int bits, int windowed, bool resize_window, bool reset_device, bool restore_assets)
{
    return DX8Wrapper::Set_Render_Device(device, width, height, bits, windowed, resize_window, reset_device, restore_assets);
}

bool Renderer::Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window)
{
    return DX8Wrapper::Set_Device_Resolution(width, height, bits, windowed, resize_window);
}

bool Renderer::Toggle_Windowed()
{
    return DX8Wrapper::Toggle_Windowed();
}

bool Renderer::Save_Render_Device_Settings(const char * sub_key)
{
    return DX8Wrapper::Registry_Save_Render_Device(sub_key);
}

bool Renderer::Save_Render_Device_Settings(const char * sub_key, int device, int width, int height, int depth, bool windowed, int texture_depth)
{
    return DX8Wrapper::Registry_Save_Render_Device(sub_key, device, width, height, depth, windowed, texture_depth);
}

bool Renderer::Load_Render_Device_Settings(const char * sub_key, bool resize_window)
{
    return DX8Wrapper::Registry_Load_Render_Device(sub_key, resize_window);
}

bool Renderer::Load_Render_Device_Settings(const char * sub_key, char * device, int device_len, int & width, int & height, int & depth, int & windowed, int & texture_depth)
{
    return DX8Wrapper::Registry_Load_Render_Device(sub_key, device, device_len, width, height, depth, windowed, texture_depth);
}

int Renderer::Get_Render_Device_Count()
{
    return DX8Wrapper::Get_Render_Device_Count();
}

int Renderer::Get_Render_Device()
{
    return DX8Wrapper::Get_Render_Device();
}

const char * Renderer::Get_Render_Device_Name(int device_index)
{
    return DX8Wrapper::Get_Render_Device_Name(device_index);
}

void Renderer::Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    DX8Wrapper::Get_Device_Resolution(width, height, bits, windowed);
}

void Renderer::Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    DX8Wrapper::Get_Render_Target_Resolution(width, height, bits, windowed);
}

int Renderer::Get_Device_Resolution_Width()
{
    return DX8Wrapper::Get_Device_Resolution_Width();
}

int Renderer::Get_Device_Resolution_Height()
{
    return DX8Wrapper::Get_Device_Resolution_Height();
}

bool Renderer::Is_Windowed()
{
    return DX8Wrapper::Is_Windowed();
}

int Renderer::Get_Texture_Bitdepth()
{
    return DX8Wrapper::Get_Texture_Bitdepth();
}

void Renderer::Set_Texture_Bitdepth(int bitdepth)
{
    DX8Wrapper::Set_Texture_Bitdepth(bitdepth);
}

void Renderer::Set_Swap_Interval(int swap)
{
    DX8Wrapper::Set_Swap_Interval(swap);
}

int Renderer::Get_Multisample_Count()
{
    // The values from D3DMULTISAMPLE_2_SAMPLES on are the number of samples.
    const D3DMULTISAMPLE_TYPE type = DX8Wrapper::Get_MSAA_Mode();
    return type == D3DMULTISAMPLE_NONE ? 1 : int(type);
}

void Renderer::Set_Multisample_Count(int count)
{
    WWASSERT(count >= 1 && count <= int(D3DMULTISAMPLE_16_SAMPLES));
    DX8Wrapper::Set_MSAA_Mode(count == 1 ? D3DMULTISAMPLE_NONE : D3DMULTISAMPLE_TYPE(count));
}

SurfaceClass * Renderer::Get_Back_Buffer()
{
    return DX8Wrapper::_Get_DX8_Back_Buffer();
}

bool Renderer::Copy_Back_Buffer(TextureClass * texture)
{
    SurfaceClass * back_buffer = DX8Wrapper::_Get_DX8_Back_Buffer();
    if (back_buffer == nullptr)
    {
        return false;
    }
    SurfaceClass * destination = texture->Get_Surface_Level();
    if (destination != nullptr)
    {
        SurfaceClass::SurfaceDescription description;
        back_buffer->Get_Description(description);
        destination->Copy(0, 0, 0, 0, description.Width, description.Height, back_buffer);
    }
    const bool success = destination != nullptr;
    REF_PTR_RELEASE(destination);
    REF_PTR_RELEASE(back_buffer);
    return success;
}

int Renderer::Get_Swap_Interval()
{
    return DX8Wrapper::Get_Swap_Interval();
}

bool Renderer::Has_Stencil()
{
    return DX8Wrapper::Has_Stencil();
}

WW3DFormat Renderer::Get_Back_Buffer_Format()
{
    return DX8Wrapper::getBackBufferFormat();
}

bool Renderer::Supports_Texture_Format(WW3DFormat format)
{
    return DX8Wrapper::Get_Current_Caps()->Support_Texture_Format(format);
}

bool Renderer::Supports_DXTC()
{
    return DX8Wrapper::Get_Current_Caps()->Support_DXTC();
}

bool Renderer::Supports_Dot3()
{
    return DX8Wrapper::Get_Current_Caps()->Support_Dot3();
}

bool Renderer::Supports_Point_Sprites()
{
    return DX8Wrapper::Get_Current_Caps()->Support_PointSprites();
}

bool Renderer::Supports_NPatches()
{
    return DX8Wrapper::Get_Current_Caps()->Support_NPatches();
}

bool Renderer::Supports_Bump_Envmap()
{
    return DX8Wrapper::Get_Current_Caps()->Support_Bump_Envmap();
}

bool Renderer::Supports_Bump_Envmap_Luminance()
{
    return DX8Wrapper::Get_Current_Caps()->Support_Bump_Envmap_Luminance();
}

bool Renderer::Supports_ZBias()
{
    return DX8Wrapper::Get_Current_Caps()->Support_ZBias();
}

bool Renderer::Supports_Color_Write_Mask()
{
    return (DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps().PrimitiveMiscCaps & D3DPMISCCAPS_COLORWRITEENABLE) != 0;
}

int Renderer::Get_Max_Textures_Per_Pass()
{
    return DX8Wrapper::Get_Current_Caps()->Get_Max_Textures_Per_Pass();
}

void Renderer::Get_Texture_Limits(RenderTextureLimits & limits)
{
    const D3DCAPS8 & caps = DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps();
    limits.max_width = caps.MaxTextureWidth;
    limits.max_height = caps.MaxTextureHeight;
    limits.max_volume_extent = caps.MaxVolumeExtent;
    limits.max_aspect_ratio = caps.MaxTextureAspectRatio;
}

void Renderer::Begin_Statistics()
{
    DX8Wrapper::Begin_Statistics();
}

void Renderer::End_Statistics()
{
    DX8Wrapper::End_Statistics();
}

void Renderer::Set_Gamma(float gamma, float bright, float contrast, bool calibrate, bool uselimit)
{
    DX8Wrapper::Set_Gamma(gamma, bright, contrast, calibrate, uselimit);
}

void Renderer::Begin_Scene()
{
    DX8Wrapper::Begin_Scene();
}

void Renderer::End_Scene(bool flip_frame)
{
    DX8Wrapper::End_Scene(flip_frame);
}

void Renderer::Flip_To_Primary()
{
    DX8Wrapper::Flip_To_Primary();
}

void Renderer::Clear(bool clear_color, bool clear_z_stencil,
                     const Vector3 & color,
                     float dest_alpha, float z, unsigned int stencil)
{
    DX8Wrapper::Clear(clear_color, clear_z_stencil, color, dest_alpha, z, stencil);
}

void Renderer::Set_Viewport(const RenderViewport & viewport)
{
    D3DVIEWPORT8 vp;
    vp.X      = viewport.x;
    vp.Y      = viewport.y;
    vp.Width  = viewport.width;
    vp.Height = viewport.height;
    vp.MinZ   = viewport.min_z;
    vp.MaxZ   = viewport.max_z;
    DX8Wrapper::Set_Viewport(&vp);
}

void Renderer::Invalidate_Cached_Render_States()
{
    DX8Wrapper::Invalidate_Cached_Render_States();
}

TextureClass * Renderer::Create_Render_Target(int width, int height, WW3DFormat format)
{
    return DX8Wrapper::Create_Render_Target(width, height, format);
}

void Renderer::Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * ztexture)
{
    DX8Wrapper::Set_Render_Target_With_Z(texture, ztexture);
}

void Renderer::Set_Default_Render_Target()
{
    DX8Wrapper::Set_Render_Target(static_cast<IDirect3DSurface8 *>(nullptr));
}

TextureClass * Renderer::Create_Screen_Render_Target()
{
    IDirect3DSurface8 * screen = nullptr;
    DX8Wrapper::_Get_D3D_Device8()->GetRenderTarget(&screen);
    if (screen == nullptr)
    {
        return nullptr;
    }
    D3DSURFACE_DESC description;
    screen->GetDesc(&description);
    screen->Release();
    // Direct3D 8 does not allow a depth buffer with multisampling together with a target without it.
    if (description.MultiSampleType != D3DMULTISAMPLE_NONE)
    {
        return nullptr;
    }
    TextureClass * texture = NEW_REF(TextureClass, (description.Width, description.Height, D3DFormat_To_WW3DFormat(description.Format), MIP_LEVELS_1, TextureClass::POOL_DEFAULT, true));
    if (texture->Peek_D3D_Base_Texture() == nullptr)
    {
        REF_PTR_RELEASE(texture);
    }
    return texture;
}

bool Renderer::Set_Screen_Render_Target(TextureClass * texture)
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    IDirect3DSurface8 * target = nullptr;
    if (texture != nullptr)
    {
        target = texture->Get_D3D_Surface_Level();
    }
    else
    {
        device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &target);
    }
    IDirect3DSurface8 * depth = nullptr;
    device->GetDepthStencilSurface(&depth);
    const bool success = target != nullptr && depth != nullptr && SUCCEEDED(device->SetRenderTarget(target, depth));
    if (depth != nullptr)
    {
        depth->Release();
    }
    if (target != nullptr)
    {
        target->Release();
    }
    return success;
}

bool Renderer::Is_Render_To_Texture()
{
    return DX8Wrapper::Is_Render_To_Texture();
}

void Renderer::Set_Shader(const ShaderClass & shader)
{
    DX8Wrapper::Set_Shader(shader);
}

void Renderer::Set_Material(const VertexMaterialClass * material)
{
    DX8Wrapper::Set_Material(material);
}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass * texture)
{
    DX8Wrapper::Set_Texture(stage, texture);
}

void Renderer::Apply_Render_State_Changes()
{
    DX8Wrapper::Apply_Render_State_Changes();
}

void Renderer::Get_Render_State(RenderStateStruct & state)
{
    DX8Wrapper::Get_Render_State(state);
}

void Renderer::Set_Render_State(const RenderStateStruct & state)
{
    DX8Wrapper::Set_Render_State(state);
}

void Renderer::Release_Render_State()
{
    DX8Wrapper::Release_Render_State();
}

void Renderer::Set_Depth_Compare(RenderCompare compare)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZFUNC, To_D3D_Compare(compare));
}

void Renderer::Set_Z_Bias(unsigned bias)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZBIAS, bias);
}

void Renderer::Set_Cull_Mode(RenderCullMode mode)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_CULLMODE, To_D3D_Cull_Mode(mode));
}

RenderCullMode Renderer::Get_Cull_Mode()
{
    // Ask the device because some states are set without the state cache.
    DWORD state = D3DCULL_NONE;
    DX8Wrapper::_Get_D3D_Device8()->GetRenderState(D3DRS_CULLMODE, &state);
    switch (state)
    {
    case D3DCULL_CW:
        return RenderCullMode_Clockwise;
    case D3DCULL_CCW:
        return RenderCullMode_CounterClockwise;
    default:
        return RenderCullMode_None;
    }
}

void Renderer::Set_Fill_Mode(RenderFillMode mode)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE, To_D3D_Fill_Mode(mode));
}

void Renderer::Set_Color_Write_Mask(RenderColorWriteMask mask)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE, To_D3D_Color_Write_Mask(mask));
}

RenderColorWriteMask Renderer::Get_Color_Write_Mask()
{
    // Ask the device because some states are set without the state cache.
    DWORD state = 0;
    DX8Wrapper::_Get_D3D_Device8()->GetRenderState(D3DRS_COLORWRITEENABLE, &state);

    RenderColorWriteMask mask = RenderColorWrite_None;
    if (state & D3DCOLORWRITEENABLE_RED)
        mask |= RenderColorWrite_Red;
    if (state & D3DCOLORWRITEENABLE_GREEN)
        mask |= RenderColorWrite_Green;
    if (state & D3DCOLORWRITEENABLE_BLUE)
        mask |= RenderColorWrite_Blue;
    if (state & D3DCOLORWRITEENABLE_ALPHA)
        mask |= RenderColorWrite_Alpha;
    return mask;
}

void Renderer::Set_Alpha_Blend_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHABLENDENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Blend_Factors(RenderBlend src, RenderBlend dest)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_SRCBLEND, To_D3D_Blend(src));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_DESTBLEND, To_D3D_Blend(dest));
}

void Renderer::Set_Blend_Op(RenderBlendOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_BLENDOP, To_D3D_Blend_Op(op));
}

void Renderer::Set_Depth_Test_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Depth_Write_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZWRITEENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Stencil_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Stencil_Compare(RenderCompare compare)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC, To_D3D_Compare(compare));
}

void Renderer::Set_Stencil_Ref(unsigned ref)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF, ref);
}

void Renderer::Set_Stencil_Mask(unsigned mask)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK, mask);
}

void Renderer::Set_Stencil_Write_Mask(unsigned mask)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK, mask);
}

void Renderer::Set_Stencil_Fail_Op(RenderStencilOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL, To_D3D_Stencil_Op(op));
}

void Renderer::Set_Stencil_ZFail_Op(RenderStencilOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, To_D3D_Stencil_Op(op));
}

void Renderer::Set_Stencil_Pass_Op(RenderStencilOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS, To_D3D_Stencil_Op(op));
}

void Renderer::Set_Alpha_Test_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHATESTENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Alpha_Test_Compare(RenderCompare compare)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHAFUNC, To_D3D_Compare(compare));
}

void Renderer::Set_Alpha_Test_Reference(unsigned ref)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHAREF, ref);
}

void Renderer::Set_Triangle_Draw_Enable(bool enable)
{
    DX8Wrapper::_Enable_Triangle_Draw(enable);
}

bool Renderer::Is_Triangle_Draw_Enabled()
{
    return DX8Wrapper::_Is_Triangle_Draw_Enabled();
}

void * Renderer::Lock_Vertices(DX8VertexBufferClass * vb, unsigned start_vertex, unsigned vertex_count, RenderLockFlags flags)
{
    const unsigned vertex_size = vb->FVF_Info().Get_FVF_Size();
    BYTE * vertices = nullptr;
    if (vb->Get_DX8_Vertex_Buffer()->Lock(start_vertex * vertex_size, vertex_count * vertex_size, &vertices, flags) != D3D_OK)
    {
        return nullptr;
    }
    return vertices;
}

void Renderer::Unlock_Vertices(DX8VertexBufferClass * vb)
{
    vb->Get_DX8_Vertex_Buffer()->Unlock();
}

unsigned short * Renderer::Lock_Indices(DX8IndexBufferClass * ib, unsigned start_index, unsigned index_count, RenderLockFlags flags)
{
    BYTE * indices = nullptr;
    if (ib->Get_DX8_Index_Buffer()->Lock(start_index * sizeof(unsigned short), index_count * sizeof(unsigned short), &indices, flags) != D3D_OK)
    {
        return nullptr;
    }
    return reinterpret_cast<unsigned short *>(indices);
}

void Renderer::Unlock_Indices(DX8IndexBufferClass * ib)
{
    ib->Get_DX8_Index_Buffer()->Unlock();
}

void Renderer::Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream)
{
    DX8Wrapper::Set_Vertex_Buffer(vb, stream);
}

void Renderer::Set_Vertex_Buffer(const DynamicVBAccessClass & vba)
{
    DX8Wrapper::Set_Vertex_Buffer(vba);
}

void Renderer::Set_Index_Buffer(const IndexBufferClass * ib, unsigned int index_base_offset)
{
    DX8Wrapper::Set_Index_Buffer(ib, check_cast<unsigned short>(index_base_offset));
}

void Renderer::Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned int index_base_offset)
{
    DX8Wrapper::Set_Index_Buffer(iba, check_cast<unsigned short>(index_base_offset));
}

void Renderer::Set_Index_Buffer_Index_Offset(unsigned offset)
{
    DX8Wrapper::Set_Index_Buffer_Index_Offset(offset);
}

void Renderer::Draw_Triangles(unsigned int buffer_type, unsigned int start_index, unsigned int polygon_count,
                              unsigned int min_vertex_index, unsigned int vertex_count)
{
    DX8Wrapper::Draw_Triangles(buffer_type, check_cast<unsigned short>(start_index), check_cast<unsigned short>(polygon_count),
                               check_cast<unsigned short>(min_vertex_index), check_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Triangles(unsigned int start_index, unsigned int polygon_count,
                              unsigned int min_vertex_index, unsigned int vertex_count)
{
    DX8Wrapper::Draw_Triangles(check_cast<unsigned short>(start_index), check_cast<unsigned short>(polygon_count),
                               check_cast<unsigned short>(min_vertex_index), check_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Strip(unsigned int start_index, unsigned int polygon_count,
                          unsigned int min_vertex_index, unsigned int vertex_count)
{
    DX8Wrapper::Draw_Strip(check_cast<unsigned short>(start_index), check_cast<unsigned short>(polygon_count),
                           check_cast<unsigned short>(min_vertex_index), check_cast<unsigned short>(vertex_count));
}

static DWORD Float_As_DWORD(float value)
{
    DWORD bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

void Renderer::Draw_Point_Sprites(unsigned int start_vertex, unsigned int vertex_count, float size, float min_pixels, float max_pixels)
{
    DX8Wrapper::Apply_Render_State_Changes();
    if (!DX8Wrapper::_Is_Triangle_Draw_Enabled() || vertex_count == 0)
    {
        return;
    }
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSPRITEENABLE, TRUE);
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALEENABLE, TRUE);
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSIZE, Float_As_DWORD(size));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSIZE_MIN, Float_As_DWORD(min_pixels));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSIZE_MAX, Float_As_DWORD(max_pixels));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALE_A, Float_As_DWORD(0.0f));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALE_B, Float_As_DWORD(0.0f));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALE_C, Float_As_DWORD(1.0f));

    // A point counts as the two triangles that the graphics card draws for it.
    DX8_RECORD_RENDER(vertex_count * 2, vertex_count * 4, ShaderClass::_PresetOpaqueShader);
    DX8Wrapper::_Get_D3D_Device8()->DrawPrimitive(D3DPT_POINTLIST, start_vertex, vertex_count);

    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSPRITEENABLE, FALSE);
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALEENABLE, FALSE);
}

void Renderer::Draw_Screen_Space_Strip(const RenderScreenVertex * vertices, unsigned int vertex_count)
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    if (DX8Wrapper::_Is_Triangle_Draw_Enabled())
    {
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, vertex_count - 2, vertices, sizeof(RenderScreenVertex));
    }
}

void Renderer::Draw_Screen_Space_Strip(const RenderScreenTexturedVertex * vertices, unsigned int vertex_count)
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2);
    if (DX8Wrapper::_Is_Triangle_Draw_Enabled())
    {
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, vertex_count - 2, vertices, sizeof(RenderScreenTexturedVertex));
    }
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix4x4 & m)
{
    DX8Wrapper::Set_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix3D & m)
{
    DX8Wrapper::Set_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Apply_World_And_View_Transform(const Matrix4x4 & world, const Matrix4x4 & view)
{
    DX8Wrapper::_Set_DX8_Transform(D3DTS_WORLD, To_D3DMATRIX(world));
    DX8Wrapper::_Set_DX8_Transform(D3DTS_VIEW, To_D3DMATRIX(view));
}

void Renderer::Set_Texture_Transform(unsigned stage, const Matrix4x4 & m)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_Transform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + stage), m);
}

void Renderer::Set_Texture_Coord_Source(unsigned stage, RenderTexcoordSource source, unsigned uv_array_index)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, To_D3D_Texcoord_Index(source) | uv_array_index);
}

void Renderer::Set_Texture_Transform_Count(unsigned stage, unsigned coord_count)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, To_D3D_Texture_Transform_Flags(coord_count));
}

void Renderer::Set_Texture_Transform_Count_Projected(unsigned stage, unsigned coord_count)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED | To_D3D_Texture_Transform_Flags(coord_count));
}

void Renderer::Get_Transform(RenderTransform transform, Matrix4x4 & m)
{
    DX8Wrapper::Get_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_Texture_Address(unsigned stage, RenderTextureAddress u_address, RenderTextureAddress v_address)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSU, To_D3D_Texture_Address(u_address));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSV, To_D3D_Texture_Address(v_address));
}

void Renderer::Set_Texture_Border_Address(unsigned stage, unsigned argb)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BORDERCOLOR, argb);
}

void Renderer::Set_Texture_Stage_Color_Op(unsigned stage, RenderStageOp op)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLOROP, To_D3D_Stage_Op(op));
}

void Renderer::Set_Texture_Stage_Color_Args(unsigned stage, RenderStageArg arg1, RenderStageArg arg2)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLORARG1, To_D3D_Stage_Arg(arg1));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLORARG2, To_D3D_Stage_Arg(arg2));
}

void Renderer::Set_Texture_Stage_Alpha_Op(unsigned stage, RenderStageOp op)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ALPHAOP, To_D3D_Stage_Op(op));
}

void Renderer::Set_Texture_Stage_Alpha_Args(unsigned stage, RenderStageArg arg1, RenderStageArg arg2)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ALPHAARG1, To_D3D_Stage_Arg(arg1));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ALPHAARG2, To_D3D_Stage_Arg(arg2));
}

void Renderer::Set_Texture_Stage_Modulate(unsigned stage)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLORARG2, D3DTA_CURRENT);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLOROP, D3DTOP_MODULATE);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
}

void Renderer::Set_Texture_Color_Arg2_Constant(unsigned stage)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLORARG2, D3DTA_TFACTOR);
}

void Renderer::Set_Constant_Color(unsigned argb)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, argb);
}

void Renderer::Set_Texture_Bump_Matrix(unsigned stage, float m00, float m01, float m10, float m11)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT00, F2DW(m00));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT01, F2DW(m01));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT10, F2DW(m10));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT11, F2DW(m11));
}

void Renderer::Set_Texture_Stages_Grayscale()
{
    if (Supports_Dot3())
    {
        DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, 0x80A5CA8E);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG0, D3DTA_TFACTOR | D3DTA_ALPHAREPLICATE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG2, D3DTA_TFACTOR | D3DTA_ALPHAREPLICATE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);

        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLOROP, D3DTOP_DOTPRODUCT3);
    }
    else
    {
        // Without the DOT3 blend mode, fake it another way.
        DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, 0x60606060);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLOROP, D3DTOP_MODULATE);

        // TheSuperHackers @bugfix Stubbjax 08/01/2026 Fix possible greyscale rendering issues on hardware without DOT3 support.
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    }
}

void Renderer::Set_World_Identity()
{
    DX8Wrapper::Set_World_Identity();
}

void Renderer::Set_View_Identity()
{
    DX8Wrapper::Set_View_Identity();
}

void Renderer::Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar)
{
    DX8Wrapper::Set_Projection_Transform_With_Z_Bias(matrix, znear, zfar);
}

void Renderer::Set_Ambient(const Vector3 & color)
{
    DX8Wrapper::Set_Ambient(color);
}

void Renderer::Set_Light_Environment(LightEnvironmentClass * light_env)
{
    DX8Wrapper::Set_Light_Environment(light_env);
}

void Renderer::Set_Light(unsigned index, const LightClass & light)
{
    DX8Wrapper::Set_Light(index, light);
}

void Renderer::Clear_Light(unsigned index)
{
    DX8Wrapper::Set_Light(index, nullptr);
}

void Renderer::Apply_Light(unsigned index, const RenderLightState * light)
{
    if (light != nullptr)
    {
        D3DLIGHT8 dx_light = To_D3DLIGHT8(*light);
        DX8Wrapper::Set_DX8_Light(index, &dx_light);
    }
    else
    {
        DX8Wrapper::Set_DX8_Light(index, nullptr);
    }
}

void Renderer::Set_Fog(bool enable, const Vector3 & color, float start, float end)
{
    DX8Wrapper::Set_Fog(enable, color, start, end);
}

void Renderer::Set_Fog_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FOGENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Fog_Color(unsigned argb)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FOGCOLOR, argb);
}

void Renderer::Apply_Material_State(const RenderMaterialState & material)
{
    D3DMATERIAL8 dx_material;
    memcpy(&dx_material.Diffuse, material.diffuse, sizeof(dx_material.Diffuse));
    memcpy(&dx_material.Ambient, material.ambient, sizeof(dx_material.Ambient));
    memcpy(&dx_material.Specular, material.specular, sizeof(dx_material.Specular));
    memcpy(&dx_material.Emissive, material.emissive, sizeof(dx_material.Emissive));
    dx_material.Power = material.power;
    DX8Wrapper::Set_DX8_Material(&dx_material);
}

void Renderer::Set_Material_Color_Source(RenderMaterialColorSource ambient_source,
                                           RenderMaterialColorSource diffuse_source,
                                           RenderMaterialColorSource emissive_source)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_AMBIENTMATERIALSOURCE, To_D3D_Material_Color_Source(ambient_source));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_DIFFUSEMATERIALSOURCE, To_D3D_Material_Color_Source(diffuse_source));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_EMISSIVEMATERIALSOURCE, To_D3D_Material_Color_Source(emissive_source));
}

void Renderer::Set_Lighting_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_LIGHTING, enable ? TRUE : FALSE);
}

void Renderer::Set_Specular_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_SPECULARENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Normalize_Normals_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_NORMALIZENORMALS, enable ? TRUE : FALSE);
}

bool Renderer::Supports_Texture_Filter(RenderTextureFilterCapability capability)
{
    const DX8Caps * caps = DX8Wrapper::Get_Current_Caps();
    if (caps == nullptr)
    {
        return false;
    }

    const DWORD filter_caps = caps->Get_DX8_Caps().TextureFilterCaps;
    switch (capability)
    {
        case RenderTextureFilterCapability_MinLinear:
            return (filter_caps & D3DPTFILTERCAPS_MINFLINEAR) != 0;
        case RenderTextureFilterCapability_MagLinear:
            return (filter_caps & D3DPTFILTERCAPS_MAGFLINEAR) != 0;
        case RenderTextureFilterCapability_MipLinear:
            return (filter_caps & D3DPTFILTERCAPS_MIPFLINEAR) != 0;
        case RenderTextureFilterCapability_MinAnisotropic:
            return (filter_caps & D3DPTFILTERCAPS_MINFANISOTROPIC) != 0;
        case RenderTextureFilterCapability_MagAnisotropic:
            return (filter_caps & D3DPTFILTERCAPS_MAGFANISOTROPIC) != 0;
        default:
            return false;
    }
}

void Renderer::Apply_Texture(unsigned stage, TextureBaseClass * texture)
{
    DX8Wrapper::Set_DX8_Texture(stage, (texture != nullptr) ? texture->Peek_D3D_Base_Texture() : nullptr);
}

void Renderer::Bind_Texture_Raw(unsigned int stage, TextureBaseClass * texture)
{
    IDirect3DBaseTexture8 * raw = (texture != nullptr) ? texture->Peek_D3D_Base_Texture() : nullptr;
    DX8CALL(SetTexture(stage, raw));
}

void Renderer::Set_Texture_Min_Mag_Filter(unsigned stage,
                                            RenderTextureFilter min_filter,
                                            RenderTextureFilter mag_filter)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MINFILTER, To_D3D_Texture_Filter(min_filter));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAGFILTER, To_D3D_Texture_Filter(mag_filter));
}

void Renderer::Set_Texture_Mip_Filter(unsigned stage, RenderTextureFilter mip_filter)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MIPFILTER, To_D3D_Texture_Filter(mip_filter));
}

void Renderer::Set_Texture_Max_Anisotropy(unsigned stage, unsigned max_anisotropy)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAXANISOTROPY, max_anisotropy);
}
