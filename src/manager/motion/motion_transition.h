#include "../../debug/debug_hooks_backend.h"
#include "../character/character_class_struct.h"

// Callees declared at NAMESPACE scope:
// a block-scope copy binds to the GLOBAL namespace unless the name is already visible in
// manager:: (MSVC, commit 9516517ed).  This fragment is included inside `namespace manager`.
extern "C" void aomcc_motion_execCallback(uint32_t ps2CodeWord, uint64_t a0, int32_t a1);    // link_bridges.h
inline void InitScriptControlButtonCallBack(uint8_t* out);                                   // 0x4024d078
inline int32_t CallMotShiftCallBackElemLeaveFunc(const int32_t*, int32_t, int32_t);          // 0x402439b8
inline int32_t CallMotShiftCallBackElemEntryFunc(const int32_t*, int32_t, int64_t);          // 0x40243a28
inline void ReleaseCharacterClassMotSyncAnimForceDeleteGroupWithMotChange(char* cc);         // 0x40242138
inline void ReleaseCharacterClassMotSyncAnim(char* characterClass);                          // 0x40240478
inline void forceAcceptMotionControlChange(::manager::CharacterClass* cc, int32_t newCtrl);  // 0x4024d250
inline int32_t ForceAcceptMotion(float dt, uint8_t* cc, int32_t res);
inline void ChangeCharacterObjCollisionEnableFlag(int64_t obj, int64_t flag);                             // 0x40242d60
void SetCharacterObjDemoCutFinishFlag(int32_t obj, int32_t flag);                                         // 0x402535b8
inline void charrootdyn_getCompleteFittingYQFromYDir(float* out, const void* unused, const float* ydir);  // 0x4025ce68
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);                               // 0x4026f968
inline int32_t GetMotionResourceFrames(int32_t motionPtr);                                                // 0x40237528
void* getAnimObjResource(uint32_t* chainPtr);                                                             // 0x40238418
void getMotionFloatFrameWithLimitCaribration(int32_t a, int32_t b, int32_t c,
                                             int32_t d);  // getMotionFloatFrameWithLimitCaribration 0x402384b8
void GetMotionFloatFrameWithLimitCaribration(int32_t a, int32_t b, int32_t c,
                                             int32_t d);  // GetMotionFloatFrameWithLimitCaribration 0x40237640
inline int GetScalableTurnQuaternionArray(float* quatBuf, uint8_t* arrayData, void* resRef, uint32_t count, float frame,
                                          float scale);  // 0x40242840
inline void GetCharacterClassBaseQ(float* outQ, const float* motionNodes,
                                   const ::manager::CharacterClass* charClass);                      // 0x40241c08
inline void GetMotionFloatFrame(uint32_t out, uint32_t motionRes, uint32_t chainData, float frame);  // 0x40236158
inline void getMotionFloatFrame(uint8_t* out, void* resource, uint32_t boneCount, float frame);      // 0x402384f8
inline void GetCharacterClassMotionFrontDirection(float* out, int32_t cc);                           // 0x40241e00
void SetGeometryPointerNodePosState(::manager::GeometryPointer*, int32_t, int32_t, void*, void*);    // 0x402acb68
void* CreateScriptAnimationSequence(uint8_t* seqParams);                                             // 0x40283f88
inline void SetScariptAnimationObjMotSyncSlotId(int objPtr, int slotId);                             // 0x40289148
int32_t PlayScriptAnimationSequence(int32_t, int32_t, int32_t, int32_t);                             // 0x40281240
inline void SetScriptAnimationObjChildEntryGroup(int objPtr, int group);                             // 0x40287ef8
inline int ExecMotionSyncAnimation(void*, void*, float, float);                                      // 0x402879d8
inline void EntryScriptAnimationObjJudgeVolumeGroup(int32_t obj, uint8_t* volumeGroup);              // 0x40288ed8
inline void character_motchange_adjustrootrot(float frame, uint8_t* cc, int32_t nextMotion, int32_t curMotion,
                                              const float* baseQ);

