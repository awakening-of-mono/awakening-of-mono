#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include <cstdio>
#include "../geometry/layout_class_struct.h"
#include "../character/script_class_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../geometry/script_obj_def_struct.h"
#include "script_lwsorient_obj_def_struct.h"

namespace manager {
AnimationDefClass* GetAnimationDefClass(int objPtr);                                   // animation/animation_class.h
int32_t initAnimationObjResource(const uint32_t* handle);                              // 0x4027e358
void isysAddGroupWithLinkParam(int32_t obj, int32_t groupId, int param3, int param4);  // 0x40018ad0
// The lws-orient sub-path's callees (0x400D3354..0x400D3538); signatures copied from the canonical definitions.
struct ObjectAnimationFrame;
struct AnimObjResource;
uint64_t GetObjectAnimationFloatFrame(float curFrame, float prevFrame, ::manager::ObjectAnimationFrame* frame,
                                      const ::manager::AnimObjResource* res,
                                      int nodeIdx);  // 0x40232a78
void updateObjectGeo(int32_t stackParam1, int32_t obj1, int32_t layoutIndexOrPtr, uint8_t* layoutBase, float deltaTime,
                     int32_t collisionLatch);
void SetGeometryPointerNodePosState(::manager::GeometryPointer* outMatrix, int32_t obj, int32_t zero, void* quat1,
                                    void* quat2);  // 0x402acb68
int32_t initScriptLwsorientObj(uint32_t arg3, uint32_t arg4, uint32_t arg5, uint32_t arg6, uint32_t arg7, uint32_t arg8,
                               uint32_t arg9, uint32_t arg10, uint32_t arg11);  // 0x40284B98
inline void InitJudgeVolumeClass(int32_t* classOut, const uint32_t* resource,
                                 int32_t partition);                                     // 0x4026c578
inline void EntryScriptAnimationObjJudgeVolumeGroup(int32_t obj, uint8_t* volumeGroup);  // 0x40288ed8
inline void* fsEffectCreateSetScriptWithPlayMode(int32_t, int32_t passThrough, int32_t scriptData, int32_t playMode);
inline int GetTwoWayLinkNext(int linkNode);
inline int GetTwoWayLinkData(int linkNode);
inline void releaseScriptAnimEntryObjs(int32_t obj);  // delete_script_seg_obj.h
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);  // 0x40280198
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);                 // 0x4026fbe8
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);                            // 0x4026cc98
inline void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec,
                                    int flag);                          // 0x402704c0
inline int AddCollMan(int64_t param1, int64_t param2, int64_t param3);  // 0x4026b148
struct FogColClass;
inline void ForceFogColFlagEnvelope(FogColClass* param);       // 0x4026b660
inline int32_t AddGaLightMan(int32_t param1, int32_t param2);  // 0x40274a78
inline void GlobalLightConsistencyWorkGrp();                   // 0x40275750
int32_t PlayScriptAnimationSequence(int32_t animContext, int32_t cleanupObj, int32_t startFrame,
                                    int32_t mode);           // 0x40281240
inline void ForceGameLightFlagEnvelope(uint8_t* gameLight);  // 0x40274bc0
inline int32_t initAnimDefSegOneElement(int32_t el);         // 0x4027a2c0
}
// The one host body reachable from `info+0x24` — see the dispatch at 0x400D352C.
namespace gamecore {
bool setScriptAnimationObjChildStatus(uint64_t obj);  // 0x401125f8
}
namespace manager {
inline void InitScriptAnimationObjAccessSwitchAllChildOff(int32_t obj);
}  // 0x40280C40

