$input a_position, a_normal, a_texcoord0, a_color0, a_texcoord1
$output v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_gsz, v_eye

#include <bgfx_shader.sh>

uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)
// The VIF row texTransResolve's STROW loads (xy): VU1 reads ST unpacked under STMOD 1 as ST + row.
uniform vec4 u_vifRow;
// GS Z of the draw's camera (GsVramBackend::gsZTerms): [0] = M10, M11, M14, M15; [1] for fs_modeltex.
uniform vec4 u_gsZ[2];
// The draw's VU1 light state: [0..3] = vf13..vf16 (the normal-light matrix times the node matrix),
// [4..7] = vf09..vf12 (light colours, ambient); [8].x > 0.5 when the microcode has a lit loop;
// [8].y = vf30.w, 1 - fade under microcode 2 and 1 otherwise.
uniform vec4 u_vuLight[9];
// haze_terrain's sea crossfade (GsMeshBackend::submitSurfaceDraw): [0] = the stream square's centre (grid
// cells), half-size, band (0: off, every other draw); [1] = the colour at the square's edge, 1 / cell, origin x, z.
uniform vec4 u_seaFade[2];

void main()
{
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    // XYZ2 carries an integer Z: ftoi of (M10 d + M14) / (M11 d + M15), d the view depth.
    float gsd = mul(u_modelView, vec4(a_position, 1.0)).z;
    v_gsz = floor((u_gsZ[0].x * gsd + u_gsZ[0].z) / (u_gsZ[0].y * gsd + u_gsZ[0].w));
#if BGFX_SHADER_LANGUAGE_ESSL
    // ESSL 3.0 has no noperspective: z*w interpolates with perspective, and the fragment multiplies by 1/w.
    v_gsz *= gl_Position.w;
#endif
    v_texcoord0 = a_texcoord0 + u_vifRow.xy;
    v_lodw = gl_Position.w;
    v_normal = mul(u_model[0], vec4(a_normal, 0.0)).xyz;

    // a_texcoord1.x: the strip is a 4-quadword (lit) layout. Microcode 0 loop 0x1778.
    vec4 c = a_color0;
    if (u_vuLight[8].x > 0.5 && a_texcoord1.x > 0.5) {
        vec3 l = max(u_vuLight[0].xyz * a_normal.x + u_vuLight[1].xyz * a_normal.y +
                     u_vuLight[2].xyz * a_normal.z + u_vuLight[3].xyz, vec3(0.0, 0.0, 0.0));
        vec3 f = u_vuLight[4].xyz * l.x + u_vuLight[5].xyz * l.y + u_vuLight[6].xyz * l.z +
                 u_vuLight[7].xyz;
        vec3 t = min(floor(a_color0.rgb * 255.0 + 0.5) * f, vec3(255.0, 255.0, 255.0));
        t = sign(t) * floor(abs(t));                  // ftoi0 truncates towards zero
        t = t - 256.0 * floor(t / 256.0);             // RGBAQ PACKED keeps the low 8 bits
        c.rgb = t / 255.0;
    }
    // Microcode 2: a = ftoi0(a * vf30.w) in both loops (0x0EE8 / 0x0F68, and 0x1418 after min 255).
    c.a = floor(floor(a_color0.a * 255.0 + 0.5) * u_vuLight[8].y) / 255.0;
    if (u_seaFade[0].w > 0.0) {
        vec3 wp = mul(u_model[0], vec4(a_position, 1.0)).xyz;
        vec2 g = (-wp.xz - u_seaFade[1].zw) * u_seaFade[1].y;
        float d = max(abs(g.x - u_seaFade[0].x), abs(g.y - u_seaFade[0].y));
        float f = clamp((u_seaFade[0].z - d) / u_seaFade[0].w, 0.0, 1.0);
        c.rgb *= mix(u_seaFade[1].x, 1.0, f);
        c.a *= f;
    }
    v_color0 = c;

    // GS fog coefficient F (255 = no fog). VU1 microcodes 0 and 6 write
    // ftoi4(clamp(factor1 + factor0 / w, 0, 255)) into XYZF, w the screen-space w.
    float F = u_fogParams.w;
    if (F < 0.0) F = floor(clamp(u_fogParams.y + u_fogParams.x / gl_Position.w, 0.0, 255.0));
    v_fog = (u_fogParams.z > 0.5) ? F / 255.0 : 1.0;
#if BGFX_SHADER_LANGUAGE_ESSL
    v_fog *= gl_Position.w;  // as v_gsz: the GS interpolates F linearly on the screen
#endif
    // x > 0: the vertex is behind the eye, so F and the GS Z above are not the values VU1 gives the
    // vertex its clipper makes; the fragment rebuilds them from the view depth (fs_modeltex).
    v_eye = vec2(gl_Position.w <= 0.0 ? 1.0 : 0.0, gsd);
}
