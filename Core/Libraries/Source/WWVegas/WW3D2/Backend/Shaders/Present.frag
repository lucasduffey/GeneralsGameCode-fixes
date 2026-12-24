// Shows the picture through a gamma ramp, which Direct3D 8 leaves to the graphics card.

#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;

layout(set = 3, binding = 0, std140) uniform PresentState
{
    vec4 ramp[64]; // 256 values from 0 to 1, for the color values 0 to 255.
};

layout(location = 0) in vec2 in_texcoord;
layout(location = 0) out vec4 out_color;

float get_ramp(int i)
{
    return ramp[i / 4][i % 4];
}

// A scaled picture also has colors between two values of the ramp.
float apply_ramp(float color)
{
    float position = clamp(color, 0.0, 1.0) * 255.0;
    int i = min(int(position), 254);
    return mix(get_ramp(i), get_ramp(i + 1), position - float(i));
}

void main()
{
    vec3 color = texture(picture, in_texcoord).rgb;
    out_color = vec4(apply_ramp(color.r), apply_ramp(color.g), apply_ramp(color.b), 1.0);
}
