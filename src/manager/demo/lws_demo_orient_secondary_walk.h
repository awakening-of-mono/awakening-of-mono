#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "interp_lws_demo_orient_anim.h"
#include "../character/character_class_struct.h"

namespace manager {

extern int32_t DldSysUndefSymbol;

// Exact port of walkLwsDemoOrientSecondary (RETAIL MANAGER 0x4027FA78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40277688 -- character class offsets
// UPGRADED: mods -- walkLwsDemoOrientSecondary is hookable
inline void walkLwsDemoOrientSecondary(uint8_t* outPos, uint8_t* outRoot, uint8_t* quats,
                                       ::manager::CharacterClass* charClass, uint8_t* targetAnim, int32_t count,
                                       int32_t animIdx, float rootWeight) {
    AOM_MOD_HOOK(walkLwsDemoOrientSecondary, outPos, outRoot, quats, charClass, targetAnim, count, animIdx, rootWeight);
    ::manager::CharacterClass* const cc = charClass;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const uint32_t base308 = static_cast<const uint32_t>(cc->additionMotions);               // 400c76dc
    int32_t n = static_cast<int32_t>(static_cast<const uint32_t>(cc->additionMotionCount));  // 400c76e8
    const int32_t n0 = n;
    int32_t valid = 0;
    for (int32_t k = 0; k < n0; ++k) {  // 400c7700..18
        if (static_cast<uint32_t>(ps2ptr<const ::manager::AdditionMotion>(base308 + k * 128)->state) !=
            static_cast<uint32_t>(::manager::kAdditionMotionFree))
            ++valid;
    }
    if (valid == 0)
        return;  // 400c771c

    float avgWeight = 1.0f;  // 400c7728
    if (static_cast<const uint32_t>(cc->averageAdditionMotions) != 0)
        avgWeight = ::vu0::ps2_div(avgWeight, static_cast<float>(valid));  // 400c7748
    if (n0 <= 0)
        return;  // 400c774c

    uint32_t slotAddr = base308;
    int32_t i = 0;
    do {
        ::manager::AdditionMotion* const am = ps2ptr<::manager::AdditionMotion>(slotAddr);
        if (am->state >= 0) {                                                      // 400c7764
            const uint32_t curAnimAddr = static_cast<uint32_t>(am->curAnimation);  // 400c776c
            {
                const uint32_t ref = curAnimAddr + 8u;  // 400c7770
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                uint32_t animRec = 0;
                if (base != 0 && base != undef)
                    animRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                if (animRec != static_cast<uint32_t>(reinterpret_cast<uintptr_t>(targetAnim))) {
                    ++i;  // 400c77c8 bnel slot
                    slotAddr += 128;
                    continue;
                }
            }
            const uint32_t row =
                static_cast<const uint32_t>(cc->additionMotions) + static_cast<uint32_t>(i) * 128;  // 400c77e4
            const uint32_t nodeBuffer = *reinterpret_cast<const uint32_t*>(
                ps2ptr<uint8_t>(cc->additionMotionNodeBuffers + static_cast<uint32_t>(i) * 4));  // 400c77f0
            ::manager::AdditionMotion* const rowRec = ps2ptr<::manager::AdditionMotion>(row);
            const float blendRatio = rowRec->blendRatio;  // 400c77f4
            uint32_t obj2 = 0;                            // 400c77cc..40
            {
                const uint32_t ref = curAnimAddr + 40u;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != undef)
                    obj2 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (static_cast<int32_t>(curAnimAddr) != -80) {      // 400c7848
                interpLwsDemoOrientAnim(outPos, outRoot, quats,  // 400c7868
                                        reinterpret_cast<uint8_t*>(&am->curAnimation), ps2ptr<uint8_t>(curAnimAddr),
                                        // The callee tests t1 against zero (0x400C71A4 movn s0,v1,s4):
                                        // an unresolved obj2 must stay null, not the page-0 shadow.
                                        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj2)),
                                        reinterpret_cast<uint8_t*>(rowRec->rootOffset),
                                        reinterpret_cast<uint8_t*>(rowRec->rootDelta), ps2ptr<uint8_t>(nodeBuffer),
                                        count, animIdx, rootWeight, avgWeight, blendRatio);
                n = static_cast<int32_t>(static_cast<const uint32_t>(cc->additionMotionCount));  // 400c7870
            }
        }
        ++i;              // 400c7874
        slotAddr += 128;  // 400c7880
    } while (i < n);  // 400c7878
}

}  // namespace manager
