#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/vu0_intrinsics.h"   // vu0 namespace (vec4f, load, vsub, vsqrt, ...)
#include "../script/character_work_retail_layout.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../manager/character/script_class_header_struct.h"

using gamecore::GetSCRCharaAIWorkPtr;
extern void GetStageCenter(uint32_t* out, uint32_t pos);
namespace gamecore {
int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup, uint32_t geo,
                         uint32_t mode);
}
// Exact port of selectSmallestIndices (RETAIL GAMECORE 0x4015FD60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40159200 -- same algorithm, rewritten without 32-bit pointer arithmetic
// out[0..n) receives the indices of the n smallest of vals[0..count), ascending. out starts as {argmax, 0, 0...}:
// only out[0] is seeded (the max search starts from vals[n]), the binary's own quirk.
// UPGRADED: mods -- selectSmallestIndices is hookable
inline void selectSmallestIndices(int32_t* out, int32_t n, int32_t count, const float* vals) {
    AOM_MOD_HOOK(selectSmallestIndices, out, n, count, vals);
    int32_t seed = 0;
    if (n > 0) {
        for (int32_t i = 0; i < n; ++i) {
            out[i] = 0;
        }
        seed = n;
    }
    float best = vals[seed];  // 4015fda0
    for (int32_t j = 0; j < count; ++j) {
        if (best < vals[j]) {
            out[0] = j;
            best = vals[j];
        }
    }
    for (int32_t j = 0; j < count; ++j) {  // 4015fde8
        for (int32_t k = 0; k < n; ++k) {
            const int32_t cur = out[k];
            if (vals[j] <= vals[cur] && cur != j) {  // 4015fe0c / fe18
                int32_t carry = cur;
                out[k] = j;
                for (int32_t m = k + 1; m < n; ++m) {
                    const int32_t next = out[m];
                    out[m] = carry;
                    carry = next;
                }
                break;
            }
        }
    }
}

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}
namespace gamecore {
extern void* SCRCharaInitBossWork(void* mem, void* ctx);
}
namespace gamecore {
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
}
namespace gamecore {}
namespace gamecore {
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
}
namespace gamecore {
extern int SCRGetSizeOfBossWork(void* obj);
}

// Exact port of SCRFuncKirinCameraNeckDownIdSet (RETAIL GAMECORE 0x40160D98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A180 -- same instructions at the retail address
// UPGRADED: mods -- SCRFuncKirinCameraNeckDownIdSet is hookable
inline void SCRFuncKirinCameraNeckDownIdSet(int32_t obj) {
    AOM_MOD_HOOK(SCRFuncKirinCameraNeckDownIdSet, obj);
    ::manager::LayoutClass* const charWork =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4015a188
    charWork->cameraCondMode = 10;                                                                 // 4015a198
}

// Exact port of SCRFuncKirinCameraNeckDownIdReset (RETAIL GAMECORE 0x40160DC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A1A8 -- same instructions at the retail address
// UPGRADED: mods -- SCRFuncKirinCameraNeckDownIdReset is hookable
inline void SCRFuncKirinCameraNeckDownIdReset(int32_t obj) {
    AOM_MOD_HOOK(SCRFuncKirinCameraNeckDownIdReset, obj);
    ::manager::LayoutClass* const charWork =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4015a1b0
    charWork->cameraCondMode = 0;                                                                  // 4015a1bc
}

// Exact port of SCRKirinFallRockEnd (RETAIL GAMECORE 0x40160DE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A1C8 -- same instructions at the retail address
// UPGRADED: mods -- SCRKirinFallRockEnd is hookable
inline void SCRKirinFallRockEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRKirinFallRockEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::decrementKirinRockCount));
}

namespace gamecore {
void unloadObj(int objHandle);
}

// Exact port of unloadBossRockGroupObjs (RETAIL GAMECORE 0x40160D08)
// Name invented: not in the binary
// 0x401CB1F8, the tortoise delete callback (registry id tortoiseUnloadBossRockGroupObjs, name invented), is
// the same instructions.
inline void unloadBossRockGroupObjs() {
    std::int32_t last = 0;  // s1
    for (std::int32_t it = ::kernel::isysGroupForFirst(static_cast<std::uint32_t>(
             reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossRockGroup)) /* gcGlobalVar+0x304 */);
         it != 0; it = ::kernel::isysGroupForNext(it)) {
        last = it;
        ::gamecore::unloadObj(last);  // 40160d40
    }
    if (last != 0) {
        ::kernel::isysGroupForExit(last);  // 40160d78
    }
}

