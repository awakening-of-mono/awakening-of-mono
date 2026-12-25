$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_gsz, v_eye

#include <bgfx_shader.sh>

// VU1 microcode 1, routine 0x0620: STQ = ((x - 1792) / 512, (y - 1824) / 448, 1), the fragment's
// own position on the 512x448 display, so the texture (the reflection target) is sampled in
// screen space. TEX0 TCC = 0 (alpha from the vertex), TFX modulate, fog as the model pass.
SAMPLER2D(s_texColor, 0);
uniform vec4 u_fogParams;
uniform vec4 u_fogColor;
uniform vec4 u_gsScreen;  // z, w: u = z * x / W + w, the display's 4:3 frame onto the target's u
uniform vec4 u_gsZ[2];

void main()
{
    vec2 uv = (gl_FragCoord.xy - u_viewRect.xy) / u_viewRect.zw;
    uv.x = u_gsScreen.z * uv.x + u_gsScreen.w;
    vec4 t = texture2D(s_texColor, uv);
    vec3 rgb = t.rgb * v_color0.rgb * 2.0;
    // GS fog: C = (F*C + (255-F)*FOGCOL) / 255. A vertex behind the eye takes F from this fragment's
    // w, as fs_modeltex does.
#if BGFX_SHADER_LANGUAGE_ESSL
    float fogF = v_fog * gl_FragCoord.w;
#else
    float fogF = v_fog;
#endif
#if BGFX_SHADER_LANGUAGE_ESSL
    if (u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#else
    if (v_eye.x > 0.0 && u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#endif
    gl_FragColor = vec4(mix(u_fogColor.xyz, rgb, fogF), v_color0.a);

    // The GS Z of fs_modeltex: the water plane ties with the leaves floating on it as on the GS.
#if BGFX_SHADER_LANGUAGE_ESSL
    float z = floor(v_gsz * gl_FragCoord.w);
#else
    float z = floor(v_gsz);
#endif
    if (v_eye.x > 0.0)
        z = floor((u_gsZ[0].x * v_eye.y + u_gsZ[0].z) / (u_gsZ[0].y * v_eye.y + u_gsZ[0].w));
    gl_FragDepth = u_gsZ[1].w > 0.5 ? clamp((u_gsZ[1].x * z + u_gsZ[1].y) / (u_gsZ[1].z * z + 1.0), 0.0, 1.0)
                                    : gl_FragCoord.z;
}
