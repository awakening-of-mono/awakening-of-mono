$input a_position, a_normal, a_texcoord0, a_color0
$output v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_gsz, v_eye

#include <bgfx_shader.sh>

uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)
// The VIF row texTransResolve's STROW loads (xy): VU1 reads ST unpacked under STMOD 1 as ST + row.
uniform vec4 u_vifRow;
// GS Z of the draw's camera (GsVramBackend::gsZTerms): [0] = M10, M11, M14, M15; [1] for fs_modeltex.
uniform vec4 u_gsZ[2];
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
    vec4 c = a_color0;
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