// Exact port of nico_kirinBossStart (RETAIL GAMECORE 0x4015F788)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158C50 -- a delete callback unloads the gcGlobalVar+0x304 group
// UPGRADED: mods -- nico_kirinBossStart is hookable
inline void nico_kirinBossStart() {
    AOM_MOD_HOOK(nico_kirinBossStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = ::gamecore::SCRGetSizeOfBossWork(scriptContext);
    // 0x40003BF0 iosCreatePartition(a0=parent partition, a1=size).
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::KirinWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = ::gamecore::_SCRMallocAlign(bossMemory, sizeof(::gamecore::KirinWork), 0x10);
    workPtr2->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(characterWork));

    void* bossWork = ::gamecore::SCRCharaInitBossWork(bossMemory, scriptContext);
    static_cast<::gamecore::KirinWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bossWork));

    ::gamecore::SetScriptCharacterObjReleaseCallBackFunc(
        scriptContext,
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        bossWork);

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    // GetScriptClass canonical returns int (PS2 int-as-pointer); cast to void* via uintptr_t.
    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    gamecore::initScriptDataSystem(scriptContext, scriptData);

    ::gamecore::KirinWork* const charWork = static_cast<::gamecore::KirinWork*>(characterWork);
    charWork->fallRockTimerSetFlag = 0;
    charWork->groundDestFlag = 0;
    charWork->fallRockTimer = 0;
    charWork->rockCount = 0;

    ::manager::LayoutClass* entityData = ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptContext));
    entityData->cameraCondMode = 0;
    ::manager::SetScriptObjDeleteCallBackFunc(
        static_cast<uint8_t*>(scriptContext),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::unloadBossRockGroupObjs),
        0u);  // 4015f870
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskKirinBossScriptLoop))),
                                characterWork);  // 4015f898
}

