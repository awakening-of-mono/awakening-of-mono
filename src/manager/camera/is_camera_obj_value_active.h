// Exact port of isCameraObjValueActive (RETAIL MANAGER 0x402E98C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DB520 -- the LWS animation record flag/value are at +0x64/+0x68

#pragma once
#include <cstdint>
#include <cstring>

namespace manager {
inline bool isCameraObjValueActive(const uint8_t* obj) {
    uint32_t flag;
    std::memcpy(&flag, obj + 0x64, 4);
    if (flag == 0) {
        return false;
    }

    float value;
    std::memcpy(&value, obj + 0x68, 4);

    if (0.0f <= value) {
        return true;
    }

    return false;
}
}
