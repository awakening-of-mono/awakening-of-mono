#pragma once
// UNRECOVERABLE: whether playerEffectManager returns a value.  v0 at `jr ra` is FlushCollisionFinder's
//   leftover on the state-5 path and stale on every other, and the delay slot is the frame teardown
//   `addiu sp,sp,5312`.  With no caller in the image nothing decides it.  CHOICE (a choice, not a
//   derivation): `void`.  Tie-breaker: every other arm leaves a different, meaningless value in v0.
//
// The t3 callback is a file-local function taken only by address (retail GAMECORE 0x401078F8), ported as
// checkCollisionResultFlags.
//
// TWO DIFFERENT CHARACTER CLASSES, AND THE BINARY MIXES THEM.  s2 holds GetCharacterClass of the
// ARGUMENT; s1 holds the same value unless the player is riding, in which case it is the HORSE's class.
// The state-7 and state-6 arms use s1 throughout, but the state-3 arm reads its float from s2 while
// passing s1's finder, and the state-2/4 arm reads +0x124 / +0xF0 / +0xC0 from s2.  While riding, those
// are DIFFERENT objects.  Reproduced exactly as written -- a binary bug is still the binary.
#include <cstdint>
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/character/character_class_struct.h"

namespace gamecore {

namespace player_effect_manager_re {
void DebugDispCollisionDB(std::int32_t collisionResult, std::int32_t mode);  // MANAGER 0x4029EE18
}  // namespace player_effect_manager_re

}  // namespace gamecore
namespace kernel {
inline void iosDlPushLayer(int32_t layer);
inline int32_t iosDlPopLayer();
inline int32_t getDrawScreenHeight();
}  // namespace kernel
namespace manager {
inline void iosInitKPrintfContext(float x, float y, float colorR, float colorG, float colorB, float colorA, void* ctx,
                                  uint32_t alpha, uint32_t dynamics);
inline void kprintfContext(void* ctx, const char* fmt, ...);
}  // namespace manager
namespace gamecore {

// Exact port of checkCollisionResultFlags (RETAIL GAMECORE 0x401078F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401070C0 -- identical body
// UPGRADED: mods -- checkCollisionResultFlags is hookable
inline std::int32_t checkCollisionResultFlags(std::int32_t collisionResult) {
    AOM_MOD_HOOK(checkCollisionResultFlags, collisionResult);
    const std::int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collisionResult)));
    const std::uint64_t attr = *::kernel::ps2mem::ps2ptr<const std::uint64_t>(static_cast<std::uint32_t>(attrAdr));
    const std::uint64_t masked = attr & ::manager::kCollisionAttrEtcMask;
    if (masked == ::manager::kCollisionEtcHorseAt)
        return 1;
    if (masked != ::manager::kCollisionEtcHorseAt2)
        return 0;
    return 1;
}

