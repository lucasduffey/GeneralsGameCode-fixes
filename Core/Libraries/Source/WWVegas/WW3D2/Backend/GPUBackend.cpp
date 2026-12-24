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

// The implementation of Renderer.h for the platforms without Direct3D. It keeps the state that Direct3D 8 would keep,
// and hands it to GPUDevice with every draw call.
//
// Without a window there is no device, as in headless mode. Then it only keeps the state, claims to support
// everything that the game can use, and draws nothing.
//
// Not supported yet: cube, volume and bump textures, and border colors.
// The first use of each is written to the debug log.

#include "GPUBackend.h"

#include "FixedFunctionLight.h"
#include "GPUDevice.h"
#include "ImageConversion.h"
#include "MemoryResources.h"

#include "WW3D2/Renderer.h"

#include "WW3D2/colorconvert.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/lightenvironment.h"
#include "WW3D2/rddesc.h"
#include "WW3D2/render2d.h"
#include "WW3D2/renderlight.h"
#include "WW3D2/renderstate.h"
#include "WW3D2/RenderResources.h"
#include "WW3D2/RenderSubsystems.h"
#include "WW3D2/sortingrenderer.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/gammaramp.h"
#include "WW3D2/PixelProgram.h"
#include "WW3D2/VertexSway.h"
#include "WW3D2/ww3d.h"
#include "Lib/BaseType.h"
#include "WWDebug/wwdebug.h"
#include "WWLib/thread.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <set>
#include <string>

using namespace FixedFunction;

// The engine declares these two itself, because it does not include the headers of this library. Every backend
// defines them.
bool DX8Wrapper_IsWindowed = true; // Asserts and crash reports only show a message box in a window.
int DX8Wrapper_PreserveFPU = 0; // Only Direct3D changes the precision of the FPU.

namespace
{

const char NO_DEVICE_NAME[] = "No graphics device";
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
Resolution Device_Resolution;
TextureClass * Render_Target = nullptr; // Holds a reference. Null is the picture for the window.
TextureClass * Screen_Render_Target = nullptr; // Holds a reference. Takes the place of the picture until it is null.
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
            Lights[i] = RenderLightState();
            LightEnable[i] = false;
        }
        world.Make_Identity();
        view.Make_Identity();
    }
};

// Shutdown releases the objects that this refers to.
DrawState State;

typedef unsigned ChangeMask;
enum ChangeMask_ : ChangeMask
{
    Change_Shader = 1 << 0,
    Change_Material = 1 << 1,
    Change_Texture0 = 1 << 2, // Followed by the other stages.
    Change_Light0 = Change_Texture0 << MAX_TEXTURE_STAGES, // Followed by the other lights.
    Change_All = ~0u
};

// What Apply_Render_State_Changes has to do. The calls that change the state directly, such as Set_Depth_Compare,
// last until then.
ChangeMask Changes = Change_All;

std::unique_ptr<GPUDevice> Device;
void * Window = nullptr;
Matrix4x4 Applied_World(true);
Matrix4x4 Applied_View(true);
RenderLightState Applied_Lights[LIGHT_COUNT];
bool Applied_Light_Enable[LIGHT_COUNT] = {};
unsigned Ambient_Color = 0; // ARGB
unsigned Stencil_Reference = 0;
IDirect3DBaseTexture8 * Bound_Textures[STAGE_COUNT] = {}; // Holds references.
SamplerState Samplers[STAGE_COUNT];

StageOperation To_Stage_Operation(RenderStageOp op)
{
    switch (op)
    {
    case RenderStageOp_SelectArg1:
        return StageOperation_SelectArg1;
    case RenderStageOp_SelectArg2:
        return StageOperation_SelectArg2;
    case RenderStageOp_Modulate:
        return StageOperation_Modulate;
    case RenderStageOp_Add:
        return StageOperation_Add;
    case RenderStageOp_BlendCurrentAlpha:
        return StageOperation_BlendCurrentAlpha;
    default:
        return StageOperation_Disable;
    }
}

StageArgument To_Stage_Argument(RenderStageArg arg)
{
    switch (arg)
    {
    case RenderStageArg_Diffuse:
        return StageArgument_Diffuse;
    case RenderStageArg_DiffuseAlpha:
        return StageArgument_DiffuseAlpha;
    case RenderStageArg_Texture:
        return StageArgument_Texture;
    default:
        return StageArgument_Current;
    }
}

// A feature that is missing here is reported once.
void Report_Missing(const char * feature)
{
    static std::set<std::string> reported;
    if (Device != nullptr && reported.insert(feature).second)
    {
        WWDEBUG_SAY(("Renderer: Not supported yet: %s", feature));
    }
}

void Copy_Matrix(float (&destination)[4][4], const Matrix4x4 & source)
{
    for (int row = 0; row < 4; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            destination[row][column] = source[row][column];
        }
    }
}

void Copy_Color(float (&destination)[4], unsigned argb)
{
    for (unsigned channel = 0; channel < 4; ++channel)
    {
        const unsigned shift = channel < 3 ? 16 - channel * 8 : 24;
        destination[channel] = float(argb >> shift & 0xff) / 255.0f;
    }
}

void Bind_Texture(unsigned stage, IDirect3DBaseTexture8 * texture)
{
    if (stage >= STAGE_COUNT || Bound_Textures[stage] == texture)
    {
        return;
    }
    if (texture != nullptr)
    {
        RenderResources::Add_Texture_Ref(texture);
    }
    if (Bound_Textures[stage] != nullptr)
    {
        RenderResources::Release_Texture(Bound_Textures[stage]);
    }
    Bound_Textures[stage] = texture;
}

