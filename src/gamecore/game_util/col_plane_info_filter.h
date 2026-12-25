#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include "game_util_decls.h"
#include "../math/time_float_speed.h"
#include "../../manager/character/character_class_struct.h"
#include "../camera/camera_slope_cntrl_struct.h"

namespace gamecore {

// Exact port of GAMEUTIL_init_col_plane_info_filter (PREVIEW GAMECORE 0x401096F0):
// UPGRADED: mods -- GAMEUTIL_init_col_plane_info_filter is hookable
inline void GAMEUTIL_init_col_plane_info_filter(float p1, float p2, char* work) {
    AOM_MOD_HOOK(GAMEUTIL_init_col_plane_info_filter, p1, p2, work);
    ::gamecore::ColPlaneInfoFilter* const f = reinterpret_cast<::gamecore::ColPlaneInfoFilter*>(work);
    f->unused_00 = 0;
    f->unused_04 = 0;
    f->exist = 0;
    f->colAttr = 0;

    std::memcpy(f->plane, ::YUnitVector, 0x10);   // 0x40109720 lq / 0x40109724 sq v0,32(a1)
    std::memcpy(f->position, ::ZeroPoint, 0x10);  // 0x40109728 lq / 0x4010972c sq v1,48(a1)
    std::memcpy(f->objPos, ::ZeroPoint, 0x10);    // 0x40109730 lq / 0x40109738 sq v0,64(a1)

    f->nonexistenceTime = 0.0f;
    f->geometryP = 0;
    f->updated = 0;
    f->distanceSq = 0.0f;
    f->keepMotion = 0;

    f->updateDistance = p1;  // 0x40109760 swc1 f12,112(a0)
    f->eraseTime = p2;       // 0x40109758 swc1 f13,116(a0)
}

// Exact port of GAMEUTIL_constructor_col_plane_info_filter (PREVIEW GAMECORE 0x401096D0)
// UPGRADED: mods -- GAMEUTIL_constructor_col_plane_info_filter is hookable
inline void GAMEUTIL_constructor_col_plane_info_filter(char* work) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_col_plane_info_filter, work);
    GAMEUTIL_init_col_plane_info_filter(0.0f, 0.0f, work);
}

