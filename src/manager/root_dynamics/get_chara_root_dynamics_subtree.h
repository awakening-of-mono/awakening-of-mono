#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>   // [AOM_DIAG_ANBNEED] keyframe-residency capture
#include <cstdlib>  // std::getenv
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/memory/ps2_memory.h"        // XLAT-aware LW/IPX (low-RAM shadow)
#include "../../kernel/isys/xff_import_backend.h"  // XFF data imports (_AnimObjDef/_BlendMotionDef)
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../motion/motion_ik_struct.h"

namespace manager {

inline bool aom_anbNeedSkip(std::int32_t entry, std::int32_t subPtr, std::int32_t descriptor) {
    const std::uint32_t d = static_cast<std::uint32_t>(descriptor);
    if (::kernel::ps2mem::isEeResident(d))
        return false;  // descriptor resident -> normal sample
    if (AOM_DBG_ON(DiagAnbneed)) {
        const std::uint32_t ue = static_cast<std::uint32_t>(entry);
        char nb[96];
        std::memset(nb, 0, sizeof(nb));
        if (::kernel::ps2mem::isEeResident(ue)) {  // entry itself may be null/bad
            std::uint32_t pp = static_cast<std::uint32_t>(
                *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(ue)));  // entry[0] = .anb path
            if (::kernel::ps2mem::isEeResident(pp))
                for (int k = 0; k < 95; ++k) {
                    char c = *::kernel::ps2mem::ps2ptr<const char>(
                        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(pp) + static_cast<std::uintptr_t>(k)));
                    if (!c)
                        break;
                    nb[k] = c;
                }
            else
                std::strcpy(nb, "(entry[0] not a path ptr)");
        } else {
            std::strcpy(nb, "(entry NULL/bad)");
        }
        std::fprintf(stderr, "[anb-need] entry=0x%08x path='%s' subPtr=0x%08x desc=0x%08x\n", ue, nb,
                     static_cast<std::uint32_t>(subPtr), d);
    }
    return true;  // UNGATED: skip the unbound sample (crash-safety), with or without the diag flag
}

// ---------------------------------------------------------------------------
// (A) Genuinely-unported leaves — fresh RE (raw MIPS, instruction-faithful).
// ---------------------------------------------------------------------------

}  // namespace manager
extern "C" void aomcc_rawcw_skipUnmapped(const char* cell, std::uint32_t ps2CodeWord);
extern "C" void aomcc_charRootDyn_execPrepFunc(std::uint32_t ps2CodeWord, std::int32_t obj, std::uint8_t* cc,
                                               std::uint8_t* vec);  // link_bridges.h
namespace manager {

// Exact port of GetMotionOptionNodeParentId (PREVIEW MANAGER 0x40237510) — trivial 5-insn accessor.
// UPGRADED: mods -- GetMotionOptionNodeParentId is hookable
std::uint32_t GetMotionOptionNodeParentId(std::int32_t motData, std::int32_t idx) {  // 0x40237510
    AOM_MOD_HOOK(GetMotionOptionNodeParentId, motData, idx);
    const std::uint32_t base =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->ikNodes;
    return static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(base + (static_cast<std::uint32_t>(idx) << 6))
            ->parentId);
}

std::int32_t GetOptionNodePhysicalNodeId(std::int32_t skelPtr, std::int32_t motionResPtr,
                                         std::int32_t nodeParam);  // 0x402473a0
void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);        // 0x4026fde0
void GetMotionMatrix(std::int32_t qdata, std::int32_t pdata, std::int32_t motion, std::int32_t param, std::uint8_t* pos,
                     std::uint8_t* rot);  // 0x402333e8

void regularizeMatAry(float* vecArray, std::int32_t count);  // (0x40242ab8)
// ---------------------------------------------------------------------------

}  // namespace manager
namespace manager {

extern std::int32_t DldSysUndefSymbol;

// ExecAnimeTableInfo's context cells, read by the walker charaGeometryStepBridge and the EFF kick
// descriptor build: .data 0x403139D8/DC/E0/E4/E8 (anime_table_walker.h holds the decls) and the
// three .bss staging quads 0x40332150/60/70 (sect 13 + 0x16F50/60/70).
extern std::uint32_t animeTableExecObj, animeTableExecCharaClass;
extern std::int32_t animeTableExecGeometryPointer;
extern std::uint32_t animeTableExecParam3, animeTableExecParam4;

// Exact port of ExecAnimeTableInfo (PREVIEW MANAGER 0x402E1778)
// UPGRADED: mods -- ExecAnimeTableInfo is hookable
void ExecAnimeTableInfo(float time, std::int32_t* tableWork, std::int32_t objHandle) {
    AOM_MOD_HOOK(ExecAnimeTableInfo, time, tableWork, objHandle);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::int32_t* tw = tableWork;
    if (tw[0] != 0) {
        ::manager::LayoutClass* const lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // jal 0x4026F1A0
        animeTableExecObj = static_cast<std::uint32_t>(objHandle);
        animeTableExecCharaClass = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));
        std::memcpy(animeTableExecPos(), ps2ptr<std::uint8_t>(lc->posPtr.addr), 16);
        std::memcpy(animeTableExecQuat(), ps2ptr<std::uint8_t>(lc->quatPtr.addr), 16);
        animeTableExecParam3 = static_cast<std::uint32_t>(objHandle);
        std::memcpy(animeTableExecScale(), lc->scale, 16);
        animeTableExecParam4 = 0;
        animeTableExecGeometryPointer = 0;
        std::uint32_t eventEntry = static_cast<std::uint32_t>(tw[1]);
        if (eventEntry != 0) {
            while (true) {
                const std::uint32_t ref = eventEntry + 4u;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
                std::uint32_t node = 0;
                if (base != 0 && base != undef)
                    node = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                if (node == 0) {
                    tw[1] = 0;
                    break;
                }
                if (time < *ps2ptr<float>(eventEntry)) {
                    tw[1] = static_cast<std::int32_t>(eventEntry);
                    break;
                }
                eventEntry += 8;
                ::charaGeometryStepBridge(static_cast<std::int64_t>(ref), 0);  // jal 0x402E1000
            }
        }
    }
    if (tw[2] == 0)
        return;
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // jal 0x4026F1A0
    animeTableExecObj = static_cast<std::uint32_t>(objHandle);
    animeTableExecCharaClass = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));
    std::memcpy(animeTableExecPos(), ps2ptr<std::uint8_t>(lc->posPtr.addr), 16);
    std::memcpy(animeTableExecQuat(), ps2ptr<std::uint8_t>(lc->quatPtr.addr), 16);
    animeTableExecParam3 = static_cast<std::uint32_t>(objHandle);
    std::memcpy(animeTableExecScale(), lc->scale, 16);
    animeTableExecParam4 = 0;
    animeTableExecGeometryPointer = 0;
    std::uint32_t eventEntry = static_cast<std::uint32_t>(tw[3]);
    if (eventEntry == 0)
        return;
    while (true) {
        const std::uint32_t ref = eventEntry + 4u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        std::uint32_t node = 0;
        if (base != 0 && base != undef)
            node = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (node == 0) {
            tw[3] = 0;
            return;
        }
        if (time < *ps2ptr<float>(eventEntry)) {
            tw[3] = static_cast<std::int32_t>(eventEntry);
            return;
        }
        eventEntry += 8;
        ::charaGeometryStepBridge(static_cast<std::int64_t>(ref), 0);  // jal 0x402E1000
    }
}

}  // namespace manager