// Copies the texture to the graphics card when it has changed.
std::shared_ptr<GPUTexture> Get_GPU_Texture(IDirect3DBaseTexture8 * texture)
{
    if (texture == nullptr)
    {
        return nullptr;
    }
    if (texture->kind != MemoryResources::TextureKind_Flat)
    {
        Report_Missing("Cube and volume textures");
        return nullptr;
    }

    const unsigned revision = texture->Get_Revision();
    if (texture->gpu_texture == nullptr || texture->gpu_revision != revision || texture->gpu_first_level != texture->first_level)
    {
        texture->gpu_texture = ImageConversion::Create_GPU_Texture(*Device, *texture);
        texture->gpu_revision = revision;
        texture->gpu_first_level = texture->first_level;
        if (texture->gpu_texture == nullptr)
        {
            Report_Missing("A texture format");
        }
    }
    return texture->gpu_texture;
}

// Call when the graphics card changes a texture. The engine reads the pixels from the graphics card if it locks the
// texture.
void Mark_Texture_Changed(const IDirect3DBaseTexture8 & texture)
{
    if (texture.images[0]->read_back == nullptr)
    {
        texture.images[0]->read_back = [gpu_texture = texture.gpu_texture](std::vector<unsigned char> & pixels)
        {
            if (Device != nullptr && Device->End_Frame())
            {
                Device->Read_Pixels(*gpu_texture, pixels);
            }
        };
    }
}

// Call before every change of the picture.
void Mark_Target_Changed()
{
    if (Render_Target != nullptr)
    {
        Mark_Texture_Changed(*Render_Target->Peek_D3D_Base_Texture());
    }
}

// Such a target always reads as opaque.
bool Has_Target_Alpha()
{
    return Render_Target == nullptr || Render_Target->Get_Texture_Format() != WW3D_FORMAT_X8R8G8B8;
}

VertexLayout Get_Vertex_Layout(const FVFInfoClass & info)
{
    const unsigned format = info.Get_FVF();
    VertexLayout layout;
    layout.size = info.Get_FVF_Size();
    layout.position = info.Get_Location_Offset();
    layout.position_has_w = (format & VERTEX_FORMAT_POSITION_MASK) == VERTEX_FORMAT_XYZRHW;
    if ((format & VERTEX_FORMAT_NORMAL) != 0)
    {
        layout.normal = info.Get_Normal_Offset();
    }
    if ((format & VERTEX_FORMAT_DIFFUSE) != 0)
    {
        layout.diffuse = info.Get_Diffuse_Offset();
    }
    if ((format & VERTEX_FORMAT_SPECULAR) != 0)
    {
        layout.specular = info.Get_Specular_Offset();
    }
    const unsigned texcoord_count = (format & VERTEX_FORMAT_TEXCOUNT_MASK) >> VERTEX_FORMAT_TEXCOUNT_SHIFT;
    for (unsigned i = 0; i < std::min(texcoord_count, TEXCOORD_COUNT); ++i)
    {
        layout.texcoord[i] = info.Get_Tex_Offset(i);
    }
    return layout;
}

// A material that takes a color from vertices without that color uses its own one.
void Limit_Color_Source(std::int32_t & source, const VertexLayout & layout)
{
    const bool is_missing = (source == RenderMaterialColorSource_Color1 && layout.diffuse == NO_VERTEX_ATTRIBUTE)
        || (source == RenderMaterialColorSource_Color2 && layout.specular == NO_VERTEX_ATTRIBUTE);
    if (is_missing)
    {
        source = RenderMaterialColorSource_Material;
    }
}

// Draws with the applied state.
void Submit(const VertexLayout & layout, bool is_strip, const unsigned char * vertices, unsigned vertex_count,
    const unsigned short * indices, unsigned index_count, int index_offset)
{
    GPUDraw draw = {};
    draw.pipeline = GPUBackend::Pipeline;
    if (!Has_Target_Alpha())
    {
        draw.pipeline.color_write_mask &= ~unsigned(RenderColorWrite_Alpha);
    }
    draw.pipeline.layout = layout;
    draw.pipeline.is_strip = is_strip;
    if (draw.pipeline.blend_enable == 0)
    {
        // Unused values would only create more pipelines.
        draw.pipeline.blend_source = RenderBlend_One;
        draw.pipeline.blend_destination = RenderBlend_Zero;
        draw.pipeline.blend_operation = RenderBlendOp_Add;
    }
    if (draw.pipeline.stencil_enable == 0)
    {
        const PipelineState unused;
        draw.pipeline.stencil_compare = unused.stencil_compare;
        draw.pipeline.stencil_fail = unused.stencil_fail;
        draw.pipeline.stencil_depth_fail = unused.stencil_depth_fail;
        draw.pipeline.stencil_pass = unused.stencil_pass;
        draw.pipeline.stencil_read_mask = unused.stencil_read_mask;
        draw.pipeline.stencil_write_mask = unused.stencil_write_mask;
    }
    draw.vertex_state = GPUBackend::Vertex;
    draw.vertex_state.position_in_pixels = layout.position_has_w ? 1.0f : 0.0f;
    Copy_Matrix(draw.vertex_state.world_view_projection, Projection * Applied_View * Applied_World);
    Set_World_View(draw.vertex_state, Applied_View * Applied_World);
    if (draw.vertex_state.lighting_enable != 0)
    {
        for (unsigned i = 0; i < LIGHT_COUNT; ++i)
        {
            draw.vertex_state.light[i] = Applied_Light_Enable[i] ? Make_Light(Applied_Lights[i], Applied_View) : Light();
        }
        Limit_Color_Source(draw.vertex_state.material.ambient_source, layout);
        Limit_Color_Source(draw.vertex_state.material.diffuse_source, layout);
        Limit_Color_Source(draw.vertex_state.material.emissive_source, layout);
    }
    draw.pixel_state = GPUBackend::Pixel;
    if (!GPUBackend::Alpha_Test_Enabled)
    {
        draw.pixel_state.alpha_compare = RenderCompare_Always;
    }
    const bool uses_all_textures = draw.pixel_state.program != PixelProgram::None;
    for (unsigned stage = 0; stage < STAGE_COUNT && (uses_all_textures || draw.pixel_state.color_stage[stage].operation != StageOperation_Disable); ++stage)
    {
        draw.textures[stage] = Get_GPU_Texture(Bound_Textures[stage]);
        draw.samplers[stage] = Samplers[stage];
    }
    draw.vertices = vertices;
    draw.vertex_count = vertex_count;
    draw.indices = indices;
    draw.index_count = index_count;
    draw.index_offset = index_offset;
    draw.stencil_reference = Stencil_Reference;
    Mark_Target_Changed();
    Device->Draw(draw);
}

