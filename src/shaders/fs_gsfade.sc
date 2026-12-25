$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// PC enhancement (GsPath1Backend::ShadowFade, shadow_distance_fade): the faded strength of the
// casters' shadow volumes (alpha) as the frame-buffer alpha shadowDraw's count read writes.
SAMPLER2D(s_texColor, 0);
uniform vec4 u_fadeMode;  // x: frame-buffer alpha per unit of the strength

void main()
{
    gl_FragColor = vec4(0.0, 0.0, 0.0, clamp(texture2D(s_texColor, v_texcoord0).a * u_fadeMode.x, 0.0, 1.0));
}