namespace manager {}  // namespace manager

namespace manager {

extern std::uint32_t MotRootDyn_FREEFALL;                   // sym_idx=1962
extern std::uint32_t MotRootDyn_FREEFALL_FORCESTOP;         // sym_idx=2520
extern std::uint32_t MotRootDyn_DIRECTPLAY;                 // sym_idx=2590
extern std::uint32_t MotRootDyn_XZ;                         // sym_idx=287
extern std::uint32_t MotRootDyn_XZFIT;                      // sym_idx=2165
extern std::uint32_t MotRootDyn_FALL_WITH_MOTION;           // sym_idx=1703
extern std::uint32_t MotRootDyn_EDGEPOINT;                  // sym_idx=480
extern std::uint32_t MotRootDyn_PARENTPOINTXZFIT;           // sym_idx=1139
extern std::uint32_t MotRootDyn_EDGEXZ;                     // sym_idx=2474
extern std::uint32_t MotRootDyn_CHAINHANG;                  // sym_idx=1534
extern std::uint32_t MotRootDyn_CHARNODE_PARENT;            // sym_idx=1971
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB;  // sym_idx=1919 (link_globals.cpp)
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL;         // sym_idx=2420 (link_globals.cpp)
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE;    // sym_idx=1870 (link_globals.cpp)
extern std::uint32_t MotRootDyn_PENDULUM;                   // sym_idx=2389
extern std::uint32_t MotRootDyn_SWIM;                       // sym_idx=1483

// DldSysUndefSymbol / DldSysUndefSymbol (sym_idx=2356, MANAGER .data 0x40032f94) — the
// dynamic-link "undefined symbol" sentinel the option-node back-ref decode compares
// the resolved parent against (modeled as iRam00000000 elsewhere; 0 in preview).
extern std::int32_t DldSysUndefSymbol;

}  // namespace manager

namespace manager {
void* getAnimObjResource(std::uint32_t* chainPtr);
}  // 0x40238418
namespace manager {
void ForceUnparentLayoutObj(std::int32_t obj);
}  // 0x4026F6D0
namespace manager {
inline void charRootDynSlideExitCheck(std::int32_t cc, float deltaTime, float invDeltaTime);
}  // 0x40254208
namespace manager {
namespace collision_handlers {
void norootdynamics(std::int32_t charObj, std::int32_t rootOffset, std::int32_t rootDynMove, std::int32_t useCollFinder,
                    std::int32_t windFlag, std::int32_t withMotion, float interpRatio, float deltaTime,
                    float invDeltaTime);  // 0x402599f8
}
}

// callee forwarders resolved BY ADDRESS (jal targets verified in the disasm).
extern "C" {
// per-type root-dynamics handlers (uniform trampoline ABI; deep subtree -> leg-15)
void updateCharacterPhysics(std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, float,
                            float, float,
                            float);  // landing-status sub 0x40258158 (uniform trampoline ABI; result discarded)
void charnodeparent(std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, float, float,
                    float, float);  // charnodeparent 0x40259518
void pendulum(std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, float, float, float,
              float);  // pendulum 0x40264dd8
}  // extern "C"

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);  // 0x4000f9d8
inline std::int32_t isysAddGroupWithLinkParam(std::int32_t objPtr, std::int32_t groupId, int p3,
                                              std::int32_t p4);  // 0x40018ad0
void StabilizeToYRotQuaternion(float* quat);                     // 0x40010168
}  // namespace kernel

namespace manager {

std::uint8_t* IsParentCharOrLwsOrient(std::uint8_t* obj);  // 0x4024d1b0
std::int32_t FlushCollisionWork(std::int32_t obj);         // 0x4026f478
void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const std::int32_t* collResult,
                                                      const float* targetPoint);  // 0x40296678

// MotRootDyn_* handlers (bodies: xz.h, xzfit.h, edgepoint.h, parentpointxzfit.h, edgexz.h,
// swim.h).
void xz(std::int32_t obj, std::int32_t rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
        std::int32_t rootDynMove, std::int32_t useCollFinder, std::int32_t windFlag);  // 0x40267040
void xzfit(std::int32_t obj, std::int32_t rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
           std::int32_t rootDynMove, std::int32_t useCollFinder, std::int32_t windFlag);  // 0x402687c8
