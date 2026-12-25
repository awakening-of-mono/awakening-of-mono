#pragma once

// Exact port of IsLwsOrientRootNode (PREVIEW MANAGER 0x40279698):
// UPGRADED: mods -- IsLwsOrientRootNode is hookable
inline bool IsLwsOrientRootNode(const uint8_t* nodeData) {
    AOM_MOD_HOOK(IsLwsOrientRootNode, nodeData);
    int32_t count;
    uint32_t arrayPtr;
    std::memcpy(&count, nodeData + 0x14, sizeof(int32_t));
    std::memcpy(&arrayPtr, nodeData + 0x10, sizeof(uint32_t));
    // Iterate node entries (stride 12 = 3 ints) checking type at [0]
    if (arrayPtr == 0 || count <= 0)
        return false;
    const uint8_t* entries = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(arrayPtr));
    for (int32_t i = 0; i < count; i++) {
        int32_t type;
        std::memcpy(&type, entries + i * 12, sizeof(int32_t));
        if (type == 0x0e)
            return true;
    }
    return false;
}
