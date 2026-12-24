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

// Everything that one draw call needs of the Direct3D 8 pipeline, as plain values. GPUBackend.cpp collects it from
// the calls of the engine, and GPUDevice.cpp draws with it. The structures VertexState and PixelState have the same
// layout as in Shaders/FixedFunction.vert and Shaders/FixedFunction.frag.

#pragma once

#include "WW3D2/Renderer.h"

#include <cstdint>

namespace FixedFunction
{

const unsigned STAGE_COUNT = 4;
const unsigned TEXCOORD_COUNT = 2;

enum StageOperation : std::int32_t
{
    StageOperation_Disable,
    StageOperation_SelectArg1,
    StageOperation_SelectArg2,
    StageOperation_Modulate,
    StageOperation_Modulate2X,
    StageOperation_Add,
    StageOperation_AddSigned,
    StageOperation_AddSigned2X,
    StageOperation_AddSmooth,
    StageOperation_Subtract,
    StageOperation_BlendTextureAlpha,
    StageOperation_BlendCurrentAlpha,
    StageOperation_ModulateAlphaAddColor,
    StageOperation_MultiplyAdd,
    StageOperation_DotProduct3
};

enum StageArgument : std::int32_t
{
    StageArgument_Current, // The result of the previous stage.
    StageArgument_Diffuse,
    StageArgument_Texture,
    StageArgument_Constant,
    StageArgument_ConstantAlpha
};

struct Stage
{
    StageOperation operation = StageOperation_Disable;
    StageArgument argument1 = StageArgument_Texture;
    StageArgument argument2 = StageArgument_Current;
    StageArgument argument3 = StageArgument_Current; // Only for StageOperation_MultiplyAdd, which adds it.
};

struct TextureCoordinate
{
    std::int32_t transform_count = 0; // 0 uses the coordinates of the vertex.
    std::int32_t set = 0;
    std::int32_t projected = 0;
    std::int32_t unused = 0;
};

struct VertexState
{
    float world_view_projection[4][4];
    float texture_transform[STAGE_COUNT][4][4];
    TextureCoordinate texture_coordinate[STAGE_COUNT];
    float pixel_size[2]; // In clip space. The device sets it.
    float position_in_pixels;
    float unused;
};

struct PixelState
{
    Stage color_stage[STAGE_COUNT];
    Stage alpha_stage[STAGE_COUNT];
    float constant_color[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // RGBA
    std::int32_t alpha_compare = RenderCompare_Always;
    std::int32_t alpha_reference = 0;
    std::int32_t unused[2] = {};
};

static_assert(sizeof(VertexState) == 64 + STAGE_COUNT * (64 + 16) + 16, "The shader has another layout");
static_assert(sizeof(PixelState) == STAGE_COUNT * 32 + 32, "The shader has another layout");

const std::uint32_t NO_VERTEX_ATTRIBUTE = ~0u;

// Where the parts of a vertex are, in bytes. A missing color is white, and missing texture coordinates are 0.
struct VertexLayout
{
    std::uint32_t size = 0;
    std::uint32_t position = 0;
    std::uint32_t position_has_w = 0;
    std::uint32_t diffuse = NO_VERTEX_ATTRIBUTE;
    std::uint32_t texcoord[TEXCOORD_COUNT] = {NO_VERTEX_ATTRIBUTE, NO_VERTEX_ATTRIBUTE};
};

enum CullMode : std::uint32_t
{
    CullMode_None,
    CullMode_Clockwise,
    CullMode_CounterClockwise
};

// The part of the state that a graphics card compiles in advance. It holds only 32 bit values and no padding, so
// that two of them can be compared as bytes.
struct PipelineState
{
    VertexLayout layout;
    std::uint32_t is_strip = 0;
    std::uint32_t is_wireframe = 0;
    CullMode cull_mode = CullMode_None;
    std::uint32_t blend_enable = 0;
    std::uint32_t blend_source = RenderBlend_One;
    std::uint32_t blend_destination = RenderBlend_Zero;
    std::uint32_t blend_operation = RenderBlendOp_Add;
    std::uint32_t color_write_mask = RenderColorWrite_RGB | RenderColorWrite_Alpha;
    std::uint32_t depth_test = 1;
    std::uint32_t depth_write = 1;
    std::uint32_t depth_compare = RenderCompare_LessEqual;
    std::uint32_t depth_bias = 0;
};

static_assert(sizeof(PipelineState) == 18 * 4, "The structure has padding");

struct SamplerState
{
    std::uint32_t min_filter = RenderTextureFilter_Point;
    std::uint32_t mag_filter = RenderTextureFilter_Point;
    std::uint32_t mip_filter = RenderTextureFilter_None;
    std::uint32_t u_address = RenderTextureAddress_Wrap;
    std::uint32_t v_address = RenderTextureAddress_Wrap;
    std::uint32_t max_anisotropy = 1;
};

} // namespace FixedFunction