// Exact port of playerEffectManager (RETAIL GAMECORE 0x40101140), unnamed FUN_40101140
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40101178 -- class and finder offsets; a mode change is timed and
// the mode's name is printed for 3 seconds
// UPGRADED: mods -- playerEffectManager is hookable
inline void playerEffectManager(std::int32_t playerObj) {
    AOM_MOD_HOOK(playerEffectManager, playerObj);
    namespace re = player_effect_manager_re;

    // GAMECORE .data (s5 0x4022C290): the 8-state cell at +0x1C, the time of the last change at +0x30, the
    // mode-name table at +0x38; the name format is .rodata (s8 0x4022E5A0) +0xC0; gcGlobalVar+0x168 is the clock.
    std::int32_t* const stateCell = &collisionDispMode();
    float* const changeTime = &collisionDispModeChangeTime();
    const float* const clock = &gcGlobal()->systemTime;

    // The argument's character class; a zero class ends the function.
    const std::uintptr_t playerClass = reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj))));  // s2
    ::manager::CharacterClass* const playerClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(playerClass);
    if (playerClass == 0)
        return;

    // padManagerData + 0xFA0, bit 7 (a DATA import: the reloc's symbol name, not the decoded operand).
    if ((::manager::padManagerData()[1].state.pressed & ::kernel::kIosPadSquare) != 0) {
        // The signed `% 8` idiom, written out rather than folded to
        // `& 7`: `next = state + 1; t = (next < 0) ? next + 7 : next; state = next - (t>>3<<3)`.
        // `addiu v1,v1,8` is that `next + 7` (it adds 8 to the OLD value).
        const std::int32_t next = *stateCell + 1;
        const std::int32_t t = (next < 0) ? (*stateCell + 8) : next;
        *changeTime = *clock;
        *stateCell = next - ((t >> 3) << 3);
    }

    if (*clock - *changeTime < 3.0f) {
        alignas(16) std::uint8_t kctx[0x40];
        ::kernel::iosDlPushLayer(30);
        const float y = static_cast<float>(-::kernel::getDrawScreenHeight()) * 0.5f + 8.0f;
        ::manager::iosInitKPrintfContext(0.0f, y, 1.0f, 1.0f, 1.0f, 1.0f, kctx, 0, 1);
        const std::uint32_t name = collisionDispModeNameTable()[*stateCell];
        ::manager::kprintfContext(kctx, ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strCollisionDisplayFmt),
                                  ::kernel::ps2mem::ps2ptr<const char>(name));
        ::kernel::iosDlPopLayer();
    }

    // State 0 draws nothing.
    if (*stateCell == 0)
        return;

    // `daddu s1,s2,zero` is the jal's DELAY SLOT, so the class defaults to the player's before the horse is
    // known.
    std::uintptr_t dispClass = playerClass;  // s1
    ::manager::CharacterClass* dispClassObj = reinterpret_cast<::manager::CharacterClass*>(dispClass);
    const std::int32_t horseObj = static_cast<std::int32_t>(::gamecore::nico_GetPlayerCharacterRidingHorseObject(
        static_cast<std::uint64_t>(static_cast<std::uint32_t>(playerObj))));
    if (horseObj != 0) {
        dispClass = reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj))));
        dispClassObj = reinterpret_cast<::manager::CharacterClass*>(dispClass);
    }

    // The cell is reloaded for the `== 7` test and again in that branch's delay slot; the callees between
    // the loads are pure accessors, so the values agree.
    const std::int32_t state = *stateCell;

    if (state == 7) {
        // ---- Tint every finder entry by its attribute class ----
        // A PS2 address held in a 32-bit cell, widened to the host's flat 1:1 mapping.
        const std::uintptr_t finder = reinterpret_cast<uintptr_t>(&dispClassObj->collisionFinder);
        const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
        const std::int32_t countA = finderObj->entryCount;
        const std::int32_t countB = finderObj->capacity;
        // `slt` + `movn` -- s1 = min(countA, countB).
        std::int32_t n = (countB < countA) ? countB : countA;
        if (n == 0)
            return;
        --n;
        if (n == -1)
            return;
        // The entry list.  Entries are 8 bytes apart and the ENTRY ADDRESS itself is
        // what both callees receive -- not `*entry`, which is only the zero test.
        std::int32_t entry = static_cast<std::int32_t>(finderObj->entryArray.addr);
        for (;;) {
            // A zero first word skips the entry (branch-likely; its delay slot is
            // the same `addiu s1,s1,-1` the other arms run, so the count falls either way).
            if (*::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(entry)) != 0) {
                const std::int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(entry)));
                const std::uint64_t attr =
                    *::kernel::ps2mem::ps2ptr<const std::uint64_t>(static_cast<std::uint32_t>(attrAdr));
                const std::uint64_t cls = attr & 0x0600000000000000ULL;
                // The alpha is 0x3E4CCCCC, ONE ULP BELOW 0.2f (0x3E4CCCCD), so it is spelled as
                // a hex float; `0.2f` would not reproduce the word the binary loads.
                if (cls == 0x0200000000000000ULL) {
                    ::manager::DebugDispCollisionDBColor(1.0f, 1.0f, 0.0f, 0x1.999998p-3f,
                                                         reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(
                                                             static_cast<std::uint32_t>(entry))));
                } else if (cls > 0x0200000000000000ULL) {
                    if (cls == 0x0400000000000000ULL) {
                        ::manager::DebugDispCollisionDBColor(
                            0.0f, 1.0f, 0.0f, 0x1.999998p-3f,
                            reinterpret_cast<std::int32_t*>(
                                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(entry))));
                    } else if (cls == 0x0600000000000000ULL) {
                        ::manager::DebugDispCollisionDBColor(
                            1.0f, 0.0f, 0.0f, 0x1.999998p-3f,
                            reinterpret_cast<std::int32_t*>(
                                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(entry))));
                    }
                } else if (cls == 0) {
                    ::manager::DebugDispCollisionDBColor(0.0f, 0.0f, 1.0f, 0x1.999998p-3f,
                                                         reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(
                                                             static_cast<std::uint32_t>(entry))));
                }
            }
            --n;  // every arm
            entry += 8;
            if (n == -1)
                break;
        }
        return;
    }

    if (state == 6) {
        // ---- Dump only the entries whose class is 0xA'0000'0000 ----
        const std::uintptr_t finder = reinterpret_cast<uintptr_t>(&dispClassObj->collisionFinder);  // s2
        const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
        const std::int32_t countA = finderObj->entryCount;
        const std::int32_t countB = finderObj->capacity;
        std::int32_t n = (countB < countA) ? countB : countA;
        if (n != 0) {
            --n;
            if (n != -1) {
                std::int32_t entry = static_cast<std::int32_t>(finderObj->entryArray.addr);
                for (;;) {
                    if (*::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(entry)) != 0) {
                        const std::int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
                            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(entry)));
                        const std::uint64_t attr =
                            *::kernel::ps2mem::ps2ptr<const std::uint64_t>(static_cast<std::uint32_t>(attrAdr));
                        if ((attr & ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcDangerFloor) {
                            re::DebugDispCollisionDB(entry, 0);
                        }
                    }
                    --n;
                    entry += 8;
                    if (n == -1)
                        break;
                }
            }
        }
        ::manager::DebugDispCollisionFinder(reinterpret_cast<int*>(finder), 2, 0u);
        return;
    }

    if (state == 3) {
        ::manager::DebugDispCollisionFinderKeep(&dispClassObj->collisionFinderCount,
                                                playerClassObj->collisionSphere[3]);
        return;
    }

    std::int32_t mode;
    if (state == 2) {
        mode = 1;
    } else {
        // `xori v0,v1,4` + `movn s0,zero,v0` -- 2 when state == 4, else 0.
        mode = (state == 4) ? 2 : 0;
    }
    ::manager::DebugDispCollisionFinder(&dispClassObj->collisionFinderCount, mode, 0u);

    if (mode < 2) {
        ::manager::CharacterClass* const pc = playerClassObj;
        if (pc->layout.hasGeometryPointer != 0) {
            // `addiu v0,v0,-2` + `sltiu v0,v0,3` -- the field at +0xF0
            // is in [2,4].
            const std::uint32_t k = static_cast<std::uint32_t>(pc->layout.geometryPointer.state - 2);
            if (k < 3u) {
                std::uint8_t* const geo =
                    ::manager::GetGeometryPointerCollisionDB(&playerClassObj->layout.geometryPointer);
                // 0x3E3851EB, which is 0.18f to the word (0.18f == 0x3E3851EC is
                // one ULP ABOVE), so it is spelled as a hex float.
                ::manager::DebugDispCollisionDBShine(0x1.70a3d6p-3f, reinterpret_cast<std::int32_t*>(geo));
            }
        }
    }

    if (*stateCell != 5)
        return;

    static thread_local const std::uintptr_t s_finderWork =
        ::kernel::ps2mem::createPartition(sizeof(::manager::CollisionFinder), 0x10);
    std::uint8_t* const finderWork = reinterpret_cast<std::uint8_t*>(s_finderWork);
    // Low-4GB arena too: InitializeCollisionFinder stores both buffers into the finder's 32-bit
    // fields, which the finder calls below read back as addresses.
    static thread_local const std::uintptr_t s_finderBufs = ::kernel::ps2mem::createPartition(2048 + 3072, 0x10);
    std::uint8_t* const entryBuf = reinterpret_cast<std::uint8_t*>(s_finderBufs);
    std::uint8_t* const recordBuf = reinterpret_cast<std::uint8_t*>(s_finderBufs + 2048);
    ::manager::InitializeCollisionFinder(reinterpret_cast<std::uint32_t*>(finderWork), entryBuf, recordBuf, 256, -1);

    ::manager::CharacterClass* const dc = dispClassObj;
    const std::int32_t idx = static_cast<std::int32_t>(dc->characterType);
    ::manager::GetCollisionDBCallBack(
        reinterpret_cast<std::uint32_t*>(finderWork),                                             // a0
        static_cast<std::uint32_t>(dc->characterTypeGroups + (idx << 2)),                         // a1
        reinterpret_cast<const float*>(static_cast<std::uintptr_t>(dc->layout.posPtr.addr)),      // a2
        reinterpret_cast<const float*>(static_cast<std::uintptr_t>(dc->layout.prevPosPtr.addr)),  // a3
        dc->collisionRadius,                                                                      // f12
        0u, 0u, 0u,                                                                               // t0, t1, t2
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::checkCollisionResultFlags),  // t3 (checkCollisionResultFlags)
        nullptr);                                                               // sp[0]

    ::manager::DebugDispCollisionFinder(reinterpret_cast<int*>(finderWork), 0, 0u);
    ::manager::FlushCollisionFinder(reinterpret_cast<std::int32_t*>(finderWork));
}

}  // namespace gamecore
