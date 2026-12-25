#pragma once
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstddef>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../boss/missile_work_struct.h"

// Unknown GAMECORE functions in 0x40139xxx range

namespace gamecore {
void SCRExecBossPreProcess(uint32_t boss_id);
}
extern "C" void SCRExecBossPostProcess(uint32_t boss_id);
namespace manager {}
namespace gamecore {
void updateScriptDataSystem(uint64_t work);
void SCRGetCharNodePos(void* out, uint64_t obj, void* nodeStructPtr);
void SCRSetupMissile1(uint64_t obj, float* pos, float* orient, int32_t type);
}

namespace gamecore {
void* GetSCRCharaAIWorkPtr(void* obj);  // canonical signature from link/bridges/gamecore_to_manager.h
}

// Exact port of calcDirectionToCamera (RETAIL GAMECORE 0x4013F380)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139AD0 -- retail AI-work offsets +0x41C4/+0x408C/+0x41C8
// UPGRADED: mods -- calcDirectionToCamera is hookable
inline void calcDirectionToCamera(uint8_t* selfObj) {
    AOM_MOD_HOOK(calcDirectionToCamera, selfObj);
    using namespace vu0;

    // Get context object
    const ::gamecore::BuddhaWork* const context =
        static_cast<const ::gamecore::BuddhaWork*>(::gamecore::GetSCRCharaAIWorkPtr(selfObj));

    uint8_t* focusRec = ::kernel::ps2mem::ps2ptr<uint8_t>(  // 0x40139af4 lw a2,0(v0)
        static_cast<std::uint32_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BUDDHA_OPT_ATTACK"))));
    // Low-4GB arena: cameraPosBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_cameraPosBuf =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const cameraPosBuf = reinterpret_cast<uint8_t*>(s_cameraPosBuf);
    ::gamecore::SCRGetCharNodePos(cameraPosBuf, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(selfObj)),
                                  focusRec);  // 0x40139b00

    // Load state value
    int stateValue = static_cast<int>(context->aimMode);

    vec4f targetPos;
    vec4f directionOut;

    if (stateValue == ::gamecore::kMissileBuddha) {
        ::manager::LayoutClass* targetObj = context->scrDataCtrlWork10.playerLayout.get();
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        uint8_t* posPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetObj->posPtr.addr));

        vec4f target = load(posPtr);
        vec4f camera = load(cameraPosBuf);

        // Calculate direction: target - camera
        vec4f diff = vsub(target, camera);

        // 0x40139b2c..0x40139b54: vsqrt over vmul.xyz + vaddbc.x.y/.x.z, vdiv Q,vf0w,vf5x, vmulq.xyz into vf0 - vf0.
        directionOut = vmove_xyz(vsub(VF00, VF00), vmulq(diff, vdiv(VF00.w, vsqrt(dot3(diff, diff)))));
    } else {
        // Other modes: Add Y offset to target position
        ::manager::LayoutClass* targetObj = context->scrDataCtrlWork10.playerLayout.get();
        uint8_t* posPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetObj->posPtr.addr));

        // Load and modify position
        uint8_t modifiedPosBuf[16];
        vec4f target = load(posPtr);
        store(modifiedPosBuf, target);

        // Add Y offset
        float yOffset = context->aimHeightOffset;
        float* modifiedY = reinterpret_cast<float*>(modifiedPosBuf + 4);
        *modifiedY += yOffset;

        // Reload modified position
        vec4f modifiedTarget = load(modifiedPosBuf);
        vec4f camera = load(cameraPosBuf);

        // Calculate direction: modifiedTarget - camera
        vec4f diff = vsub(modifiedTarget, camera);

        directionOut = vmove_xyz(vsub(VF00, VF00), vmulq(diff, vdiv(VF00.w, vsqrt(dot3(diff, diff)))));
    }

    // Store direction to stack
    uint8_t directionBuf[16];
    store(directionBuf, directionOut);

    static thread_local const std::uintptr_t s_quatBuf = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const quatBuf = reinterpret_cast<uint8_t*>(s_quatBuf);
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(quatBuf), reinterpret_cast<const float*>(directionBuf),
                                       reinterpret_cast<const float*>(directionBuf));

    // Invoke final callback with quaternion
    ::gamecore::SCRSetupMissile1(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(selfObj)),
                                 reinterpret_cast<float*>(cameraPosBuf), reinterpret_cast<float*>(quatBuf),
                                 static_cast<int32_t>(stateValue));
}

#include "../boss/boss_common.h"
// === end transitional wrapper ===
