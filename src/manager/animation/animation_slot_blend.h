#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"
#include "../character/character_class_struct.h"
// Body fragment included by animation.h inside its namespace+prelude; not standalone.

// Exact port of ResetAnimeFrameTableInfo (PREVIEW MANAGER 0x402e1a00):
// UPGRADED: mods -- ResetAnimeFrameTableInfo is hookable
//   Stores raw pointer resA at slot[0], resolves it through the KERNEL ISys linked-list
//   to get the data pointer at slot[1].  Same resolve for resB → slot[2]/slot[3].
//   slot layout: [0]=rawPtrA, [1]=resolvedA, [2]=rawPtrB, [3]=resolvedB
void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB) {
    AOM_MOD_HOOK(ResetAnimeFrameTableInfo, slot, resA, resB);
    extern int32_t DldSysUndefSymbol;
    slot[0] = resA;
    // Resolve resA through ISys packed-ref chain
    {
        int32_t resolved = 0;
        uint32_t* p = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(resA));
        if (resA != 0) {
            uint32_t off = *p & ::kernel::ps2mem::kBackRefOffsetMask;
            int32_t node = (off != 0) ? *reinterpret_cast<int32_t*>(reinterpret_cast<intptr_t>(p) - off) : 0;
            if (node != 0 && node != DldSysUndefSymbol)
                resolved =
                    static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(node))->dataAdrs) +
                    (*p >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                        static_cast<int32_t>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(node))
                                ->type->recordSize);
        }
        slot[1] = resolved;
    }
    slot[2] = resB;
    // Resolve resB through ISys packed-ref chain
    {
        int32_t resolved = 0;
        uint32_t* p = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(resB));
        if (resB != 0) {
            uint32_t off = *p & ::kernel::ps2mem::kBackRefOffsetMask;
            int32_t node = (off != 0) ? *reinterpret_cast<int32_t*>(reinterpret_cast<intptr_t>(p) - off) : 0;
            if (node != 0 && node != DldSysUndefSymbol)
                resolved =
                    static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(node))->dataAdrs) +
                    (*p >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                        static_cast<int32_t>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(node))
                                ->type->recordSize);
        }
        slot[3] = resolved;
    }
}

float GetMotionStretchRatio(int32_t motionPlusOffset);

// Exact port of InitAnimationClass (PREVIEW MANAGER 0x4023bb78):
// UPGRADED: mods -- InitAnimationClass is hookable
void InitAnimationClass(int32_t* animSlotPtr, int32_t nextRes) {
    AOM_MOD_HOOK(InitAnimationClass, animSlotPtr, nextRes);
    extern float GetMotionStretchRatio(int32_t motionPlusOffset);  // 0x40235020
    animSlotPtr[1] = 0;
    animSlotPtr[0] = nextRes;
    animSlotPtr[2] = 0;
    animSlotPtr[3] = 0;
    animSlotPtr[6] = 0;
    animSlotPtr[7] = 0x3f800000;  // 1.0f as int bits
    animSlotPtr[8] = 0;
    animSlotPtr[9] = 0;
    float totalFrames = 1.0f;
    if (nextRes != 0) {
        totalFrames = static_cast<float>(GetMotionStretchRatio(nextRes + 0x50));
    }
    // animSlotPtr[10] = totalFrames (the float stretch ratio), stored as float
    // bits via `swc1 f1,40(s0)` (reloc 0x4008bbd4) — NOT an (int) truncation.
    *reinterpret_cast<float*>(&animSlotPtr[10]) = totalFrames;
    // animSlotPtr[11] = 1.0 / totalFrames  (stored as float bits)
    *reinterpret_cast<float*>(&animSlotPtr[11]) = ::vu0::ps2_div(1.0f, totalFrames);
    ResetAnimeFrameTableInfo(animSlotPtr + 0xc, 0, 0);
}

// Exact port of ReleaseCharacterClassAddMotSyncAnim (PREVIEW MANAGER 0x402421e0):
// UPGRADED: mods -- ReleaseCharacterClassAddMotSyncAnim is hookable
// Not inline: link/bridges/charactrl_wire_bridge.cpp calls it from its own TU (sub_animation_slots.h).
void ReleaseCharacterClassAddMotSyncAnim(uint64_t slotHandle) {
    AOM_MOD_HOOK(ReleaseCharacterClassAddMotSyncAnim, slotHandle);
    int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(slotHandle));
    int32_t obj = 0;
    if (node != 0) {
        obj = node;  // 40092210 lw s1,0(s0): folded into the host iterator
        while (true) {
            ::kernel::isysRequestDeleteObj(obj);
            node = ::kernel::isysGroupForNext(node);
            if (node == 0)
                break;
            obj = node;  // 40092234
        }
    }
    if (obj != 0) {
        ::kernel::isysGroupForExit(obj);
    }
    // 4024225c `j isysDeleteGroupAllObj` (tail); a0 = s2 at 40242248 and nothing sets a1.
    ::kernel::isysDeleteGroupAllObj(static_cast<int32_t>(slotHandle));
}

