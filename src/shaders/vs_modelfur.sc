$input a_position, a_normal, a_texcoord0, a_color0, a_color1, a_texcoord1, a_texcoord2, a_texcoord3
$output v_texcoord0, v_color0, v_fog, v_lodw, v_gsz, v_eye, v_fur, v_furpos, v_furway, v_furrest

// fur_layers: vs_modellit for a sheet between two of a model's fur shells (fur_layers_backend.h). a_position is
// one shell's vertex, a_texcoord1.yzw the way from it to its partner shell's, a_color1 the partner's colour,
// a_texcoord2 the comb there, a_texcoord3 the shell's vertex in the rest pose.
#include <bgfx_shader.sh>

uniform vec4 u_fogParams;
uniform vec4 u_vifRow;
uniform vec4 u_gsZ[2];
uniform vec4 u_vuLight[9];
// x: the sheet's place, 0 the partner, 1 the shell itself, above 1 past it.
uniform vec4 u_fur[4];

void main()
{
    vec3 pos = a_position + a_texcoord1.yzw * (1.0 - u_fur[0].x);
    vec4 col = mix(a_color1, a_color0, clamp(u_fur[0].x, 0.0, 1.0));
    gl_Position = mul(u_modelViewProj, vec4(pos, 1.0));
    vec3 vp = mul(u_modelView, vec4(pos, 1.0)).xyz;
    float gsd = vp.z;
    v_gsz = floor((u_gsZ[0].x * gsd + u_gsZ[0].z) / (u_gsZ[0].y * gsd + u_gsZ[0].w));
#if BGFX_SHADER_LANGUAGE_ESSL
    v_gsz *= gl_Position.w;
#endif
    v_texcoord0 = a_texcoord0 + u_vifRow.xy;
    v_lodw = gl_Position.w;

    vec4 c = col;
    if (u_vuLight[8].x > 0.5 && a_texcoord1.x > 0.5) {
        vec3 l = max(u_vuLight[0].xyz * a_normal.x + u_vuLight[1].xyz * a_normal.y +
                     u_vuLight[2].xyz * a_normal.z + u_vuLight[3].xyz, vec3(0.0, 0.0, 0.0));
        vec3 f = u_vuLight[4].xyz * l.x + u_vuLight[5].xyz * l.y + u_vuLight[6].xyz * l.z +
                 u_vuLight[7].xyz;
        c.rgb = min(col.rgb * f, vec3(1.0, 1.0, 1.0));
    }
    c.a = col.a * u_vuLight[8].y;
    v_color0 = c;

    float F = u_fogParams.w;
    if (F < 0.0) F = floor(clamp(u_fogParams.y + u_fogParams.x / gl_Position.w, 0.0, 255.0));
    v_fog = (u_fogParams.z > 0.5) ? F / 255.0 : 1.0;
#if BGFX_SHADER_LANGUAGE_ESSL
    v_fog *= gl_Position.w;
#endif
    v_eye = vec2(gl_Position.w <= 0.0 ? 1.0 : 0.0, gsd);
    vec3 n = mul(u_modelView, vec4(a_normal, 0.0)).xyz;
    v_furpos = vp;
    v_furrest = a_texcoord3;
    v_furway = mul(u_modelView, vec4(a_texcoord1.yzw, 0.0)).xyz;
    v_fur = vec4(a_texcoord2, 0.0, 0.0, dot(n, -vp) / max(length(n) * length(vp), 1.0e-6));
}
