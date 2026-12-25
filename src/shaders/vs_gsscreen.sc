$input a_position, a_normal, a_texcoord0, a_color0
$output v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_gsz, v_eye

#include <bgfx_shader.sh>

// Routine 0x0648 of RETAIL VU1 program 1 (layer 15, x = 1) and program 2 (layer 9, x = 0) for a
// 0x2200 surface. Program 1: A = ftoi0(A_vertex * mem[1011].w / 128 * (0.2 + 0.8 * (1 - |d|))),
// d = dot(normalize(M p), M (0,1,0)), M the object's view matrix; RGB the vertex's. Program 2:
// RGB 0x80, A = A_vertex. A leaves as the low byte of the GS alpha (0x80 = 1.0).
uniform vec4 u_gsScreen;  // x = 1 for program 1, y = mem[1011].w / 128, zw: fs_gsscreen's u map
uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)
uniform vec4 u_gsZ[2];    // as vs_modeltex: the pass Z-tests the same integer GS Z as the surfaces under it

void main()
{
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    float gsd = mul(u_modelView, vec4(a_position, 1.0)).z;
    v_gsz = floor((u_gsZ[0].x * gsd + u_gsZ[0].z) / (u_gsZ[0].y * gsd + u_gsZ[0].w));
#if BGFX_SHADER_LANGUAGE_ESSL
    // ESSL 3.0 has no noperspective: z*w interpolates with perspective, and the fragment multiplies by 1/w.
    v_gsz *= gl_Position.w;
#endif
    float av = floor(a_color0.a * 255.0 + 0.5);
    if (u_gsScreen.x > 0.5) {
        vec3 p = mul(u_modelView, vec4(a_position, 1.0)).xyz;
        vec3 up = mul(u_modelView, vec4(0.0, 1.0, 0.0, 0.0)).xyz;
        float d = abs(dot(normalize(p), up));
        float as = mod(floor(u_gsScreen.y * (0.2 + 0.8 * (1.0 - d)) * av), 256.0);
        v_color0 = vec4(a_color0.rgb, as / 128.0);
    } else {
        v_color0 = vec4(0.5, 0.5, 0.5, av / 128.0);
    }
    v_texcoord0 = a_texcoord0;
    v_normal = a_normal;

    // Both programs write F = ftoi4(clamp(976.w + 976.x / w, 0, 255)) into XYZF (program 2
    // 0x0750..0x0798: mula.w ACC,vf17,vf00; maddq.w vf26,vf30,Q; minii 255; maxx 0), as the model pass.
    float F = u_fogParams.w;
    if (F < 0.0) F = floor(clamp(u_fogParams.y + u_fogParams.x / gl_Position.w, 0.0, 255.0));
    v_fog = (u_fogParams.z > 0.5) ? F / 255.0 : 1.0;
#if BGFX_SHADER_LANGUAGE_ESSL
    v_fog *= gl_Position.w;  // as v_gsz: the GS interpolates F linearly on the screen
#endif
    v_lodw = gl_Position.w;
    v_eye = vec2(gl_Position.w <= 0.0 ? 1.0 : 0.0, gsd);
}