// Exact port of startMotionTransition (RETAIL MANAGER 0x402565E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40251578 -- one time step; the root fix-up is character_motchange_adjustrootrot
// UPGRADED: mods -- startMotionTransition is hookable
inline int32_t startMotionTransition(float dt, int32_t* desc, uint64_t obj) {
    AOM_MOD_HOOK(startMotionTransition, dt, desc, obj);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto resolveRef = [undef](uint32_t ref) -> int32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    };
    const MotionChangeState* const state = reinterpret_cast<const MotionChangeState*>(desc);

    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    const uint32_t ccw = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cc));
    const int32_t next = static_cast<int32_t>(state->nextMotion);
    int32_t* const slot = reinterpret_cast<int32_t*>(&ccObj->animation.curAnimation);
    float* const slotF = reinterpret_cast<float*>(slot);
    ::manager::ScriptControlButtonCallBack* const live = &ccObj->scriptControlButton;
    const ::manager::ScriptControlButtonCallBack* const staged = &ccObj->stagedScriptControlButton;
    const int32_t cur = slot[0];
    const int32_t nextRes = next + 0x50;
    const bool same = next == cur;
    const float blend = reinterpret_cast<const float&>(state->interpFrames);

    if (live->statusBit >= 0) {
        if (live->leaveFunc != 0)
            aomcc_motion_execCallback(live->leaveFunc, live->leaveArg, 0);
        InitScriptControlButtonCallBack(reinterpret_cast<uint8_t*>(live));
    }
    if (staged->statusBit < 0) {
        live->statusBit = -1;
    } else if (static_cast<int32_t>(state->shiftKind) == state->requestedMotion) {
        std::memcpy(live, staged, sizeof(*live));
        if (live->enterFunc != 0)
            aomcc_motion_execCallback(live->enterFunc, live->enterArg, 0);
    } else {
        if (staged->cancelFunc != 0)
            aomcc_motion_execCallback(staged->cancelFunc, static_cast<uint32_t>(staged->cancelArg), 0);
        live->statusBit = -1;
    }

    if (!same) {
        for (int k = 0; k <= 1; ++k) {
            const uint32_t fn = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(cur))->leaveCode[k];
            if (fn != 0)
                aomcc_motion_execCallback(fn, obj, 0);
        }
        CallMotShiftCallBackElemLeaveFunc(&ccObj->motShiftCallBackMaxEntry, cur, static_cast<int32_t>(obj));
    }
    slotF[2] = state->shiftFrame;

    const float step = dt - state->shiftTime;
    const uint32_t kMinStepBits = 0x3c888888u;  // 40256764 lui/ori, just under 1/60
    float kMinStep;
    std::memcpy(&kMinStep, &kMinStepBits, 4);
    if (kMinStep < step && !same) {
        const float invStep = ::vu0::ps2_div(1.0f, step);
        int32_t member = ::kernel::isysGroupForFirst(
            static_cast<int32_t>(ccw + static_cast<int>(offsetof(::manager::CharacterClass, motSyncAnimGroup))));
        int32_t last = 0;
        while (member != 0) {
            last = member;
            ExecMotionSyncAnimation(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(member))),
                                    nullptr, step, invStep);
            member = ::kernel::isysGroupForNext(member);
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
    }
    if (same)
        ReleaseCharacterClassMotSyncAnimForceDeleteGroupWithMotChange(
            reinterpret_cast<char*>(static_cast<uintptr_t>(obj)));
    else
        ReleaseCharacterClassMotSyncAnim(reinterpret_cast<char*>(static_cast<uintptr_t>(obj)));

    const float prevFrame = slotF[3];
    slot[1] = cur;
    ccObj->animation.shiftPastAnimationFrame = prevFrame;
    ccObj->animation.shiftAnimationFrame = state->shiftFrame;
    if (state->shiftKind != 0)
        forceAcceptMotionControlChange(ccObj, static_cast<int32_t>(state->controlMode));
    ForceAcceptMotion(blend, cc, next);

    const int32_t nextKind = resolveRef(static_cast<uint32_t>(next) + 8u);
    const int32_t curKind = resolveRef(static_cast<uint32_t>(cur) + 8u);
    if (curKind != nextKind) {
        if (nextKind == static_cast<int32_t>(MotRootDyn_DIRECTPLAY)) {
            ChangeCharacterObjCollisionEnableFlag(static_cast<int64_t>(obj), 0);
            SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(obj), 1);
        } else {
            ChangeCharacterObjCollisionEnableFlag(static_cast<int64_t>(obj), 1);
        }
        if (curKind == static_cast<int32_t>(MotRootDyn_DIRECTPLAY))
            SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(obj), 1);
    }
    const bool nextFall = nextKind == static_cast<int32_t>(MotRootDyn_FREEFALL) ||
                          nextKind == static_cast<int32_t>(MotRootDyn_FREEFALL_FORCESTOP);
    const bool curFall = curKind == static_cast<int32_t>(MotRootDyn_FREEFALL) ||
                         curKind == static_cast<int32_t>(MotRootDyn_FREEFALL_FORCESTOP);

    // sp+0x00 base quaternion, sp+0x10 fitted root, sp+0x20 geometry block: 32-bit addressable.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x60, 0x40);
    float* const baseQ = reinterpret_cast<float*>(s_frame);
    float* const fitQ = reinterpret_cast<float*>(s_frame + 0x10);
    float* const geo = reinterpret_cast<float*>(s_frame + 0x20);
    float* const rootQ = ps2ptr<float>(ccObj->layout.quatPtr.addr);
    if (curFall) {
        std::memcpy(baseQ, ::IdentityQuaternion, 16);
        float prod[4];
        store(prod, quat_mul(load(baseQ), load(rootQ)));
        std::memcpy(rootQ, prod, 16);
        float* const rq = ps2ptr<float>(ccObj->layout.quatPtr.addr);
        const vec4f v = load(rq);
        store(rq, vmulq(v, vrsqrt(VF00.w, dot4(v, v))));
        SetLayoutClassRootQuaternion(cc, ps2ptr<float>(ccObj->layout.quatPtr.addr));
    } else if (nextFall && ccObj->fallRootFitEnable != 0) {
        charrootdyn_getCompleteFittingYQFromYDir(fitQ, ::YUnitVector, rootQ);
        const vec4f v = load(fitQ);
        store(fitQ, vmulq(v, vrsqrt(VF00.w, dot4(v, v))));
        ::kernel::DivQuaternion(baseQ, fitQ, ps2ptr<float>(ccObj->layout.quatPtr.addr));
        SetLayoutClassRootQuaternion(cc, fitQ);
    } else {
        store(baseQ, VF00);
    }

    motionExecCallback = 0;
    motionExecCallbackArg = 0;
    ccObj->inertiaRotInterpMode = 0;
    if (state->shiftCallback != 0)
        aomcc_motion_execCallback(state->shiftCallback, obj, static_cast<int32_t>(state->shiftCallbackArg));

    const float rate = state->shiftTime *
                       static_cast<float>(ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(next))->frameRate) *
                       ccObj->motionSpeedScale * slotF[7] * ccObj->motionPlaySpeedRatio * slotF[10];
    slotF[2] = rate;
    if (!same || state->shiftByFrame != 0)
        slotF[6] = rate;
    if (nextRes == 0) {
        slotF[2] = 0.0f;
        slot[3] = 0;
        slot[6] = 0;
    } else {
        const float frames = static_cast<float>(GetMotionResourceFrames(nextRes));
        if (frames < slotF[2])
            slotF[2] = frames;
    }
    slot[3] = 0;

    character_motchange_adjustrootrot(state->shiftFrame, cc, nextRes, cur, baseQ);
    if (!curFall && nextFall) {
        if (calcJumpTakeoffVelocity(
                1.0f, obj,
                ps2ptr<uint32_t>(static_cast<uint32_t>(next) +
                                 static_cast<uint32_t>(offsetof(::manager::MotionKind, jumpVelocityDef))),
                ps2ptr<uint32_t>(static_cast<uint32_t>(cur) +
                                 static_cast<uint32_t>(offsetof(::manager::MotionKind, takeoffVelocitySource)))) != 0)
            applyMotionTurnToRootQuaternion(
                obj, ps2ptr<uint32_t>(static_cast<uint32_t>(cur) +
                                      static_cast<uint32_t>(offsetof(::manager::MotionKind, rootTurn))));
        if (motionExecCallback != 0)
            aomcc_motion_execCallback(static_cast<uint32_t>(motionExecCallback), obj,
                                      static_cast<int32_t>(motionExecCallbackArg));
    }
    ccObj->slopeLimitEnable =
        static_cast<int8_t>((ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(next))->motionFlags >> 13) & 1u);

    if (!same) {
        for (int k = 0; k <= 4; ++k) {
            const uint32_t fn = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(next))->entryCode[k];
            if (fn != 0)
                aomcc_motion_execCallback(fn, obj, 0);
        }
        CallMotShiftCallBackElemEntryFunc(&ccObj->motShiftCallBackMaxEntry, next, static_cast<int64_t>(obj));

        // IdentityQuaternion and ZeroPoint, copied where a 32-bit word can point at them.
        static thread_local const uintptr_t s_idqZp = [] {
            const uintptr_t p = ::kernel::ps2mem::createPartition(0x20, 0x10);
            std::memcpy(reinterpret_cast<void*>(p), ::IdentityQuaternion, 16);
            std::memcpy(reinterpret_cast<void*>(p + 0x10), ::ZeroPoint, 16);
            return p;
        }();
        for (int k = 0; k <= 1; ++k) {
            const int32_t sub = resolveRef(static_cast<uint32_t>(next) + 0x54u + 4u * k);
            if (sub == 0)
                continue;
            ::manager::CharacterClass* const cc2 =
                ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
            SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(geo),
                                           static_cast<int32_t>(obj), -1, reinterpret_cast<void*>(s_idqZp),
                                           reinterpret_cast<void*>(s_idqZp + 0x10));
            int32_t def[11];
            def[0] = sub;
            def[1] = ::kernel::rootPtn;
            def[2] = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(geo)));
            def[3] = 0;
            def[4] = 0;
            def[5] = 0;
            def[6] = static_cast<int32_t>(obj);
            def[7] = cc2->animSequenceThreadEntry;
            def[8] = 0;
            def[9] = 0;
            def[10] = -1;
            const int32_t seq = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(def))));
            if (seq == 0)
                continue;
            SetScariptAnimationObjMotSyncSlotId(seq, -1);
            PlayScriptAnimationSequence(seq, 0, -1, 2);
            SetScriptAnimationObjChildEntryGroup(
                seq,
                static_cast<int32_t>(ccw + static_cast<int>(offsetof(::manager::CharacterClass, motSyncAnimGroup))));
            ExecMotionSyncAnimation(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(seq))),
                                    nullptr, dt, ::vu0::ps2_div(1.0f, dt));
            EntryScriptAnimationObjJudgeVolumeGroup(seq, cc2->judgeVolumeClass);
            ::kernel::isysAddGroupWithLinkParam(
                seq,
                static_cast<int32_t>(ccw + static_cast<int>(offsetof(::manager::CharacterClass, motSyncAnimGroup))), 0,
                0);
        }
    }

    if (resolveRef(static_cast<uint32_t>(next) + 8u) == static_cast<int32_t>(MotRootDyn_MODECHANGE))
        return 0;
    return nextRes != 0 ? 1 : 0;
}
