#version 450

// The texture stages, the specular color, the fog and the alpha test of Direct3D 8. See FixedFunctionState.h for the values.

const int OP_DISABLE = 0;
const int OP_SELECT_ARG1 = 1;
const int OP_SELECT_ARG2 = 2;
const int OP_MODULATE = 3;
const int OP_MODULATE_2X = 4;
const int OP_ADD = 5;
const int OP_ADD_SIGNED = 6;
const int OP_ADD_SIGNED_2X = 7;
const int OP_ADD_SMOOTH = 8;
const int OP_SUBTRACT = 9;
const int OP_BLEND_TEXTURE_ALPHA = 10;
const int OP_BLEND_CURRENT_ALPHA = 11;
const int OP_MODULATE_ALPHA_ADD_COLOR = 12;
const int OP_MULTIPLY_ADD = 13;
const int OP_DOT_PRODUCT_3 = 14;

const int ARG_CURRENT = 0;
const int ARG_DIFFUSE = 1;
const int ARG_TEXTURE = 2;
const int ARG_CONSTANT = 3;
const int ARG_CONSTANT_ALPHA = 4;
const int ARG_DIFFUSE_ALPHA = 5;

const int COMPARE_NEVER = 0;
const int COMPARE_LESS = 1;
const int COMPARE_EQUAL = 2;
const int COMPARE_LESS_EQUAL = 3;
const int COMPARE_GREATER = 4;
const int COMPARE_NOT_EQUAL = 5;
const int COMPARE_GREATER_EQUAL = 6;
const int COMPARE_ALWAYS = 7;

// See PixelProgram.h.
const int PROGRAM_NONE = 0;
const int PROGRAM_RIVER_WATER = 1;
const int PROGRAM_LAKE_WATER = 2;

layout(set = 2, binding = 0) uniform sampler2D texture0;
layout(set = 2, binding = 1) uniform sampler2D texture1;
layout(set = 2, binding = 2) uniform sampler2D texture2;
layout(set = 2, binding = 3) uniform sampler2D texture3;

layout(set = 3, binding = 0) uniform PixelState
{
    // x: operation. yzw: first, second and third argument.
    ivec4 color_stage[4];
    ivec4 alpha_stage[4];
    vec4 constant_color;
    vec4 fog_color;
    // x: comparison. y: reference from 0 to 255. z: pixel program.
    ivec4 alpha_test;
};

layout(location = 0) in vec4 in_diffuse;
layout(location = 1) in vec4 in_texcoord[4];
layout(location = 5) in vec4 in_specular_fog;

layout(location = 0) out vec4 out_color;

vec4 argument(int source, vec4 current, vec4 texel)
{
    switch (source)
    {
    case ARG_DIFFUSE: return in_diffuse;
    case ARG_TEXTURE: return texel;
    case ARG_CONSTANT: return constant_color;
    case ARG_CONSTANT_ALPHA: return constant_color.aaaa;
    case ARG_DIFFUSE_ALPHA: return in_diffuse.aaaa;
    default: return current;
    }
}

vec4 combine(ivec4 stage, vec4 current, vec4 texel)
{
    vec4 a = argument(stage.y, current, texel);
    vec4 b = argument(stage.z, current, texel);
    vec4 result = current;

    switch (stage.x)
    {
    case OP_SELECT_ARG1: result = a; break;
    case OP_SELECT_ARG2: result = b; break;
    case OP_MODULATE: result = a * b; break;
    case OP_MODULATE_2X: result = a * b * 2.0; break;
    case OP_ADD: result = a + b; break;
    case OP_ADD_SIGNED: result = a + b - 0.5; break;
    case OP_ADD_SIGNED_2X: result = (a + b - 0.5) * 2.0; break;
    case OP_ADD_SMOOTH: result = a + b - a * b; break;
    case OP_SUBTRACT: result = a - b; break;
    case OP_BLEND_TEXTURE_ALPHA: result = mix(b, a, texel.a); break;
    case OP_BLEND_CURRENT_ALPHA: result = mix(b, a, current.a); break;
    case OP_MODULATE_ALPHA_ADD_COLOR: result = a + a.a * b; break;
    case OP_MULTIPLY_ADD: result = argument(stage.w, current, texel) + a * b; break;
    case OP_DOT_PRODUCT_3: result = vec4(4.0 * dot(a.rgb - 0.5, b.rgb - 0.5)); break;
    }
    return clamp(result, 0.0, 1.0);
}

vec4 run_stages(vec4 texels[4])
{
    vec4 current = in_diffuse;
    for (int stage = 0; stage < 4 && color_stage[stage].x != OP_DISABLE; ++stage)
    {
        vec3 color = combine(color_stage[stage], current, texels[stage]).rgb;
        float alpha = combine(alpha_stage[stage], current, texels[stage]).a;
        current = vec4(color, alpha);
    }
    return vec4(min(current.rgb + in_specular_fog.rgb, 1.0), current.a);
}

vec4 river_water(vec4 texels[4])
{
    vec3 sparkles = texels[1].rgb * texels[2].rgb;
    vec3 color = in_diffuse.rgb * texels[0].rgb + (sparkles + texels[3].rgb) * in_diffuse.a;
    return vec4(color, texels[0].a * texels[3].a);
}

vec4 lake_water(vec4 texels[4])
{
    vec3 sparkles = texels[1].rgb * texels[2].rgb;
    return vec4((in_diffuse.rgb * texels[0].rgb + sparkles) * texels[3].rgb, in_diffuse.a * texels[0].a);
}

bool passes_alpha_test(float alpha)
{
    int value = int(alpha * 255.0 + 0.5);
    switch (alpha_test.x)
    {
    case COMPARE_NEVER: return false;
    case COMPARE_LESS: return value < alpha_test.y;
    case COMPARE_EQUAL: return value == alpha_test.y;
    case COMPARE_LESS_EQUAL: return value <= alpha_test.y;
    case COMPARE_GREATER: return value > alpha_test.y;
    case COMPARE_NOT_EQUAL: return value != alpha_test.y;
    case COMPARE_GREATER_EQUAL: return value >= alpha_test.y;
    default: return true;
    }
}

void main()
{
    // All textures are read before the first branch, because the mip level depends on the neighbor pixels.
    vec4 texels[4];
    texels[0] = texture(texture0, in_texcoord[0].xy / in_texcoord[0].w);
    texels[1] = texture(texture1, in_texcoord[1].xy / in_texcoord[1].w);
    texels[2] = texture(texture2, in_texcoord[2].xy / in_texcoord[2].w);
    texels[3] = texture(texture3, in_texcoord[3].xy / in_texcoord[3].w);

    vec4 color;
    switch (alpha_test.z)
    {
    case PROGRAM_RIVER_WATER: color = min(river_water(texels), 1.0); break;
    case PROGRAM_LAKE_WATER: color = min(lake_water(texels), 1.0); break;
    default: color = run_stages(texels); break;
    }

    if (!passes_alpha_test(color.a))
    {
        discard;
    }
    out_color = vec4(mix(fog_color.rgb, color.rgb, in_specular_fog.a), color.a);
}