bool Is_Device_Buffer(unsigned type)
{
    return type == BUFFER_TYPE_DX8 || type == BUFFER_TYPE_DYNAMIC_DX8;
}

void Draw_Indexed(bool is_strip, unsigned start_index, unsigned polygon_count)
{
    Renderer::Apply_Render_State_Changes();
    if (Device == nullptr || !Triangle_Draw_Enabled || polygon_count == 0)
    {
        return;
    }
    if (!Is_Device_Buffer(State.vertex_buffer_types[0]) || !Is_Device_Buffer(State.index_buffer_type))
    {
        WWASSERT_PRINT(0, "Only the sorting renderer can draw from a sorting buffer");
        return;
    }
    if (State.vertex_buffers[1] != nullptr)
    {
        Report_Missing("A second vertex buffer");
    }

    const FVFInfoClass & info = State.vertex_buffers[0]->FVF_Info();
    const std::vector<unsigned char> & vertices = static_cast<DX8VertexBufferClass *>(State.vertex_buffers[0])->Get_DX8_Vertex_Buffer()->data;
    const std::vector<unsigned char> & index_data = static_cast<DX8IndexBufferClass *>(State.index_buffer)->Get_DX8_Index_Buffer()->data;
    const unsigned index_count = is_strip ? polygon_count + 2 : polygon_count * 3;
    const std::size_t first_index = std::size_t(start_index) + State.iba_offset;
    if (info.Get_FVF_Size() == 0 || (first_index + index_count) * sizeof(unsigned short) > index_data.size())
    {
        WWASSERT_PRINT(0, "The draw call reads outside the index buffer");
        return;
    }

    // Only the vertices in use are copied. The indices tell which these are.
    const unsigned short * indices = reinterpret_cast<const unsigned short *>(index_data.data()) + first_index;
    const auto range = std::minmax_element(indices, indices + index_count);
    const std::size_t first_vertex = std::size_t(*range.first) + State.index_base_offset + State.vba_offset;
    const unsigned vertex_count = *range.second - *range.first + 1u;
    if ((first_vertex + vertex_count) * info.Get_FVF_Size() > vertices.size())
    {
        WWASSERT_PRINT(0, "The draw call reads outside the vertex buffer");
        return;
    }
    Submit(Get_Vertex_Layout(info), is_strip, vertices.data() + first_vertex * info.Get_FVF_Size(), vertex_count, indices, index_count, -int(*range.first));
}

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

PipelineState GPUBackend::Pipeline;
VertexState GPUBackend::Vertex = {};
PixelState GPUBackend::Pixel;
bool GPUBackend::Alpha_Test_Enabled = false;
bool GPUBackend::Scene_Fog_Enabled = false;
unsigned GPUBackend::Scene_Fog_Color = 0;

bool Renderer::Init(void * window, bool /*lite*/)
{
    WWASSERT(!Initialized);
    if (Initialized)
    {
        return true;
    }

    if (window != nullptr)
    {
        Device = GPUDevice::Create(window);
        if (Device == nullptr)
        {
            WWDEBUG_SAY(("Renderer: There is no graphics card with Metal or Vulkan"));
            return false;
        }
        WWDEBUG_SAY(("Renderer: Drawing with %s", Device->Get_Driver_Name()));
    }
    Render2DClass::Set_Screen_Resolution(RectClass(0, 0, Device_Resolution.width, Device_Resolution.height));
    Window = window;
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
    for (unsigned stage = 0; stage < STAGE_COUNT; ++stage)
    {
        Bind_Texture(stage, nullptr);
    }
    REF_PTR_RELEASE(Render_Target);
    REF_PTR_RELEASE(Screen_Render_Target);
    Device.reset();
    Window = nullptr;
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
    return Device != nullptr ? RenderDeviceStatus_Ready : RenderDeviceStatus_None;
}

bool Renderer::Recover_Device()
{
    return true;
}

void Renderer::Set_Cleanup_Hook(DX8_CleanupHook * /*hook*/)
{
    // The device never loses its resources.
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
    return Device != nullptr ? Device->Get_Driver_Name() : NO_DEVICE_NAME;
}

