$input v_texcoord0, v_pixcoord, v_offset0, v_offset1, v_offset2

#include <bgfx_shader.sh>

#define SMAA_INCLUDE_VS 0
#include "smaa_bgfx.sh"

SAMPLER2D(s_smaaEdges, 0);
SAMPLER2D(s_smaaArea, 1);
SAMPLER2D(s_smaaSearch, 2);

void main()
{
    vec4 offset[3];
    offset[0] = v_offset0;
    offset[1] = v_offset1;
    offset[2] = v_offset2;
    gl_FragColor = SMAABlendingWeightCalculationPS(v_texcoord0, v_pixcoord, offset, s_smaaEdges, s_smaaArea,
                                                   s_smaaSearch, vec4_splat(0.0));
}
