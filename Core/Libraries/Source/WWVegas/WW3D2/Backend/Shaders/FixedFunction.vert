#version 450

// The part of the Direct3D 8 vertex pipeline that the game uses. See FixedFunctionState.h for the values.

const int LIGHT_POINT = 1;
const int LIGHT_SPOT = 2;
const int LIGHT_DIRECTIONAL = 3;

const int TEXCOORD_CAMERA_NORMAL = 1;
const int TEXCOORD_CAMERA_POSITION = 2;
const int TEXCOORD_CAMERA_REFLECTION = 3;

const int SWAY_COUNT = 11;

const int SOURCE_COLOR1 = 1;
const int SOURCE_COLOR2 = 2;

// Positions and directions are in view space, where the camera is at 0.
struct Light
{
    vec4 diffuse;
    vec4 specular;
    vec4 ambient;
    vec3 position;
    float range;
    vec3 direction;
    float falloff;
    vec3 attenuation;
    int type; // 0 when the light is off.
    float cos_inner_angle;
    float cos_outer_angle;
};

struct Material
{
    vec4 diffuse;
    vec4 ambient;
    vec4 specular;
    vec4 emissive;
    float power;
    int ambient_source;
    int diffuse_source;
    int emissive_source;
};

layout(set = 1, binding = 0) uniform VertexState
{
    // Holds the matrices by rows, so that a vector is multiplied from the left.
    mat4 world_view_projection;
    mat4 world_view;
    vec4 normal_transform[3];
    mat4 texture_transform[4];
    // x: number of coordinates to transform, or 0. y: set of the vertex to read. z: not 0 to divide by the last one.
    // w: where the coordinates come from, or 0 for the vertex.
    ivec4 texture_coordinate[4];
    vec2 pixel_size; // In clip space.
    float position_in_pixels;
    int lighting_enable;
    Light lights[4];
    Material material;
    vec4 scene_ambient;
    int specular_enable;
    int normalize_normals;
    int fog_enable;
    float fog_start;
    float fog_end;
    // The vertices then hold in place of a normal: which entry of sway to use, the brightness, and the height of the ground.
    int sway_enable;
    vec4 sway[SWAY_COUNT];
};

layout(location = 0) in vec4 in_position;
layout(location = 1) in vec4 in_diffuse;
layout(location = 2) in vec4 in_specular;
layout(location = 3) in vec3 in_normal;
layout(location = 4) in vec2 in_texcoord[2];

layout(location = 0) out vec4 out_diffuse;
layout(location = 1) out vec4 out_texcoord[4];
// rgb: specular color. a: how much of the pixel the fog leaves visible.
layout(location = 5) out vec4 out_specular_fog;

vec3 normalize_or_zero(vec3 value)
{
    float size = length(value);
    return size > 0.0 ? value / size : vec3(0.0);
}

// Colors are stored as blue, green, red, alpha.
vec4 material_color(int source, vec4 color)
{
    switch (source)
    {
    case SOURCE_COLOR1: return in_diffuse.bgra;
    case SOURCE_COLOR2: return in_specular.bgra;
    default: return color;
    }
}

// The strength of a light at a distance. The direction goes from the vertex to the light.
float light_strength(Light light, float light_distance, vec3 to_light)
{
    if (light_distance > light.range)
    {
        return 0.0;
    }
    float divisor = dot(light.attenuation, vec3(1.0, light_distance, light_distance * light_distance));
    float strength = divisor > 0.0 ? 1.0 / divisor : 1.0;
    if (light.type == LIGHT_SPOT)
    {
        float cos_angle = dot(light.direction, -to_light);
        if (cos_angle <= light.cos_outer_angle)
        {
            strength = 0.0;
        }
        else if (cos_angle <= light.cos_inner_angle)
        {
            strength *= pow((cos_angle - light.cos_outer_angle) / (light.cos_inner_angle - light.cos_outer_angle), light.falloff);
        }
    }
    return strength;
}

vec3 view_space_normal()
{
    vec3 normal = vec3(dot(normal_transform[0].xyz, in_normal), dot(normal_transform[1].xyz, in_normal), dot(normal_transform[2].xyz, in_normal));
    return normalize_normals != 0 ? normalize_or_zero(normal) : normal;
}