const RenderDeviceDescClass & Renderer::Get_Render_Device_Desc(int /*device_index*/)
{
    static RenderDeviceDescClass description;
    if (description.ResArray.Count() == 0)
    {
        description.set_device_name(Get_Render_Device_Name(0));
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
    return Set_Render_Device(0, width, height, bits, windowed, resize_window, false, true);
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
    Set_Default_Render_Target();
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
    if (Device != nullptr)
    {
        Multisample_Count = Device->Set_Sample_Count(Multisample_Count);
        if (!Device->Set_Size(Device_Resolution.width, Device_Resolution.height))
        {
            return false;
        }
    }
    Render2DClass::Set_Screen_Resolution(RectClass(0, 0, Device_Resolution.width, Device_Resolution.height));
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
    if (Render_Target != nullptr)
    {
        width = Render_Target->Get_Width();
        height = Render_Target->Get_Height();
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
    if (Device != nullptr)
    {
        Device->Set_Vertical_Sync(swap != 0);
    }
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
    return WW3D_FORMAT_A8R8G8B8; // The soft edge of water needs the alpha.
}

SurfaceClass * Renderer::Get_Back_Buffer()
{
    // Without a device this is a black picture of the right size.
    SurfaceClass * surface = NEW_REF(SurfaceClass, (Device_Resolution.width, Device_Resolution.height, Get_Back_Buffer_Format()));
    std::vector<unsigned char> pixels;
    if (Device != nullptr && Device->End_Frame() && Device->Read_Pixels(pixels))
    {
        int pitch = 0;
        unsigned char * destination = static_cast<unsigned char *>(surface->Lock(&pitch));
        const std::size_t row_size = std::size_t(Device_Resolution.width) * 4;
        for (int y = 0; y < Device_Resolution.height; ++y)
        {
            std::memcpy(destination + y * pitch, pixels.data() + y * row_size, row_size);
        }
        surface->Unlock();
    }
    return surface;
}

bool Renderer::Copy_Back_Buffer(TextureClass * texture)
{
    IDirect3DBaseTexture8 * destination = texture->Peek_D3D_Base_Texture();
    if (Device == nullptr || destination == nullptr || !destination->is_render_target)
    {
        return false;
    }
    const std::shared_ptr<GPUTexture> gpu_texture = Get_GPU_Texture(destination);
    if (gpu_texture == nullptr || !Device->Copy_Picture(gpu_texture))
    {
        return false;
    }
    Mark_Texture_Changed(*destination);
    return true;
}

bool Renderer::Supports_Texture_Format(WW3DFormat format)
{
    if (Device != nullptr)
    {
        return ImageConversion::Is_Supported(*Device, format);
    }
    return format > WW3D_FORMAT_UNKNOWN && format < WW3D_FORMAT_COUNT;
}

bool Renderer::Supports_DXTC()
{
    return Supports_Texture_Format(WW3D_FORMAT_DXT1) && Supports_Texture_Format(WW3D_FORMAT_DXT3) && Supports_Texture_Format(WW3D_FORMAT_DXT5);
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
    return Device == nullptr;
}

bool Renderer::Supports_Bump_Envmap_Luminance()
{
    return Device == nullptr;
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
    return STAGE_COUNT;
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

void Renderer::Set_Gamma(float gamma, float bright, float contrast, bool /*calibrate*/, bool uselimit)
{
    if (Device != nullptr)
    {
        unsigned short ramp[GAMMA_RAMP_SIZE];
        Calculate_Gamma_Ramp(ramp, gamma, bright, contrast, uselimit);
        Device->Set_Gamma_Ramp(ramp);
    }
}

void Renderer::Begin_Scene() {}

void Renderer::End_Scene(bool flip_frame)
{
    if (Device != nullptr)
    {
        Device->End_Frame();
        if (flip_frame)
        {
            Device->Present();
        }
    }

    // As with Direct3D, no buffer or texture stays in use between two frames.
    Set_Vertex_Buffer(nullptr);
    Set_Index_Buffer(nullptr, 0);
    for (unsigned stage = 0; stage < STAGE_COUNT; ++stage)
    {
        Set_Texture(stage, nullptr);
    }
    Set_Material(nullptr);
}

void Renderer::Flip_To_Primary() {}

void Renderer::Clear(bool clear_color, bool clear_z_stencil, const Vector3 & color, float dest_alpha, float z, unsigned int stencil)
{
    if (Device != nullptr)
    {
        Mark_Target_Changed();
        Device->Clear(clear_color, clear_z_stencil, {color.X, color.Y, color.Z, Has_Target_Alpha() ? dest_alpha : 1.0f}, z, stencil);
    }
}

void Renderer::Set_Viewport(const RenderViewport & viewport)
{
    if (Device != nullptr)
    {
        Device->Set_Viewport(viewport);
    }
}

void Renderer::Invalidate_Cached_Render_States()
{
    ShaderClass::Invalidate();
    Release_Render_State();
    for (unsigned stage = 0; stage < STAGE_COUNT; ++stage)
    {
        Bind_Texture(stage, nullptr);
    }
    Changes = 0;
}

TextureClass * Renderer::Create_Render_Target(int width, int height, WW3DFormat format)
{
    if (format == WW3D_FORMAT_UNKNOWN)
    {
        format = Get_Back_Buffer_Format();
    }
    if (!ImageConversion::Is_Supported_Render_Target(format))
    {
        return nullptr;
    }
    return NEW_REF(TextureClass, (width, height, format, MIP_LEVELS_1, TextureClass::POOL_DEFAULT, true));
}

void Renderer::Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * ztexture)
{
    WWASSERT(texture != nullptr);
    if (ztexture != nullptr)
    {
        Report_Missing("A depth texture for a render target");
    }
    if (Device != nullptr)
    {
        IDirect3DBaseTexture8 * target = texture->Peek_D3D_Base_Texture();
        WWASSERT(target->is_render_target);
        const std::shared_ptr<GPUTexture> gpu_texture = Get_GPU_Texture(target);
        if (gpu_texture == nullptr || !Device->Set_Target(gpu_texture))
        {
            WWDEBUG_SAY(("Renderer: Cannot draw to the texture %s", texture->Get_Texture_Name().str()));
            return;
        }
    }
    REF_PTR_SET(Render_Target, texture);
}

void Renderer::Set_Default_Render_Target()
{
    if (Render_Target != Screen_Render_Target)
    {
        Set_Screen_Render_Target(Screen_Render_Target);
    }
}

TextureClass * Renderer::Create_Screen_Render_Target()
{
    // As with Direct3D 8, a texture cannot share the depth buffer of a picture with anti-aliasing.
    if (Multisample_Count > 1)
    {
        return nullptr;
    }
    return Create_Render_Target(Device_Resolution.width, Device_Resolution.height);
}

bool Renderer::Set_Screen_Render_Target(TextureClass * texture)
{
    if (Device != nullptr)
    {
        const std::shared_ptr<GPUTexture> gpu_texture = texture != nullptr ? Get_GPU_Texture(texture->Peek_D3D_Base_Texture()) : nullptr;
        if ((texture != nullptr && gpu_texture == nullptr) || !Device->Set_Target(gpu_texture, true))
        {
            return false;
        }
    }
    REF_PTR_SET(Render_Target, texture);
    REF_PTR_SET(Screen_Render_Target, texture);
    return true;
}

bool Renderer::Is_Render_To_Texture()
{
    return Render_Target != Screen_Render_Target;
}

void Renderer::Set_Shader(const ShaderClass & shader)
{
    State.shader = shader;
    Changes |= Change_Shader;
}

void Renderer::Set_Material(const VertexMaterialClass * material)
{
    REF_PTR_SET(State.material, const_cast<VertexMaterialClass *>(material));
    Changes |= Change_Material;
}

void Renderer::Apply_Material_State(const RenderMaterialState & material)
{
    GPUBackend::Vertex.material.color = material;
}

void Renderer::Set_Material_Color_Source(RenderMaterialColorSource ambient_source, RenderMaterialColorSource diffuse_source, RenderMaterialColorSource emissive_source)
{
    GPUBackend::Vertex.material.ambient_source = ambient_source;
    GPUBackend::Vertex.material.diffuse_source = diffuse_source;
    GPUBackend::Vertex.material.emissive_source = emissive_source;
}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass * texture)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    if (State.Textures[stage] != texture)
    {
        REF_PTR_SET(State.Textures[stage], texture);
        Changes |= Change_Texture0 << stage;
    }
}

