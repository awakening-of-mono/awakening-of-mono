vec4 v_color0    : COLOR0    = vec4(1.0, 0.0, 0.0, 1.0);
vec2 v_texcoord0 : TEXCOORD0 = vec2(0.0, 0.0);
vec3 v_normal    : NORMAL    = vec3(0.0, 1.0, 0.0);
noperspective float v_fog : TEXCOORD1 = 1.0;
float v_lodw     : TEXCOORD2 = 1.0;
noperspective float v_gsz : TEXCOORD3 = 0.0;
vec2 v_eye       : TEXCOORD4 = vec2(0.0, 0.0);

vec3 a_position  : POSITION;
vec4 a_color0    : COLOR0;
vec3 a_normal    : NORMAL;
vec2 a_texcoord0 : TEXCOORD0;
vec4 a_texcoord1 : TEXCOORD1;
