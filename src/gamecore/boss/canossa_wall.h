#pragma once
#include "../../kernel/isys/sheet_header_struct.h"

#include "../script/scr_functions_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {
inline bool aom_netColossusMirrored(std::uint32_t obj);  // link/bridges/net_colossus.h

// Exact port of SCRFuncMinoBCanossaWallBreak (RETAIL GAMECORE 0x40168A58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40160B38 -- at most four breaks, counted in the character work
// UPGRADED: online -- where another player's game controls Barba, that one says which walls fall
// UPGRADED: mods -- SCRFuncMinoBCanossaWallBreak is hookable
inline void SCRFuncMinoBCanossaWallBreak(void* scrWork, void* refSlot, const uint32_t* judgeResource,
                                         uint8_t* subRefObj, float distance) {
    AOM_MOD_HOOK(SCRFuncMinoBCanossaWallBreak, scrWork, refSlot, judgeResource, subRefObj, distance);
    if (aom_netColossusMirrored(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(scrWork))))
        return;
    std::int32_t* const breakCount =
        &static_cast<::gamecore::MinotaurBWork*>(GetSCRCharaAIWorkPtr(scrWork))->canossaWallBreak;

    // --- Step 1: resolve refSlot -> s2 ---
    uint32_t refWord = *reinterpret_cast<uint32_t*>(refSlot);
    uint32_t refLow = refWord & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t refResolved = 0;
    if (refLow != 0) {
        refResolved = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(refSlot) - refLow);
    }
    int32_t gameObjRec = 0;
    if (refResolved != 0 && refResolved != DldSysUndefSymbol) {
        gameObjRec = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(refResolved))->dataAdrs);
    }
    if (*breakCount >= 4)
        return;
    if (gameObjRec == 0)
        return;

    // --- Step 2: character class of the resolved object ---
    int32_t objRef = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObjRec))->loadedObj);
    if (objRef == 0)
        return;
    if (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objRef))) == 0)
        return;  // null-check call, discarded
    ::manager::CharacterClass* charClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objRef)));  // real-use call

    // --- Step 3: resolve subRefObj the same way, into an indexed gate value ---
    uint32_t subWord = *reinterpret_cast<uint32_t*>(subRefObj);
    uint32_t subLow = subWord & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t subResolved = 0;
    if (subLow != 0) {
        subResolved = *reinterpret_cast<int32_t*>(subRefObj - subLow);
    }
    int32_t gateVal = 0;
    if (subResolved != 0 && subResolved != DldSysUndefSymbol) {
        uint32_t idx = (subWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        int32_t entryTbl = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(subResolved))->type.addr);
        int32_t subBase = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(subResolved))->dataAdrs);
        int32_t stride = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(entryTbl))->recordSize);
        gateVal = subBase + static_cast<int32_t>(idx) * stride;
    }
    int32_t expectedCtrl = static_cast<int32_t>(charClass->animation.curAnimation.addr);
    if (gateVal != expectedCtrl)
        return;

    // --- Step 4: XZ-plane range gate between objRef and scrWork ---
    ::manager::LayoutClass* objA =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objRef)));
    ::manager::LayoutClass* objB = ::manager::GetLayoutClass(static_cast<uint8_t*>(scrWork));
    const float* posA = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(objA->posPtr.addr));
    const float* posB = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(objB->posPtr.addr));
    const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(posA), ::vu0::load(posB));
    const ::vu0::vec4f sq = ::vu0::vmul(d, d);  // vmul.xz, then vaddbc.x.z
    float distXZ = std::fabs(::vu0::vsqrt(::vu0::vaddbc_z(sq, sq).x));
    if (!(distXZ < distance))
        return;

    // --- Step 5: per-skeleton-focus judge-volume test loop ---
    const char* const kSkelFocusTable[12] = {
        "SkelFocusDef_MINO_B_Opt_HandR_Front", "SkelFocusDef_MINO_B_Opt_HandR_Back",
        "SkelFocusDef_MINO_B_Opt_HandR_Right", "SkelFocusDef_MINO_B_Opt_HandL_Front",
        "SkelFocusDef_MINO_B_Opt_HandL_Back",  "SkelFocusDef_MINO_B_Opt_HandL_Left",
        "SkelFocusDef_MINO_B_Opt_FootR_Front", "SkelFocusDef_MINO_B_Opt_FootR_Back",
        "SkelFocusDef_MINO_B_Opt_FootR_Right", "SkelFocusDef_MINO_B_Opt_FootL_Front",
        "SkelFocusDef_MINO_B_Opt_FootL_Back",  "SkelFocusDef_MINO_B_Opt_FootL_Left",
    };
    float quatOut[4];
    float posOut[4];  // sp+112 (a1 there, and a3 of the judge-volume call below)
    int32_t resultBuf[24];
    for (int32_t state = 0; state < 12; ++state) {
        int32_t boneIdx = static_cast<int32_t>(::kernel::xff_import::importedRecordField(
            kSkelFocusTable[state], offsetof(::manager::SkelFocusDef, focusNode)));
        ::manager::GetMotionNodeQuaternionPos(quatOut, posOut, reinterpret_cast<uint8_t*>(scrWork), boneIdx, 1);

        int32_t judgeObj = static_cast<int32_t>(::kernel::xff_import::importedRecordField(
            "GameObject_CANOSSA_ENV", offsetof(::gamecore::GameObject, loadedObj)));
        int32_t hit = 0;
        if (judgeObj != 0) {
            hit = ::manager::CheckPositionInsideOfJudgeVolumeObject(resultBuf, judgeObj, judgeResource, posOut);
        }
        if (hit != 0) {
            uint32_t ctrlRec =
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRCanossaWallBreak"));
            int32_t bitIndex = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(ctrlRec))->statusBit);
            // 0x4024CD00 takes the OBJECT (a0) and resolves the character class itself -- objRef
            // is passed straight through, no charClass cast.  See the reroute note above.
            ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(objRef)),
                                                    static_cast<std::uint32_t>(bitIndex));
            *breakCount = *breakCount + 1;
            return;
        }
    }
}