void Renderer::Apply_Texture(unsigned stage, TextureBaseClass * texture)
{
    Bind_Texture(stage, texture != nullptr ? texture->Peek_D3D_Base_Texture() : nullptr);
}

void Renderer::Bind_Texture_Raw(unsigned int stage, TextureBaseClass * texture)
{
    Apply_Texture(stage, texture);
}

void Renderer::Apply_Render_State_Changes()
{
    if (Device == nullptr)
    {
        return;
    }

    if ((Changes & Change_Shader) != 0)
    {
        State.shader.Apply();
    }
    for (unsigned stage = 0; stage < STAGE_COUNT; ++stage)
    {
        if ((Changes & (Change_Texture0 << stage)) != 0)
        {
            if (State.Textures[stage] != nullptr)
            {
                State.Textures[stage]->Apply(stage);
            }
            else
            {
                Bind_Texture(stage, nullptr);
            }
        }
    }
    if ((Changes & Change_Material) != 0)
    {
        if (State.material != nullptr)
        {
            State.material->Apply();
        }
        else
        {
            VertexMaterialClass::Apply_Null();
        }
    }
    for (unsigned i = 0; i < LIGHT_COUNT; ++i)
    {
        if ((Changes & (Change_Light0 << i)) != 0)
        {
            Apply_Light(i, State.LightEnable[i] ? &State.Lights[i] : nullptr);
        }
    }
    Applied_World = State.world;
    Applied_View = State.view;
    Changes = 0;
}

void Renderer::Get_Render_State(RenderStateStruct & state)
{
    state = State;
}

