#pragma once

#include "../../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../ios/isys_accessors.h"
#include "tail_ik_work_struct.h"
#include "../../../manager/character/character_class_struct.h"

namespace gamecore {
inline void nico_calcTailGenealogicalNodeNext(uint32_t* entity);
}

namespace gamecore {

// Exact port of nico_calcTailGenealogicalNodeTail (RETAIL GAMECORE 0x40229030)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402060F0 -- character class offsets (the preview placeholder body read no class and skipped the Next call)
// UPGRADED: mods -- nico_calcTailGenealogicalNodeTail is hookable
inline void nico_calcTailGenealogicalNodeTail(uint8_t* params) {
    AOM_MOD_HOOK(nico_calcTailGenealogicalNodeTail, params);
    using namespace vu0;
    uint32_t* const nodeCount = &tailGenealogicalNodeCount();
    const uint8_t* const tailOffset =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::gamecore::wormTailOffset));

    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(params)));
    uint8_t* const work = ::kernel::ps2mem::ps2ptr<uint8_t>(cc->workModules[3]);
    alignas(16) uint8_t offset[16];
    std::memcpy(offset, tailOffset, 16);

    uint8_t* const node = work + *nodeCount * 16;
    vec4f r0, r1, r2;
    quat_matrix_rows(load(node), r0, r1, r2);
    vec4f r3 = load(node + 640);
    r3.w = VF00.w;

    const vec4f v = load(offset);
    vec4f acc = vmulabc_x(r0, v);
    acc = vmaddabc_y(acc, r1, v);
    acc = vmaddabc_z(acc, r2, v);
    store(work + *nodeCount * 16 + 656, vmaddbc_w(acc, r3, v));
    store(work + *nodeCount * 16 + 16, VF00);

    nico_calcTailGenealogicalNodeNext(reinterpret_cast<uint32_t*>(params));
    reinterpret_cast<TailIKWork*>(work)->chainStarted = 1;
}

// Exact port of nico_calcTailGenealogicalNodeHead (RETAIL GAMECORE 0x402288B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205968 -- character class offsets
// UPGRADED: mods -- nico_calcTailGenealogicalNodeHead is hookable
inline void nico_calcTailGenealogicalNodeHead(uint32_t* params) {
    AOM_MOD_HOOK(nico_calcTailGenealogicalNodeHead, params);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t* const nodeCount = &tailGenealogicalNodeCount();
    const float* const frameSec = &gcGlobal()->animeDelta;  // gcGlobalVar+0x190

    uint8_t* const charObj = ps2ptr<uint8_t>(params[0]);
    uint8_t* const work = ps2ptr<uint8_t>(::manager::GetCharacterClass(charObj)->workModules[3]);
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(charObj);

    *nodeCount = 0;
    std::memcpy(work + 640, ps2ptr<::kernel::Mat4>(params[2])[params[5]].m[3], 16);  // 40228914, not indexed
    std::memcpy(work + (*nodeCount << 4), &ps2ptr<::vu0::vec4f>(params[3])[params[5]], 16);
    std::memcpy(work + (*nodeCount << 4) + 320, &ps2ptr<::vu0::vec4f>(params[1])[params[5]], 16);
    ::manager::GetMotionMatrixOfTargetFromRoot(ps2ptr<float>(params[2]), ps2ptr<float>(params[3]),
                                               static_cast<int32_t>(params[4]), ps2ptr<const float>(params[1]),
                                               ps2ptr<const float>(params[45]), ps2ptr<const float>(params[46]),
                                               params[5]);  // 40228978

    const uint32_t ctrl = cc->animation.curAnimation->motionFlags;
    float* const blend = &reinterpret_cast<TailIKWork*>(work)->blend;
    int32_t* const blending = &reinterpret_cast<TailIKWork*>(work)->blending;
    if (((ctrl >> 3) & 1u) != 0) {
        *blending = 1;
        *blend = 1.0f;
    } else {
        if (0.0f < *blend) {  // 402289b4
            const float newBlend = *blend - ::vu0::ps2_div(*frameSec, 3.0f);
            *blend = newBlend;
            *blend = (0.0f <= newBlend) ? newBlend : 0.0f;  // 402289e4 c.ole.s
        }
        *blending = 0;
    }
    *nodeCount = *nodeCount + 1;
}

}  // namespace gamecore