// Exact port of SCRFuncKirinCaveFallRockLWSLoad (RETAIL GAMECORE 0x4015FE90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40159330 -- rewritten from the disassembly; the loadObj block holds
// UPGRADED: mods -- SCRFuncKirinCaveFallRockLWSLoad is hookable
// PS2 addresses of frame cells, so the frame lives in the low-4GB arena
// Arguments: a0 obj, t2 the record reference of the rock definition.
inline void SCRFuncKirinCaveFallRockLWSLoad(void* obj, uint32_t rockRef) {
    AOM_MOD_HOOK(SCRFuncKirinCaveFallRockLWSLoad, obj, rockRef);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    auto resolve = [](uint32_t ref) -> uint32_t {
        const uint32_t word = *ps2ptr<uint32_t>(ref);
        const uint32_t off = word & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t base = off != 0 ? *ps2ptr<uint32_t>(ref - off) : 0u;
        if (base == 0 || base == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
            return 0u;
        }
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x1B0, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    const uint32_t spAddr = static_cast<uint32_t>(s_frame);
    auto f = [sp](int off) -> float& { return *reinterpret_cast<float*>(sp + off); };
    auto w = [sp](int off) -> uint32_t& { return *reinterpret_cast<uint32_t*>(sp + off); };

    ::gamecore::KirinWork* const aiWork =
        static_cast<::gamecore::KirinWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));                // s8
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));  // sp+336
    int32_t* const count = &aiWork->rockCount;
    const uint32_t rec = resolve(rockRef);  // s1
    if (!(*count < 7) || rec == 0) {
        return;  // 4015ff3c / 4015ff44
    }
    const uint32_t rockDef = resolve(rec + offsetof(::gamecore::StageLayout, gameObjectRef));  // sp+340
    if (rockDef == 0) {
        return;
    }
    std::memcpy(sp + 80, ps2ptr<uint8_t>(cell::gamecore::kirinCaveRockCandidatesXZ), 64);  // 8 {x, z} candidates
    std::memcpy(sp + 144, ps2ptr<uint8_t>(cell::gamecore::kirinCaveRockHeights),
                8);  // 2 heights, one per group of four
    std::memcpy(sp + 160, ps2ptr<uint8_t>(cell::gamecore::kirinCaveRockSpawnX), 32);   // 8 spawn x
    std::memcpy(sp + 192, ps2ptr<uint8_t>(cell::gamecore::kirinCaveRockSpawnYZ), 16);  // 2 {y, z} spawn pairs
    const uint32_t posWord = layout->posPtr.addr;

    // 401600d0..130: obj relative to the stage centre, x and z mirrored.
    std::memcpy(sp, ps2ptr<uint8_t>(posWord), 16);
    ::gamecore::GetStageCenter(reinterpret_cast<uint32_t*>(sp + 16), posWord);
    for (int i = 0; i < 3; ++i) {
        f(i * 4) = f(i * 4) - f(16 + i * 4);
        if (i != 1) {
            f(i * 4) = -f(i * 4);
        }
    }
    f(28) = 1.0f;
    for (int i = 0; i < 8; ++i) {  // 40160160: XZ distance to each candidate
        f(16) = f(80 + i * 8);
        f(20) = f(144 + (i / 4) * 4);
        f(24) = f(80 + i * 8 + 4);
        const vec4f d = vsub(load(sp), load(sp + 16));
        f(32 + i * 4) = vsqrt(ps2_fadd(ps2_fmul(d.x, d.x), ps2_fmul(d.z, d.z)));
    }
    ::selectSmallestIndices(reinterpret_cast<int32_t*>(sp + 64), 3, 8, reinterpret_cast<const float*>(sp + 32));

    const ::gamecore::StageLayout* const r = ps2ptr<::gamecore::StageLayout>(rec);
    f(320) = r->scaleX;
    f(324) = r->scaleY;
    f(328) = r->scaleZ;
    f(332) = 1.0f;
    std::memcpy(sp + 304, sp + 320, 16);
    f(272) = -r->posX;
    f(276) = r->posY;
    f(280) = -r->posZ;
    f(284) = 1.0f;
    ::kernel::GetQuaternionByDegEulerYXZ(reinterpret_cast<float*>(sp + 288), r->rotXDeg, -r->rotYDeg,
                                         r->rotZDeg);  // 40160250

    // 40160258..330: the loadObj block at sp+208.
    w(212) = spAddr + 272;
    w(216) = spAddr + 288;
    w(220) = spAddr + 304;
    w(224) = r->useCameraTarget;
    w(228) = resolve(rec + offsetof(::gamecore::StageLayout, focusSkeletonRef));
    f(232) = r->cameraEyeDistance;
    w(236) = r->unused_44;
    w(240) = 0;
    w(244) = 0;
    w(248) = 0;
    w(252) = 1;
    w(256) = r->initialMotionStartTime;
    w(260) = 0;
    w(264) = 0;
    w(208) = cell::kernel::ZeroPoint;  // ZeroPoint (reloc name; decoded 0x40035190 carries the +0x30 skew)
    f(12) = 1.0f;

    for (int k = 0; k < 3; ++k) {  // 40160340
        const int32_t idx = *reinterpret_cast<const int32_t*>(sp + 64 + k * 4);
        f(0) = f(80 + idx * 8);
        f(4) = f(144 + (idx / 4) * 4);
        f(8) = f(80 + idx * 8 + 4);
        ::gamecore::GetStageCenter(reinterpret_cast<uint32_t*>(sp + 16), layout->posPtr.addr);
        for (int i = 0; i < 3; ++i) {  // 401603a8: back to world space
            const float c = i != 1 ? -f(16 + i * 4) : f(16 + i * 4);
            f(i * 4) = f(i * 4) + c;
            if (i != 1) {
                f(i * 4) = -f(i * 4);
            }
        }
        std::memcpy(sp + 16, ps2ptr<uint8_t>(layout->posPtr.addr), 16);
        const vec4f d = vsub(load(sp), load(sp + 16));
        if (vsqrt(ps2_fadd(ps2_fmul(d.x, d.x), ps2_fmul(d.z, d.z))) < 30.0f) {  // 4016042c
            f(16) = f(160 + idx * 4);
            f(20) = f(192 + (idx / 4) * 8);
            f(24) = f(192 + (idx / 4) * 8 + 4);
            f(28) = 1.0f;
            w(212) = spAddr;
            w(216) = spAddr + 16;
            const int32_t h =
                ::gamecore::loadObj_linkimpl(rockDef, reinterpret_cast<uint32_t*>(sp + 208), ::kernel::rootPtn,
                                             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                                 &gcGlobal()->rootScriptGroup)) /* gcGlobalVar+0x280 */,
                                             1, 4);  // 401604a4
            if (h != 0) {
                ::kernel::isysAddGroupWithLinkParam(h,
                                                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                                        &gcGlobal()->bossRockGroup)) /* gcGlobalVar+0x304 */,
                                                    0, 0);
                *count = *count + 1;
            }
        }
        if (!(*count < 6)) {
            break;  // 401604e0 movz
        }
    }
}

