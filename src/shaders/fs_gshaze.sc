$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// PC enhancement (smooth depth haze): a zFog alpha slice written as a ramp. The pixel's view depth
// d, from s_hazeDepth (the target's depth before the slice), takes the frame buffer alpha
// mix(lo, hi, (d - dLo) / (dHi - dLo)) in GS units, stored as A / 128 like fs_gstex.
SAMPLER2D(s_hazeDepth, 0);
uniform vec4 u_hazeRamp;  // x dLo, y dHi (view depth), z alpha at dLo, w alpha at dHi (GS units)
uniform vec4 u_hazeProj;  // the host projection's p10, p11, p14, p15
uniform vec4 u_hazeNdc;   // NDC z = x * depth texel + y

void main()
{
    float ndc = texture2D(s_hazeDepth, gl_FragCoord.xy * u_viewTexel.xy).x * u_hazeNdc.x + u_hazeNdc.y;
    float d = (u_hazeProj.z - ndc * u_hazeProj.w) / (ndc * u_hazeProj.y - u_hazeProj.x);
    float t = clamp((d - u_hazeRamp.x) / max(u_hazeRamp.y - u_hazeRamp.x, 1.0e-6), 0.0, 1.0);
    float a = floor(mix(u_hazeRamp.z, u_hazeRamp.w, t) + 0.5);
    gl_FragColor = vec4(0.0, 0.0, 0.0, min(a / 128.0, 1.0));
}
