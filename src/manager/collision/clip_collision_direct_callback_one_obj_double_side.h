#pragma once
// Exact port of ClipCollisionDirectCallBackOneObjDoubleSide (RETAIL MANAGER 0x402B8298)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AB250 -- still OneObj's code (retail 0x402B3BD8), slot 5 unread
// UNRECOVERABLE: the TYPE and MEANING of argument slot 5. Its POSITION is fully
// determined (it is what pushes cb1/cb2/cb3 to t1/t2/t3 and cbParam to the stack),
// but the body never reads it and no caller anywhere in the game supplies it, so no
// observation can fix what it holds. It is declared here as `int dbConfig` on the
// tie-breaker that slot 5 is exactly where the working sibling 0x402AA720 carries
// its dbConfig, and that name keeps the two DoubleSide signatures consistent for any
// future caller. Nothing reads it, so the choice cannot change behaviour; it can only
// be wrong about intent.

#include <cstdint>

#include "clip_collision_direct_callback_one_obj.h"  // ClipCollisionDirectCallBackOneObj
                                                     // (RETAIL MANAGER 0x402B3BD8) — the body
                                                     // this function's code IS.

namespace manager {

inline std::int64_t ClipCollisionDirectCallBackOneObjDoubleSide(unsigned char* outResult, float const* dirVec,
                                                                float* rayStruct, unsigned long long layoutHandle,
                                                                int dbConfig, int cb1, int cb2, int cb3, int cbParam) {
    return ::manager::ClipCollisionDirectCallBackOneObj(outResult, dirVec, rayStruct, layoutHandle, cb1, cb2, cb3,
                                                        cbParam);
}

}  // namespace manager