// Exact port of SCRFuncKirinSlopeFallRockLWSLoad (RETAIL GAMECORE 0x40160520)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401599B0 -- a loaded rock joins the gcGlobalVar+0x304 group and only a loaded rock counts
// UPGRADED: mods -- SCRFuncKirinSlopeFallRockLWSLoad is hookable
inline void SCRFuncKirinSlopeFallRockLWSLoad(uint8_t* selfObj, uint32_t* rockLayoutRef) {
    AOM_MOD_HOOK(SCRFuncKirinSlopeFallRockLWSLoad, selfObj, rockLayoutRef);
    using namespace vu0;

    ::gamecore::KirinWork* const aiWork =
        static_cast<::gamecore::KirinWork*>(::gamecore::GetSCRCharaAIWorkPtr(selfObj));
    ::manager::LayoutClass* const layout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(selfObj)));
    using ::kernel::ps2mem::ps2ptr;

    uint32_t r1 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rockLayoutRef));  // 401599f4
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            r1 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    if (aiWork->groundDestFlag == 0)
        return;
    if (aiWork->rockCount >= 7) {
        aiWork->groundDestFlag = 0;
        return;
    }
    if (r1 == 0)
        return;
    uint32_t r2 = 0;
    {
        const uint32_t ref = r1 + offsetof(::gamecore::StageLayout, gameObjectRef);  // 40159a80
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            r2 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (r2 == 0)
        return;
    const ::gamecore::StageLayout* const layoutRec = ps2ptr<::gamecore::StageLayout>(r1);

    // The 608-byte frame at its own sp offsets, in the low-4GB arena: the parameter block's words
    // [1..3] carry sp+0/+16/+464/+480/+496 as 4-byte PS2 addresses.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x210, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);

    std::memcpy(sp + 112,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::kirinSlopeRockPointsA)),
                132);
    std::memcpy(sp + 256,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::kirinSlopeRockValuesA)),
                44);
    std::memcpy(sp + 304,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::kirinSlopeRockPointsB)),
                60);
    std::memcpy(sp + 368,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::kirinSlopeRockValuesB)),
                20);

    std::memcpy(sp + 0, ps2ptr<const void>(layout->posPtr.addr), 16);
    ::gamecore::GetStageCenter(reinterpret_cast<uint32_t*>(sp + 16), layout->posPtr.addr);
    for (int i = 0; i < 3; ++i) {
        const float d = *reinterpret_cast<float*>(sp + (4 * i)) - *reinterpret_cast<float*>(sp + (16 + 4 * i));
        *reinterpret_cast<float*>(sp + (4 * i)) = d;
        if (i != 1)
            *reinterpret_cast<float*>(sp + (4 * i)) = -d;
    }
    *reinterpret_cast<float*>(sp + 28) = 1.0f;

    // Five XZ distances from the position to the sp+304 points.
    for (int j = 0; j < 5; ++j) {
        *reinterpret_cast<float*>(sp + 16) = *reinterpret_cast<float*>(sp + (304 + 12 * j));
        *reinterpret_cast<float*>(sp + 20) = *reinterpret_cast<float*>(sp + (304 + 12 * j + 4));
        *reinterpret_cast<float*>(sp + 24) = *reinterpret_cast<float*>(sp + (304 + 12 * j + 8));
        const vec4f vf5 = load(sp + 0);
        const vec4f vf6 = load(sp + 16);
        vec4f vf7 = vsub(vf5, vf6);
        vf7.x = vf7.x * vf7.x;
        vf7.z = vf7.z * vf7.z;
        vf7.x = vf7.x + vf7.z;
        *reinterpret_cast<float*>(sp + (32 + 4 * j)) = vsqrt(vf7.x);
    }

    ::selectSmallestIndices(reinterpret_cast<int32_t*>(sp + 64), 3, 5, reinterpret_cast<const float*>(sp + 32));
    for (int k = 0; k < 3; ++k) {
        *reinterpret_cast<int32_t*>(sp + (76 + 8 * k)) = *reinterpret_cast<int32_t*>(sp + (64 + 4 * k)) << 1;
        *reinterpret_cast<int32_t*>(sp + (80 + 8 * k)) = (*reinterpret_cast<int32_t*>(sp + (64 + 4 * k)) << 1) + 1;
    }

    *reinterpret_cast<float*>(sp + 512) = layoutRec->scaleX;
    *reinterpret_cast<float*>(sp + 516) = layoutRec->scaleY;
    *reinterpret_cast<float*>(sp + 524) = 1.0f;
    *reinterpret_cast<float*>(sp + 520) = layoutRec->scaleZ;
    std::memcpy(sp + 496, sp + 512, 16);
    *reinterpret_cast<float*>(sp + 464) = -layoutRec->posX;
    *reinterpret_cast<float*>(sp + 468) = layoutRec->posY;
    *reinterpret_cast<float*>(sp + 476) = 1.0f;
    *reinterpret_cast<float*>(sp + 472) = -layoutRec->posZ;
    ::kernel::GetQuaternionByDegEulerYXZ(reinterpret_cast<float*>(sp + 480), layoutRec->rotXDeg, -layoutRec->rotYDeg,
                                         layoutRec->rotZDeg);

    *reinterpret_cast<uint32_t*>(sp + 404) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp + 464));
    *reinterpret_cast<uint32_t*>(sp + 408) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp + 480));
    *reinterpret_cast<uint32_t*>(sp + 412) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp + 496));
    *reinterpret_cast<uint32_t*>(sp + 400) = 0;
    *reinterpret_cast<uint32_t*>(sp + 432) = 0;
    *reinterpret_cast<uint32_t*>(sp + 416) = layoutRec->useCameraTarget;
    {
        const uint32_t ref = r1 + offsetof(::gamecore::StageLayout, focusSkeletonRef);  // 40159e48
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        *reinterpret_cast<uint32_t*>(sp + 420) =
            (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                : 0u;
    }
    *reinterpret_cast<float*>(sp + 424) = layoutRec->cameraEyeDistance;
    *reinterpret_cast<uint32_t*>(sp + 428) = layoutRec->unused_44;
    *reinterpret_cast<uint32_t*>(sp + 444) = 1;
    *reinterpret_cast<uint32_t*>(sp + 436) = 0;
    *reinterpret_cast<uint32_t*>(sp + 440) = 0;
    *reinterpret_cast<uint32_t*>(sp + 400) =
        cell::kernel::ZeroPoint;  // 0x40159EE0/EC LO16 'ZeroPoint', preview KERNEL cell
    *reinterpret_cast<uint32_t*>(sp + 448) = layoutRec->initialMotionStartTime;
    *reinterpret_cast<float*>(sp + 12) = 1.0f;
    *reinterpret_cast<uint32_t*>(sp + 452) = 0;
    *reinterpret_cast<uint32_t*>(sp + 456) = 0;

    int32_t pass = 0;
    do {
        const int32_t idx = *reinterpret_cast<int32_t*>(sp + (64 + 4 * pass));
        const int pointTable = (pass < 3) ? 304 : 112;
        const int yawTable = (pass < 3) ? 368 : 256;
        *reinterpret_cast<float*>(sp + 0) = *reinterpret_cast<float*>(sp + (pointTable + 12 * idx));
        *reinterpret_cast<float*>(sp + 4) = *reinterpret_cast<float*>(sp + (pointTable + 12 * idx + 4));
        *reinterpret_cast<float*>(sp + 8) = *reinterpret_cast<float*>(sp + (pointTable + 12 * idx + 8));
        ::gamecore::GetStageCenter(reinterpret_cast<uint32_t*>(sp + 16), layout->posPtr.addr);
        for (int i = 0; i < 3; ++i) {
            float c = *reinterpret_cast<float*>(sp + (16 + 4 * i));
            if (i != 1)
                c = -c;
            const float s = *reinterpret_cast<float*>(sp + (4 * i)) + c;
            *reinterpret_cast<float*>(sp + (4 * i)) = s;
            if (i != 1)
                *reinterpret_cast<float*>(sp + (4 * i)) = -s;
        }
        *reinterpret_cast<float*>(sp + 20) = *reinterpret_cast<float*>(sp + (yawTable + 4 * idx));
        *reinterpret_cast<float*>(sp + 28) = 1.0f;
        ++pass;
        *reinterpret_cast<uint32_t*>(sp + 16) = 0;
        *reinterpret_cast<uint32_t*>(sp + 24) = 0;
        *reinterpret_cast<uint32_t*>(sp + 404) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp + 0));
        *reinterpret_cast<uint32_t*>(sp + 408) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp + 16));
        int32_t* const count = &aiWork->rockCount;
        const int32_t h = ::gamecore::loadObj_linkimpl(r2, reinterpret_cast<uint32_t*>(sp + 400), ::kernel::rootPtn,
                                                       static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                                           &gcGlobal()->rootScriptGroup)) /* gcGlobalVar+0x280 */,
                                                       1u, 4u);  // 40160c28
        if (h != 0) {
            ::kernel::isysAddGroupWithLinkParam(h,
                                                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                                    &gcGlobal()->bossRockGroup)) /* gcGlobalVar+0x304 */,
                                                0, 0);
            *count = *count + 1;
        }
        if (!(*count < 6)) {
            aiWork->groundDestFlag = 0;
            pass = 9;
        }
    } while (pass < 9);
}

