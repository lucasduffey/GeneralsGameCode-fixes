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

#include "GPUDevice.h"

#include "Shaders/FixedFunctionShaders.h"
#include "Shaders/PresentShaders.h"
#include "WWDebug/wwdebug.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <map>

using namespace FixedFunction;

namespace
{

const SDL_GPUTextureFormat COLOR_FORMAT = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
const SDL_GPUShaderFormat SHADER_FORMATS = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL;
const std::size_t VERTEX_ALIGNMENT = 4;
const std::size_t TEXTURE_ALIGNMENT = 16; // The size of a compressed block.
const float MAX_LOD = 1000.0f;

enum VertexSlot
{
    VertexSlot_Vertices,
    VertexSlot_Defaults, // Holds one DefaultVertex, for the attributes that the vertices do not have.
    VertexSlot_Count
};

struct DefaultVertex
{
    float texcoord[2] = {0.0f, 0.0f};
    float normal[3] = {0.0f, 0.0f, 0.0f};
    std::uint32_t diffuse = 0xffffffff;
    std::uint32_t specular = 0;
};

// The same shader for Vulkan and Metal.
struct ShaderSource
{
    SDL_GPUShaderStage stage;
    const unsigned char * spirv;
    std::size_t spirv_size;
    const char * msl;
    unsigned uniform_buffer_count;
    unsigned sampler_count;
};

const ShaderSource FIXED_FUNCTION_VERTEX = {SDL_GPU_SHADERSTAGE_VERTEX, FIXED_FUNCTION_VERTEX_SPIRV, sizeof(FIXED_FUNCTION_VERTEX_SPIRV), FIXED_FUNCTION_VERTEX_MSL, 1, 0};
const ShaderSource FIXED_FUNCTION_FRAGMENT = {SDL_GPU_SHADERSTAGE_FRAGMENT, FIXED_FUNCTION_FRAGMENT_SPIRV, sizeof(FIXED_FUNCTION_FRAGMENT_SPIRV), FIXED_FUNCTION_FRAGMENT_MSL, 1, STAGE_COUNT};
const ShaderSource PRESENT_VERTEX = {SDL_GPU_SHADERSTAGE_VERTEX, PRESENT_VERTEX_SPIRV, sizeof(PRESENT_VERTEX_SPIRV), PRESENT_VERTEX_MSL, 0, 0};
const ShaderSource PRESENT_FRAGMENT = {SDL_GPU_SHADERSTAGE_FRAGMENT, PRESENT_FRAGMENT_SPIRV, sizeof(PRESENT_FRAGMENT_SPIRV), PRESENT_FRAGMENT_MSL, 1, 1};

const std::size_t RAMP_SIZE = 256;

struct ClearVertex
{
    float position[4];
    std::uint32_t diffuse;
};

// Compares structures that hold no padding.
template<typename Value>
struct LessBytes
{
    bool operator()(const Value & a, const Value & b) const { return std::memcmp(&a, &b, sizeof(Value)) < 0; }
};

SDL_GPUCompareOp To_SDL_Compare(std::uint32_t compare)
{
    switch (compare)
    {
    case RenderCompare_Never:
        return SDL_GPU_COMPAREOP_NEVER;
    case RenderCompare_Less:
        return SDL_GPU_COMPAREOP_LESS;
    case RenderCompare_Equal:
        return SDL_GPU_COMPAREOP_EQUAL;
    case RenderCompare_LessEqual:
        return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    case RenderCompare_Greater:
        return SDL_GPU_COMPAREOP_GREATER;
    case RenderCompare_NotEqual:
        return SDL_GPU_COMPAREOP_NOT_EQUAL;
    case RenderCompare_GreaterEqual:
        return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    default:
        return SDL_GPU_COMPAREOP_ALWAYS;
    }
}

SDL_GPUBlendFactor To_SDL_Blend(std::uint32_t blend)
{
    switch (blend)
    {
    case RenderBlend_Zero:
        return SDL_GPU_BLENDFACTOR_ZERO;
    case RenderBlend_SrcColor:
        return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case RenderBlend_InvSrcColor:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case RenderBlend_SrcAlpha:
        return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case RenderBlend_InvSrcAlpha:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case RenderBlend_DestAlpha:
        return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case RenderBlend_InvDestAlpha:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    case RenderBlend_DestColor:
        return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case RenderBlend_InvDestColor:
        return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case RenderBlend_SrcAlphaSat:
        return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
    default:
        return SDL_GPU_BLENDFACTOR_ONE;
    }
}

SDL_GPUBlendOp To_SDL_Blend_Op(std::uint32_t op)
{
    switch (op)
    {
    case RenderBlendOp_Subtract:
        return SDL_GPU_BLENDOP_SUBTRACT;
    case RenderBlendOp_RevSubtract:
        return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    case RenderBlendOp_Min:
        return SDL_GPU_BLENDOP_MIN;
    case RenderBlendOp_Max:
        return SDL_GPU_BLENDOP_MAX;
    default:
        return SDL_GPU_BLENDOP_ADD;
    }
}

SDL_GPUSampleCount To_SDL_Sample_Count(unsigned count)
{
    return count >= 8 ? SDL_GPU_SAMPLECOUNT_8 : count >= 4 ? SDL_GPU_SAMPLECOUNT_4 : count >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
}

SDL_GPUStencilOp To_SDL_Stencil_Op(std::uint32_t op)
{
    switch (op)
    {
    case RenderStencilOp_Zero:
        return SDL_GPU_STENCILOP_ZERO;
    case RenderStencilOp_Replace:
        return SDL_GPU_STENCILOP_REPLACE;
    case RenderStencilOp_IncrementSaturate:
        return SDL_GPU_STENCILOP_INCREMENT_AND_CLAMP;
    case RenderStencilOp_DecrementSaturate:
        return SDL_GPU_STENCILOP_DECREMENT_AND_CLAMP;
    case RenderStencilOp_Invert:
        return SDL_GPU_STENCILOP_INVERT;
    case RenderStencilOp_Increment:
        return SDL_GPU_STENCILOP_INCREMENT_AND_WRAP;
    case RenderStencilOp_Decrement:
        return SDL_GPU_STENCILOP_DECREMENT_AND_WRAP;
    default:
        return SDL_GPU_STENCILOP_KEEP;
    }
}

SDL_GPUFilter To_SDL_Filter(std::uint32_t filter)
{
    return filter >= RenderTextureFilter_Linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
}

SDL_GPUSamplerAddressMode To_SDL_Address(std::uint32_t address)
{
    return address == RenderTextureAddress_Clamp ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
}

SDL_GPUTextureFormat To_SDL_Format(GPUTextureFormat format)
{
    switch (format)
    {
    case GPUTextureFormat_BC1:
        return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
    case GPUTextureFormat_BC2:
        return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
    case GPUTextureFormat_BC3:
        return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
    default:
        return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    }
}

// Returns where the copy starts.
std::size_t Append(std::vector<unsigned char> & stream, const void * data, std::size_t size, std::size_t alignment)
{
    const std::size_t start = (stream.size() + alignment - 1) / alignment * alignment;
    stream.resize(start + size);
    std::memcpy(stream.data() + start, data, size);
    return start;
}

bool Report_Failure(const char * action)
{
    WWDEBUG_SAY(("GPUDevice: %s failed: %s", action, SDL_GetError()));
    return false;
}

} // namespace

