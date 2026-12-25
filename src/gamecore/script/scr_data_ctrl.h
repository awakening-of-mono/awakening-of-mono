#pragma once
#include "../ios/isys_accessors.h"

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "scr_data_ctrl_work_struct.h"
#include "scr_attack_data_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "scr_mode_status_struct.h"
#include "../stage/stage_layout_struct.h"

namespace manager {
int SetCharacterObjMotionShiftCallBackEntry(uint8_t* charClass, int index, uint32_t func, uint32_t param1,
                                            uint32_t param2, uint32_t param3);
}
namespace gamecore {
extern int DldSysUndefSymbol;
}
namespace gamecore {
std::int32_t equipmentInvisibilityCloak();
}

// Exact port of setScrDataCtrlFromParam (RETAIL GAMECORE 0x40215618)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F4948 -- script control work offsets
inline void setScrDataCtrlFromParam(void* obj, void* unusedMotionId, void* unusedIndex, const void* attackData) {
    ::gamecore::SCRDataCtrlWork* work = ::gamecore::getSCRDataCtrlWork(obj);

    if (attackData != nullptr) {
        const ::gamecore::SCRAttackData* src = static_cast<const ::gamecore::SCRAttackData*>(attackData);
        work->attackCooldown = src->attackCooldown;
    }
}

// Exact port of clear_and_increment_scrdata_ctrl (RETAIL GAMECORE 0x40215480)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F47B0 -- script control work offsets
inline void clear_and_increment_scrdata_ctrl(void* obj, void* unusedMotionId, void* unusedIndex,
                                             const void* attackData) {
    ::gamecore::SCRDataCtrlWork* work = ::gamecore::getSCRDataCtrlWork(obj);

    reinterpret_cast<int32_t&>(work->attackPassageTime) = 0;

    int32_t* counterPtr = &work->attackCount;
    *counterPtr = *counterPtr + 1;

    if (attackData != nullptr) {
        const ::gamecore::SCRAttackData* src = static_cast<const ::gamecore::SCRAttackData*>(attackData);
        work->attackCooldown = src->attackCooldown;
    }
}

// Exact port of get_scrdata_ctrl_field_by_type (RETAIL GAMECORE 0x40215650)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F4980 -- script control work offsets
inline uint32_t get_scrdata_ctrl_field_by_type(void* charaObj, const void* attackData) {
    ::gamecore::SCRDataCtrlWork* work = ::gamecore::getSCRDataCtrlWork(charaObj);

    if (attackData == nullptr) {
        return 0;
    }

    const ::gamecore::SCRAttackData* src = static_cast<const ::gamecore::SCRAttackData*>(attackData);
    int32_t type = src->triggerType;

    switch (type) {
    case ::gamecore::kAttackTriggerAlways:
        return 1;
    case ::gamecore::kAttackTriggerPlayerInSight:
        return static_cast<uint32_t>(work->playerInSight);
    case ::gamecore::kAttackTriggerInstantSight:
        return work->sightFlags[0] | work->sightFlags[1];
    default:
        return 0;
    }
}

// Exact port of current_obj_in_ref_list (RETAIL GAMECORE 0x40215050)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F4380 -- character class offsets
//   Resolves a packed script object-list reference and returns whether the
//   current character object (its class control-mode word) is present in that list.
//   If the top-level packed reference is null/invalid, the original returns 1.
inline bool current_obj_in_ref_list(void* charaObj, const uint32_t* packedRef) {
    ::manager::CharacterClass* obj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj)))));
    // Every word of the packed-ref decode is a 4-byte `lw`, and so is the class word.
    const uint32_t sentinel = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    uint32_t packed = *packedRef;
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t header = 0;

    if (offset != 0) {
        header = *::kernel::ps2mem::ps2ptr<const uint32_t>(reinterpret_cast<std::uintptr_t>(packedRef) - offset);
    }

    uint32_t* list = nullptr;
    if (header != 0 && header != sentinel) {
        list = reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->dataAdrs +
            ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->type->recordSize));
    }

    bool inList = true;
    if (list != nullptr) {
        offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        if (offset != 0) {
            header = *::kernel::ps2mem::ps2ptr<const uint32_t>(reinterpret_cast<std::uintptr_t>(packedRef) - offset);
        } else {
            header = 0;
        }

        int32_t count = 0;
        if (header != 0 && header != sentinel) {
            count = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->count);
        }

        int32_t index = 0;
        if (0 < count) {
            const uint32_t self = obj->controlMode;
            packed = *list;
            while (true) {
                offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
                const uint32_t* current = list;
                ++list;

                uint32_t item_header = 0;
                if (offset != 0) {
                    item_header =
                        *::kernel::ps2mem::ps2ptr<const uint32_t>(reinterpret_cast<std::uintptr_t>(current) - offset);
                }

                uint32_t item = 0;
                if (item_header != 0 && item_header != sentinel) {
                    item = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(item_header)->dataAdrs +
                           ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                               ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(item_header)->type->recordSize;
                }

                if (self == item) {
                    return true;
                }

                ++index;
                if (count <= index) {
                    break;
                }
                packed = *list;
            }
        }
        inList = false;
    }

    return inList;
}