void edgexz(std::uint8_t* obj, std::uint8_t* rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
            float* rootDynMove);  // 0x40263880
void swim(std::int32_t obj, std::int32_t rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
          std::int32_t rootDynMove, std::int32_t useCollFinder,
          std::int32_t windFlag);  // 0x40266608
void parentpointxzfit(std::uint8_t* charObj, std::int32_t rootOffset, float interpRatio, float deltaTime,
                      float invDeltaTime);  // 0x402645a0
void edgepoint(std::int32_t obj, std::uint8_t* rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
               std::int32_t rootDynMove, std::int32_t useCollFinder, std::int32_t windFlag);  // 0x40262d08

std::int32_t interpolateQuaternionKeyframes(float time, void* out, short* header);
std::uint32_t getBlendBaseMotion(const std::uint32_t* chain);
void skelBoneHierarchyTransform(float f12, float f13, float f14, std::uint8_t* a0, std::uint8_t* a1, std::uint8_t* a2,
                                std::uint8_t* a3, std::uint8_t* unusedT0, std::uint8_t* t1, std::uint8_t** t2,
                                std::uint8_t* t3, std::uint8_t* unusedSp736, std::uint8_t* sp744, std::int32_t sp752);
void interpAnimKeyframe(float time, std::uint32_t* out1, std::uint32_t* out2, std::uint32_t* out3, int dataPtr,
                        short count);
std::uint32_t getBlendLastMotion(const std::uint32_t* chain);
extern "C" void decodeAnimPosQuatEvent(float* out, void* descriptor, int count, float curTime, float prevTime);
std::uint64_t sampleKeyframedQuaternion(std::uint8_t* out, std::uint8_t* descriptor, float frame);

void charrootdyn_getInterpPoint(float* output, const float* a, const float* b, float t);  // 0x4025C100

inline std::int32_t UnlinkSecureParentInfo(std::int32_t info);  // collision/secure_parent_info_link.h
inline std::int32_t LinkSecureParentInfoByDBPos(std::int32_t info, const std::int32_t* dbPos, const float* targetPoint);
inline bool
CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);  // collision/collision_resource_attribute.h
inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const std::uint32_t* quat,
                                          const std::uint32_t* pos);

