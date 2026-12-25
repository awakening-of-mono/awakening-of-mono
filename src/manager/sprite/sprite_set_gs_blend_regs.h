#pragma once
#include <cstdint>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of spriteSetGsBlendRegs (RETAIL MANAGER 0x402290C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40226390 -- retail object bits; REGION_REPEAT (3) masks
// UPGRADED: mods -- spriteSetGsBlendRegs is hookable
inline int32_t spriteSetGsBlendRegs(uint8_t* spriteObjRaw) {
    AOM_MOD_HOOK(spriteSetGsBlendRegs, spriteObjRaw);
    ::manager::Sprite* const spriteObj = reinterpret_cast<::manager::Sprite*>(spriteObjRaw);
    const Sprite& obj = *spriteObj;
    bool ok = true;

    // The REGION_REPEAT mask: the largest k in 2..10 with (1 << k) < extent, 1 if none, 0 for an
    // extent of 2 or less; the field is (1 << k) - 1.
    const auto repeatMask = [](int32_t extent) -> int64_t {
        int32_t k = 0;
        if (2 < extent) {
            k = 1;
            for (int32_t v = 2; v < 11 && (1 << v) < extent; ++v)
                k = v;
        }
        return static_cast<int64_t>((1 << k) - 1);
    };

    const uint64_t w = obj.renderWord;
    const uint32_t wms = static_cast<uint32_t>((w >> 49) & 3);
    const uint32_t wmt = static_cast<uint32_t>((w >> 51) & 3);
    int64_t clamp = static_cast<int64_t>(wms | (wmt << 2));
    clamp |= (wms == 3 ? repeatMask(obj.u1) : static_cast<int64_t>(obj.u0)) << 4;
    if (wms != 3)
        clamp |= static_cast<int64_t>(obj.u1 - 1) << 14;
    clamp |= (wmt == 3 ? repeatMask(obj.v1) : static_cast<int64_t>(obj.v0)) << 24;
    if (wmt != 3)
        clamp |= static_cast<int64_t>(obj.v1 - 1) << 34;
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, clamp);

    switch (obj.srcFactor()) {
    case ::manager::kSpriteMaskInside:
        ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x3F001);
        break;
    case ::manager::kSpriteMaskWrite:
        break;
    default:
        ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5900D);
        break;
    }

    // `sltiu v1,v0,7` then the table at 0x40325B90 (entry 0 and the out-of-range arm clear ABE).
    switch (obj.blendMode()) {
    case ::manager::kSpriteBlendAlpha:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    case ::manager::kSpriteBlendAdd:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    case ::manager::kSpriteBlendSubtract:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    case ::manager::kSpriteBlendDestAlpha:
    case ::manager::kSpriteBlendDestAlpha5:
    case ::manager::kSpriteBlendDestAlpha6:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AD << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    default:
        ok = false;
        break;
    }
    return ok;
}

}  // namespace manager
