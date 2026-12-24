#version 450

// The part of the Direct3D 8 vertex pipeline that the game uses. See FixedFunctionState.h for the values.

layout(set = 1, binding = 0) uniform VertexState
{
    // Holds the matrix by rows, so that a vector is multiplied from the left.
    mat4 world_view_projection;
    mat4 texture_transform[4];
    // x: number of coordinates to transform, or 0. y: set of the vertex to read. z: not 0 to divide by the last one.
    ivec4 texture_coordinate[4];
    // xy: size of a pixel in clip space. z: not 0 when the position is in pixels.
    vec4 screen;
};

layout(location = 0) in vec4 in_position;
layout(location = 1) in vec4 in_diffuse;
layout(location = 2) in vec2 in_texcoord[2];

layout(location = 0) out vec4 out_diffuse;
layout(location = 1) out vec4 out_texcoord[4];

void main()
{
    if (screen.z != 0.0)
    {
        // w holds the reciprocal of the depth in view space.
        float w = in_position.w != 0.0 ? 1.0 / in_position.w : 1.0;
        gl_Position = vec4(in_position.x * screen.x - 1.0, 1.0 - in_position.y * screen.y, in_position.z, 1.0) * w;
    }
    else
    {
        gl_Position = vec4(in_position.xyz, 1.0) * world_view_projection;
    }

    // The center of a pixel is at whole numbers in Direct3D 8, and halfway between them in newer interfaces.
    gl_Position.xy += vec2(0.5, -0.5) * screen.xy * gl_Position.w;

    // Colors are stored as blue, green, red, alpha.
    out_diffuse = in_diffuse.bgra;

    for (int stage = 0; stage < 4; ++stage)
    {
        vec2 source = in_texcoord[texture_coordinate[stage].y];
        int count = texture_coordinate[stage].x;
        vec4 texcoord = vec4(source, 1.0, 1.0);
        if (count != 0)
        {
            // Direct3D 8 adds a 1 behind the coordinates of the vertex, so the third row holds the offset.
            texcoord = vec4(source, 1.0, 0.0) * texture_transform[stage];
        }
        // The pixel shader divides by the last one.
        texcoord.w = texture_coordinate[stage].z != 0 ? texcoord[count - 1] : 1.0;
        out_texcoord[stage] = texcoord;
    }
}