// Exact port of SCRCanossaWallBreakEnd (RETAIL GAMECORE 0x40168E50) -- retail-only.
// UPGRADED: mods -- SCRCanossaWallBreakEnd is hookable
inline void SCRCanossaWallBreakEnd(void* selfObj) {
    AOM_MOD_HOOK(SCRCanossaWallBreakEnd, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::decrementCanossaWallCounter));
}

// Exact port of SCRCanossaWallDelete (RETAIL GAMECORE 0x40168E70)
// UPGRADED: mods -- SCRCanossaWallDelete is hookable
inline void SCRCanossaWallDelete(void* selfObj) {
    AOM_MOD_HOOK(SCRCanossaWallDelete, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setCanossaWallDeletedFlags));
}

// Exact port of decrementCanossaWallCounter (RETAIL GAMECORE 0x40168E90)
// Name invented: not in the binary
inline void decrementCanossaWallCounter() {
    uint64_t obj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (obj != 0) {
        ::gamecore::MinotaurBWork* const aiWork = static_cast<::gamecore::MinotaurBWork*>(
            ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
        int32_t* counterPtr = &aiWork->canossaWallBreak;
        int32_t count = *counterPtr;
        if (count > 0) {
            *counterPtr = count - 1;
        }
    }
}

// Exact port of setCanossaWallDeletedFlags (RETAIL GAMECORE 0x40168ED8)
// Name invented: not in the binary
// UPGRADED: mods -- setCanossaWallDeletedFlags is hookable
inline void setCanossaWallDeletedFlags() {
    AOM_MOD_HOOK(setCanossaWallDeletedFlags);
    ::gamecore::setGameFlagForGameObj(::kernel::xff_import::importedRecordField(
        "GameObject_CANOSSA_WALL11", offsetof(::gamecore::GameObject, loadedObj)));
    ::gamecore::setGameFlagForGameObj(::kernel::xff_import::importedRecordField(
        "GameObject_CANOSSA_WALL16", offsetof(::gamecore::GameObject, loadedObj)));
    ::gamecore::setGameFlagForGameObj(::kernel::xff_import::importedRecordField(
        "GameObject_CANOSSA_WALL17", offsetof(::gamecore::GameObject, loadedObj)));
}
}  // namespace gamecore
