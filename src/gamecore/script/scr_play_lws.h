#pragma once

#include <cstdint>
#include <cstring>  // std::memcpy — the `swc1 f0,24(sp)` float slot of the LWS descriptors

namespace manager {
uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float f12, float f13);
}

namespace gamecore {

// Exact port of _SCRPlayLWS (RETAIL GAMECORE 0x40142738)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CB98 -- script-anim sequence block offsets
// UPGRADED: mods -- _SCRPlayLWS is hookable
inline uint32_t _SCRPlayLWS(uint32_t animDef, uint32_t offsetPosPtr, uint32_t quatPtr, uint32_t parentObj) {
    AOM_MOD_HOOK(_SCRPlayLWS, animDef, offsetPosPtr, quatPtr, parentObj);
    alignas(16) uint32_t desc[11];
    desc[0] = animDef;
    desc[1] = ::kernel::rootPtn;
    desc[2] = 0;
    desc[3] = offsetPosPtr;
    desc[4] = quatPtr;
    desc[5] = 0;
    desc[6] = parentObj;
    desc[7] = 0;
    desc[8] = 0;
    desc[9] = 1;
    desc[10] = 0xFFFFFFFFu;

    const int32_t lwsHandle = static_cast<int32_t>(static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(desc)))));

    if (lwsHandle != 0) {
        ::manager::PlayScriptAnimationSequence(lwsHandle, 0, -1, 3);

        void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();

        ::manager::ExecObjectAnimation(static_cast<int64_t>(static_cast<uint32_t>(lwsHandle)),
                                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cameraObj)),
                                       gcGlobal()->gameDelta, gcGlobal()->gameDeltaInv);
    }

    return 1;
}

}  // namespace gamecore