int32_t GetMotionResourceOriginalFrames(int32_t motionDataPtr);

// Exact port of resolveAndCopyMotionSlot (RETAIL MANAGER 0x40253340)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024EAB8 -- returns the slot record; tracks the companion's mode in cc+0xD91
// UPGRADED: mods -- resolveAndCopyMotionSlot is hookable
inline int32_t resolveAndCopyMotionSlot(int32_t* animClassSlot, int32_t ccBaseRaw) {
    AOM_MOD_HOOK(resolveAndCopyMotionSlot, animClassSlot, ccBaseRaw);
    ::manager::CharacterClass* const ccBase =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccBaseRaw));
    extern int32_t findMotionSlotByKind(int32_t slotTableRef, int32_t kind, int32_t startIdx);
    extern int32_t GetMotionResourceOriginalFrames(int32_t motionDataPtr);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterClass* const cc = ccBase;
    ::manager::CharacterClass* const compCC = ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(cc->syncPartner)))));
    int32_t* const compSlot = reinterpret_cast<int32_t*>(&compCC->animation.curAnimation);

    int32_t startIdx = -1;
    const int32_t req = static_cast<int32_t>(cc->controlMode);
    if (req != 0)
        startIdx = ps2ptr<::manager::ControlModeDef>(static_cast<uint32_t>(req))->syncSlotKind;
    int32_t rec = 0;
    if (startIdx >= 0)
        rec = findMotionSlotByKind(cc->syncMotionListRef, compSlot[0], startIdx);

    animClassSlot[1] = animClassSlot[0];
    if (rec == 0) {
        animClassSlot[0] = 0;
    } else {
        const ::kernel::ps2mem::BackRef<void> tag =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(static_cast<uint32_t>(rec));
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(static_cast<uint32_t>(rec) - tag.back()) : 0u;
        int32_t resolved = 0;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolved = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
        animClassSlot[0] = resolved;
    }

    uint8_t& prevMode = *(reinterpret_cast<uint8_t*>(&cc->syncPartnerDemoMotionMode));
    if (prevMode == 1 && compCC->demoMotionMode == 0)
        animClassSlot[1] = animClassSlot[0];
    // Retail mixes widths: 0x40253420 `lw v0,4208(s3)` tests the word, 0x40253434 `lbu` copies its low byte.
    prevMode = *(reinterpret_cast<uint8_t*>(&compCC->demoMotionMode));

    float* const slotF = reinterpret_cast<float*>(animClassSlot);
    const float* const compF = reinterpret_cast<const float*>(compSlot);
    slotF[2] = compF[2];
    slotF[3] = compF[3];
    animClassSlot[8] = compSlot[8];
    slotF[6] = compF[6];

    if (animClassSlot[0] != 0) {
        const int32_t totalFrames = GetMotionResourceOriginalFrames(animClassSlot[0] + 0x50);
        if (ps2ptr<const ::manager::MotSyncDefSlot>(static_cast<uint32_t>(rec))->loop != 0) {
            const int32_t tMinus1 = totalFrames - 1;
            const float loopSpan = static_cast<float>(tMinus1);
            if (loopSpan < slotF[2])
                slotF[2] =
                    slotF[2] - static_cast<float>(tMinus1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(slotF[2], loopSpan)));
            if (loopSpan < slotF[3])
                slotF[3] =
                    slotF[3] - static_cast<float>(tMinus1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(slotF[3], loopSpan)));
        } else {
            const float frameCount = static_cast<float>(totalFrames);
            if (frameCount < slotF[2])
                slotF[2] = frameCount;
            if (frameCount < slotF[3])
                slotF[3] = frameCount;
            if (frameCount < slotF[6])
                slotF[6] = frameCount;
        }
    }
    return rec;
}