// The coordinates of a stage before their transform.
vec4 source_texcoord(int stage, vec3 view_position)
{
    switch (texture_coordinate[stage].w)
    {
    case TEXCOORD_CAMERA_NORMAL: return vec4(view_space_normal(), 1.0);
    case TEXCOORD_CAMERA_POSITION: return vec4(view_position, 1.0);
    case TEXCOORD_CAMERA_REFLECTION: return vec4(reflect(normalize_or_zero(view_position), view_space_normal()), 1.0);
    // Direct3D 8 adds a 1 behind the coordinates of the vertex, so the third row holds the offset.
    default: return vec4(in_texcoord[texture_coordinate[stage].y], 1.0, 0.0);
    }
}

void light_vertex(vec3 position, out vec4 diffuse, out vec3 specular)
{
    vec3 normal = view_space_normal();
    vec3 to_viewer = normalize_or_zero(-position);

    vec3 ambient_light = scene_ambient.rgb;
    vec3 diffuse_light = vec3(0.0);
    vec3 specular_light = vec3(0.0);
    for (int i = 0; i < 4; ++i)
    {
        Light light = lights[i];
        if (light.type == 0)
        {
            continue;
        }

        vec3 to_light = -light.direction;
        float strength = 1.0;
        if (light.type != LIGHT_DIRECTIONAL)
        {
            vec3 offset = light.position - position;
            to_light = normalize_or_zero(offset);
            strength = light_strength(light, length(offset), to_light);
        }

        ambient_light += light.ambient.rgb * strength;
        float facing = dot(normal, to_light);
        if (facing > 0.0)
        {
            diffuse_light += light.diffuse.rgb * (facing * strength);
            float shine = dot(normal, normalize_or_zero(to_light + to_viewer));
            if (specular_enable != 0 && shine > 0.0)
            {
                specular_light += light.specular.rgb * (pow(shine, material.power) * strength);
            }
        }
    }

    vec4 material_diffuse = material_color(material.diffuse_source, material.diffuse);
    vec3 color = material_color(material.emissive_source, material.emissive).rgb
        + material_color(material.ambient_source, material.ambient).rgb * ambient_light
        + material_diffuse.rgb * diffuse_light;
    diffuse = clamp(vec4(color, material_diffuse.a), 0.0, 1.0);
    specular = clamp(material.specular.rgb * specular_light, 0.0, 1.0);
}

float fog_visibility(float view_distance)
{
    if (fog_end == fog_start)
    {
        return view_distance < fog_end ? 1.0 : 0.0;
    }
    return clamp((fog_end - view_distance) / (fog_end - fog_start), 0.0, 1.0);
}

void main()
{
    // Colors are stored as blue, green, red, alpha.
    out_diffuse = in_diffuse.bgra;
    vec3 specular = in_specular.bgr;
    float visibility = 1.0;
    vec3 view_position = vec3(0.0);

    if (position_in_pixels != 0.0)
    {
        // w holds the reciprocal of the depth in view space.
        float w = in_position.w != 0.0 ? 1.0 / in_position.w : 1.0;
        gl_Position = vec4(in_position.x * pixel_size.x - 1.0, 1.0 - in_position.y * pixel_size.y, in_position.z, 1.0) * w;
    }
    else
    {
        vec3 position = in_position.xyz;
        if (sway_enable != 0)
        {
            position += (in_position.z - in_normal.z) * sway[clamp(int(in_normal.x), 0, SWAY_COUNT - 1)].xyz;
        }
        gl_Position = vec4(position, 1.0) * world_view_projection;

        // Every vertex keeps its texture coordinates while it sways.
        view_position = (vec4(in_position.xyz, 1.0) * world_view).xyz;
        if (sway_enable != 0)
        {
            out_diffuse.rgb = clamp(out_diffuse.rgb * in_normal.y, 0.0, 1.0);
            specular = vec3(0.0);
        }
        else if (lighting_enable != 0)
        {
            light_vertex(view_position, out_diffuse, specular);
        }
        if (fog_enable != 0)
        {
            visibility = fog_visibility(length(view_position));
        }
    }
    out_specular_fog = vec4(specular_enable != 0 ? specular : vec3(0.0), visibility);

    // The center of a pixel is at whole numbers in Direct3D 8, and halfway between them in newer interfaces.
    gl_Position.xy += vec2(0.5, -0.5) * pixel_size * gl_Position.w;

    for (int stage = 0; stage < 4; ++stage)
    {
        int count = texture_coordinate[stage].x;
        vec4 texcoord = source_texcoord(stage, view_position);
        if (count != 0)
        {
            texcoord *= texture_transform[stage];
        }
        // The pixel shader divides by the last one.
        texcoord.w = texture_coordinate[stage].z != 0 ? texcoord[count - 1] : 1.0;
        out_texcoord[stage] = texcoord;
    }
}
