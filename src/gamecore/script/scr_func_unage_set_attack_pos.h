#pragma once

#include <cstdint>

namespace gamecore {

inline void setAttainmentPosAndDirPosAndLock(intptr_t pathInfo, const void* pos, const void* dirPos);

// Exact port of SCRFuncUnageSetAttackPos (RETAIL GAMECORE 0x401CD300)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3FA8 -- kinds 0 and 1 both take a direction; kind 2 locks its direction position
// UPGRADED: mods -- SCRFuncUnageSetAttackPos is hookable
inline void SCRFuncUnageSetAttackPos(uint64_t selfObj, int64_t attackKind) {
    AOM_MOD_HOOK(SCRFuncUnageSetAttackPos, selfObj, attackKind);
    using namespace vu0;

    void* const charObj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(selfObj)));
    ::gamecore::UnagiWork* const work = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(charObj));
    const intptr_t ctrl = reinterpret_cast<intptr_t>(getSCRDataCtrlWork(charObj));
    const int32_t kind = static_cast<int32_t>(attackKind);

    if (!(attackKind < 5)) {
        return;
    }
    if (static_cast<uint64_t>(attackKind) < 2u) {  // 401cd338 sltiu
        setAttainmentPosAndDir(ctrl, work->attackPos[kind], work->attackDir);
    } else if (attackKind == 2) {
        alignas(16) uint8_t dir[16];
        store(dir, vsub(load(work->attackPos[2]), load(work->attackPos[1])));
        const vec4f d = load(dir);
        store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
        *reinterpret_cast<float*>(dir + 12) = 1.0f;  // 401cd3b4
        setAttainmentPosAndDirPosAndLock(ctrl, work->attackPos[2], dir);
    } else {
        setAttainmentPos(ctrl, work->attackPos[kind]);
    }
}

}  // namespace gamecore