// Exact port of GetCharaRootDynamics (RETAIL MANAGER 0x4025F4A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025A0B8 -- clears the slide state off illegal or degenerate ground, CHAINHANG runs pendulum, the remembered position is gated on motion flag bit 25
// UPGRADED: mods -- GetCharaRootDynamics is hookable
void GetCharaRootDynamics(std::uint32_t f12bits, std::uint32_t f13bits, std::uint32_t f14bits, std::uint32_t f15bits,
                          std::int64_t charObjArg, std::int32_t tagParam, std::int32_t useCollFinder,
                          std::int32_t windFlag, void* srcVecPtr_in, std::uint8_t* rootDynMove) {
    AOM_MOD_HOOK(GetCharaRootDynamics, f12bits, f13bits, f14bits, f15bits, charObjArg, tagParam, useCollFinder,
                 windFlag, srcVecPtr_in, rootDynMove);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const std::int32_t obj = static_cast<std::int32_t>(charObjArg);
    const std::int32_t t1i = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rootDynMove));
    const float f23 = reinterpret_cast<float&>(f12bits);
    const float f22 = reinterpret_cast<float&>(f13bits);
    const float f21 = reinterpret_cast<float&>(f14bits);
    const float f20 = reinterpret_cast<float&>(f15bits);

    // The frame's vectors live in the arena: the handlers and their callees take sp as a 32-bit address.
    static std::uintptr_t s_scratch = ::kernel::ps2mem::createPartition(0x80, 0x10);
    std::uint8_t* const frame = reinterpret_cast<std::uint8_t*>(s_scratch + 0x00);
    std::uint8_t* const velStep = reinterpret_cast<std::uint8_t*>(s_scratch + 0x10);
    std::uint8_t* const securePos = reinterpret_cast<std::uint8_t*>(s_scratch + 0x10);
    std::uint8_t* const sp32 = reinterpret_cast<std::uint8_t*>(s_scratch + 0x20);
    std::uint8_t* const sp80 = reinterpret_cast<std::uint8_t*>(s_scratch + 0x30);
    std::uint8_t* const sp96 = reinterpret_cast<std::uint8_t*>(s_scratch + 0x60);
    std::uint8_t* const sp112 = reinterpret_cast<std::uint8_t*>(s_scratch + 0x70);
    const std::int32_t framePtr = static_cast<std::int32_t>(reinterpret_cast<std::intptr_t>(frame));

    auto P8 = [](std::int32_t a) { return ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(a)); };
    auto W = [](std::int32_t a) -> std::int32_t& { return *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(a)); };
    auto F = [](std::int32_t a) -> float& { return *ps2ptr<float>(static_cast<std::uint32_t>(a)); };
    auto B = [](std::int32_t a) -> std::int8_t& { return *ps2ptr<std::int8_t>(static_cast<std::uint32_t>(a)); };
    auto is = [&](std::uint32_t kind) { return tagParam == static_cast<std::int32_t>(kind); };

    const std::int32_t cc =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(P8(obj))));
    ::manager::CharacterClass* const ccObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
    const std::int32_t rootQuatPtr = static_cast<std::int32_t>(ccObj->layout.quatPtr.addr);  // sp+140
    std::memcpy(frame, srcVecPtr_in, 16);
    bool unparent = false;                                                                 // sp+136
    const std::int32_t rootPosPtr = static_cast<std::int32_t>(ccObj->layout.posPtr.addr);  // sp+144

    // The slide record, its kick bytes and the climb-velocity block (0x400af5d4 / 0x400af6b8).
    auto clearSlide = [&]() {
        ccObj->slipApplied = 0;
        ccObj->slipRequest = 0;
        std::memset(reinterpret_cast<std::uint8_t*>(&ccObj->slideVector), 0, 16);
        ccObj->windForceMoveRequest = 0;
        std::memset(reinterpret_cast<std::uint8_t*>(&ccObj->windVelocity), 0, 16);
    };
    // The DIRECTPLAY reset of the velocity and the wind record (0x400af5d4..0x400af63c).
    auto clearMotion = [&]() {
        reinterpret_cast<std::int32_t&>(ccObj->relativeSpeed) = 0;
        clearSlide();
        std::memset(P8(cc + 0x30), 0, 16);
        std::memcpy(ccObj->layout.geoDynamics->groundVelocity, P8(cc + 0x30), 16);
        std::memcpy(ccObj->layout.geoDynamics->lastGroundVelocity, P8(cc + 0x30), 16);
        ccObj->layout.geoDynamics->lastHasGeometryPointer =
            static_cast<std::int8_t>(*reinterpret_cast<std::uint8_t*>(&ccObj->layout.hasGeometryPointer));
        std::memcpy(ccObj->layout.geoDynamics->groundVelocityDelta, ::ZeroVector, 16);
        ccObj->layout.geoDynamics->groundVelocityDeltaLen = 0.0f;
    };

    std::int32_t motKind = ccObj->motRootDyn;
    if (motKind == static_cast<std::int32_t>(MotRootDyn_FREEFALL) ||
        motKind == static_cast<std::int32_t>(MotRootDyn_FREEFALL_FORCESTOP)) {
        if (ccObj->rootRotDynamicsEnable != 0 && tagParam != motKind) {
            store(P8(rootQuatPtr),
                  quat_mul(load(P8(rootQuatPtr)), load(reinterpret_cast<std::uint8_t*>(&ccObj->rootRotDynamicsQuat))));
            const vec4f nq = load(P8(rootQuatPtr));
            store(P8(rootQuatPtr), vmulq(nq, vrsqrt(1.0f, dot4(nq, nq))));
            motKind = ccObj->motRootDyn;
        }
    }

    if (motKind == static_cast<std::int32_t>(MotRootDyn_DIRECTPLAY)) {
        clearMotion();
    } else {
        charRootDynSlideExitCheck(cc, f21, f20);
    }

    if (ccObj->layout.hasGeometryPointer != 0 &&
        CheckLegalCollisionGP(reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer))) {
        const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(P8(
            GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer))));
        const float kMin = 0.00999999977648258209228515625f;  // 0x3C23D70A
        const float sx = lc->scale[0];
        const float sy = lc->scale[1];
        const float sz = lc->scale[3];
        if (sx < kMin || sy < kMin || sz < kMin) {
            clearMotion();
            unparent = true;
        }
    }

    {
        std::int32_t prevKind = ccObj->motRootDyn;  // s1
        const std::int32_t packed = W(tagParam);
        const std::int32_t br = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::int32_t parent = (br == 0) ? 0 : W(tagParam - br);
        std::int32_t prepEntry = 0;
        if (parent != 0 && parent != DldSysUndefSymbol)
            prepEntry = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(parent))->dataAdrs +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(parent))
                        ->type->recordSize);
        if (prepEntry != 0) {
            const std::int32_t chara =
                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(P8(obj))));
            ::manager::CharacterClass* const charaObj =
                ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(chara));
            if (charaObj->rootDynKindReset != 0) {
                charaObj->rootDynKindReset = 0;
                prevKind = 0;
            }
            for (;;) {
                const std::int32_t pk = W(prepEntry);
                const std::int32_t br2 = pk & ::kernel::ps2mem::kBackRefOffsetMask;
                const std::int32_t par2 = (br2 == 0) ? 0 : W(prepEntry - br2);
                std::int32_t res2 = 0;
                if (par2 != 0 && par2 != DldSysUndefSymbol)
                    res2 = static_cast<std::int32_t>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(par2))->dataAdrs +
                        ((pk >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(par2))
                                ->type->recordSize);
                if (res2 != 0 && res2 != prevKind) {
                    prepEntry += 0x10;
                    continue;
                }
                const std::int32_t cb = W(prepEntry + 4);
                if (cb != 0)
                    aomcc_charRootDyn_execPrepFunc(static_cast<std::uint32_t>(cb), obj, P8(chara), frame);
                break;
            }
        }
    }

    F(rootPosPtr + 0xc) = 1.0f;
    ::manager::resetCharacterClassDynamicsElement(P8(cc));
    FlushCollisionWork(obj);

    if (!is(MotRootDyn_XZ) && !is(MotRootDyn_FREEFALL) && !is(MotRootDyn_FREEFALL_FORCESTOP) &&
        !is(MotRootDyn_FALL_WITH_MOTION) && !is(MotRootDyn_SWIM) && !is(MotRootDyn_XZFIT)) {
        clearSlide();
    }

    auto callHandler = [&](void (*h)(std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t,
                                     float, float, float, float),
                           std::int32_t t1flag) {
        h(obj, framePtr, t1i, useCollFinder, windFlag, t1flag, f22, f21, f20, f23);
    };
    auto clampLift = [&]() {
        const float kEps = 0.00999999977648258209228515625f;  // 0x3C23D70A
        float lift = *reinterpret_cast<float*>(frame + 4);
        if (!(kEps < lift))
            lift = kEps;
        *reinterpret_cast<float*>(frame + 4) = lift;
    };

    if (is(MotRootDyn_XZ)) {
        clampLift();
        xz(obj, framePtr, f22, f21, f20, t1i, useCollFinder, windFlag);
    } else if (is(MotRootDyn_XZFIT)) {
        clampLift();
        xzfit(obj, framePtr, f22, f21, f20, t1i, useCollFinder, windFlag);
    } else if (is(MotRootDyn_FREEFALL) || is(MotRootDyn_FREEFALL_FORCESTOP) || is(MotRootDyn_FALL_WITH_MOTION)) {
        callHandler(::updateCharacterPhysics, is(MotRootDyn_FALL_WITH_MOTION) ? 1 : 0);
        ccObj->inFreeFall = 1;
    } else if (is(MotRootDyn_EDGEPOINT)) {
        edgepoint(obj, frame, f22, f21, f20, t1i, useCollFinder, windFlag);
    } else if (is(MotRootDyn_PARENTPOINTXZFIT)) {
        parentpointxzfit(P8(obj), framePtr, f22, f21, f20);
    } else if (is(MotRootDyn_EDGEXZ)) {
        edgexz(P8(obj), frame, f22, f21, f20, reinterpret_cast<float*>(rootDynMove));
    } else if (is(MotRootDyn_CHAINHANG)) {
        callHandler(::pendulum, 0);  // 0x400afba4 branches to the PENDULUM call
    } else if (is(MotRootDyn_CHARNODE_PARENT)) {
        callHandler(charnodeparent, 0);
    } else if (is(MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB) || is(MotRootDyn_NOROOTDYNAMICS_VEL)) {
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(P8(obj));
        if (is(MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB))
            ::kernel::StabilizeToYRotQuaternion(ps2ptr<float>(lc->quatPtr.addr));
        store(velStep, vmulbc_x(load(lc->velocity), qmtc2(f21)));
        store(P8(static_cast<std::int32_t>(lc->posPtr.addr)),
              vadd_xyz(load(P8(static_cast<std::int32_t>(lc->prevPosPtr.addr))), load(velStep)));
        ::manager::collision_handlers::norootdynamics(obj, framePtr, t1i, useCollFinder, windFlag, 0, f22, f21, f20);
    } else if (is(MotRootDyn_NOROOTDYNAMICS_POS_FREE)) {
        ::manager::collision_handlers::norootdynamics(obj, framePtr, t1i, useCollFinder, windFlag, 0, f22, f21, f20);
    } else if (is(MotRootDyn_DIRECTPLAY)) {
        const std::int32_t chara =
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(P8(obj))));
        ::manager::CharacterClass* const charaObj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(chara));
        const std::int32_t charaQuat = static_cast<std::int32_t>(charaObj->layout.quatPtr.addr);
        const std::int32_t charaPos = static_cast<std::int32_t>(charaObj->layout.posPtr.addr);
        const std::int32_t charaPrevPos = static_cast<std::int32_t>(charaObj->layout.prevPosPtr.addr);
        ::manager::ForceUnparentLayoutObj(obj);
        store(P8(charaQuat), VF00);
        store(P8(chara + 0x60), VF00);
        std::memset(P8(chara + 0x70), 0, 16);
        alignas(16) std::uint8_t scaledRoot[16];
        alignas(16) std::uint8_t targetPos[16];
        alignas(16) std::uint8_t posDelta[16];
        store(scaledRoot, vmul(load(frame), load(P8(chara + 0xa0))));
        if (charaObj->demoMotionMode == 1)
            store(targetPos,
                  vadd_xyz(load(reinterpret_cast<std::uint8_t*>(&charaObj->demoOrientPos)), load(scaledRoot)));
        else
            store(targetPos, vadd_xyz(load(P8(chara)), load(scaledRoot)));
        store(targetPos, vadd_xyz(load(targetPos), load(P8(chara + 0x70))));
        if (1.0f <= f22) {
            std::memcpy(P8(charaPos), targetPos, 16);
        } else {
            const vec4f sc = qmtc2(f22);
            const vec4f acc = vmulabc_x(load(targetPos), sc);
            store(P8(charaPos), vmaddbc_w(acc, load(P8(charaPos)), vsubbc_x(VF00, sc)));
        }
        F(charaPos + 0xc) = 1.0f;
        store(posDelta, vsub(load(P8(charaPos)), load(P8(charaPrevPos))));
        store(P8(chara + 0x30), vmulbc_x(load(posDelta), qmtc2(f20)));
        reinterpret_cast<std::int32_t&>(charaObj->layout.velocity[3]) = 0;
        std::memcpy(P8(charaPrevPos), P8(charaPos), 16);
        ::manager::charrootdyn_getRegularColFinderPosition(&charaObj->collisionFinderPos[0], P8(chara),
                                                           ps2ptr<const float>(static_cast<std::uint32_t>(charaQuat)),
                                                           ps2ptr<const float>(static_cast<std::uint32_t>(charaPos)));
        const std::int32_t wind = static_cast<std::int32_t>(charaObj->layout.geoDynamics.addr);
        if (wind != 0)
            ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<std::uint32_t>(wind))->warped = 1;
    } else if (is(MotRootDyn_PENDULUM)) {
        callHandler(::pendulum, 0);
    } else if (is(MotRootDyn_SWIM)) {
        swim(obj, framePtr, f22, f21, f20, t1i, useCollFinder, windFlag);
    }

    if (is(MotRootDyn_FREEFALL_FORCESTOP)) {
        const float vy = ccObj->layout.velocity[1];
        if (0.0f < vy) {
            const float scale = (vy < 0.0f) ? 20.0f : -20.0f;  // 0x41A0 / 0xC1A0
            ccObj->layout.velocity[1] = vy + f21 * scale;
        }
    }

    F(rootPosPtr + 0xc) = 1.0f;
    if (unparent) {
        ccObj->lostParent = 1;
        ::manager::ForceUnparentLayoutObj(obj);
    }
    if (ccObj->positionMemoryInfo.linked != 0 && ccObj->layout.hasGeometryPointer != 0) {
        const std::int32_t secureObj =
            GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(&ccObj->positionMemoryInfo));
        if (secureObj !=
            GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer)))
            (void)UnlinkSecureParentInfo(cc + offsetof(::manager::CharacterClass, positionMemoryInfo));
    }

    {
        const std::int32_t chara =
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(P8(obj))));
        ::manager::CharacterClass* const charaObj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(chara));
        charrootdyn_getInterpPoint(&charaObj->memoryPosition[0], static_cast<const float*>(srcVecPtr_in),
                                   &charaObj->memoryPosition[0], f22);
        if (((static_cast<std::uint32_t>(W(static_cast<std::int32_t>(charaObj->animation.curAnimation.addr) + 0x68)) >>
              25) &
             1u) == 0) {
            (void)UnlinkSecureParentInfo(chara + offsetof(::manager::CharacterClass, positionMemoryInfo));
        } else if (charaObj->positionMemoryInfo.linked == 0 && 1.0f <= f22) {
            const vec4f src = load(srcVecPtr_in);
            store(sp32, vmulbc_xyz_x(src, qmtc2(-1.0f)));
            const vec4f vf8 = load(sp32);
            vec4f vf18 = load(P8(rootPosPtr));
            vf18.w = VF00.w;
            const vec4f vf12 = vaddbc_xyz_w(VF00, VF00);
            vec4f vf11 = load(P8(rootQuatPtr));
            vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
            vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
            vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
            vec4f acc = vopmula(vf11, vf12);
            vf11 = {acc.x, acc.y, acc.z, vf11.w};  // vmadd.xyz vf11,vf0,vf0 = ACC
            const vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
            const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
            acc = vopmula(vf11, vf10);
            vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
            vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};
            acc = vopmula(vf13, vf12);
            vec4f vf17 = vmadd_xyz(acc, vf13, vf12);
            acc = vopmula(vf15, vf12);
            vf15 = {acc.x, acc.y, acc.z, vf15.w};
            vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
            vf17 = vmove_yz(vf17, vf14);
            vf14 = vmove_y(vf14, vf16);
            vf16 = vmove_y(vf16, vf15);
            vf15 = vmove_y(vf15, vf17);
            vf14 = vmove_z(vf14, vf15);
            vf15 = vmove_z(vf15, vf16);
            vf16 = vmove_z(vf16, vf17);
            acc = vmulabc_x(vf14, vf8);
            acc = vmaddabc_y(acc, vf15, vf8);
            acc = vmaddabc_z(acc, vf16, vf8);
            store(securePos, vmaddbc_w(acc, vf18, vf8));
            if (charaObj->layout.hasGeometryPointer != 0 &&
                static_cast<std::uint32_t>(charaObj->layout.geometryPointer.state - 2) < 2u) {
                (void)UnlinkSecureParentInfo(chara + offsetof(::manager::CharacterClass, positionMemoryInfo));
                (void)LinkSecureParentInfoByDBPos(
                    chara + offsetof(::manager::CharacterClass, positionMemoryInfo),
                    reinterpret_cast<const std::int32_t*>(&charaObj->layout.geometryPointer),
                    reinterpret_cast<const float*>(securePos));
            } else {
                SetGeometryPointerGlobalState(
                    reinterpret_cast<::manager::GeometryPointer*>(&charaObj->positionMemoryInfo.geometryPointer),
                    ps2ptr<const std::uint32_t>(static_cast<std::uint32_t>(rootQuatPtr)),
                    reinterpret_cast<const std::uint32_t*>(securePos));
                charaObj->positionMemoryInfo.linked = 1;
            }
        }
        ccObj->windForceMoveRequest = 0;
    }

    {
        const vec4f nq = load(P8(rootQuatPtr));
        store(P8(rootQuatPtr), vmulq(nq, vrsqrt(1.0f, dot4(nq, nq))));
    }
    {
        const float diff = ccObj->fallDownTopPos[1] - F(rootPosPtr + 4);
        ccObj->fallDownDamage = diff;
        if (ccObj->hitGround != 0 || ccObj->hitWaterSurface != 0)
            ccObj->fallDistance = diff;
    }

    if (static_cast<std::uint32_t>(static_cast<std::uint16_t>(ccObj->characterType) - 2) < 2u) {
        std::uint8_t* const pj = IsParentCharOrLwsOrient(P8(obj));
        if (pj != nullptr) {
            ::manager::GeometryPointer* const parentGp =
                &reinterpret_cast<::manager::LayoutClass*>(pj)->geometryPointer;
            const std::int32_t parentObj = GetGeometryPointerObject(parentGp);
            if (parentObj != obj) {
                const std::int32_t parChar = static_cast<std::int32_t>(
                    reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(P8(parentObj))));
                ::manager::LayoutClass* const parentLayout = ::manager::GetLayoutClass(P8(parentObj));
                if (parentLayout != nullptr) {
                    // Retail calls cb(obj, s1p) and ignores v0; no retail code or disc data ever stores a non-zero word.
                    const std::int32_t cb = static_cast<std::int32_t>(parentLayout->parentFunc);
                    if (cb != 0)
                        aomcc_rawcw_skipUnmapped("layout lc+0x18C", static_cast<std::uint32_t>(cb));
                }
                if (parChar != 0) {
                    ::kernel::isysAddGroupWithLinkParam(
                        obj, parChar + static_cast<int>(offsetof(::manager::CharacterClass, ctrlRelationInfos)), 0, 0);
                } else if (parentLayout != nullptr) {
                    ::manager::GeometryPointer* const parentLayoutGp = &parentLayout->geometryPointer;
                    const std::int32_t gp = GetGeometryPointerObject(parentLayoutGp);
                    if (gp != 0) {
                        const std::int32_t gpChara = static_cast<std::int32_t>(
                            reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(P8(gp))));
                        if (gpChara != 0)
                            ::kernel::isysAddGroupWithLinkParam(
                                obj, gpChara + static_cast<int>(offsetof(::manager::CharacterClass, ctrlRelationInfos)),
                                0, 0);
                    }
                }
            }
        }
    }

    {
        const std::uint32_t wind =
            static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->layout.geoDynamics.addr));
        ::manager::GetLayoutClassWindGeometry(
            reinterpret_cast<::manager::LayoutClass*>(P8(cc)),
            wind == 0u ? nullptr : reinterpret_cast<const float*>(static_cast<std::uintptr_t>(wind)));
    }

    {
        const vec4f q = load(P8(static_cast<std::int32_t>(ccObj->layout.quatPtr.addr)));
        const vec4f q2 = vmul(q, q);
        const vec4f qr = vmr32(q);
        const vec4f cp = vmul(qr, q);
        vec4f d6 = qr;
        d6.z = 0.0f + cp.y;
        d6.z = d6.z - cp.w;
        d6.y = 0.0f - q2.x;
        d6.y = d6.y - q2.z;
        d6.x = cp.x + cp.z;
        d6.w = 0.0f;
        d6.x *= 2.0f;
        d6.y *= 2.0f;
        d6.z *= 2.0f;
        d6.y += 1.0f;
        store(sp80, d6);
        ::manager::GetPlaneFittingVector(reinterpret_cast<float*>(sp96), reinterpret_cast<const float*>(sp80),
                                         ccObj->layout.geoDynamics->relativeWind);
        const vec4f v60 = load(sp96);
        ccObj->relativeWindOnPlane = vsqrt(dot3(v60, v60));
        ::manager::GetPlaneFittingVector(reinterpret_cast<float*>(sp112), reinterpret_cast<const float*>(sp80),
                                         ccObj->layout.geoDynamics->wind);
        const vec4f v70 = load(sp112);
        ccObj->windOnPlaneSq = dot3(v70, v70);
    }
}

