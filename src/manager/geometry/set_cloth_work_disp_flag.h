#pragma once

namespace gamecore {

// Exact port of SetClothWorkDispFlag (RETAIL MANAGER 0x402C0858)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B30D0 -- the access gate is the work's +0x8 byte (preview +0x7)
// UPGRADED: mods -- SetClothWorkDispFlag is hookable
void SetClothWorkDispFlag(int clothWork, int index, int flagValue) {
    AOM_MOD_HOOK(SetClothWorkDispFlag, clothWork, index, flagValue);
    const std::uintptr_t cw = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(clothWork));
    ::manager::ClothWork* const cwObj = reinterpret_cast<::manager::ClothWork*>(cw);
    const int32_t offset = ((index << 3) + index) << 4;  // index * 144
    std::uint8_t* entry = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cwObj->chains.addr)) + offset;

    reinterpret_cast<::manager::ClothChain*>(entry)->dispFlag = static_cast<std::uint8_t>(flagValue);  // sb a2,130(a0)

    const int8_t ctrl = cwObj->accessSwitch;
    const bool enable = (ctrl != 0) ? flagValue != 0 : false;  // movn s2,v1,v0

    int32_t node = ::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(entry + offsetof(::manager::ClothChain, childGroup))));
    int32_t lastObj = 0;
    while (node != 0) {
        lastObj = node;  // lw s1,0(s0): folded into the host iterator
        ::manager::SetLayoutObjAccessSwitch(lastObj, enable);
        node = ::kernel::isysGroupForNext(node);
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);  // tail j
    }
}

}  // namespace gamecore
