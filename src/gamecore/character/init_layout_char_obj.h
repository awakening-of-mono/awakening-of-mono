#pragma once
#include "../../manager/character/character_class_struct.h"
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

extern int32_t DldSysUndefSymbol;  // link/link_globals.cpp

// Exact port of initLayoutCharObj (RETAIL GAMECORE 0x40100000)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40100000 -- character class offsets, ForceAcceptMotion at 0.0, adds ResetCharacterClassIKNodeInterpInfo
// UPGRADED: mods -- initLayoutCharObj is hookable
void initLayoutCharObj(int* obj, std::int32_t a1 /*flag, unused*/) {  // 0x40100000
    AOM_MOD_HOOK(initLayoutCharObj, obj, a1);
    int32_t param = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param)));  // 40100014 (a0=param)
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc == nullptr)
        return;  // beq s0,zero -> epilogue (v0=0)

    int32_t first = 0;  // 0x40100028..0x40100088
    {
        const uint32_t modeRefAddr =
            static_cast<uint32_t>(static_cast<int32_t>(ccObj->classDef) + 0xec);      // lw a3,4416(s0); addiu
        const uint32_t packedRef = *::kernel::ps2mem::ps2ptr<uint32_t>(modeRefAddr);  // lw a2,0(v1)
        const uint32_t back = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t sheetBase = back ? *::kernel::ps2mem::ps2ptr<int32_t>(modeRefAddr - back) : 0;
        if (sheetBase != 0 && sheetBase != DldSysUndefSymbol) {
            const int32_t field8 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetBase))->type.addr);
            const int32_t base16 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetBase))->dataAdrs);
            const int32_t stride = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(field8))->recordSize);
            first = base16 + static_cast<int32_t>((packedRef >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                  ::kernel::ps2mem::kBackRefIndexMask) *
                                 stride;
        }
    }
    int32_t controlMode;                          // s1 = second resolve or fallback
    if (first == 0) {                             // beq v0,zero,0x40100100
        controlMode = ccObj->defaultControlMode;  // lw s1,688(s0)
    } else {
        controlMode = 0;  // 0x40100094..0x401000f8 (identical)
        {
            const uint32_t modeRefAddr =
                static_cast<uint32_t>(static_cast<int32_t>(ccObj->classDef) + 0xec);      // lw a3,4416(s0); addiu
            const uint32_t packedRef = *::kernel::ps2mem::ps2ptr<uint32_t>(modeRefAddr);  // lw a2,0(v1)
            const uint32_t back = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
            const int32_t sheetBase = back ? *::kernel::ps2mem::ps2ptr<int32_t>(modeRefAddr - back) : 0;
            if (sheetBase != 0 && sheetBase != DldSysUndefSymbol) {
                const int32_t field8 = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetBase))->type.addr);
                const int32_t base16 = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetBase))->dataAdrs);
                const int32_t stride = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(field8))->recordSize);
                controlMode = base16 + static_cast<int32_t>((packedRef >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                            ::kernel::ps2mem::kBackRefIndexMask) *
                                           stride;
            }
        }
    }

    (void)::manager::DebugCallCharacterObjMotionLeaveFunc(param);  // 40100104 (a0=param)
    ::manager::ForceAcceptMotion(0.0f, cc, ccObj->defaultMotion);
    ::manager::forceAcceptMotionControlChange(ccObj, controlMode);  // a0 = s0, a1 = s1
    ::manager::ResetCharacterClassSyncMode(cc);
    ::manager::ResetCharacterClassMotInterpInfo(ccObj);
    ::manager::ResetCharacterClassIKInfo(ccObj);
    ::manager::ResetCharacterClassIKNodeInterpInfo(ccObj);  // 40100140
    ::manager::ResetCharacterClassFallDownInfo(cc);
    ::manager::SetCharacterClassWindDynamics(ccObj, nullptr);      // a1 = 0
    ::manager::DebugResetCharacterObjControlTarget(param, param);  // a0=param, a1=param
    ::manager::ResetCharacterClassCtrlRelationInfos(cc);
    ::manager::resetCharacterClassDynamicsElement(cc);
    ::manager::ResetCharacterClassSlideStatus(ccObj);
    ::manager::ResetCharacterClassPositionMemoryInfo(cc);
    ::manager::ResetCharacterClassWaterStatus(cc);
    ::manager::ResetCharacterClassMotionInterpRootOfs(ccObj, nullptr);
    ::manager::ReleaseCharacterClassMotSyncAnim(reinterpret_cast<char*>(obj));  // a0=param
    ccObj->clothResetSteps = 5;                                                 // sb 5,1322(s0)
    uint8_t* dmg = reinterpret_cast<uint8_t*>(::manager::GetDamageClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param))));  // 401001a8 (a0=param)
    ::ResetDamageClass(dmg);                                                // tail j at 401001c4 (a0=v0)
}

}  // namespace gamecore
