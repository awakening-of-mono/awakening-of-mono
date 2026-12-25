#pragma once
#include "weapon_combat_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../../manager/collision/collision_edge_link_db_struct.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/character_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"

// The one definition is manager::, root_dynamics/charrootdyn_collision_db.h.
namespace manager {
inline std::uint64_t charrootdyn_getCollisionAttribute(const std::uint8_t* geomPtr);
}

// 0x400419E0 is MANAGER's import OFFSET 0x419e0 over the wrong base; true entry 0x400919E0.
// GLOBAL scope, so this is ::manager::.
namespace manager {
extern int DldSysUndefSymbol;
}

namespace gamecore {

// Exact port of searchPackedRefAndUpdateFlags (PREVIEW GAMECORE 0x40170618)
// Name invented: not in the binary
// UPGRADED: mods -- searchPackedRefAndUpdateFlags is hookable
// RETAIL-LAYOUT: material block offsets
//   Searches packed object reference array (packedRefs, count entries) for object with ID matching targetId.
//   If found, updates bit flags at +0x260 (bit 5 and bit 7, retail HIDDEN bits) from flagBit, and calls SetClothAccessSwitch.
//   Then iterates list at +0x10c calling itself (searchPackedRefAndUpdateFlags) recursively.
inline void searchPackedRefAndUpdateFlags(int targetId, uint32_t* packedRefs, std::int32_t count, uint64_t flagBit) {
    AOM_MOD_HOOK(searchPackedRefAndUpdateFlags, targetId, packedRefs, count, flagBit);
    // 40170640: a0 at this jal is the untouched incoming a0 (targetId) -- the delay slot
    // (`daddu s4,a0,zero`) only COPIES a0 into s4 as the call dispatches, it does not write a0
    // itself (dump_xff_reloc.py confirms the reloc-named callee).
    ::manager::LayoutClass* playerData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetId)));
    if (playerData == 0) {
        return;
    }

    const int NULL_MARKER = ::manager::DldSysUndefSymbol;
    bool found = false;
    int objIndex = static_cast<int>(count) - 1;

    // Search through packed reference array
    if (count != 0) {
        uint32_t* currentRef = packedRefs;
        for (int i = 0; i < count; i++) {
            uint32_t packed = *currentRef;
            uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
            int resolved = 0;

            if (offset != 0) {
                int* base = reinterpret_cast<int*>(reinterpret_cast<intptr_t>(currentRef) - offset);
                int baseVal = *base;
                if (baseVal != 0 && baseVal != NULL_MARKER) {
                    resolved =
                        static_cast<int>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(baseVal))
                                ->dataAdrs) +
                        ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            static_cast<int>(
                                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(baseVal))
                                    ->type->recordSize);
                }
            }

            // Check if this object has matching ID
            if (resolved != 0 &&
                static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(resolved))
                                     ->loadedObj) == targetId) {
                found = true;
                break;
            }

            currentRef += 2;
            objIndex--;
            if (objIndex == -1)
                break;
        }
    }

    ::manager::LayoutClass* playerDataInt = playerData;
    int listHead = static_cast<int32_t>(reinterpret_cast<uintptr_t>(playerDataInt->childLinks));

    if (found) {
        int flagsObj = static_cast<int>(playerDataInt->dispBlock.addr);
        if (flagsObj != 0) {
            uint64_t flags =
                ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(flagsObj))->dispFlags;
            flags = (flags & ~::manager::kDispModelHideModel) | (((flagBit & 1) ^ 1) << 5);
            ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(flagsObj))->dispFlags = flags;

            flagsObj = static_cast<int>(playerDataInt->dispBlock.addr);
            flags = ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(flagsObj))->dispFlags;
            flags = (flags & ~::manager::kDispModelHideCloth) | (((flagBit & 1) ^ 1) << 7);
            ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(flagsObj))->dispFlags = flags;
        }

        // Call SetClothAccessSwitch if +0x184 is set
        listHead = static_cast<int32_t>(reinterpret_cast<uintptr_t>(playerDataInt->childLinks));
        if (static_cast<int>(playerDataInt->collisionData.addr) != 0) {
            ::manager::SetClothAccessSwitch(playerDataInt->clothWork.addr, static_cast<char>(flagBit));
            listHead = static_cast<int32_t>(reinterpret_cast<uintptr_t>(playerDataInt->childLinks));
        }
    }

    // Iterate list and recursively call searchPackedRefAndUpdateFlags
    while (true) {
        listHead = ::manager::GetTwoWayLinkNext(listHead);
        if (listHead == 0)
            break;

        uint64_t childData = static_cast<uint64_t>(static_cast<uint32_t>(::manager::GetTwoWayLinkData(listHead)));
        searchPackedRefAndUpdateFlags(static_cast<int>(childData), packedRefs, count, flagBit);
    }
}