// Exact port of GAMEUTIL_doit_col_plane_info_filter (RETAIL GAMECORE 0x401089A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401080B0 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_doit_col_plane_info_filter is hookable
//   UNRECOVERABLE: the ORDER of the float relative to the two pointers in the C prototype.
//   PS2 EABI draws a0..a3 and $f12..$f19 from INDEPENDENT pools, so
//   `f(float, void*, void*)` and `f(void*, void*, float)` compile to byte-identical code here
//   and the binary cannot decide between them.  CHOICE (and it is a choice): FLOAT FIRST, to
//   match the rest of this family as the tree already spells it --
//   GAMEUTIL_init_col_plane_info_filter(float, float, char*) above and
//   GAMEUTIL_set_parameter_col_plane_info_filter(float, float, char*) -- and the two existing
//   declarations that already use it.  The third declaration spelled it pointers-first and is
//   brought onto this spelling with the same commit, so ONE prototype exists tree-wide.
//
//   Branch-likely delay slots that decide a store:
//     0x40108114 `sw a1,104(s0)` only when bit 9 is set
//     0x4010818C `sw zero,108(s0)` only when work+0x68 is the class cell
inline void GAMEUTIL_doit_col_plane_info_filter(float deltaTime, uintptr_t filterWork, uintptr_t planeInfo) {
    AOM_MOD_HOOK(GAMEUTIL_doit_col_plane_info_filter, deltaTime, filterWork, planeInfo);
    ::gamecore::ColPlaneInfoFilter* const dstObj = reinterpret_cast<::gamecore::ColPlaneInfoFilter*>(filterWork);
    using namespace vu0;

    uint8_t* const src = reinterpret_cast<uint8_t*>(planeInfo);  // s1 = a1

    dstObj->updated = 0;        // 0x401080D4
    dstObj->distanceSq = 0.0f;  // 0x401080D8

    const int32_t srcState = *reinterpret_cast<int32_t*>(src + 0x04);  // 0x401080DC s2

    if (srcState != 1) {  // 0x401080E0 bne s2,1
        // ---- 0x401081F8..0x40108264: full reset, then the tail call ----
        dstObj->unused_00 = 0;  // 0x401081F8
        dstObj->unused_04 = 0;  // 0x40108200
        dstObj->exist = 0;      // 0x40108208
        dstObj->colAttr = 0;    // 0x40108210 sd zero,16(s0)

        // The reloc NAMES; values from the KERNEL export table, the same two constants and the
        // same materialisation GAMEUTIL_init_col_plane_info_filter uses above.

        const float updateDist = dstObj->updateDistance;   // 0x40108218 lwc1 f12,112(s0)
        std::memcpy(dstObj->plane, ::YUnitVector, 0x10);   // 0x4010821C/0x40108224
        const float eraseTime = dstObj->eraseTime;         // 0x40108220 lwc1 f13,116(s0)
        std::memcpy(dstObj->position, ::ZeroPoint, 0x10);  // 0x4010822C/0x40108234
        std::memcpy(dstObj->objPos, ::ZeroPoint, 0x10);    // 0x4010823C/0x40108248
        dstObj->nonexistenceTime = 0.0f;                   // 0x40108244
        dstObj->geometryP = 0;                             // 0x4010824C
        dstObj->updated = 0;                               // 0x40108250
        dstObj->distanceSq = 0.0f;                         // 0x40108254
        dstObj->keepMotion = 0;                            // 0x40108258

        dstObj->updateDistance = updateDist;  // 0x40109760 swc1 f12,112(a0)
        dstObj->eraseTime = eraseTime;        // 0x40109758 swc1 f13,116(a0)
        return;
    }

    // 0x401080E8..0x4010811C: adopt the plane's character-class cell when its bit 8 is set.
    int32_t classCell = 0;                                        // 0x401080F0 a1 = 0
    const int32_t obj = *reinterpret_cast<int32_t*>(src + 0x00);  // 0x401080E8
    if (obj != 0) {                                               // 0x401080EC beq a0,zero
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        classCell = cc->latestMotion;
        if (classCell != 0) {  // 0x40108100 beql a1,zero
            const uint32_t bits = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(
                static_cast<uintptr_t>(static_cast<uint32_t>(classCell)) + 0x6c));  // 0x40108108
            if (((bits >> 8) & 1u) == 1u) {                                         // 0x40108A04 srl 8
                dstObj->keepMotion = classCell;                                     // 0x40108118
            }
        }
    }

    const int32_t srcActive = *reinterpret_cast<int32_t*>(src + 0x08);  // 0x4010811C

    if (srcActive == 0) {  // 0x40108120 beql v0,zero
        // ---- 0x401081D8..0x401081F4: no contact this frame -- age the hold timer ----
        float held = dstObj->nonexistenceTime;  // 0x40108124 (delay slot)
        const float limit = dstObj->eraseTime;  // 0x401081D8
        held = held + deltaTime;                // 0x401081DC add.s f0,f0,f20
        dstObj->nonexistenceTime = held;        // 0x401081E8 ALWAYS
        if (limit <= held) {                    // 0x401081E0 c.ole.s ; bc1f
            dstObj->exist = 0;                  // 0x401081EC
        }
        dstObj->geometryP = 0;  // 0x401081F4 ALWAYS
        return;                 // 0x401081F0 -> 0x40108268
    }

    // ---- 0x40108128..0x40108190: decide whether the new plane replaces the held one ----
    bool adopt = true;
    if (dstObj->exist != 0) {                         // 0x40108128/0x4010812C beql
        const float radius = dstObj->updateDistance;  // 0x40108134
        if (!(radius <= 0.0f)) {                      // 0x4010813C/0x40108140 bc1tl
            // 0x40108148..0x40108168: |dst.pos - src.pos|^2, summed into lane x.
            const vec4f diff = vsub(load(dstObj->position), load(src + 0x30));  // vsub.xyzw vf7,vf5,vf6
            vec4f sq = vmul(diff, diff);                                        // vmul.xyz vf7,vf7,vf7
            sq.w = diff.w;                                                      // .xyz mask leaves w untouched
            sq.x = sq.x + sq.y;                                                 // vaddbc.x.y vf7,vf7,vf7
            sq.x = sq.x + sq.z;                                                 // vaddbc.x.z vf7,vf7,vf7
            const float distSq = qmfc2_x(sq);                                   // qmfc2 v0,vf7 ; mtc1 v0,f0
            dstObj->distanceSq = distSq;                                        // 0x4010817C ALWAYS
            if (!(radius * radius <= distSq)) {                                 // 0x40108170/74/78 bc1t
                const int32_t held = dstObj->keepMotion;                        // 0x40108180
                if (held == 0) {                                                // 0x40108184 beq
                    adopt = false;                                              // -> 0x401081C4
                } else if (held == classCell) {                                 // 0x4010818C beql
                    adopt = false;                                              // -> 0x401081C8
                }
            }
        }
    }

    if (adopt) {
        // ---- 0x40108194..0x401081C0 ----
        dstObj->colAttr = *reinterpret_cast<uint64_t*>(src + 0x10);  // ld/sd 16
        std::memcpy(dstObj->plane, src + 0x20, 0x10);                // lq/sq 32
        std::memcpy(dstObj->position, src + 0x30, 0x10);             // lq/sq 48
        dstObj->updated = 1;                                         // 0x401081B4 sw a0,96(s0)
        std::memcpy(dstObj->objPos, src + 0x40, 0x10);               // lq/sq 64
        dstObj->keepMotion = 0;                                      // 0x401081BC
    }
    // Every route reaches this store: 0x401081C4 on the copy arm and the held==0 arm, and the
    // 0x40108190 delay slot on the held==classCell arm.
    dstObj->nonexistenceTime = 0.0f;
    // v1 is 1 on all three routes (0x40108188 or 0x401081C0), so this is unconditional.
    dstObj->exist = 1;                                            // 0x401081C8
    dstObj->geometryP = *reinterpret_cast<int32_t*>(src + 0x50);  // 0x401081CC/0x401081D4
}

}  // namespace gamecore
