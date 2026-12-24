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

// An implementation of Renderer.h that draws nothing. Platforms without a graphics backend use it.
//
// It claims to support everything that the game can use, so that loading takes the same route as on real
// hardware. It keeps the state that callers read back: the resolution, the transforms, and the draw state that
// the sorting renderer copies. Changes to any other state are ignored.

#include "WW3D2/Renderer.h"

#include "WW3D2/rddesc.h"
#include "WW3D2/renderstate.h"
#include "WW3D2/RenderResources.h"
#include "WW3D2/RenderSubsystems.h"
#include "WW3D2/surfaceclass.h"
#include "Lib/BaseType.h"
#include "WWDebug/wwdebug.h"
#include "WWLib/thread.h"

// The engine declares these two itself, because it does not include the headers of this library. Every backend
// defines them.
bool DX8Wrapper_IsWindowed = true; // Asserts and crash reports only show a message box in a window.
int DX8Wrapper_PreserveFPU = 0; // Only Direct3D changes the precision of the FPU.

namespace
{

const char DEVICE_NAME[] = "No graphics device";
const unsigned MAX_TEXTURE_EXTENT = 4096;

struct Resolution
{
    int width = 640;
    int height = 480;
    int bits = 32;
    bool windowed = true;
};

bool Initialized = false;
bool Subsystems_Initialized = false;
bool Triangle_Draw_Enabled = true;
unsigned Render_Thread_ID = 0;
int Texture_Bitdepth = 32;
int Swap_Interval = 0;
int Multisample_Count = 1;
RenderColorWriteMask Color_Write_Mask = RenderColorWrite_RGB | RenderColorWrite_Alpha;
Resolution Device_Resolution;
bool Render_To_Texture = false;
int Render_Target_Width = 0;
int Render_Target_Height = 0;
Matrix4x4 Projection(true);

struct DrawState : RenderStateStruct
{
    DrawState()
    {
        for (unsigned i = 0; i < MAX_VERTEX_STREAMS; ++i)
        {
            vertex_buffer_types[i] = BUFFER_TYPE_INVALID;
        }
        index_buffer_type = BUFFER_TYPE_INVALID;
        vba_offset = 0;
        vba_count = 0;
        iba_offset = 0;
        index_base_offset = 0;
        for (unsigned i = 0; i < ARRAY_SIZE(LightEnable); ++i)
        {
            LightEnable[i] = false;
        }
        world.Make_Identity();
        view.Make_Identity();
    }
};

// Shutdown releases the objects that this refers to.
DrawState State;

// The engine references tell the owner of a dynamic buffer that it is still in use.
void Add_Engine_Refs(const RenderStateStruct & state)
{
    if (state.index_buffer != nullptr)
    {
        state.index_buffer->Add_Engine_Ref();
    }
    for (unsigned i = 0; i < MAX_VERTEX_STREAMS; ++i)
    {
        if (state.vertex_buffers[i] != nullptr)
        {
            state.vertex_buffers[i]->Add_Engine_Ref();
        }
    }
}

void Release_Engine_Refs(const RenderStateStruct & state)
{
    if (state.index_buffer != nullptr)
    {
        state.index_buffer->Release_Engine_Ref();
    }
    for (unsigned i = 0; i < MAX_VERTEX_STREAMS; ++i)
    {
        if (state.vertex_buffers[i] != nullptr)
        {
            state.vertex_buffers[i]->Release_Engine_Ref();
        }
    }
}

void Set_State_Vertex_Buffer(VertexBufferClass * buffer, unsigned type, unsigned stream)
{
    if (State.vertex_buffers[stream] != nullptr)
    {
        State.vertex_buffers[stream]->Release_Engine_Ref();
    }
    REF_PTR_SET(State.vertex_buffers[stream], buffer);
    State.vertex_buffer_types[stream] = type;
    if (buffer != nullptr)
    {
        buffer->Add_Engine_Ref();
    }
}

void Set_State_Index_Buffer(IndexBufferClass * buffer, unsigned type, unsigned index_base_offset)
{
    if (State.index_buffer != nullptr)
    {
        State.index_buffer->Release_Engine_Ref();
    }
    REF_PTR_SET(State.index_buffer, buffer);
    State.index_buffer_type = type;
    State.index_base_offset = check_cast<unsigned short>(index_base_offset);
    if (buffer != nullptr)
    {
        buffer->Add_Engine_Ref();
    }
}

} // namespace

