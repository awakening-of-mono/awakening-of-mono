$input v_texcoord0

#include <bgfx_shader.sh>

SAMPLER2D(s_blitTex, 0);
uniform vec4 u_blitColor;  // rgb = modulate (GS 128=1.0 pre-normalized), a = src alpha

void main()
{
    vec4 t = texture2D(s_blitTex, v_texcoord0);
    gl_FragColor = vec4(t.rgb * u_blitColor.rgb, u_blitColor.a);
}
