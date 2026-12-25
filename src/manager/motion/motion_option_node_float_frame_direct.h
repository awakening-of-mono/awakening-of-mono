#pragma once

#include <cstdint>
#include "anim_obj_def_struct.h"

namespace manager {

void interpAnimKeyframe(float time, std::uint32_t* out1, std::uint32_t* out2, std::uint32_t* out3, int dataPtr,
                        short count);

// Exact port of GetMotionOptionNodeFloatFrameDirectResource (PREVIEW MANAGER 0x402374e8).
// UPGRADED: mods -- GetMotionOptionNodeFloatFrameDirectResource is hookable
void GetMotionOptionNodeFloatFrameDirectResource(std::uint32_t* out1, std::uint32_t* out2, std::uint32_t* out3,
                                                 std::int32_t motionRes, std::int32_t optIdx,
                                                 float time) {  // 0x402374e8
    AOM_MOD_HOOK(GetMotionOptionNodeFloatFrameDirectResource, out1, out2, out3, motionRes, optIdx, time);
    std::uint8_t* mr =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(motionRes)));
    std::int32_t dataBase = static_cast<std::int32_t>(reinterpret_cast<AnimObjResource*>(mr)->optionNodeData);
    short count = reinterpret_cast<AnimObjResource*>(mr)->frameCount;
    std::int32_t entry = dataBase + (optIdx << 4);                        // sll v1,t0,4; addu a3,v0,v1
    interpAnimKeyframe(time, out1, out2, out3, entry, count);             // j 0x0022fb70
}

}  // namespace manager
