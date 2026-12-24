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

// Turns the shader of a mesh into the state of the pipeline. This has the same results as DX8Shader.cpp on a graphics
// card that supports everything.

#include "GPUBackend.h"

#include "WW3D2/shader.h"
#include "WW3D2/ww3d.h"

using namespace FixedFunction;

namespace
{

const unsigned char ALPHA_REFERENCE = 0x60;

RenderBlend Get_Source_Blend(const ShaderClass & shader)
{
    switch (shader.Get_Src_Blend_Func())
    {
    case ShaderClass::SRCBLEND_ZERO:
        return RenderBlend_Zero;
    case ShaderClass::SRCBLEND_SRC_ALPHA:
        return RenderBlend_SrcAlpha;
    case ShaderClass::SRCBLEND_ONE_MINUS_SRC_ALPHA:
        return RenderBlend_DestColor; // DX8Shader.cpp does the same, despite the name.
    default:
        return RenderBlend_One;
    }
}

RenderBlend Get_Destination_Blend(const ShaderClass & shader)
{
    switch (shader.Get_Dst_Blend_Func())
    {
    case ShaderClass::DSTBLEND_ONE:
        return RenderBlend_One;
    case ShaderClass::DSTBLEND_SRC_COLOR:
        return RenderBlend_SrcColor;
    case ShaderClass::DSTBLEND_ONE_MINUS_SRC_COLOR:
        return RenderBlend_InvSrcColor;
    case ShaderClass::DSTBLEND_SRC_ALPHA:
        return RenderBlend_SrcAlpha;
    case ShaderClass::DSTBLEND_ONE_MINUS_SRC_ALPHA:
        return RenderBlend_InvSrcAlpha;
    default:
        return RenderBlend_Zero;
    }
}

void Apply_Blending(const ShaderClass & shader)
{
    RenderBlend source = RenderBlend_Zero;
    RenderBlend destination = RenderBlend_One;
    if (shader.Get_Color_Mask() == ShaderClass::COLOR_WRITE_ENABLE)
    {
        source = Get_Source_Blend(shader);
        destination = Get_Destination_Blend(shader);
    }
    const bool is_blended = source != RenderBlend_One || destination != RenderBlend_Zero;
    if (is_blended)
    {
        Renderer::Set_Blend_Factors(source, destination);
    }
    Renderer::Set_Alpha_Blend_Enable(is_blended);

    const bool is_tested = shader.Get_Alpha_Test() == ShaderClass::ALPHATEST_ENABLE;
    if (is_tested)
    {
        Renderer::Set_Alpha_Test_Reference(ALPHA_REFERENCE);
        Renderer::Set_Alpha_Test_Compare(RenderCompare_GreaterEqual);
    }
    Renderer::Set_Alpha_Test_Enable(is_tested);
}

void Apply_Fog(const ShaderClass & shader)
{
    const ShaderClass::FogFuncType function = shader.Get_Fog_Func();
    const bool is_enabled = GPUBackend::Scene_Fog_Enabled && function != ShaderClass::FOG_DISABLE;
    Renderer::Set_Fog_Enable(is_enabled);
    if (!is_enabled)
    {
        return;
    }
    switch (function)
    {
    case ShaderClass::FOG_SCALE_FRAGMENT:
        Renderer::Set_Fog_Color(0);
        break;
    case ShaderClass::FOG_WHITE:
        Renderer::Set_Fog_Color(0xffffff);
        break;
    default:
        Renderer::Set_Fog_Color(GPUBackend::Scene_Fog_Color);
        break;
    }
}

void Apply_First_Stage(const ShaderClass & shader)
{
    Stage color = {StageOperation_Modulate, StageArgument_Texture, StageArgument_Diffuse};
    Stage alpha = color;

    if (WW3D::Is_Coloring_Enabled())
    {
        color.operation = alpha.operation = StageOperation_SelectArg2;
        color.argument2 = alpha.argument2 = StageArgument_Constant;
    }
    else if (shader.Get_Texturing() == ShaderClass::TEXTURING_ENABLE)
    {
        switch (shader.Get_Primary_Gradient())
        {
        case ShaderClass::GRADIENT_DISABLE:
            color.operation = alpha.operation = StageOperation_SelectArg1;
            break;
        case ShaderClass::GRADIENT_ADD:
            color.operation = StageOperation_Add;
            break;
        case ShaderClass::GRADIENT_MODULATE2X:
            color.operation = StageOperation_Modulate2X;
            break;
        case ShaderClass::GRADIENT_BUMPENVMAP:
        case ShaderClass::GRADIENT_BUMPENVMAPLUMINANCE:
            // What DX8Shader.cpp uses on a graphics card without bump maps.
            color.operation = alpha.operation = StageOperation_SelectArg2;
            break;
        default:
            break;
        }
    }
    else
    {
        color.operation = alpha.operation = shader.Get_Primary_Gradient() == ShaderClass::GRADIENT_DISABLE ? StageOperation_Disable : StageOperation_SelectArg2;
    }

    GPUBackend::Pixel.color_stage[0] = color;
    GPUBackend::Pixel.alpha_stage[0] = alpha;
}

StageOperation Get_Detail_Color_Operation(const ShaderClass & shader)
{
    switch (shader.Get_Post_Detail_Color_Func())
    {
    case ShaderClass::DETAILCOLOR_DETAIL:
        return StageOperation_SelectArg1;
    case ShaderClass::DETAILCOLOR_SCALE:
        return StageOperation_Modulate;
    case ShaderClass::DETAILCOLOR_INVSCALE:
        return StageOperation_AddSmooth;
    case ShaderClass::DETAILCOLOR_ADD:
        return StageOperation_Add;
    case ShaderClass::DETAILCOLOR_SUB:
    case ShaderClass::DETAILCOLOR_SUBR:
        return StageOperation_Subtract;
    case ShaderClass::DETAILCOLOR_BLEND:
        return StageOperation_BlendTextureAlpha;
    case ShaderClass::DETAILCOLOR_DETAILBLEND:
        return StageOperation_BlendCurrentAlpha;
    case ShaderClass::DETAILCOLOR_ADDSIGNED:
        return StageOperation_AddSigned;
    case ShaderClass::DETAILCOLOR_ADDSIGNED2X:
        return StageOperation_AddSigned2X;
    case ShaderClass::DETAILCOLOR_SCALE2X:
        return StageOperation_Modulate2X;
    case ShaderClass::DETAILCOLOR_MODALPHAADDCOLOR:
        return StageOperation_ModulateAlphaAddColor;
    default:
        return StageOperation_Disable;
    }
}

StageOperation Get_Detail_Alpha_Operation(const ShaderClass & shader)
{
    switch (shader.Get_Post_Detail_Alpha_Func())
    {
    case ShaderClass::DETAILALPHA_DETAIL:
        return StageOperation_SelectArg1;
    case ShaderClass::DETAILALPHA_SCALE:
        return StageOperation_Modulate;
    case ShaderClass::DETAILALPHA_INVSCALE:
        return StageOperation_AddSmooth;
    default:
        return StageOperation_Disable;
    }
}

void Apply_Second_Stage(const ShaderClass & shader)
{
    Stage color;
    Stage alpha;
    if (shader.Get_Texturing() == ShaderClass::TEXTURING_ENABLE)
    {
        color.operation = Get_Detail_Color_Operation(shader);
        alpha.operation = Get_Detail_Alpha_Operation(shader);

        const ShaderClass::DetailColorFuncType function = shader.Get_Post_Detail_Color_Func();
        if (function == ShaderClass::DETAILCOLOR_SUBR || function == ShaderClass::DETAILCOLOR_MODALPHAADDCOLOR)
        {
            color.argument1 = StageArgument_Current;
            color.argument2 = StageArgument_Texture;
        }

        // When only one of the two is in use, the other passes its value on.
        if (color.operation != StageOperation_Disable && alpha.operation == StageOperation_Disable)
        {
            alpha.operation = StageOperation_SelectArg2;
        }
        else if (color.operation == StageOperation_Disable && alpha.operation != StageOperation_Disable)
        {
            color.operation = StageOperation_SelectArg2;
        }
    }
    GPUBackend::Pixel.color_stage[1] = color;
    GPUBackend::Pixel.alpha_stage[1] = alpha;
}

} // namespace

