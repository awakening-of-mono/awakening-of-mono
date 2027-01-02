cmake_minimum_required(VERSION 3.20)
project(awakening_of_mono CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# GCC/Clang. The ported code type-puns PS2 cells and relies on wrapping
# signed arithmetic, which MSVC never exploits; contraction would break VU0 bit-exactness. PIE keeps the host image
# above 4 GB, clear of the PS2 regions (ps2_memory.cpp tells host function pointers from PS2 addresses that way).
# -fsigned-char: MSVC and x86-64 char is signed, arm64 Linux char is unsigned.
if(NOT MSVC)
    add_compile_options(-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -ffp-contract=off -fsigned-char)
    # arm64 (P10): the SSE in kernel/math/vu0_intrinsics.h goes through sse2neon v1.9.1 (MIT), vendored unmodified.
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        include_directories(${CMAKE_SOURCE_DIR}/third_party/sse2neon)
    endif()
    # Android (cmake/android_arm64.cmake): 16 KB-page devices need 16 KB-aligned ELF segments.
    # The NDK also defines _FORTIFY_SOURCE=2, which Linux and Windows do not: its aborts would be Android-only.
    if(ANDROID)
        add_link_options(-Wl,-z,max-page-size=16384)
        add_compile_options(-U_FORTIFY_SOURCE)
    endif()
    include(CheckPIESupported)
    check_pie_supported()
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    find_package(Threads REQUIRED)
endif()

# The compilers write __FILE__ (and Clang a lambda's name) with a full path: with this on, the checkout, the build folder
# and the dependencies named by FETCHCONTENT_SOURCE_DIR_* are cut from it, so a packaged program names no folder of the
# build machine. Off elsewhere, as the paths help a debugger's user.
option(AOM_TRIM_PATHS "No build machine paths in the programs (the packaging scripts turn it on)" OFF)
if(AOM_TRIM_PATHS)
    # Clang takes the last map that fits, so the build folder, often inside the checkout, comes after it.
    foreach(_aom_dir "${CMAKE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}" "${FETCHCONTENT_SOURCE_DIR_SDL2}"
            "${FETCHCONTENT_SOURCE_DIR_BGFX}" "${FETCHCONTENT_SOURCE_DIR_IMGUI}")
        if(_aom_dir)
            file(TO_CMAKE_PATH "${_aom_dir}" _aom_dir)
            if(MSVC)
                add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/d1trimfile:${_aom_dir}/>")
            else()
                add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${_aom_dir}/=>")
            endif()
        endif()
    endforeach()
endif()

# Link-time optimization of every target, the fetched libraries included, in the optimized configurations:
# MSVC /GL + /LTCG, Clang ThinLTO through lld. The FP model holds across
# it: MSVC keeps /fp:precise per function, and lld's code generator gets -fp-contract=off as the compiler did.
# On by default except on Android, where no device measured it. tools/build_fast.bat turns it off: a change outside
# main.cpp's unit then relinks in 12 s, not 4 minutes of whole-program code generation.
if(ANDROID)
    set(_aom_lto_default OFF)
else()
    set(_aom_lto_default ON)
endif()
option(AOM_LTO "Link-time optimization in Release, RelWithDebInfo and MinSizeRel" ${_aom_lto_default})
if(AOM_LTO)
    set(_aom_lto_cfg "$<CONFIG:Release,RelWithDebInfo,MinSizeRel>")
    if(MSVC)
        add_compile_options("$<${_aom_lto_cfg}:/GL>")
        add_link_options("$<${_aom_lto_cfg}:/LTCG>")
        foreach(_aom_cfg RELEASE RELWITHDEBINFO MINSIZEREL)
            string(APPEND CMAKE_STATIC_LINKER_FLAGS_${_aom_cfg} " /LTCG")
        endforeach()
    else()
        add_compile_options("$<$<AND:${_aom_lto_cfg},$<COMPILE_LANGUAGE:C,CXX>>:-flto=thin>")
        add_link_options("$<${_aom_lto_cfg}:-flto=thin>" "$<${_aom_lto_cfg}:-fuse-ld=lld>"
                         "$<${_aom_lto_cfg}:-Wl,-mllvm,-fp-contract=off>"
                         "$<${_aom_lto_cfg}:-Wl,--thinlto-cache-dir=${CMAKE_BINARY_DIR}/thinlto_cache>")
    endif()
endif()

# Profile-guided optimization, off by default: GEN builds the instrumented
# program, whose runs write the profile; USE builds it optimized by that profile. MSVC needs AOM_LTO and takes the
# merged .pgd (AOM_PGO_PGD, tools/build_pgo.sh). Clang instruments every target, the fetched libraries included, and
# takes the llvm-profdata merge (AOM_PGO_PROFDATA; tools/build_pgo_linux.sh, tools/android/apk/build.sh AOM_APK_PGO).
set(AOM_PGO OFF CACHE STRING "OFF, GEN (instrumented build) or USE (optimized by AOM_PGO_PGD / AOM_PGO_PROFDATA)")
set_property(CACHE AOM_PGO PROPERTY STRINGS OFF GEN USE)
set(AOM_PGO_PGD "" CACHE FILEPATH "MSVC AOM_PGO=USE: the merged profile (.pgd)")
set(AOM_PGO_PROFDATA "" CACHE FILEPATH "Clang AOM_PGO=USE: the merged profile (.profdata)")
if(NOT AOM_PGO MATCHES "^(OFF|GEN|USE)$")
    message(FATAL_ERROR "AOM_PGO=${AOM_PGO}: OFF, GEN or USE")
endif()
# GEN and USE must be built with the same flags: the profile is matched to each function's control-flow hash, and
# any option that changes the code before instrumentation (as -mllvm=-disable-preinline did) makes a new profile.
if(NOT MSVC AND NOT AOM_PGO STREQUAL "OFF")
    set(_aom_pgo_cfg "$<AND:$<CONFIG:Release,RelWithDebInfo,MinSizeRel>,$<COMPILE_LANGUAGE:C,CXX>>")
    if(AOM_PGO STREQUAL "GEN")
        add_compile_options("$<${_aom_pgo_cfg}:-fprofile-generate>")
        add_link_options("$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-fprofile-generate>")
    else()
        if(NOT EXISTS "${AOM_PGO_PROFDATA}")
            message(FATAL_ERROR "AOM_PGO=USE needs AOM_PGO_PROFDATA, the merged .profdata")
        endif()
        add_compile_options("$<${_aom_pgo_cfg}:-fprofile-use=${AOM_PGO_PROFDATA}>")
    endif()
endif()

include(FetchContent)

set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
# MSVC builds SDL without HAVE_VSNPRINTF, so SDL_Log formats with SDL's own %f (digits truncated, -0 unsigned).
# Linux uses the same formatter, so a log line reads the same on both.
if(NOT MSVC)
    set(HAVE_VSNPRINTF "" CACHE INTERNAL "" FORCE)
endif()

FetchContent_Declare(
    SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.30.10
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL2)

# SDL compiles itself with /Gs1048576, no stack probes, as it can be built without a C library. Under /LTCG that reaches the
# whole program: a function with a frame over a page then skips the guard page and dies at its first call.
if(MSVC)
    get_target_property(_aom_sdl_options SDL2-static COMPILE_OPTIONS)
    list(REMOVE_ITEM _aom_sdl_options "/Gs1048576")
    set_property(TARGET SDL2-static PROPERTY COMPILE_OPTIONS ${_aom_sdl_options})
endif()

# sdl_windows_pad_drivers: XInput and Windows.Gaming.Input on together, each pad listed by one of them
# (kernel/pad/pad_devices_backend.h). Patched copies, as a worktree build shares SDL's source.
if(WIN32)
    find_package(Git REQUIRED)
    set(AOM_SDL_PATCH "${CMAKE_SOURCE_DIR}/tools/patches/sdl_windows_pad_drivers.patch")
    set(AOM_SDL_PADS "${SDL2_SOURCE_DIR}/src/joystick/windows")
    set(AOM_SDL_COPY "${CMAKE_BINARY_DIR}/sdl_patched")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${AOM_SDL_PATCH}")
    file(REMOVE_RECURSE "${AOM_SDL_COPY}/new")
    file(COPY "${AOM_SDL_PADS}/SDL_xinputjoystick.c" "${AOM_SDL_PADS}/SDL_windows_gaming_input.c"
         DESTINATION "${AOM_SDL_COPY}/new")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${AOM_SDL_COPY}"
                "${GIT_EXECUTABLE}" apply --ignore-whitespace "${AOM_SDL_PATCH}"
        WORKING_DIRECTORY "${AOM_SDL_COPY}/new"
        RESULT_VARIABLE AOM_SDL_PATCH_RC
        ERROR_VARIABLE AOM_SDL_PATCH_ERR)
    get_target_property(AOM_SDL_SOURCES SDL2-static SOURCES)
    foreach(AOM_SDL_SRC SDL_xinputjoystick.c SDL_windows_gaming_input.c)
        file(READ "${AOM_SDL_COPY}/new/${AOM_SDL_SRC}" AOM_SDL_TEXT)
        string(FIND "${AOM_SDL_TEXT}" "SDL_XINPUT_OwnsDevice(vendor, product)" AOM_SDL_PATCHED)
        list(FILTER AOM_SDL_SOURCES EXCLUDE REGEX "/${AOM_SDL_SRC}$")
        if(NOT AOM_SDL_PATCH_RC EQUAL 0 OR AOM_SDL_PATCHED EQUAL -1)
            message(FATAL_ERROR "SDL patch ${AOM_SDL_PATCH} did not apply: ${AOM_SDL_PATCH_ERR}")
        endif()
        # Only a changed file is written, so a configure does not rebuild it.
        configure_file("${AOM_SDL_COPY}/new/${AOM_SDL_SRC}" "${AOM_SDL_COPY}/${AOM_SDL_SRC}" COPYONLY)
        list(APPEND AOM_SDL_SOURCES "${AOM_SDL_COPY}/${AOM_SDL_SRC}")
    endforeach()
    set_property(TARGET SDL2-static PROPERTY SOURCES ${AOM_SDL_SOURCES})
    target_include_directories(SDL2-static PRIVATE "${AOM_SDL_PADS}")
endif()

# SDL_mixer deferred — conflicts with static SDL2 build.
# Audio backend stubs work without it. Add when actual audio playback needed.
# set(SDL2MIXER_VENDORED ON CACHE BOOL "" FORCE)
# FetchContent_Declare(SDL2_mixer ...)

set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS OFF CACHE BOOL "" FORCE)

include(${CMAKE_SOURCE_DIR}/cmake/bgfx_pin.cmake)
# GsVramBackend opens one view per GS target change; the default 256 runs out in busy frames.
set(BGFX_CONFIG_MAX_VIEWS 512 CACHE STRING "" FORCE)
# A model holds one texture per NTO2: at the far Terrain Distance the Shrine alone holds ~3400, and the default 4096 ran
# out on the way to Malus (an invalid handle read past bgfx's texture table: playtest #82, #84).
set(BGFX_CONFIG_MAX_TEXTURES 16384 CACHE STRING "" FORCE)
# The committed GLSL shaders are profile 440 (tools/build_shader.sh); bgfx's default (21) starts a GL 2.1
# context that cannot compile them. 44 requests a 4.4 core context.
set(BGFX_OPENGL_VERSION 44 CACHE STRING "" FORCE)
FetchContent_MakeAvailable(bgfx)

