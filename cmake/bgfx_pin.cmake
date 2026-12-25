# The one bgfx pin, shared by the game (CMakeLists.txt) and the shader compiler (tools/shaderc/CMakeLists.txt),
# so the committed shader headers are always compiled against the bgfx the game links.
# Pinned 2026-06-17: bgfx.cmake master drifted (bgfx/include/bgfx/platform.h moved/removed on newer master),
# breaking fresh-checkout builds. a1fa3cd is the last known-good commit both build/ and build_player1/ are cached at.
FetchContent_Declare(
    bgfx
    GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
    GIT_TAG a1fa3cd968008fc4dcacbc7c6682a7df7efb6261
    GIT_SHALLOW TRUE
)
