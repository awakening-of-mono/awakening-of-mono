$input v_texcoord0, v_offset0

#include <bgfx_shader.sh>

#define SMAA_INCLUDE_VS 0
#include "smaa_bgfx.sh"

SAMPLER2D(s_smaaColor, 0);
SAMPLER2D(s_smaaBlend, 1);

void main()
{
    gl_FragColor = SMAANeighborhoodBlendingPS(v_texcoord0, v_offset0, s_smaaColor, s_smaaBlend);
}