bool Renderer::Init(void * /*window*/, bool /*lite*/)
{
    WWASSERT(!Initialized);
    if (Initialized)
    {
        return true;
    }

    WWDEBUG_SAY(("Renderer: This build has no graphics backend. Nothing will be drawn."));
    Render_Thread_ID = ThreadClass::_Get_Current_Thread_ID();
    Initialized = true;
    return true;
}

void Renderer::Shutdown()
{
    if (Initialized)
    {
        Release_Render_State();
    }
    if (Subsystems_Initialized)
    {
        RenderSubsystems::Shutdown();
        Subsystems_Initialized = false;
    }
    Initialized = false;
}

bool Renderer::Is_Initialized()
{
    return Initialized;
}

bool Renderer::Is_Render_Thread()
{
    return ThreadClass::_Get_Current_Thread_ID() == Render_Thread_ID;
}

RenderDeviceStatus Renderer::Get_Device_Status()
{
    return RenderDeviceStatus_None;
}

bool Renderer::Recover_Device()
{
    return true;
}

void Renderer::Set_Cleanup_Hook(DX8_CleanupHook * /*hook*/)
{
    // There is no device that could be reset.
}

bool Renderer::Is_Debug_Runtime()
{
    return false;
}

int Renderer::Get_Render_Device_Count()
{
    return 1;
}

int Renderer::Get_Render_Device()
{
    return 0;
}

const char * Renderer::Get_Render_Device_Name(int /*device_index*/)
{
    return DEVICE_NAME;
}

const RenderDeviceDescClass & Renderer::Get_Render_Device_Desc(int /*device_index*/)
{
    static RenderDeviceDescClass description;
    if (description.ResArray.Count() == 0)
    {
        description.set_device_name(DEVICE_NAME);
        description.add_resolution(800, 600, 32);
        description.add_resolution(1024, 768, 32);
        description.add_resolution(1280, 720, 32);
        description.add_resolution(1920, 1080, 32);
    }
    return description;
}

bool Renderer::Set_Any_Render_Device()
{
    return true;
}

bool Renderer::Set_Next_Render_Device()
{
    return true;
}

bool Renderer::Set_Render_Device(const char * /*device_name*/, int width, int height, int bits, int windowed, bool resize_window)
{
    return Set_Render_Device(0, width, height, bits, windowed, resize_window);
}

bool Renderer::Set_Render_Device(int /*device*/, int width, int height, int bits, int windowed, bool resize_window, bool /*reset_device*/, bool /*restore_assets*/)
{
    if (!Set_Device_Resolution(width, height, bits, windowed, resize_window))
    {
        return false;
    }
    if (!Subsystems_Initialized)
    {
        RenderSubsystems::Init();
        Subsystems_Initialized = true;
    }
    return true;
}

bool Renderer::Set_Device_Resolution(int width, int height, int bits, int windowed, bool /*resize_window*/)
{
    if (width != -1)
    {
        Device_Resolution.width = width;
    }
    if (height != -1)
    {
        Device_Resolution.height = height;
    }
    if (bits != -1)
    {
        Device_Resolution.bits = bits;
    }
    if (windowed != -1)
    {
        Device_Resolution.windowed = windowed != 0;
    }
    DX8Wrapper_IsWindowed = Device_Resolution.windowed;
    return true;
}

bool Renderer::Toggle_Windowed()
{
    Device_Resolution.windowed = !Device_Resolution.windowed;
    DX8Wrapper_IsWindowed = Device_Resolution.windowed;
    return true;
}

