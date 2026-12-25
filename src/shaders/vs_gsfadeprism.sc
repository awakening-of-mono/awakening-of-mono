$input a_position, a_texcoord0, i_data0, i_data1, i_data2, i_data3
$output v_row0, v_row1, v_row2, v_base

#include <bgfx_shader.sh>

// PC enhancement (GsPath1Backend::ShadowFade, shadow_distance_fade): one corner of a caster's shadow prism, an
// instance per prism. The prism is in homogeneous GS coordinates (x, y, w) with x and y less XYOFFSET * w, where it
// is still a prism: near corners A, B, C and the extrusion D. fs_gsfadeprism finds a receiver's place in it.
uniform vec4 u_fadeMap;    // NDC x = (x * x + w * y) / w, NDC y = (y * z + w * w) / w
uniform vec4 u_fadeDepth;  // the host projection's p10, p11, p14, p15
uniform vec4 u_fadeW;      // homogeneous w = view depth * x + y; NDC z = depth texel * z + w

void main()
{
    // a_position: the corner's one-hot weights of A, B, C; a_texcoord0.x: 1 for a far corner.
    vec3 A = i_data0.xyz;
    vec3 B = i_data1.xyz;
    vec3 C = i_data2.xyz;
    vec3 D = i_data3.xyz;
    vec3 p = A * a_position.x + B * a_position.y + C * a_position.z + D * a_texcoord0.x;
    // Host depth as the scene's: view depth d = (w - y) / x of u_fadeW, NDC from the host projection, kept in front
    // of the far plane and behind the lowest NDC depth (u_fadeW.w).
    float d = (p.z - u_fadeW.y) / u_fadeW.x;
    float hw = u_fadeDepth.y * d + u_fadeDepth.w;
    float ndc = (d > 0.0 && hw > 0.0) ? (u_fadeDepth.x * d + u_fadeDepth.z) / hw : 1.0;
    ndc = clamp(ndc, u_fadeW.w, 1.0);
    gl_Position = vec4(p.x * u_fadeMap.x + p.z * u_fadeMap.y, p.y * u_fadeMap.z + p.z * u_fadeMap.w, ndc * p.z, p.z);
    // The rows of [B - A, C - A, D]^-1: a receiver R lies in the prism when (a, b, t) = M^-1 (R - A) has a, b >= 0,
    // a + b <= 1 and 0 <= t <= 1. i_data0.w: the chain's fade length over its extrusion, which row 2 divides;
    // i_data1.w: the extrusion's camera-space length times the projection's x scale (shadow_soft).
    vec3 e1 = B - A;
    vec3 e2 = C - A;
    vec3 n = cross(e1, e2);
    float inv = 1.0 / dot(D, n);
    v_row0 = vec4(cross(e2, D) * inv, A.x);
    v_row1 = vec4(cross(D, e1) * inv, A.y);
    v_row2 = vec4(n * (inv / i_data0.w), A.z);
    v_base = vec4(1.0 / i_data0.w, i_data0.w * i_data1.w, 0.0, 0.0);
}
