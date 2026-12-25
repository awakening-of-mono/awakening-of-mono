#pragma once
#include "../script/scr_mode_status_struct.h"

#include "../../manager/character/script_class_header_struct.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// Forward declarations
namespace gamecore {
extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);
}  // namespace gamecore
extern void _gcCreateChildScriptObj(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, int p5, int p6, uint32_t p7,
                                    void* p8);
namespace gamecore {
extern void SetScriptCharacterObjReleaseCallBackFunc(void* scriptContext, void* funcPtr, void* bossWork);
}

// Boss startup helpers
namespace gamecore {
extern int SCRGetSizeOfBossWork(void* scriptContext);
}
namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}
namespace gamecore {
extern void* SCRCharaInitBossWork(void* ptr, void* scriptContext);
}
namespace gamecore {
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
}
namespace gamecore {
inline uint32_t getWormIKWork(void* scriptContext);
}  // GAMECORE 0x40208308
namespace gamecore {}

// Exact port of nico_snakeCBossStart (RETAIL GAMECORE 0x401BA910)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A67E0 -- character work size and tail; container tail offsets
// UPGRADED: mods -- nico_snakeCBossStart is hookable
//   Allocates and initializes the Snake C boss work structure.
//   Sets up the script data system, worm IK, clears state fields,
//   and tail-calls isysJumpSubThread to begin execution.
inline void nico_snakeCBossStart() {
    AOM_MOD_HOOK(nico_snakeCBossStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = ::gamecore::SCRGetSizeOfBossWork(scriptContext);
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::SnakeCWork) + 0x33)))));

    ::manager::ScriptCharacterClass* ctx =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    ctx->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* ctx2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = ::gamecore::_SCRMallocAlign(bossMemory, sizeof(::gamecore::SnakeCWork), 0x10);
    ctx2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = ::gamecore::SCRCharaInitBossWork(bossMemory, scriptContext);
    ::gamecore::SnakeCWork* const work = static_cast<::gamecore::SnakeCWork*>(characterWork);
    work->hdr.charaDef.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    ::gamecore::SetScriptCharacterObjReleaseCallBackFunc(
        scriptContext,
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        bossWork);

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptDataId = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    gamecore::initScriptDataSystem(scriptContext, scriptDataId);

    ::gamecore::getWormIKWork(scriptContext);

    work->fadeFront = 0;
    work->fadeCenter = 0;
    work->fadeBack = 0;
    work->deflateEnd = 0;
    work->upGround = 0;

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::runBossScriptLoopWithAttacks))),
                                characterWork);
}

#include "../nico/nico_common.h"
#include "../script/scr_func.h"

#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===

// Exact port of SCRFuncSnakeCDeflateEnd (RETAIL GAMECORE 0x401BAA80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A68E8 -- character work offsets
// UPGRADED: mods -- SCRFuncSnakeCDeflateEnd is hookable
inline void SCRFuncSnakeCDeflateEnd(void* obj) {
    AOM_MOD_HOOK(SCRFuncSnakeCDeflateEnd, obj);
    ::gamecore::SnakeCWork* const aiWork =
        static_cast<::gamecore::SnakeCWork*>(GetSCRCharaAIWorkPtr(obj));  // 401baa88: a0 forwarded
    aiWork->deflateEnd = 1;
}

// Exact port of SCRFuncSnakeCUpGroundInit (RETAIL GAMECORE 0x401BAAA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6910 -- character work offsets
// UPGRADED: mods -- SCRFuncSnakeCUpGroundInit is hookable
inline void SCRFuncSnakeCUpGroundInit(void* obj) {
    AOM_MOD_HOOK(SCRFuncSnakeCUpGroundInit, obj);
    ::gamecore::SnakeCWork* const aiWork =
        static_cast<::gamecore::SnakeCWork*>(GetSCRCharaAIWorkPtr(obj));  // 401baab0: a0 forwarded
    aiWork->upGround = 1;
}