// There are no device settings to keep.

bool Renderer::Save_Render_Device_Settings(const char * /*sub_key*/)
{
    return false;
}

bool Renderer::Save_Render_Device_Settings(const char * /*sub_key*/, int /*device*/, int /*width*/, int /*height*/, int /*depth*/, bool /*windowed*/, int /*texture_depth*/)
{
    return false;
}

bool Renderer::Load_Render_Device_Settings(const char * /*sub_key*/, bool /*resize_window*/)
{
    return false;
}

bool Renderer::Load_Render_Device_Settings(const char * /*sub_key*/, char * /*device*/, int /*device_len*/, int & /*width*/, int & /*height*/, int & /*depth*/, int & /*windowed*/, int & /*texture_depth*/)
{
    return false;
}

void Renderer::Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    width = Device_Resolution.width;
    height = Device_Resolution.height;
    bits = Device_Resolution.bits;
    windowed = Device_Resolution.windowed;
}

void Renderer::Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    Get_Device_Resolution(width, height, bits, windowed);
    if (Render_To_Texture)
    {
        width = Render_Target_Width;
        height = Render_Target_Height;
    }
}

int Renderer::Get_Device_Resolution_Width()
{
    return Device_Resolution.width;
}

int Renderer::Get_Device_Resolution_Height()
{
    return Device_Resolution.height;
}

bool Renderer::Is_Windowed()
{
    return Device_Resolution.windowed;
}

int Renderer::Get_Texture_Bitdepth()
{
    return Texture_Bitdepth;
}

void Renderer::Set_Texture_Bitdepth(int bitdepth)
{
    Texture_Bitdepth = bitdepth;
}

int Renderer::Get_Swap_Interval()
{
    return Swap_Interval;
}

void Renderer::Set_Swap_Interval(int swap)
{
    Swap_Interval = swap;
}

int Renderer::Get_Multisample_Count()
{
    return Multisample_Count;
}

void Renderer::Set_Multisample_Count(int count)
{
    Multisample_Count = count;
}

bool Renderer::Has_Stencil()
{
    return true;
}

WW3DFormat Renderer::Get_Back_Buffer_Format()
{
    return WW3D_FORMAT_X8R8G8B8;
}

SurfaceClass * Renderer::Get_Back_Buffer()
{
    // A black picture of the right size, so that screen shots work.
    return NEW_REF(SurfaceClass, (Device_Resolution.width, Device_Resolution.height, Get_Back_Buffer_Format()));
}

bool Renderer::Supports_Texture_Format(WW3DFormat format)
{
    return format > WW3D_FORMAT_UNKNOWN && format < WW3D_FORMAT_COUNT;
}

bool Renderer::Supports_DXTC()
{
    return true;
}

bool Renderer::Supports_Dot3()
{
    return true;
}

bool Renderer::Supports_Point_Sprites()
{
    return true;
}

bool Renderer::Supports_NPatches()
{
    return false;
}

bool Renderer::Supports_Bump_Envmap()
{
    return true;
}

bool Renderer::Supports_Bump_Envmap_Luminance()
{
    return true;
}

bool Renderer::Supports_ZBias()
{
    return true;
}

bool Renderer::Supports_Color_Write_Mask()
{
    return true;
}

int Renderer::Get_Max_Textures_Per_Pass()
{
    return MAX_TEXTURE_STAGES;
}

void Renderer::Get_Texture_Limits(RenderTextureLimits & limits)
{
    limits.max_width = MAX_TEXTURE_EXTENT;
    limits.max_height = MAX_TEXTURE_EXTENT;
    limits.max_volume_extent = MAX_TEXTURE_EXTENT;
    limits.max_aspect_ratio = 0;
}

bool Renderer::Supports_Texture_Filter(RenderTextureFilterCapability /*capability*/)
{
    return true;
}

