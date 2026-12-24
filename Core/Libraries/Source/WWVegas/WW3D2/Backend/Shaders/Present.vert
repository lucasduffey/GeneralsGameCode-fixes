// Covers the whole screen with one triangle.

#version 450

layout(location = 0) out vec2 out_texcoord;

void main()
{
    // The corners are (0, 0), (2, 0) and (0, 2), where (0, 0) is the upper left corner of the picture.
    out_texcoord = vec2(gl_VertexIndex == 1 ? 2.0 : 0.0, gl_VertexIndex == 2 ? 2.0 : 0.0);
    gl_Position = vec4(out_texcoord.x * 2.0 - 1.0, 1.0 - out_texcoord.y * 2.0, 0.0, 1.0);
}
