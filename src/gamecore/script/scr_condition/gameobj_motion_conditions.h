#pragma once
#include "../../stage/stage_layout_struct.h"

#include "scr_condition_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of SCRConditionMotionCheck (PREVIEW GAMECORE 0x401FCFA0):
// UPGRADED: mods -- SCRConditionMotionCheck is hookable
inline bool SCRConditionMotionCheck(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMotionCheck, gameObjRef, packedRef);
    // Extract game object reference
    uint32_t objRelOffset = *gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int objSheet;
    if (objRelOffset == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) - objRelOffset);
    }

    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(objSheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    if (gameObj == 0 ||
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) ==
            0) {
        return false;
    }

    void* classProbe = reinterpret_cast<void*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                ->loadedObj)))));  // 401fd010
    if (classProbe == nullptr) {
        return false;
    }

    int objID = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);
    // 401fd020 -> reloc name 'GetCharacterClass', a0 = `lw a0,8(s0)` in the jal's own delay
    // slot = *(gameObj + 8) = objID, which this port already computed. Was getIsysObjData.
    ::manager::CharacterClass* objClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID)));  // 401fd020

    // Extract motion parameter
    uint32_t motionRelOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int motionSheet;
    if (motionRelOffset == 0) {
        motionSheet = 0;
    } else {
        motionSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - motionRelOffset);
    }

    int motionRecord;
    if (motionSheet == 0 || static_cast<uint32_t>(motionSheet) == DldSysUndefSymbol) {
        motionRecord = 0;
    } else {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(motionSheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(motionSheet))
                        ->type->recordSize);
    }

    return motionRecord == static_cast<int>(objClass->animation.curAnimation.addr);
}

// Exact port of SCRConditionGameObjMotionShiftCheck (RETAIL GAMECORE 0x4021F3F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD0B0 -- character class offsets
// UPGRADED: mods -- SCRConditionGameObjMotionShiftCheck is hookable
inline bool SCRConditionGameObjMotionShiftCheck(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionGameObjMotionShiftCheck, gameObjRef, packedRef);
    int objSheet;
    if ((*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) -
                                           (*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(objSheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    bool shifted = false;
    if (gameObj != 0 &&
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) !=
            0) {
        void* classProbe = reinterpret_cast<void*>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                    ->loadedObj)))));  // 401fd120
        if (classProbe != 0) {
            uint32_t objID = static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);
            // 401fd130 -> reloc name 'GetCharacterClass', a0 = `lw a0,8(s0)` in the jal's own
            // delay slot = *(gameObj + 8) = objID. Was getIsysObjData.
            ::manager::CharacterClass* objClass = ::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID)));  // 401fd130

            uint32_t motionRelOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
            int motionSheet;
            if (motionRelOffset == 0) {
                motionSheet = 0;
            } else {
                motionSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - motionRelOffset);
            }

            int motionRecord;
            if (motionSheet == 0 || static_cast<uint32_t>(motionSheet) == DldSysUndefSymbol) {
                motionRecord = 0;
            } else {
                int base = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(motionSheet))->dataAdrs);
                int stride = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(motionSheet))
                            ->type.addr)
                        ->recordSize);
                int index = (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                motionRecord = base + index * stride;
            }

            if (motionRecord == static_cast<int>(objClass->animation.curAnimation.addr)) {  // Note: 0x1c0 not 0x1c4
                // 401fd1a8 -> same shape, `lw a0,8(s0)` in the delay slot = objID.
                ::manager::CharacterClass* objClassNow =
                    reinterpret_cast<::manager::CharacterClass*>(::manager::GetCharacterClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID))));  // 401fd1a8
                shifted = objClassNow->motionShifted != 0;
            } else {
                shifted = false;
            }
        }
    }
    return shifted;
}

// Exact port of SCRConditionGameObjLastMotionShiftCheck (RETAIL GAMECORE 0x4021F510)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD1D0 -- character class offsets
// UPGRADED: mods -- SCRConditionGameObjLastMotionShiftCheck is hookable
inline bool SCRConditionGameObjLastMotionShiftCheck(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionGameObjLastMotionShiftCheck, gameObjRef, packedRef);
    int objSheet;
    if ((*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) -
                                           (*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(objSheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    bool shifted = false;
    if (gameObj != 0 &&
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) !=
            0) {
        void* classProbe = reinterpret_cast<void*>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                    ->loadedObj)))));  // 401fd240
        if (classProbe != 0) {
            uint32_t objID = static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);
            // 401fd250 -> reloc name 'GetCharacterClass', a0 = `lw a0,8(s0)` in the jal's own
            // delay slot = *(gameObj + 8) = objID. Was getIsysObjData.
            ::manager::CharacterClass* objClass = ::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID)));  // 401fd250

            uint32_t motionRelOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
            int motionSheet;
            if (motionRelOffset == 0) {
                motionSheet = 0;
            } else {
                motionSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - motionRelOffset);
            }

            int motionRecord;
            if (motionSheet == 0 || static_cast<uint32_t>(motionSheet) == DldSysUndefSymbol) {
                motionRecord = 0;
            } else {
                int base = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(motionSheet))->dataAdrs);
                int stride = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(motionSheet))
                            ->type.addr)
                        ->recordSize);
                int index = (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                motionRecord = base + index * stride;
            }

            if (motionRecord == objClass->animation.lastMotion) {
                // 401fd2c8 -> same shape, `lw a0,8(s0)` in the delay slot = objID.
                ::manager::CharacterClass* objClassNow =
                    reinterpret_cast<::manager::CharacterClass*>(::manager::GetCharacterClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID))));  // 401fd2c8
                shifted = objClassNow->motionShifted != 0;
            } else {
                shifted = false;
            }
        }
    }
    return shifted;
}

// Exact port of SCRConditionControlModeCheck (RETAIL GAMECORE 0x4021F840)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD2F0 -- character class offsets
// UPGRADED: mods -- SCRConditionControlModeCheck is hookable
inline bool SCRConditionControlModeCheck(uint32_t* gameObjRef, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionControlModeCheck, gameObjRef, packedRef);
    int objSheet;
    if ((*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) -
                                           (*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(objSheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    if (gameObj == 0 ||
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) ==
            0) {
        return false;
    }

    void* classProbe = reinterpret_cast<void*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))
                ->loadedObj)))));  // 401fd360
    if (classProbe == 0)
        return false;

    uint32_t modeRelOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int modeSheet;
    if (modeRelOffset == 0) {
        modeSheet = 0;
    } else {
        modeSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - modeRelOffset);
    }

    int modeRecord;
    if (modeSheet == 0 || static_cast<uint32_t>(modeSheet) == DldSysUndefSymbol) {
        modeRecord = 0;
    } else {
        int base = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(modeSheet))->dataAdrs);
        int stride = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(modeSheet))->type.addr)
                ->recordSize);
        int index = (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        modeRecord = base + index * stride;
    }

    uint32_t objID = static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);
    // 401fd3d4 -> reloc name 'GetCharacterClass', a0 = `lw a0,8(s1)` in the jal's own delay
    // slot = *(gameObj + 8) = objID. Was getIsysObjData.
    ::manager::CharacterClass* objClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID)));  // 401fd3d4
    int motionState = static_cast<int>(objClass->controlMode);

    return modeRecord == motionState;
}
}  // namespace gamecore