void Renderer::Set_Render_State(const RenderStateStruct & state)
{
    Release_Engine_Refs(State);
    static_cast<RenderStateStruct &>(State) = state;
    Add_Engine_Refs(State);
    Changes = Change_All;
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

void Renderer::Set_Lighting_Enable(bool enable)
{
    GPUBackend::Vertex.lighting_enable = enable;
}

void Renderer::Set_Specular_Enable(bool enable)
{
    GPUBackend::Vertex.specular_enable = enable;
}

void Renderer::Set_Normalize_Normals_Enable(bool enable)
{
    GPUBackend::Vertex.normalize_normals = enable;
}

void Renderer::Set_Depth_Compare(RenderCompare compare)
{
    GPUBackend::Pipeline.depth_compare = compare;
}

void Renderer::Set_Depth_Test_Enable(bool enable)
{
    GPUBackend::Pipeline.depth_test = enable;
}

void Renderer::Set_Depth_Write_Enable(bool enable)
{
    GPUBackend::Pipeline.depth_write = enable;
}

void Renderer::Set_Z_Bias(unsigned bias)
{
    GPUBackend::Pipeline.depth_bias = bias;
}

void Renderer::Set_Cull_Mode(RenderCullMode mode)
{
    switch (mode)
    {
    case RenderCullMode_None:
        GPUBackend::Pipeline.cull_mode = CullMode_None;
        break;
    case RenderCullMode_Clockwise:
        GPUBackend::Pipeline.cull_mode = CullMode_Clockwise;
        break;
    case RenderCullMode_CounterClockwise:
        GPUBackend::Pipeline.cull_mode = CullMode_CounterClockwise;
        break;
    }
}

RenderCullMode Renderer::Get_Cull_Mode()
{
    switch (GPUBackend::Pipeline.cull_mode)
    {
    case CullMode_Clockwise:
        return RenderCullMode_Clockwise;
    case CullMode_CounterClockwise:
        return RenderCullMode_CounterClockwise;
    default:
        return RenderCullMode_None;
    }
}

void Renderer::Set_Fill_Mode(RenderFillMode mode)
{
    // Modern graphics cards do not draw the points of a triangle, so those become lines.
    GPUBackend::Pipeline.is_wireframe = mode != RenderFillMode_Solid;
}

void Renderer::Set_Color_Write_Mask(RenderColorWriteMask mask)
{
    GPUBackend::Pipeline.color_write_mask = mask;
}

RenderColorWriteMask Renderer::Get_Color_Write_Mask()
{
    return GPUBackend::Pipeline.color_write_mask;
}

void Renderer::Set_Alpha_Blend_Enable(bool enable)
{
    GPUBackend::Pipeline.blend_enable = enable;
}

void Renderer::Set_Blend_Factors(RenderBlend src, RenderBlend dest)
{
    GPUBackend::Pipeline.blend_source = src;
    GPUBackend::Pipeline.blend_destination = dest;
}

void Renderer::Set_Blend_Op(RenderBlendOp op)
{
    GPUBackend::Pipeline.blend_operation = op;
}

void Renderer::Set_Stencil_Enable(bool enable)
{
    GPUBackend::Pipeline.stencil_enable = enable;
}

void Renderer::Set_Stencil_Compare(RenderCompare compare)
{
    GPUBackend::Pipeline.stencil_compare = compare;
}

void Renderer::Set_Stencil_Ref(unsigned ref)
{
    Stencil_Reference = ref;
}

void Renderer::Set_Stencil_Mask(unsigned mask)
{
    GPUBackend::Pipeline.stencil_read_mask = mask & STENCIL_MASK;
}

void Renderer::Set_Stencil_Write_Mask(unsigned mask)
{
    GPUBackend::Pipeline.stencil_write_mask = mask & STENCIL_MASK;
}

void Renderer::Set_Stencil_Fail_Op(RenderStencilOp op)
{
    GPUBackend::Pipeline.stencil_fail = op;
}

void Renderer::Set_Stencil_ZFail_Op(RenderStencilOp op)
{
    GPUBackend::Pipeline.stencil_depth_fail = op;
}

void Renderer::Set_Stencil_Pass_Op(RenderStencilOp op)
{
    GPUBackend::Pipeline.stencil_pass = op;
}

void Renderer::Set_Alpha_Test_Enable(bool enable)
{
    GPUBackend::Alpha_Test_Enabled = enable;
}

void Renderer::Set_Alpha_Test_Compare(RenderCompare compare)
{
    GPUBackend::Pixel.alpha_compare = compare;
}

void Renderer::Set_Alpha_Test_Reference(unsigned ref)
{
    GPUBackend::Pixel.alpha_reference = ref;
}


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

unsigned short * Renderer::Lock_Indices(DX8IndexBufferClass * ib, unsigned start_index, unsigned index_count, RenderLockFlags flags)
{
    return static_cast<unsigned short *>(RenderResources::Lock_Index_Buffer(
        ib->Get_DX8_Index_Buffer(), start_index * sizeof(unsigned short), index_count * sizeof(unsigned short), flags));
}

void Renderer::Unlock_Indices(DX8IndexBufferClass * ib)
{
    RenderResources::Unlock_Index_Buffer(ib->Get_DX8_Index_Buffer());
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

void Renderer::Draw_Triangles(unsigned int buffer_type, unsigned int start_index, unsigned int polygon_count, unsigned int min_vertex_index, unsigned int vertex_count)
{
    if (Device == nullptr)
    {
        return;
    }
    if (Is_Device_Buffer(buffer_type))
    {
        Draw_Indexed(false, start_index, polygon_count);
    }
    else
    {
        SortingRendererClass::Insert_Triangles(start_index, polygon_count, min_vertex_index, vertex_count);
    }
}

void Renderer::Draw_Triangles(unsigned int start_index, unsigned int polygon_count, unsigned int /*min_vertex_index*/, unsigned int /*vertex_count*/)
{
    Draw_Indexed(false, start_index, polygon_count);
}

void Renderer::Draw_Strip(unsigned int start_index, unsigned int polygon_count, unsigned int /*min_vertex_index*/, unsigned int /*vertex_count*/)
{
    Draw_Indexed(true, start_index, polygon_count);
}

// A graphics card today has no point sprites like those of Direct3D 8, so this makes the squares itself.
void Renderer::Draw_Point_Sprites(unsigned int start_vertex, unsigned int vertex_count, float size, float min_pixels, float max_pixels)
{
    Apply_Render_State_Changes();
    if (Device == nullptr || !Triangle_Draw_Enabled || vertex_count == 0)
    {
        return;
    }
    if (!Is_Device_Buffer(State.vertex_buffer_types[0]))
    {
        WWASSERT_PRINT(0, "Point sprites need a vertex buffer of the device");
        return;
    }
    const FVFInfoClass & info = State.vertex_buffers[0]->FVF_Info();
    const VertexLayout source_layout = Get_Vertex_Layout(info);
    const std::vector<unsigned char> & source = static_cast<DX8VertexBufferClass *>(State.vertex_buffers[0])->Get_DX8_Vertex_Buffer()->data;
    const std::size_t first_vertex = std::size_t(start_vertex) + State.vba_offset;
    if ((first_vertex + vertex_count) * info.Get_FVF_Size() > source.size())
    {
        WWASSERT_PRINT(0, "The draw call reads outside the vertex buffer");
        return;
    }

    struct SpriteVertex
    {
        Vector3 position; // As the viewer sees it.
        std::uint32_t diffuse;
        Vector2 texcoord;
    };
    static const Vector2 CORNERS[] = {{-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}};
    static const unsigned short INDICES[] = {0, 1, 2, 2, 1, 3};
    const unsigned MAX_SPRITES_PER_DRAW = 0x10000 / ARRAY_SIZE(CORNERS);

    VertexLayout layout;
    layout.size = sizeof(SpriteVertex);
    layout.position = offsetof(SpriteVertex, position);
    layout.diffuse = offsetof(SpriteVertex, diffuse);
    for (std::uint32_t & texcoord : layout.texcoord)
    {
        texcoord = offsetof(SpriteVertex, texcoord);
    }

    std::vector<SpriteVertex> vertices;
    std::vector<unsigned short> indices;
    const auto submit = [&]()
    {
        if (!indices.empty())
        {
            Submit(layout, false, reinterpret_cast<const unsigned char *>(vertices.data()), unsigned(vertices.size()), indices.data(), unsigned(indices.size()), 0);
            vertices.clear();
            indices.clear();
        }
    };

    const RenderViewport & viewport = Device->Get_Viewport();
    const Matrix4x4 world_view = Applied_View * Applied_World;
    const Matrix4x4 old_world = Applied_World;
    const Matrix4x4 old_view = Applied_View;
    const CullMode old_cull_mode = GPUBackend::Pipeline.cull_mode;
    Apply_World_And_View_Transform(Matrix4x4(true), Matrix4x4(true));
    GPUBackend::Pipeline.cull_mode = CullMode_None;

    for (unsigned i = 0; i < vertex_count; ++i)
    {
        const unsigned char * vertex = source.data() + (first_vertex + i) * info.Get_FVF_Size();
        Vector3 position;
        std::memcpy(&position, vertex + source_layout.position, sizeof(position));
        const Vector4 center = world_view * position;
        const float w = (Projection * center).W;
        if (w <= 0.0f)
        {
            continue; // Behind the viewer.
        }

        // The rule of Direct3D 8 with the scale factors A = 0, B = 0 and C = 1.
        const float distance = Vector3(center.X, center.Y, center.Z).Length();
        const float pixels = std::max(min_pixels, std::min(max_pixels, size * float(viewport.height) / distance));
        const float half_width = pixels / float(viewport.width) * w / Projection[0][0];
        const float half_height = pixels / float(viewport.height) * w / Projection[1][1];

        SpriteVertex sprite;
        sprite.diffuse = 0xffffffff;
        if (source_layout.diffuse != NO_VERTEX_ATTRIBUTE)
        {
            std::memcpy(&sprite.diffuse, vertex + source_layout.diffuse, sizeof(sprite.diffuse));
        }
        const unsigned short first_corner = static_cast<unsigned short>(vertices.size());
        for (const Vector2 & corner : CORNERS)
        {
            sprite.position.Set(center.X + corner.X * half_width, center.Y + corner.Y * half_height, center.Z);
            sprite.texcoord.Set(corner.X * 0.5f + 0.5f, 0.5f - corner.Y * 0.5f);
            vertices.push_back(sprite);
        }
        for (unsigned short index : INDICES)
        {
            indices.push_back(static_cast<unsigned short>(first_corner + index));
        }
        if (vertices.size() / ARRAY_SIZE(CORNERS) == MAX_SPRITES_PER_DRAW)
        {
            submit();
        }
    }
    submit();

    GPUBackend::Pipeline.cull_mode = old_cull_mode;
    Apply_World_And_View_Transform(old_world, old_view);
}

void Renderer::Draw_Screen_Space_Strip(const RenderScreenVertex * vertices, unsigned int vertex_count)
{
    if (Device == nullptr || !Triangle_Draw_Enabled)
    {
        return;
    }
    VertexLayout layout;
    layout.size = sizeof(RenderScreenVertex);
    layout.position = offsetof(RenderScreenVertex, x);
    layout.position_has_w = 1;
    layout.diffuse = offsetof(RenderScreenVertex, color);
    Submit(layout, true, reinterpret_cast<const unsigned char *>(vertices), vertex_count, nullptr, 0, 0);
}

void Renderer::Draw_Screen_Space_Strip(const RenderScreenTexturedVertex * vertices, unsigned int vertex_count)
{
    if (Device == nullptr || !Triangle_Draw_Enabled)
    {
        return;
    }
    VertexLayout layout;
    layout.size = sizeof(RenderScreenTexturedVertex);
    layout.position = offsetof(RenderScreenTexturedVertex, x);
    layout.position_has_w = 1;
    layout.diffuse = offsetof(RenderScreenTexturedVertex, color);
    layout.texcoord[0] = offsetof(RenderScreenTexturedVertex, uv);
    layout.texcoord[1] = offsetof(RenderScreenTexturedVertex, uv) + sizeof(vertices->uv[0]);
    Submit(layout, true, reinterpret_cast<const unsigned char *>(vertices), vertex_count, nullptr, 0, 0);
}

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

void Renderer::Apply_World_And_View_Transform(const Matrix4x4 & world, const Matrix4x4 & view)
{
    Applied_World = world;
    Applied_View = view;
}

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

void Renderer::Set_Texture_Transform(unsigned stage, const Matrix4x4 & m)
{
    if (stage < STAGE_COUNT)
    {
        Copy_Matrix(GPUBackend::Vertex.texture_transform[stage], m);
    }
}

void Renderer::Set_Texture_Coord_Source(unsigned stage, RenderTexcoordSource source, unsigned uv_array_index)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Vertex.texture_coordinate[stage].source = source;
        GPUBackend::Vertex.texture_coordinate[stage].set = std::min(uv_array_index, TEXCOORD_COUNT - 1);
    }
}

