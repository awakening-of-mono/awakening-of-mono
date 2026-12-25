$input a_position, a_texcoord0
$output v_texcoord0, v_offset0, v_offset1, v_offset2

#include <bgfx_shader.sh>

#define SMAA_INCLUDE_PS 0
#include "smaa_bgfx.sh"

void main()
{
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    v_texcoord0 = a_texcoord0;
    vec4 offset[3];
    SMAAEdgeDetectionVS(a_texcoord0, offset);
    v_offset0 = offset[0];
    v_offset1 = offset[1];
    v_offset2 = offset[2];
}
