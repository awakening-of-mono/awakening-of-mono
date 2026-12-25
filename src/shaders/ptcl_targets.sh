// The two colour targets of fs_ptclhalf, fs_ptcldepth, fs_ptclmix and fs_ptclblock, written as gl_FragData[0] and
// [1]. shaderc converts gl_FragData for HLSL, SPIR-V and ESSL, but passes desktop GLSL 440 through as it is, and the
// core profile has no gl_FragData after version 420 (NVIDIA refuses the shader): there it is an output array.
#if BGFX_SHADER_LANGUAGE_GLSL && !BGFX_SHADER_LANGUAGE_ESSL
layout(location = 0) out vec4 bgfx_FragData[2];
#define gl_FragData bgfx_FragData
#endif