// Exact port of InitScriptAnimationObjChildren (RETAIL MANAGER 0x4028B210)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40282F18 -- 12-byte judge array, effect play mode, plain-child name, lws link data, child-aux release
// UPGRADED: mods -- InitScriptAnimationObjChildren is hookable
// a0 = animDef, a1 = the type-0xd object, a2 = its group; geo (s6) = obj+0x20 for type 0xd.
// The initLayoutObj a0 name blocks are .rodata (sect 10) at 0x40328820..0x403288b0.
extern "C" void InitScriptAnimationObjChildren(uint64_t a0_animDef, int64_t a1_obj, uint64_t a2_partition) {
    AOM_MOD_HOOK(InitScriptAnimationObjChildren, a0_animDef, a1_obj, a2_partition);
    using ::kernel::ps2mem::ps2ptr;
    const int32_t sentinel = ::gamecore::DldSysUndefSymbol;  // DldSysUndefSymbol sentinel (link_globals.cpp)

    // ---- prologue locals mirroring the EE register/stack slots ----
    const int32_t animDef = static_cast<int32_t>(a0_animDef);  // s8
    const ::manager::ScriptAnimationObjCreateParam* const animDefRec =
        ps2ptr<const ::manager::ScriptAnimationObjCreateParam>(static_cast<uint32_t>(animDef));
    const int32_t obj = static_cast<int32_t>(a1_obj);              // sp+720 (a1)
    const int32_t partition = static_cast<int32_t>(a2_partition);  // sp+724 (a2)

    // With an unbound anim resource animClass is 0 and the loop reads *(0), *(4)..., which return 0 on the PS2.
    // s6 = (*(obj+8)==0xd) ? obj+0x20 : 0  (0x400d2f58-0x400d2f6c)
    const bool isAnimObj = ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type == ::kernel::kScriptAnimationObj;
    ::manager::ScriptAnimationClass* const geoCls =
        isAnimObj ? &ps2ptr<::manager::ScriptAnimationObj>(static_cast<uint32_t>(obj))->scriptAnimation20
                  : ps2ptr<::manager::ScriptAnimationClass>(0u);
    const int32_t geo = isAnimObj ? static_cast<int32_t>(reinterpret_cast<uintptr_t>(geoCls)) : 0;

    int32_t dataPtr = static_cast<int32_t>(animDefRec->animDefSegElement);
    const int32_t animClass = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetAnimationDefClass(::manager::initAnimDefSegOneElement(dataPtr))));  // jal 0x4027A2C0, 0x4023C338

    // 0x400d2f84 `sw v0,0x328(s6)` is the DELAY SLOT of `jal 0x26f1a0` (GetLayoutClass), so it stores the
    // PRE-call v0 = animClass; GetLayoutClass's return goes only to sp+732.
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // sp+732
    geoCls->animDefClass = static_cast<uint32_t>(animClass);

    const ::manager::AnimationDefClass* const animClassRec =
        ps2ptr<const ::manager::AnimationDefClass>(static_cast<uint32_t>(animClass));
    int32_t elementCount = static_cast<int32_t>(animClassRec->elementCount);  // sp+736 (*(animClass+0))

    // judge-volume resource: s1 = dataPtr+0x10; resolve *(s1) -> s0 (0x400d2f98-0x400d2ff8)
    int32_t s1_res = dataPtr + static_cast<int32_t>(offsetof(::manager::ScriptAnimationObjDef, judgeVolumeRef));
    int32_t s0_judge = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(s1_res);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            s0_judge = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }

    const uint32_t* const resHandle = &ps2ptr<::manager::ScriptAnimationObjDef>(animClassRec->motionDef)
                                           ->animObjDefRef;                   // 0x400D3000 lw a0,20(v1); addiu 4
    const int32_t resFirst = ::manager::initAnimationObjResource(resHandle);  // jal 0x4027E358
    int32_t resourceB =
        static_cast<int32_t>(ps2ptr<::manager::AnimObjModule>(static_cast<uint32_t>(resFirst))->resource);  // sp+740
    const int32_t resSecond = ::manager::initAnimationObjResource(
        &ps2ptr<::manager::ScriptAnimationObjDef>(animClassRec->motionDef)->animObjDefRef);  // jal 0x4027E358
    geoCls->animObjResource = static_cast<uint32_t>(resSecond);
    geoCls->resource = static_cast<uint32_t>(resourceB);

    if (s0_judge != 0) {
        int32_t arr = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(static_cast<int32_t>(
                                         ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->partition))),
                                     static_cast<size_t>(12), 4))));  // pool=*(obj+0)
        geoCls->judgeVolume33C.addr = static_cast<uint32_t>(arr);
        ::manager::InitJudgeVolumeClass(  // 0x40283058
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(arr)),
            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(s1_res))),
            static_cast<int32_t>(ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->partition));
    } else {
        geoCls->judgeVolume33C.addr = 0;  // 0x400d3068
    }

    // children array alloc: geo+0x338 = iosMallocAlign(pool, elementCount*8, 4) (0x400d3070-0x400d3088)
    int32_t childArray = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(static_cast<int32_t>(
                                     ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->partition))),
                                 static_cast<size_t>(elementCount << 3), 4))));
    geoCls->entryObjs = static_cast<uint32_t>(childArray);

    // InitAnimationClass(geo+0x2e0, 0) is load-bearing: it sets animClass+0x1c = 1.0f, the time scale the
    // objanim clock multiplies by. nextRes=0 matches a1=0 at 0x400d3090; geo+0x32c = *(animDef+0xb8)
    // is the jal's delay slot, so it lands before the call.
    geoCls->animDefSegElement = static_cast<uint32_t>(animDefRec->animDefSegElement);
    ::manager::InitAnimationClass(reinterpret_cast<int32_t*>(&geoCls->animation2E0), 0);

    // 0x400d30a4-0x400d3114: f1 = fld ? fld * 2^-12 (0x39800000) : 1.0; geo+0x308 = f1 and
    // geo+0x30c = 1.0/f1 -- the divisor is the scaled f1 (0x400d30f4 mul.s, 0x400d3110 div.s).
    const uint32_t fld = ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(resourceB))->stretchRatioBits >> 20;
    const float stretchRatio = (fld == 0) ? 1.0f : static_cast<float>(fld) * 2.44140625e-04f;
    geoCls->animation2E0.motionStretchRatio = stretchRatio;
    geoCls->animation2E0.invMotionStretchRatio = ::vu0::ps2_div(1.0f, stretchRatio);

    // State resets as the retail block writes them (0x4028B330, 0x4028B340, 0x4028B434..0x4028B468);
    // +0x340 and +0x365 have no preview field, and the def flag moved from bit 5 to bit 13.
    geoCls->playedFrames = 0;
    geoCls->followCollisionSurface = static_cast<std::int8_t>(animDefRec->followCollisionSurface);
    geoCls->damageRecvGroup = animDefRec->damageRecvGroup;
    geoCls->notifyPtr = 0;
    geoCls->clothCount = 0;
    geoCls->geometryOverrideCallBackFunc = 0;
    geoCls->geometryOverrideCallBackArg = 0;
    geoCls->childEntryGroup = 0;
    geoCls->motSyncSlotId = static_cast<uint32_t>(-1);
    geoCls->useCarrierGeometry = static_cast<std::int8_t>(
        (ps2ptr<::manager::ScriptAnimationObjDef>(animDefRec->animDefSegElement)->segFlags >> 13) & 1);

    // sp+744 is stored in the delay slot of the SetGeometryPointerNodePosState jal below, so it
    // holds the judge-volume array, not an effect-script result.
    {
        int32_t a2blk =
            static_cast<int32_t>(geoCls->animDefSegElement) +
            static_cast<int32_t>(offsetof(::manager::ScriptAnimationObjDef, effectRef));  // *(geo+0x32c)+0x60
        int32_t effectEntry = 0;
        if (a2blk != 0) {  // 0x400D3150 beq a2,zero
            const uint32_t ref = static_cast<uint32_t>(a2blk);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(sentinel))
                effectEntry = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
        }
        if (effectEntry != 0) {
            // a3 is the ADDRESS geo+0x364 (`addiu a3,s6,868`), the play-mode byte the effect reads back.
            ::manager::fsEffectCreateSetScriptWithPlayMode(
                partition, obj, effectEntry,
                geo + static_cast<int32_t>(offsetof(::manager::ScriptAnimationClass, playMode)));
        }
    }
    const int32_t effectScript = static_cast<int32_t>(geoCls->judgeVolume33C.addr);  // sp+744

    // sp+32 (node-pos-state) and sp+96 (create descriptor) are built once at 0x400d3220-0x400d32a0.
    // setLayoutClassInitParam copies descriptor+0x20 to setup+0x28, which initLayoutCollisionWork section 13 makes the
    // child's geometry-pointer parent, so the block needs a 32-bit PS2 address (ps2mem partition).
    // UNRECOVERABLE: block+0x08/+0x0c and +0x34..+0x3f are never written — on PS2 they are
    // whatever the caller's frame held, and CopyGeometryPointer carries all 64 bytes into the
    // child. Indeterminate in the image; zero-filled here as the deterministic host choice.
    static thread_local std::uintptr_t s_childCreateFrame = ::kernel::ps2mem::createPartition(0x80, 0x40);
    uint8_t* const nodePosBlk = reinterpret_cast<uint8_t*>(s_childCreateFrame);  // sp+32
    uint32_t* const childDesc = reinterpret_cast<uint32_t*>(nodePosBlk + 0x40);  // sp+96
    ::manager::LayoutObjInitDef* const childDescRec = reinterpret_cast<::manager::LayoutObjInitDef*>(childDesc);
    std::memset(nodePosBlk, 0, 0x80);
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(  // 0x400d3240
            reinterpret_cast<float*>(nodePosBlk)),
        obj, 0,
        const_cast<float*>(::IdentityQuaternion),  // a3 reloc name (decoded 0x40033000 is stale)
        const_cast<float*>(::ZeroPoint));          // t0 reloc name (decoded 0x40033080 is stale)
    childDescRec->unused_1C = 1;                   // 0x400d3250
    childDescRec->geometryPointer = static_cast<uint32_t>(s_childCreateFrame & 0xffffffffu);  // 0x400d3260
    childDescRec->matrixFlags = 2;

    // ===================== PER-ELEMENT LOOP (0x400d32a8-0x400d3cd4) =====================
    // The children-array slot stride is 8 bytes; slot+0 = created child, slot+4 = aux.
    for (int32_t elemIdx = 0; elemIdx < elementCount; ++elemIdx) {
        alignas(16) uint8_t scratch[0x70];  // sp+160 region (the per-element scratch the binary fills)
        std::memset(scratch, 0, sizeof(scratch));
        // entry = animClass.entryTable[elemIdx] (stride 12); *(entry) == the kind tag.
        int32_t entryTable = static_cast<int32_t>(animClassRec->elements);
        int32_t entry = entryTable + elemIdx * 12;
        const ::manager::AnimationDefElement* const entryRec =
            ps2ptr<const ::manager::AnimationDefElement>(static_cast<uint32_t>(entry));
        int32_t selector = entryRec->trackType - 1;  // s0 = *(entry)-1, the jal's delay slot
        ::manager::GetObjectAnimationFloatFrame(     // 0x402832e0, a1 = sp+740
            0.0f, 0.0f, reinterpret_cast<::manager::ObjectAnimationFrame*>(scratch),
            reinterpret_cast<const ::manager::AnimObjResource*>(
                ::kernel::ps2mem::ps2ptr<short>(static_cast<uint32_t>(resourceB))),
            elemIdx);

        int32_t slot = childArray + elemIdx * 8;  // &geo+0x338[elemIdx]
        ::manager::ScriptAnimationChildEntry* const slotRec =
            ps2ptr<::manager::ScriptAnimationChildEntry>(static_cast<uint32_t>(slot));
        slotRec->partObj = 0;  // 0x400d3308 sw zero,4(v1)
        int32_t child = 0;     // s7 (created child)

        if (static_cast<uint32_t>(selector) >= 48u) {
            // default / out-of-range selector -> no child (0x400d3304 beq -> 0x400d3c90).
            slotRec->childObj = 0;
            continue;
        }

        // Jump table 0x403288D0 (48 entries), mapped from its R_MIPS_32 relocations.
        enum Arm : uint8_t {
            kSub,
            kPlain,
            kNone,
            kOther,
            kRoot,
            kColl,
            kCollRot,
            kGl,
            kGlRot,
            kGa,
            kWaterRel,
            kWaterEnter
        };
        static const uint8_t kArm[48] = {
            kSub,   kPlain, kPlain, kPlain, kSub,      kPlain,      kPlain,    kNone,  kOther, kPlain, kPlain, kPlain,
            kPlain, kRoot,  kColl,  kColl,  kCollRot,  kColl,       kColl,     kColl,  kColl,  kGl,    kGl,    kGlRot,
            kGl,    kGl,    kGa,    kGa,    kWaterRel, kWaterEnter, kWaterRel, kColl,  kGa,    kGa,    kGa,    kNone,
            kNone,  kNone,  kPlain, kPlain, kPlain,    kPlain,      kPlain,    kPlain, kPlain, kPlain, kPlain, kPlain,
        };
        const uint8_t kase = kArm[selector];

        switch (kase) {
        case kSub: {
            int32_t entryParam = entryRec->param;
            if (entryParam == 0) {
                slotRec->childObj = 0;
                continue;
            }  // 0x400d3344 beq t0,zero -> default
            uint32_t nameConst = (entryParam < 0)
                                     ? cell::manager::scranimLwsoriParentName  // 0x40283354 "scranim_lwsori_parent"
                                 : (entryParam & ::manager::kAnimDefSubobjSclayParent)
                                     ? cell::manager::scranimSclayParentName  // 0x40283540 "scranim_sclay_parent"
                                     : cell::manager::scranimSubobjName;      // 0x40283690 "scranim_subobj"
            const bool plainDef = (entryParam > 0) && !(entryParam & ::manager::kAnimDefSubobjSclayParent);
            const bool lwsOri = (entryParam < 0);     // 0x400d334c bgez -> 0x400d3540
            const bool sclay = !lwsOri && !plainDef;  // 0x400d3548 beq -> 0x400d3690

            // sp+256 — the lws-orient sub-path's own frame-interp output, filled BEFORE the
            // create and consumed by updateObjectGeo as its a3 (s4=+0x10, s7=+0x20 quats).
            // The script-layout-parent sub-path fills sp+352 the same way (0x40283570).
            alignas(16) uint8_t lwsFrame[0x60];  // gap sp+256..sp+352
            int32_t defMasked = 0;               // s2 (lws) / s0 (sclay) = t0 & 0x3fffffff
            if (lwsOri || sclay) {
                std::memset(lwsFrame, 0, sizeof(lwsFrame));
                defMasked = static_cast<int32_t>(::kernel::ps2mem::fromMasked(  // 0x400d337c / 0x400d3574
                    static_cast<uint32_t>(entryParam & ::manager::kAnimDefSubobjDefMask)));
                ::manager::GetObjectAnimationFloatFrame(
                    0.0f, 0.0f, reinterpret_cast<::manager::ObjectAnimationFrame*>(lwsFrame),
                    reinterpret_cast<const ::manager::AnimObjResource*>(
                        ::kernel::ps2mem::ps2ptr<short>(static_cast<uint32_t>(resourceB))),
                    elemIdx);  // 0x400d3378 / 0x400d3570
            }

            if (plainDef) {
                child = ::manager::initLayoutObj(
                    static_cast<int32_t>(cell::manager::scranimSubobjName),
                    static_cast<int32_t>(static_cast<uint32_t>(partition)),
                    static_cast<int32_t>(::kernel::ps2mem::fromMasked(static_cast<uint32_t>(entryParam))), childDesc);
            } else {
                child = ::manager::initLayoutObj(static_cast<int32_t>(nameConst),
                                                 static_cast<int32_t>(static_cast<uint32_t>(partition)),
                                                 static_cast<int32_t>(0u), childDesc);
            }

            // ============ lws-orient refinement (image 0x400D33A0..0x400D3538) ============
            // `info` (0x40310850, 48 bytes) is a fixed address (0x400D33C4 `addiu s0,s3,2128`) that
            // SetScriptAnimationGlobalBaseInfo (0x40287C88) overwrites at boot, so every field is read live.
            int32_t lwsObj = 0;
            if (lwsOri) {
                ::manager::updateObjectGeo(child, obj, 0, lwsFrame, 0.0f, 0);  // 0x400d33c0

                static thread_local std::uintptr_t s_lwsDesc = ::kernel::ps2mem::createPartition(0x40, 0x10);
                static thread_local std::uintptr_t s_lwsNodePos = ::kernel::ps2mem::createPartition(0x40, 0x10);
                uint32_t* desc = reinterpret_cast<uint32_t*>(s_lwsDesc);
                ::manager::LayoutObjInitDef* const descRec = reinterpret_cast<::manager::LayoutObjInitDef*>(desc);
                float* nodePos = reinterpret_cast<float*>(s_lwsNodePos);
                const uint32_t descPs2 = static_cast<uint32_t>(s_lwsDesc & 0xffffffffu);
                const uint32_t nodePs2 = static_cast<uint32_t>(s_lwsNodePos & 0xffffffffu);
                // UNRECOVERABLE: the bytes of sp+416 that SetGeometryPointerNodePosState does not
                // write (+0x08..+0x0F and +0x34..+0x3F) are whatever this 864-byte frame's earlier
                // callees left on the stack. That depends on the whole call history, so the
                // disassembly cannot decide them. CHOICE: zero them, tie-broken on determinism —
                // a reused partition would otherwise carry the previous element's leftovers, and a
                // non-deterministic input is the one thing that makes a downstream failure
                // unbisectable. The binary zeroes nothing here.
                std::memset(nodePos, 0, 0x40);

                ::manager::SetGeometryPointerNodePosState(
                    reinterpret_cast<::manager::GeometryPointer*>(nodePos), child, 0,
                    const_cast<float*>(&::IdentityQuaternion[0]),  // relocs name IdentityQuaternion / ZeroPoint
                    const_cast<float*>(&::ZeroPoint[0]));

                std::memset(desc, 0, 0x40);      // 0x400d3438-344c, 3454/3458/3460/3464
                descRec->cameraEyeDistance = 0;  // swc1 f20 — f20 = 0.0f (0x400d3354 mtc1 zero)
                descRec->unused_1C = 1;
                descRec->geometryPointer = nodePs2;
                descRec->useGeoDynamics = 1;
                descRec->matrixFlags = 2;

                lwsObj = ::manager::initScriptLwsorientObj(               // 0x4028B754
                    static_cast<uint32_t>(::info()->lwsOriObjGroup),      // a0
                    static_cast<uint32_t>(partition),                     // a1
                    static_cast<uint32_t>(defMasked),                     // a2
                    descPs2,                                              // a3
                    static_cast<uint32_t>(::info()->priority),            // t0
                    static_cast<uint32_t>(::info()->childGroup),          // t1
                    static_cast<uint32_t>(::info()->defaultThreadEntry),  // t2
                    static_cast<uint32_t>(obj),                           // t3
                    1u);                                                  // 0(sp)

                // 0x400d3474-3484: no null test on lwsObj — the binary calls unconditionally.
                ::manager::isysAddGroupWithLinkParam(
                    lwsObj, static_cast<int32_t>(static_cast<uint32_t>(::info()->lwsOriGroup)), 0, 0);

                // 0x400d3488-34ec: the same self-relative packed-ref resolve the prologue runs.
                int32_t rec = 0;
                {
                    const uint32_t ref =
                        static_cast<uint32_t>(defMasked) + offsetof(::manager::ScriptLwsorientObjDef, kindRecRef);
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(sentinel))
                        rec = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
                }
                const int32_t kind = static_cast<int32_t>(
                    ps2ptr<::manager::ScriptCharObjDef>(static_cast<uint32_t>(rec))->objKind);  // 0x400d34ec
                if (kind != 5)                                                                  // 0x400d34f4
                    ::manager::isysAddGroupWithLinkParam(
                        lwsObj, static_cast<int32_t>(static_cast<uint32_t>(::info()->kindGroupTable)) + kind * 4, 0, 0);

                if ((ps2ptr<::manager::ScriptLwsorientObjDef>(static_cast<uint32_t>(defMasked))->flags & 1u) !=
                    0) {  // 0x400d3518-3520
                    const uint32_t hook = static_cast<uint32_t>(::info()->childStatusHook);
                    if (::kernel::name_registry::functionOf(hook) ==
                        ::kernel::name_registry::fn::gamecore::setScriptAnimationObjChildStatus)
                        ::gamecore::setScriptAnimationObjChildStatus(
                            static_cast<uint64_t>(static_cast<uint32_t>(lwsObj)));
                    else
                        ::kernel::name_registry::missingFunction("FUN_40282f18 info+0x24 hook", hook, "(lwsObj=0x%08x)",
                                                                 static_cast<unsigned>(lwsObj));
                }

                ::manager::LayoutClass* const childLc =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)));
                ::manager::LayoutClass* const linkLc =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)));
                childLc->collisionEntry.addr = ::manager::GetTwoWayLinkData(::manager::GetTwoWayLinkNext(
                    static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(linkLc->childLinks)))));
            }

            // ============ script-layout-parent refinement (image 0x400D3598..0x400D368C) ============
            if (sclay) {
                ::manager::updateObjectGeo(child, obj, 0, lwsFrame, 0.0f, 0);  // 0x402835b4

                // sp+480 (the layoutDef block) and sp+544 (node-pos-state) leave this frame as
                // 32-bit addresses, as in the lws-orient sub-path above.
                static thread_local std::uintptr_t s_sclayDesc = ::kernel::ps2mem::createPartition(0x40, 0x10);
                static thread_local std::uintptr_t s_sclayNodePos = ::kernel::ps2mem::createPartition(0x40, 0x10);
                uint32_t* desc = reinterpret_cast<uint32_t*>(s_sclayDesc);
                ::manager::LayoutObjInitDef* const descRec = reinterpret_cast<::manager::LayoutObjInitDef*>(desc);
                float* nodePos = reinterpret_cast<float*>(s_sclayNodePos);
                // UNRECOVERABLE: as for sp+416 above -- the bytes of sp+544 the callee leaves
                // unwritten are prior-call stack residue. CHOICE: zero, tie-broken on determinism.
                std::memset(nodePos, 0, 0x40);
                ::manager::SetGeometryPointerNodePosState(
                    reinterpret_cast<::manager::GeometryPointer*>(  // 0x402835d8
                        nodePos),
                    child, 0,
                    const_cast<float*>(&::IdentityQuaternion[0]),  // relocs name IdentityQuaternion / ZeroPoint
                    const_cast<float*>(&::ZeroPoint[0]));

                std::memset(desc, 0, 0x40);
                descRec->cameraEyeDistance = 0;  // swc1 f20 = 0.0f
                descRec->unused_1C = 1;
                descRec->geometryPointer = static_cast<uint32_t>(s_sclayNodePos & 0xffffffffu);
                descRec->useGeoDynamics = 1;
                descRec->matrixFlags = 2;

                const std::int32_t sclayObj = ::manager::initScriptLayoutObj(
                    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(partition))),
                    reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defMasked))), desc, 0u,
                    static_cast<uint32_t>(::info()->priority), static_cast<uint32_t>(obj), 1u);

                const int32_t kind = static_cast<int32_t>(
                    ps2ptr<::manager::ScriptLayoutObjDef>(static_cast<uint32_t>(defMasked))->kindGroup);  // 0x4028365c
                if (kind != 5)
                    ::manager::isysAddGroupWithLinkParam(
                        static_cast<int32_t>(sclayObj),
                        static_cast<int32_t>(static_cast<uint32_t>(::info()->kindGroupTable)) + kind * 4, 0, 0);
            }

            // 0x402836B0: all three sub-paths rejoin. s5 = GetLayoutClass(child); when
            // *(s5+0x184) is set the child's geometry is posed from the per-element frame
            // (sp+160) against the parent, twice; then a cloth-owning child (s5+0x180) is counted.
            if (child != 0) {
                using namespace vu0;
                uint8_t* clc = reinterpret_cast<uint8_t*>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child))));
                ::manager::LayoutClass* const clcObj =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(clc));
                if (static_cast<int32_t>(clcObj->collisionData.addr) != 0) {
                    alignas(16) float scaleBuf[2][4];  // sp+544, sp+704
                    for (int pass = 0; pass < 2; ++pass) {
                        ::manager::UpdateLayoutClassPastSimpleGeometry(clcObj);
                        void* const qDst =
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(clcObj->quatPtr.addr));
                        void* const mDst = reinterpret_cast<void*>(static_cast<uintptr_t>(clcObj->posPtr.addr));
                        ::manager::LayoutClass* const plc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
                        const ::kernel::Mat4* const mat = plc->nodeMatrices4.get();
                        vec4f vf11 =
                            load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(plc->nodeQuats.addr)));
                        vec4f vf12 = load(&scratch[32]);
                        vec4f vf13 = vmul(vf11, vf12);
                        vf13.x += vf13.y;
                        vf13.x += vf13.z;
                        vf13.w -= vf13.x;
                        vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
                        vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
                        vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
                        vf13.x = vf14.x + vf15.x;
                        vf13.y = vf14.y + vf15.y;
                        vf13.z = vf14.z + vf15.z;
                        vf13.x += vf16.x;
                        vf13.y += vf16.y;
                        vf13.z += vf16.z;
                        store(qDst, vf13);
                        vf14 = load(qDst);
                        vf15 = vmul(vf14, vf14);
                        vf15.x += vf15.y;
                        vf15.x += vf15.z;
                        vf15.x += vf15.w;
                        store(qDst, vmulq(vf14, vrsqrt(1.0f, vf15.x)));
                        const vec4f vf8 = load(&scratch[16]);
                        vec4f acc = vmulabc_x(load(mat->m[0]), vf8);
                        acc = vmaddabc_y(acc, load(mat->m[1]), vf8);
                        acc = vmaddabc_z(acc, load(mat->m[2]), vf8);
                        store(mDst, vmaddbc_w(acc, load(mat->m[3]), vf8));
                        ::manager::LayoutClass* const plc2 =
                            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
                        vec4f vf5 = load(plc2->scale);
                        const vec4f vf6 = load(&scratch[48]);
                        vf5.x *= vf6.x;
                        vf5.y *= vf6.y;
                        vf5.z *= vf6.z;  // vmul.xyz
                        store(scaleBuf[pass], vf5);
                        ::manager::SetLayoutClassScaleElem(clcObj, scaleBuf[pass], 1);
                        ::manager::UpdateLayoutClassSimpleGeometry(clc, 0.0f);
                    }
                }
                if (static_cast<int32_t>(clcObj->clothDefs.addr) != 0) {
                    geoCls->clothCount = geoCls->clothCount + 1;  // 0x400d38a4
                }
            }
            break;
        }
        case kOther: {
            // case 8 (0x400d38c0-0x400d3918): "scranim_subobj_other", then the parent layout
            // class's +0x90 quadword (sp+732) into the child's layout class +0x90.
            if (entryRec->param == 0) {
                slotRec->childObj = 0;
                continue;
            }  // 0x400d38dc
            child = ::manager::initLayoutObj(static_cast<int32_t>(cell::manager::scranimSubobjOtherName),
                                             static_cast<int32_t>(static_cast<uint32_t>(partition)),
                                             static_cast<int32_t>(0u), childDesc);
            std::memcpy(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)))->scale,
                layoutClass->scale,
                16);  // lq/sq 0x400d3910/3918
            break;
        }
        case kRoot: {
            // case 13: a0 = "scranim_subobj_root" in the delay slot of the branch into the
            // shared initLayoutObj at 0x40283950; this entry does not test *(entry+4).
            child = ::manager::initLayoutObj(static_cast<int32_t>(cell::manager::scranimSubobjRootName),
                                             static_cast<int32_t>(static_cast<uint32_t>(partition)),
                                             static_cast<int32_t>(0u), childDesc);
            break;
        }
        case kPlain: {
            // "scranim_subobj" (case 8 above is the "_other" one).
            if (entryRec->param == 0) {
                slotRec->childObj = 0;
                continue;
            }  // 0x400d393c
            child = ::manager::initLayoutObj(static_cast<int32_t>(cell::manager::scranimSubobjName),
                                             static_cast<int32_t>(static_cast<uint32_t>(partition)),
                                             static_cast<int32_t>(0u), childDesc);
            break;
        }
        case kWaterEnter: {
            // case 29 (0x400d3968-0x400d3a1c): "scranim_subobj_waterenter", then All1Vector into
            // GetLayoutClass(child)+0x90. The reloc at 0x402839b4/bc names All1Vector (decoded
            // 0x40033090 is the stale +0x10 import; true cell 0x40033080 = (1,1,1,1)).
            if (entryRec->param == 0) {
                slotRec->childObj = 0;
                continue;
            }  // 0x400d3984
            child = ::manager::initLayoutObj(static_cast<int32_t>(cell::manager::scranimSubobjWaterEnterName),
                                             static_cast<int32_t>(static_cast<uint32_t>(partition)),
                                             static_cast<int32_t>(0u), childDesc);
            std::memcpy(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)))->scale,
                ::All1Vector, 16);
            break;
        }
        case kWaterRel: {
            // cases 28,30 (0x400d39c0-0x400d3a1c): "scranim_subobj_waterrel..." (0x40318C08, reloc
            // sect 10), then ZeroVector into GetLayoutClass(child)+0x90. The reloc at 0x40283a0c/10
            // names ZeroVector (true cell 0x40033030 = (0,0,0,0)).
            if (entryRec->param == 0) {
                slotRec->childObj = 0;
                continue;
            }  // 0x400d39dc
            child = ::manager::initLayoutObj(static_cast<int32_t>(cell::manager::scranimSubobjWaterRelColName),
                                             static_cast<int32_t>(static_cast<uint32_t>(partition)),
                                             static_cast<int32_t>(0u), childDesc);
            std::memcpy(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)))->scale,
                ::ZeroVector, 16);
            break;
        }
        case kCollRot:
        case kGlRot:
            // sp+192 = *(*(plc+0x13c)) x sp+192 (quaternion), sp+176 = *(plc+0x158) x sp+176, no
            // normalise (0x40283a50..0x40283abc / 0x40283b38..0x40283ba4).
            {
                using namespace vu0;
                vec4f vf11 =
                    load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(layoutClass->quatPtr.addr)));
                vec4f vf12 = load(&scratch[32]);
                vec4f vf13 = vmul(vf11, vf12);
                vf13.x += vf13.y;
                vf13.x += vf13.z;
                vf13.w -= vf13.x;
                vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
                vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
                vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
                vf13.x = vf14.x + vf15.x;
                vf13.y = vf14.y + vf15.y;
                vf13.z = vf14.z + vf15.z;
                vf13.x += vf16.x;
                vf13.y += vf16.y;
                vf13.z += vf16.z;
                store(&scratch[32], vf13);
                const ::kernel::Mat4* const mat = layoutClass->nodeMatrices2.get();
                const vec4f vf8 = load(&scratch[16]);
                vec4f acc = vmulabc_x(load(mat->m[0]), vf8);
                acc = vmaddabc_y(acc, load(mat->m[1]), vf8);
                acc = vmaddabc_z(acc, load(mat->m[2]), vf8);
                store(&scratch[16], vmaddbc_w(acc, load(mat->m[3]), vf8));
            }
            [[fallthrough]];
        case kColl:
        case kGl:
        case kGa: {
            static thread_local std::uintptr_t s_elemFrame = ::kernel::ps2mem::createPartition(sizeof(scratch), 0x10);
            std::memcpy(reinterpret_cast<void*>(s_elemFrame), scratch, sizeof(scratch));
            const uint32_t framePs2 = static_cast<uint32_t>(s_elemFrame & 0xffffffffu);
            const int32_t def =
                static_cast<int32_t>(ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(resourceB))->nodeRecs) +
                elemIdx * 12;
            const bool coll = (kase == kColl || kase == kCollRot);
            const bool gl = (kase == kGl || kase == kGlRot);
            int32_t made;
            if (coll)
                made = ::manager::AddCollMan(def, static_cast<int64_t>(framePs2),
                                             entryRec->param);  // 0x40283aec
            else if (gl)
                made = ::manager::AddGlLightMan(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(def)),
                                                reinterpret_cast<uint8_t*>(s_elemFrame));  // 0x40283bd4
            else
                made = ::manager::AddGaLightMan(def, static_cast<int32_t>(framePs2));  // 0x40283c4c
            slotRec->partObj = static_cast<uint32_t>(made);
            if (static_cast<int32_t>(static_cast<uint32_t>(layoutClass->hasGeometryPointer)) != 0) {
                uint8_t* const light = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(slotRec->partObj));
                if (light != nullptr) {
                    if (coll)
                        ::manager::ForceFogColFlagEnvelope(
                            reinterpret_cast<::manager::FogColClass*>(light));  // 0x40283b28
                    else if (gl)
                        ::manager::ForceGlobalLightFlagEnvelope(light);  // 0x40283c10
                    else
                        ::manager::ForceGameLightFlagEnvelope(light);  // 0x40283c88
                }
            }
            slotRec->childObj = 0;
            continue;
        }
        case kNone:
        default:
            // default / no-op kind. No child created. (Genuine in-tree skip path.)
            slotRec->childObj = 0;
            continue;
        }

        // common post-case node-add (0x400d3c90-0x400d3cb0): if child && *(animDef+0xA4) != 0,
        //   isysAddGroupWithLinkParam(child, *(animDef+0xA4)/group, 0, 0).
        if (child != 0) {
            int32_t grp = static_cast<int32_t>(animDefRec->childGroup);
            if (grp != 0) {
                ::manager::isysAddGroupWithLinkParam(child, grp, 0, 0);
            }
        }
        // store created child into the slot (0x400d3cd4 sw s7,0(v0)).
        slotRec->childObj = static_cast<uint32_t>(child);
    }

    // ===================== TAIL (0x400d3cd8-end) =====================
    if (effectScript != 0)
        ::manager::EntryScriptAnimationObjJudgeVolumeGroup(
            obj, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(effectScript)));  // 0x40283ce4
    ::manager::GlobalLightConsistencyWorkGrp();                                            // 0x40283cec

    // compact the cloth-owning children into geo+0x354 (0x400d3cf4-0x400d3d7c)
    {
        int32_t litCount = static_cast<int32_t>(geoCls->clothCount);
        if (litCount != 0) {
            int32_t outArr = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(partition)),
                                         static_cast<size_t>(litCount << 2), 4))));
            geoCls->clothWork = static_cast<uint32_t>(outArr);  // 0x400d3d10
            // The cursor starts at the new array: 0x400d3d20 `daddu s1,v0,zero`; the
            // `lw v0,200(s8)` before it is a blezl delay slot, nullified on this path.
            int32_t cursor = outArr;
            int32_t base338 = static_cast<int32_t>(geoCls->entryObjs);
            for (int32_t i = 0; i < elementCount; ++i) {
                int32_t c =
                    ps2ptr<::manager::ScriptAnimationChildEntry>(static_cast<uint32_t>(base338 + i * 8))->childObj;
                if (c == 0)
                    continue;  // 0x400d3d34 beql s0,zero -> skip
                ::manager::LayoutClass* lc =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(c)))));
                if (static_cast<int32_t>(lc->clothDefs.addr) != 0) {
                    *ps2ptr<uint32_t>(static_cast<uint32_t>(cursor)) =
                        static_cast<uint32_t>(c);  // 0x400d3d50 sw s0,0(s1)
                    cursor += 4;                   // 0x400d3d54 addiu s1,s1,4
                }
            }
        } else {
            geoCls->clothWork = 0;  // 0x400d3d78
        }
    }

    // 0x40283d7c..0x40283de4: *(animDef+0xB8) != 0 takes (int16)*(animClass+6), == 0 takes +4.
    const int32_t a3sel =
        static_cast<int32_t>(animDefRec->useAltPlayMode) != 0 ? animClassRec->altPlayMode : animClassRec->playMode;
    if (static_cast<int32_t>(animDefRec->playOnCreate) != 0 && a3sel != 1) {
        const int32_t hi = static_cast<int32_t>(animClassRec->defaultStartFrame);
        const int32_t frameArg = hi ? ((hi - static_cast<int32_t>(animClassRec->startFrames)) >> 2) : -1;
        ::manager::PlayScriptAnimationSequence(obj, static_cast<int32_t>(animDefRec->cleanupObj), frameArg,
                                               a3sel);  // 0x40283dcc
    } else {
        ::manager::releaseScriptAnimEntryObjs(static_cast<int32_t>(obj));
        ::manager::InitScriptAnimationObjAccessSwitchAllChildOff(static_cast<int32_t>(obj));
    }
}

