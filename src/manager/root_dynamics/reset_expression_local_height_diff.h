#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

namespace manager {

// Exact port of resetExpressionLocalHeightDiff (RETAIL MANAGER 0x40267650)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40262100 -- character class offsets
// UPGRADED: mods -- resetExpressionLocalHeightDiff is hookable
inline void resetExpressionLocalHeightDiff(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(resetExpressionLocalHeightDiff, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    int32_t skeletonRes = charClass->skeleton;
    int count = 0;
    if (skeletonRes != 0) {
        count = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRes))->ikCount;
        int32_t heightDiffs = charClass->expressionLocalHeightDiffs;
        float* hd = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(heightDiffs));
        for (int i = count - 1; i >= 0; i--) {
            hd[i] = 0.0f;
        }
    }
}

}  // namespace manager

#include "../character/character_obj.h"

#include "../character/character_class.h"
#include "../motion/motion_includes.h"
