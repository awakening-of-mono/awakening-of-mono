$input a_position, a_normal, a_texcoord0, a_color0
$output v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)

// Host GS path 1 and view-0 sprites, textured: the vertex is already in the target's clip space
// (see vs_gsclip.sc). Fog as vs_textured with clip w = 1.
void main()
{
    gl_Position = vec4(a_position, 1.0);
    v_texcoord0 = a_texcoord0;
    v_normal = a_normal;
    v_color0 = a_color0;
    v_lodw = 1.0;
    float F = u_fogParams.w;
    if (F < 0.0) F = floor(clamp(u_fogParams.y + u_fogParams.x, 0.0, 255.0));
    v_fog = (u_fogParams.z > 0.5) ? F / 255.0 : 1.0;
    // bgfx links a program only when the vertex outputs equal the fragment inputs, so fs_gstex and
    // fs_gsdepth list v_eye too.
    v_eye = vec2(0.0, 0.0);
}
