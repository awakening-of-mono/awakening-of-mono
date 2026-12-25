#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — nico_IK_getParentPoint's source
#include "../../kernel/isys/sheet_header_struct.h"
#include "seamless_common_layout_struct.h"

extern "C" std::int32_t aomcc_seamlessCommonLayout_execInitFunc(std::uint32_t ps2CodeWord,
                                                                std::uint32_t row);  // link_bridges.h

namespace gamecore {
// Exact port of initSeamlessCommonLayout (PREVIEW GAMECORE 0x40111970)
// UPGRADED: mods -- initSeamlessCommonLayout is hookable
inline void initSeamlessCommonLayout(int layoutPtr) {
    AOM_MOD_HOOK(initSeamlessCommonLayout, layoutPtr);
    const ::kernel::SheetHeader* const sheet =
        reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<intptr_t>(layoutPtr));
    int i = static_cast<int>(sheet->count) - 1;  // 40111988 lw s1,12(a0); 4011198c addiu -1
    if (i == -1)
        return;                            // 40111990 beq s1,v0
    int elem = static_cast<int>(sheet->dataAdrs);  // 40111994 lw s0,16(a0), the beq delay slot

    do {
        const int result = aomcc_seamlessCommonLayout_execInitFunc(
            ::kernel::ps2mem::ps2ptr<SeamlessCommonLayout>(static_cast<std::uint32_t>(elem))->initFunc,
            static_cast<std::uint32_t>(elem));              // 401119a0 lw v0,8(s0); 401119a8 jalr ra,v0
        --i;                                                // 401119ac, the jalr delay slot
        reinterpret_cast<SeamlessCommonLayout*>(static_cast<intptr_t>(elem))->stageNumber =
            result;                                         // 401119b0 sw v0,4(s0)
        elem += 12;                                         // 401119b8, the bne delay slot
    } while (i != -1);  // 401119b4 bne s1,s2
}

}  // namespace gamecore