// Exact port of SCRFuncKirinFallRockMain (RETAIL GAMECORE 0x40160ED8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A2C0 -- character work offsets
// UPGRADED: mods -- SCRFuncKirinFallRockMain is hookable
inline void SCRFuncKirinFallRockMain(void* obj) {
    AOM_MOD_HOOK(SCRFuncKirinFallRockMain, obj);
    ::gamecore::KirinWork* const aiWork =
        static_cast<::gamecore::KirinWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));  // 40160ee0: a0 forwarded

    if (0.0f < aiWork->fallRockTimer) {
        float timer = aiWork->fallRockTimer - (gcGlobal()->gameDelta);
        aiWork->fallRockTimer = timer;
        if (timer < 0.0f) {
            aiWork->fallRockTimer = 0;
        }
    }
}

// Exact port of SCRFuncKirinFallRockTimerSetFlagOn (RETAIL GAMECORE 0x40160F60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A348 -- character work offsets
// UPGRADED: mods -- SCRFuncKirinFallRockTimerSetFlagOn is hookable
inline void SCRFuncKirinFallRockTimerSetFlagOn(char* aiWork) {
    AOM_MOD_HOOK(SCRFuncKirinFallRockTimerSetFlagOn, aiWork);
    reinterpret_cast<::gamecore::KirinWork*>(aiWork)->fallRockTimerSetFlag = 1;
}

