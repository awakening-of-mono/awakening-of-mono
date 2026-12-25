#pragma once

#include <cstring>
#include <cstdint>
#include "scr_func_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRFuncKameFallPatienceCunterInit (RETAIL GAMECORE 0x401CB3D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B29A8 -- character work offsets, game flags 0x6E..0x71 -> 0x117..0x11A
// UPGRADED: mods -- SCRFuncKameFallPatienceCunterInit is hookable
// UNRECOVERABLE: where obj sits among the float arguments -- a0 and f12.. come from independent EABI
// pools. CHOICE: obj first; no call site in the tree.
inline void SCRFuncKameFallPatienceCunterInit(void* obj, float patience, float patienceBonus) {
    AOM_MOD_HOOK(SCRFuncKameFallPatienceCunterInit, obj, patience, patienceBonus);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->fallPatienceCunter = patience;

    std::int32_t flagSet = _gameFlagChk(0x117);
    if (flagSet == 0) {
        flagSet = _gameFlagChk(0x118);
        if (flagSet != 0) {
            float curPatience = aiWork->fallPatienceCunter;
            aiWork->fallPatienceCunter = curPatience + patienceBonus;
            return;
        }
        flagSet = _gameFlagChk(0x119);
        if ((flagSet == 0) && (flagSet = _gameFlagChk(0x11a), flagSet == 0)) {
            return;  // Neither flag set, no adjustment
        }
    }
    float curPatience = aiWork->fallPatienceCunter;
    aiWork->fallPatienceCunter = curPatience + patienceBonus;
}

// Exact port of SCRFuncKameFallPatienceCunterMain (RETAIL GAMECORE 0x401CB460)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2A38 -- character work offsets
// UPGRADED: mods -- SCRFuncKameFallPatienceCunterMain is hookable
inline void SCRFuncKameFallPatienceCunterMain(void* obj) {
    AOM_MOD_HOOK(SCRFuncKameFallPatienceCunterMain, obj);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));
    float* counter = &aiWork->fallPatienceCunter;
    if (0.0f < *counter) {
        *counter = *counter - (gcGlobal()->gameDelta);
    }
}

// Exact port of SCRFuncKameFallPatienceCunterEnd (RETAIL GAMECORE 0x401CB4A0)
// UPGRADED: mods -- SCRFuncKameFallPatienceCunterEnd is hookable
inline void SCRFuncKameFallPatienceCunterEnd(void* obj) {
    AOM_MOD_HOOK(SCRFuncKameFallPatienceCunterEnd, obj);
    ::gamecore::TortoiseWork* const aiWork =
        static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));  // 401cb4a8: a0 forwarded
    aiWork->fallPatienceCunter = 0.0f;                                      // 401cb4b4
}

// Exact port of SCRFuncKameSetMissileRadius (RETAIL GAMECORE 0x401CB4F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2AB0 -- character work offsets; a fourth radius (f15) selects mode 3
// UPGRADED: mods -- SCRFuncKameSetMissileRadius is hookable
// UNRECOVERABLE: where obj sits among the float arguments -- a0 and f12.. come from independent EABI
// pools. CHOICE: obj first; no call site in the tree.
inline void SCRFuncKameSetMissileRadius(void* obj, float scatterWide, float scatterMid, float scatterNarrow,
                                        float atTarget) {
    AOM_MOD_HOOK(SCRFuncKameSetMissileRadius, obj, scatterWide, scatterMid, scatterNarrow, atTarget);
    ::gamecore::TortoiseWork* const work = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));
    uint32_t* mode = &work->missileRadiusMode;

    if (scatterWide != 0.0f) {
        *mode = ::gamecore::kTortoiseMissileScatterWide;
        return;
    }
    if (scatterMid != 0.0f) {
        *mode = ::gamecore::kTortoiseMissileScatterMid;
        return;
    }
    if (scatterNarrow != 0.0f) {
        *mode = ::gamecore::kTortoiseMissileScatterNarrow;
        return;
    }
    if (atTarget != 0.0f) {
        *mode = ::gamecore::kTortoiseMissileAtTarget;
    }
    // All four zero: 401cb55c branches to the epilogue with NO store.
}