// Exact port of GetMotionGazeDirInfo (PREVIEW MANAGER 0x40235B10)
// UPGRADED: mods -- GetMotionGazeDirInfo is hookable
std::int32_t GetMotionGazeDirInfo(void* dirOut, std::int32_t chain, float frame) {  // 0x40235b10
    AOM_MOD_HOOK(GetMotionGazeDirInfo, dirOut, chain, frame);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t animObjDef = ::kernel::xff_import::resolveImport("_AnimObjDef");
    const std::uint32_t blendMotionDef = ::kernel::xff_import::resolveImport("_BlendMotionDef");
    std::uint32_t cur = static_cast<std::uint32_t>(chain);
    while (true) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(cur);
        const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
        const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type.addr == animObjDef) {
            const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
            const std::uint32_t entry = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                            ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                                            : 0u;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            std::uint32_t sub = objDef->moduleObj;
            if (sub == 0) {
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              static_cast<std::uintptr_t>(objDef->name));
                sub = objDef->moduleObj;
            }
            return static_cast<std::int32_t>(interpolateQuaternionKeyframes(
                frame, dirOut,
                reinterpret_cast<short*>(ps2ptr<std::uint8_t>(ps2ptr<::manager::AnimObjModule>(sub)->resource))));
        }
        const std::uint32_t n3 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
        const std::uint32_t base2 = (n3 != 0 && n3 != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n3 : 0u;
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base2)->type.addr != blendMotionDef)
            return 0;
        cur = getBlendBaseMotion(ps2ptr<std::uint32_t>(cur));
    }
}