void Renderer::Begin_Statistics() {}
void Renderer::End_Statistics() {}
void Renderer::Set_Gamma(float /*gamma*/, float /*bright*/, float /*contrast*/, bool /*calibrate*/, bool /*uselimit*/) {}
void Renderer::Begin_Scene() {}
void Renderer::End_Scene(bool /*flip_frame*/) {}
void Renderer::Flip_To_Primary() {}
void Renderer::Clear(bool /*clear_color*/, bool /*clear_z_stencil*/, const Vector3 & /*color*/, float /*dest_alpha*/, float /*z*/, unsigned int /*stencil*/) {}
void Renderer::Set_Viewport(const RenderViewport & /*viewport*/) {}
void Renderer::Invalidate_Cached_Render_States() {}

void Renderer::Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * /*ztexture*/)
{
    WWASSERT(texture != nullptr);
    Render_Target_Width = texture->Get_Width();
    Render_Target_Height = texture->Get_Height();
    Render_To_Texture = true;
}

void Renderer::Set_Default_Render_Target()
{
    Render_To_Texture = false;
}

bool Renderer::Is_Render_To_Texture()
{
    return Render_To_Texture;
}

void Renderer::Set_Shader(const ShaderClass & shader)
{
    State.shader = shader;
}

void Renderer::Set_Material(const VertexMaterialClass * material)
{
    REF_PTR_SET(State.material, const_cast<VertexMaterialClass *>(material));
}

void Renderer::Apply_Material_State(const RenderMaterialState & /*material*/) {}
void Renderer::Set_Material_Color_Source(RenderMaterialColorSource /*ambient_source*/, RenderMaterialColorSource /*diffuse_source*/, RenderMaterialColorSource /*emissive_source*/) {}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass * texture)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    REF_PTR_SET(State.Textures[stage], texture);
}

void Renderer::Apply_Texture(unsigned /*stage*/, TextureBaseClass * /*texture*/) {}
void Renderer::Bind_Texture_Raw(unsigned int /*stage*/, TextureBaseClass * /*texture*/) {}
void Renderer::Apply_Render_State_Changes() {}

void Renderer::Get_Render_State(RenderStateStruct & state)
{
    state = State;
}

void Renderer::Set_Render_State(const RenderStateStruct & state)
{
    Release_Engine_Refs(State);
    static_cast<RenderStateStruct &>(State) = state;
    Add_Engine_Refs(State);
}

void Renderer::Release_Render_State()
{
    Release_Engine_Refs(State);
    for (unsigned i = 0; i < MAX_VERTEX_STREAMS; ++i)
    {
        REF_PTR_RELEASE(State.vertex_buffers[i]);
    }
    REF_PTR_RELEASE(State.index_buffer);
    REF_PTR_RELEASE(State.material);
    for (unsigned i = 0; i < MAX_TEXTURE_STAGES; ++i)
    {
        REF_PTR_RELEASE(State.Textures[i]);
    }
}

void Renderer::Set_Lighting_Enable(bool /*enable*/) {}
void Renderer::Set_Specular_Enable(bool /*enable*/) {}
void Renderer::Set_Normalize_Normals_Enable(bool /*enable*/) {}
void Renderer::Set_Depth_Compare(RenderCompare /*compare*/) {}
void Renderer::Set_Depth_Test_Enable(bool /*enable*/) {}
void Renderer::Set_Depth_Write_Enable(bool /*enable*/) {}
void Renderer::Set_Z_Bias(unsigned /*bias*/) {}
void Renderer::Set_Fill_Mode(RenderFillMode /*mode*/) {}

void Renderer::Set_Color_Write_Mask(RenderColorWriteMask mask)
{
    Color_Write_Mask = mask;
}

RenderColorWriteMask Renderer::Get_Color_Write_Mask()
{
    return Color_Write_Mask;
}