// Exact port of updateBlendOut (RETAIL MANAGER 0x40252828)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024DF70 -- character class offsets
// UPGRADED: mods -- updateBlendOut is hookable
inline void updateBlendOut(float speed, int32_t ccBase) {
    AOM_MOD_HOOK(updateBlendOut, speed, ccBase);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<uint32_t>(ccBase));
    int32_t& mode = cc->motionPlaySpeedRequest;
    if (mode == 0)
        return;
    if (cc->variablePlayback == 0) {
        mode = 0;
        return;
    }
    float& scalar = cc->animation.motionSpeed;
    const float lo = cc->motionMinimumSpeed;
    const float hi = cc->motionMaximumSpeed;
    const float rate = cc->variablePlaybackRate;
    if (mode == 1) {
        scalar = scalar + ::vu0::ps2_div((hi - lo) * speed, cc->variablePlaybackAccelGradient) * rate;
        if (hi < scalar)
            scalar = hi;
    } else if (mode == -1 || mode == -2) {
        const float len = mode == -1 ? cc->variablePlaybackGradient : cc->variablePlaybackBrakeGradient;
        scalar = scalar - ::vu0::ps2_div((hi - lo) * speed, len) * rate;
        if (scalar < lo)
            scalar = lo;
    }
    if (scalar <= cc->speedAtMaxThreshold)
        cc->speedAtMaxArmed = 1;
    if (cc->speedAtMinThreshold <= scalar)
        cc->speedAtMinArmed = 1;
    mode = 0;
}