void Renderer::Set_Texture_Transform_Count(unsigned stage, unsigned coord_count)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Vertex.texture_coordinate[stage].transform_count = coord_count;
        GPUBackend::Vertex.texture_coordinate[stage].projected = 0;
    }
}

void Renderer::Set_Texture_Transform_Count_Projected(unsigned stage, unsigned coord_count)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Vertex.texture_coordinate[stage].transform_count = coord_count;
        GPUBackend::Vertex.texture_coordinate[stage].projected = coord_count != 0;
    }
}

void Renderer::Set_Texture_Min_Mag_Filter(unsigned stage, RenderTextureFilter min_filter, RenderTextureFilter mag_filter)
{
    if (stage < STAGE_COUNT)
    {
        Samplers[stage].min_filter = min_filter;
        Samplers[stage].mag_filter = mag_filter;
    }
}

void Renderer::Set_Texture_Mip_Filter(unsigned stage, RenderTextureFilter mip_filter)
{
    if (stage < STAGE_COUNT)
    {
        Samplers[stage].mip_filter = mip_filter;
    }
}

void Renderer::Set_Texture_Max_Anisotropy(unsigned stage, unsigned max_anisotropy)
{
    if (stage < STAGE_COUNT)
    {
        Samplers[stage].max_anisotropy = max_anisotropy;
    }
}

void Renderer::Set_Texture_Address(unsigned stage, RenderTextureAddress u_address, RenderTextureAddress v_address)
{
    if (stage < STAGE_COUNT)
    {
        Samplers[stage].u_address = u_address;
        Samplers[stage].v_address = v_address;
    }
}

void Renderer::Set_Texture_Border_Address(unsigned stage, unsigned /*argb*/)
{
    Report_Missing("Border colors");
    Set_Texture_Address(stage, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
}

void Renderer::Set_Texture_Stage_Color_Op(unsigned stage, RenderStageOp op)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Pixel.color_stage[stage].operation = To_Stage_Operation(op);
    }
}

