#pragma once
#include "../ios/isys_accessors.h"

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../script/update_damage_recovery_time.h"
#include "../../manager/character/character_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/collision/collision_edge_link_db_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// Exact port of taskObjectAreaLoop (RETAIL GAMECORE 0x4015AEF0), unnamed FUN_4015aef0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40153F88 -- area wait also during the advertise demo; holds while the AI stop flag is set
// UPGRADED: mods -- taskObjectAreaLoop is hookable
// nico_horseRStart's tail-jump successor; a0 = the horse AIWork. It never returns.
inline void taskObjectAreaLoop(std::uintptr_t aiWork) {
    AOM_MOD_HOOK(taskObjectAreaLoop, aiWork);
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    const volatile std::int32_t& advertiseDemoStat = ::opflowAdvertiseDemoStat();  // opflowAdvertiseDemoStat
    const volatile std::int32_t& aiStopFlag = horseAIStopFlag();                   // setHorseAIStopFlag's cell
    for (;;) {
        updateDamageRecoveryTime(aiWork);
        ::kernel::isysGetThisSubThread();
        ::nico::scrRunM(1);
        if (reinterpret_cast<::gamecore::HorseWork*>(aiWork)->advertisFlag != 0 || advertiseDemoStat == 2) {
            while (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                       ->checkAreaExist != 0) {
                const std::uint32_t pos =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                        ->posPtr.addr;
                if (::gamecore::StageManagerCheckAreaExist(
                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(pos))) != 0) {
                    break;
                }
                ::gamecore::scrRun();
            }
        }
        while (aiStopFlag != 0) {
            ::gamecore::scrRun();
        }
    }
}

// Exact port of scanCollisionGeometryEntries (RETAIL GAMECORE 0x4015AFC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154018 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- scanCollisionGeometryEntries is hookable
inline int32_t scanCollisionGeometryEntries(int32_t edgeLinkDB, int32_t* finder) {
    AOM_MOD_HOOK(scanCollisionGeometryEntries, edgeLinkDB, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    int32_t outCount = 0;
    int32_t destination = static_cast<int32_t>(
        (::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<std::uint32_t>(edgeLinkDB)))
            ->entries.addr);
    int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count) {
        count = finderObj->capacity;
    }

    int32_t capacity = static_cast<int32_t>(
        (::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<std::uint32_t>(edgeLinkDB)))->capacity);
    auto* entry = reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(finderObj->entryArray.addr));

    while (true) {
        count -= 1;
        if (count == -1) {
            return outCount;
        }

        if (*entry != 0 && ((*::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(
                                 ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry)))) &
                             ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcVrWall)) {
            // sp+0 in the binary (401540ac); it reaches GetCollisionDBAttributeAdr as a 32-bit
            // address, so it lives in the low-4GB arena. The body does not yield.
            static const std::uintptr_t s_related = ::kernel::ps2mem::createPartition(0x20, 0x10);
            int32_t* const related = reinterpret_cast<int32_t*>(s_related);
            ::manager::GetCollisionDBNext3Direct(related, entry);

            int32_t relatedIndex = 0;
            int32_t remaining = 2;
            int32_t* relatedEntry = related;
            do {
                if (*relatedEntry != 0 &&
                    ((*::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(
                          ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(relatedEntry)))) &
                      ::manager::kCollisionAttrEtcMask) != ::manager::kCollisionEtcVrWall)) {
                    outCount += 1;
                    ::manager::MakeCollisionEdgePointer(
                        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(destination)),
                        reinterpret_cast<uint32_t*>(entry), static_cast<uint32_t>(relatedIndex));
                    destination += 0x14;
                    if (capacity <= outCount) {
                        return outCount;
                    }
                }
                remaining -= 1;
                relatedEntry += 2;
                relatedIndex += 1;
            } while (remaining != -1);
        }

        entry += 2;
    }
}

#include "../horse/horse_common.h"
// === end transitional wrapper ===
