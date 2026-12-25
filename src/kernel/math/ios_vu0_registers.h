#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosInitPushPosVuSema (PREVIEW KERNEL 0x4000C8E8):
// Exact port of iosInitPushPosVuSema (PREVIEW KERNEL 0x4000C8E8)
// UPGRADED: mods -- iosInitPushPosVuSema is hookable
inline void iosInitPushPosVuSema() {
    AOM_MOD_HOOK(iosInitPushPosVuSema);
    vu0PushPopSema() = iosCreateSema(1, 1);
}

// Exact port of iosPopVu0Registers (PREVIEW KERNEL 0x4000C7C0), 73 words 0x4000C7C0..0x4000C8E0;
// UPGRADED: mods -- iosPopVu0Registers is hookable
inline void iosPopVu0Registers() {
    AOM_MOD_HOOK(iosPopVu0Registers);
    iosDI();  // 4000c7c8 jal 0x40000d38

    Mat4& cur = getMatrixState().current;  // vf1..vf4

    // block A -- odd order, so vf1..vf4 come from slots 3..6
    const std::uint8_t* const blkA = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(
        static_cast<std::uint32_t>(cell::kernel::vu0SaveBlockA));  // 4000c7d0/d4
    std::memcpy(cur.m[0], blkA + 48, 16);
    std::memcpy(cur.m[1], blkA + 64, 16);
    std::memcpy(cur.m[2], blkA + 80, 16);
    std::memcpy(cur.m[3], blkA + 96, 16);

    // block B -- natural order, loaded SECOND, so these are the values that win
    const std::uint8_t* const blkB = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(
        static_cast<std::uint32_t>(cell::kernel::vu0SaveBlockB));  // 4000c854/58
    std::memcpy(cur.m[0], blkB + 0, 16);
    std::memcpy(cur.m[1], blkB + 16, 16);
    std::memcpy(cur.m[2], blkB + 32, 16);
    std::memcpy(cur.m[3], blkB + 48, 16);

    iosEI();  // 4000c8dc j 0x40000db0 -- TAIL CALL
}

// Exact port of iosPopVu0RegistersFromWork (PREVIEW KERNEL 0x4000BF40)
// ⚠ UNRECOVERABLE: the return type and the argument's C type, both for the same reasons as the
// UPGRADED: mods -- iosPopVu0RegistersFromWork is hookable
//   save half and resolved the same way.
//   (1) `addiu v0,a0,512` leaves a0+512 in v0, which is also the EABI return register, so the
//       disassembly cannot tell "void, v0 used as a scratch base pointer" from "returns a0+512".
//       CHOICE: void.  Tie-breaker -- CreateLayoutObjVU0Secure demonstrably discards it (v0 is
//       clobbered by the `jal 0x402bfa58` at 0x40276d74 and rewritten by `lbu v0,8(s0)` at
//       0x40276d7c, with no read in between), and the existing declarations say void.
//       ⚠ add_particle_segment is NOT evidence either way: it falls straight into its epilogue
//       (0x402c1094..0x402c10b8) and never writes v0 again, which is what a void caller of a
//       void callee looks like, but is equally consistent with both being non-void.
//   (2) a0 is only ever a load base, so its element type never shows.  CHOICE: void*.
//       Tie-breaker -- the in-tree call site's declaration (manager/collision/collision_edge_intersection.h:992) already
//       uses void* and passes a uint8_t[1072], and the save half chose void* on the same grounds.
inline void iosPopVu0RegistersFromWork(void* work) {
    AOM_MOD_HOOK(iosPopVu0RegistersFromWork, work);
    std::uint8_t* const blkB = static_cast<std::uint8_t*>(work);
    std::uint8_t* const blkA = blkB + 512;  // 4000bf40 addiu v0,a0,512

    Mat4& cur = getMatrixState().current;  // vf1..vf4

    // block A -- odd order, so vf1..vf4 come from slots 3..6
    std::memcpy(cur.m[0], blkA + 48, 16);
    std::memcpy(cur.m[1], blkA + 64, 16);
    std::memcpy(cur.m[2], blkA + 80, 16);
    std::memcpy(cur.m[3], blkA + 96, 16);

    // block B -- natural order, loaded SECOND, so these are the values that win
    std::memcpy(cur.m[0], blkB + 0, 16);
    std::memcpy(cur.m[1], blkB + 16, 16);
    std::memcpy(cur.m[2], blkB + 32, 16);
    std::memcpy(cur.m[3], blkB + 48, 16);
}