// Exact port of AddCharacterClassSubGeometriesOfMatrix (RETAIL MANAGER 0x4024BE80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247718 -- character class offsets
// UPGRADED: mods -- AddCharacterClassSubGeometriesOfMatrix is hookable
void AddCharacterClassSubGeometriesOfMatrix(float f12in, ::kernel::Mat4* qd, std::uint32_t pd,
                                            ::manager::CharacterClass* cc, std::uint32_t s90, std::uint8_t* g,
                                            std::uint32_t m, std::int32_t targetNMO) {
    AOM_MOD_HOOK(AddCharacterClassSubGeometriesOfMatrix, f12in, qd, pd, cc, s90, g, m, targetNMO);
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t slotCount = cc->additionMotionCount;
    const std::uint32_t slotBase = static_cast<std::uint32_t>(cc->additionMotions);
    std::int32_t activeCount = 0;
    // disasm 0x40097774: a0=slotCount-1; loop slotCount times, activeCount += (*(slot+0x44)!=-2).
    std::uint32_t countSlot = slotBase;
    for (std::int32_t i = 0; i < slotCount; ++i, countSlot += 0x80u) {
        if (ps2ptr<::manager::AdditionMotion>(countSlot)->state != ::manager::kAdditionMotionFree)
            ++activeCount;
    }
    if (activeCount == 0)
        return;
    float weight = 1.0f;
    if (cc->averageAdditionMotions != 0)
        weight = ::vu0::ps2_div(1.0f, static_cast<float>(activeCount));
    std::uint32_t slotPtr = slotBase;
    for (std::int32_t i = 0; i < slotCount; ++i, slotPtr += 0x80u) {
        if (ps2ptr<::manager::AdditionMotion>(slotPtr)->state < 0)
            continue;  // bltz on status
        const std::uint32_t refAddr =
            static_cast<std::uint32_t>(ps2ptr<::manager::AdditionMotion>(slotPtr)->curAnimation) + 8u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refAddr);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(refAddr - tag.back()) : 0u;
        std::uint32_t resPtr = 0;
        if (base != 0 && base != static_cast<std::uint32_t>(::manager::DldSysUndefSymbol))
            resPtr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (resPtr != static_cast<std::uint32_t>(targetNMO))
            continue;  // bnel v0,s4
        const std::uint32_t slot =
            static_cast<std::uint32_t>(cc->additionMotions) + static_cast<std::uint32_t>(i) * 0x80u;
        const std::int32_t flag =
            static_cast<std::int32_t>(ps2ptr<::manager::MotRootDyn>(static_cast<std::uint32_t>(targetNMO))->flags) & 1;
        const std::uint32_t boneArr =
            *ps2ptr<std::uint32_t>(cc->additionMotionNodeBuffers + static_cast<std::uint32_t>(i) * 4u);
        using U8 = std::uint8_t*;
        skelBoneHierarchyTransform(weight,                                                  // f12
                                   ps2ptr<::manager::AdditionMotion>(slot)->blendRatio,     // f13
                                   f12in,                                                   // f14 = input FLOAT
                                   reinterpret_cast<U8>(qd),                                // a0
                                   reinterpret_cast<U8>(static_cast<std::uintptr_t>(pd)),   // a1
                                   reinterpret_cast<U8>(static_cast<std::uintptr_t>(s90)),  // a2
                                   reinterpret_cast<std::uint8_t*>(&cc->layout.scale[0]),   // a3
                                   g,                                                       // t0
                                   reinterpret_cast<U8>(static_cast<std::uintptr_t>(m)),    // t1
                                   reinterpret_cast<U8*>(static_cast<std::uintptr_t>(slotPtr + 4u)),  // t2 (&*(slot+4))
                                   reinterpret_cast<U8>(static_cast<std::uintptr_t>(slot + 0x60u)),   // t3
                                   // The three caller-pushed STACK arguments, 0x40097884/b8/c0.  `i` is the ORIGINAL
                                   // loop index at all three: 0x4009785c is BNEL, so its delay-slot `addiu s2,s2,1`
                                   // is nullified on the fall-through that reaches this call.
                                   reinterpret_cast<U8>(static_cast<std::uintptr_t>(slot + 0x70u)),  // sw v0,0(sp)
                                   reinterpret_cast<U8>(static_cast<std::uintptr_t>(boneArr)),       // sw v0,8(sp)
                                   flag);                                                            // sw t4,16(sp)
    }
}

