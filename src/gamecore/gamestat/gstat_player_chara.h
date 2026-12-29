#pragma once
#include "../gameflow/gameflow_scr_decls.h"
#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../boss/boss_status_struct.h"
#include "player_accessory_entry_struct.h"

namespace gamecore {

// Exact port of gStatLoadPlayerChara (RETAIL GAMECORE 0x40119D28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116DE8 -- the player stage constant is 182, not 164
// UPGRADED: mods -- gStatLoadPlayerChara is hookable
inline void gStatLoadPlayerChara(int32_t param) {
    AOM_MOD_HOOK(gStatLoadPlayerChara, param);
    static constexpr int32_t kPlayerCharaId = 182;            // 40119d2c `addiu v0,zero,182`
    static constexpr uintptr_t kRootPtn = ::kernel::rootPtn;  // reloc name 'rootPtn'

    int32_t currentModelId = playerCharaStage();

    if (currentModelId != 0) {
        if (currentModelId != kPlayerCharaId) {
            stagemanager_unloadstagecore(currentModelId);
        } else {
            playerCharaStage() = kPlayerCharaId;
            gStatLoadPlayerAccessories();
            return;
        }
    }

    stagemanager_loadstagecore(static_cast<uint64_t>(kRootPtn), kPlayerCharaId, param, 0);

    playerCharaStage() = kPlayerCharaId;

    gStatLoadPlayerAccessories();
}

// Exact port of gStatUnloadPlayerChara (PREVIEW GAMECORE 0x40116E58)
// UPGRADED: mods -- gStatUnloadPlayerChara is hookable
// The cells are gcGlobalVar+0x740..+0x750 (GAMECORE .data, sect 5), the ones
// gStatLoadPlayerAccessories and gStatRestartPlayerChara use. Neither current pointer is
// null-tested (40116e74 / 40116ea0 `lw a0,4(v1)`).
inline void gStatUnloadPlayerChara() {
    AOM_MOD_HOOK(gStatUnloadPlayerChara);
    constexpr uint32_t kCurA = cell::gamecore::playerAccessoryCurA;
    constexpr uint32_t kSetAEnd = cell::gamecore::playerAccessorySetAEnd;  // set A's {0,0} terminator
    constexpr uint32_t kCurB = cell::gamecore::playerAccessoryCurB;
    constexpr uint32_t kSlotH = cell::gamecore::playerAccessoryStageH;
    constexpr uint32_t kSlotB = cell::gamecore::playerAccessoryStageB;
    constexpr uint32_t kMain = cell::gamecore::playerCharaStage;

    const int32_t a =
        ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kCurA)))
            ->stageCore;  // 40116e70/74
    if (a != 0)
        stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(a)));  // 40116e80
    *::kernel::ps2mem::ps2ptr<int32_t>(kCurA) = static_cast<int32_t>(kSetAEnd);        // 40116e98

    const int32_t b =
        ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kCurB)))
            ->stageCore;  // 40116e9c/a0
    if (b != 0)
        stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(b)));  // 40116eac
    *::kernel::ps2mem::ps2ptr<int32_t>(kCurB) = 0;                                     // 40116ea8 / 40116eb4

    for (const uint32_t c : {kSlotH, kSlotB, kMain}) {  // 40116ebc / edc / efc
        if (*::kernel::ps2mem::ps2ptr<int32_t>(c) != 0) {
            stagemanager_unloadstagecore(
                static_cast<uint64_t>(static_cast<int64_t>(*::kernel::ps2mem::ps2ptr<int32_t>(c))));
            *::kernel::ps2mem::ps2ptr<int32_t>(c) = 0;
        }
    }
}

inline void aom_netWearYield();  // link/bridges/net_wear.h

