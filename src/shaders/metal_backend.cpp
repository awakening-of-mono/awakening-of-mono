#include <bgfx/bgfx.h>
#include <cstdlib>
#include <cstring>
#include "metal_headers.inc"

namespace render::detail {
const bgfx::Memory* metalShader(const uint8_t* spirv, uint32_t size) {
    struct Entry {
        const uint8_t* spirv;
        uint32_t spirvSize;
        const uint8_t* metal;
        uint32_t metalSize;
    };
    static constexpr Entry shaders[] = {
#include "metal_entries.inc"
    };
    for (const auto& shader : shaders)
        if (size == shader.spirvSize && std::memcmp(spirv, shader.spirv, size) == 0)
            return bgfx::makeRef(shader.metal, shader.metalSize);
    std::abort();
}
}  // namespace render::detail
