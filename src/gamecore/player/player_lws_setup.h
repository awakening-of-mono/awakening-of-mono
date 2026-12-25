#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/animation/create_script_animation_sequence_decl.h"

namespace manager {
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat,
                                    void* vec);  // 0x402ACB68
}

namespace gamecore {
namespace lws_setup_wire_re {

// Exact port of _SCRSetupLWSWithTargetNodeParent (RETAIL GAMECORE 0x401427E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CC60 -- script-anim sequence block offsets
inline std::int64_t SCRSetupLWSWithTargetNodeParent_impl(std::uint32_t sceneId, std::uint64_t targetObj,
                                                         std::int32_t nodeParentDef) {
    const std::uint32_t geoBlock = cell::gamecore::lwsTargetNodeGeoBlock;
    const std::uint32_t kIdentityQuat = cell::kernel::IdentityQuaternion;  // IdentityQuaternion
    const std::uint32_t kZeroPoint = cell::kernel::ZeroPoint;              // ZeroPoint
    const std::uint32_t kRootPtn = ::kernel::rootPtn;

    ::manager::SetGeometryPointerNodePosState(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(geoBlock)),
        static_cast<std::int32_t>(targetObj),
        *::kernel::ps2mem::ps2ptr<const std::int32_t>(
            static_cast<std::uint32_t>(static_cast<std::uintptr_t>(nodeParentDef) + 8)),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kIdentityQuat)),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kZeroPoint)));

    std::uint32_t param[11];
    param[0] = sceneId;
    param[1] = kRootPtn;
    param[2] = geoBlock;
    param[3] = kZeroPoint;
    param[4] = kIdentityQuat;
    param[5] = 0;
    param[6] = static_cast<std::uint32_t>(targetObj);
    param[7] = 0;
    param[8] = 0;
    param[9] = 1;
    param[10] = 0xFFFFFFFFu;

    return static_cast<std::int64_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::CreateScriptAnimationSequence(reinterpret_cast<std::uint8_t*>(param)))));
}

}  // namespace lws_setup_wire_re
}  // namespace gamecore

extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus) {
    return ::gamecore::lws_setup_wire_re::SCRSetupLWSWithTargetNodeParent_impl(animDef, ctx,
                                                                               static_cast<std::int32_t>(skelFocus));
}
