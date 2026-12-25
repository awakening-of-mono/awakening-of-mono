set(AOM_SHADERC "" CACHE FILEPATH "Host shaderc built from tools/shaderc")
if(NOT AOM_SHADERC)
    set(host_build "${CMAKE_BINARY_DIR}/shaderc")
    set(AOM_SHADERC "${host_build}/bin/shaderc")
    add_custom_command(OUTPUT "${AOM_SHADERC}"
        COMMAND ${CMAKE_COMMAND} -S "${CMAKE_SOURCE_DIR}/tools/shaderc" -B "${host_build}"
            -DCMAKE_BUILD_TYPE=Release "-DFETCHCONTENT_SOURCE_DIR_BGFX=${bgfx_SOURCE_DIR}"
        COMMAND ${CMAKE_COMMAND} --build "${host_build}" --config Release --target shaderc --parallel 8
        DEPENDS tools/shaderc/CMakeLists.txt tools/patches/bgfx_shaderc_conservative_depth.patch cmake/bgfx_pin.cmake
        VERBATIM)
endif()

set(shader_dir "${CMAKE_SOURCE_DIR}/src/shaders")
set(metal_dir "${CMAKE_BINARY_DIR}/metal")
file(MAKE_DIRECTORY "${metal_dir}")
file(GLOB shader_includes CONFIGURE_DEPENDS "${shader_dir}/*.sh" "${CMAKE_SOURCE_DIR}/third_party/smaa/*.h")
file(STRINGS "${shader_dir}/embedded_shaders.h" embedded REGEX "^#include .*spirv[.]h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_dir}/embedded_shaders.h")
set(headers "")
set(entries "")
foreach(line IN LISTS embedded)
    string(REGEX REPLACE ".*compiled/([a-z0-9_]+)[.]spirv.*" "\\1" name "${line}")
    set(spirv "${shader_dir}/compiled/${name}.spirv.h")
    file(STRINGS "${spirv}" provenance LIMIT_COUNT 1)
    string(REGEX MATCH "varyingdef ([a-z_]+[.]def[.]sc|varying[.]def[.]sc)" match "${provenance}")
    if(NOT match)
        message(FATAL_ERROR "Missing varying definition for ${name}")
    endif()
    set(varying "${shader_dir}/${CMAKE_MATCH_1}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${spirv}")
    if(name MATCHES "^vs_")
        set(stage vertex)
    else()
        set(stage fragment)
    endif()
    set(output "${metal_dir}/${name}.metal.h")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${AOM_SHADERC}" -f "${name}.sc" -o "${output}" --type ${stage} --platform osx -p metal24-14
            --bin2c "${name}_metal" -i "${BGFX_DIR}/src" -i "${CMAKE_SOURCE_DIR}/third_party/smaa" --varyingdef "${varying}"
        DEPENDS "${AOM_SHADERC}" "${shader_dir}/${name}.sc" "${varying}" ${shader_includes} "${BGFX_DIR}/src/bgfx_shader.sh"
        WORKING_DIRECTORY "${shader_dir}" VERBATIM)
    list(APPEND metal_outputs "${output}")
    string(APPEND headers "#include \"compiled/${name}.spirv.h\"\n#include \"${name}.metal.h\"\n")
    string(APPEND entries "    {${name}_spirv, sizeof(${name}_spirv), ${name}_metal, sizeof(${name}_metal)},\n")
endforeach()
file(GENERATE OUTPUT "${metal_dir}/metal_headers.inc" CONTENT "${headers}")
file(GENERATE OUTPUT "${metal_dir}/metal_entries.inc" CONTENT "${entries}")
add_library(aom_metal STATIC src/shaders/metal_backend.cpp ${metal_outputs})
target_include_directories(aom_metal PRIVATE "${metal_dir}" "${shader_dir}")
target_link_libraries(aom_metal PRIVATE bgfx)
target_link_libraries(awakening_of_mono PRIVATE aom_metal)
target_link_libraries(test_kernel PRIVATE aom_metal)
