$input v_texcoord0

#include <bgfx_shader.sh>

// Eye glow test variants: a soft round falloff, added to the frame.
uniform vec4 u_eyeHaloColor;  // rgb = colour times strength

void main()
{
    float r2 = dot(v_texcoord0, v_texcoord0);
    float f = max(exp(-4.0 * r2) - exp(-4.0), 0.0) / (1.0 - exp(-4.0));
    gl_FragColor = vec4(u_eyeHaloColor.rgb * f, 1.0);
}
