#pragma once
#include "../../kernel/isys/sheet_header_struct.h"

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"     // kernel::ps2mem::ps2lowp — sub-64KB low-RAM read routing
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../stage/stage_layout_struct.h"

// Forward declarations
namespace gamecore {
extern int SCRGetSizeOfBossWork(void* scriptContext);
}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}
namespace gamecore {
extern void* SCRCharaInitBossWork(void* ptr, void* scriptContext);
}
namespace gamecore {}
namespace gamecore {
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
}

// Exact port of nico_tortoiseBossStart (RETAIL GAMECORE 0x401CA428)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1BB0 -- nine tail words zeroed and a delete callback that unloads the gcGlobalVar+0x304 group
// UPGRADED: mods -- nico_tortoiseBossStart is hookable
inline void nico_tortoiseBossStart() {
    AOM_MOD_HOOK(nico_tortoiseBossStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = ::gamecore::SCRGetSizeOfBossWork(scriptContext);
    // 0x40003BF0 iosCreatePartition(a0=parent partition, a1=size).
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::TortoiseWork) + 0x33)))));

    ::manager::ScriptCharacterClass* ctx =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    ctx->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* ctx2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = ::gamecore::_SCRMallocAlign(bossMemory, sizeof(::gamecore::TortoiseWork), 0x10);
    ctx2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = ::gamecore::SCRCharaInitBossWork(bossMemory, scriptContext);
    static_cast<::gamecore::TortoiseWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    ::gamecore::SetScriptCharacterObjReleaseCallBackFunc(
        scriptContext,
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
        bossWork);

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    uint8_t* dataPtr = ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext));
    uint32_t scriptDataId = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    gamecore::initScriptDataSystem(scriptContext, scriptDataId);

    ::gamecore::TortoiseWork* const work = static_cast<::gamecore::TortoiseWork*>(characterWork);
    work->fallPatienceCunter = 0;
    work->missileRadiusMode = ::gamecore::kTortoiseMissileScatterWide;
    work->rockCount = 0;
    work->crackAnimTimer = 0;
    work->plsChargeLws = 0;
    work->wallCaseFlag = 0;
    work->demoFlag = 0;
    work->moveTime = 0;
    work->nextAtkTime = 0;
    ::manager::SetScriptObjDeleteCallBackFunc(
        static_cast<uint8_t*>(scriptContext),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::tortoiseUnloadBossRockGroupObjs),
        0u);  // 401ca518

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::nico_bossTortoiseAIMain))),
                                characterWork);
}

// Exact port of SCRConditionTortoiseGeyserDamaged (RETAIL GAMECORE 0x401CB368)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2940 -- character work offsets
// UPGRADED: mods -- SCRConditionTortoiseGeyserDamaged is hookable
inline int SCRConditionTortoiseGeyserDamaged(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionTortoiseGeyserDamaged, selfObj);
    const ::gamecore::TortoiseWork* const aiWork =
        static_cast<const ::gamecore::TortoiseWork*>(::gamecore::GetSCRCharaAIWorkPtr(selfObj));
    return aiWork->geyserDamaged;
}

namespace gamecore {
// Exact port of SCRConditionTortoiseGeyserHitColAttr (RETAIL GAMECORE 0x401CB388)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2960 -- character work offsets
// UPGRADED: mods -- SCRConditionTortoiseGeyserHitColAttr is hookable
inline bool SCRConditionTortoiseGeyserHitColAttr(void* ctx, uint64_t colAttrMask, uint64_t colAttrExpected) {
    AOM_MOD_HOOK(SCRConditionTortoiseGeyserHitColAttr, ctx, colAttrMask, colAttrExpected);
    const ::gamecore::TortoiseWork* const aiWork =
        static_cast<const ::gamecore::TortoiseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx));
    uint64_t colAttr = aiWork->geyserHitColAttr;
    return colAttrExpected == (colAttrMask & colAttr);
}
}

namespace manager {
void GetScriptAnimationSubObjectWithTypeFiltering(int32_t obj, int32_t filterType, uint32_t callbackWord,
                                                  int32_t callbackParam);
}

namespace gamecore {

extern int32_t DldSysUndefSymbol;
inline void aom_netGeysers(std::uint32_t gameObject);  // link/bridges/net_colossus.h

// Exact port of SCRFuncTortoiseGeyserDamagedMain (RETAIL GAMECORE 0x401CB2E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B28C0 -- character work offsets
// UPGRADED: online -- notes the geysers, which every player's game keeps at the same time
// UPGRADED: mods -- SCRFuncTortoiseGeyserDamagedMain is hookable
inline void SCRFuncTortoiseGeyserDamagedMain(void* selfObj, uint32_t* geyserRef) {
    AOM_MOD_HOOK(SCRFuncTortoiseGeyserDamagedMain, selfObj, geyserRef);
    const int32_t aiWork = static_cast<int32_t>(reinterpret_cast<intptr_t>(::gamecore::GetSCRCharaAIWorkPtr(selfObj)));

    int32_t geyserSheet;
    const uint32_t off = *geyserRef & ::kernel::ps2mem::kBackRefOffsetMask;
    if (off == 0) {
        geyserSheet = 0;
    } else {
        geyserSheet = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(geyserRef) - off);
    }

    int32_t geyserObj = 0;
    if (geyserSheet != 0 && geyserSheet != DldSysUndefSymbol) {
        geyserObj = static_cast<int32_t>(
            reinterpret_cast<::kernel::SheetHeader*>(static_cast<intptr_t>(geyserSheet))->dataAdrs);
    }

    ::kernel::ps2mem::ps2ptr<::gamecore::TortoiseWork>(static_cast<std::uint32_t>(aiWork))->geyserDamaged = 0;

    aom_netGeysers(static_cast<uint32_t>(geyserObj));
    const int32_t animObj = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<uint32_t>(geyserObj))->loadedObj);

    ::manager::GetScriptAnimationSubObjectWithTypeFiltering(
        animObj, 2, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::checkAIPickupCollision),
        aiWork);
}

// Exact port of decrementKameRockCountUnlessDemo (RETAIL GAMECORE 0x401CBDB0)
// Name invented: not in the binary
inline void decrementKameRockCountUnlessDemo() {
    const std::uint64_t boss =
        SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (boss == 0) {
        return;
    }
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(boss))));
    if (aiWork->demoFlag != 0) {
        return;
    }
    std::int32_t* const count = &aiWork->rockCount;
    if (*count > 0) {
        *count = *count - 1;
    }
}

// Exact port of nico_bossTortoiseAIMain (RETAIL GAMECORE 0x401CB198)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2800 -- the per-frame doubleword clear is at +0x41B8
// UPGRADED: mods -- nico_bossTortoiseAIMain is hookable
inline void nico_bossTortoiseAIMain(void* work) {
    AOM_MOD_HOOK(nico_bossTortoiseAIMain, work);
    ::kernel::isysGetThisSubThread();
    for (;;) {
        const int32_t self = ::kernel::isysGetThisSubThread();
        SCRExecBossPreProcess(*reinterpret_cast<uint32_t*>(work));
        ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));
        updateScriptDataSystem(static_cast<uintptr_t>(self));
        static_cast<::gamecore::TortoiseWork*>(work)->geyserHitColAttr = 0;  // 401cb1d8 sd, a jal delay slot
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*reinterpret_cast<uint32_t*>(work));
        scrRunM(1);
    }
}

}  // namespace gamecore