// Exact port of iosPushVu0Registers (PREVIEW KERNEL 0x4000C6A0), 72 words 0x4000C6A0..0x4000C7BC;
// UPGRADED: mods -- iosPushVu0Registers is hookable
inline void iosPushVu0Registers() {
    AOM_MOD_HOOK(iosPushVu0Registers);
    iosDI();  // 4000c6a8 jal 0x40000d38

    const Mat4& cur = getMatrixState().current;  // vf1..vf4

    // block A -- odd order, so vf1..vf4 land in slots 3..6
    std::uint8_t* const blkA =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::kernel::vu0SaveBlockA));  // 4000c6b0/b4
    std::memcpy(blkA + 48, cur.m[0], 16);
    std::memcpy(blkA + 64, cur.m[1], 16);
    std::memcpy(blkA + 80, cur.m[2], 16);
    std::memcpy(blkA + 96, cur.m[3], 16);

    // block B -- natural order
    std::uint8_t* const blkB = blkA - 512;
    std::memcpy(blkB + 0, cur.m[0], 16);
    std::memcpy(blkB + 16, cur.m[1], 16);
    std::memcpy(blkB + 32, cur.m[2], 16);
    std::memcpy(blkB + 48, cur.m[3], 16);

    iosEI();  // 4000c7b8 j 0x40000db0 -- TAIL CALL
}

// Exact port of iosPushVu0RegistersToWork (PREVIEW KERNEL 0x4000BE38)
// ⚠ UNRECOVERABLE: the return type and the argument's C type are both undecidable here.
// UPGRADED: mods -- iosPushVu0RegistersToWork is hookable
//   (1) `addiu v0,a0,512` leaves a0+512 in v0, which is also the EABI return register, so the
//       disassembly cannot tell "void, v0 used as a scratch base pointer" from "returns a0+512".
//       CHOICE: void.  Tie-breaker -- both retail call sites discard v0 (0x40276d58 and
//       0x402c0fb0 overwrite it without reading), and the existing declarations say void.
//   (2) a0 is only ever a store base, so its element type never shows.  CHOICE: void*.
//       Tie-breaker -- the one in-tree call site's declaration (manager/collision/collision_edge_intersection.h:990)
//       already uses void* and passes a uint8_t[1072].
//
// ✅ FOLLOW-UP DONE 2026-09-02: iosPopVu0RegistersFromWork (0x4000BF40, retail 0x4000BFD8) is
//   ported above, and the "exact mirror" description this note predicted was confirmed against
//   both images rather than inherited -- same `addiu v0,a0,512`, 62 `lqc2` in the same two
//   layouts, block B loaded second so block B's values win.  Its zero-argument declaration is
//   widened too.  The pair is now real in both directions, which does change runtime behaviour:
//   the current matrix is restored across the window instead of only being saved.
inline void iosPushVu0RegistersToWork(void* work) {
    AOM_MOD_HOOK(iosPushVu0RegistersToWork, work);
    std::uint8_t* const blkB = static_cast<std::uint8_t*>(work);
    std::uint8_t* const blkA = blkB + 512;  // 4000be38 addiu v0,a0,512

    const Mat4& cur = getMatrixState().current;  // vf1..vf4

    // block A -- odd order, so vf1..vf4 land in slots 3..6
    std::memcpy(blkA + 48, cur.m[0], 16);
    std::memcpy(blkA + 64, cur.m[1], 16);
    std::memcpy(blkA + 80, cur.m[2], 16);
    std::memcpy(blkA + 96, cur.m[3], 16);

    // block B -- natural order, so vf1..vf4 land in slots 0..3
    std::memcpy(blkB + 0, cur.m[0], 16);
    std::memcpy(blkB + 16, cur.m[1], 16);
    std::memcpy(blkB + 32, cur.m[2], 16);
    std::memcpy(blkB + 48, cur.m[3], 16);
}

}  // namespace kernel