// Exact port of SCRFuncKameCrackAnimMain (RETAIL GAMECORE 0x401CB6E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2C18 -- character work offsets
// UPGRADED: mods -- SCRFuncKameCrackAnimMain is hookable
inline void SCRFuncKameCrackAnimMain(void* obj) {
    AOM_MOD_HOOK(SCRFuncKameCrackAnimMain, obj);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));
    float* timer = &aiWork->crackAnimTimer;
    if (0.0f < *timer) {
        *timer = *timer - (gcGlobal()->gameDelta);
    }
}

// Exact port of SCRFuncKameSetTemporaryTarget (RETAIL GAMECORE 0x401CB720)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2C58 -- character work +0x41D4 records which arm set the target
// UPGRADED: mods -- SCRFuncKameSetTemporaryTarget is hookable
inline void SCRFuncKameSetTemporaryTarget(void* scrWork, float scaleParam, float distParam) {
    AOM_MOD_HOOK(SCRFuncKameSetTemporaryTarget, scrWork, scaleParam, distParam);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    extern void* GetSCRCharaAIWorkPtr(void* obj);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);

    ::gamecore::TortoiseWork* const aiWork =
        static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(scrWork));  // s6
    ::gamecore::SCRDataCtrlWork* const ctrl = getSCRDataCtrlWork(scrWork);

    alignas(16) float from[4];  // sp+0x50: the .rodata point at sect 8 +0x4CE0
    std::memcpy(from, ps2ptr<uint8_t>(cell::gamecore::kameTemporaryTargetFrom), 16);
    alignas(16) float to[4];  // sp+0x60
    {
        ::manager::LayoutClass* const target = ctrl->playerLayout.get();
        std::memcpy(to, ps2ptr<uint8_t>(target->posPtr.addr), 16);
    }

    const int colCont = getPlayerColCont2(ctrl->playerObj.addr);
    if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrDpMask, 0x000b000000000000ULL) != 0) {
        from[0] = 816.0f;    // 0x444C8000
        from[1] = 21.0f;     // 0x41A80000
        from[2] = -1061.0f;  // 0xC482A000
    }

    // sp+0: the 0x50-byte contact block, in the low-4GB arena (GetGeometryPointerSurfacePlane takes it as a word).
    static thread_local const std::uintptr_t s_hit = ::kernel::ps2mem::createPartition(0x50, 0x10);
    uint8_t* const hit = reinterpret_cast<uint8_t*>(s_hit);
    int32_t* const armFlag = &aiWork->wallCaseFlag;
    bool retried = false;  // s5
    for (;;) {
        if (::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(hit), from, to,
                                           static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                               &gcGlobal()->bossColiGroup))) != 0) {  // gcGlobalVar+0x238
            alignas(16) float dir[4];                                                 // sp+0x80
            std::memcpy(
                dir, ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(hit)), 16);
            dir[1] = 0.0f;
            {
                const vec4f d = load(dir);
                store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
            }
            store(dir, vmulbc_xyz_x(load(dir), qmtc2(scaleParam)));
            alignas(16) float pos[4];  // sp+0x70
            store(pos, vadd_xyz(load(hit + 0x40), load(dir)));
            pos[3] = 1.0f;
            setAttainmentPos(reinterpret_cast<intptr_t>(&aiWork->scrDataCtrlWork10), pos);
            *armFlag = 1;
            return;
        }
        if (retried) {
            *armFlag = 0;
            return;
        }
        alignas(16) float dir[4];  // sp+0x80
        store(dir, vmove_xyz(load(to), vsub(load(to), load(from))));
        dir[1] = 0.0f;
        {
            const vec4f d = load(dir);
            store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
        }
        store(dir, vmulbc_xyz_x(load(dir), qmtc2(distParam)));
        to[1] = from[1];
        std::memcpy(from, to, 16);
        store(to, vadd_xyz(load(to), load(dir)));
        to[3] = 1.0f;
        retried = true;
    }
}
}  // namespace gamecore