// The texture may live longer than the device, which then has freed its memory already.
class GPUTexture
{
public:
    GPUTexture(const std::shared_ptr<SDL_GPUDevice> & device, SDL_GPUTexture * texture, unsigned width, unsigned height) :
        m_device(device),
        m_texture(texture),
        m_width(width),
        m_height(height)
    {
    }

    ~GPUTexture()
    {
        if (const std::shared_ptr<SDL_GPUDevice> device = m_device.lock())
        {
            SDL_ReleaseGPUTexture(device.get(), m_texture);
        }
    }

    GPUTexture(const GPUTexture &) = delete;
    GPUTexture & operator=(const GPUTexture &) = delete;

    SDL_GPUTexture * Get() const { return m_texture; }
    unsigned Get_Width() const { return m_width; }
    unsigned Get_Height() const { return m_height; }

private:
    std::weak_ptr<SDL_GPUDevice> m_device;
    SDL_GPUTexture * m_texture;
    unsigned m_width;
    unsigned m_height;
};

struct GPUDevice::Data
{
    struct ClearCommand
    {
        bool color = false;
        bool depth = false;
        SDL_FColor color_value = {};
        float depth_value = 1.0f;
        Uint8 stencil_value = 0;
    };

    struct DrawCommand
    {
        SDL_GPUGraphicsPipeline * pipeline = nullptr;
        VertexState vertex_state;
        PixelState pixel_state;
        std::array<std::shared_ptr<GPUTexture>, STAGE_COUNT> textures;
        std::array<SDL_GPUSampler *, STAGE_COUNT> samplers = {};
        SDL_GPUViewport viewport = {};
        SDL_Rect scissor = {};
        Uint32 vertex_start = 0; // In bytes.
        Uint32 vertex_count = 0;
        Uint32 index_start = 0; // In bytes.
        Uint32 index_count = 0;
        Sint32 index_offset = 0;
        Uint8 stencil_reference = 0;
    };

    struct Target
    {
        std::shared_ptr<GPUTexture> color;
        std::shared_ptr<GPUTexture> depth; // Has the size of the color texture.
        // With more than one sample per pixel, this is what the draw calls change. Every pass ends with its average in the
        // color texture. The depth texture has as many samples.
        std::shared_ptr<GPUTexture> samples;
        unsigned sample_count = 1;
    };

    // Clears the whole target as asked, then draws, and then copies the target if there is a texture for it.
    struct Pass
    {
        Target target;
        ClearCommand clear;
        std::vector<DrawCommand> draws;
        std::shared_ptr<GPUTexture> copy; // Has the size of the target.
    };

    struct TextureUpload
    {
        std::shared_ptr<GPUTexture> texture;
        Uint32 level;
        Uint32 width;
        Uint32 height;
        std::size_t start; // In texture_data.
    };

    // Everything that End_Frame sends.
    struct Frame
    {
        std::vector<Pass> passes;
        std::vector<TextureUpload> texture_uploads;
        std::vector<unsigned char> vertex_data;
        std::vector<unsigned char> index_data;
        std::vector<unsigned char> texture_data;
    };

    // A buffer on the graphics card that grows with the largest frame.
    struct StreamBuffer
    {
        SDL_GPUBufferUsageFlags usage;
        SDL_GPUBuffer * buffer = nullptr;
        Uint32 size = 0;
    };

    ~Data();

    bool Init();
    SDL_GPUShader * Create_Shader(const ShaderSource & source) const;
    SDL_GPUGraphicsPipeline * Get_Present_Pipeline(SDL_GPUTextureFormat format);
    bool Render_Picture(SDL_GPUCommandBuffer * commands, SDL_GPUTexture * screen, SDL_GPUTextureFormat format, Uint32 width, Uint32 height);
    SDL_GPUGraphicsPipeline * Get_Pipeline(const PipelineState & state);
    SDL_GPUSampler * Get_Sampler(const SamplerState & state);
    std::shared_ptr<GPUTexture> Create_Texture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, unsigned width, unsigned height, unsigned level_count = 1, unsigned sample_count = 1) const;
    void Add_Upload(const std::shared_ptr<GPUTexture> & texture, unsigned level, const GPUImage & image);
    Pass & Add_Pass();
    bool Resize_Stream(StreamBuffer & stream, std::size_t size) const;
    bool Upload(SDL_GPUCommandBuffer * commands);
    void Upload_Stream(SDL_GPUCopyPass * pass, SDL_GPUTransferBuffer * transfer, std::size_t transfer_start, const StreamBuffer & stream, std::size_t size) const;
    bool Render(SDL_GPUCommandBuffer * commands, const Pass & pass);
    void Render_Copy(SDL_GPUCommandBuffer * commands, const Pass & pass) const;
    void Render_Draw(SDL_GPUCommandBuffer * commands, SDL_GPURenderPass * render_pass, const DrawCommand & draw) const;
    bool Is_Whole_Target(const RenderViewport & viewport) const;

    std::shared_ptr<SDL_GPUDevice> device;
    SDL_Window * window = nullptr;
    SDL_GPUShader * vertex_shader = nullptr;
    SDL_GPUShader * fragment_shader = nullptr;
    std::map<SDL_GPUTextureFormat, SDL_GPUGraphicsPipeline *> present_pipelines;
    std::vector<float> gamma_ramp; // From 0 to 1. Empty without a ramp.
    SDL_GPUTextureFormat depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    std::map<PipelineState, SDL_GPUGraphicsPipeline *, LessBytes<PipelineState>> pipelines;
    std::map<SamplerState, SDL_GPUSampler *, LessBytes<SamplerState>> samplers;
    StreamBuffer vertices = {SDL_GPU_BUFFERUSAGE_VERTEX};
    StreamBuffer indices = {SDL_GPU_BUFFERUSAGE_INDEX};
    std::shared_ptr<GPUTexture> missing_texture;

    unsigned sample_count = 1; // For the next picture.
    Target picture; // Empty until the first Set_Size.
    Target target;
    std::shared_ptr<GPUTexture> texture_depth; // The depth buffer of the last target that was a texture.
    RenderViewport viewport = {};
    Frame frame;
};