void ShaderClass::Apply()
{
    const unsigned long diff = ShaderDirty ? ~0ul : CurrentShader ^ ShaderBits;
    CurrentShader = ShaderBits;
    ShaderDirty = false;

    // A part that did not change keeps the changes that were made to it directly.
    const unsigned long blend_mask = MASK_COLORMASK | MASK_SRCBLEND | MASK_DSTBLEND | MASK_ALPHATEST;
    const unsigned long first_stage_mask = MASK_PRIGRADIENT | MASK_TEXTURING;
    const unsigned long second_stage_mask = MASK_POSTDETAILCOLORFUNC | MASK_POSTDETAILALPHAFUNC | MASK_TEXTURING;

    if ((diff & blend_mask) != 0)
    {
        Apply_Blending(*this);
    }
    if ((diff & MASK_FOG) != 0)
    {
        Apply_Fog(*this);
    }
    if ((diff & first_stage_mask) != 0)
    {
        Apply_First_Stage(*this);
    }
    if ((diff & second_stage_mask) != 0)
    {
        Apply_Second_Stage(*this);
    }
    if ((diff & ~(blend_mask | first_stage_mask | second_stage_mask | MASK_FOG)) != 0)
    {
        Renderer::Set_Specular_Enable(Get_Secondary_Gradient() == SECONDARY_GRADIENT_ENABLE);
        Renderer::Set_Depth_Compare(static_cast<RenderCompare>(Get_Depth_Compare()));
        Renderer::Set_Depth_Write_Enable(Get_Depth_Mask() == DEPTH_WRITE_ENABLE);
        Renderer::Set_Alpha_Test_Enable(Get_Alpha_Test() == ALPHATEST_ENABLE);
        const CullMode cull_mode = Is_Backface_Culling_Inverted() ? CullMode_CounterClockwise : CullMode_Clockwise;
        GPUBackend::Pipeline.cull_mode = Get_Cull_Mode() == CULL_MODE_ENABLE ? cull_mode : CullMode_None;
    }
}
