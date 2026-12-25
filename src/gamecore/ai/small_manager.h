#pragma once

#include <cstdint>
#include "../gamestat/game_flags.h"
#include "small_manager_work_struct.h"
#include "small_manager_globals_struct.h"

namespace gamecore {

// Exact port of setSmallManagerSystemLock (PREVIEW GAMECORE 0x401A1D40)
// `lui v0,2 / sw a0,-0x4B70(v0)` is sect-11 HI16 0x20000 + LO16 -0x4B70 = kGcBss+0x1B490: the
// small-manager pool (kGcBss+0x1A0C0) +0x13D0, the word initSmallManager clears and
// updateSmallManager tests.
// UPGRADED: mods -- setSmallManagerSystemLock is hookable
inline void setSmallManagerSystemLock(uint32_t lockValue) {
    AOM_MOD_HOOK(setSmallManagerSystemLock, lockValue);
    reinterpret_cast<uint32_t&>(smallManagerSystemLock()) = lockValue;
}

// Exact port of setTailCutTime (RETAIL GAMECORE 0x401B5C20)
// UPGRADED: mods -- setTailCutTime is hookable
inline void setTailCutTime() {
    AOM_MOD_HOOK(setTailCutTime);
    std::int64_t clockRecord = 0;
    ::kernel::iosGetClock(&clockRecord);                                    // 401a1cf4, v0 discarded
    const std::int64_t second = ::kernel::iosGetClockSecond(&clockRecord);  // 401a1d04
    _gameWorkSet(9, static_cast<int32_t>(second >> 32));                    // 401a1d1c, a1 = dsra32 v0
    _gameWorkSet(10, static_cast<int32_t>(second));                         // 401a1d28, a1 = low word
}

// Exact port of smallManagerResetSlots (RETAIL GAMECORE 0x401B3EB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A05B8 -- stage-object node +0x50/+0x52 halfwords, +0x54 lock word
// UPGRADED: mods -- smallManagerResetSlots is hookable
// The seed word (0x40232730) is 0x7FFFFFFF, the R5900's largest finite float and a NaN on the host:
// the host stores the bits.
inline void smallManagerResetSlots(void* pool, int count, int index) {
    AOM_MOD_HOOK(smallManagerResetSlots, pool, count, index);
    SmallManager* const sm = static_cast<SmallManager*>(pool);

    sm->list244.count = 0;
    sm->list244.head = 0;
    sm->list244.tail = 0;
    sm->list238.tail = 0;
    sm->list238.count = 0;
    sm->list238.head = 0;
    sm->list00.count = 0;

    constexpr uint32_t kSeedBits = 0x7FFFFFFFu;

    for (int32_t k = 0; k < 10; ++k) {
        SmallManagerCandidate* const rec = &sm->list00.entries04[k];
        rec->area = -1;
        rec->pointIndex = -1;
        reinterpret_cast<uint32_t&>(rec->distSq) = kSeedBits;
        rec->point = 0;
        rec->list10.count = 0;
        rec->list10.head = 0;
        rec->list10.tail = 0;
    }

    sm->poolIndex = index;
    sm->nodeCount = count;

    if (count > 0) {
        int32_t remaining = count;
        SmallManagerNode* slot = sm->nodes250;
        do {
            // The binary tests the slot address, which is never null.
            if (slot != nullptr) {
                const uint32_t tail = sm->list244.tail;
                const uint32_t slotCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot));
                if (tail == 0) {
                    sm->list244.head = slotCell;
                } else {
                    ::kernel::ps2mem::ps2ptr<SmallManagerNode>(tail)->next = slotCell;
                }
                slot->next = 0;
                sm->list244.tail = slotCell;
                sm->list244.count = sm->list244.count + 1;
            }
            --remaining;
            slot->obj = 0;
            slot->secondPartObj = 0;
            slot->stageLoadRequested = 0;
            slot->flagId = -1;
            slot->tailsFlagSet = 0;
            slot->locked = 0;
            slot->area = -1;
            slot->pointIndex = -1;
            ++slot;
        } while (remaining != 0);
    }

    int32_t i = count;
    if (i < 20) {
        SmallManagerNode* slot = &sm->nodes250[i];
        do {
            ++i;
            slot->obj = 0;
            slot->secondPartObj = 0;
            slot->stageLoadRequested = 0;
            slot->flagId = -1;
            slot->tailsFlagSet = 0;
            slot->locked = 0;
            slot->area = -1;
            slot->pointIndex = -1;
            ++slot;
        } while (i < 20);
    }
}

// Exact port of initSmallManager (RETAIL GAMECORE 0x401B59C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1A98 -- the +0x13D0 word starts at 1 (was 0)
// UPGRADED: mods -- initSmallManager is hookable
inline void initSmallManager() {
    AOM_MOD_HOOK(initSmallManager);
    // smallManagerResetSlots is DEFINED at namespace scope directly above, so it must NOT
    // be re-declared block-scope here -- a call bound through a block-scope
    // `extern` does not emit the inline definition.

    uint8_t* const base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::smallObjPoolA));

    smallManagerResetSlots(base, 10, 0);
    smallManagerResetSlots(base + sizeof(SmallManager), 20, 1);
    reinterpret_cast<SmallManagerGlobals*>(base)->active = 0;
    reinterpret_cast<SmallManagerGlobals*>(base)->systemLock = 1;
}

// Defined in stage/stage_slot_unload.h (0x401a1e48).  A
// NAMESPACE-scope declaration ahead of the caller, deliberately -- a block-scope `extern` here
// would not make MSVC emit the inline COMDAT when the definition lands later in the TU.
void unloadAllStageSlots(uintptr_t smallManager);

