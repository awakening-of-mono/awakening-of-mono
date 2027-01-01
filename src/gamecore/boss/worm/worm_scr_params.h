#pragma once
#include "worm_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/scr_data_ctrl_work_struct.h"
#include "../../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

namespace gamecore {

inline void resetVelocityWormCtrlWork(uint64_t selfObj, int wormCtrlWork);  // gamecore/boss/ik_work_sizes.h

// Exact port of SCRFuncResetWormCtrlParam (RETAIL GAMECORE 0x40219158)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F77D8 -- script control work offsets
// UPGRADED: mods -- SCRFuncResetWormCtrlParam is hookable
inline void SCRFuncResetWormCtrlParam(void* ctx) {
    AOM_MOD_HOOK(SCRFuncResetWormCtrlParam, ctx);
    auto ctrlAddr = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));
    if (reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlAddr)->ctrlType == ::gamecore::kMoveCtrlWorm) {
        resetVelocityWormCtrlWork(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(ctx)),
                                  static_cast<int>(ctrlAddr + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork)));
    }
}

// Exact port of SCRFuncSetSpeedByHorseForWormCtrl (RETAIL GAMECORE 0x402193C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7880 -- script control work offsets
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRFuncSetSpeedByHorseForWormCtrl is hookable
inline void SCRFuncSetSpeedByHorseForWormCtrl(float horseSpeedLimit, float fixedSpeed, float speedScale,
                                              uint64_t selfObj, uint64_t condRef) {
    AOM_MOD_HOOK(SCRFuncSetSpeedByHorseForWormCtrl, horseSpeedLimit, fixedSpeed, speedScale, selfObj, condRef);
    int horse =
        static_cast<int>(::kernel::platform::coop::riddenHorse(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))));
    float horseSpeed =
        getHorseInterpSpeed(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(horse))));
    auto ctrlAddr = reinterpret_cast<uintptr_t>(
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    if (reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlAddr)->ctrlType == ::gamecore::kMoveCtrlWorm) {
        int64_t conditionMet = execCondition(selfObj, condRef);
        if ((conditionMet == 0) || (horseSpeed < horseSpeedLimit)) {
            ::gamecore::setAttainSpeedWormCtrlWork(
                fixedSpeed, static_cast<int>(ctrlAddr + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork)));
        } else {
            ::gamecore::setAttainSpeedWormCtrlWork(
                horseSpeed * speedScale,
                static_cast<int>(ctrlAddr + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork)));
        }
    }
}

// Exact port of SCRFuncSetDistByHorseForWormCtrl (RETAIL GAMECORE 0x402195F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7950 -- script control work offsets
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRFuncSetDistByHorseForWormCtrl is hookable
inline void SCRFuncSetDistByHorseForWormCtrl(float distThreshold1, float distThreshold2, float maxDist,
                                             uint8_t* scrWork, uint8_t* wormWork) {
    AOM_MOD_HOOK(SCRFuncSetDistByHorseForWormCtrl, distThreshold1, distThreshold2, maxDist, scrWork, wormWork);
    using namespace vu0;

    // gcGlobalVar+0x2B4, the HORSE object group.
    const int horseObj =
        static_cast<int>(::kernel::platform::coop::riddenHorse(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))));
    const float horseSpeed =
        getHorseInterpSpeed(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(horseObj))));
    const auto scrData = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(scrWork));
    if (static_cast<uint32_t>(reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrData)->ctrlType) !=
        ::gamecore::kMoveCtrlWorm)
        return;
    const int moveWork = static_cast<int>(scrData + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork));

    if (execCondition(reinterpret_cast<uint64_t>(scrWork), reinterpret_cast<uint64_t>(wormWork)) == 0 ||
        !(distThreshold1 <= horseSpeed)) {
        ::gamecore::setAttainSpeedWormCtrlWork(distThreshold2, moveWork);
        return;
    }

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(scrWork);
    ::manager::LayoutClass* const target = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrData)->playerLayout.get();
    const vec4f d = vsub(load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr)),
                         load(::kernel::ps2mem::ps2ptr<uint8_t>(target->posPtr.addr)));
    const vec4f sq = vmul(d, d);
    const float diff = vsqrt(vaddbc_z(sq, sq).x) - maxDist;

    // Within 1.0 of the wanted distance the speed is the horse's own (0x402196DC, the bc1f delay slot).
    float speed = horseSpeed;
    if (1.0f < std::fabs(diff)) {
        float factor;
        const uint32_t bits = (0.0f < diff) ? 0x3F999999u : 0x3F4CCCCCu;
        std::memcpy(&factor, &bits, 4);
        speed = speed * factor;
    }
    ::gamecore::setAttainSpeedWormCtrlWork(speed, moveWork);
}
}  // namespace gamecore