# Upstream bgfx b99e390016 (#3872): blits ran at a view's place in the view order compared with a draw's
# view id. bgfx/src is patched in a copy in the build dir, because a worktree build shares the main
# checkout's bgfx source (FETCHCONTENT_SOURCE_DIR_BGFX), where no PATCH_COMMAND runs.
# bgfx_ifh_no_present: BGFX_DEBUG_IFH no longer draws the stats text, so a frame with it set drops its draws
# and blits without presenting (runtime::dlSwap, a quiet pass).
# bgfx_vk_android_suboptimal (BX_PLATFORM_ANDROID only): the Vulkan swapchain presents on through
# VK_SUBOPTIMAL_KHR, which a landscape window on a portrait panel always gets; recreating on it left the
# backbuffer undrawn.
# bgfx_gles_timer_query (BX_PLATFORM_ANDROID only): GL_EXT_disjoint_timer_query's entry points, so bgfx's GPU
# timers (bgfx_gpu_ms, AOM_FRAME_TIMING_VIEWS) run on OpenGL ES 3.0.
# bgfx_vk_quiet_frame_hold: on Vulkan a BGFX_DEBUG_IFH frame (a quiet pass) draws no debug text, so it acquires and
# presents no swapchain image, and is not submitted (the next frame records into its command buffer).
# bgfx_vk_input_attachment: a colour render target with texture flag 0x0002000000000000 (GsVramBackend::inputAttach,
# off with AOM_VK_FB_FETCH=0) is also input attachment 0 of its render passes (GENERAL layout, a self-dependency), so a shader
# with a SubpassData image reads its own pixel of the bound target with no copy; AOM_VK_PASS_COUNT=1 logs render passes.
# bgfx_gl_program_binary_relink: a cached program binary (shader_cache_backend.cpp) the driver refuses is linked from
# its shaders instead of leaving the program unlinked.
# bgfx_vk_submit_cpu: the Vulkan render thread's CPU per frame. Descriptor sets come from a chain of small pools
# (AOM_VK_DS_POOL=0: one pool of 3072 sets, cleared whole each frame), a set made earlier in the frame with the same
# contents is bound again (AOM_VK_DS_CACHE=0), and a draw with the previous draw's bindings or pipeline state skips
# the hashing (AOM_VK_STATE_MEMO=0); AOM_VK_CPU_LOG=N logs the render thread's CPU time per frame.
# bgfx_vk_depth_ops: a Vulkan render pass whose draws leave depth and stencil untouched loads and stores neither, one
# whose draws only test depth does not store it (VK_EXT_load_store_op_none; AOM_VK_DEPTH_OPS=0 off).
# bgfx_gl_read_back_order: an OpenGL ES read-back (BGFX_GL_CONFIG_TEXTURE_READ_BACK_EMULATION, below) gives an RGBA8
# texture's bytes in RGBA order on a driver whose read format is BGRA (GL_OES_read_format with a BGRA read extension).
# bgfx_gl_mrt_clear: OpenGL / OpenGL ES clear a frame buffer with more than one colour target by glClearBufferfv per
# target instead of a quad (AOM_GL_MRT_CLEAR=0 off).
# bgfx_vk_plain_pass: a pass of an input-attachment target that no reader draws in has no input attachment (its own
# render pass, framebuffer and pipelines; AOM_VK_PLAIN_PASSES=0 off).
# bgfx_gl_state_cache: OpenGL / OpenGL ES send a uniform, a vertex attribute's pointer, divisor or enable, a texture unit's
# binding and the program only when it changes (AOM_GL_UNIFORM_CACHE, AOM_GL_ATTRIB_CACHE, AOM_GL_TEXTURE_CACHE; one VAO
# throughout instead of a new one at each frame buffer change), draws from one buffer at other vertices keep the attribute
# pointers (DrawArrays' first, glDrawElementsInstancedBaseVertex; AOM_GL_BASE_VERTEX); AOM_GL_STATE_CACHE=0 turns all off.
# AOM_GL_CPU_LOG=N logs the render thread's CPU time and the state calls asked for and sent.
# bgfx_vk_suboptimal (every system but Android): a picture whose swapchain image is acquired with VK_SUBOPTIMAL_KHR is
# drawn and presented (it was dropped), and the swapchain is made again once, not for as long as the surface says so.
# bgfx_vk_bc1_alpha: Vulkan reads BC1 with its clear texels, as Direct3D and OpenGL do; without it they are solid black.
# bgfx_vk_astc: Vulkan switches ASTC on, which the packs' textures are kept in for a chip without BC.
set(AOM_BGFX_PATCH "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_blit_view_order.patch")
set(AOM_BGFX_PATCH2 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_ifh_no_present.patch")
set(AOM_BGFX_PATCH3 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_android_suboptimal.patch")
set(AOM_BGFX_PATCH4 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_gles_timer_query.patch")
set(AOM_BGFX_PATCH5 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_quiet_frame_hold.patch")
set(AOM_BGFX_PATCH6 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_input_attachment.patch")
set(AOM_BGFX_PATCH7 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_gl_program_binary_relink.patch")
set(AOM_BGFX_PATCH8 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_submit_cpu.patch")
set(AOM_BGFX_PATCH9 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_depth_ops.patch")
set(AOM_BGFX_PATCH10 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_gl_read_back_order.patch")
set(AOM_BGFX_PATCH11 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_gl_mrt_clear.patch")
set(AOM_BGFX_PATCH12 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_plain_pass.patch")
set(AOM_BGFX_PATCH13 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_gl_state_cache.patch")
set(AOM_BGFX_PATCH14 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_suboptimal.patch")
set(AOM_BGFX_PATCH15 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_bc1_alpha.patch")
set(AOM_BGFX_PATCH16 "${CMAKE_SOURCE_DIR}/tools/patches/bgfx_vk_astc.patch")
set(AOM_BGFX_COPY "${CMAKE_BINARY_DIR}/bgfx_patched")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${AOM_BGFX_PATCH}" "${AOM_BGFX_PATCH2}"
                                                               "${AOM_BGFX_PATCH3}" "${AOM_BGFX_PATCH4}" "${AOM_BGFX_PATCH5}"
                                                               "${AOM_BGFX_PATCH6}" "${AOM_BGFX_PATCH7}" "${AOM_BGFX_PATCH8}"
                                                               "${AOM_BGFX_PATCH9}" "${AOM_BGFX_PATCH10}"
                                                               "${AOM_BGFX_PATCH11}" "${AOM_BGFX_PATCH12}"
                                                               "${AOM_BGFX_PATCH13}" "${AOM_BGFX_PATCH14}"
                                                               "${AOM_BGFX_PATCH15}" "${AOM_BGFX_PATCH16}")
file(SHA256 "${AOM_BGFX_PATCH}" AOM_BGFX_PATCH_HASH)
file(SHA256 "${AOM_BGFX_PATCH2}" AOM_BGFX_PATCH2_HASH)
file(SHA256 "${AOM_BGFX_PATCH3}" AOM_BGFX_PATCH3_HASH)
file(SHA256 "${AOM_BGFX_PATCH4}" AOM_BGFX_PATCH4_HASH)
file(SHA256 "${AOM_BGFX_PATCH5}" AOM_BGFX_PATCH5_HASH)
file(SHA256 "${AOM_BGFX_PATCH6}" AOM_BGFX_PATCH6_HASH)
file(SHA256 "${AOM_BGFX_PATCH7}" AOM_BGFX_PATCH7_HASH)
file(SHA256 "${AOM_BGFX_PATCH8}" AOM_BGFX_PATCH8_HASH)
file(SHA256 "${AOM_BGFX_PATCH9}" AOM_BGFX_PATCH9_HASH)
file(SHA256 "${AOM_BGFX_PATCH10}" AOM_BGFX_PATCH10_HASH)
file(SHA256 "${AOM_BGFX_PATCH11}" AOM_BGFX_PATCH11_HASH)
file(SHA256 "${AOM_BGFX_PATCH12}" AOM_BGFX_PATCH12_HASH)
file(SHA256 "${AOM_BGFX_PATCH13}" AOM_BGFX_PATCH13_HASH)
file(SHA256 "${AOM_BGFX_PATCH14}" AOM_BGFX_PATCH14_HASH)
file(SHA256 "${AOM_BGFX_PATCH15}" AOM_BGFX_PATCH15_HASH)
file(SHA256 "${AOM_BGFX_PATCH16}" AOM_BGFX_PATCH16_HASH)
set(AOM_BGFX_STAMP "${BGFX_DIR}|${AOM_BGFX_PATCH_HASH}|${AOM_BGFX_PATCH2_HASH}|${AOM_BGFX_PATCH3_HASH}|${AOM_BGFX_PATCH4_HASH}|${AOM_BGFX_PATCH5_HASH}|${AOM_BGFX_PATCH6_HASH}|${AOM_BGFX_PATCH7_HASH}|${AOM_BGFX_PATCH8_HASH}|${AOM_BGFX_PATCH9_HASH}|${AOM_BGFX_PATCH10_HASH}|${AOM_BGFX_PATCH11_HASH}|${AOM_BGFX_PATCH12_HASH}|${AOM_BGFX_PATCH13_HASH}|${AOM_BGFX_PATCH14_HASH}|${AOM_BGFX_PATCH15_HASH}|${AOM_BGFX_PATCH16_HASH}")
set(AOM_BGFX_HAVE "")
if(EXISTS "${AOM_BGFX_COPY}/stamp.txt")
    file(READ "${AOM_BGFX_COPY}/stamp.txt" AOM_BGFX_HAVE)
endif()
if(NOT AOM_BGFX_HAVE STREQUAL AOM_BGFX_STAMP)
    find_package(Git REQUIRED)
    file(REMOVE_RECURSE "${AOM_BGFX_COPY}")
    file(COPY "${BGFX_DIR}/src" DESTINATION "${AOM_BGFX_COPY}/bgfx")
    # The ceiling keeps git from treating the copy as part of an enclosing repository, where it would
    # skip the patch's paths without an error.
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_BINARY_DIR}"
                "${GIT_EXECUTABLE}" apply --ignore-whitespace "${AOM_BGFX_PATCH}" "${AOM_BGFX_PATCH2}"
                "${AOM_BGFX_PATCH3}" "${AOM_BGFX_PATCH4}" "${AOM_BGFX_PATCH5}" "${AOM_BGFX_PATCH6}"
                "${AOM_BGFX_PATCH7}" "${AOM_BGFX_PATCH8}" "${AOM_BGFX_PATCH9}" "${AOM_BGFX_PATCH10}"
                "${AOM_BGFX_PATCH11}" "${AOM_BGFX_PATCH12}" "${AOM_BGFX_PATCH13}" "${AOM_BGFX_PATCH14}"
                "${AOM_BGFX_PATCH15}" "${AOM_BGFX_PATCH16}"
        WORKING_DIRECTORY "${AOM_BGFX_COPY}"
        RESULT_VARIABLE AOM_BGFX_PATCH_RC
        ERROR_VARIABLE AOM_BGFX_PATCH_ERR)
    file(READ "${AOM_BGFX_COPY}/bgfx/src/renderer.h" AOM_BGFX_RENDERER_H)
    string(FIND "${AOM_BGFX_RENDERER_H}" "m_frame->m_viewOrder[_view]" AOM_BGFX_PATCHED)
    file(READ "${AOM_BGFX_COPY}/bgfx/src/renderer_d3d11.cpp" AOM_BGFX_D3D11_CPP)
    string(FIND "${AOM_BGFX_D3D11_CPP}" "(BGFX_DEBUG_IFH|BGFX_DEBUG_STATS)" AOM_BGFX_IFH_LEFT)
    file(READ "${AOM_BGFX_COPY}/bgfx/src/renderer_vk.cpp" AOM_BGFX_VK_CPP)
    string(FIND "${AOM_BGFX_VK_CPP}" "logSwapChainResult" AOM_BGFX_VK_PATCHED)
    string(FIND "${AOM_BGFX_VK_CPP}" "AOM_VK_QUIET_KICK" AOM_BGFX_VK_HOLD)
    string(FIND "${AOM_BGFX_VK_CPP}" "kAomTextureInputAttachment" AOM_BGFX_VK_INPUT)
    string(FIND "${AOM_BGFX_VK_CPP}" "aomFindDescriptorSet" AOM_BGFX_VK_SUBMIT)
    string(FIND "${AOM_BGFX_VK_CPP}" "kAomDepthUntouched" AOM_BGFX_VK_DEPTH_OPS)
    string(FIND "${AOM_BGFX_VK_CPP}" "m_aomSuboptimalKept" AOM_BGFX_VK_SUBOPTIMAL)
    file(READ "${AOM_BGFX_COPY}/bgfx/src/renderer_gl.cpp" AOM_BGFX_GL_CPP)
    string(FIND "${AOM_BGFX_GL_CPP}" "cached = 0 != linked;" AOM_BGFX_GL_RELINK)
    string(FIND "${AOM_BGFX_GL_CPP}" "GL_BGRA == m_readPixelsFmt && bimg::TextureFormat::RGBA8" AOM_BGFX_GL_READ_ORDER)
    string(FIND "${AOM_BGFX_GL_CPP}" "aomClearBufferfv" AOM_BGFX_GL_MRT_CLEAR)
    string(FIND "${AOM_BGFX_VK_CPP}" "kAomPlainPass" AOM_BGFX_VK_PLAIN_PASS)
    string(FIND "${AOM_BGFX_VK_CPP}" "VK_FORMAT_BC1_RGB_UNORM_BLOCK" AOM_BGFX_VK_BC1_LEFT)
    string(FIND "${AOM_BGFX_VK_CPP}" "m_deviceFeatures.textureCompressionASTC_LDR" AOM_BGFX_VK_ASTC)
    string(FIND "${AOM_BGFX_GL_CPP}" "aomUniformHeld" AOM_BGFX_GL_STATE_CACHE)
    if(NOT AOM_BGFX_PATCH_RC EQUAL 0 OR AOM_BGFX_PATCHED EQUAL -1 OR NOT AOM_BGFX_IFH_LEFT EQUAL -1
       OR AOM_BGFX_VK_PATCHED EQUAL -1 OR AOM_BGFX_VK_HOLD EQUAL -1 OR AOM_BGFX_VK_INPUT EQUAL -1
       OR AOM_BGFX_GL_RELINK EQUAL -1 OR AOM_BGFX_VK_SUBMIT EQUAL -1 OR AOM_BGFX_VK_DEPTH_OPS EQUAL -1
       OR AOM_BGFX_GL_READ_ORDER EQUAL -1 OR AOM_BGFX_GL_MRT_CLEAR EQUAL -1 OR AOM_BGFX_VK_PLAIN_PASS EQUAL -1
       OR AOM_BGFX_GL_STATE_CACHE EQUAL -1 OR AOM_BGFX_VK_SUBOPTIMAL EQUAL -1
       OR NOT AOM_BGFX_VK_BC1_LEFT EQUAL -1 OR AOM_BGFX_VK_ASTC EQUAL -1)
        message(FATAL_ERROR "bgfx patches ${AOM_BGFX_PATCH} ${AOM_BGFX_PATCH2} ${AOM_BGFX_PATCH3} ${AOM_BGFX_PATCH4} ${AOM_BGFX_PATCH5} ${AOM_BGFX_PATCH6} ${AOM_BGFX_PATCH7} ${AOM_BGFX_PATCH8} ${AOM_BGFX_PATCH9} ${AOM_BGFX_PATCH10} ${AOM_BGFX_PATCH11} ${AOM_BGFX_PATCH12} ${AOM_BGFX_PATCH13} ${AOM_BGFX_PATCH14} ${AOM_BGFX_PATCH15} ${AOM_BGFX_PATCH16} did not apply: "
                            "${AOM_BGFX_PATCH_ERR}")
    endif()
    file(WRITE "${AOM_BGFX_COPY}/stamp.txt" "${AOM_BGFX_STAMP}")
endif()
get_target_property(AOM_BGFX_SOURCES_IN bgfx SOURCES)
set(AOM_BGFX_SOURCES "")
foreach(AOM_BGFX_SRC IN LISTS AOM_BGFX_SOURCES_IN)
    string(REPLACE "${BGFX_DIR}/src/" "${AOM_BGFX_COPY}/bgfx/src/" AOM_BGFX_SRC "${AOM_BGFX_SRC}")
    if(NOT AOM_BGFX_SRC MATCHES "/amalgamated\\.cpp$")
        list(APPEND AOM_BGFX_SOURCES "${AOM_BGFX_SRC}")
    endif()
endforeach()
set_property(TARGET bgfx PROPERTY SOURCES ${AOM_BGFX_SOURCES})
# OpenGL ES has no glGetTexImage, and without the emulation bgfx's readTexture returns the buffer untouched (Save
# Photo wrote black photos on Android); with it the texture is read through a framebuffer. Desktop GL is unchanged.
target_compile_definitions(bgfx PRIVATE BGFX_GL_CONFIG_TEXTURE_READ_BACK_EMULATION=1)

# dear-imgui (standalone v1.91.8 — avoids bgfx's custom imconfig)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.8
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
)
target_include_directories(imgui_lib PUBLIC ${imgui_SOURCE_DIR})

# Lua 5.4 (MIT), built as C, and sol2 (MIT), headers only, for mods.
# Neither is configured as a CMake project: SOURCE_SUBDIR names a folder without a CMakeLists.txt.
# LUAI_MAXCCALLS bounds Lua's C recursion so the worst re-entrant chain fits a 1 MB game fiber in Debug;
# Lua's default of 200 needs 1.6 MB there.
enable_language(C)
set(AOM_LUAI_MAXCCALLS 64)
FetchContent_Declare(
    lua
    GIT_REPOSITORY https://github.com/lua/lua.git
    GIT_TAG v5.4.8
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR no_cmake
)
FetchContent_Declare(
    sol2
    GIT_REPOSITORY https://github.com/ThePhD/sol2.git
    GIT_TAG v3.3.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR no_cmake
)
FetchContent_MakeAvailable(lua sol2)
if(NOT MSVC)
    # sol2 3.3.1's optional<T&>::emplace calls a member optional<T&> lacks; Clang 19+ rejects the uninstantiated body.
    # Patched in place as upstream later did (the body returns, constructing through the in_place constructor).
    set(AOM_SOL_OPTIONAL ${sol2_SOURCE_DIR}/include/sol/optional_implementation.hpp)
    file(READ ${AOM_SOL_OPTIONAL} AOM_SOL_OPTIONAL_TEXT)
    string(REPLACE "\t\t\tthis->construct(std::forward<Args>(args)...);\n\t\t}"
        "\t\t\tnew (static_cast<void*>(this)) optional(std::in_place, std::forward<Args>(args)...);\n\t\t\treturn **this;\n\t\t}"
        AOM_SOL_OPTIONAL_PATCHED "${AOM_SOL_OPTIONAL_TEXT}")
    if(NOT AOM_SOL_OPTIONAL_PATCHED STREQUAL AOM_SOL_OPTIONAL_TEXT)
        file(WRITE ${AOM_SOL_OPTIONAL} "${AOM_SOL_OPTIONAL_PATCHED}")
    endif()
endif()
set(AOM_LUA_CORE lapi lcode lctype ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring
    ltable ltm lundump lvm lzio lauxlib lbaselib lcorolib ldblib liolib lmathlib loadlib loslib lstrlib ltablib
    lutf8lib linit)
list(TRANSFORM AOM_LUA_CORE PREPEND ${lua_SOURCE_DIR}/)
list(TRANSFORM AOM_LUA_CORE APPEND .c)
add_library(lua_lib STATIC ${AOM_LUA_CORE})
set_target_properties(lua_lib PROPERTIES LINKER_LANGUAGE C)
target_include_directories(lua_lib PUBLIC ${lua_SOURCE_DIR})
target_compile_definitions(lua_lib PRIVATE LUAI_MAXCCALLS=${AOM_LUAI_MAXCCALLS} _CRT_SECURE_NO_WARNINGS)
if(NOT MSVC)
    # Only MSVC unwinds C++ frames through Lua's longjmp; built as C++, lua_error throws instead. The mod code keeps
    # C++ objects alive across luaL_error. Its API then has C++ linkage: mod_lua_include_backend.h matches it.
    set_source_files_properties(${AOM_LUA_CORE} PROPERTIES LANGUAGE CXX)
    set_target_properties(lua_lib PROPERTIES LINKER_LANGUAGE CXX)
endif()
add_library(sol2_lib INTERFACE)
target_include_directories(sol2_lib INTERFACE ${sol2_SOURCE_DIR}/include)
target_link_libraries(sol2_lib INTERFACE lua_lib)
if(NOT MSVC)
    # Also set by mod_lua_include_backend.h, so a sol2 user that skips the header still matches the C++ core.
    target_compile_definitions(sol2_lib INTERFACE SOL_USING_CXX_LUA=1)
endif()

# Online co-op transport (docs/online_protocol.md): libdatachannel v0.24.6 (MPL-2.0) over Mbed TLS 3.6.7 (Apache-2.0),
# both built from source. Mbed TLS rather than OpenSSL or GnuTLS: it is plain C with its own CMake build on MSVC,
# Linux and the Android NDK, so no platform needs a system TLS library. Data channels only: no media (libSRTP), no
# WebSocket, no examples or tests; the release tarball carries Mbed TLS's generated files, so no Python or Perl.
set(USE_MBEDTLS ON CACHE BOOL "" FORCE)
set(NO_MEDIA ON CACHE BOOL "" FORCE)
set(NO_WEBSOCKET ON CACHE BOOL "" FORCE)
set(NO_EXAMPLES ON CACHE BOOL "" FORCE)
set(NO_TESTS ON CACHE BOOL "" FORCE)
set(NO_SERVER ON CACHE BOOL "" FORCE)  # libjuice's TURN server
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(GEN_FILES OFF CACHE BOOL "" FORCE)
set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
set(USE_SHARED_MBEDTLS_LIBRARY OFF CACHE BOOL "" FORCE)
set(USE_STATIC_MBEDTLS_LIBRARY ON CACHE BOOL "" FORCE)
# libdatachannel's DTLS sets the DTLS-SRTP profiles even without media; Mbed TLS ships that feature off.
set(MBEDTLS_USER_CONFIG_FILE ${CMAKE_SOURCE_DIR}/cmake/mbedtls_user_config.h CACHE FILEPATH "" FORCE)
FetchContent_Declare(
    mbedtls
    URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.7/mbedtls-3.6.7.tar.bz2
    URL_HASH SHA256=a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6
)
FetchContent_Declare(
    libdatachannel
    GIT_REPOSITORY https://github.com/paullouisageneau/libdatachannel.git
    GIT_TAG v0.24.6
    GIT_SHALLOW TRUE
    GIT_SUBMODULES deps/plog deps/usrsctp deps/libjuice
)
# libdatachannel caches BUILD_SHARED_LIBS ON, which from the second configure on made Mbed TLS's everest and p256m
# DLLs with no import library (LNK1104). Mbed TLS sees OFF; libdatachannel keeps its ON, since its install export
# refuses a static datachannel; only datachannel-static is linked.
set(BUILD_SHARED_LIBS OFF)
FetchContent_MakeAvailable(mbedtls)
if(NOT TARGET MbedTLS::MbedTLS)
    add_library(MbedTLS::MbedTLS ALIAS mbedtls)
endif()
set(BUILD_SHARED_LIBS ON)
FetchContent_MakeAvailable(libdatachannel)
set(BUILD_SHARED_LIBS OFF)
# Only the static library is linked; the shared one stays out of ALL.
set_target_properties(datachannel PROPERTIES EXCLUDE_FROM_ALL TRUE)

# xBRZ 1.9 (GPL-3.0), vendored unmodified in third_party/xbrz: src/manager/tex/texture_upscale_backend.h.
add_library(xbrz STATIC third_party/xbrz/xbrz.cpp)
target_include_directories(xbrz PUBLIC ${CMAKE_SOURCE_DIR}/third_party/xbrz)
if(MSVC)
    target_compile_options(xbrz PRIVATE /utf-8)
endif()

# Monocypher 4.0.2 (BSD-2 or CC0), vendored unmodified in third_party/monocypher: the sealed packs'
# cipher and key hash (src/kernel/io/gameover_crypt_backend.h), and the updates' Ed25519 signature.
add_library(monocypher STATIC third_party/monocypher/monocypher.c third_party/monocypher/monocypher-ed25519.c)
target_include_directories(monocypher PUBLIC ${CMAKE_SOURCE_DIR}/third_party/monocypher)

# The ways of packing a .zip entry beside Deflate (src/kernel/platform/zip_methods_backend.cpp), vendored
# unmodified but for zstd:
# - third_party/7zip: LZMA, XZ and PPMd from the C folder of 7-Zip 26.06 (public domain), 7z2606-src.7z,
#   SHA-256 e0364d39e8208557d939472c9a12d02ed1c12f45ca402e3b408bcaa63b36dd93
# - third_party/bzip2: 1.0.8 (its own BSD-style licence), bzip2-1.0.8.tar.gz,
#   SHA-256 ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269
# - third_party/infback9: Deflate64, contrib/infback9 of zlib 1.4 (zlib), zlib-1.4.tar.gz,
#   SHA-256 02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584
# - third_party/zstd: 1.6.0 (BSD-3-Clause), zstd-1.6.0.tar.gz, its decoder in one file, written in
#   build/single_file_libs by "combine.py -r ../../lib -o zstddeclib.c zstddeclib-in.c"; the AVX-512 code of
#   its XXH3 is taken out (the check for secrets takes two of its lines for keys),
#   SHA-256 2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8
set(_aom_7z third_party/7zip)
set(_aom_bz third_party/bzip2)
add_library(zip_codecs STATIC
    ${_aom_7z}/7zCrc.c ${_aom_7z}/7zCrcOpt.c ${_aom_7z}/Alloc.c ${_aom_7z}/Bra.c ${_aom_7z}/Bra86.c ${_aom_7z}/BraIA64.c
    ${_aom_7z}/CpuArch.c ${_aom_7z}/Delta.c ${_aom_7z}/Lzma2Dec.c ${_aom_7z}/LzmaDec.c ${_aom_7z}/Ppmd8.c
    ${_aom_7z}/Ppmd8Dec.c ${_aom_7z}/Sha256.c ${_aom_7z}/Sha256Opt.c ${_aom_7z}/Xz.c ${_aom_7z}/XzCrc64.c
    ${_aom_7z}/XzCrc64Opt.c ${_aom_7z}/XzDec.c
    ${_aom_bz}/blocksort.c ${_aom_bz}/bzlib.c ${_aom_bz}/compress.c ${_aom_bz}/crctable.c ${_aom_bz}/decompress.c
    ${_aom_bz}/huffman.c ${_aom_bz}/randtable.c
    third_party/infback9/infback9.c third_party/infback9/inftree9.c
    third_party/zstd/zstddeclib.c)
target_compile_definitions(zip_codecs PRIVATE Z7_ST BZ_NO_STDIO _CRT_SECURE_NO_WARNINGS)

# Boost.Context 1.86.0 make_fcontext/jump_fcontext (BSL-1.0), vendored unmodified in third_party/boost_context:
# the host fibers off Windows (src/kernel/platform/host_fiber_backend.h).
if(NOT MSVC)
    enable_language(ASM)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        set(AOM_FCONTEXT_ABI arm64_aapcs_elf_gas)
    else()
        set(AOM_FCONTEXT_ABI x86_64_sysv_elf_gas)
    endif()
    add_library(boost_fcontext STATIC third_party/boost_context/make_${AOM_FCONTEXT_ABI}.S
        third_party/boost_context/jump_${AOM_FCONTEXT_ABI}.S)
endif()

# One file of a GitHub repository at a pinned commit, checked by SHA-256. raw.githubusercontent.com turns requests away when
# it is busy, above all from build servers, so each round also asks jsDelivr, which serves the same files.
function(aom_download url dest sha)
    if(EXISTS ${dest})
        file(SHA256 ${dest} have)
        if(have STREQUAL sha)
            return()
        endif()
    endif()
    string(REGEX REPLACE "^https://raw.githubusercontent.com/([^/]+/[^/]+)/([0-9a-f]+)/" "https://cdn.jsdelivr.net/gh/\\1@\\2/"
        mirror ${url})
    foreach(wait 0 5 20 60)
        execute_process(COMMAND ${CMAKE_COMMAND} -E sleep ${wait})
        foreach(from ${url} ${mirror})
            file(DOWNLOAD ${from} ${dest}.part TLS_VERIFY ON INACTIVITY_TIMEOUT 60 STATUS status)
            list(GET status 0 code)
            if(code EQUAL 0)
                file(SHA256 ${dest}.part have)
                if(have STREQUAL sha)
                    file(RENAME ${dest}.part ${dest})
                    return()
                endif()
                set(status "the file has SHA-256 ${have}, not ${sha}")
            endif()
            message(STATUS "${from}: ${status}")
        endforeach()
    endforeach()
    file(REMOVE ${dest}.part)
    message(FATAL_ERROR "Could not download ${url}")
endfunction()

# Font-drawn text: stb_truetype v1.26 and six SIL OFL fonts,
# single files at pinned commits checked by SHA-256 (file(DOWNLOAD), not FetchContent: there is no
# project to configure, only a file). google/fonts has no OFL.txt for M PLUS Rounded 1c; its notice
# is the OFL text with the copyright line from that directory's METADATA.pb.
set(AOM_TEXT_DEPS ${CMAKE_BINARY_DIR}/_deps/aom_text)
set(AOM_GF_ALMENDRA https://raw.githubusercontent.com/google/fonts/be8aa5607c9681c86b184022a99f172be22b25ad/ofl/almendra)
set(AOM_GF_MACONDO https://raw.githubusercontent.com/google/fonts/be8aa5607c9681c86b184022a99f172be22b25ad/ofl/macondo)
set(AOM_GF_LIBERTINUS https://raw.githubusercontent.com/google/fonts/be8aa5607c9681c86b184022a99f172be22b25ad/ofl/libertinussans)
set(AOM_GF_LATO https://raw.githubusercontent.com/google/fonts/be8aa5607c9681c86b184022a99f172be22b25ad/ofl/lato)
set(AOM_GF_MPLUS https://raw.githubusercontent.com/google/fonts/84efd8ad78c3710ad14bd909e3bc407151885628/ofl/mplusrounded1c)
set(AOM_GF_SAWARABI https://raw.githubusercontent.com/google/fonts/be8aa5607c9681c86b184022a99f172be22b25ad/ofl/sawarabigothic)
foreach(entry
        "https://raw.githubusercontent.com/nothings/stb/c0c982601f40183e74d84a61237e968dca08380e/stb_truetype.h|stb/stb_truetype.h|a34d8d536ce7c11b9163ab2d524721c1f4df1452cce6595c4f11d3048384f925"
        "${AOM_GF_ALMENDRA}/Almendra-Regular.ttf|text/Almendra-Regular.ttf|b127a6121209353b53da9ce73bf9d350f74190d8384c28ede179e4fb9440f946"
        "${AOM_GF_ALMENDRA}/OFL.txt|text/OFL-Almendra.txt|b7eae5e3c3447f70caa14e0c43f5e0d953f54ee59df406f6362863bcee1a0a95"
        "${AOM_GF_MACONDO}/Macondo-Regular.ttf|text/Macondo-Regular.ttf|1910fe29b60588799474ea6281b59e131e33e96c77bfb80722a4c7f8133db4aa"
        "${AOM_GF_MACONDO}/OFL.txt|text/OFL-Macondo.txt|0d75673e4c98de3e11337dbd90b05d0232edfcade5c1c02fbc0118c85aea25da"
        "${AOM_GF_LIBERTINUS}/LibertinusSans-Bold.ttf|text/LibertinusSans-Bold.ttf|92e1e56b0d949241c400e3bca9a772a5318d3b49de7c5f7ccff0413d1a4cc339"
        "${AOM_GF_LIBERTINUS}/OFL.txt|text/OFL-LibertinusSans.txt|229c8ecbad9dd2407784a35b396c2f1f186662a3c0c69add913a5cdbf3882e78"
        "${AOM_GF_LATO}/Lato-Bold.ttf|text/Lato-Bold.ttf|8a0aace75d33794eece4b28187bfc1df0bbd2888b5d8a56e01788c8d65d16be1"
        "${AOM_GF_LATO}/OFL.txt|text/OFL-Lato.txt|74ba064d03f1f1c4a952da936c3eb71866c34404916734de3cae73b34357e59e"
        "${AOM_GF_MPLUS}/MPLUSRounded1c-Medium.ttf|text/MPLUSRounded1c-Medium.ttf|adfde1b6bae58719c4e0144612a94232e72fc5ca655c4722165fe88d06521a70"
        "${AOM_GF_SAWARABI}/SawarabiGothic-Regular.ttf|text/SawarabiGothic-Regular.ttf|04f2f9111bb69cb8d3706c27b44879c2c0fac593a11edf5cfe8cec1efc92c789"
        "${AOM_GF_SAWARABI}/OFL.txt|text/OFL-SawarabiGothic.txt|5f247fad3e8a86b6c0779dff09277047c1ce2b0b7580a1093347a8af755352ba")
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 url)
    list(GET parts 1 name)
    list(GET parts 2 sha)
    set(dest ${AOM_TEXT_DEPS}/${name})
    aom_download(${url} ${dest} ${sha})
endforeach()
file(READ ${AOM_TEXT_DEPS}/text/OFL-Almendra.txt AOM_OFL)
string(FIND "${AOM_OFL}" "This Font Software is licensed" AOM_OFL_BODY)
string(SUBSTRING "${AOM_OFL}" ${AOM_OFL_BODY} -1 AOM_OFL)
file(WRITE ${AOM_TEXT_DEPS}/text/OFL-MPLUSRounded1c.txt "Copyright 2016 The Rounded M+ Project Authors.\n\n${AOM_OFL}")
# The game's text ships encrypted (tools/data/text, src/kernel/io/text_pack_backend.h). A build folder from before that
# holds plaintext packs, which the copy below would ship.
foreach(lang en fr de es it ja mul)
    file(REMOVE ${AOM_TEXT_DEPS}/text/${lang}.txt)
    list(APPEND AOM_TEXT_STALE $<TARGET_FILE_DIR:awakening_of_mono>/assets/text/${lang}.txt)
endforeach()

# Texture packs (src/manager/tex/texture_enhance_backend.h): xxHash v0.8.3 (BSD-2), the XXH3-64 of PCSX2's
# replacement keys, one header at a pinned commit checked by SHA-256, as the text deps above.
set(AOM_XXHASH_DIR ${CMAKE_BINARY_DIR}/_deps/aom_xxhash)
foreach(entry
        "xxhash.h|17973c0dc49d9854ca26caa191f0e12f7a424b68858d9a78de3860d959d85e4b"
        "LICENSE|6ffedbc0f7878612d2b23589f1ff2ab15633e1df7963a5d9fc750ec5500c7e7a")
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 name)
    list(GET parts 1 sha)
    set(dest ${AOM_XXHASH_DIR}/${name})
    aom_download(https://raw.githubusercontent.com/Cyan4973/xxHash/e626a72bc2321cd320e953a0ccf1584cad60f363/${name} ${dest} ${sha})
endforeach()

# Mods' sound.play (src/kernel/sound/mod_sound_backend.h): stb_vorbis (public domain / MIT) decodes Ogg Vorbis, one
# source at a pinned commit checked by SHA-256, as xxHash above.
set(AOM_STB_VORBIS_DIR ${CMAKE_BINARY_DIR}/_deps/aom_stb_vorbis)
foreach(entry
        "stb_vorbis.c|7db37cc020113f7132ba74e5d581c2abdf9b7ae113b66069de21438d9754509d"
        "LICENSE|eb36e45c704dd0b59730115523e089b051852625b4db0a6fe76c991900af20e7")
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 name)
    list(GET parts 1 sha)
    set(dest ${AOM_STB_VORBIS_DIR}/${name})
    aom_download(https://raw.githubusercontent.com/nothings/stb/46614470ccb980c0abb97909ad1041b33c86ea99/${name} ${dest} ${sha})
endforeach()

# Mods' music files (src/kernel/sound/mod_music_encode_backend.h): dr_mp3 v0.7.4 (public domain / MIT-0) decodes MP3,
# one header at a pinned commit checked by SHA-256, as stb_vorbis above.
set(AOM_DR_MP3_DIR ${CMAKE_BINARY_DIR}/_deps/aom_dr_mp3)
foreach(entry
        "dr_mp3.h|f5c8020eeebb79877184432efdd2651f24869f5bb8f379d45450fd0aed1ee915"
        "LICENSE|dd1c647e6f767f8ff4b2dfae0fed314726600a01e0cf1ef556afddd5fa96ff15")
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 name)
    list(GET parts 1 sha)
    set(dest ${AOM_DR_MP3_DIR}/${name})
    aom_download(https://raw.githubusercontent.com/mackron/dr_libs/aec2dd20667f54acfdb66031217df6d240f56c52/${name} ${dest} ${sha})
endforeach()

# <intrin.h> off MSVC: compat/intrin.h includes msvc_compat_backend.h.
if(NOT MSVC)
    include_directories(${CMAKE_SOURCE_DIR}/src/kernel/platform/compat)
endif()

# AOM_ANDROID_APK (Android only): the same sources built as libmain.so, the library SDLActivity loads
# (tools/android/apk/build.sh); off, a shell executable.
option(AOM_ANDROID_APK "Android: build the game as libmain.so for the APK, not a shell executable" OFF)
# Online co-op network layer (docs/online_protocol.md); also built alone as test_net.
set(AOM_NET_SOURCES
    src/kernel/platform/net_codec_backend.cpp
    src/kernel/platform/net_transport_backend.cpp
    src/kernel/platform/net_session_backend.cpp
    src/kernel/platform/net_selftest_backend.cpp
)
# The updater; also built as test_update.
set(AOM_UPDATE_SOURCES
    src/kernel/platform/update_backend.cpp
    src/kernel/platform/update_http_backend.cpp
    src/kernel/platform/update_install_backend.cpp
    src/kernel/platform/update_manifest_backend.cpp
)
set(AOM_GAME_SOURCES
    src/main.cpp
    src/kernel/platform/net_online_backend.cpp
    src/kernel/sound/stb_vorbis_impl.cpp
    src/kernel/sound/dr_mp3_impl.cpp
    src/kernel/memory/ps2_memory.cpp
    src/kernel/debug/crash_handler.cpp
    src/kernel/debug/crash_report_writer.cpp
    src/kernel/debug/freeze_watch.cpp
    src/gamecore/nico/task.cpp
    src/kernel/render/render_backend.cpp
    src/kernel/render/screenshot_backend.cpp
    src/kernel/render/shader_cache_backend.cpp
    src/kernel/render/post_aa_backend.cpp
    src/manager/lighting/ambient_light_obj_group.cpp
    src/link/link_globals.cpp
    # Cloth CREATE wiring (2026-07-07): the UNGATED region of this TU defines the
    # extern-"C" SearchLayoutObjDefByName (+ its createThreadWithConfig callee) that
    # InitClothChains' type-1 branch (geometry_pointer.h, odr-used via the InitLayoutObj
    # cloth tail) demands in EVERY build.  The buildAnimBindingTable force-emit inside
    # the TU stays #if-gated to AOM_PLAYER_LV16_ANIM exactly as before.
    src/manager/effects/search_def_by_name.cpp
    src/manager/sprite/text_font_backend.cpp
    src/kernel/io/character_convert_backend.cpp
    src/kernel/platform/file_picker_backend.cpp
    src/kernel/platform/zip_unpack_backend.cpp
    src/kernel/platform/zip_methods_backend.cpp
    src/kernel/platform/mod_lua_backend.cpp
    src/kernel/platform/mod_data_lua_backend.cpp
    src/kernel/platform/mod_colossus_lua_backend.cpp
    src/kernel/platform/mod_arena_lua_backend.cpp
    src/kernel/platform/mod_ambient_lua_backend.cpp
    src/kernel/platform/mod_water_lua_backend.cpp
    src/kernel/platform/mod_ball_lua_backend.cpp
    src/kernel/platform/mod_player_lua_backend.cpp
    src/kernel/platform/mod_photo_lua_backend.cpp
    src/kernel/platform/mod_interface_lua_backend.cpp
    src/kernel/platform/mod_cutscene_lua_backend.cpp
    src/kernel/platform/mod_wildlife_lua_backend.cpp
    src/kernel/render/imgui_bgfx_backend.cpp
    ${AOM_NET_SOURCES}
    ${AOM_UPDATE_SOURCES}
)
if(ANDROID AND AOM_ANDROID_APK)
    add_library(awakening_of_mono SHARED ${AOM_GAME_SOURCES})
    set_target_properties(awakening_of_mono PROPERTIES OUTPUT_NAME main)
    target_compile_definitions(awakening_of_mono PRIVATE AOM_ANDROID_APK=1)
    # The library's calls to its own functions (every header inline function is an exported weak symbol) bind
    # inside it: a direct branch instead of a PLT stub. Nothing outside libmain.so replaces any of them.
    target_link_options(awakening_of_mono PRIVATE -Wl,-Bsymbolic)
else()
    add_executable(awakening_of_mono ${AOM_GAME_SOURCES})
endif()
target_link_libraries(awakening_of_mono PRIVATE
    SDL2::SDL2-static
    $<$<NOT:$<BOOL:${ANDROID}>>:SDL2::SDL2main>
    $<$<BOOL:${ANDROID}>:EGL>
    bgfx
    bx
    bimg
    bimg_decode
    xbrz
    monocypher
    zip_codecs
    imgui_lib
    sol2_lib
    LibDataChannel::LibDataChannelStatic
    MbedTLS::MbedTLS
)
target_compile_definitions(awakening_of_mono PRIVATE AOM_HAS_IMGUI=1 AOM_LUAI_MAXCCALLS=${AOM_LUAI_MAXCCALLS})
if(ANDROID AND NOT AOM_ANDROID_APK)
    # A shell executable: main() is the entry (android_shell_backend.h), not SDL_main called from SDLActivity.
    target_compile_definitions(awakening_of_mono PRIVATE SDL_MAIN_HANDLED)
endif()
# zip_unpack_backend.cpp inflates with bimg's miniz, and test_kernel writes its test archives with it.
set(AOM_BIMG_3RDPARTY ${BIMG_DIR}/3rdparty)
set(AOM_MINIZ_DIR ${BIMG_DIR}/3rdparty/tinyexr/deps)
target_include_directories(awakening_of_mono PRIVATE ${AOM_TEXT_DEPS}/stb ${AOM_XXHASH_DIR} ${AOM_STB_VORBIS_DIR}
    ${AOM_DR_MP3_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/third_party/smaa ${AOM_BIMG_3RDPARTY})

# The version string (window title, crash reports, packages), read from git at every configure: the newest v* tag
# reachable from HEAD. A release build is one whose HEAD is exactly at a v* tag ("Awakening of Mono
# v0.1.0"); anything else is a development build, as SemVer prerelease + build metadata ("Awakening of
# Mono v0.1.0-dev.<commits since the tag>+<short commit>"; v0.0.0-dev.0+<commit> with no tag in reach).
# AOM_BUILD_KIND = release or dev overrides that test; auto (default) applies it.
set(AOM_BUILD_KIND auto CACHE STRING "Version string kind: auto (release when HEAD is at a v* tag), release or dev")
set_property(CACHE AOM_BUILD_KIND PROPERTY STRINGS auto release dev)
find_package(Git QUIET)
set(AOM_VERSION_TAG "v0.0.0")
set(AOM_VERSION_COMMITS 0)
set(AOM_VERSION_COMMIT "unknown")
set(AOM_VERSION_AT_TAG FALSE)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} -C ${CMAKE_SOURCE_DIR} describe --tags --long --match "v[0-9]*"
        OUTPUT_VARIABLE _aom_desc OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _aom_rc ERROR_QUIET)
    if(_aom_rc EQUAL 0 AND _aom_desc MATCHES "^(.+)-([0-9]+)-g[0-9a-f]+$")
        set(AOM_VERSION_TAG ${CMAKE_MATCH_1})
        set(AOM_VERSION_COMMITS ${CMAKE_MATCH_2})
    else()
        message(WARNING "No v* tag reachable from HEAD (a shallow or tag-less clone): the game version is "
            "0.0.0, so mods with a min_game_version refuse and test_kernel's mod tests fail. "
            "Fetch the history and tags: git fetch --unshallow --tags")
    endif()
    execute_process(COMMAND ${GIT_EXECUTABLE} -C ${CMAKE_SOURCE_DIR} rev-parse --short=9 HEAD
        OUTPUT_VARIABLE _aom_commit OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _aom_rc ERROR_QUIET)
    if(_aom_rc EQUAL 0 AND _aom_commit)
        set(AOM_VERSION_COMMIT ${_aom_commit})
    endif()
    execute_process(COMMAND ${GIT_EXECUTABLE} -C ${CMAKE_SOURCE_DIR} describe --tags --exact-match --match "v[0-9]*" HEAD
        OUTPUT_QUIET ERROR_QUIET RESULT_VARIABLE _aom_rc)
    if(_aom_rc EQUAL 0)
        set(AOM_VERSION_AT_TAG TRUE)
    endif()
endif()
if(AOM_BUILD_KIND STREQUAL "release" OR (AOM_BUILD_KIND STREQUAL "auto" AND AOM_VERSION_AT_TAG))
    set(AOM_VERSION_STRING "Awakening of Mono ${AOM_VERSION_TAG}")
    set(_aom_credit "${AOM_VERSION_STRING}")
else()
    set(AOM_VERSION_STRING "Awakening of Mono ${AOM_VERSION_TAG}-dev.${AOM_VERSION_COMMITS}+${AOM_VERSION_COMMIT}")
    set(_aom_credit "AOM ${AOM_VERSION_TAG}-dev.${AOM_VERSION_COMMITS}+${AOM_VERSION_COMMIT}")
endif()
message(STATUS "Version: ${AOM_VERSION_STRING}")
# The title menu's bottom line. The copyright sign is written as its UTF-8 bytes in C escapes, so no compiler's source
# charset matters.
set(AOM_TITLE_CREDIT "${_aom_credit} by Cylfox | \\xC2\\xA9 2005 SCEI")
# The ways to GitHub in the game (crash_report_backend.h) and the updater (update_backend.cpp): only a build configured as an official release, since a
# self-built copy of a v* tag is a release version too.
if(AOM_BUILD_KIND STREQUAL "release")
    target_compile_definitions(awakening_of_mono PRIVATE AOM_GITHUB_REPORTS=1 AOM_OFFICIAL_RELEASE=1)
else()
    target_compile_definitions(awakening_of_mono PRIVATE AOM_GITHUB_REPORTS=0 AOM_OFFICIAL_RELEASE=0)
endif()
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/aom_version.h
    CONTENT "#pragma once\n#define AOM_VERSION_STRING \"${AOM_VERSION_STRING}\"\n#define AOM_VERSION_TAG \"${AOM_VERSION_TAG}\"\n#define AOM_VERSION_COMMITS ${AOM_VERSION_COMMITS}\n#define AOM_VERSION_COMMIT \"${AOM_VERSION_COMMIT}\"\n#define AOM_TITLE_CREDIT \"${AOM_TITLE_CREDIT}\"\n")
target_include_directories(awakening_of_mono PRIVATE ${CMAKE_BINARY_DIR}/generated)
# assets/text/ beside the exe: the fonts, their OFL notices and the sealed string packs, refreshed on every build.
add_custom_target(aom_text_folder
    COMMAND ${CMAKE_COMMAND} -E rm -f ${AOM_TEXT_STALE}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${AOM_TEXT_DEPS}/text ${CMAKE_SOURCE_DIR}/tools/data/text
        $<TARGET_FILE_DIR:awakening_of_mono>/assets/text)
add_dependencies(awakening_of_mono aom_text_folder)
add_custom_target(aom_texture_packs_folder
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:awakening_of_mono>/texture_packs)
add_dependencies(awakening_of_mono aom_texture_packs_folder)
# assets/voices/mono/ beside the exe: a voice patch the character cache applies (character_voice_backend.h),
# refreshed on every build. None ships yet, so Mono keeps Wander's voice.
if(EXISTS ${CMAKE_SOURCE_DIR}/tools/data/mono_voice)
    add_custom_target(aom_mono_voice_folder
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/tools/data/mono_voice
            $<TARGET_FILE_DIR:awakening_of_mono>/assets/voices/mono)
    add_dependencies(awakening_of_mono aom_mono_voice_folder)
endif()
# assets/gameover/ beside the exe: the encrypted game-over images (src/kernel/io/gameover_pack_backend.h), refreshed on
# every build. The packages ship them.
if(EXISTS ${CMAKE_SOURCE_DIR}/tools/data/gameover/index.json)
    add_custom_target(aom_gameover_folder
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/tools/data/gameover
            $<TARGET_FILE_DIR:awakening_of_mono>/assets/gameover)
    add_dependencies(awakening_of_mono aom_gameover_folder)
endif()

# assets/map/ beside the exe: the map's art by Sad Origami (src/manager/sprite/map_art_backend.h), refreshed on every
# build.
add_custom_target(aom_map_folder
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/tools/data/map
        $<TARGET_FILE_DIR:awakening_of_mono>/assets/map)
add_dependencies(awakening_of_mono aom_map_folder)

# assets/title/ beside the exe: the Japanese title logo (src/manager/sprite/title_logo_backend.h), refreshed on every
# build.
add_custom_target(aom_title_folder
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/tools/data/title
        $<TARGET_FILE_DIR:awakening_of_mono>/assets/title)
add_dependencies(awakening_of_mono aom_title_folder)

# assets/achievements/ beside the exe: the coins the achievements popup and page draw, refreshed on every build.
add_custom_target(aom_achievements_folder
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/tools/data/achievements
        $<TARGET_FILE_DIR:awakening_of_mono>/assets/achievements)
add_dependencies(awakening_of_mono aom_achievements_folder)

# assets/licenses/ beside the exe: the licence text of every third-party part of this build's programs, out of the pinned
# sources, and THIRD_PARTY_NOTICES.txt naming each with its licence and where its source is (the MPL and the GPL ask for
# that). A part added to the link gets a line here. Refreshed on every build.
set(AOM_LICENSES_DIR ${CMAKE_BINARY_DIR}/_deps/aom_licenses)
file(MAKE_DIRECTORY ${AOM_LICENSES_DIR})
set(AOM_NOTICES "Awakening of Mono contains the following third-party software. Each entry: name, licence, source, and the\nfile in this folder with its licence text.\n\n")
function(aom_notice name licence url file)
    set(AOM_NOTICES "${AOM_NOTICES}${name}\n    ${licence}\n    ${url}\n    ${file}\n\n" PARENT_SCOPE)
endfunction()
# aom_licence(<id> <name> <licence> <url> <file>): a licence file, copied as it is.
macro(aom_licence id name licence url file)
    configure_file("${file}" ${AOM_LICENSES_DIR}/LICENSE-${id}.txt COPYONLY)
    aom_notice("${name}" "${licence}" "${url}" LICENSE-${id}.txt)
endmacro()
# aom_licence_in(... <file> <first> <end>): the notice inside a source file, from <first> up to <end> (empty: to the end
# of the file), without its comment marks.
macro(aom_licence_in id name licence url file first end)
    file(READ "${file}" _aom_text)
    string(FIND "${_aom_text}" "${first}" _aom_at)
    if(_aom_at LESS 0)
        message(FATAL_ERROR "${file} has no notice to ship (${first})")
    endif()
    string(SUBSTRING "${_aom_text}" ${_aom_at} -1 _aom_text)
    if(NOT "${end}" STREQUAL "")
        string(FIND "${_aom_text}" "${end}" _aom_at)
        if(_aom_at LESS 0)
            message(FATAL_ERROR "${file}: the notice's end is not found (${end})")
        endif()
        string(SUBSTRING "${_aom_text}" 0 ${_aom_at} _aom_text)
    endif()
    string(REGEX REPLACE "(^|\n)[ \t]*(//|\\*)[ \t]?" "\\1" _aom_text "${_aom_text}")
    string(STRIP "${_aom_text}" _aom_text)
    file(WRITE ${AOM_LICENSES_DIR}/LICENSE-${id}.txt "${name} (${url})\n\n${_aom_text}\n")
    aom_notice("${name}" "${licence}" "${url}" LICENSE-${id}.txt)
endmacro()
set(_aom_gh https://github.com)
set(_aom_bgfx3 ${BGFX_DIR}/3rdparty)
aom_licence(sdl2 "SDL 2.30.10" "zlib" ${_aom_gh}/libsdl-org/SDL ${SDL2_SOURCE_DIR}/LICENSE.txt)
aom_licence(hidapi "HIDAPI (in SDL)" "BSD-3-Clause" ${_aom_gh}/libsdl-org/SDL ${SDL2_SOURCE_DIR}/src/hidapi/LICENSE-bsd.txt)
aom_licence(yuv2rgb "yuv2rgb (in SDL)" "BSD-3-Clause" ${_aom_gh}/libsdl-org/SDL ${SDL2_SOURCE_DIR}/src/video/yuv2rgb/LICENSE)
aom_licence_in(fdlibm "fdlibm (in SDL)" "Sun Microsystems notice" ${_aom_gh}/libsdl-org/SDL
    ${SDL2_SOURCE_DIR}/src/libm/e_exp.c "Copyright (C) 1993 by Sun" " * ====")
aom_licence(bgfx "bgfx, bx and bimg" "BSD-2-Clause" ${_aom_gh}/bkaradzic/bgfx ${BGFX_DIR}/LICENSE)
aom_licence(tinystl "TinySTL (in bx)" "BSD-2-Clause" ${_aom_gh}/bkaradzic/bx ${BX_DIR}/include/tinystl/LICENSE)
aom_licence_in(renderdoc "RenderDoc in-application API (in bgfx)" "MIT" ${_aom_gh}/bkaradzic/bgfx
    ${_aom_bgfx3}/renderdoc/renderdoc_app.h "The MIT License (MIT)" " *****")
aom_licence_in(h264 "H264 parser by Turanszki Janos (in bgfx)" "MIT" ${_aom_gh}/bkaradzic/bgfx
    ${_aom_bgfx3}/h264/h264.h "Copyright(c)" "")
if(WIN32)
    aom_licence(directx_headers "DirectX-Headers (in bgfx)" "MIT" ${_aom_gh}/microsoft/DirectX-Headers
        ${_aom_bgfx3}/directx-headers/LICENSE)
endif()
aom_licence(astc_encoder "astcenc (in bimg)" "Apache-2.0" ${_aom_gh}/ARM-software/astc-encoder ${AOM_BIMG_3RDPARTY}/astc-encoder/LICENSE.txt)
aom_licence(dav1d "dav1d (in bimg)" "BSD-2-Clause" https://code.videolan.org/videolan/dav1d ${AOM_BIMG_3RDPARTY}/dav1d/LICENSE)
aom_licence(libavif "libavif, with libyuv and iccjpeg (in bimg)" "BSD-2-Clause, BSD-3-Clause, IJG" ${_aom_gh}/AOMediaCodec/libavif
    ${AOM_BIMG_3RDPARTY}/libavif/LICENSE)
aom_licence(lodepng "LodePNG (in bimg)" "zlib" ${_aom_gh}/lvandeve/lodepng ${AOM_BIMG_3RDPARTY}/lodepng/LICENSE)
aom_licence(simplewebp "simplewebp (in bimg)" "BSD-3-Clause" ${_aom_gh}/MikuAuahDark/simplewebp ${AOM_BIMG_3RDPARTY}/simplewebp/LICENSE.md)
aom_licence(tinyexr "TinyEXR (in bimg)" "BSD-3-Clause" ${_aom_gh}/syoyo/tinyexr ${AOM_BIMG_3RDPARTY}/tinyexr/LICENSE)
aom_licence_in(openexr "OpenEXR code in TinyEXR (in bimg)" "BSD-3-Clause" ${_aom_gh}/syoyo/tinyexr
    ${AOM_BIMG_3RDPARTY}/tinyexr/tinyexr.h "Copyright (c) 2002, Industrial Light" "//////")
aom_licence(miniz "miniz (in bimg)" "MIT" ${_aom_gh}/richgel999/miniz ${AOM_BIMG_3RDPARTY}/tinyexr/deps/miniz/LICENSE)
aom_licence(stb_image "stb_image and stb_truetype" "MIT or public domain" ${_aom_gh}/nothings/stb ${AOM_BIMG_3RDPARTY}/stb/LICENSE)
aom_licence(stb_vorbis "stb_vorbis" "MIT or public domain" ${_aom_gh}/nothings/stb ${AOM_STB_VORBIS_DIR}/LICENSE)
aom_licence(dr_mp3 "dr_mp3" "MIT-0 or public domain" ${_aom_gh}/mackron/dr_libs ${AOM_DR_MP3_DIR}/LICENSE)
aom_licence(xxhash "xxHash" "BSD-2-Clause" ${_aom_gh}/Cyan4973/xxHash ${AOM_XXHASH_DIR}/LICENSE)
aom_licence(imgui "Dear ImGui 1.91.8" "MIT" ${_aom_gh}/ocornut/imgui ${imgui_SOURCE_DIR}/LICENSE.txt)
# Lua's notice is the one at the end of lua.h; it ships no licence file.
aom_licence_in(lua "Lua 5.4.8" "MIT" https://www.lua.org ${lua_SOURCE_DIR}/lua.h "* Copyright (C)" "****")
aom_licence(sol2 "sol2 3.3.1" "MIT" ${_aom_gh}/ThePhD/sol2 ${sol2_SOURCE_DIR}/LICENSE.txt)
aom_licence(libdatachannel "libdatachannel 0.24.6" "MPL-2.0" ${_aom_gh}/paullouisageneau/libdatachannel/tree/v0.24.6
    ${libdatachannel_SOURCE_DIR}/LICENSE)
aom_licence(libjuice "libjuice, at the commit libdatachannel 0.24.6 names" "MPL-2.0" ${_aom_gh}/paullouisageneau/libjuice
    ${libdatachannel_SOURCE_DIR}/deps/libjuice/LICENSE)
aom_licence(usrsctp "usrsctp" "BSD-3-Clause" ${_aom_gh}/sctplab/usrsctp ${libdatachannel_SOURCE_DIR}/deps/usrsctp/LICENSE.md)
aom_licence(plog "plog" "MIT" ${_aom_gh}/SergiusTheBest/plog ${libdatachannel_SOURCE_DIR}/deps/plog/LICENSE)
aom_licence(mbedtls "Mbed TLS 3.6.7, with Everest and p256-m" "Apache-2.0 or GPL-2.0-or-later" ${_aom_gh}/Mbed-TLS/mbedtls
    ${mbedtls_SOURCE_DIR}/LICENSE)
aom_licence(xbrz "xBRZ 1.9, Copyright (C) Zenju" "GPL-3.0" https://sourceforge.net/projects/xbrz/ ${CMAKE_SOURCE_DIR}/third_party/xbrz/License.txt)
aom_licence(monocypher "Monocypher 4.0.2" "BSD-2-Clause or CC0-1.0" https://monocypher.org
    ${CMAKE_SOURCE_DIR}/third_party/monocypher/LICENCE.md)
aom_licence_in(7zip "7-Zip 26.06: LZMA, XZ and PPMd decoders" "public domain" https://www.7-zip.org
    ${CMAKE_SOURCE_DIR}/third_party/7zip/lzma-sdk.txt "LZMA SDK is written and placed" "LZMA SDK Contents")
aom_licence(bzip2 "bzip2 1.0.8" "bzip2 licence (BSD style)" https://sourceware.org/bzip2/ ${CMAKE_SOURCE_DIR}/third_party/bzip2/LICENSE)
aom_licence(infback9 "infback9, of zlib 1.4" "zlib" ${_aom_gh}/madler/zlib ${CMAKE_SOURCE_DIR}/third_party/infback9/LICENSE)
aom_licence(zstd "Zstandard 1.6.0" "BSD-3-Clause" ${_aom_gh}/facebook/zstd ${CMAKE_SOURCE_DIR}/third_party/zstd/LICENSE)
aom_licence(smaa "SMAA" "MIT" ${_aom_gh}/iryoku/smaa ${CMAKE_SOURCE_DIR}/third_party/smaa/LICENSE.txt)
if(NOT MSVC)
    aom_licence(boost_context "Boost.Context 1.86.0" "BSL-1.0" https://www.boost.org
        ${CMAKE_SOURCE_DIR}/third_party/boost_context/LICENSE_1_0.txt)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        aom_licence(sse2neon "sse2neon 1.9.1" "MIT" ${_aom_gh}/DLTcollab/sse2neon ${CMAKE_SOURCE_DIR}/third_party/sse2neon/LICENSE)
    endif()
endif()
set(AOM_NOTICES "${AOM_NOTICES}Fonts: Almendra, Lato, Libertinus Sans, Macondo, M PLUS Rounded 1c, Sawarabi Gothic\n    SIL Open Font License 1.1\n    https://github.com/google/fonts\n    ../text/OFL-*.txt\n")
file(CONFIGURE OUTPUT ${AOM_LICENSES_DIR}/THIRD_PARTY_NOTICES.txt CONTENT "${AOM_NOTICES}" @ONLY)
add_custom_target(aom_licenses_folder
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${AOM_LICENSES_DIR} $<TARGET_FILE_DIR:awakening_of_mono>/assets/licenses)
add_dependencies(awakening_of_mono aom_licenses_folder)

# Host debug tools (src/debug/): ImGui panels, free-fly camera, pad script, mc save harness, log
# channels, NMO pose. OFF compiles all of it away (ImGui itself stays, for mods); ported code reaches it
# only through src/debug/debug_hooks_backend.h, whose hooks then expand to nothing.
option(AOM_DEBUG_TOOLS "Build the host debug tools in src/debug/" ON)
if(AOM_DEBUG_TOOLS)
    target_compile_definitions(awakening_of_mono PRIVATE AOM_DEBUG_TOOLS=1)
else()
    target_compile_definitions(awakening_of_mono PRIVATE AOM_DEBUG_TOOLS=0)
endif()

# --- Formerly optional dev gates, now UNCONDITIONAL -------------------------------
# These eight were CMake options nested two deep under AOM_PLAYER1 / AOM_FRONTEND_FIBERS,
# so the default build did not even COMPILE the front-end. They are the game's own
# flow, build_player1 already shipped them all ON, and a default build configured to
# match was verified green + clean-running before this collapse.
# The eight retired gates need NO compile definition: all 145 preprocessor regions that
# consumed them are folded away, so what is unconditional now is the CODE. Several still
# exist as RUNTIME getenv gates -- a separate layer, reduced separately.
# Link-frontier TUs these gates used to add conditionally (each exactly once).
target_sources(awakening_of_mono PRIVATE src/gamecore/character/debug_control.cpp)
target_sources(awakening_of_mono PRIVATE src/link/bridges/charactrl_wire_bridge.cpp)
target_sources(awakening_of_mono PRIVATE src/link/bridges/collision_subtask_wire.cpp)
target_sources(awakening_of_mono PRIVATE src/manager/geometry/target_local_dir.cpp)
target_sources(awakening_of_mono PRIVATE src/gamecore/demo/demo_wire.cpp)
target_sources(awakening_of_mono PRIVATE src/manager/demo/init_lws_demo_orient.cpp)
target_sources(awakening_of_mono PRIVATE src/gamecore/gameflow/st_opflow_emit_wire.cpp)

# AOM_TITLEMENU_BODY: RETIRED 2026-08-14 — the #if gates were collapsed (titlemenu_re.h +
# host_entry_frontend_scene_flow.h compile the body unconditionally).  History: the gate was
# created for a link frontier that never existed (proven 2026-08-13, 3b4f066a2), then kept OFF
# for a runtime fault whose two causes were fixed (work-block model e0e200192/ab5fb559e; p5
# pointer db87a0cbe; flag-ON verified ExitCode 0, output identical after address normalization).
# A stale CMakeCache entry in an old build dir is inert — nothing reads the define anymore.
# AOM_DYN_SUBTREE (the deep type-9 chara-geometry closure, milestone e04804d1) was made
# UNCONDITIONAL at "THE FLIP" (2026-06-11) and its patch is now fully INTEGRATED: the
# #ifdef gate was collapsed 2026-07-22 (the always-taken body is unconditional; the flag
# is gone). The runtime SCRSimpleExecCharaGeometry path + landing_status/rootdyn/
# skin-deform/character-collision chains run for real in both build configs.
# leg-8 wave-4 (script-VM player1 activation): AOM_PLAYER1 compile-gate. Default
# OFF so the shipping build stays byte-green; turn on with -DAOM_PLAYER1=ON to
# pull the 5 player-loop reference headers into the TU and route nico_playerstart's
# tail into hostEntry_nico_player1 (runtime still gated by getenv("AOM_PLAYER1")).
# Gate-ON still has a documented residual LNK2019 frontier (the deep-cascade fns
# not yet RE'd).
# LEG-2 sprite-menu activation: AOM_FRONTEND_FIBERS compile-gate. Default OFF so the shipping
# (default) build stays byte-green; turn ON with -DAOM_FRONTEND_FIBERS=ON to ODR-use the
# bootmccheck / bootscelogo sprite-menu UPDATE bodies (st_mc_boot_chk.h) inside the dispatched
# AOM_FRONTEND boot-scene fibers (initgcchartest.h aom_hostEntry_bootmccheck/_bootscelogo).
# The runtime feature stays getenv("AOM_FRONTEND")-gated; this is a LINK-FRONTIER activation
# flag (the SM bodies + the type-33 create path).  build_player1 turns it ON.
if(MSVC)
    # The target has several .cpp files MSBuild compiles in parallel; /FS lets
    # them share one PDB without C1041 write-contention.
    target_compile_options(awakening_of_mono PRIVATE /FS)
    # main.cpp's TU exceeds the default COFF section limit (C1128).
    target_compile_options(awakening_of_mono PRIVATE /bigobj)
endif()
# MSVC PGO of the game exe (AOM_PGO above): GEN links the instrumented exe, whose runs leave .pgc counts beside it; USE
# links against AOM_PGO_PGD, the profile those counts were merged into. Both define AOM_PGO_BUILD, which keeps one
# function clear of an MSVC size-optimization miscompile;
# tools/check_saved_register_spills.py must report 0 on the result. Clang GEN defines AOM_PGO_GEN: the Android app
# process outlives SDL_main, so the instrumented library writes its profile at shutdown itself.
if(MSVC AND AOM_LTO AND AOM_PGO STREQUAL "GEN")
    target_compile_definitions(awakening_of_mono PRIVATE AOM_PGO_BUILD=1)
    target_link_options(awakening_of_mono PRIVATE "$<${_aom_lto_cfg}:/GENPROFILE>")
elseif(MSVC AND AOM_LTO AND AOM_PGO STREQUAL "USE")
    if(NOT EXISTS "${AOM_PGO_PGD}")
        message(FATAL_ERROR "AOM_PGO=USE needs AOM_PGO_PGD, the merged .pgd (tools/build_pgo.sh)")
    endif()
    target_compile_definitions(awakening_of_mono PRIVATE AOM_PGO_BUILD=1)
    target_link_options(awakening_of_mono PRIVATE "$<${_aom_lto_cfg}:/USEPROFILE:PGD=${AOM_PGO_PGD}>")
elseif(NOT MSVC AND AOM_PGO STREQUAL "GEN")
    target_compile_definitions(awakening_of_mono PRIVATE AOM_PGO_GEN=1)
elseif(MSVC AND NOT AOM_PGO STREQUAL "OFF")
    message(FATAL_ERROR "AOM_PGO=${AOM_PGO} with MSVC needs AOM_LTO=ON")
endif()
if(WIN32)
    set_target_properties(awakening_of_mono PROPERTIES WIN32_EXECUTABLE FALSE)
    target_sources(awakening_of_mono PRIVATE src/kernel/platform/app_icon_backend.rc
        src/kernel/platform/windows_dpi_backend.manifest)
else()
    # The window icon (src/kernel/platform/app_icon_backend.h): the .ico's 256 px PNG as a byte array.
    set(_aom_icon_png ${CMAKE_CURRENT_SOURCE_DIR}/tools/data/app_icon/awakening_of_mono.png)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_aom_icon_png})
    file(READ ${_aom_icon_png} _aom_icon_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _aom_icon_bytes "${_aom_icon_hex}")
    file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/aom_app_icon_png.h
        CONTENT "#pragma once\nstatic const unsigned char kAomAppIconPng[] = {${_aom_icon_bytes}};\n")
endif()

# Mods: every C++ file of the game sees AOM_MOD_HOOK, the line that lets a mod hook a function and game.call reach it.
# AOM_MOD_HOOKS=OFF is for developers only, to measure what the lines cost: mods then load without hooks or game.call,
# and tools/check_release_build.sh and the packaging scripts refuse such a build.
option(AOM_MOD_HOOKS "Compile the mod hook lines in (OFF: a developer's measurement build, never shipped)" ON)
set(AOM_MOD_HOOK_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/platform/mod_hook_backend.h)
if(MSVC)
    target_compile_options(awakening_of_mono PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/FI${AOM_MOD_HOOK_HEADER}>)
else()
    target_compile_options(awakening_of_mono PRIVATE "SHELL:-include ${AOM_MOD_HOOK_HEADER}")
endif()
target_sources(awakening_of_mono PRIVATE src/kernel/platform/mod_hook_lua_backend.cpp)
target_compile_definitions(awakening_of_mono PRIVATE AOM_MOD_HOOKS=$<BOOL:${AOM_MOD_HOOKS}>)

# A Release crash report names its frames from the PDB beside the exe, which a package has to ship. Without the /OPT
# options /DEBUG would turn off what a Release link does. /OPT:ICF stays off: it merges functions with the same code, and a
# frame then takes the name of any of them. /PDBALTPATH keeps the build machine's path out of the exe.
if(MSVC)
    target_compile_options(awakening_of_mono PRIVATE $<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:C,CXX>>:/Zi>)
    target_link_options(awakening_of_mono PRIVATE
        "$<$<CONFIG:Release>:/DEBUG;/INCREMENTAL:NO;/OPT:REF;/OPT:NOICF;/PDBALTPATH:awakening_of_mono.pdb>"
        "$<$<AND:$<CONFIG:RelWithDebInfo>,$<BOOL:${AOM_TRIM_PATHS}>>:/PDBALTPATH:awakening_of_mono.pdb>")
else()
    # Functions and lines, all a crash address needs. The full debug info of main.cpp, the game's one big unit, takes
    # Clang over 9 GB of memory at -O3.
    target_compile_options(awakening_of_mono PRIVATE
        $<$<AND:$<OR:$<BOOL:${ANDROID}>,$<CONFIG:RelWithDebInfo>>,$<NOT:$<CONFIG:Debug>>,$<COMPILE_LANGUAGE:C,CXX>>:-gline-tables-only>)
endif()

# Test executable — KERNEL subsystem tests (the kernel headers reach pad.h and render_backend.h)
add_executable(test_kernel tests/test_kernel.cpp src/kernel/memory/ps2_memory.cpp src/kernel/memory/ios_malloc.cpp
    src/kernel/debug/crash_handler.cpp src/kernel/debug/crash_report_writer.cpp src/kernel/platform/mod_lua_backend.cpp src/kernel/platform/mod_data_lua_backend.cpp
    src/kernel/platform/mod_hook_lua_backend.cpp src/kernel/platform/mod_colossus_lua_backend.cpp
    src/kernel/platform/mod_arena_lua_backend.cpp src/kernel/platform/mod_ambient_lua_backend.cpp
    src/kernel/platform/mod_water_lua_backend.cpp src/kernel/platform/mod_interface_lua_backend.cpp
    src/kernel/platform/mod_cutscene_lua_backend.cpp src/kernel/platform/mod_wildlife_lua_backend.cpp
    src/kernel/platform/mod_player_lua_backend.cpp src/kernel/platform/mod_ball_lua_backend.cpp
    src/kernel/platform/mod_photo_lua_backend.cpp src/kernel/platform/zip_unpack_backend.cpp
    src/kernel/platform/zip_methods_backend.cpp
    src/kernel/render/imgui_bgfx_backend.cpp)
target_compile_definitions(test_kernel PRIVATE _CRT_SECURE_NO_WARNINGS AOM_LUAI_MAXCCALLS=${AOM_LUAI_MAXCCALLS}
    AOM_TEST_MODS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/mods" AOM_MOD_HOOKS=1)
target_link_libraries(test_kernel PRIVATE SDL2::SDL2-static SDL2::SDL2main bgfx bx bimg imgui_lib sol2_lib monocypher
    zip_codecs)
target_include_directories(test_kernel PRIVATE ${CMAKE_BINARY_DIR}/generated ${AOM_MINIZ_DIR} ${AOM_BIMG_3RDPARTY}
    ${AOM_XXHASH_DIR})
if(MSVC)
    target_compile_options(test_kernel PRIVATE /FI${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mod_hook_off.h)
else()
    target_compile_options(test_kernel PRIVATE "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mod_hook_off.h")
endif()
if(MSVC)
    # Lua is C and raises errors by longjmp, which MSVC unwinds like an exception. Under /EHsc the C++ functions
    # Lua calls assume lua_error cannot throw, and a Lua error leaving one fast-fails (0xC0000409).
    set_source_files_properties(src/kernel/platform/mod_lua_backend.cpp src/kernel/platform/mod_data_lua_backend.cpp
        src/kernel/platform/mod_hook_lua_backend.cpp src/kernel/platform/mod_colossus_lua_backend.cpp
        src/kernel/platform/mod_arena_lua_backend.cpp src/kernel/platform/mod_ambient_lua_backend.cpp
        src/kernel/platform/mod_water_lua_backend.cpp src/kernel/platform/mod_interface_lua_backend.cpp
        src/kernel/platform/mod_cutscene_lua_backend.cpp src/kernel/platform/mod_wildlife_lua_backend.cpp
        src/kernel/platform/mod_player_lua_backend.cpp src/kernel/platform/mod_photo_lua_backend.cpp
        src/kernel/platform/mod_ball_lua_backend.cpp
        PROPERTIES COMPILE_OPTIONS "/EHs")
endif()

# Synthetic DMA/VIF/GIF packets through the host GS interpreter (no SDL/bgfx)
# The network layer alone: codec, transport and session self-test, no game (exit 0 on a pass).
add_executable(test_net tests/test_net.cpp ${AOM_NET_SOURCES})
target_link_libraries(test_net PRIVATE LibDataChannel::LibDataChannelStatic)

add_executable(test_crash_report tests/test_crash_report.cpp src/kernel/debug/crash_report_writer.cpp)
add_executable(test_freeze_watch tests/test_freeze_watch.cpp src/kernel/debug/crash_handler.cpp
    src/kernel/debug/crash_report_writer.cpp src/kernel/debug/freeze_watch.cpp)
target_link_libraries(test_freeze_watch PRIVATE SDL2::SDL2-static)

add_executable(test_gif_interp tests/test_gif_interp.cpp)

# The menus' pointer on display frames that run no game pass
add_executable(test_menu_mouse tests/test_menu_mouse.cpp)
target_link_libraries(test_menu_mouse PRIVATE SDL2::SDL2-static)
target_compile_definitions(test_menu_mouse PRIVATE SDL_MAIN_HANDLED)

# The window's size and place on a scaled desktop
add_executable(test_window_scale tests/test_window_scale.cpp)
target_link_libraries(test_window_scale PRIVATE SDL2::SDL2-static)
target_compile_definitions(test_window_scale PRIVATE SDL_MAIN_HANDLED)
if(WIN32)
    target_sources(test_window_scale PRIVATE src/kernel/platform/windows_dpi_backend.manifest)
endif()

# When and how often pictures are drawn between the full rate and one a tick
add_executable(test_blend_pace tests/test_blend_pace.cpp)

# When a machine too slow for match or unlimited runs as with 60
add_executable(test_catch_up tests/test_catch_up.cpp)

# Which SDL driver takes which pad on Windows, with the system's answers faked (no pad needed)
if(WIN32)
    add_executable(test_windows_pads tests/test_windows_pads.cpp)
    target_link_libraries(test_windows_pads PRIVATE SDL2::SDL2-static dxguid runtimeobject)
    target_compile_definitions(test_windows_pads PRIVATE SDL_MAIN_HANDLED)
endif()

# The NICO.DAT virtual disc (split retail parts, single-file preview) against direct file reads
add_executable(test_nico_disc tests/test_nico_disc.cpp)
# data_location_backend.h, reached through the disc reader, calls SDL.
target_link_libraries(test_nico_disc PRIVATE SDL2::SDL2-static)
# The test's own main(), which SDL's header would rename.
target_compile_definitions(test_nico_disc PRIVATE SDL_MAIN_HANDLED)

# The disc's read-ahead worker against a made-up disc
add_executable(test_disc_read_ahead tests/test_disc_read_ahead.cpp)

# The VU0 / COP1 lane core against the scalar core it replaced (bit identity)
add_executable(test_vu0_simd tests/test_vu0_simd.cpp)

# The PCSX2 texture-replacement key of every NTO2 in the retail archives (oracle: tools/hash_pcsx2_texture.py)
add_executable(test_texpack_key tests/test_texpack_key.cpp)
target_include_directories(test_texpack_key PRIVATE ${AOM_XXHASH_DIR})

# The GitHub addresses the game opens (tests/issue_url_roundtrip.test.js takes them through the issue Action's script)
add_executable(test_issue_url tests/test_issue_url.cpp)

# The updater: signature, versions, archives, the swap and a full run against tests/update_test.py. The second one is
# built as an official release, in which the environment changes nothing. The first is its own test package's program.
foreach(_aom_update test_update test_update_release)
    add_executable(${_aom_update} tests/test_update.cpp ${AOM_UPDATE_SOURCES} src/kernel/platform/zip_unpack_backend.cpp
        src/kernel/platform/zip_methods_backend.cpp)
    target_link_libraries(${_aom_update} PRIVATE SDL2::SDL2-static monocypher zip_codecs MbedTLS::MbedTLS)
    target_include_directories(${_aom_update} PRIVATE ${AOM_BIMG_3RDPARTY} ${CMAKE_BINARY_DIR}/generated)
    target_compile_definitions(${_aom_update} PRIVATE SDL_MAIN_HANDLED)
endforeach()
target_compile_definitions(test_update_release PRIVATE AOM_OFFICIAL_RELEASE=1)

# The game-over image pack: what tools/build_gameover_pack.py --test-vectors encrypts, decrypted here
add_executable(test_gameover_pack tests/test_gameover_pack.cpp)
target_link_libraries(test_gameover_pack PRIVATE monocypher)

# The sealed text packs, opened with a disc folder's bytes
add_executable(test_text_pack tests/test_text_pack.cpp)
target_link_libraries(test_text_pack PRIVATE monocypher)

# The module data out of a disc folder's KERNEL.XFF, GAMECORE.XFF and MANAGER.XFF
add_executable(test_module_data tests/test_module_data.cpp)
target_link_libraries(test_module_data PRIVATE monocypher)

# texture_upscale_backend.h on decoded NTO2 files: before/after PNGs, alpha-set and chain checks, timings
add_executable(upscale_texture_sample tools/upscale_texture_sample.cpp)
target_link_libraries(upscale_texture_sample PRIVATE xbrz bimg bx)

# Disc ADPCM (BGM stream, SE bank) and a PCM self-check through the SPU2 host mixer to WAV
add_executable(render_spu2_wav tests/render_spu2_wav.cpp)
target_link_libraries(render_spu2_wav PRIVATE SDL2::SDL2-static)

# The crash handler names frames with dladdr from the dynamic symbol table.
if(NOT MSVC)
    foreach(_aom_target awakening_of_mono test_kernel test_freeze_watch)
        if(TARGET ${_aom_target})
            target_link_options(${_aom_target} PRIVATE -rdynamic)
            target_link_libraries(${_aom_target} PRIVATE ${CMAKE_DL_LIBS} Threads::Threads boost_fcontext)
        endif()
    endforeach()
endif()