// Exact port of setupAnimationSlot (RETAIL MANAGER 0x40256E88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40252448 -- character class offsets
// UPGRADED: online -- a colossus another machine controls plays that machine's motion and frame
// UPGRADED: mods -- setupAnimationSlot is hookable
inline void setupAnimationSlot(float speed, void* buf, uint64_t animRes) {
    AOM_MOD_HOOK(setupAnimationSlot, speed, buf, animRes);
    extern int32_t setupSingleAnimSlot(::manager::MotionChangeState * buf, ::manager::CharacterClass * animCC,
                                       const ::manager::AnimationClass* snapshot, int32_t animPtr);
    // setupCrossfadeAnimSlot takes a 5th GPR arg (matchKey in t0, the crossfade-entry match key
    // the caller also wrote to buf[0]) — disasm/Ghidra confirmed; see motion_setup_slot.h.
    extern int32_t setupCrossfadeAnimSlot(::manager::MotionChangeState * buf, ::manager::CharacterClass * animCC,
                                          const ::manager::AnimationClass* snapshot, int32_t animPtr,
                                          uint32_t matchVal);
    extern float GetMotionStretchRatio(int32_t motionPlusOffset);  // float-return (0x40235020); unused in this body

    uint64_t animCC = reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(animRes))));
    uint8_t* const charClassPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(animCC);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassPtr);
    int32_t* curAnimSlot = reinterpret_cast<int32_t*>(&charClass->animation.curAnimation);

    // Snapshot 8 x 8-byte slots: uStack_b0..uStack_78 (each = 2 x int32_t at cc+0x1c0..+0x1f8)
    int32_t snapshot[16];
    for (int i = 0; i < 16; i++)
        snapshot[i] = curAnimSlot[i];

    if (AOM_DBG_ON(DiagWalk)) {
        static int s_sas = 0;
        if (s_sas < 6) {
            ++s_sas;
            AOM_DBG_ERR("[setupslot] cc=0x%08x b90=%d b94=0x%08x cc+0x420=0x%08x cc+0x1c0=0x%08x\n",
                        (unsigned)reinterpret_cast<uintptr_t>(charClassPtr), (int)*&charClass->motionChangeRequest,
                        (unsigned)*&charClass->requestedMotion, (unsigned)*&charClass->lastRequestedMotion,
                        (unsigned)curAnimSlot[0]);
        }
    }
    int32_t curMotion;
    if (charClass->motionChangeRequest == 0) {
        charClass->lastRequestedMotion = 0;
        curMotion = curAnimSlot[0];
    } else {
        if (charClass->requestedMotion == charClass->lastRequestedMotion) {
            curMotion = curAnimSlot[0];
        } else {
            charClass->lastRequestedMotion = charClass->requestedMotion;
            reinterpret_cast<int32_t&>(charClass->lastRequestedMotionPlay) =
                snapshot[6];  // = (uStack_98 as int32) from uStack_a8 hi
            curMotion = curAnimSlot[0];
        }
    }

    // If no current anim, set loop-done flag = 1 in snapshot (uStack_90 lo word = 1)
    if (curMotion == 0) {
        snapshot[8] = 1;  // uStack_90 low = 1 (CONCAT44 pattern: uStack_90 = CONCAT44(uStack_90._4_4_, 1))
    } else {
        // Compute frame rate (same pattern as handleMainAnimationMode1)
        float loopScale = 1.0f;
        if (charClass->waterIn != 0 && charClass->waterIntrusion > ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(
                                                                       static_cast<std::uint32_t>(curMotion))
                                                                       ->waterDepthLimit) {
            loopScale =
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(curMotion))->waterSpeedScale;
        }
        float frameRate =
            static_cast<float>(
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(curMotion))->frameRate) *
            charClass->motionSpeedScale * charClass->animation.motionSpeed * charClass->motionPlaySpeedRatio *
            loopScale * charClass->animation.motionStretchRatio;
        charClass->motionFrameStep = frameRate * 0.03333333f;

        // Save prev frame: snapshot[2] hi = snapshot[2] lo (= uStack_a8 hi = curFrame)
        // This matches: uStack_a8 = CONCAT44(*(charClassPtr+0x1c8), (undefined4)uStack_a8)
        snapshot[3] = snapshot[2];  // prev = current (uStack_a8 lo → saved hi? Ghidra CONCAT44 pattern)

        // Advance frame
        int32_t loopDone = GetMotionFrame(frameRate, speed,
                                          reinterpret_cast<float*>(&snapshot[2]),  // curFrame (at snapshot+8)
                                          reinterpret_cast<float*>(&snapshot[6]),  // totalFrame (at snapshot+24)
                                          curMotion + 0x50);
        snapshot[8] = loopDone;  // uStack_90 low = loopDone (CONCAT44)
    }

    if (::gamecore::aom_netColossusShift(static_cast<uint32_t>(animRes),
                                         reinterpret_cast<::manager::AnimationClass*>(snapshot),
                                         reinterpret_cast<MotionChangeState*>(buf))) {
        for (int i = 0; i < 16; i++)
            curAnimSlot[i] = snapshot[i];
        charClass->motionChangeRequest = 0;
        return;
    }

    uint32_t hasCrossfade = 0;  // re-read crossfade count from cc+0xb94 count field
    {
        int8_t b90 = charClass->motionChangeRequest;
        hasCrossfade = static_cast<uint32_t>(b90 != 0);
    }

    MotionChangeState* const changeState = reinterpret_cast<MotionChangeState*>(buf);
    changeState->requestedMotion = 0;
    changeState->shiftFound = 0;
    int32_t origAnimPtr = snapshot[0];  // original animPtr (uStack_b0 lo word)

    if (hasCrossfade == 0) {
        setupSingleAnimSlot(changeState,
                            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(animCC)),
                            reinterpret_cast<const ::manager::AnimationClass*>(snapshot), origAnimPtr);
    } else {
        int32_t xfadeSlots[4];
        xfadeSlots[0] = charClass->requestedMotion;  // MCH_ID
        xfadeSlots[1] = charClass->requestedMotionParam;
        xfadeSlots[2] = 0;
        xfadeSlots[3] = 0;

        bool anyApplied = false;
        int32_t iVar11b = 0;
        int32_t* xfadeCursor = xfadeSlots;
        while (true) {
            int32_t slotParam = xfadeCursor[1];
            xfadeCursor += 2;
            changeState->requestedMotion = xfadeSlots[0];
            changeState->controlMode = static_cast<uint32_t>(slotParam);
            // 5th arg (t0) = the match key the binary also wrote to buf[0] (= changeState->requestedMotion).
            int32_t setupResult = setupCrossfadeAnimSlot(
                changeState, ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(animCC)),
                reinterpret_cast<const ::manager::AnimationClass*>(snapshot), origAnimPtr,
                static_cast<uint32_t>(changeState->requestedMotion));
            iVar11b++;
            if (setupResult < 0)
                break;
            if (setupResult != 0)
                anyApplied = true;
            if (static_cast<int32_t>(hasCrossfade) <= iVar11b) {
                if (!anyApplied)
                    setupSingleAnimSlot(
                        changeState,
                        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(animCC)),
                        reinterpret_cast<const ::manager::AnimationClass*>(snapshot), origAnimPtr);
                break;
            }
            xfadeSlots[0] = *xfadeCursor;
        }
    }

    // Write snapshot back to animation class
    for (int i = 0; i < 16; i++)
        curAnimSlot[i] = snapshot[i];
    charClass->motionChangeRequest = 0;
}

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
void GetPlaneFittingVector(float* out, const float* a, const float* b);
void GetPlaneTopDir(float* outVec, const float* inputVec);
float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline void GetPlaneFittingVector(float* out, const float* a, const float* b);
inline void GetPlaneTopDir(float* outVec, const float* inputVec);
inline float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of updateBlendIn (RETAIL MANAGER 0x40252940)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024E088 -- rewritten with different control flow
// UPGRADED: mods -- updateBlendIn is hookable
inline void updateBlendIn(float speed, uint64_t ccBaseArg) {
    AOM_MOD_HOOK(updateBlendIn, speed, ccBaseArg);
    using namespace vu0;
    int32_t ccAddr = static_cast<int32_t>(ccBaseArg);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccAddr));

    extern float GetTargetLocalDir(uint8_t* output, const uint8_t* quat_in, const uint8_t* vec_in);
    extern float GetTurnYLimitAngleFromGlobalDir(void* out_quat, const float* in_quat, const float* global_dir,
                                                 float angle_limit);
    extern std::uint32_t MotRootDyn_XZFIT;

    const float* ZeroVector = ::ZeroVector;
    const float* YUnitVector = ::YUnitVector;
    const float* YUnitVectorInv = ::YUnitVectorInv;

    const float PI = __builtin_bit_cast(float, 0x40490fdau);
    const float C180 = __builtin_bit_cast(float, 0x43340000u);
    const float C32768 = __builtin_bit_cast(float, 0x47000000u);
    const float SMALL38 = __builtin_bit_cast(float, 0x38000000u);
    const float THR_NEG = __builtin_bit_cast(float, 0xbf733333u);
    const float THR_POS = __builtin_bit_cast(float, 0x3f733333u);
    const float EPS = __builtin_bit_cast(float, 0x3a83126eu);
    const float NEG_EPS = __builtin_bit_cast(float, 0xba83126eu);
    const float DIV_COEF = __builtin_bit_cast(float, 0x3c8efa35u);
    const float MYSTERY = __builtin_bit_cast(float, 0x3c23d70au);
    const float RAD2DEG = __builtin_bit_cast(float, 0x42652ee0u);

    float f20 = speed;
    int32_t curMotionKind = (static_cast<int32_t>(cc->animation.curAnimation.addr));

    int32_t hasGeoPtr, rootQuatAddr, rotLimit, dirRequestAddr, mode;
    uint32_t idx;
    float turnRate;
    bool toTurnStage, toDefaultStage, toClampStage, keepTurnLevel;

    // Every early exit returns to the turn-speed epilogue.
    [&]() {
        if (curMotionKind == 0) {
            return;
        }

        (reinterpret_cast<int32_t&>(cc->targetTurnSpeed)) = 0;
        hasGeoPtr = (cc->layout.hasGeometryPointer);
        rootQuatAddr = (static_cast<int32_t>(cc->layout.quatPtr.addr));
        rotLimit =
            (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotionKind))->rotationLimit);
        dirRequestAddr = ccAddr + offsetof(::manager::CharacterClass, requestedMotionDirection);

        if (rotLimit < 0) {
            int32_t mode2 = (cc->motionDirRequest);
            (reinterpret_cast<int32_t&>(cc->rotationLimit)) = 0;
            if (mode2 == 2) {
                return;
            }

            bool doTurn = false;
            if (mode2 == 1) {
                doTurn = true;
            } else if (mode2 == 3) {
                if (hasGeoPtr == 0) {
                    return;
                }
                const float* plane = GetGeometryPointerSurfacePlane(&cc->layout.geometryPointer);
                GetPlaneTopDir(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)), plane);
                float spOut[4];
                GetTargetLocalDir(reinterpret_cast<uint8_t*>(spOut),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(rootQuatAddr)),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(dirRequestAddr)));
                float localDirY = spOut[1];
                if (localDirY < 0.0f) {
                    if (localDirY < THR_NEG)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVector));
                } else {
                    if (THR_POS < localDirY)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVector));
                }
                doTurn = true;
            } else if (mode2 == 4) {
                if (hasGeoPtr == 0) {
                    return;
                }
                const float* plane = GetGeometryPointerSurfacePlane(&cc->layout.geometryPointer);
                GetPlaneTopDir(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)), plane);
                {
                    uint8_t* const p = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr));
                    store(p, vmulbc_xyz_x(load(p), vec4f{-1.0f, -1.0f, -1.0f, -1.0f}));
                }
                float spOut[4];
                GetTargetLocalDir(reinterpret_cast<uint8_t*>(spOut),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(rootQuatAddr)),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(dirRequestAddr)));
                float localDirY = spOut[1];
                if (localDirY < 0.0f) {
                    if (localDirY < THR_NEG)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVectorInv));
                } else {
                    if (THR_POS < localDirY)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVectorInv));
                }
                doTurn = true;
            } else {
                return;
            }

            if (doTurn) {
                float yawDeg =
                    GetTurnYAngleFromGlobalDir(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(rootQuatAddr)),
                                               ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)));
                const uint32_t yawFixed = static_cast<uint32_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(yawDeg, C32768), C180)))
                                          << 16;
                const int32_t negAngle = static_cast<int32_t>(0u - yawFixed) >> 16;
                const int32_t angle16 = static_cast<int32_t>(yawFixed) >> 16;
                int32_t quatAddr = (static_cast<int32_t>(cc->layout.quatPtr.addr));
                float quatBuf[4];
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatBuf, static_cast<int16_t>(negAngle),
                                                                     YUnitVector);
                float prodBuf[4];
                store(prodBuf,
                      quat_mul(load(quatBuf), load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(quatAddr)))));
                SetLayoutClassRootQuaternion(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ccAddr)), prodBuf);
                if ((cc->motRootDyn) == static_cast<int32_t>(MotRootDyn_XZFIT)) {
                    const float yawRad = ps2_fmul(ps2_fmul(static_cast<float>(angle16), PI), SMALL38);
                    ::kernel::iosGetRotYVector(&cc->motionInterpRootOfs[0], &cc->motionInterpRootOfs[0], yawRad);
                }
                (cc->motionDirRequest) = 0;
            }
            return;
        }

        {
            float speedScale;
            if ((cc->waterIn) != 0) {
                float waterIntrusion = (cc->waterIntrusion);
                float waterDepthLimit =
                    (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotionKind))
                         ->waterDepthLimit);
                speedScale =
                    (waterDepthLimit < waterIntrusion)
                        ? (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotionKind))
                               ->waterSpeedScale)
                        : 1.0f;
            } else {
                speedScale = 1.0f;
            }
            turnRate = static_cast<float>(rotLimit) * speedScale;
        }

        mode = (cc->motionDirRequest);
        idx = static_cast<uint32_t>(mode - 1);

        toTurnStage = false;
        toDefaultStage = false;
        toClampStage = false;
        keepTurnLevel = false;

        if (idx >= 5u) {
            toDefaultStage = true;
        } else {
            switch (idx) {
            case 0:
                toTurnStage = true;
                break;
            case 1:
                toDefaultStage = true;
                keepTurnLevel = true;
                break;
            case 2: {
                if (hasGeoPtr == 0) {
                    toClampStage = true;
                    break;
                }
                const float* plane = GetGeometryPointerSurfacePlane(&cc->layout.geometryPointer);
                GetPlaneTopDir(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)), plane);
                float spOut[4];
                GetTargetLocalDir(reinterpret_cast<uint8_t*>(spOut),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(rootQuatAddr)),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(dirRequestAddr)));
                float localDirY = spOut[1];
                if (localDirY < 0.0f) {
                    if (localDirY < THR_NEG)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVector));
                } else {
                    if (THR_POS < localDirY)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVector));
                }
                toTurnStage = true;
                break;
            }
            case 3: {
                if (hasGeoPtr == 0) {
                    toClampStage = true;
                    break;
                }
                const float* plane = GetGeometryPointerSurfacePlane(&cc->layout.geometryPointer);
                GetPlaneTopDir(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)), plane);
                float spOut[4];
                GetTargetLocalDir(reinterpret_cast<uint8_t*>(spOut),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(rootQuatAddr)),
                                  reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(dirRequestAddr)));
                float localDirY = spOut[1];
                if (localDirY < 0.0f) {
                    if (localDirY < THR_NEG)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVectorInv));
                } else {
                    if (THR_POS < localDirY)
                        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)),
                              load(YUnitVectorInv));
                }
                {
                    uint8_t* const p = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr));
                    store(p, vmulbc_xyz_x(load(p), vec4f{-1.0f, -1.0f, -1.0f, -1.0f}));
                }
                toTurnStage = true;
                break;
            }
            case 4: {
                if (hasGeoPtr == 0) {
                    toClampStage = true;
                    break;
                }
                const float* plane = GetGeometryPointerSurfacePlane(&cc->layout.geometryPointer);
                store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)), load(ZeroVector));
                (*::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr + 4))) =
                    (*::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr + 4))) +
                    __builtin_bit_cast(float, 0xc16b3332u);
                {
                    vec4f vf5 = load(cc->layout.geoDynamics->relativeWind);
                    vec4f one = {1.0f, 1.0f, 1.0f, 1.0f};
                    vf5 = vmulbc_xyz_x(vf5, one);
                    vec4f cur = load(reinterpret_cast<const void*>(static_cast<uintptr_t>(dirRequestAddr)));
                    cur = vadd_xyz(cur, vf5);
                    store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr)), cur);
                }
                GetPlaneFittingVector(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)), plane,
                                      ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)));
                {
                    uint8_t* const p = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dirRequestAddr));
                    vec4f vf5 = load(p);
                    const vec4f vf7 = vmul(vf5, vf5);
                    vf5 = vmulq(vf5, vrsqrt(1.0f, vf7.x + vf7.y + vf7.z));
                    store(p, vmulbc_xyz_x(vf5, vec4f{-1.0f, -1.0f, -1.0f, -1.0f}));
                }
                toTurnStage = true;
                break;
            }
            }
        }

        if (toTurnStage) {
            float turnLimit = turnRate * f20;
            turnLimit = ps2_fmul(turnLimit, DIV_COEF);
            float spQuat[4];
            float ret = GetTurnYLimitAngleFromGlobalDir(
                reinterpret_cast<void*>(spQuat), ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(rootQuatAddr)),
                ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dirRequestAddr)), turnLimit);
            float turnAngle = -ret;
            float prevLimit = (cc->rotationLimit);
            float rotInterpTime = (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotionKind))
                                       ->rotationInterpTime);
            bool cond = (rotInterpTime <= EPS);
            float targetLimit = ps2_fmul(ps2_div(turnAngle, f20), RAD2DEG);
            float result;
            if (cond) {
                result = targetLimit;
            } else {
                float interpRatio = ps2_div(f20, rotInterpTime);
                if (!(interpRatio <= 1.0f))
                    interpRatio = 1.0f;
                float prod = targetLimit * interpRatio;
                float fsub = 1.0f - interpRatio;
                float prev = prevLimit * fsub;
                result = prod + prev;
            }
            (cc->rotationLimit) = result;
            toClampStage = true;
        } else if (toDefaultStage) {
            if (!keepTurnLevel)
                (reinterpret_cast<int32_t&>(cc->requestedMotionTurnLevel)) = 0;
            float turnLevel = (cc->requestedMotionTurnLevel);
            float rotInterpTime = (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotionKind))
                                       ->rotationInterpTime);
            float targetLimit = turnRate * turnLevel;
            float prevLimit = (cc->rotationLimit);
            bool cond = (rotInterpTime <= EPS);
            if (cond) {
                (cc->rotationLimit) = targetLimit;
            } else {
                float interpRatio = ps2_div(f20, rotInterpTime);
                if (!(interpRatio <= 1.0f))
                    interpRatio = 1.0f;
                float prod = targetLimit * interpRatio;
                float fsub = 1.0f - interpRatio;
                float prev = prevLimit * fsub;
                (cc->rotationLimit) = prod + prev;
            }
            toClampStage = true;
        }

        if (toClampStage) {
            float curLimit = (cc->rotationLimit);
            bool doRotY = false;
            float turnDeg = 0.0f;
            if (curLimit < 0.0f) {
                if (curLimit < NEG_EPS) {
                    turnDeg = ps2_fmul(curLimit, f20);
                    doRotY = true;
                }
            } else {
                if (EPS < curLimit) {
                    turnDeg = ps2_fmul(curLimit, f20);
                    doRotY = true;
                }
            }
            if (doRotY) {
                int32_t quatAddr = (static_cast<int32_t>(cc->layout.quatPtr.addr));
                const uint32_t yawFixed =
                    (0u - static_cast<uint32_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(turnDeg, C32768), C180)))) << 16;
                const int32_t negAngle = static_cast<int32_t>(0u - yawFixed) >> 16;
                const int32_t angle16 = static_cast<int32_t>(yawFixed) >> 16;
                float quatBuf[4];
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatBuf, static_cast<int16_t>(negAngle),
                                                                     YUnitVector);
                float prodBuf[4];
                store(prodBuf,
                      quat_mul(load(quatBuf), load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(quatAddr)))));
                SetLayoutClassRootQuaternion(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ccAddr)), prodBuf);
                if ((cc->motRootDyn) == static_cast<int32_t>(MotRootDyn_XZFIT)) {
                    const float yawRad = ps2_fmul(ps2_fmul(static_cast<float>(angle16), PI), SMALL38);
                    ::kernel::iosGetRotYVector(&cc->motionInterpRootOfs[0], &cc->motionInterpRootOfs[0], yawRad);
                }
                float r = ps2_fmul((cc->rotationLimit), DIV_COEF);
                r = ps2_fmul(r, (cc->relativeSpeed));
                r = ps2_fmul(r, MYSTERY);
                r = ps2_fmul(r, (cc->turnSpeedScale));
                (cc->targetTurnSpeed) = r;
            } else {
            }
        }
    }();

    {
        float turnInterpTime = (cc->turnSpeedInterpTime);
        float newTurnSpeed;
        (cc->motionDirRequest) = 0;
        if (turnInterpTime < f20) {
            newTurnSpeed = (cc->targetTurnSpeed);
        } else {
            float ratio = ps2_div(f20, turnInterpTime);
            float inv = 1.0f - ratio;
            float cur = (cc->turnSpeed);
            float tgt = (cc->targetTurnSpeed);
            newTurnSpeed = cur * inv + tgt * ratio;
        }
        (cc->turnSpeed) = newTurnSpeed;
    }
}

