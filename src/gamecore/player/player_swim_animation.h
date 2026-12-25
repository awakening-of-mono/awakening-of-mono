#pragma once
#include "../../manager/animation/skel_focus_def_struct.h"
#include "player_loop_decls.h"
#include <cstdint>
#include "../script/character_work_struct.h"
#include "weapon_list_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
inline uint32_t SCRSetLWSGeometry(uint64_t obj, std::int32_t parentObj, uint64_t* pos, uint64_t* quat);

namespace player_start_re {

// Exact port of updateWaterSwimmingAnimation (RETAIL GAMECORE 0x40174D60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016D0A8 -- the torch LWS follows the held torch object or the sword node through SCRSetLWSGeometry, and the out-torch state clears on the LWS end word +0x90; character work offsets
// UPGRADED: mods -- updateWaterSwimmingAnimation is hookable
inline void updateWaterSwimmingAnimation(std::uint32_t aiworkRaw) {
    AOM_MOD_HOOK(updateWaterSwimmingAnimation, aiworkRaw);
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    using ::kernel::ps2mem::ps2ptr;
    namespace L = plh_link;
    const std::uint64_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());

    if (aiwork->torchExtinguished != 0 && aiwork->torchLwsEnd != 0) {
        aiwork->torchLit = 0;
        reinterpret_cast<std::uint32_t&>(aiwork->torchStartTime) = 0;
        aiwork->torchExtinguished = 0;
        aiwork->torchLwsHandle = 0;
        aiwork->torchLwsEnd = 0;
    }
    if (0.0f < aiwork->torchStartTime)
        aiwork->torchStartTime += gcGlobal()->gameDelta;

    std::uint8_t started = aiwork->torchLit;
    if (started == 0) {
        if (0.0f < aiwork->torchStartTime &&
            static_cast<std::uint32_t>(aiwork->weaponType) == ::gamecore::kWeaponTorch) {
            const std::uint32_t animDef = resolveImport("ScriptAnimationObjDef_TORCH_LOOP");
            const std::uint32_t skel = resolveImport("SkelFocusDef_PLAYER_SWORD");
            const std::int64_t h =
                L::_SCRSetupLWSWithTargetNodeParent(animDef ? rd32(animDef) : 0, obj, skel ? rd32(skel) : 0);
            aiwork->torchLwsHandle = static_cast<std::uint32_t>(h);
            L::_SCRStartLWS(static_cast<std::uint64_t>(h), -1, 5, 0);
            aiwork->torchLit = 1;
            started = 1;
        }
        if (started == 0)
            return;
    }

    if (aiwork->torchExtinguished == 0) {
        ::gamecore::PlayerEditWorkInitData* pd = aiwork->editWorkInitData.get();
        bool extinguish = aiwork->torchDuration - pd->playerTorchExtinguished <= aiwork->torchStartTime;
        if (!extinguish) {
            if (L::GAMEUTIL_is_swimming_now(obj) != 0) {
                extinguish = true;
            } else {
                alignas(16) std::uint8_t surfOut[80];  // sp+0x00
                alignas(16) std::uint8_t tip[16];      // sp+0x50
                alignas(16) std::uint8_t probe[16];    // sp+0x60
                alignas(16) std::uint8_t quat[16];     // sp+0x70
                const std::uint32_t torchObj = aiwork->torchObj.addr;
                if (torchObj == 0) {
                    const std::uint32_t swordTop = resolveImport("SkelFocusDef_PLAYER_SWORDTOP");
                    const std::uint32_t nodeId =
                        swordTop
                            ? static_cast<std::uint32_t>(ps2ptr<::manager::SkelFocusDef>(rd32(swordTop))->focusNode)
                            : 0;
                    ::manager::GetMotionNodeQuaternionPos(
                        reinterpret_cast<float*>(quat), reinterpret_cast<float*>(tip),
                        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))),
                        static_cast<std::int32_t>(nodeId), 1);
                } else {
                    uint8_t* const lc =
                        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(torchObj)));
                    std::memcpy(tip,
                                ps2ptr<const std::uint8_t>(reinterpret_cast<::manager::LayoutClass*>(lc)->posPtr.addr),
                                16);
                }
                std::memcpy(probe, tip, 16);
                *reinterpret_cast<float*>(probe + 4) += 20.0f;
                extinguish = L::CheckUnderVariableXZSurface(
                                 surfOut, probe, tip, reinterpret_cast<uint8_t*>(&gcGlobal()->worldColiGroup)) != 0;
            }
        }
        if (extinguish)
            ::gamecore::torchExtinguished(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));
    }

    const std::uint32_t lws = aiwork->torchLwsHandle;
    if (lws == 0)
        return;
    // The geometry pointer goes to SCRSetLWSGeometry as a 4-byte word.
    static thread_local const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0x40, 0x10);
    ::manager::GeometryPointer* const geo = reinterpret_cast<::manager::GeometryPointer*>(s_geo);
    const std::uint32_t torchObj = aiwork->torchObj.addr;
    if (torchObj != 0) {
        ::manager::SetGeometryPointerNodePosState(geo, static_cast<std::int32_t>(torchObj), 0,
                                                  const_cast<float*>(::IdentityQuaternion),
                                                  const_cast<float*>(::ZeroPoint));
    } else if (static_cast<std::uint32_t>(aiwork->weaponType) != ::gamecore::kWeaponTorch) {
        aiwork->torchLit = 0;
        reinterpret_cast<std::uint32_t&>(aiwork->torchStartTime) = 0;
        reinterpret_cast<std::uint32_t&>(aiwork->torchDuration) = 0;
        aiwork->torchExtinguished = 0;
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(lws));
        aiwork->torchLwsHandle = 0;
        aiwork->torchLwsEnd = 0;
        return;
    } else {
        const std::uint32_t sword = resolveImport("SkelFocusDef_PLAYER_SWORD");
        const std::uint32_t nodeId =
            sword ? static_cast<std::uint32_t>(ps2ptr<::manager::SkelFocusDef>(rd32(sword))->focusNode) : 0;
        ::manager::SetGeometryPointerNodePosState(
            geo, static_cast<std::int32_t>(obj), static_cast<std::int32_t>(nodeId),
            const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
    }
    ::gamecore::SCRSetLWSGeometry(lws, static_cast<std::int32_t>(static_cast<std::uint32_t>(s_geo)),
                                  reinterpret_cast<std::uint64_t*>(const_cast<float*>(::ZeroPoint)),
                                  reinterpret_cast<std::uint64_t*>(const_cast<float*>(::IdentityQuaternion)));
}
}  // namespace player_start_re
}  // namespace gamecore
