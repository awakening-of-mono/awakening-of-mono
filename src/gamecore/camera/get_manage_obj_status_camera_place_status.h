#pragma once

#include "camera_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "camera_manage_object_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of get_manage_obj_status_camera_place_status (RETAIL GAMECORE 0x401D9B48)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BB6F8 -- character class +0x750/+0x578; the segment reference is at +0x20
// UPGRADED: mods -- get_manage_obj_status_camera_place_status is hookable
inline uint32_t get_manage_obj_status_camera_place_status(int32_t placeStatusRaw) {
    AOM_MOD_HOOK(get_manage_obj_status_camera_place_status, placeStatusRaw);
    ::gamecore::CameraPlaceStatus* const placeStatus =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraPlaceStatus>(static_cast<std::uint32_t>(placeStatusRaw));
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;  // *(0x40032F94)
    const uint32_t kUndefSentinel = static_cast<uint32_t>(DldSysUndefSymbol);

    int32_t objPtr = placeStatus->manageStatusObj;
    if (objPtr == 0) {
        return 0;
    }

    ::manager::LayoutClass* charWork = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(objPtr)));
    if (charWork == 0) {
        return 0;
    }

    const uint32_t segArrayAddr = charWork->cameraTargetParams.addr;
    if (segArrayAddr == 0) {
        return 0;
    }

    const uint32_t segmentBase = *ps2ptr<uint32_t>(segArrayAddr);
    if (segmentBase == 0) {
        return 0;
    }

    ::manager::CharacterClass* characterClass =
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(objPtr)));
    if (characterClass == 0) {
        return 0;
    }

    int32_t targetObj1 = static_cast<int32_t>(characterClass->controlMode);
    if (targetObj1 == 0) {
        return 0;
    }

    int32_t targetObj2 = characterClass->latestMotion;
    if (targetObj2 == 0) {
        return 0;
    }

    // The statusList back-reference is resolved twice (0x401D9BCC..0x401D9C68): its sheet's count, then its data.
    const uint32_t mask = ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t segPtrBase =
        *ps2ptr<uint32_t>(charWork->cameraTargetParams.addr) + offsetof(SCameraManageObjectParam, statusList);
    const uint32_t masked = *ps2ptr<uint32_t>(segPtrBase) & mask;
    const uint32_t segPtr = masked != 0 ? *ps2ptr<uint32_t>(segPtrBase - masked) : 0u;

    int32_t entryCount = 0;
    if (segPtr != 0 && segPtr != kUndefSentinel) {
        entryCount = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(segPtr)->count);
    }

    const uint32_t segPtrBase2 =
        *ps2ptr<uint32_t>(charWork->cameraTargetParams.addr) + offsetof(SCameraManageObjectParam, statusList);
    const uint32_t masked2 = *ps2ptr<uint32_t>(segPtrBase2) & mask;
    const uint32_t segPtr2 = masked2 != 0 ? *ps2ptr<uint32_t>(segPtrBase2 - masked2) : 0u;

    uint32_t dataAddr = 0;
    if (segPtr2 != 0 && segPtr2 != kUndefSentinel) {
        dataAddr = ps2ptr<::kernel::SheetHeader>(segPtr2)->dataAdrs;
    }

    float animTime = ::manager::getCurAnimationCurFrame(characterClass);

    if (entryCount <= 0) {
        return 0;
    }

    // Loop through entries (0x401BB848..0x401BB948, each iteration 24 bytes/6 uint32s).
    uint32_t* resultEntry = nullptr;
    for (int32_t i = 0; i < entryCount; i++) {
        const uint32_t entryAddr = dataAddr + static_cast<uint32_t>(i) * 24u;
        uint32_t* entry = ps2ptr<uint32_t>(entryAddr);

        uint32_t entry0 = entry[0];
        uint32_t masked0 = entry0 & mask;
        const uint32_t obj1Ptr = masked0 != 0 ? *ps2ptr<uint32_t>(entryAddr - masked0) : 0u;

        int32_t obj1 = 0;
        if (obj1Ptr != 0 && obj1Ptr != kUndefSentinel) {
            uint32_t index = (entry0 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const ::kernel::SheetHeader* const sheet1 = ps2ptr<::kernel::SheetHeader>(obj1Ptr);
            obj1 = static_cast<int32_t>(sheet1->dataAdrs + index * sheet1->type->recordSize);  // lw a0,16(a0)
        }

        uint32_t entry1 = entry[1];
        uint32_t masked1 = entry1 & mask;
        const uint32_t obj2Ptr =
            masked1 != 0 ? *ps2ptr<uint32_t>(
                               entryAddr +
                               static_cast<uint32_t>(offsetof(SCameraManageObjectStatusParam, latestMotion)) - masked1)
                         : 0u;

        int32_t obj2 = 0;
        if (obj2Ptr != 0 && obj2Ptr != kUndefSentinel) {
            uint32_t index1 = (entry1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const ::kernel::SheetHeader* const sheet2 = ps2ptr<::kernel::SheetHeader>(obj2Ptr);
            obj2 = static_cast<int32_t>(sheet2->dataAdrs + index1 * sheet2->type->recordSize);
        }

        if (obj1 != 0 && obj1 != targetObj1) {
            continue;
        }
        if (obj2 != 0 && obj2 != targetObj2) {
            continue;
        }

        // Float time checks (0x401BB904..0x401BB944).
        float startTime = reinterpret_cast<SCameraManageObjectStatusParam*>(entry)->startFrame;  // lwc1 f1,8(a2)
        float endTime = reinterpret_cast<SCameraManageObjectStatusParam*>(entry)->endFrame;      // lwc1 f1,12(a2)

        // If startTime > 0 and animTime < startTime, skip entry.
        if (startTime > 0.0f) {
            if (animTime < startTime) {
                continue;
            }
        }

        // If endTime <= 0 or animTime <= endTime, match found.
        if (endTime <= 0.0f || animTime <= endTime) {
            resultEntry = entry;
            break;
        }
    }

    if (resultEntry == nullptr) {
        return 0;
    }

    return static_cast<uint32_t>(reinterpret_cast<SCameraManageObjectStatusParam*>(resultEntry)->placeStatus);
}

void collectActiveEntriesByFlag(std::int32_t* outCount, std::uint8_t** candidates, std::uint8_t* base);
int32_t selectNearestCameraCandidate(int32_t count, std::uint8_t* const* candidates, uintptr_t visAngleMgr,
                                     uintptr_t gameCam);
bool isCandidateWithinExclusionZone(float unusedYaw, float pitchIn, uintptr_t candidate, uintptr_t visAngleMgr,
                                    uintptr_t gameCam);

}  // namespace gamecore