// Exact port of maybe_select_scrdata_ctrl_ref (RETAIL GAMECORE 0x402154C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F47F8 -- script control work offsets
inline void maybe_select_scrdata_ctrl_ref(void* obj) {
    ::gamecore::SCRDataCtrlWork* work = ::gamecore::getSCRDataCtrlWork(obj);
    ::gamecore::SCRDataCtrlAttackSelect* const entry =
        reinterpret_cast<::gamecore::SCRDataCtrlAttackSelect*>(static_cast<std::uintptr_t>(work->attackEntry.addr));

    if (entry != nullptr) {
        uint32_t* ref = reinterpret_cast<uint32_t*>(&entry->attackTableRef);
        uint32_t packed = *ref;
        uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        std::uintptr_t header = 0;

        if (offset != 0) {
            header = static_cast<std::uintptr_t>(
                *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<uint8_t*>(ref) - offset));
        }

        std::uintptr_t payload = 0;
        if (header != 0 && header != static_cast<std::uintptr_t>(::gamecore::DldSysUndefSymbol)) {
            payload =
                static_cast<std::uintptr_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))
                        ->type->recordSize;
        }

        if (payload != 0) {
            bool select = true;
            if (entry->selectChancePercent < 100.0f) {
                float random_value = ::kernel::iosGetRandom();
                if (entry->selectChancePercent < random_value * 100.0f) {
                    select = false;
                }
            }

            if (select) {
                packed = *ref;
                offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
                header = 0;
                if (offset != 0) {
                    header = static_cast<std::uintptr_t>(
                        *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<uint8_t*>(ref) - offset));
                }

                payload = 0;
                if (header != 0 && header != static_cast<std::uintptr_t>(::gamecore::DldSysUndefSymbol)) {
                    payload = static_cast<std::uintptr_t>(
                                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))
                                      ->dataAdrs) +
                              ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))
                                      ->type->recordSize;
                }
                work->attackTable.addr = static_cast<std::uint32_t>(payload);
            }
        }
    }
}

// Exact port of check_scrdata_pair_condition (PREVIEW GAMECORE 0x401F49F8)
// Name invented: not in the binary
//   Returns 1 only when both packed references at attackData+0x28/+0x2c resolve
//   and the condition attached to the second reference executes true.
inline bool check_scrdata_pair_condition(void* charaObj, ::gamecore::SCRAttackData* attackData) {
    uint32_t packed = attackData->altJudgeVolume.word;
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t header = 0;

    if (offset != 0) {
        header = static_cast<std::uintptr_t>(
            *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(&attackData->altJudgeVolume) - offset));
    }

    std::uintptr_t payload = 0;
    if (header != 0 && header != static_cast<std::uintptr_t>(::gamecore::DldSysUndefSymbol)) {
        payload =
            static_cast<std::uintptr_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
            ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->type->recordSize;
    }

    uint32_t* condition = reinterpret_cast<uint32_t*>(&attackData->altJudgeVolumeCondition);
    if (payload != 0) {
        packed = *condition;
        offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        header = 0;
        if (offset != 0) {
            header = static_cast<std::uintptr_t>(
                *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(condition) - offset));
        }

        payload = 0;
        if (header != 0 && header != static_cast<std::uintptr_t>(::gamecore::DldSysUndefSymbol)) {
            payload =
                static_cast<std::uintptr_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))
                        ->type->recordSize;
        }

        if (payload != 0 && ::gamecore::execCondition(reinterpret_cast<std::uintptr_t>(charaObj),
                                                      reinterpret_cast<std::uintptr_t>(condition)) != 0) {
            return true;
        }
    }

    return false;
}

