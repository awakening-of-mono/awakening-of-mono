// SMAA 1x, preset High, from third_party/smaa/SMAA.hlsl (iryoku/smaa 71c806a) on bgfx's shader
// macros. Every sampler is linear and clamped, as SMAA requires; the passes read single-level
// textures, so every fetch takes LOD 0.
uniform vec4 u_smaaMetrics;  // 1 / w, 1 / h, w, h of the display

#define SMAA_RT_METRICS u_smaaMetrics
#define SMAA_PRESET_HIGH 1
#define SMAA_CUSTOM_SL 1
#if BGFX_SHADER_LANGUAGE_ESSL
// ESSL's default sampler precision is lowp, and a texture() through a lowp parameter is lowp: on Adreno (fp16) the
// blend pass's 1e-5 weight test read 0, and every pixel without a weight came out 0 / 0, black.
#define SMAATexture2D(tex) highp sampler2D tex
#else
#define SMAATexture2D(tex) sampler2D tex
#endif
#define SMAATexturePass2D(tex) tex
#define SMAASampleLevelZero(tex, coord) texture2DLod(tex, coord, 0.0)
#define SMAASampleLevelZeroPoint(tex, coord) texture2DLod(tex, coord, 0.0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) texture2DLodOffset(tex, coord, 0.0, offset)
#define SMAASample(tex, coord) texture2DLod(tex, coord, 0.0)
#define SMAASamplePoint(tex, coord) texture2DLod(tex, coord, 0.0)
#define SMAASampleOffset(tex, coord, offset) texture2DLodOffset(tex, coord, 0.0, offset)

#if BGFX_SHADER_LANGUAGE_GLSL
#define SMAA_FLATTEN
#define SMAA_BRANCH
#define lerp(a, b, t) mix(a, b, t)
#define mad(a, b, c) (a * b + c)
#define float2 vec2
#define float3 vec3
#define float4 vec4
#define int2 ivec2
#define int3 ivec3
#define int4 ivec4
#define bool2 bvec2
#define bool3 bvec3
#define bool4 bvec4
#else
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]
#endif

#include "SMAA.hlsl"
