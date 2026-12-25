if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^22[.]")
    message(FATAL_ERROR "The macOS arm64 memory backend requires LLVM 22 clang++. See tools/macos/universal.sh.")
endif()
get_filename_component(llvm_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(llvm_root "${llvm_bin}" DIRECTORY)
add_library(aom_address MODULE tools/macos/address_backend.cpp)
target_include_directories(aom_address SYSTEM PRIVATE "${llvm_root}/include")
target_compile_options(aom_address PRIVATE -fno-rtti -fno-exceptions)
target_link_libraries(aom_address PRIVATE "${llvm_root}/lib/libLLVM-22.dylib")
# LLVM libc++ must see the full float.h before the SDK asks for just infinity and NaN.
foreach(target bgfx awakening_of_mono test_kernel)
    target_compile_options(${target} BEFORE PRIVATE "SHELL:-include '${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/platform/compat/apple/float_backend.h'")
endforeach()
foreach(target awakening_of_mono test_kernel)
    add_dependencies(${target} aom_address)
    target_compile_options(${target} PRIVATE "-fpass-plugin=$<TARGET_FILE:aom_address>")
    target_compile_definitions(${target} PRIVATE AOM_MAC_HIGH_RAM)
    get_target_property(sources ${target} SOURCES)
    set_property(SOURCE ${sources} APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_SHARED_MODULE_PREFIX}aom_address${CMAKE_SHARED_MODULE_SUFFIX}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/macos/address_backend.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/memory/macos_address_backend.h")
endforeach()