// Exact port of GetMotionOptionNodeFloatFrame (PREVIEW MANAGER 0x402377A0)
// UPGRADED: mods -- GetMotionOptionNodeFloatFrame is hookable
void GetMotionOptionNodeFloatFrame(void* posOut, void* quatOut, void* parentOut, std::int32_t chain, std::int32_t pid,
                                   float frame) {  // 0x402377a0
    AOM_MOD_HOOK(GetMotionOptionNodeFloatFrame, posOut, quatOut, parentOut, chain, pid, frame);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t animObjDef = ::kernel::xff_import::resolveImport("_AnimObjDef");
    const std::uint32_t blendMotionDef = ::kernel::xff_import::resolveImport("_BlendMotionDef");
    std::uint32_t cur = static_cast<std::uint32_t>(chain);
    while (true) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(cur);
        const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
        const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type.addr == animObjDef) {
            const std::uint32_t entry = static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(::manager::getAnimObjResource(ps2ptr<std::uint32_t>(cur))));
            const ::manager::AnimObjResource* const res = ps2ptr<const ::manager::AnimObjResource>(entry);
            const int dataPtr = static_cast<int>(res->optionNodeData + (static_cast<std::uint32_t>(pid) << 4));
            const short count = res->frameCount;
            interpAnimKeyframe(frame, reinterpret_cast<std::uint32_t*>(posOut),
                               reinterpret_cast<std::uint32_t*>(quatOut), reinterpret_cast<std::uint32_t*>(parentOut),
                               dataPtr, count);
            return;
        }
        const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
        const std::uint32_t base2 = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n2 : 0u;
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base2)->type.addr != blendMotionDef)
            return;
        cur = getBlendLastMotion(ps2ptr<std::uint32_t>(cur));
    }
}

