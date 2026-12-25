#pragma once

#include "script_conditions_path_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {
// Exact port of SCRConditionGameObjAddMotionCheck (RETAIL GAMECORE 0x4021F630).
// UPGRADED: mods -- SCRConditionGameObjAddMotionCheck is hookable
inline int32_t SCRConditionGameObjAddMotionCheck(int32_t selfObj, int64_t unreadA1, int64_t unreadA2, int64_t unreadA3,
                                                 int64_t unreadT0, int64_t unreadT1, int64_t unreadT2,
                                                 int32_t* gameObjRef, int32_t* motionRef) {
    AOM_MOD_HOOK(SCRConditionGameObjAddMotionCheck, selfObj, unreadA1, unreadA2, unreadA3, unreadT0, unreadT1, unreadT2,
                 gameObjRef, motionRef);
    const int32_t ptrMask = ::kernel::ps2mem::kBackRefOffsetMask;

    // 4021f688/68c and 4021f6f4/720 -- R_MIPS_HI16/LO16 name='DldSysUndefSymbol'.
    int32_t* const dldSysUndefSymbol = &::gamecore::DldSysUndefSymbol;

    // 4021f660-f680: decode the packed descriptor in t3 into a game object.
    const int32_t desc = *gameObjRef;           // 4021f660 lw v1,0(t3)
    int32_t gameObj = 0;                        // 4021f680 daddu t3,zero
    if ((desc & ptrMask) != 0) {                // 4021f664/f668
        gameObj = *reinterpret_cast<int32_t*>(  // 4021f670 subu, f678 lw
            reinterpret_cast<uint8_t*>(gameObjRef) - (desc & ptrMask));
    }

    // 4021f684-f6a0: objectInstance = *(gameObj + 0x10), unless gameObj is null or is the
    // DldSysUndefSymbol sentinel.
    int32_t objectInstance = 0;
    if (gameObj != 0 && gameObj != *dldSysUndefSymbol) {  // 4021f684 / f690
        objectInstance =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(gameObj))
                                     ->dataAdrs);  // 4021f69c lw s0,16(t3)
    }
    if (objectInstance == 0) {  // 4021f6a4 beq s0,zero
        return 0;               // 4021f6a8 v0 = 0
    }

    const int32_t objState = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(objectInstance))->loadedObj);
    if (objState == 0) {  // 4021f6b0 beql a0,zero
        return 0;
    }

    if (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objState))) == 0) {
        return 0;
    }

    ::manager::CharacterClass* const listClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objState)));
    uint8_t* entry =
        reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(listClass->additionMotions)));

    int32_t i = 0;  // 4021f6dc daddu s1,zero
    // 4021f6f0 jumps straight to the loop CONDITION, so the first iteration uses the list head
    // unadvanced.
    for (;;) {
        // --- condition, 0x4021f75c ---
        // The count comes from a THIRD GetCharacterClass, on the script object, refetched on
        // every pass (a0 = s4, staged in the jal's delay slot at 0x4021f760).
        ::manager::CharacterClass* const countClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
        const int32_t motionCount = countClass->additionMotionCount;
        if (!(i < motionCount)) {  // 4021f768/f76c
            return 0;              // 4021f774 v0 = 0
        }
        const int32_t entryFlag = reinterpret_cast<const ::manager::AdditionMotion*>(entry)->state;

        if (entryFlag != -2) {
            // 4021f700-f718: decode the SECOND descriptor, the ninth argument.
            const int32_t motionDesc = *motionRef;        // 4021f700 lw v1,0(s3)
            int32_t motionObj = 0;                        // 4021f718 daddu a0,zero
            if ((motionDesc & ptrMask) != 0) {            // 4021f704/f708
                motionObj = *reinterpret_cast<int32_t*>(  // 4021f70c subu, f714 lw
                    reinterpret_cast<uint8_t*>(motionRef) - (motionDesc & ptrMask));
            }

            int32_t computed = 0;                                     // 4021f748 daddu v1,zero
            if (motionObj != 0 && motionObj != *dldSysUndefSymbol) {  // 4021f71c / f724
                const std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(motionObj));
                const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(obj);
                const int32_t base = static_cast<int32_t>(sheet->dataAdrs);
                const int32_t stride = static_cast<int32_t>(sheet->type->recordSize);
                const int32_t index =
                    static_cast<int32_t>((static_cast<uint32_t>(motionDesc) >> ::kernel::ps2mem::kBackRefIndexShift) &
                                         ::kernel::ps2mem::kBackRefIndexMask);
                computed = base + index * stride;
            }

            if (computed == reinterpret_cast<const ::manager::AdditionMotion*>(entry)->curAnimation) {
                return 1;
            }
        }
        ++i;           // 4021f6fc / f754
        entry += 128;  // 4021f758 addiu s0,128
    }
}

}  // namespace gamecore
