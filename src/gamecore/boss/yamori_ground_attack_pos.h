#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"
#include "../path/path_work_accessors.h"  // for setAttainmentPosAndDirAndLock

namespace gamecore {
// The two sect=1 callees the relocations at 0x401B67A8 / 0x401B6818 name.
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);  // 0x401FAD70, link/bridges/gamecore_to_manager.h
struct GazeCtrlWork;
inline void setPosGazeCtrlWork(GazeCtrlWork* work, const float* pos);  // 0x401E9350, animation/gaze_ctrl_work_setters.h

// Exact port of SCRFuncYamoriBSetAttainPosForGroundAttack (RETAIL GAMECORE 0x401D40E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6798 -- script control work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetAttainPosForGroundAttack is hookable
inline void SCRFuncYamoriBSetAttainPosForGroundAttack(uint8_t* scriptObj) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetAttainPosForGroundAttack, scriptObj);
    using namespace vu0;

    // Frame 64 bytes
    // sp+0: reference position (16 bytes)
    // sp+16: direction vector (16 bytes)
    alignas(16) float pos[4];
    alignas(16) float sp10[4];
    uint8_t* s0_dirVec = reinterpret_cast<uint8_t*>(sp10);

    // 0x401b67a8 `jal getSCRDataCtrlWork` has a bare `nop` delay slot, so a0 is whatever the
    // function entered with; nothing before it writes a0, so scriptObj is forwarded unchanged.
    uint8_t* s1_result = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(scriptObj));
    ::gamecore::SCRDataCtrlWork* const s1_resultObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(s1_result);

    // Reference position: sect 8 (.rodata) truetarget 0x4020F0D0 (0x401b67b4/b8).
    uint8_t* v0_refPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::yamoriGroundAttackPosBase));

    // Copy 16 bytes to stack
    uint64_t* src = reinterpret_cast<uint64_t*>(v0_refPtr);
    uint64_t* dst = reinterpret_cast<uint64_t*>(pos);
    dst[0] = src[0];
    dst[1] = src[1];

    // ===== VU0 SECTION: Normalize direction vector =====

    uint8_t* a1_bossPos = s1_resultObj->perceptionWork;

    // vsub.xyzw vf7,vf5,vf6 - difference vector
    vec4f vf5 = load(a1_bossPos);
    vec4f vf6 = load(pos);
    vec4f vf7;
    vf7.x = vf5.x - vf6.x;
    vf7.y = vf5.y - vf6.y;
    vf7.z = vf5.z - vf6.z;
    vf7.w = vf5.w - vf6.w;

    store(s0_dirVec, vf7);

    // Zero out w component
    sp10[1] = 0.0f;

    // Normalize: vf5 = normalize3(vf5)
    vf5 = load(s0_dirVec);

    // vmul.xyz vf7,vf5,vf5 - square components
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;

    // Dot product: vmulabc.w.x + vmaddabc.w.y + vmaddbc.w.z
    // vf0.w = 1.0, so this is just summing the squared components
    vf7.w = vf7.x + vf7.y + vf7.z;  // 1.0 * vf7.x + 1.0 * vf7.y + 1.0 * vf7.z

    // vrsqrt Q,vf0.w,vf7.w - Q = 1/sqrt(length²)
    // vwaitq
    // vmulq.xyz vf5,vf5,Q
    float length_sq = vf7.w;
    float inv_length = ::vu0::vrsqrt(1.0f, length_sq);
    vf5.x = vf5.x * inv_length;
    vf5.y = vf5.y * inv_length;
    vf5.z = vf5.z * inv_length;

    store(s0_dirVec, vf5);

    // ===== Scalar operations =====

    // Set w = 1.0f
    const float one = 1.0f;  // 0x3F800000
    sp10[3] = one;

    // setPosGazeCtrlWork(gaze ctrl work, perception work): 0x401b6818's `jal` has a `swc1` in its delay
    // slot, so a1 (the perception work) is still live and forwarded.
    GazeCtrlWork* a0_param = &s1_resultObj->gazeCtrlWork;
    ::gamecore::setPosGazeCtrlWork(a0_param, reinterpret_cast<const float*>(a1_bossPos));

    // Call setAttainmentPosAndDirAndLock (0x401DA070) with (s1, sp, s0)
    setAttainmentPosAndDirAndLock(reinterpret_cast<intptr_t>(s1_result), pos, s0_dirVec);
}

}  // namespace gamecore
