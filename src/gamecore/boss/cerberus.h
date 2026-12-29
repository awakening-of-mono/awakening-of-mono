#pragma once

#include "../../manager/character/script_class_header_struct.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"  // vu0 namespace (vec4f, load, vmul, etc.)
#include "../ios/isys_accessors.h"             // getCurrentEntityData()
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {
extern int SCRGetSizeOfBossWork(void* obj);
}
namespace gamecore {
extern void* SCRCharaInitBossWork(void* mem, void* ctx);
}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}

// Character-class accessors
namespace gamecore {}

// Script-ctrl / init
namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}
namespace gamecore {
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
}
namespace gamecore {
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
}
// MANAGER 0x40243850, body in manager/character/character_obj_config.h.
namespace manager {
inline void SetCharacterObjParentPlaneDiscontinuousJudgeFunc(uint32_t charObj, uint32_t func);
}

extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);

namespace gamecore {

// ---------------------------------------------------------------------------
// Forward declarations — gamecore-namespace symbols used in cerberus functions.
// ---------------------------------------------------------------------------

// NOTE: getLineData, getSCRDataCtrlWork declared via block-scope externs inside each caller
// to avoid namespace conflicts and ambiguity with other TUs.
inline int getPlayerColCont2(uint32_t param);
inline void aom_netCenobiaBroken(std::int32_t obj);  // link/bridges/net_colossus.h
extern int DldSysUndefSymbol;

// Exact port of nico_cerberusRStart (RETAIL GAMECORE 0x4013F4A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013A078 -- character work size and tail; container tail offsets
// UPGRADED: mods -- nico_cerberusRStart is hookable
inline void nico_cerberusRStart() {
    AOM_MOD_HOOK(nico_cerberusRStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = SCRGetSizeOfBossWork(scriptContext);
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::CerberusWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::CerberusWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, scriptContext);
    static_cast<::gamecore::CerberusWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(scriptContext,
                                             ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                                                 ::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
                                             bossWork);

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    // GetScriptClass returns int (PS2 ptr-as-int); zero-extend via uint32_t before casting to ptr.
    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    initScriptDataSystem(scriptContext, scriptData);

    ::gamecore::CerberusWork* const charWork = static_cast<::gamecore::CerberusWork*>(characterWork);
    charWork->playerParentObj = 0;

    const struct {
        const char* def;
        const char* focus;
    } lwsDefs[6] = {
        {"ScriptAnimationObjDef_CERBERUS_ARMOR_HEAD", "SkelFocusDef_LEO_HEAD"},
        {"ScriptAnimationObjDef_CERBERUS_ARMOR_NECK1", "SkelFocusDef_LEO_NECK_B"},
        {"ScriptAnimationObjDef_CERBERUS_ARMOR_NECK2", "SkelFocusDef_LEO_NECK_A"},
        {"ScriptAnimationObjDef_CERBERUS_ARMOR_BACK", "SkelFocusDef_LEO_CHEST"},
        {"ScriptAnimationObjDef_CERBERUS_ARMOR_KATA_L", "SkelFocusDef_LEO_F_MOMO_L"},
        {"ScriptAnimationObjDef_CERBERUS_ARMOR_KATA_R", "SkelFocusDef_LEO_F_MOMO_R"},
    };
    for (int i = 0; i < 6; i++) {
        std::int64_t lws = _SCRSetupLWSWithTargetNodeParent(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(lwsDefs[i].def)),
            static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(scriptContext)),
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(lwsDefs[i].focus)));
        charWork->armorLws[i] = static_cast<uint32_t>(lws);
        ::_SCRStartLWS(static_cast<uint64_t>(lws), -1, 2, 0);
    }

    for (int i = 0; i < 6; i++) {
        ::_SCRStartLWS(static_cast<uint64_t>(charWork->armorLws[i]), -1, 2, 0);
    }

    ::manager::SetCharacterObjParentPlaneDiscontinuousJudgeFunc(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(scriptContext)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::isBit1Clear));
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::runBossScriptLoopSimple))),
                                characterWork);  // 0x4013F734
}

void setEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attrBits);

inline void setEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attrBits);

// Exact port of SCRCerberusArmorBroken (RETAIL GAMECORE 0x40140A88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013B6E8 -- character work offsets
// UPGRADED: online -- notes that this armour is broken, for the players who come later
// UPGRADED: mods -- SCRCerberusArmorBroken is hookable
inline void SCRCerberusArmorBroken(int32_t obj) {
    AOM_MOD_HOOK(SCRCerberusArmorBroken, obj);
    aom_netCenobiaBroken(obj);
    const ::gamecore::CerberusWork* const aiWork = static_cast<const ::gamecore::CerberusWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    // `lw` is a 32-bit SIGNED load into the 64-bit a0.
#define AIWORK_LWS_HANDLE(i) static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(aiWork->armorLws[i])))
    ::_SCRStartLWS(AIWORK_LWS_HANDLE(0), -1, 4, 0);
    ::_SCRStartLWS(AIWORK_LWS_HANDLE(4), -1, 4, 0);
    ::_SCRStartLWS(AIWORK_LWS_HANDLE(5), -1, 4, 0);
    ::_SCRStartLWS(AIWORK_LWS_HANDLE(1), -1, 3, 0);
    ::_SCRStartLWS(AIWORK_LWS_HANDLE(2), -1, 3, 0);
    ::_SCRStartLWS(AIWORK_LWS_HANDLE(3), -1, 3, 0);
#undef AIWORK_LWS_HANDLE
}

// Exact port of SCRFuncCerberusSetPlayerParentObj (RETAIL GAMECORE 0x40140CF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013BA30 -- script control work and character work offsets
// UPGRADED: mods -- SCRFuncCerberusSetPlayerParentObj is hookable
inline void SCRFuncCerberusSetPlayerParentObj(uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncCerberusSetPlayerParentObj, selfObj);
    // a0 = selfObj: 0x4013ba40 `jal 0x401872f0` with `daddu s0,a0,zero` in the delay slot, then
    // 0x4013ba48 `daddu a0,s0,zero` re-passes the same object to getSCRDataCtrlWork.
    int aiWorkAddr = static_cast<int>(reinterpret_cast<intptr_t>(::gamecore::GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(selfObj))))));
    int ctrlAddr = static_cast<int>(reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(selfObj))))));
    ::gamecore::SCRDataCtrlWork* ctrl =
        ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(static_cast<std::uint32_t>(ctrlAddr));
    int colCont = getPlayerColCont2(ctrl->playerObj.addr);
    ::gamecore::SCRDataCtrlWork* colContAsCtrl =
        ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(static_cast<std::uint32_t>(colCont));
    ::kernel::ps2mem::ps2ptr<::gamecore::CerberusWork>(static_cast<std::uint32_t>(aiWorkAddr))->playerParentObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::ColCont2>(static_cast<std::uint32_t>(colCont))->parentObj;
}

}  // namespace gamecore

#include "../../manager/collision/collision_db.h"
// === end transitional wrapper ===