void Renderer::Set_Alpha_Blend_Enable(bool /*enable*/) {}
void Renderer::Set_Blend_Factors(RenderBlend /*src*/, RenderBlend /*dest*/) {}
void Renderer::Set_Blend_Op(RenderBlendOp /*op*/) {}
void Renderer::Set_Stencil_Enable(bool /*enable*/) {}
void Renderer::Set_Stencil_Compare(RenderCompare /*compare*/) {}
void Renderer::Set_Stencil_Ref(unsigned /*ref*/) {}
void Renderer::Set_Stencil_Mask(unsigned /*mask*/) {}
void Renderer::Set_Stencil_Write_Mask(unsigned /*mask*/) {}
void Renderer::Set_Stencil_Fail_Op(RenderStencilOp /*op*/) {}
void Renderer::Set_Stencil_ZFail_Op(RenderStencilOp /*op*/) {}
void Renderer::Set_Stencil_Pass_Op(RenderStencilOp /*op*/) {}
void Renderer::Set_Alpha_Test_Enable(bool /*enable*/) {}
void Renderer::Set_Alpha_Test_Compare(RenderCompare /*compare*/) {}
void Renderer::Set_Alpha_Test_Reference(unsigned /*ref*/) {}

void Renderer::Set_Triangle_Draw_Enable(bool enable)
{
    Triangle_Draw_Enabled = enable;
}

bool Renderer::Is_Triangle_Draw_Enabled()
{
    return Triangle_Draw_Enabled;
}

void * Renderer::Lock_Vertices(DX8VertexBufferClass * vb, unsigned start_vertex, unsigned vertex_count, RenderLockFlags flags)
{
    const unsigned vertex_size = vb->FVF_Info().Get_FVF_Size();
    return RenderResources::Lock_Vertex_Buffer(vb->Get_DX8_Vertex_Buffer(), start_vertex * vertex_size, vertex_count * vertex_size, flags);
}

void Renderer::Unlock_Vertices(DX8VertexBufferClass * vb)
{
    RenderResources::Unlock_Vertex_Buffer(vb->Get_DX8_Vertex_Buffer());
}

void Renderer::Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream)
{
    WWASSERT(stream < MAX_VERTEX_STREAMS);
    State.vba_offset = 0;
    State.vba_count = 0;
    Set_State_Vertex_Buffer(const_cast<VertexBufferClass *>(vb), vb != nullptr ? vb->Type() : unsigned(BUFFER_TYPE_INVALID), stream);
}

void Renderer::Set_Vertex_Buffer(const DynamicVBAccessClass & vba)
{
    for (unsigned stream = 1; stream < MAX_VERTEX_STREAMS; ++stream)
    {
        Set_State_Vertex_Buffer(nullptr, BUFFER_TYPE_INVALID, stream);
    }
    State.vba_offset = vba.VertexBufferOffset;
    State.vba_count = vba.Get_Vertex_Count();
    Set_State_Vertex_Buffer(vba.VertexBuffer, vba.Get_Type(), 0);
}

void Renderer::Set_Index_Buffer(const IndexBufferClass * ib, unsigned int index_base_offset)
{
    State.iba_offset = 0;
    Set_State_Index_Buffer(const_cast<IndexBufferClass *>(ib), ib != nullptr ? ib->Type() : unsigned(BUFFER_TYPE_INVALID), index_base_offset);
}

void Renderer::Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned int index_base_offset)
{
    State.iba_offset = iba.IndexBufferOffset;
    Set_State_Index_Buffer(iba.IndexBuffer, iba.Get_Type(), index_base_offset);
}

void Renderer::Set_Index_Buffer_Index_Offset(unsigned offset)
{
    State.index_base_offset = check_cast<unsigned short>(offset);
}

void Renderer::Draw_Triangles(unsigned int /*buffer_type*/, unsigned int /*start_index*/, unsigned int /*polygon_count*/, unsigned int /*min_vertex_index*/, unsigned int /*vertex_count*/) {}
void Renderer::Draw_Triangles(unsigned int /*start_index*/, unsigned int /*polygon_count*/, unsigned int /*min_vertex_index*/, unsigned int /*vertex_count*/) {}
void Renderer::Draw_Strip(unsigned int /*start_index*/, unsigned int /*polygon_count*/, unsigned int /*min_vertex_index*/, unsigned int /*vertex_count*/) {}
void Renderer::Draw_Screen_Space_Strip(const RenderScreenVertex * /*vertices*/, unsigned int /*vertex_count*/) {}