// Exact port of SCRFuncKirinFallRockTimerSetFlagOff (RETAIL GAMECORE 0x40160F88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A370 -- character work offsets
// UPGRADED: mods -- SCRFuncKirinFallRockTimerSetFlagOff is hookable
inline void SCRFuncKirinFallRockTimerSetFlagOff(char* aiWork) {
    AOM_MOD_HOOK(SCRFuncKirinFallRockTimerSetFlagOff, aiWork);
    reinterpret_cast<::gamecore::KirinWork*>(aiWork)->fallRockTimerSetFlag = 0;
}

// Exact port of SCRConditionKirinIntervalOfMovement (RETAIL GAMECORE 0x40160FA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A390 -- script control work offsets
// UPGRADED: mods -- SCRConditionKirinIntervalOfMovement is hookable
inline bool SCRConditionKirinIntervalOfMovement(void* selfObj, std::int32_t period, int activeSpan) {
    AOM_MOD_HOOK(SCRConditionKirinIntervalOfMovement, selfObj, period, activeSpan);
    ::gamecore::SCRDataCtrlWork* ctrl = ::gamecore::getSCRDataCtrlWork(selfObj);
    if (period == 0) {
        // trap(7) - divide by zero protection
        return false;
    }
    float timer = ctrl->modeTime;
    int timerInt = static_cast<int>(timer);
    return (timerInt % static_cast<int>(period)) < activeSpan;
}