GPUDevice::Data::~Data()
{
    if (device == nullptr)
    {
        return;
    }

    SDL_WaitForGPUIdle(device.get());
    for (const auto & entry : pipelines)
    {
        SDL_ReleaseGPUGraphicsPipeline(device.get(), entry.second);
    }
    for (const auto & entry : present_pipelines)
    {
        SDL_ReleaseGPUGraphicsPipeline(device.get(), entry.second);
    }
    for (const auto & entry : samplers)
    {
        SDL_ReleaseGPUSampler(device.get(), entry.second);
    }
    SDL_ReleaseGPUBuffer(device.get(), vertices.buffer);
    SDL_ReleaseGPUBuffer(device.get(), indices.buffer);
    SDL_ReleaseGPUShader(device.get(), vertex_shader);
    SDL_ReleaseGPUShader(device.get(), fragment_shader);
    frame = Frame();
    missing_texture.reset();
    picture = Target();
    target = Target();
    texture_depth.reset();
    if (window != nullptr)
    {
        SDL_ReleaseWindowFromGPUDevice(device.get(), window);
    }
}

bool GPUDevice::Data::Init()
{
    vertex_shader = Create_Shader(FIXED_FUNCTION_VERTEX);
    fragment_shader = Create_Shader(FIXED_FUNCTION_FRAGMENT);
    if (vertex_shader == nullptr || fragment_shader == nullptr)
    {
        return Report_Failure("SDL_CreateGPUShader");
    }

    for (SDL_GPUTextureFormat format : {SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT})
    {
        if (SDL_GPUTextureSupportsFormat(device.get(), format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
        {
            depth_format = format;
            break;
        }
    }
    return depth_format != SDL_GPU_TEXTUREFORMAT_INVALID;
}

SDL_GPUShader * GPUDevice::Data::Create_Shader(const ShaderSource & source) const
{
    SDL_GPUShaderCreateInfo info = {};
    info.stage = source.stage;
    info.num_uniform_buffers = source.uniform_buffer_count;
    info.num_samplers = source.sampler_count;
    if ((SDL_GetGPUShaderFormats(device.get()) & SDL_GPU_SHADERFORMAT_MSL) != 0)
    {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = reinterpret_cast<const Uint8 *>(source.msl);
        info.code_size = std::strlen(source.msl);
        info.entrypoint = "main0"; // The compiler renames main, because Metal reserves that name.
    }
    else
    {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = source.spirv;
        info.code_size = source.spirv_size;
        info.entrypoint = "main";
    }
    return SDL_CreateGPUShader(device.get(), &info);
}

// Draws a picture to a texture of this format.
SDL_GPUGraphicsPipeline * GPUDevice::Data::Get_Present_Pipeline(SDL_GPUTextureFormat format)
{
    const auto found = present_pipelines.find(format);
    if (found != present_pipelines.end())
    {
        return found->second;
    }

    SDL_GPUColorTargetDescription color_target_description = {};
    color_target_description.format = format;
    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = Create_Shader(PRESENT_VERTEX);
    info.fragment_shader = Create_Shader(PRESENT_FRAGMENT);
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = &color_target_description;
    info.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline * pipeline = nullptr;
    if (info.vertex_shader != nullptr && info.fragment_shader != nullptr)
    {
        pipeline = SDL_CreateGPUGraphicsPipeline(device.get(), &info);
    }
    if (pipeline == nullptr)
    {
        Report_Failure("SDL_CreateGPUGraphicsPipeline");
    }
    SDL_ReleaseGPUShader(device.get(), info.vertex_shader);
    SDL_ReleaseGPUShader(device.get(), info.fragment_shader);
    // A failure is kept as well, so that it is reported only once.
    present_pipelines.emplace(format, pipeline);
    return pipeline;
}

SDL_GPUGraphicsPipeline * GPUDevice::Data::Get_Pipeline(const PipelineState & state)
{
    const auto found = pipelines.find(state);
    if (found != pipelines.end())
    {
        return found->second;
    }

    SDL_GPUVertexBufferDescription buffers[VertexSlot_Count] = {};
    buffers[VertexSlot_Vertices].slot = VertexSlot_Vertices;
    buffers[VertexSlot_Vertices].pitch = state.layout.size;
    buffers[VertexSlot_Vertices].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    buffers[VertexSlot_Defaults].slot = VertexSlot_Defaults;
    buffers[VertexSlot_Defaults].pitch = sizeof(DefaultVertex);
    buffers[VertexSlot_Defaults].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;

    std::vector<SDL_GPUVertexAttribute> attributes;
    bool uses_defaults = false;
    const auto add_attribute = [&attributes, &uses_defaults](SDL_GPUVertexElementFormat format, std::uint32_t offset, std::size_t default_offset)
    {
        const bool is_missing = offset == NO_VERTEX_ATTRIBUTE;
        SDL_GPUVertexAttribute attribute = {};
        attribute.location = Uint32(attributes.size());
        attribute.buffer_slot = is_missing ? VertexSlot_Defaults : VertexSlot_Vertices;
        attribute.format = format;
        attribute.offset = is_missing ? Uint32(default_offset) : offset;
        attributes.push_back(attribute);
        uses_defaults = uses_defaults || is_missing;
    };
    add_attribute(state.layout.position_has_w ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, state.layout.position, 0);
    add_attribute(SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, state.layout.diffuse, offsetof(DefaultVertex, diffuse));
    add_attribute(SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, state.layout.specular, offsetof(DefaultVertex, specular));
    add_attribute(SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, state.layout.normal, offsetof(DefaultVertex, normal));
    for (std::uint32_t offset : state.layout.texcoord)
    {
        add_attribute(SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offset, offsetof(DefaultVertex, texcoord));
    }

    SDL_GPUColorTargetDescription color_target_description = {};
    color_target_description.format = COLOR_FORMAT;
    SDL_GPUColorTargetBlendState & blend = color_target_description.blend_state;
    blend.enable_blend = state.blend_enable != 0;
    blend.src_color_blendfactor = blend.src_alpha_blendfactor = To_SDL_Blend(state.blend_source);
    blend.dst_color_blendfactor = blend.dst_alpha_blendfactor = To_SDL_Blend(state.blend_destination);
    blend.color_blend_op = blend.alpha_blend_op = To_SDL_Blend_Op(state.blend_operation);
    blend.enable_color_write_mask = true;
    static_assert(RenderColorWrite_Red == SDL_GPU_COLORCOMPONENT_R && RenderColorWrite_Green == SDL_GPU_COLORCOMPONENT_G, "Color mask mismatch");
    static_assert(RenderColorWrite_Blue == SDL_GPU_COLORCOMPONENT_B && RenderColorWrite_Alpha == SDL_GPU_COLORCOMPONENT_A, "Color mask mismatch");
    blend.color_write_mask = SDL_GPUColorComponentFlags(state.color_write_mask);

    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = vertex_shader;
    info.fragment_shader = fragment_shader;
    info.vertex_input_state.vertex_buffer_descriptions = buffers;
    // Metal rejects the description of a buffer that no attribute reads. The defaults are the last slot, so they can be left out.
    static_assert(VertexSlot_Defaults == VertexSlot_Count - 1, "The default vertex must be in the last slot");
    info.vertex_input_state.num_vertex_buffers = uses_defaults ? VertexSlot_Count : VertexSlot_Defaults;
    info.vertex_input_state.vertex_attributes = attributes.data();
    info.vertex_input_state.num_vertex_attributes = Uint32(attributes.size());
    info.primitive_type = state.is_strip ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.multisample_state.sample_count = To_SDL_Sample_Count(state.sample_count);
    info.rasterizer_state.fill_mode = state.is_wireframe ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    info.rasterizer_state.cull_mode = state.cull_mode == CullMode_None ? SDL_GPU_CULLMODE_NONE
        : state.cull_mode == CullMode_Clockwise                        ? SDL_GPU_CULLMODE_BACK
                                                                       : SDL_GPU_CULLMODE_FRONT;
    info.rasterizer_state.enable_depth_clip = true;
    info.rasterizer_state.enable_depth_bias = state.depth_bias != 0;
    info.rasterizer_state.depth_bias_constant_factor = -float(state.depth_bias);
    info.depth_stencil_state.enable_depth_test = state.depth_test != 0;
    info.depth_stencil_state.enable_depth_write = state.depth_test != 0 && state.depth_write != 0;
    info.depth_stencil_state.compare_op = To_SDL_Compare(state.depth_compare);
    info.depth_stencil_state.enable_stencil_test = state.stencil_enable != 0;
    info.depth_stencil_state.compare_mask = Uint8(state.stencil_read_mask);
    info.depth_stencil_state.write_mask = Uint8(state.stencil_write_mask);
    SDL_GPUStencilOpState & stencil = info.depth_stencil_state.front_stencil_state;
    stencil.compare_op = To_SDL_Compare(state.stencil_compare);
    stencil.fail_op = To_SDL_Stencil_Op(state.stencil_fail);
    stencil.depth_fail_op = To_SDL_Stencil_Op(state.stencil_depth_fail);
    stencil.pass_op = To_SDL_Stencil_Op(state.stencil_pass);
    info.depth_stencil_state.back_stencil_state = stencil;
    info.target_info.color_target_descriptions = &color_target_description;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = depth_format;
    info.target_info.has_depth_stencil_target = true;

    SDL_GPUGraphicsPipeline * pipeline = SDL_CreateGPUGraphicsPipeline(device.get(), &info);
    if (pipeline == nullptr)
    {
        Report_Failure("SDL_CreateGPUGraphicsPipeline");
    }
    // A failure is kept as well, so that it is reported only once.
    pipelines.emplace(state, pipeline);
    return pipeline;
}

SDL_GPUSampler * GPUDevice::Data::Get_Sampler(const SamplerState & state)
{
    const auto found = samplers.find(state);
    if (found != samplers.end())
    {
        return found->second;
    }

    SDL_GPUSamplerCreateInfo info = {};
    info.min_filter = To_SDL_Filter(state.min_filter);
    info.mag_filter = To_SDL_Filter(state.mag_filter);
    info.mipmap_mode = state.mip_filter >= RenderTextureFilter_Linear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.max_lod = state.mip_filter == RenderTextureFilter_None ? 0.0f : MAX_LOD;
    info.address_mode_u = To_SDL_Address(state.u_address);
    info.address_mode_v = To_SDL_Address(state.v_address);
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    info.enable_anisotropy = state.min_filter == RenderTextureFilter_Anisotropic && state.max_anisotropy > 1;
    info.max_anisotropy = float(state.max_anisotropy);

    SDL_GPUSampler * sampler = SDL_CreateGPUSampler(device.get(), &info);
    if (sampler == nullptr)
    {
        Report_Failure("SDL_CreateGPUSampler");
    }
    samplers.emplace(state, sampler);
    return sampler;
}

std::shared_ptr<GPUTexture> GPUDevice::Data::Create_Texture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, unsigned width, unsigned height, unsigned level_count, unsigned sample_count) const
{
    SDL_GPUTextureCreateInfo info = {};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = level_count;
    info.sample_count = To_SDL_Sample_Count(sample_count);
    SDL_GPUTexture * texture = SDL_CreateGPUTexture(device.get(), &info);
    if (texture == nullptr)
    {
        Report_Failure("SDL_CreateGPUTexture");
        return nullptr;
    }
    return std::make_shared<GPUTexture>(device, texture, width, height);
}

void GPUDevice::Data::Add_Upload(const std::shared_ptr<GPUTexture> & texture, unsigned level, const GPUImage & image)
{
    const std::size_t start = Append(frame.texture_data, image.pixels, image.size, TEXTURE_ALIGNMENT);
    frame.texture_uploads.push_back({texture, level, image.width, image.height, start});
    // The indices follow the textures in the transfer buffer.
    frame.texture_data.resize((frame.texture_data.size() + TEXTURE_ALIGNMENT - 1) / TEXTURE_ALIGNMENT * TEXTURE_ALIGNMENT);
}

// The new pass draws to the current target.
GPUDevice::Data::Pass & GPUDevice::Data::Add_Pass()
{
    frame.passes.emplace_back();
    frame.passes.back().target = target;
    return frame.passes.back();
}

bool GPUDevice::Data::Resize_Stream(StreamBuffer & stream, std::size_t size) const
{
    if (size <= stream.size)
    {
        return true;
    }

    SDL_ReleaseGPUBuffer(device.get(), stream.buffer);
    stream.size = std::max(Uint32(size), stream.size * 2);
    SDL_GPUBufferCreateInfo info = {};
    info.usage = stream.usage;
    info.size = stream.size;
    stream.buffer = SDL_CreateGPUBuffer(device.get(), &info);
    if (stream.buffer == nullptr)
    {
        stream.size = 0;
        return Report_Failure("SDL_CreateGPUBuffer");
    }
    return true;
}

void GPUDevice::Data::Upload_Stream(SDL_GPUCopyPass * pass, SDL_GPUTransferBuffer * transfer, std::size_t transfer_start, const StreamBuffer & stream, std::size_t size) const
{
    if (size == 0)
    {
        return;
    }
    SDL_GPUTransferBufferLocation source = {};
    source.transfer_buffer = transfer;
    source.offset = Uint32(transfer_start);
    SDL_GPUBufferRegion destination = {};
    destination.buffer = stream.buffer;
    destination.size = Uint32(size);
    // Cycling gives a new buffer when the graphics card still draws from this one.
    SDL_UploadToGPUBuffer(pass, &source, &destination, true);
}

bool GPUDevice::Data::Upload(SDL_GPUCommandBuffer * commands)
{
    const std::size_t index_start = frame.texture_data.size();
    const std::size_t vertex_start = index_start + (frame.index_data.size() + VERTEX_ALIGNMENT - 1) / VERTEX_ALIGNMENT * VERTEX_ALIGNMENT;
    const std::size_t size = vertex_start + frame.vertex_data.size();
    if (size == 0)
    {
        return true;
    }
    if (!Resize_Stream(vertices, frame.vertex_data.size()) || !Resize_Stream(indices, frame.index_data.size()))
    {
        return false;
    }

    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = Uint32(size);
    SDL_GPUTransferBuffer * transfer = SDL_CreateGPUTransferBuffer(device.get(), &info);
    unsigned char * memory = transfer != nullptr ? static_cast<unsigned char *>(SDL_MapGPUTransferBuffer(device.get(), transfer, false)) : nullptr;
    if (memory == nullptr)
    {
        SDL_ReleaseGPUTransferBuffer(device.get(), transfer);
        return Report_Failure("SDL_CreateGPUTransferBuffer");
    }
    std::copy(frame.texture_data.begin(), frame.texture_data.end(), memory);
    std::copy(frame.index_data.begin(), frame.index_data.end(), memory + index_start);
    std::copy(frame.vertex_data.begin(), frame.vertex_data.end(), memory + vertex_start);
    SDL_UnmapGPUTransferBuffer(device.get(), transfer);

    SDL_GPUCopyPass * pass = SDL_BeginGPUCopyPass(commands);
    for (const TextureUpload & upload : frame.texture_uploads)
    {
        SDL_GPUTextureTransferInfo source = {};
        source.transfer_buffer = transfer;
        source.offset = Uint32(upload.start);
        SDL_GPUTextureRegion destination = {};
        destination.texture = upload.texture->Get();
        destination.mip_level = upload.level;
        destination.w = upload.width;
        destination.h = upload.height;
        destination.d = 1;
        SDL_UploadToGPUTexture(pass, &source, &destination, false);
    }
    Upload_Stream(pass, transfer, index_start, indices, frame.index_data.size());
    Upload_Stream(pass, transfer, vertex_start, vertices, frame.vertex_data.size());
    SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTransferBuffer(device.get(), transfer);
    return true;
}

void GPUDevice::Data::Render_Draw(SDL_GPUCommandBuffer * commands, SDL_GPURenderPass * render_pass, const DrawCommand & draw) const
{
    SDL_BindGPUGraphicsPipeline(render_pass, draw.pipeline);
    SDL_SetGPUViewport(render_pass, &draw.viewport);
    SDL_SetGPUScissor(render_pass, &draw.scissor);
    SDL_SetGPUStencilReference(render_pass, draw.stencil_reference);
    SDL_PushGPUVertexUniformData(commands, 0, &draw.vertex_state, sizeof(draw.vertex_state));
    SDL_PushGPUFragmentUniformData(commands, 0, &draw.pixel_state, sizeof(draw.pixel_state));

    SDL_GPUTextureSamplerBinding bindings[STAGE_COUNT] = {};
    for (unsigned stage = 0; stage < STAGE_COUNT; ++stage)
    {
        bindings[stage].texture = draw.textures[stage]->Get();
        bindings[stage].sampler = draw.samplers[stage];
    }
    SDL_BindGPUFragmentSamplers(render_pass, 0, bindings, STAGE_COUNT);

    // End_Frame puts the default vertex at the start of the buffer.
    SDL_GPUBufferBinding buffers[VertexSlot_Count] = {};
    buffers[VertexSlot_Vertices].buffer = vertices.buffer;
    buffers[VertexSlot_Vertices].offset = draw.vertex_start;
    buffers[VertexSlot_Defaults].buffer = vertices.buffer;
    SDL_BindGPUVertexBuffers(render_pass, 0, buffers, VertexSlot_Count);

    if (draw.index_count == 0)
    {
        SDL_DrawGPUPrimitives(render_pass, draw.vertex_count, 1, 0, 0);
        return;
    }
    SDL_GPUBufferBinding index_buffer = {};
    index_buffer.buffer = indices.buffer;
    index_buffer.offset = draw.index_start;
    SDL_BindGPUIndexBuffer(render_pass, &index_buffer, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    SDL_DrawGPUIndexedPrimitives(render_pass, draw.index_count, 1, 0, draw.index_offset, 0);
}

void GPUDevice::Data::Render_Copy(SDL_GPUCommandBuffer * commands, const Pass & pass) const
{
    SDL_GPUTextureLocation source = {};
    source.texture = pass.target.color->Get();
    SDL_GPUTextureLocation destination = {};
    destination.texture = pass.copy->Get();
    SDL_GPUCopyPass * copy_pass = SDL_BeginGPUCopyPass(commands);
    SDL_CopyGPUTextureToTexture(copy_pass, &source, &destination, pass.copy->Get_Width(), pass.copy->Get_Height(), 1, false);
    SDL_EndGPUCopyPass(copy_pass);
}

bool GPUDevice::Data::Render(SDL_GPUCommandBuffer * commands, const Pass & pass)
{
    if (pass.draws.empty() && !pass.clear.color && !pass.clear.depth)
    {
        return true;
    }

    SDL_GPUColorTargetInfo color = {};
    color.texture = pass.target.color->Get();
    if (pass.target.samples != nullptr)
    {
        color.texture = pass.target.samples->Get();
        color.resolve_texture = pass.target.color->Get();
    }
    color.clear_color = pass.clear.color_value;
    color.load_op = pass.clear.color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    color.store_op = pass.target.samples != nullptr ? SDL_GPU_STOREOP_RESOLVE_AND_STORE : SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo depth = {};
    depth.texture = pass.target.depth->Get();
    depth.clear_depth = pass.clear.depth_value;
    depth.load_op = pass.clear.depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.clear_stencil = pass.clear.stencil_value;
    depth.stencil_load_op = depth.load_op;
    depth.stencil_store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass * render_pass = SDL_BeginGPURenderPass(commands, &color, 1, &depth);
    if (render_pass == nullptr)
    {
        return Report_Failure("SDL_BeginGPURenderPass");
    }
    for (const DrawCommand & draw : pass.draws)
    {
        Render_Draw(commands, render_pass, draw);
    }
    SDL_EndGPURenderPass(render_pass);
    return true;
}

// Fills the screen with the picture. Without a ramp, or when the ramp cannot be drawn, the colors stay the same.
bool GPUDevice::Data::Render_Picture(SDL_GPUCommandBuffer * commands, SDL_GPUTexture * screen, SDL_GPUTextureFormat format, Uint32 width, Uint32 height)
{
    const bool is_same_size = width == picture.color->Get_Width() && height == picture.color->Get_Height();
    SamplerState sampler_state;
    sampler_state.u_address = sampler_state.v_address = RenderTextureAddress_Clamp;
    sampler_state.min_filter = sampler_state.mag_filter = is_same_size ? RenderTextureFilter_Point : RenderTextureFilter_Linear;
    SDL_GPUGraphicsPipeline * pipeline = !gamma_ramp.empty() ? Get_Present_Pipeline(format) : nullptr;
    SDL_GPUSampler * sampler = pipeline != nullptr ? Get_Sampler(sampler_state) : nullptr;
    if (sampler == nullptr)
    {
        SDL_GPUBlitInfo info = {};
        info.source.texture = picture.color->Get();
        info.source.w = picture.color->Get_Width();
        info.source.h = picture.color->Get_Height();
        info.destination.texture = screen;
        info.destination.w = width;
        info.destination.h = height;
        info.load_op = SDL_GPU_LOADOP_DONT_CARE;
        info.filter = is_same_size ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(commands, &info);
        return true;
    }

    SDL_GPUColorTargetInfo color = {};
    color.texture = screen;
    color.load_op = SDL_GPU_LOADOP_DONT_CARE;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass * render_pass = SDL_BeginGPURenderPass(commands, &color, 1, nullptr);
    if (render_pass == nullptr)
    {
        return Report_Failure("SDL_BeginGPURenderPass");
    }
    SDL_GPUTextureSamplerBinding binding = {};
    binding.texture = picture.color->Get();
    binding.sampler = sampler;
    SDL_BindGPUGraphicsPipeline(render_pass, pipeline);
    SDL_BindGPUFragmentSamplers(render_pass, 0, &binding, 1);
    SDL_PushGPUFragmentUniformData(commands, 0, gamma_ramp.data(), Uint32(gamma_ramp.size() * sizeof(float)));
    SDL_DrawGPUPrimitives(render_pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(render_pass);
    return true;
}

bool GPUDevice::Data::Is_Whole_Target(const RenderViewport & area) const
{
    return target.color != nullptr && area.x == 0 && area.y == 0 && area.width == target.color->Get_Width() && area.height == target.color->Get_Height();
}

std::unique_ptr<GPUDevice> GPUDevice::Create(void * window)
{
    std::unique_ptr<Data> data(new Data);
#ifdef WWDEBUG
    const bool debug_mode = true;
#else
    const bool debug_mode = false;
#endif
    data->device.reset(SDL_CreateGPUDevice(SHADER_FORMATS, debug_mode, nullptr), [](SDL_GPUDevice * device) { SDL_DestroyGPUDevice(device); });
    if (data->device == nullptr)
    {
        Report_Failure("SDL_CreateGPUDevice");
        return nullptr;
    }
    if (window != nullptr)
    {
        if (!SDL_ClaimWindowForGPUDevice(data->device.get(), static_cast<SDL_Window *>(window)))
        {
            Report_Failure("SDL_ClaimWindowForGPUDevice");
            return nullptr;
        }
        data->window = static_cast<SDL_Window *>(window);
    }
    if (!data->Init())
    {
        return nullptr;
    }

    std::unique_ptr<GPUDevice> device(new GPUDevice(std::move(data)));
    const std::uint32_t opaque_black = 0xff000000;
    device->m_data->missing_texture = device->Create_Texture(GPUTextureFormat_BGRA8, {{&opaque_black, sizeof(opaque_black), 1, 1}});
    return device->m_data->missing_texture != nullptr ? std::move(device) : nullptr;
}

GPUDevice::GPUDevice(std::unique_ptr<Data> data) :
    m_data(std::move(data))
{
}

GPUDevice::~GPUDevice() = default;

const char * GPUDevice::Get_Driver_Name() const
{
    return SDL_GetGPUDeviceDriver(m_data->device.get());
}

bool GPUDevice::Supports_Format(GPUTextureFormat format) const
{
    return SDL_GPUTextureSupportsFormat(m_data->device.get(), To_SDL_Format(format), SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
}

unsigned GPUDevice::Set_Sample_Count(unsigned count)
{
    SDL_GPUDevice * device = m_data->device.get();
    m_data->sample_count = 1;
    for (unsigned candidate : {2, 4, 8})
    {
        const SDL_GPUSampleCount samples = To_SDL_Sample_Count(candidate);
        if (candidate <= count && SDL_GPUTextureSupportsSampleCount(device, COLOR_FORMAT, samples) && SDL_GPUTextureSupportsSampleCount(device, m_data->depth_format, samples))
        {
            m_data->sample_count = candidate;
        }
    }
    return m_data->sample_count;
}

bool GPUDevice::Set_Size(unsigned width, unsigned height)
{
    // The textures that were drawn to stay valid.
    if (!m_data->frame.passes.empty())
    {
        End_Frame();
    }
    Data::Target picture;
    picture.color = m_data->Create_Texture(COLOR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
    picture.depth = m_data->Create_Texture(m_data->depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, width, height, 1, m_data->sample_count);
    if (m_data->sample_count > 1)
    {
        picture.sample_count = m_data->sample_count;
        picture.samples = m_data->Create_Texture(COLOR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, width, height, 1, m_data->sample_count);
    }
    if (picture.color == nullptr || picture.depth == nullptr || (picture.sample_count > 1 && picture.samples == nullptr))
    {
        return false;
    }
    m_data->picture = picture;
    Set_Target(nullptr);

    // New textures hold random values.
    Clear(true, true, {0.0f, 0.0f, 0.0f, 0.0f}, 1.0f, 0);
    return true;
}

void GPUDevice::Set_Vertical_Sync(bool enable)
{
    if (m_data->window == nullptr)
    {
        return;
    }
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!enable)
    {
        for (SDL_GPUPresentMode candidate : {SDL_GPU_PRESENTMODE_MAILBOX, SDL_GPU_PRESENTMODE_IMMEDIATE})
        {
            if (SDL_WindowSupportsGPUPresentMode(m_data->device.get(), m_data->window, candidate))
            {
                mode = candidate;
                break;
            }
        }
    }
    if (!SDL_SetGPUSwapchainParameters(m_data->device.get(), m_data->window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode))
    {
        Report_Failure("SDL_SetGPUSwapchainParameters");
    }
}

std::shared_ptr<GPUTexture> GPUDevice::Create_Texture(GPUTextureFormat format, const std::vector<GPUImage> & levels)
{
    WWASSERT(!levels.empty());
    const std::shared_ptr<GPUTexture> texture = m_data->Create_Texture(To_SDL_Format(format), SDL_GPU_TEXTUREUSAGE_SAMPLER, levels[0].width, levels[0].height, unsigned(levels.size()));
    for (unsigned level = 0; texture != nullptr && level < levels.size(); ++level)
    {
        m_data->Add_Upload(texture, level, levels[level]);
    }
    return texture;
}

std::shared_ptr<GPUTexture> GPUDevice::Create_Target_Texture(const GPUImage & image)
{
    const std::shared_ptr<GPUTexture> texture = m_data->Create_Texture(COLOR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, image.width, image.height);
    if (texture != nullptr)
    {
        m_data->Add_Upload(texture, 0, image);
    }
    return texture;
}

bool GPUDevice::Set_Target(const std::shared_ptr<GPUTexture> & texture, bool use_picture_depth)
{
    Data::Target target = m_data->picture;
    const bool has_own_depth = texture != nullptr && !use_picture_depth;
    if (texture != nullptr && use_picture_depth)
    {
        if (target.color == nullptr || target.color->Get_Width() != texture->Get_Width() || target.color->Get_Height() != texture->Get_Height() || target.sample_count > 1)
        {
            return false;
        }
        target.color = texture;
    }
    if (has_own_depth)
    {
        std::shared_ptr<GPUTexture> & depth = m_data->texture_depth;
        if (depth == nullptr || depth->Get_Width() != texture->Get_Width() || depth->Get_Height() != texture->Get_Height())
        {
            depth = m_data->Create_Texture(m_data->depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, texture->Get_Width(), texture->Get_Height());
        }
        if (depth == nullptr)
        {
            return false;
        }
        target = Data::Target();
        target.color = texture;
        target.depth = depth;
    }
    m_data->target = target;
    if (target.color == nullptr)
    {
        return false;
    }

    Set_Viewport({0, 0, target.color->Get_Width(), target.color->Get_Height(), 0.0f, 1.0f});
    m_data->Add_Pass().clear.depth = has_own_depth;
    return true;
}

void GPUDevice::Set_Viewport(const RenderViewport & viewport)
{
    RenderViewport & current = m_data->viewport;
    const GPUTexture * target = m_data->target.color.get();
    const unsigned width = target != nullptr ? target->Get_Width() : 0;
    const unsigned height = target != nullptr ? target->Get_Height() : 0;
    current = viewport;
    current.x = std::min(viewport.x, width);
    current.y = std::min(viewport.y, height);
    current.width = std::min(viewport.width, width - current.x);
    current.height = std::min(viewport.height, height - current.y);
}

const RenderViewport & GPUDevice::Get_Viewport() const
{
    return m_data->viewport;
}

void GPUDevice::Clear(bool clear_color, bool clear_depth, const float (&color)[4], float depth, unsigned stencil)
{
    if (!clear_color && !clear_depth)
    {
        return;
    }

    if (m_data->Is_Whole_Target(m_data->viewport))
    {
        std::vector<Data::Pass> & passes = m_data->frame.passes;
        Data::Pass & pass = passes.empty() || !passes.back().draws.empty() ? m_data->Add_Pass() : passes.back();
        if (clear_color)
        {
            pass.clear.color = true;
            pass.clear.color_value = {color[0], color[1], color[2], color[3]};
        }
        if (clear_depth)
        {
            pass.clear.depth = true;
            pass.clear.depth_value = depth;
            pass.clear.stencil_value = Uint8(stencil);
        }
        return;
    }

    // A graphics card can only clear a whole texture, so this draws a rectangle.
    const RenderViewport & area = m_data->viewport;
    const float left = float(area.x) - 0.5f;
    const float top = float(area.y) - 0.5f;
    const float right = left + float(area.width);
    const float bottom = top + float(area.height);
    std::uint32_t diffuse = 0;
    for (unsigned channel : {3, 0, 1, 2})
    {
        diffuse = diffuse << 8 | std::uint32_t(std::clamp(color[channel], 0.0f, 1.0f) * 255.0f + 0.5f);
    }
    const ClearVertex vertices[] = {
        {{left, top, depth, 1.0f}, diffuse},
        {{right, top, depth, 1.0f}, diffuse},
        {{left, bottom, depth, 1.0f}, diffuse},
        {{right, bottom, depth, 1.0f}, diffuse},
    };

    GPUDraw draw = {};
    draw.pipeline.layout.size = sizeof(ClearVertex);
    draw.pipeline.layout.position_has_w = 1;
    draw.pipeline.layout.diffuse = offsetof(ClearVertex, diffuse);
    draw.pipeline.is_strip = 1;
    draw.pipeline.color_write_mask = clear_color ? RenderColorWrite_RGB | RenderColorWrite_Alpha : RenderColorWrite_None;
    draw.pipeline.depth_write = clear_depth;
    draw.pipeline.depth_compare = RenderCompare_Always;
    draw.pipeline.stencil_enable = clear_depth;
    draw.pipeline.stencil_pass = clear_depth ? RenderStencilOp_Replace : RenderStencilOp_Keep;
    draw.stencil_reference = stencil;
    draw.vertex_state.position_in_pixels = 1.0f;
    draw.vertices = vertices;
    draw.vertex_count = ARRAY_SIZE(vertices);
    Draw(draw);
}

void GPUDevice::Draw(const GPUDraw & draw)
{
    const RenderViewport & area = m_data->viewport;
    if (draw.vertex_count == 0 || area.width == 0 || area.height == 0)
    {
        return;
    }

    Data::DrawCommand command;
    PipelineState pipeline = draw.pipeline;
    pipeline.sample_count = m_data->target.sample_count;
    command.pipeline = m_data->Get_Pipeline(pipeline);
    if (command.pipeline == nullptr)
    {
        return;
    }
    for (unsigned stage = 0; stage < STAGE_COUNT; ++stage)
    {
        // A graphics card cannot read the texture that it draws to.
        const bool can_read = draw.textures[stage] != nullptr && draw.textures[stage] != m_data->target.color;
        command.textures[stage] = can_read ? draw.textures[stage] : m_data->missing_texture;
        command.samplers[stage] = m_data->Get_Sampler(draw.samplers[stage]);
        if (command.samplers[stage] == nullptr)
        {
            return;
        }
    }

    // A position in pixels counts from the corner of the target, and all others from the center of the viewport.
    command.scissor = {int(area.x), int(area.y), int(area.width), int(area.height)};
    if (draw.vertex_state.position_in_pixels != 0.0f)
    {
        command.viewport = {0.0f, 0.0f, float(m_data->target.color->Get_Width()), float(m_data->target.color->Get_Height()), 0.0f, 1.0f};
    }
    else
    {
        command.viewport = {float(area.x), float(area.y), float(area.width), float(area.height), area.min_z, area.max_z};
    }
    command.vertex_state = draw.vertex_state;
    command.vertex_state.pixel_size[0] = 2.0f / command.viewport.w;
    command.vertex_state.pixel_size[1] = 2.0f / command.viewport.h;
    command.pixel_state = draw.pixel_state;
    command.stencil_reference = Uint8(draw.stencil_reference);

    Data::Frame & frame = m_data->frame;
    if (frame.vertex_data.empty())
    {
        const DefaultVertex default_vertex;
        Append(frame.vertex_data, &default_vertex, sizeof(default_vertex), VERTEX_ALIGNMENT);
    }
    command.vertex_start = Uint32(Append(frame.vertex_data, draw.vertices, std::size_t(draw.vertex_count) * draw.pipeline.layout.size, VERTEX_ALIGNMENT));
    command.vertex_count = draw.vertex_count;
    if (draw.indices != nullptr)
    {
        command.index_start = Uint32(Append(frame.index_data, draw.indices, draw.index_count * sizeof(*draw.indices), VERTEX_ALIGNMENT));
        command.index_count = draw.index_count;
        command.index_offset = draw.index_offset;
    }

    if (frame.passes.empty())
    {
        m_data->Add_Pass();
    }
    frame.passes.back().draws.push_back(std::move(command));
}

bool GPUDevice::Copy_Picture(const std::shared_ptr<GPUTexture> & texture)
{
    const GPUTexture * picture = m_data->picture.color.get();
    if (picture == nullptr || texture->Get_Width() != picture->Get_Width() || texture->Get_Height() != picture->Get_Height())
    {
        return false;
    }
    Data::Pass & pass = m_data->Add_Pass();
    pass.target = m_data->picture;
    pass.copy = texture;
    // What follows is drawn after the copy.
    m_data->Add_Pass();
    return true;
}

bool GPUDevice::End_Frame()
{
    SDL_GPUCommandBuffer * commands = SDL_AcquireGPUCommandBuffer(m_data->device.get());
    if (commands == nullptr)
    {
        return Report_Failure("SDL_AcquireGPUCommandBuffer");
    }

    bool success = m_data->Upload(commands);
    for (std::size_t i = 0; success && i < m_data->frame.passes.size(); ++i)
    {
        const Data::Pass & pass = m_data->frame.passes[i];
        success = m_data->Render(commands, pass);
        if (success && pass.copy != nullptr)
        {
            m_data->Render_Copy(commands, pass);
        }
    }
    m_data->frame = Data::Frame();

    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        return Report_Failure("SDL_SubmitGPUCommandBuffer");
    }
    return success;
}

void GPUDevice::Set_Gamma_Ramp(const unsigned short * ramp)
{
    m_data->gamma_ramp.clear();
    for (std::size_t i = 0; ramp != nullptr && i < RAMP_SIZE; ++i)
    {
        m_data->gamma_ramp.push_back(ramp[i] / 65535.0f);
    }
}

bool GPUDevice::Present()
{
    if (m_data->window == nullptr || m_data->picture.color == nullptr)
    {
        return false;
    }

    SDL_GPUCommandBuffer * commands = SDL_AcquireGPUCommandBuffer(m_data->device.get());
    if (commands == nullptr)
    {
        return Report_Failure("SDL_AcquireGPUCommandBuffer");
    }

    SDL_GPUTexture * screen = nullptr;
    Uint32 screen_width = 0;
    Uint32 screen_height = 0;
    bool success = SDL_WaitAndAcquireGPUSwapchainTexture(commands, m_data->window, &screen, &screen_width, &screen_height);
    if (!success)
    {
        Report_Failure("SDL_WaitAndAcquireGPUSwapchainTexture");
    }
    // There is no screen texture while the window is minimized.
    if (screen != nullptr)
    {
        const SDL_GPUTextureFormat format = SDL_GetGPUSwapchainTextureFormat(m_data->device.get(), m_data->window);
        success = m_data->Render_Picture(commands, screen, format, screen_width, screen_height);
    }
    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        return Report_Failure("SDL_SubmitGPUCommandBuffer");
    }
    return success;
}

bool GPUDevice::Read_Presented_Pixels(unsigned width, unsigned height, std::vector<unsigned char> & pixels)
{
    if (m_data->picture.color == nullptr)
    {
        return false;
    }
    const std::shared_ptr<GPUTexture> screen = m_data->Create_Texture(COLOR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
    SDL_GPUCommandBuffer * commands = screen != nullptr ? SDL_AcquireGPUCommandBuffer(m_data->device.get()) : nullptr;
    if (commands == nullptr)
    {
        return Report_Failure("SDL_AcquireGPUCommandBuffer");
    }
    const bool success = m_data->Render_Picture(commands, screen->Get(), COLOR_FORMAT, width, height);
    if (!SDL_SubmitGPUCommandBuffer(commands))
    {
        return Report_Failure("SDL_SubmitGPUCommandBuffer");
    }
    return success && Read_Pixels(*screen, pixels);
}

bool GPUDevice::Read_Pixels(std::vector<unsigned char> & pixels)
{
    return m_data->picture.color != nullptr && Read_Pixels(*m_data->picture.color, pixels);
}

bool GPUDevice::Read_Pixels(const GPUTexture & texture, std::vector<unsigned char> & pixels)
{
    SDL_GPUDevice * device = m_data->device.get();
    const Uint32 size = texture.Get_Width() * texture.Get_Height() * 4;
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = size;
    SDL_GPUTransferBuffer * transfer = SDL_CreateGPUTransferBuffer(device, &info);
    SDL_GPUCommandBuffer * commands = transfer != nullptr ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
    if (commands == nullptr)
    {
        SDL_ReleaseGPUTransferBuffer(device, transfer);
        return Report_Failure("SDL_CreateGPUTransferBuffer");
    }

    SDL_GPUTextureRegion source = {};
    source.texture = texture.Get();
    source.w = texture.Get_Width();
    source.h = texture.Get_Height();
    source.d = 1;
    SDL_GPUTextureTransferInfo destination = {};
    destination.transfer_buffer = transfer;
    SDL_GPUCopyPass * pass = SDL_BeginGPUCopyPass(commands);
    SDL_DownloadFromGPUTexture(pass, &source, &destination);
    SDL_EndGPUCopyPass(pass);

    bool success = false;
    SDL_GPUFence * fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (fence != nullptr && SDL_WaitForGPUFences(device, true, &fence, 1))
    {
        if (const void * memory = SDL_MapGPUTransferBuffer(device, transfer, false))
        {
            const unsigned char * bytes = static_cast<const unsigned char *>(memory);
            pixels.assign(bytes, bytes + size);
            SDL_UnmapGPUTransferBuffer(device, transfer);
            success = true;
        }
    }
    SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    return success || Report_Failure("SDL_DownloadFromGPUTexture");
}
