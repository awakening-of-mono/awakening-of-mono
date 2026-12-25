#pragma once
#include <cstring>
#include "demo_flow_decls.h"
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f / load / vsub / vmul
#include "../../kernel/memory/ps2_memory.h"    // kernel::ps2mem::ps2lowp
#include "../../manager/geometry/layout_class_struct.h"
#include "../player/weapon/arrow_node_struct.h"

// Exact port of getSoundBowPos (RETAIL GAMECORE 0x40134618)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FC30 -- 0xD0 arrow node: layout +0x94, kind +0x48, s16 state +0xA0, link +0xC0
// UPGRADED: mods -- getSoundBowPos is hookable
inline bool getSoundBowPos(uint32_t* outPos, float (*refPos)[4]) {
    AOM_MOD_HOOK(getSoundBowPos, outPos, refPos);
    ::kernel::isysGetThisSubThread();

    // .data(8)+0xF74 holds 0x7FFFFFFF, the R5900's max finite; as a host float it is NaN.
    const float kNoBowSentinel = 3.4028235e38f;
    int32_t node = reinterpret_cast<int32_t&>(arrowActiveHead());
    float minDistSq = kNoBowSentinel;

    while (node != 0) {
        ::gamecore::ArrowNode* const n = ::kernel::ps2mem::ps2ptr<::gamecore::ArrowNode>(static_cast<uint32_t>(node));
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(n->layoutObj));
        const int32_t next = static_cast<int32_t>(n->next.addr);

        if (n->kind == ::gamecore::kArrowKindSoundBow && n->state == ::gamecore::kArrowStateFlight) {
            uint32_t* const pos = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(lc->posPtr.addr));
            vu0::vec4f d =
                vu0::vmul(vu0::vsub(vu0::load(pos), vu0::load(refPos)), vu0::vsub(vu0::load(pos), vu0::load(refPos)));
            d.x = vu0::vaddbc_y(d, d).x;
            d.x = vu0::vaddbc_z(d, d).x;
            if (d.x < minDistSq) {
                std::memcpy(outPos, pos, 16);
                minDistSq = d.x;
            }
        }
        node = next;
    }
    return minDistSq != kNoBowSentinel;
}
