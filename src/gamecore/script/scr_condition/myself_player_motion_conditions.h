#pragma once
#include "scr_condition_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of SCRConditionMyselfMotionCheck (RETAIL GAMECORE 0x4021DFC0)
// UPGRADED: mods -- SCRConditionMyselfMotionCheck is hookable
inline bool SCRConditionMyselfMotionCheck(void* charaObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMyselfMotionCheck, charaObj, packedRef);
    ::manager::CharacterClass* charaClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 401fbd78

    // Extract motion parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int motionRecord = 0;
    int sheet = 0;

    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    if (sheet != 0 && static_cast<uint32_t>(sheet) != DldSysUndefSymbol) {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    return motionRecord == static_cast<int>(charaClass->animation.curAnimation.addr);
}

// Exact port of SCRConditionMyselfMotionShiftCheck (RETAIL GAMECORE 0x4021E048)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBDF0 -- character class offsets
// UPGRADED: mods -- SCRConditionMyselfMotionShiftCheck is hookable
inline bool SCRConditionMyselfMotionShiftCheck(void* charaObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMyselfMotionShiftCheck, charaObj, packedRef);
    ::manager::CharacterClass* charaClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 401fbe04

    // Extract motion parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet;
    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    int motionRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        motionRecord = 0;
    } else {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    if (motionRecord != static_cast<int>(charaClass->animation.curAnimation.addr)) {
        return false;
    }

    ::manager::CharacterClass* charaClassNow = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    return charaClassNow->motionShifted != '\0';
}

// Exact port of SCRConditionMyselfLastMotionShiftCheck (RETAIL GAMECORE 0x4021E100)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBEA8 -- character class offsets
// UPGRADED: mods -- SCRConditionMyselfLastMotionShiftCheck is hookable
inline bool SCRConditionMyselfLastMotionShiftCheck(void* charaObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMyselfLastMotionShiftCheck, charaObj, packedRef);
    ::manager::CharacterClass* charaClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 401fbebc

    // Extract motion parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet;
    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    int motionRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        motionRecord = 0;
    } else {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    if (motionRecord != charaClass->animation.lastMotion) {
        return false;
    }

    ::manager::CharacterClass* charaClassNow = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    return charaClassNow->motionShifted != '\0';
}

// Exact port of SCRConditionMyselfAddMotionCheck (RETAIL GAMECORE 0x4021E1B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBF60 -- character class offsets
// UPGRADED: mods -- SCRConditionMyselfAddMotionCheck is hookable
inline uint32_t SCRConditionMyselfAddMotionCheck(void* charaObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMyselfAddMotionCheck, charaObj, packedRef);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    int addMotionAddr = charaClass->additionMotions;

    int index = 0;
    while (true) {
        // Re-called every loop iteration.
        ::manager::CharacterClass* charaClassNow = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
        int maxCount = charaClassNow->additionMotionCount;
        if (maxCount <= index) {
            return 0;  // Reached end of list
        }

        if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(addMotionAddr))->state !=
            ::manager::kAdditionMotionFree) {  // Skip disabled entries
            // Extract motion parameter
            uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
            int sheet;
            if (relOffset == 0) {
                sheet = 0;
            } else {
                sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
            }

            int motionRecord;
            if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
                motionRecord = 0;
            } else {
                motionRecord =
                    static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
                    (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                        static_cast<int>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                ->type->recordSize);
            }

            if (motionRecord ==
                ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(addMotionAddr))
                    ->curAnimation) {
                return 1;  // Motion match found
            }
        }

        index++;
        addMotionAddr += 0x80;  // Next add-motion entry (128 bytes each)
    }
}

// Exact port of SCRConditionMyselfControlModeCheck (RETAIL GAMECORE 0x4021E2B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC060 -- character class offsets
// UPGRADED: mods -- SCRConditionMyselfControlModeCheck is hookable
inline bool SCRConditionMyselfControlModeCheck(void* charaObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMyselfControlModeCheck, charaObj, packedRef);
    // Extract mode parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet = 0;

    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    int modeRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        modeRecord = 0;
    } else {
        modeRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    return modeRecord == static_cast<int>(charaClass->controlMode);
}

