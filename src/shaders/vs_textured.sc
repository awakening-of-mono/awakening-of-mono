$input a_position, a_normal, a_texcoord0, a_color0
$output v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)

void main()
{
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    v_texcoord0 = a_texcoord0;
    v_lodw = gl_Position.w;
    v_normal = mul(u_model[0], vec4(a_normal, 0.0)).xyz;
    v_color0 = a_color0;

    // GS fog coefficient F (255 = no fog). VU1 microcodes 0 and 6 write
    // ftoi4(clamp(factor1 + factor0 / w, 0, 255)) into XYZF, w the screen-space w.
    float F = u_fogParams.w;
    if (F < 0.0) F = floor(clamp(u_fogParams.y + u_fogParams.x / gl_Position.w, 0.0, 255.0));
    v_fog = (u_fogParams.z > 0.5) ? F / 255.0 : 1.0;
#if BGFX_SHADER_LANGUAGE_ESSL
    v_fog *= gl_Position.w;  // as v_gsz: the GS interpolates F linearly on the screen
#endif
    // x > 0: the vertex is behind the eye, so F above is not the value VU1 gives the vertex its
    // clipper makes; the fragment rebuilds it from the view depth (fs_textured).
    v_eye = vec2(gl_Position.w <= 0.0 ? 1.0 : 0.0, 0.0);
}