// Exact port of gStatLoadPlayerAccessories (RETAIL GAMECORE 0x401193D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401163F0 -- stages 185/184/183, boss +0xB0/+0xA8/+0xAC, set B keeps a matched entry
// UPGRADED: online -- the other players let go of a mask or cloak that is loaded here
// UPGRADED: mods -- gStatLoadPlayerAccessories is hookable
inline void gStatLoadPlayerAccessories() {
    AOM_MOD_HOOK(gStatLoadPlayerAccessories);
    aom_netWearYield();
    constexpr uint32_t kSetA = cell::gamecore::playerAccessorySetA;
    constexpr uint32_t kSetB = cell::gamecore::playerAccessorySetB;
    constexpr uint32_t kCurA = cell::gamecore::playerAccessoryCurA;
    constexpr uint32_t kCurB = cell::gamecore::playerAccessoryCurB;
    constexpr uint32_t kSlotH = cell::gamecore::playerAccessoryStageH;
    constexpr uint32_t kSlotB = cell::gamecore::playerAccessoryStageB;
    constexpr uint32_t kCopyB = cell::gamecore::playerAccessoryCopyB;
    constexpr uint32_t kPlayerGroup =
        (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerGroup));  // gcGlobalVar+0x2B0
    const uint64_t root = static_cast<uint64_t>(::kernel::rootPtn);                      // reloc name 'rootPtn'
    const uint64_t kAll = ~0ull;                                                         // addiu a2,zero,-1

    const uint32_t boss = static_cast<uint32_t>(::gamecore::bossStatGetActiveBoss());

    uint32_t a = kSetA;
    while (*::kernel::ps2mem::ps2ptr<int32_t>(a) != 0 &&
           _omakeSelectFlagChk(*::kernel::ps2mem::ps2ptr<int32_t>(a)) == 0)
        a += 16;
    uint32_t b = kSetB;
    while (*::kernel::ps2mem::ps2ptr<int32_t>(b) != 0 &&
           _omakeSelectFlagChk(*::kernel::ps2mem::ps2ptr<int32_t>(b)) == 0)
        b += 16;
    // 40119440 bne v0,zero,0x4011946c: a matched entry skips the store; only the terminator takes it.
    if (*::kernel::ps2mem::ps2ptr<int32_t>(b) == 0)
        ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(b)->stageCore =
            (boss != 0) ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(boss)->accessorySets[2])
                        : 185;

    // 40119470/74: set A's current pointer is dereferenced with no null test.
    const int32_t oldA =
        ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kCurA)))
            ->stageCore;
    const int32_t newA = ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(a)->stageCore;
    if (oldA == 0 || newA != oldA) {
        if (oldA != 0)
            stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(oldA)));
        if (newA != 0)
            stagemanager_loadstagecore(root, static_cast<uint64_t>(static_cast<int64_t>(newA)), kAll, 0);
    }
    *::kernel::ps2mem::ps2ptr<int32_t>(kCurA) = static_cast<int32_t>(a);

    const uint32_t curB = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kCurB));
    const int32_t oldB = (curB != 0) ? ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(curB)->stageCore : 0;
    const int32_t newB = ::kernel::ps2mem::ps2ptr<PlayerAccessoryEntry>(b)->stageCore;
    if (oldB == 0 || newB != oldB) {
        if (oldB != 0)
            stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(oldB)));
        if (newB != 0)
            stagemanager_loadstagecore(root, static_cast<uint64_t>(static_cast<int64_t>(newB)), kAll, 0);
    }
    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(kCopyB), ::kernel::ps2mem::ps2ptr<uint8_t>(b), 16);
    *::kernel::ps2mem::ps2ptr<int32_t>(kCurB) = static_cast<int32_t>(kCopyB);

    const int32_t head =
        (boss != 0) ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(boss)->accessorySets[0])
                    : 184;
    if (head != *::kernel::ps2mem::ps2ptr<int32_t>(kSlotH)) {
        if (*::kernel::ps2mem::ps2ptr<int32_t>(kSlotH) != 0)
            stagemanager_unloadstagecore(
                static_cast<uint64_t>(static_cast<int64_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kSlotH))));
        if (head != 0)
            stagemanager_loadstagecore(root, static_cast<uint64_t>(static_cast<int64_t>(head)), kAll, 0);
        *::kernel::ps2mem::ps2ptr<int32_t>(kSlotH) = head;
    }

    const int32_t body =
        (boss != 0) ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(boss)->accessorySets[1])
                    : 183;
    if (body != *::kernel::ps2mem::ps2ptr<int32_t>(kSlotB)) {
        if (*::kernel::ps2mem::ps2ptr<int32_t>(kSlotB) != 0)
            stagemanager_unloadstagecore(
                static_cast<uint64_t>(static_cast<int64_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kSlotB))));
        if (body != 0)
            stagemanager_loadstagecore(root, static_cast<uint64_t>(static_cast<int64_t>(body)), kAll, 0);
        *::kernel::ps2mem::ps2ptr<int32_t>(kSlotB) = body;
    }

    const int64_t player = ::gamecore::SCRGetFirstObj(kPlayerGroup);
    const std::int32_t hide = _omakeSelectFlagChk(7);
    nico_hydePlayerByMagireManteau(reinterpret_cast<void*>(static_cast<intptr_t>(player)),
                                   reinterpret_cast<void*>(static_cast<intptr_t>(hide != 0 ? 1 : 0)));
}

void stagemanager_restartstagecore(void* def, std::int32_t id, std::int32_t flags, std::int32_t mode);

inline void aom_coopBeforePlayerRestart();  // link/bridges/coop_second_pair.h

// Exact port of gStatRestartPlayerChara (RETAIL GAMECORE 0x40119610)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116620 -- restarts the five player stage slots, then the manteau hide
// UPGRADED: coop -- P2 and horse 2 go before P1 is rebuilt; the loop head rebuilds them beside the new P1
// UPGRADED: mods -- gStatRestartPlayerChara is hookable
inline void gStatRestartPlayerChara() {
    AOM_MOD_HOOK(gStatRestartPlayerChara);
    aom_coopBeforePlayerRestart();
    constexpr uint32_t kMain = cell::gamecore::playerCharaStage;
    constexpr uint32_t kSlotH = cell::gamecore::playerAccessoryStageH;
    constexpr uint32_t kSlotB = cell::gamecore::playerAccessoryStageB;
    constexpr uint32_t kCurA = cell::gamecore::playerAccessoryCurA;
    constexpr uint32_t kCurB = cell::gamecore::playerAccessoryCurB;
    constexpr uint32_t kPlayerGroup =
        (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerGroup));  // gcGlobalVar+0x2B0
    void* const root = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::rootPtn));
    using ::kernel::ps2mem::ps2ptr;

    for (const uint32_t c : {kMain, kSlotH, kSlotB})
        if (*ps2ptr<int32_t>(c) != 0)
            stagemanager_restartstagecore(root, *ps2ptr<int32_t>(c), -1, 0);
    for (const uint32_t c : {kCurA, kCurB}) {
        const int32_t id = ps2ptr<PlayerAccessoryEntry>(static_cast<uint32_t>(*ps2ptr<int32_t>(c)))->stageCore;
        if (id != 0)
            stagemanager_restartstagecore(root, id, -1, 0);
    }
    if (*ps2ptr<int32_t>(kMain) == 0)
        return;
    const int64_t player = ::gamecore::SCRGetFirstObj(kPlayerGroup);
    const std::int32_t hide = _omakeSelectFlagChk(7);
    nico_hydePlayerByMagireManteau(reinterpret_cast<void*>(static_cast<intptr_t>(player)),
                                   reinterpret_cast<void*>(static_cast<intptr_t>(hide != 0 ? 1 : 0)));
}
}  // namespace gamecore
