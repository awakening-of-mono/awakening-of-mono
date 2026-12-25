#pragma once

#include <cstdint>
#include "../../kernel/kernel.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
namespace objlist_re {}  // namespace objlist_re
}  // namespace gamecore
namespace gamecore {
uint64_t GAMEUTIL_get_first_obj(uint32_t groupId);
namespace objlist_re {
// Exact port of SearchNearestObjByGroup (PREVIEW GAMECORE 0x40157E40):
// UPGRADED: mods -- SearchNearestObjByGroup is hookable
inline int32_t SearchNearestObjByGroup(uint32_t groupId, const void* posRef, uint32_t* outObj, float* outDist) {
    AOM_MOD_HOOK(SearchNearestObjByGroup, groupId, posRef, outObj, outDist);
    using namespace vu0;

    // 0x7FFFFFFF as a PS2 finite max-magnitude float (sentinel best distance).
    float bestDistSq = 3.4028235e38f;  // FLT_MAX; matches PS2 0x7FFFFFFF compare
    int32_t bestHandle = 0;            // s3 (return value)

    int32_t handle = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupId));  // s0
    int32_t lastVisited = 0;  // s1 — survives the loop for the Exit call below
    while (handle != 0) {
        lastVisited = handle;  // s1 = *(node) (host collapse: == node)
        ::manager::LayoutClass* const layoutObj =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));  // a2
        uint8_t* layout = reinterpret_cast<uint8_t*>(layoutObj);
        ::manager::LayoutClass* lc = layoutObj;

        // Object position from layout +0x134.
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        void* posPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(lc->posPtr.addr));  // v1
        vec4f objPos = load(posPtr);                                                      // vf4
        vec4f refPos = load(const_cast<void*>(posRef));                                   // vf5
        vec4f diff = vsub(objPos, refPos);                                                // vf6 = vf4-vf5
        vec4f sq = vmul(diff, diff);                                                      // vf6 = vf6*vf6
        float distSq = sq.x + sq.y + sq.z;                                                // vaddbc x.y, x.z

        int8_t active = lc->collisionEnable;  // lb v0,440

        if (active != 0 && distSq < bestDistSq) {                                  // c.olt.s + active
            *outObj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layout));  // 0x40157EE4 sw a2,0(s4)
            bestDistSq = distSq;
            bestHandle = handle;
        }

        handle = ::kernel::isysGroupForNext(handle);  // s0 = forNext
    }

    if (lastVisited != 0) {
        ::kernel::isysGroupForExit(lastVisited);
    }
    *outDist = bestDistSq;
    return bestHandle;
}

}  // namespace objlist_re
}  // namespace gamecore