namespace manager {
int32_t GetScriptLayoutObjWorkSize(int32_t p);  // 0x4028a5e8 (script_layout.h:180)
void InitChildGroupManagerObj(char* obj);       // 0x40269a58
extern int DldSysUndefSymbol;
void initScriptObj(uint8_t* obj, int* scriptDef, uint32_t partition);  // 0x4027fbb8
}

// InitScriptAnimationObjAccessSwitchAllChild; the port is script_animation_obj_access_switch_children.h.
extern "C" inline void InitScriptAnimationObjAccessSwitchAllChild(int64_t obj, int param);

namespace manager {
inline int32_t InitScriptLayoutObj(int32_t obj, int32_t setupData);   // 0x4028a530 (geometry/script_layout.h)
inline int32_t GetJudgeVolumeClassWorkSize(const uint32_t* bonePtr);  // 0x4026c800
}

namespace manager {
// Exact port of CreateScriptAnimationObj (RETAIL MANAGER 0x4028C0D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40283E20 -- work 0x390, judge pad 0x3F, the def's live-object cap and eviction, the child switch from layout class +0x1B8
// UPGRADED: mods -- CreateScriptAnimationObj is hookable
int64_t CreateScriptAnimationObj(uint64_t partition, int extraDataSize, uint64_t createParam) {
    AOM_MOD_HOOK(CreateScriptAnimationObj, partition, extraDataSize, createParam);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(::manager::DldSysUndefSymbol);
    const int32_t animDef = static_cast<int32_t>(createParam);
    const ::manager::ScriptAnimationObjCreateParam* const animDefRec =
        ps2ptr<const ::manager::ScriptAnimationObjCreateParam>(static_cast<uint32_t>(animDef));

    int32_t workSize = ::manager::GetScriptLayoutObjWorkSize(animDef);
    const uint32_t judgeRef = animDefRec->animDefSegElement +
                              static_cast<uint32_t>(offsetof(::manager::ScriptAnimationObjDef, judgeVolumeRef));
    int32_t judge = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(judgeRef);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(judgeRef - tag.back()) : 0u;
        if (base != 0 && base != undef)
            judge = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }
    if (judge != 0)
        workSize = workSize +
                   ::manager::GetJudgeVolumeClassWorkSize(
                       ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(judgeRef))) +
                   0x3f;

    const ::manager::AnimationDefClass* const animClass = ps2ptr<const ::manager::AnimationDefClass>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetAnimationDefClass(
            ::manager::initAnimDefSegOneElement(static_cast<int32_t>(animDefRec->animDefSegElement))))));
    const int32_t dataSize = extraDataSize + workSize + static_cast<int32_t>(animClass->elementCount) * 8 + 0x33;

    const int32_t obj =
        ::kernel::_isysCreateObj(static_cast<int32_t>(partition), ::kernel::kScriptAnimationObj, 0x390, dataSize,
                                 static_cast<int32_t>(::kernel::name_registry::handleOf(
                                     ::kernel::name_registry::fn::manager::scriptAnimationObjDestructor)),
                                 0x10);
    if (obj == 0)
        return 0;
    ::kernel::isysInitISYSLetterObj(obj);
    ::kernel::isysSetObjImmediateDeleteFunc(
        obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                 ::kernel::name_registry::fn::manager::scriptAnimationObjImmediateDelete))));

    // def+0x14: bits 0-3 cap the def's live objects, bits 4-7 count them. At the cap the
    // furthest-played object of the same def (largest +0x340, unsigned) is deleted first.
    const uint32_t def = animDefRec->animDefSegElement;
    uint32_t flags = ps2ptr<::manager::ScriptAnimationObjDef>(def)->segFlags;
    if ((flags & ::manager::kScriptAnimDefCapMask) != 0) {
        if ((flags & ::manager::kScriptAnimDefCapMask) ==
            ((flags >> ::manager::kScriptAnimDefLiveShift) & ::manager::kScriptAnimDefLiveMask)) {
            const int32_t group = ::info()->activeAnimGroup;
            uint32_t most = 0;
            int32_t victim = 0;
            int32_t last = 0;
            for (int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
                last = o;
                const ::manager::ScriptAnimationClass* const cls =
                    (ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(o))->type == ::kernel::kScriptAnimationObj)
                        ? &ps2ptr<::manager::ScriptAnimationObj>(static_cast<uint32_t>(o))->scriptAnimation20
                        : ps2ptr<::manager::ScriptAnimationClass>(0u);
                if (static_cast<uint32_t>(cls->animDefSegElement) == def) {
                    const uint32_t played = static_cast<uint32_t>(cls->playedFrames);
                    if (!(played < most)) {
                        most = played;
                        victim = o;
                    }
                }
            }
            if (last != 0)
                ::kernel::isysGroupForExit(last);
            ::kernel::isysRequestDeleteObj(victim);
            flags = ps2ptr<::manager::ScriptAnimationObjDef>(def)->segFlags;
        }
        ps2ptr<::manager::ScriptAnimationObjDef>(def)->segFlags =
            (flags & ~(::manager::kScriptAnimDefLiveMask << ::manager::kScriptAnimDefLiveShift)) |
            ((((flags >> ::manager::kScriptAnimDefLiveShift) & ::manager::kScriptAnimDefLiveMask) + 1u) &
             ::manager::kScriptAnimDefLiveMask)
                << ::manager::kScriptAnimDefLiveShift;
    }

    ::manager::InitScriptLayoutObj(obj, animDef);
    ::manager::InitChildGroupManagerObj(reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))));
    ::InitScriptAnimationObjChildren(createParam, static_cast<int64_t>(static_cast<uint32_t>(obj)), partition);
    const int8_t childSwitch = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->collisionEnable;
    ::InitScriptAnimationObjAccessSwitchAllChild(static_cast<int64_t>(static_cast<uint32_t>(obj)), childSwitch);
    return static_cast<int64_t>(static_cast<uint32_t>(obj));
}

// renderAnimDispatch (0x402784F8): the body is manager/animation/render_anim_dispatch.h, #included at the
// END of this TU (after every callee is visible).
}  // namespace manager