// Exact port of select_scrdata_ref_by_condition (PREVIEW GAMECORE 0x401F4B00)
// Name invented: not in the binary
//   Chooses between attackData+0x24 and attackData+0x28. It returns attackData+0x28
//   only when the packed refs at +0x28/+0x2c resolve and the +0x2c condition
//   executes true; otherwise it returns attackData+0x24.
inline uint32_t* select_scrdata_ref_by_condition(void* charaObj, ::gamecore::SCRAttackData* attackData) {
    uint32_t* selected = reinterpret_cast<uint32_t*>(&attackData->defaultJudgeVolume);
    uint32_t* primary = reinterpret_cast<uint32_t*>(&attackData->altJudgeVolume);
    uint32_t packed = *primary;
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t header = 0;

    if (offset != 0) {
        header = static_cast<std::uintptr_t>(
            *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(primary) - offset));
    }

    std::uintptr_t payload = 0;
    if (header != 0 && header != static_cast<std::uintptr_t>(::gamecore::DldSysUndefSymbol)) {
        payload =
            static_cast<std::uintptr_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
            ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->type->recordSize;
    }

    bool condition_passed = false;
    uint32_t* condition = reinterpret_cast<uint32_t*>(&attackData->altJudgeVolumeCondition);
    if (payload != 0) {
        packed = *condition;
        offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        header = 0;
        if (offset != 0) {
            header = static_cast<std::uintptr_t>(
                *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(condition) - offset));
        }

        payload = 0;
        if (header != 0 && header != static_cast<std::uintptr_t>(::gamecore::DldSysUndefSymbol)) {
            payload =
                static_cast<std::uintptr_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))
                        ->type->recordSize;
        }

        if (payload != 0 && ::gamecore::execCondition(reinterpret_cast<std::uintptr_t>(charaObj),
                                                      reinterpret_cast<std::uintptr_t>(condition)) != 0) {
            condition_passed = true;
        }
    }

    if (condition_passed) {
        selected = primary;
    }
    return selected;
}

// Exact port of resetAttackWork (RETAIL GAMECORE 0x402151E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F4518 -- script control work and character class offsets
inline void resetAttackWork(uint64_t charaObj) {
    ::gamecore::SCRDataCtrlWork* work =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)));
    ::manager::CharacterClass* obj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
    int32_t count = obj->motShiftCallBackMaxEntry;

    work->attackEntryTime = 0;
    work->attackEntry.addr = 0;
    work->attackCount = 0;
    reinterpret_cast<uint32_t&>(work->attackPassageTime) = 0;

    // a0 is this function's OWN a0, forwarded unchanged; a1 = the loop counter.
    for (int32_t index = 0; index < count; ++index) {
        ::manager::SetCharacterObjMotionShiftCallBackEntry(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(charaObj)), index, 0, 0, 0, 0);
    }
}

// Exact port of setAttackHeadDataFormNewMode (RETAIL GAMECORE 0x40215280)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F45B0 -- script control work offsets
inline void setAttackHeadDataFormNewMode(uint64_t charaObj) {
    ::gamecore::SCRDataCtrlWork* dst_work =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)));
    ::gamecore::SCRDataCtrlWork* work =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)));

    uint32_t ref = work->nextMode.addr;
    uint32_t packed = *::kernel::ps2mem::ps2ptr<uint32_t>(ref);
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t header = 0;
    if (offset != 0) {
        header = *::kernel::ps2mem::ps2ptr<const uint32_t>(ref - offset);
    }

    uint32_t payload = 0;
    if (header != 0 && header != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
        payload = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->dataAdrs +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->type->recordSize;
    }

    ref = payload + static_cast<uint32_t>(offsetof(::gamecore::SCRModeStatus, enterFunc));
    packed = *::kernel::ps2mem::ps2ptr<uint32_t>(ref);
    offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    header = 0;
    if (offset != 0) {
        header = *::kernel::ps2mem::ps2ptr<const uint32_t>(ref - offset);
    }

    payload = 0;
    if (header != 0 && header != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
        payload = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->dataAdrs +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(header)->type->recordSize;
    }

    dst_work->attackTable.addr = payload;
    reinterpret_cast<uint32_t&>(dst_work->attackPassageTime) = 0;
}

// processScrDataCtrlEntry -- GAMECORE 0x401F4070, DEFINED `inline` at global scope further down THIS file
// (:526).  Declared here because updateAttackWork2 tail-jumps to it at 0x401F4038 and stands
// ahead of the definition.
inline void processScrDataCtrlEntry(void* obj, void* targetObj);