// Exact port of SCRConditionPlayerMotionCheck (RETAIL GAMECORE 0x4021E340)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC0E8 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerMotionCheck is hookable
inline bool SCRConditionPlayerMotionCheck(void* charaObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionPlayerMotionCheck, charaObj, packedRef);
    ::gamecore::SCRDataCtrlWork* const scrWork = getSCRDataCtrlWork(charaObj);
    ::manager::CharacterClass* const objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrWork->playerObj.addr)));

    const uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet = (relOffset == 0) ? 0 : *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    int motionRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        motionRecord = 0;
    } else {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }
    return motionRecord == static_cast<int>(objData->animation.curAnimation.addr);
}

// Exact port of SCRConditionPlayerMotionShiftCheck (RETAIL GAMECORE 0x4021E3D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC180 -- script control work and character class offsets
// UPGRADED: mods -- SCRConditionPlayerMotionShiftCheck is hookable
inline bool SCRConditionPlayerMotionShiftCheck(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionPlayerMotionShiftCheck, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(ctx);
    ::manager::CharacterClass* playerClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrWork->playerObj.addr)));

    int motionRecord = 0;
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet;

    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    if (sheet != 0 && static_cast<uint32_t>(sheet) != static_cast<uint32_t>(DldSysUndefSymbol)) {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                        ->type->recordSize);
    }

    bool shifted = false;
    if (motionRecord == static_cast<int>(playerClass->animation.curAnimation.addr)) {
        // The binary re-reads the player id here.
        ::manager::CharacterClass* playerClassNow = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrWork->playerObj.addr)));
        shifted = (playerClassNow->motionShifted != '\0');
    }
    return shifted;
}

// Exact port of SCRConditionPlayerLastMotionShiftCheck (RETAIL GAMECORE 0x4021E498)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC240 -- script control work and character class offsets
// UPGRADED: mods -- SCRConditionPlayerLastMotionShiftCheck is hookable
// Instruction-for-instruction SCRConditionPlayerMotionShiftCheck above, except it reads
// the character class +0x1C4 (`lw v0,4(a3)`, a3 = cc+0x1C0) instead of +0x1C0.
inline bool SCRConditionPlayerLastMotionShiftCheck(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionPlayerLastMotionShiftCheck, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(ctx);
    ::manager::CharacterClass* playerClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrWork->playerObj.addr)));

    int motionRecord = 0;
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet = 0;
    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }
    if (sheet != 0 && static_cast<uint32_t>(sheet) != static_cast<uint32_t>(DldSysUndefSymbol)) {
        motionRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                        ->type->recordSize);
    }

    bool shifted = false;
    if (motionRecord == playerClass->animation.lastMotion) {
        ::manager::CharacterClass* playerClassNow = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrWork->playerObj.addr)));
        shifted = (playerClassNow->motionShifted != 0);  // lb
    }
    return shifted;
}

// Exact port of SCRConditionPlayerControlModeCheck (RETAIL GAMECORE 0x4021E558)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC300 -- script control work and character class offsets
// UPGRADED: mods -- SCRConditionPlayerControlModeCheck is hookable
inline bool SCRConditionPlayerControlModeCheck(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionPlayerControlModeCheck, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(ctx);

    // Extract mode parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet = 0;

    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    int modeRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == static_cast<uint32_t>(DldSysUndefSymbol)) {
        modeRecord = 0;
    } else {
        modeRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                        ->type->recordSize);
    }

    // Get player object
    uint32_t playerID = scrWork->playerObj.addr;
    ::manager::CharacterClass* playerClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerID)));
    return modeRecord == static_cast<int>(playerClass->controlMode);
}

}  // namespace gamecore