// boot-linked MotRootDyn IDs
extern std::uint32_t MotRootDyn_DIRECTPLAY;          // sym 2590
extern std::uint32_t MotRootDyn_FREEFALL;            // sym 1962
extern std::uint32_t MotRootDyn_FREEFALL_FORCESTOP;  // sym 2520
extern std::uint32_t MotRootDyn_MODECHANGE;          // sym 953

// deferred-callback globals armed by startMotionTransition (defined in link_globals.cpp).
// Declared here (before the function bodies that use them) at namespace scope w/ C linkage.
extern "C" int32_t motionExecCallback;     // fn-ptr slot at 0x403105b4
extern "C" int32_t motionExecCallbackArg;  // arg slot at 0x403105b8

inline void EnableCharacterObjMotionRootRotDynamics(int32_t charObj);

// Exact port of applyMotionTurnToRootQuaternion (RETAIL MANAGER 0x40254480)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024F9F8 -- character class offsets
// UPGRADED: mods -- applyMotionTurnToRootQuaternion is hookable
inline void applyMotionTurnToRootQuaternion(uint64_t charId, uint32_t* motionRef) {
    AOM_MOD_HOOK(applyMotionTurnToRootQuaternion, charId, motionRef);
    using namespace vu0;
    extern int32_t DldSysUndefSymbol;
    extern uint8_t GetRootRotStatus(float thresh, float* out, const float* quat);  // GetRootRotStatus

    uint32_t turnRec = 0;
    {
        using ::kernel::ps2mem::ps2ptr;
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(motionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            turnRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (turnRec == 0)
        return;
    int32_t* q4 = ::kernel::ps2mem::ps2ptr<int32_t>(turnRec);

    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
    float* desc = reinterpret_cast<float*>(q4);
    // SetQuaternionByAxisRotate(out=auStack_70, ax=desc0, ay=desc1, az=desc2,
    //   angle = (short)( (int)((desc3 * 32768)/180) * 0.0333.. ) ) — fixed-point yaw.
    float yawDeg = desc[3];
    const int16_t angle = static_cast<int16_t>(ps2_cvt_w_s(
        ps2_fmul(static_cast<float>(static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(yawDeg, 32768.0f), 180.0f)))),
                 0x1.11111p-5f)));  // 4024faa4..faf4; 0x3D088888
    float qAxis[4];
    ::kernel::SetQuaternionByAxisRotate(qAxis, desc[0], desc[1], desc[2], angle);  // jal 0x4000f8b8

    float* rootQ = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cc->layout.quatPtr.addr));
    float prod[4];
    store(prod, quat_mul(load(qAxis), load(rootQ)));

    vec4f rootQuatConj = vmulbc_xyz_x(load(rootQ), vsubbc_w(VF00, VF00));  // 4024fb48/4c
    float prod2[4];
    // auStack_80
    store(prod2, quat_mul(load(reinterpret_cast<float*>(&rootQuatConj)), load(prod)));

    float result[4];
    std::memcpy(result, prod2, 16);
    if (cc->rootRotDynamicsEnable != 0) {
        ::manager::GeoDynamics* const node = cc->layout.geoDynamics.get();
        float axAngleF = node->groundRotSpeed[0];
        const int16_t groundAngle = static_cast<int16_t>(ps2_cvt_w_s(ps2_fmul(
            static_cast<float>(static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(axAngleF, 32768.0f), 3.1415925f)))),
            0x1.11111p-5f)));  // 4024fbb0..fbdc
        float qAx2[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(qAx2, groundAngle, node->groundRotAxis);
        store(result, quat_mul(load(result), load(qAx2)));
    }
    uint8_t status = GetRootRotStatus(30.0f /*0x41f00000*/, &cc->rootRotStatus.axis[0], result);
    cc->rootRotStatusValid = status;
    EnableCharacterObjMotionRootRotDynamics(static_cast<int32_t>(charId));  // 0x4025ED08
}