// Exact port of updateAttackWork2 (RETAIL GAMECORE 0x40214AE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3E10 -- script control work offsets
// UPGRADED: mods -- updateAttackWork2 is hookable
inline void updateAttackWork2(uint64_t ownerObj, uint64_t targetObj) {
    AOM_MOD_HOOK(updateAttackWork2, ownerObj, targetObj);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SCRDataCtrlWork* work =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ownerObj)));

    float& cooldown = work->attackCooldown;
    if (cooldown > 0.0f) {
        cooldown -= (gcGlobal()->animeDelta);
        if (cooldown <= 0.0f) {
            cooldown = 0.0f;
        }
    }

    const uint32_t ref = work->nowMode.addr;
    if (ref == 0)
        return;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    if (node == 0 || node == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
        return;
    if (ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
            ((*ps2ptr<uint32_t>(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ps2ptr<::kernel::SheetHeader>(node)->type->recordSize ==
        0)
        return;

    if (work->attackTable.addr == 0 || ::gamecore::equipmentInvisibilityCloak() != 0)
        return;

    uint32_t slot = work->attackTable.addr;
    int32_t index = 0;
    for (;;) {
        const uint32_t r24 = slot + offsetof(::gamecore::SCRAttackData, defaultJudgeVolume);
        const ::kernel::ps2mem::BackRef<void> w24 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r24);
        const uint32_t n24 = w24.back() != 0 ? *ps2ptr<uint32_t>(r24 - w24.back()) : 0u;
        const uint32_t motion = (n24 != 0 && n24 != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    ? ps2ptr<::kernel::SheetHeader>(n24)->dataAdrs +
                                          w24.index() * ps2ptr<::kernel::SheetHeader>(n24)->type->recordSize
                                    : 0u;
        if (motion == 0)
            break;
        const uint32_t r3c = slot + offsetof(::gamecore::SCRAttackData, shiftCallbackMotion);
        const ::kernel::ps2mem::BackRef<void> w3c = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r3c);
        const uint32_t n3c = w3c.back() != 0 ? *ps2ptr<uint32_t>(r3c - w3c.back()) : 0u;
        const uint32_t secondary = (n3c != 0 && n3c != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                       ? ps2ptr<::kernel::SheetHeader>(n3c)->dataAdrs +
                                             w3c.index() * ps2ptr<::kernel::SheetHeader>(n3c)->type->recordSize
                                       : 0u;
        constexpr uint32_t kSetScrDataCtrlFromParam = ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::setScrDataCtrlFromParam);  // setScrDataCtrlFromParam
        ::manager::SetCharacterObjMotionShiftCallBackEntry(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(ownerObj)), index, secondary, 0,
            kSetScrDataCtrlFromParam, slot);
        slot += static_cast<uint32_t>(sizeof(::gamecore::SCRAttackData));
        ++index;
    }

    if (cooldown <= 0.0f) {
        processScrDataCtrlEntry(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ownerObj)),
                                ps2ptr<void>(static_cast<std::uint32_t>(targetObj)));
    }
}

// Forward declarations for processScrDataCtrlEntry callees
namespace manager {
extern int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                                      const float* posParam);
}
namespace gamecore {
void SCRSetCharacterObjPinAttackIKTargetInfo(uint64_t charaObj, uint32_t ikIndex, uint64_t* targetPos,
                                             void* judgeVolumeRef,
                                             uint32_t clipToCollision);  // 0x40136010
}