// Exact port of GetMotionOptionNodeBooleanInfoFloatFrame (PREVIEW MANAGER 0x402348E8)
// UPGRADED: mods -- GetMotionOptionNodeBooleanInfoFloatFrame is hookable
void GetMotionOptionNodeBooleanInfoFloatFrame(void* out3, std::int32_t chain, std::int32_t pid, float frameStart,
                                              float frameEnd) {  // 0x402348e8
    AOM_MOD_HOOK(GetMotionOptionNodeBooleanInfoFloatFrame, out3, chain, pid, frameStart, frameEnd);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t animObjDef = ::kernel::xff_import::resolveImport("_AnimObjDef");
    const std::uint32_t blendMotionDef = ::kernel::xff_import::resolveImport("_BlendMotionDef");
    std::uint32_t cur = static_cast<std::uint32_t>(chain);
    while (true) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(cur);
        const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
        const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type.addr == animObjDef) {
            const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
            const std::uint32_t entry = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                            ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                                            : 0u;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            std::uint32_t sub = objDef->moduleObj;
            if (sub == 0) {
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              static_cast<std::uintptr_t>(objDef->name));
                sub = objDef->moduleObj;
            }
            alignas(16) std::uint8_t localBuf[64];
            const std::uint32_t desc = ps2ptr<::manager::AnimObjModule>(sub)->resource;
            const std::uint32_t data =
                ps2ptr<::manager::AnimObjResource>(desc)->optionNodeData + (static_cast<std::uint32_t>(pid) << 4);
            decodeAnimPosQuatEvent(reinterpret_cast<float*>(localBuf), ps2ptr<std::uint8_t>(data),
                                   static_cast<int>(ps2ptr<::manager::AnimObjResource>(desc)->frameCount), frameStart,
                                   frameEnd);
            auto* o = static_cast<std::uint8_t*>(out3);
            o[0] = localBuf[32];
            o[1] = localBuf[33];
            o[2] = localBuf[34];
            return;
        }
        const std::uint32_t n3 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cur - tag.back()) : 0u;
        const std::uint32_t base2 = (n3 != 0 && n3 != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n3 : 0u;
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base2)->type.addr != blendMotionDef)
            return;
        cur = getBlendLastMotion(ps2ptr<std::uint32_t>(cur));
    }
}

}  // namespace manager