void Renderer::Set_Texture_Stage_Color_Args(unsigned stage, RenderStageArg arg1, RenderStageArg arg2)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Pixel.color_stage[stage].argument1 = To_Stage_Argument(arg1);
        GPUBackend::Pixel.color_stage[stage].argument2 = To_Stage_Argument(arg2);
    }
}

void Renderer::Set_Texture_Stage_Alpha_Op(unsigned stage, RenderStageOp op)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Pixel.alpha_stage[stage].operation = To_Stage_Operation(op);
    }
}

void Renderer::Set_Texture_Stage_Alpha_Args(unsigned stage, RenderStageArg arg1, RenderStageArg arg2)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Pixel.alpha_stage[stage].argument1 = To_Stage_Argument(arg1);
        GPUBackend::Pixel.alpha_stage[stage].argument2 = To_Stage_Argument(arg2);
    }
}

void Renderer::Set_Texture_Stage_Modulate(unsigned stage)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Pixel.color_stage[stage] = {StageOperation_Modulate, StageArgument_Texture, StageArgument_Current};
        GPUBackend::Pixel.alpha_stage[stage].operation = StageOperation_Modulate;
    }
}

void Renderer::Set_Texture_Color_Arg2_Constant(unsigned stage)
{
    if (stage < STAGE_COUNT)
    {
        GPUBackend::Pixel.color_stage[stage].argument2 = StageArgument_Constant;
    }
}

void Renderer::Set_Constant_Color(unsigned argb)
{
    Copy_Color(GPUBackend::Pixel.constant_color, argb);
}

void Renderer::Set_Texture_Bump_Matrix(unsigned /*stage*/, float /*m00*/, float /*m01*/, float /*m10*/, float /*m11*/) {}

void Renderer::Set_Texture_Stages_Grayscale()
{
    // The first stage moves the colors into the upper half, because the dot product reads 0.5 as 0. The constant
    // color holds the weights of red, green and blue.
    Set_Constant_Color(0x80A5CA8E);
    GPUBackend::Pixel.color_stage[0] = {StageOperation_MultiplyAdd, StageArgument_Texture, StageArgument_ConstantAlpha, StageArgument_ConstantAlpha};
    GPUBackend::Pixel.color_stage[1] = {StageOperation_DotProduct3, StageArgument_Current, StageArgument_Constant};
}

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

void Renderer::Set_Ambient(const Vector3 & color)
{
    // Direct3D 8 keeps the color with 8 bits per channel.
    Ambient_Color = ColorConvertClass::Convert_Color(color, 0.0f);
    Copy_Color(GPUBackend::Vertex.ambient, Ambient_Color);
}

void Renderer::Set_Light_Environment(LightEnvironmentClass * light_env)
{
    // Without an environment the lights stay as they are.
    if (light_env == nullptr)
    {
        return;
    }

    const unsigned old_ambient = Ambient_Color;
    Set_Ambient(light_env->Get_Equivalent_Ambient());
    if (Ambient_Color != old_ambient)
    {
        // As with Direct3D, this also undoes the changes that were made to the state of the material directly.
        Changes |= Change_Material;
    }

    const unsigned light_count = light_env->Get_Light_Count();
    for (unsigned i = 0; i < LIGHT_COUNT; ++i)
    {
        State.LightEnable[i] = i < light_count;
        if (State.LightEnable[i])
        {
            State.Lights[i] = Make_Render_Light(*light_env, i);
        }
        Changes |= Change_Light0 << i;
    }
}

void Renderer::Set_Light(unsigned index, const LightClass & light)
{
    WWASSERT(index < LIGHT_COUNT);
    State.Lights[index] = Make_Render_Light(light);
    State.LightEnable[index] = true;
    Changes |= Change_Light0 << index;
}

void Renderer::Clear_Light(unsigned index)
{
    WWASSERT(index < LIGHT_COUNT);
    State.LightEnable[index] = false;
    Changes |= Change_Light0 << index;
}

void Renderer::Apply_Light(unsigned index, const RenderLightState * light)
{
    WWASSERT(index < LIGHT_COUNT);
    Applied_Light_Enable[index] = light != nullptr;
    if (light != nullptr)
    {
        Applied_Lights[index] = *light;
    }
}

void Renderer::Set_Fog(bool enable, const Vector3 & color, float start, float end)
{
    GPUBackend::Scene_Fog_Enabled = enable;
    GPUBackend::Scene_Fog_Color = ColorConvertClass::Convert_Color(color, 0.0f);
    GPUBackend::Vertex.fog_start = start;
    GPUBackend::Vertex.fog_end = end;
    // The next shader applies the change.
    ShaderClass::Invalidate();
}

void Renderer::Set_Fog_Enable(bool enable)
{
    GPUBackend::Vertex.fog_enable = enable;
}

void Renderer::Set_Fog_Color(unsigned argb)
{
    Copy_Color(GPUBackend::Pixel.fog_color, argb);
}

static_assert(VertexSway::MAX_COUNT + 1 == SWAY_COUNT, "The shader has another number of offsets");

void VertexSway::Set(const Vector3 * offsets, unsigned count)
{
    WWASSERT(count <= MAX_COUNT);
    std::memset(GPUBackend::Vertex.sway, 0, sizeof(GPUBackend::Vertex.sway));
    for (unsigned i = 0; i < std::min(count, MAX_COUNT); ++i)
    {
        float (&sway)[4] = GPUBackend::Vertex.sway[i + 1];
        sway[0] = offsets[i].X;
        sway[1] = offsets[i].Y;
        sway[2] = offsets[i].Z;
    }
    GPUBackend::Vertex.sway_enable = true;
}

void VertexSway::Clear()
{
    GPUBackend::Vertex.sway_enable = false;
}

void PixelProgram::Set(Type type)
{
    GPUBackend::Pixel.program = type;
}