// Exact port of processScrDataCtrlEntry (RETAIL GAMECORE 0x40214D40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F4070 -- script control work offsets
// UPGRADED: mods -- processScrDataCtrlEntry is hookable
inline void processScrDataCtrlEntry(void* obj, void* targetObj) {
    AOM_MOD_HOOK(processScrDataCtrlEntry, obj, targetObj);
    uint8_t volumeResult[96];  // local stack buffer for CheckPositionInsideOfJudgeVolumeObject

    ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(targetObj));

    ::gamecore::SCRDataCtrlWork* workBase = ::gamecore::getSCRDataCtrlWork(obj);

    ::gamecore::SCRAttackData* entry =
        reinterpret_cast<::gamecore::SCRAttackData*>(static_cast<uintptr_t>(workBase->attackTable.addr));

    // Loop through entries with 84-byte stride
    while (true) {
        uint32_t* refPtr24 = reinterpret_cast<uint32_t*>(&entry->defaultJudgeVolume);
        uint32_t packed24 = *refPtr24;
        uint32_t offset24 = packed24 & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t header24 =
            (offset24 != 0) ? *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(refPtr24) - offset24) : 0;
        int32_t resolved24 = 0;
        if (header24 != 0 && header24 != ::gamecore::DldSysUndefSymbol) {
            uint32_t index24 = (packed24 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            int32_t stride24 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header24))
                    ->type->recordSize);
            resolved24 =
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header24))->dataAdrs) +
                static_cast<int32_t>(index24) * stride24;
        }

        if (resolved24 == 0) {
            return;
        }

        int32_t cond = static_cast<int32_t>(::gamecore::execCondition(
            reinterpret_cast<std::uintptr_t>(obj), reinterpret_cast<std::uintptr_t>(&entry->condition)));
        if (cond == 0) {
            ++entry;
            continue;
        }

        uint32_t r1 = current_obj_in_ref_list(obj, reinterpret_cast<uint32_t*>(&entry->objList));
        if (r1 == 0) {
            ++entry;
            continue;
        }

        uint32_t* workResult = select_scrdata_ref_by_condition(obj, entry);

        int32_t judgeVolume = static_cast<int32_t>(layoutClass->posPtr.addr);
        int32_t posCheck = ::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(volumeResult),                     // a0 = sp @0x401F4144
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)),  // a1 = s2 @0x401F413C
            reinterpret_cast<const uint32_t*>(workResult),                // a2 = v0 @0x401F414C
            // a3 = *(layoutClass+0x134) @0x401F4140 — a PS2 4-byte pointer, mapped 1:1.
            reinterpret_cast<const float*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(judgeVolume))));
        if (posCheck == 0) {
            ++entry;
            continue;
        }

        uint32_t r4 = get_scrdata_ctrl_field_by_type(obj, entry);
        if (r4 == 0) {
            ++entry;
            continue;
        }

        uint32_t packed34 = entry->scriptCtrlStatusA.word;
        uint32_t offset34 = packed34 & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t header34 =
            (offset34 != 0)
                ? *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(&entry->scriptCtrlStatusA) - offset34)
                : 0;
        int32_t ref34 = 0;
        if (header34 != 0 && header34 != ::gamecore::DldSysUndefSymbol) {
            uint32_t idx34 = (packed34 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            int32_t str34 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header34))
                    ->type->recordSize);
            ref34 =
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header34))->dataAdrs) +
                static_cast<int32_t>(idx34) * str34;
        }

        uint32_t packed38 = entry->scriptCtrlStatusB.word;
        uint32_t offset38 = packed38 & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t header38 =
            (offset38 != 0)
                ? *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(&entry->scriptCtrlStatusB) - offset38)
                : 0;
        int32_t ref38 = 0;
        if (header38 != 0 && header38 != ::gamecore::DldSysUndefSymbol) {
            uint32_t idx38 = (packed38 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            int32_t str38 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header38))
                    ->type->recordSize);
            ref38 =
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header38))->dataAdrs) +
                static_cast<int32_t>(idx38) * str38;
        }

        if (ref34 != 0) {
            int32_t statusPtr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(static_cast<uint32_t>(ref34))
                    ->statusBit);  // 401f4214 lw a1,4(a2)
            // Routed to the one faithful 0x4024CD00 body; see the shim declaration above.
            // a0 = s2 = the incoming `obj` (401f421c, the jal's delay slot); the second
            // parameter is a bit index used with dsllv, not a pointer.
            ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(obj)),
                                                    static_cast<uint32_t>(statusPtr));
        }

        if (ref38 != 0) {
            int32_t statusPtr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(static_cast<uint32_t>(ref38))
                    ->statusBit);  // 401f4228 lw a1,4(s0)
            // Routed to the one faithful 0x4024CD00 body; see the shim declaration above.
            // a0 = s2 = the incoming `obj` (401f4230, the jal's delay slot); the second
            // parameter is a bit index used with dsllv, not a pointer.
            ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(obj)),
                                                    static_cast<uint32_t>(statusPtr));
        }

        uint32_t* refPtr40 = reinterpret_cast<uint32_t*>(&entry->pinAttackIkTarget);
        uint32_t packed40 = *refPtr40;
        uint32_t offset40 = packed40 & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t header40 =
            (offset40 != 0) ? *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(refPtr40) - offset40) : 0;
        int32_t ref40 = 0;
        if (header40 != 0 && header40 != ::gamecore::DldSysUndefSymbol) {
            uint32_t idx40 = (packed40 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            int32_t str40 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header40))
                    ->type->recordSize);
            ref40 =
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(header40))->dataAdrs) +
                static_cast<int32_t>(idx40) * str40;
        }

        if (ref40 != 0) {
            int32_t info =
                ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(ref40))->focusNode;
            ::gamecore::SCRSetCharacterObjPinAttackIKTargetInfo(
                static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(obj)), static_cast<uint32_t>(info),
                reinterpret_cast<uint64_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(judgeVolume))),
                &entry->pinAttackJudgeVolume, 0);
        }
        return;  // processing complete for this entry
    }
}