// Exact port of SCRFuncSnakeCUpGroundMain (RETAIL GAMECORE 0x401BAAD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6938 -- script control work and character work offsets
// UPGRADED: mods -- SCRFuncSnakeCUpGroundMain is hookable
inline void SCRFuncSnakeCUpGroundMain(void* selfObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRFuncSnakeCUpGroundMain, selfObj, packedRef);
    ::gamecore::SnakeCWork* const aiWork = static_cast<::gamecore::SnakeCWork*>(GetSCRCharaAIWorkPtr(selfObj));

    // Gate: request active AND no result pending
    if (aiWork->upGround == 0) {
        return;
    }
    if (reinterpret_cast<::gamecore::WormCtrlWork*>(aiWork->scrDataCtrlWork10.moveCtrlWork)->onFlatGround != 0) {
        return;
    }

    // Resolve script-arg target object (NICO VM convention)
    uint32_t uVar = *packedRef;
    int obj;
    if ((uVar & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        obj = 0;
    } else {
        obj =
            *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - (uVar & ::kernel::ps2mem::kBackRefOffsetMask));
    }
    // no local extern: at global scope this declares ::DldSysUndefSymbol (unsigned int),
    // which nothing defines.  The real symbol is gamecore::DldSysUndefSymbol (int).
    int targetEntry;
    if ((obj == 0) || (obj == static_cast<int>(::gamecore::DldSysUndefSymbol))) {
        targetEntry = 0;
    } else {
        uintptr_t objPtr = static_cast<uintptr_t>(static_cast<uint32_t>(obj));
        int inner = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(reinterpret_cast<::kernel::SheetHeader*>(objPtr)->type.addr)
                ->recordSize);
        targetEntry =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objPtr))->dataAdrs) +
            static_cast<int>(((uVar >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask)) *
                inner;
    }

    if (targetEntry != 0) {
        uint32_t key =
            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(targetEntry))->statusBit;
        // 401a69e0 jal [R_MIPS_26 'CharaCtrlSetScriptCtrlStatus'] ; a0 = s2 = selfObj,
        // a1 = *(targetEntry+4).  Routed to the one faithful 0x4024CD00 body (see the
        // shim declaration at the top of this file).
        ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(selfObj)),
                                                key);
    }

    // Reset pending request flag in both completion paths
    aiWork->upGround = 0;
}

// Exact port of nico_snakeBellyFrontTexEnd (PREVIEW GAMECORE 0x401A6A08):
// UPGRADED: mods -- nico_snakeBellyFrontTexEnd is hookable
inline void nico_snakeBellyFrontTexEnd() {
    AOM_MOD_HOOK(nico_snakeBellyFrontTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyFrontTexAnim));
    // BellyFront ctx
}

// Exact port of nico_snakeBellyFrontTexStart (PREVIEW GAMECORE 0x401A6A40):
// UPGRADED: mods -- nico_snakeBellyFrontTexStart is hookable
inline void nico_snakeBellyFrontTexStart() {
    AOM_MOD_HOOK(nico_snakeBellyFrontTexStart);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyFrontTexAnim));
    // BellyFront ctx
}

// Exact port of nico_snakeBellyCenterTexEnd (PREVIEW GAMECORE 0x401A6A80):
// UPGRADED: mods -- nico_snakeBellyCenterTexEnd is hookable
inline void nico_snakeBellyCenterTexEnd() {
    AOM_MOD_HOOK(nico_snakeBellyCenterTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyCenterTexAnim));
}

// Exact port of nico_snakeBellyCenterTexStart (PREVIEW GAMECORE 0x401A6AB8):
// UPGRADED: mods -- nico_snakeBellyCenterTexStart is hookable
inline void nico_snakeBellyCenterTexStart() {
    AOM_MOD_HOOK(nico_snakeBellyCenterTexStart);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyCenterTexAnim));
    // BellyCenter ctx
}

// Exact port of nico_snakeBellyBackTexEnd (PREVIEW GAMECORE 0x401A6AF8):
// UPGRADED: mods -- nico_snakeBellyBackTexEnd is hookable
inline void nico_snakeBellyBackTexEnd() {
    AOM_MOD_HOOK(nico_snakeBellyBackTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyBackTexAnim));
}

// Exact port of nico_snakeBellyBackTexStart (PREVIEW GAMECORE 0x401A6B30):
// UPGRADED: mods -- nico_snakeBellyBackTexStart is hookable
inline void nico_snakeBellyBackTexStart() {
    AOM_MOD_HOOK(nico_snakeBellyBackTexStart);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyBackTexAnim));
    // BellyBack ctx
}

// Exact port of nico_snakeAllTexEnd (PREVIEW GAMECORE 0x401A6B70):
// UPGRADED: mods -- nico_snakeAllTexEnd is hookable
inline void nico_snakeAllTexEnd() {
    AOM_MOD_HOOK(nico_snakeAllTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyFrontTexAnim));
    // BellyFront ctx
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyCenterTexAnim));
    // BellyCenter ctx
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::snakeBellyBackTexAnim));
    // BellyBack ctx
}