// Exact port of terminateSmallManager (PREVIEW GAMECORE 0x401A1AE8)
// UPGRADED: mods -- terminateSmallManager is hookable
extern "C" inline void terminateSmallManager() {
    AOM_MOD_HOOK(terminateSmallManager);
    const uintptr_t base = cell::gamecore::smallObjPoolA;

    unloadAllStageSlots(base);                         // 401a1afc / 401a1b00
    unloadAllStageSlots(base + sizeof(SmallManager));  // 401a1b04 / 401a1b10 (tail jump)
}

// Exact port of getSObjNode (PREVIEW GAMECORE 0x401A1B18)
// UPGRADED: mods -- getSObjNode is hookable
extern "C" inline int32_t* getSObjNode(int32_t obj) {
    AOM_MOD_HOOK(getSObjNode, obj);
    // sect-11 (NOBITS) load base 0x4020FA00 + the two relocation addends derived above.
    static constexpr uintptr_t kPoolA = cell::gamecore::smallObjPoolA;  // 0x4020FA00 + 0x1A0C0
    static constexpr uintptr_t kPoolB = cell::gamecore::smallObjPoolB;  // 0x4020FA00 + 0x1AAA0

    int32_t pass = 0;  // 401a1b18
    do {
        uintptr_t base = (pass == 0) ? kPoolA : kPoolB;  // 401a1b2c movn v1,v0,t1

        int32_t index = 0;                                                       // 401a1b38
        const int32_t count = reinterpret_cast<SmallManager*>(base)->nodeCount;  // 401a1b30
        if (count > 0) {                                                         // 401a1b34 blez
            // 401a1b40 hoists the count into t0; the loop compares against that copy.
            auto* next_value = &reinterpret_cast<SmallManager*>(base)->nodes250[0].obj;  // 401a1b3c
            auto* node = &reinterpret_cast<SmallManager*>(base)->nodes250[0].obj;        // 401a1b44
            int32_t value = *next_value;                                                 // 401a1b48
            while (true) {
                next_value += 0x18;  // 401a1b50 addiu a2,a2,96
                if (obj == value) {  // 401a1b58 beq a0,v1
                    return node;     // v0 was copied from a1 at 401a1b54,
                }  // i.e. BEFORE the 401a1b5c increment
                index++;               // 401a1b60
                if (count <= index) {  // 401a1b64 slt v0,a3,t0
                    break;
                }
                value = *next_value;  // 401a1b70 (bnel delay slot)
                node += 0x18;         // 401a1b5c addiu a1,a1,96
            }
        }
        pass++;  // 401a1b74
    } while (pass < 2);  // 401a1b78 slti v0,t1,2
    return nullptr;  // 401a1b84 daddu v0,zero,zero
}

// Exact port of getSObjNodeBySubObj (PREVIEW GAMECORE 0x401A1B90)
// UPGRADED: mods -- getSObjNodeBySubObj is hookable
extern "C" inline int32_t getSObjNodeBySubObj(int32_t subObj) {
    AOM_MOD_HOOK(getSObjNodeBySubObj, subObj);
    // sect-11 (NOBITS) load base + the two relocation addends derived above.
    static constexpr uintptr_t kPoolA = cell::gamecore::smallObjPoolA;  // 0x4020FA00 + 0x1A0C0
    static constexpr uintptr_t kPoolB = cell::gamecore::smallObjPoolB;  // 0x4020FA00 + 0x1AAA0

    int32_t pass = 0;
    do {
        uintptr_t base = (pass == 0) ? kPoolA : kPoolB;  // 401a1ba4 movn v1,v0,t1

        int32_t index = 0;                                                       // 401a1bb0
        const int32_t count = reinterpret_cast<SmallManager*>(base)->nodeCount;  // 401a1ba8
        if (count > 0) {                                                         // 401a1bac blez
            // 401a1bb4 hoists the count into t0 and the loop compares against THAT, so the
            // limit is read once per pass, not re-read per iteration.
            auto* next_value = &reinterpret_cast<SmallManager*>(base)->nodes250[0].secondPartObj;  // 401a1bb8
            int32_t node = static_cast<int32_t>(
                reinterpret_cast<uintptr_t>(&reinterpret_cast<SmallManager*>(base)->nodes250[0]));  // 401a1bbc
            int32_t value = *next_value;                                                            // 401a1bc0
            while (true) {
                next_value += 0x18;     // 401a1bc8 addiu a2,a2,96
                if (subObj == value) {  // 401a1bd0 beq a0,v1
                    return node;        // v0 was copied from a1 at 401a1bcc,
                }  // i.e. BEFORE the 401a1bd4 increment
                index++;               // 401a1bd8
                if (count <= index) {  // 401a1bdc slt v0,a3,t0
                    break;
                }
                value = *next_value;  // 401a1be8 (bnel delay slot)
                node += 0x60;         // 401a1bd4 addiu a1,a1,96
            }
        }
        pass++;  // 401a1bec
    } while (pass < 2);  // 401a1bf0 slti v0,t1,2
    return 0;  // 401a1bfc
}

// Exact port of setSObjNodeLock (RETAIL GAMECORE 0x401B5B38) -- `jr ra` / `sw a1,84(a0)`.
// UPGRADED: mods -- setSObjNodeLock is hookable
inline void setSObjNodeLock(int32_t* node, int32_t lock) {
    AOM_MOD_HOOK(setSObjNodeLock, node, lock);
    reinterpret_cast<SmallManagerNode*>(node)->locked = lock;  // 401b5b3c
}

}  // namespace gamecore