// Exact port of checkGeometryForProcessing2 (RETAIL GAMECORE 0x4017A5C0), unnamed FUN_401715b8, the player's
// Name invented: not in the binary
// UPGRADED: mods -- checkGeometryForProcessing2 is hookable
// script-char release callback (run by scriptCharObjImmediateDelete).
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401715B8 -- character work offsets
inline void checkGeometryForProcessing2(std::int32_t param1) {
    AOM_MOD_HOOK(checkGeometryForProcessing2, param1);
    int aiWork = static_cast<int>(reinterpret_cast<intptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1)))));
    ::gamecore::PlayerWork* const aiWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(aiWork));

    ColCont2_Release(reinterpret_cast<char*>(&aiWorkObj->colCont2DD0));

    player_resetHangPointWork(aiWork + offsetof(::gamecore::PlayerWork, hangPointWork));
    player_resetAvoidDangerCliffWork(param1, aiWork + offsetof(::gamecore::PlayerWork, avoidDangerCliffWork));

    ::gamecore::PlayerWork* aiWork2 =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(reinterpret_cast<intptr_t>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))))));
    int objHandle = static_cast<int>(aiWork2->parachuteObj.addr);
    if (objHandle != 0) {
        unloadObj(objHandle);
        aiWork2->parachuteObj.addr = 0;
    }

    nico_ResetCharacterObjFallDownInfo(param1);

    player_resetSlipEffect(static_cast<uint64_t>(param1), reinterpret_cast<int*>(&aiWorkObj->slipEffect[0]));
}

// Exact port of isCollisionAttrKind1OrBit2 (PREVIEW GAMECORE 0x40171760)
// Name invented: not in the binary
// UPGRADED: mods -- isCollisionAttrKind1OrBit2 is hookable
inline uint32_t isCollisionAttrKind1OrBit2(const std::uint8_t* geomPtr) {
    AOM_MOD_HOOK(isCollisionAttrKind1OrBit2, geomPtr);
    uint64_t flags = ::manager::charrootdyn_getCollisionAttribute(geomPtr);

    if (((flags & 3) == 1) || ((flags & 4) != 0)) {
        return 1;
    }

    return 0;
}

// Exact port of playerXZFitGpChangeJudgeFunc (RETAIL GAMECORE 0x4017A480)
// Name invented: not in the binary
// UPGRADED: mods -- playerXZFitGpChangeJudgeFunc is hookable
// The player's XZ-fit gp-change judge, installed by initializePlayerState.
inline uint32_t playerXZFitGpChangeJudgeFunc(uint64_t obj, uint64_t geoPtr) {
    AOM_MOD_HOOK(playerXZFitGpChangeJudgeFunc, obj, geoPtr);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    const ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const uint32_t mode = cc->controlMode;
    if (mode != rd32(resolveImport("ControlMode_PLAYER_GRIP1")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP1_ATTACK")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP1_ATTACK2")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP2")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP2_ATTACK")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP2_ATTACK2")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP2_Y_REVISE_START")) &&
        mode != rd32(resolveImport("ControlMode_PLAYER_GRIP2_Y_REVISE"))) {
        return 1;
    }
    void* const geo = reinterpret_cast<void*>(static_cast<uintptr_t>(geoPtr));
    if ((nico_GetGeometryPointerAttr(geo) & 4) != 0)
        return 1;
    if ((nico_GetGeometryPointerAttr(geo) & 1) == 0)
        return 0;
    return (nico_GetGeometryPointerAttr(geo) & 2) == 0 ? 1u : 0u;
}

// Exact port of filterItemsByFlags (RETAIL GAMECORE 0x4017AE98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171D30 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- filterItemsByFlags is hookable
inline int filterItemsByFlags(int param1, int* param2) {
    AOM_MOD_HOOK(filterItemsByFlags, param1, param2);
    ::manager::CollisionFinder* const param2Obj = reinterpret_cast<::manager::CollisionFinder*>(param2);
    static const std::uintptr_t s_next3 = ::kernel::ps2mem::createPartition(0x20, 0x10);
    int32_t* const next3 = reinterpret_cast<int32_t*>(s_next3);

    int outputCount = 0;                                                                                  // s6
    uint32_t outputPtr = (::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<std::uint32_t>(param1)))
                             ->entries.addr;  // s5
    const int maxCount = (::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<std::uint32_t>(param1)))
                             ->capacity;  // lh -> sp+0x20

    int count = param2Obj->entryCount;
    if (param2Obj->capacity < count)
        count = param2Obj->capacity;  // slt / movn

    int32_t* item = reinterpret_cast<int32_t*>(
        static_cast<std::uintptr_t>(static_cast<uint32_t>(param2Obj->entryArray.addr)));  // s0

    for (count -= 1; count != -1; count -= 1, item += 2) {
        if (*item == 0)
            continue;
        const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(
            static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(item))));
        if ((flags & 3) != 1 && (flags & 4) == 0)
            continue;

        ::manager::GetCollisionDBNext3Direct(next3, item);       // 40171dc4
        int32_t* sub = next3;                                    // s1
        for (int subIdx = 0; subIdx != 3; ++subIdx, sub += 2) {  // s4 / s3
            if (*sub == 0)
                continue;
            const uint64_t subFlags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(
                ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(sub))));
            if ((subFlags & 3) == 1 || (subFlags & 4) != 0)
                continue;
            ::manager::MakeCollisionEdgePointer(
                ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(outputPtr)),
                reinterpret_cast<uint32_t*>(item), static_cast<uint32_t>(subIdx));
            outputPtr += 0x14;
            outputCount += 1;
            if (!(outputCount < maxCount))
                return outputCount;  // 40171e30
        }
    }
    return outputCount;
}
}  // namespace gamecore
