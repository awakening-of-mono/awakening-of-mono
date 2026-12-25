# The shader compiler tools/build_shader.sh uses: bgfx's shaderc at the game's bgfx pin (cmake/bgfx_pin.cmake),
# with tools/patches/bgfx_shaderc_conservative_depth.patch applied. A separate project, so the game's configure
# never builds bgfx's tools. From the repository root:
#   cmake -S tools/shaderc -B build_shaderc
#   cmake --build build_shaderc --config Release --target shaderc
# Output: build_shaderc/bin/shaderc(.exe). -DFETCHCONTENT_SOURCE_DIR_BGFX=<bgfx.cmake checkout> reuses a downloaded
# bgfx; the patch goes to a copy of shaderc.cpp in the build dir, never to that checkout.
cmake_minimum_required(VERSION 3.20)
project(aom_shaderc C CXX)

include(FetchContent)

set(BGFX_BUILD_TOOLS ON CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BGFX_INSTALL OFF CACHE BOOL "" FORCE)
include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/bgfx_pin.cmake)
FetchContent_MakeAvailable(bgfx)

set(AOM_SHADERC_PATCH "${CMAKE_CURRENT_SOURCE_DIR}/../patches/bgfx_shaderc_conservative_depth.patch")
get_filename_component(AOM_SHADERC_PATCH "${AOM_SHADERC_PATCH}" ABSOLUTE)
set(AOM_SHADERC_COPY "${CMAKE_BINARY_DIR}/shaderc_patched")
set(AOM_SHADERC_CPP "${AOM_SHADERC_COPY}/bgfx/tools/shaderc/shaderc.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${AOM_SHADERC_PATCH}"
                                                               "${BGFX_DIR}/tools/shaderc/shaderc.cpp")
file(SHA256 "${AOM_SHADERC_PATCH}" AOM_SHADERC_PATCH_HASH)
file(SHA256 "${BGFX_DIR}/tools/shaderc/shaderc.cpp" AOM_SHADERC_SRC_HASH)
set(AOM_SHADERC_STAMP "${AOM_SHADERC_SRC_HASH}|${AOM_SHADERC_PATCH_HASH}")
set(AOM_SHADERC_HAVE "")
if(EXISTS "${AOM_SHADERC_COPY}/stamp.txt")
    file(READ "${AOM_SHADERC_COPY}/stamp.txt" AOM_SHADERC_HAVE)
endif()
if(NOT AOM_SHADERC_HAVE STREQUAL AOM_SHADERC_STAMP)
    find_package(Git REQUIRED)
    file(REMOVE_RECURSE "${AOM_SHADERC_COPY}")
    file(COPY "${BGFX_DIR}/tools/shaderc/shaderc.cpp" DESTINATION "${AOM_SHADERC_COPY}/bgfx/tools/shaderc")
    # The ceiling keeps git from treating the copy as part of an enclosing repository, where it would skip the
    # patch's paths without an error.
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_BINARY_DIR}"
                "${GIT_EXECUTABLE}" apply --ignore-whitespace "${AOM_SHADERC_PATCH}"
        WORKING_DIRECTORY "${AOM_SHADERC_COPY}"
        RESULT_VARIABLE AOM_SHADERC_PATCH_RC
        ERROR_VARIABLE AOM_SHADERC_PATCH_ERR)
    file(READ "${AOM_SHADERC_CPP}" AOM_SHADERC_TEXT)
    string(FIND "${AOM_SHADERC_TEXT}" "SV_DepthGreaterEqual" AOM_SHADERC_PATCHED)
    if(NOT AOM_SHADERC_PATCH_RC EQUAL 0 OR AOM_SHADERC_PATCHED EQUAL -1)
        message(FATAL_ERROR "shaderc patch ${AOM_SHADERC_PATCH} did not apply: ${AOM_SHADERC_PATCH_ERR}")
    endif()
    file(WRITE "${AOM_SHADERC_COPY}/stamp.txt" "${AOM_SHADERC_STAMP}")
endif()

# The patched copy replaces shaderc.cpp; its "shaderc.h" still resolves to bgfx's tools/shaderc.
get_target_property(AOM_SHADERC_SOURCES_IN shaderc SOURCES)
set(AOM_SHADERC_SOURCES "")
foreach(AOM_SHADERC_SRC IN LISTS AOM_SHADERC_SOURCES_IN)
    if(AOM_SHADERC_SRC STREQUAL "${BGFX_DIR}/tools/shaderc/shaderc.cpp")
        set(AOM_SHADERC_SRC "${AOM_SHADERC_CPP}")
    endif()
    list(APPEND AOM_SHADERC_SOURCES "${AOM_SHADERC_SRC}")
endforeach()
if(NOT "${AOM_SHADERC_CPP}" IN_LIST AOM_SHADERC_SOURCES)
    message(FATAL_ERROR "shaderc target has no ${BGFX_DIR}/tools/shaderc/shaderc.cpp to replace")
endif()
set_property(TARGET shaderc PROPERTY SOURCES ${AOM_SHADERC_SOURCES})
target_include_directories(shaderc PRIVATE "${BGFX_DIR}/tools/shaderc")
# $<0:> keeps a multi-config generator from adding a Release/ subfolder.
set_target_properties(shaderc PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