void Renderer::Set_Transform(RenderTransform transform, const Matrix4x4 & m)
{
    switch (transform)
    {
    case RenderTransform_World:
        State.world = m;
        break;
    case RenderTransform_View:
        State.view = m;
        break;
    case RenderTransform_Projection:
        Projection = m;
        break;
    }
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix3D & m)
{
    Set_Transform(transform, Matrix4x4(m));
}

void Renderer::Apply_World_And_View_Transform(const Matrix4x4 & /*world*/, const Matrix4x4 & /*view*/) {}

void Renderer::Get_Transform(RenderTransform transform, Matrix4x4 & m)
{
    switch (transform)
    {
    case RenderTransform_World:
        m = State.world;
        break;
    case RenderTransform_View:
        m = State.view;
        break;
    case RenderTransform_Projection:
        m = Projection;
        break;
    }
}

void Renderer::Set_Texture_Transform(unsigned /*stage*/, const Matrix4x4 & /*m*/) {}
void Renderer::Set_Texture_Coord_Source(unsigned /*stage*/, RenderTexcoordSource /*source*/, unsigned /*uv_array_index*/) {}
void Renderer::Set_Texture_Transform_Count(unsigned /*stage*/, unsigned /*coord_count*/) {}
void Renderer::Set_Texture_Transform_Count_Projected(unsigned /*stage*/, unsigned /*coord_count*/) {}
void Renderer::Set_Texture_Min_Mag_Filter(unsigned /*stage*/, RenderTextureFilter /*min_filter*/, RenderTextureFilter /*mag_filter*/) {}
void Renderer::Set_Texture_Mip_Filter(unsigned /*stage*/, RenderTextureFilter /*mip_filter*/) {}
void Renderer::Set_Texture_Max_Anisotropy(unsigned /*stage*/, unsigned /*max_anisotropy*/) {}
void Renderer::Set_Texture_Address(unsigned /*stage*/, RenderTextureAddress /*u_address*/, RenderTextureAddress /*v_address*/) {}
void Renderer::Set_Texture_Border_Address(unsigned /*stage*/, unsigned /*argb*/) {}
void Renderer::Set_Texture_Stage_Modulate(unsigned /*stage*/) {}
void Renderer::Set_Texture_Color_Arg2_Constant(unsigned /*stage*/) {}
void Renderer::Set_Constant_Color(unsigned /*argb*/) {}
void Renderer::Set_Texture_Bump_Matrix(unsigned /*stage*/, float /*m00*/, float /*m01*/, float /*m10*/, float /*m11*/) {}
void Renderer::Set_Texture_Stages_Grayscale() {}

void Renderer::Set_World_Identity()
{
    State.world.Make_Identity();
}

void Renderer::Set_View_Identity()
{
    State.view.Make_Identity();
}

void Renderer::Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float /*znear*/, float /*zfar*/)
{
    Projection = matrix;
}

// The draw state keeps all lights off, because nothing reads them back.
void Renderer::Set_Ambient(const Vector3 & /*color*/) {}
void Renderer::Set_Light_Environment(LightEnvironmentClass * /*light_env*/) {}
void Renderer::Set_Light(unsigned /*index*/, const LightClass & /*light*/) {}
void Renderer::Clear_Light(unsigned /*index*/) {}
void Renderer::Apply_Light(unsigned /*index*/, const RenderLightState * /*light*/) {}
void Renderer::Set_Fog(bool /*enable*/, const Vector3 & /*color*/, float /*start*/, float /*end*/) {}
void Renderer::Set_Fog_Enable(bool /*enable*/) {}
void Renderer::Set_Fog_Color(unsigned /*argb*/) {}
