$input v_texcoord0, v_offset0, v_offset1, v_offset2

#include <bgfx_shader.sh>

#define SMAA_INCLUDE_VS 0
#include "smaa_bgfx.sh"

SAMPLER2D(s_smaaColor, 0);

void main()
{
    vec4 offset[3];
    offset[0] = v_offset0;
    offset[1] = v_offset1;
    offset[2] = v_offset2;
    gl_FragColor = vec4(SMAALumaEdgeDetectionPS(v_texcoord0, offset, s_smaaColor), 0.0, 0.0);
}