namespace gamecore {

// Exact port of setSnakePatrolLayoutFlag (RETAIL GAMECORE 0x401BAA18), unnamed FUN_401baa18
// Name invented: not in the binary
inline void setSnakePatrolLayoutFlag(void* obj) {
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj))));
    ::gamecore::SCRDataCtrlWork* const work = ::gamecore::getSCRDataCtrlWork(obj);
    layout->cameraCondMode = 0;
    if (work == nullptr)
        return;
    const uint32_t mode = work->nowMode.addr;
    if (mode == ::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("SCRModeStatus_SNAKE_ROUTE_PATROL_MIDDLE")) ||
        mode == ::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("SCRModeStatus_SNAKE_ROUTE_PATROL_TAKE_OFF"))) {
        layout->cameraCondMode = 10;
    }
}

// Exact port of updateNargaHeadReachFlag (RETAIL GAMECORE 0x4016C3D0), unnamed FUN_4016c3d0
// Name invented: not in the binary
inline void updateNargaHeadReachFlag(int32_t obj) {
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const int32_t player = ::gamecore::GAMEUTIL_get_player_obj();
    if (player == 0) {
        layout->cameraCondMode = 0;
        return;
    }
    const uint32_t flag = layout->cameraCondMode;
    float range;
    if (::gamecore::GAMEUTIL_get_riding_horse_object(static_cast<uint32_t>(player)) == 0) {
        range = (flag == 10u) ? 45.0f : 30.0f;
    } else {
        range = (flag == 10u) ? 25.0f : 20.0f;
    }
    const int node = ::manager::GetSkeletonFocusNodeDirect(
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_WORM_HEAD1"))));
    alignas(16) float pos[4];
    alignas(16) float dir[4];
    ::manager::GAMEUTIL_get_node_posi_by_id(pos, obj, node);
    ::manager::GAMEUTIL_get_local_directionZ(dir, obj);
    for (int i = 0; i < 3; ++i) {
        dir[i] = dir[i] * 10.0f;
        pos[i] = pos[i] + dir[i];
    }
    ::manager::LayoutClass* const playerLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(player)));
    const float* const playerPos = ::kernel::ps2mem::ps2ptr<float>(playerLayout->posPtr.addr);
    const float dx = pos[0] - playerPos[0];
    const float dz = pos[2] - playerPos[2];
    layout->cameraCondMode = (dx * dx + dz * dz <= range * range) ? 10u : 0u;
}

// Exact port of nargaHeadTaskLoop (RETAIL GAMECORE 0x4016C5C0), unnamed FUN_4016c5c0
// Name invented: not in the binary
[[noreturn]] inline void nargaHeadTaskLoop(uint32_t* param) {
    const int32_t owner = ::kernel::isysGetThisSubThread();
    for (;;) {
        const int32_t self = ::kernel::isysGetThisSubThread();
        ::gamecore::SCRExecBossPreProcess(*param);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
        ::gamecore::updateScriptDataSystem(static_cast<uint64_t>(static_cast<uint32_t>(self)));
        ::gamecore::SCRDataCtrlWork* const work =
            ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)));
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)));
        const uint32_t head = ::kernel::xff_import::importedRecordField("GameObject_NARGA_HEAD",
                                                                        offsetof(::gamecore::GameObject, loadedObj));
        if (cc->controlMode != static_cast<const uint32_t>(work->deathStartMotion)) {
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<uint8_t>(head),
                static_cast<int>(::kernel::xff_import::importedRecordField(
                    "ScriptCtrlDef_SCRNargaMouthClose", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
        } else {
            ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<uint8_t>(head));
        }
        updateNargaHeadReachFlag(owner);
        ::kernel::isysGetThisSubThread();
        ::gamecore::SCRExecBossPostProcess(*param);
        ::nico::scrRunM(1);
    }
}

}  // namespace gamecore

#include "../motion/set_attack_head_data_form_now_mode.h"
// === end transitional wrapper ===
