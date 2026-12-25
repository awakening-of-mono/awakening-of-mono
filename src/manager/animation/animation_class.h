// Exact port of GetObjectAnimationFloatFrame (RETAIL MANAGER 0x40236728)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40232A78 -- types 0x1E/0x1F go to interpAnimPosKeyframeQuat; a one-frame track wraps by its integer part; the lerps run unconditionally
// UPGRADED: mods -- GetObjectAnimationFloatFrame is hookable
inline uint64_t GetObjectAnimationFloatFrame(float curFrame, float prevFrame, ::manager::ObjectAnimationFrame* frame,
                                             const ::manager::AnimObjResource* res, int nodeIdx) {
    AOM_MOD_HOOK(GetObjectAnimationFloatFrame, curFrame, prevFrame, frame, res, nodeIdx);
    using ::vu0::ps2_cvt_w_s;
    const ::manager::AnimObjResourceNode* const rec = ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNode>(
        res->nodeRecs + static_cast<uint32_t>(nodeIdx) * 0xcu);
    const uint32_t type = rec->nodeType;
    frame->trackType = static_cast<int32_t>(type);
    const int data = static_cast<int>(rec->nodeData);
    const ::manager::AnimObjResourceNodeData* const db =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNodeData>(rec->nodeData);
    const short n = res->frameCount;

    // (s8)data[3] & 6 -> 2 / 1 / 3, else 0
    auto blendClass = [db]() -> uint32_t {
        const int c = static_cast<int8_t>(db->trackFlags) & 6;
        if (c == 4)
            return 2;
        if (c < 5)
            return c == 2 ? 1 : 0;
        return c == 6 ? 3 : 0;
    };
    auto wrapTime = [n](float t) -> float {
        if (static_cast<float>(n) < t) {
            int m;
            if (n == 1) {
                m = ps2_cvt_w_s(t);
            } else {
                const int nm1 = n - 1;
                m = nm1 * ps2_cvt_w_s(::vu0::ps2_div(t, static_cast<float>(nm1)));
            }
            t = t - static_cast<float>(m);
        }
        return t;
    };
    auto ptrOf = [](uint32_t a) -> void* { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(a)); };

    switch (type) {
    case ::manager::kAnimTrackLayoutObj:
        interpAnimKeyframe(curFrame, reinterpret_cast<uint32_t*>(frame->rotate),
                           reinterpret_cast<uint32_t*>(frame->translate), reinterpret_cast<uint32_t*>(frame->scale),
                           data, n);
        frame->layout.dissolve = 0.0f;
        frame->layout.billboard = static_cast<uint32_t>(static_cast<int8_t>(db->trackFlags) & 1);
        frame->layout.cameraAttachMode = blendClass();
        return 0;
    case ::manager::kAnimTrackParticle:
    case ::manager::kAnimTrackEffectParticle:
        ::decodeAnimPosQuatEvent(frame->translate, ptrOf(rec->nodeData), n, curFrame, prevFrame);
        frame->particle.parentFollowMode = blendClass();
        return 0;
    case ::manager::kAnimTrackDamage: {
        const float t = wrapTime(curFrame);
        const int idx = ps2_cvt_w_s(t);
        const float frac = t - static_cast<float>(idx);
        interpAnimVec3(frac, frame->translate, db->damage.translateFormat, ptrOf(db->translateKeys), idx, idx + 1);
        const int fmt = db->damage.sizeFormat;
        const uint32_t pos = db->rotateKeys;
        if (frac == 0.0f) {
            if (pos != 0)
                unpackPositionData(frame->damage.size, fmt, reinterpret_cast<float*>(ptrOf(pos)), idx);
            return 0;
        }
        // UNRECOVERABLE: with pos 0 the lerp reads unwritten sp+0/sp+16. CHOICE: store nothing.
        if (pos == 0)
            return 0;
        alignas(16) float a[4], b[4];
        unpackPositionData(a, fmt, reinterpret_cast<float*>(ptrOf(pos)), idx);
        unpackPositionData(b, fmt, reinterpret_cast<float*>(ptrOf(pos)), idx + 1);
        ::vu0::store(
            frame->damage.size,
            ::vu0::vmove_xyz(::vu0::load(b),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(b), ::vu0::qmtc2(frac)), ::vu0::load(a),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));
        return 0;
    }
    case ::manager::kAnimTrackWind:
        interpAnimQuatScale(curFrame, prevFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackLayoutObjDissolve: {
        interpAnimKeyframe(curFrame, reinterpret_cast<uint32_t*>(frame->rotate),
                           reinterpret_cast<uint32_t*>(frame->translate), reinterpret_cast<uint32_t*>(frame->scale),
                           data, n);
        const uint8_t* const dissolve = ::kernel::ps2mem::ps2ptr<uint8_t>(db->dissolveKeys);
        const float v = static_cast<float>(dissolve[ps2_cvt_w_s(curFrame)]) * __builtin_bit_cast(float, 0x3b808080u);
        frame->layout.dissolve = v;
        frame->layout.billboard = static_cast<uint32_t>(static_cast<int8_t>(db->trackFlags) & 1);
        frame->layout.cameraAttachMode = blendClass();
        return 0;
    }
    case ::manager::kAnimTrackLight:
    case ::manager::kAnimTrackGameLightFlag2:
    case ::manager::kAnimTrackGameLightFlag1:
        interpAnimQuatFormat6(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackCameraVibration:
        ::decodeAnimPosQuatEvent(frame->translate, ptrOf(rec->nodeData), n, curFrame, prevFrame);
        return 0;
    case ::manager::kAnimTrackLwsTrigger:
    case ::manager::kAnimTrackSubobjSprit:
        interpAnimQuatEventExt(curFrame, prevFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackDamageCylinder:
    case ::manager::kAnimTrackDamageBox:
    case ::manager::kAnimTrackSubobjRoot:
    case ::manager::kAnimTrackFogAnim:
    case ::manager::kAnimTrackGlobalLightInRangeBall:
    case ::manager::kAnimTrackGlobalLightInRangeBox:
    case ::manager::kAnimTrackFogColExtent:
    case ::manager::kAnimTrackCameraRegionSphere:
    case ::manager::kAnimTrackCameraRegionBox:
    case ::manager::kAnimTrackCameraRegionCylinder:
    case ::manager::kAnimTrackCameraRegionEllipsoid:
    case ::manager::kAnimTrackMotionNodeLayout:
        interpAnimKeyframeQuat(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackEffectSe: {
        const float t = wrapTime(curFrame);
        const int idx = ps2_cvt_w_s(t);
        const uint32_t w0 = db->effectSe.formats;
        void** const events = reinterpret_cast<void**>(
            ptrOf(rec->nodeData + static_cast<uint32_t>(offsetof(::manager::AnimObjResourceNodeData, rotateKeys))));
        interpAnimVec3(t - static_cast<float>(idx), frame->translate, static_cast<int>((w0 >> 4) & 0xffu),
                       ptrOf(db->translateKeys), idx, idx + 1);
        uint8_t* const flags = reinterpret_cast<uint8_t*>(frame->rotate);
        const int fmt = db->effectSe.eventFormat;
        if (prevFrame <= curFrame) {
            checkAnimationEventsInRange(curFrame, prevFrame, flags, fmt, events);
            return 0;
        }
        uint8_t wrapFlags[16];  // sp+32
        checkAnimationEventsInRange(static_cast<float>(n - 1), prevFrame, flags, fmt, events);
        checkAnimationEventsInRange(curFrame, 0.0f, wrapFlags, fmt, events);
        flags[1] = static_cast<uint8_t>(flags[1] | wrapFlags[1]);
        flags[0] = static_cast<uint8_t>(flags[0] | wrapFlags[0]);
        flags[2] = static_cast<uint8_t>(flags[2] | wrapFlags[0]);
        return 0;
    }
    case ::manager::kAnimTrackFogColBall:
    case ::manager::kAnimTrackFogColBox:
    case ::manager::kAnimTrackFogColBallFlag4:
    case ::manager::kAnimTrackFogColBoxFlag4:
    case ::manager::kAnimTrackFogColBallDirectional:
    case ::manager::kAnimTrackFogColBoxDirectional:
    case ::manager::kAnimTrackGlobalLightAmbient:
        interpAnimQuatBitfield(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackGlobalLightOutRange:
        interpAnimQuatWithOffset(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackGlobalLightDistant:
        interpAnimQuatDualFrame(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackWaterOnlyEffect:
        if (res->version < 0xb) {
            interpAnimQuatSmallFrames(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
            return 0xffffffffffffffffULL;
        }
        return interpAnimQuatWithEvents(curFrame, prevFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
    case ::manager::kAnimTrackWaterEnterEffect:
    case ::manager::kAnimTrackWaterLeaveEffect:
        interpAnimPosKeyframeQuat(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackClipGameLightDirectional:
    case ::manager::kAnimTrackClipGameLightFlag8:
    case ::manager::kAnimTrackClipGameLightFlag10:
        interpAnimQuatFormat21to23(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackMaskedTrs:
    case ::manager::kAnimTrackMaskedPose: {
        const int maskTbl = static_cast<int>(res->nodeTypes);
        const uint32_t mask = maskTbl == 0
                                  ? 0xffffffffu
                                  : *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(maskTbl + nodeIdx * 4));
        if (type == ::manager::kAnimTrackMaskedTrs) {
            interpAnimQuatWithMask(curFrame, prevFrame, reinterpret_cast<uint32_t*>(frame->translate), data, mask, n);
            return 0;
        }
        const float t = wrapTime(curFrame);
        const int idx = ps2_cvt_w_s(t);
        const float frac = t - static_cast<float>(idx);
        interpAnimVec3(frac, frame->translate, static_cast<int8_t>(db->maskedPose.translateFormat),
                       ptrOf(db->translateKeys), idx, idx + 1);
        const int qfmt = static_cast<int8_t>(db->maskedPose.quatFormat);
        const uint32_t qdata = db->rotateKeys;
        if (frac == 0.0f) {
            if (qdata != 0)
                decodeAnimKeyframeQuat(frame->rotate, qfmt, ptrOf(qdata), idx);
        } else if (qdata != 0) {
            // UNRECOVERABLE: with qdata 0 the lerp reads unwritten sp+48/sp+64. CHOICE: store nothing.
            alignas(16) float qa[4], qb[4];
            decodeAnimKeyframeQuat(qa, qfmt, ptrOf(qdata), idx);
            decodeAnimKeyframeQuat(qb, qfmt, ptrOf(qdata), idx + 1);
            ::vu0::store(frame->rotate,
                         ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                                          ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));
        }
        frame->maskedPose.unused_nodeMask = mask;
        return 0;
    }
    case ::manager::kAnimTrackDamageVolumeShape:
    case ::manager::kAnimTrackJudgeVolumeShape:
    case ::manager::kAnimTrackWindVolumeShape:
        interpAnimQuatBitfieldExt(curFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackParticleDissolve:
        interpAnimQuatWithEventExt(curFrame, prevFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        return 0;
    case ::manager::kAnimTrackWindBox:
        interpAnimQuatScale(curFrame, prevFrame, reinterpret_cast<uint32_t*>(frame->translate), data, n);
        frame->wind.boxExtent[0] = db->boxExtent[0];
        frame->wind.boxExtent[1] = db->boxExtent[1];
        frame->wind.boxExtent[3] = 1.0f;
        frame->wind.boxExtent[2] = db->boxExtent[2];
        return 0;
    default:
        return 0;
    }
}

// Exact port of GetObjectAnimationParentNodeId (PREVIEW MANAGER 0x402378d8):
// UPGRADED: mods -- GetObjectAnimationParentNodeId is hookable
inline int GetObjectAnimationParentNodeId(int animObjPtr, int nodeIndex) {
    AOM_MOD_HOOK(GetObjectAnimationParentNodeId, animObjPtr, nodeIndex);
    int parentTable = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(static_cast<std::uint32_t>(animObjPtr))->nodeTypes);
    if (parentTable == 0)
        return -1;
    return *::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(nodeIndex * 4 + parentTable));
}

// Exact port of MultiGlobalQuaternionToRootSkeleton (PREVIEW MANAGER 0x402389a0):
// UPGRADED: mods -- MultiGlobalQuaternionToRootSkeleton is hookable
inline void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat, int32_t skelInfo) {
    AOM_MOD_HOOK(MultiGlobalQuaternionToRootSkeleton, quatArray, globalQuat, skelInfo);
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::SkeletonRec* const skel = ps2ptr<const ::manager::SkeletonRec>(static_cast<uint32_t>(skelInfo));
    const int32_t nodeCount = skel->nodeCount;
    for (int i = 0; i < nodeCount; i++) {
        const int32_t parentIdx = ps2ptr<const ::manager::SkeletonNode>(skel->nodes)[i].parent;
        if (parentIdx == -1) {
            // Root bone — multiply: result = nodeQuat * globalQuat
            float* nq = quatArray + i * 4;
            float dot = globalQuat[0] * nq[0] + globalQuat[1] * nq[1] + globalQuat[2] * nq[2];
            float cx = nq[1] * globalQuat[2] - nq[2] * globalQuat[1];
            float cy = nq[2] * globalQuat[0] - nq[0] * globalQuat[2];
            float cz = nq[0] * globalQuat[1] - nq[1] * globalQuat[0];
            float rx = globalQuat[3] * nq[0] + nq[3] * globalQuat[0] + cx;
            float ry = globalQuat[3] * nq[1] + nq[3] * globalQuat[1] + cy;
            float rz = globalQuat[3] * nq[2] + nq[3] * globalQuat[2] + cz;
            float rw = globalQuat[3] * nq[3] - dot;
            nq[0] = rx;
            nq[1] = ry;
            nq[2] = rz;
            nq[3] = rw;
        }
    }
}

void* GetAnimObjResource(std::uint32_t refPtr);  // GetAnimObjResource

// Exact port of GetMorphAnimation (RETAIL MANAGER 0x4023D188)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402391B0 -- a one-frame motion wraps to the fraction instead of dividing by zero
// UPGRADED: mods -- GetMorphAnimation is hookable
// The resource comes from GetAnimObjResource, which follows a
// _BlendMotionDef node to its last motion; the result is read with no null test.
inline float GetMorphAnimation(float frame, const uint32_t* motionRes) {
    AOM_MOD_HOOK(GetMorphAnimation, frame, motionRes);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t hdr = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(GetAnimObjResource(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(motionRes)))));
    const ::manager::AnimObjResource* const resHdr = ps2ptr<const ::manager::AnimObjResource>(hdr);
    if (resHdr->version < 12)
        return 0.0f;
    if ((resHdr->flags & 2) == 0)
        return 0.0f;

    const int32_t count = resHdr->frameCount;  // 4023d1c4
    int32_t whole;
    if (count == 1) {                         // 4023d1c8 bne v0,v1(=1)
        whole = static_cast<int32_t>(frame);  // 4023d1d0 cvt.w.s / 4023d1d4 mfc1
    } else {
        const int32_t totalFrames = count - 1;  // 4023d1cc (delay slot)
        whole = totalFrames * static_cast<int32_t>(::vu0::ps2_div(frame, static_cast<float>(totalFrames)));
    }
    const uint32_t morphBytes = resHdr->morphWeights;  // 4023d214
    const float wrappedFrame = frame - static_cast<float>(whole);
    const int32_t iFrame = static_cast<int32_t>(wrappedFrame);
    const float frac = wrappedFrame - static_cast<float>(iFrame);

    constexpr float INV_255 = 0.0039215684f;  // 0x3B808080
    const float b1 = static_cast<float>(*ps2ptr<uint8_t>(morphBytes + static_cast<uint32_t>(iFrame) + 1u)) * INV_255;
    const float b0 = static_cast<float>(*ps2ptr<uint8_t>(morphBytes + static_cast<uint32_t>(iFrame))) * INV_255;
    return b1 * frac + b0 * (1.0f - frac);
}

// Exact port of InitAnimationData (PREVIEW MANAGER 0x4023A1D0)
// UPGRADED: mods -- InitAnimationData is hookable
inline void InitAnimationData() {
    AOM_MOD_HOOK(InitAnimationData);
}

// Exact port of GetAnimationClass (PREVIEW MANAGER 0x4023BA80):
// UPGRADED: mods -- GetAnimationClass is hookable
inline ::manager::AnimationClass* GetAnimationClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetAnimationClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(obj));
    const uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(o)->type;
    if (type == ::kernel::kScriptAnimationObj) {
        return &GetScriptAnimationClass(o)->animation2E0;
    }
    if (type == ::kernel::kScriptCharObj) {
        return &GetCharacterClass(o)->animation;
    }
    if (type == ::kernel::kScriptLwsOrientObj) {
        return &reinterpret_cast<::manager::ScriptLwsOrientObj*>(o)->scriptLwsOri20.character70.animation;
    }
    return nullptr;
}

// Exact port of GetAnimationClassObjectAnimation (PREVIEW MANAGER 0x4023bc88):
// UPGRADED: mods -- GetAnimationClassObjectAnimation is hookable
inline void GetAnimationClassObjectAnimation(void* out, const ::manager::AnimationClass* ac,
                                             const ::manager::AnimObjResource* resPtr, int index) {
    AOM_MOD_HOOK(GetAnimationClassObjectAnimation, out, ac, resPtr, index);
    float curFrame = ac->animationFrame;
    float pastFrame = ac->pastAnimationFrame;
    GetObjectAnimationFloatFrame(curFrame, pastFrame, reinterpret_cast<::manager::ObjectAnimationFrame*>(out), resPtr,
                                 index);
}

// Exact port of GetAnimationClassCurrentInfoDirectResource (PREVIEW MANAGER 0x4023bcc0)
// UPGRADED: mods -- GetAnimationClassCurrentInfoDirectResource is hookable
inline int GetAnimationClassCurrentInfoDirectResource(::manager::AnimationClass* ac, ::manager::AnimObjResource* resPtr,
                                                      float time, float speed) {
    AOM_MOD_HOOK(GetAnimationClassCurrentInfoDirectResource, ac, resPtr, time, speed);
    float timeScale = ac->motionSpeed;
    float scaledTime = time * timeScale;

    // Extract upper 12 bits from resource field
    uint32_t field = resPtr->stretchRatioBits;
    int upperBits = (int)(field >> 20);

    float divisor = 1.0f;
    if (upperBits != 0) {
        if (upperBits >= 0) {
            divisor = (float)upperBits;
        } else {
            // Handle negative: treat as unsigned via bit manipulation
            int halfVal = upperBits >> 1;
            int lowBit = upperBits & 1;
            int combined = halfVal | lowBit;
            float asFloat = (float)combined;
            divisor = asFloat + asFloat;
        }
        divisor *= 0.000244140625f;  // 1/4096, constant 0x3980 in hex
    }

    scaledTime *= divisor;

    int result = GetMotionFrameDirectResource(reinterpret_cast<uint8_t*>(&ac->animationFrame),
                                              reinterpret_cast<uint8_t*>(&ac->play), reinterpret_cast<uint8_t*>(resPtr),
                                              scaledTime, speed);
    ac->motionEnd = result;
    return result;
}

// Exact port of GetAnimationDefObjLeaveType (PREVIEW MANAGER 0x4023C328):
// UPGRADED: mods -- GetAnimationDefObjLeaveType is hookable
inline bool GetAnimationDefObjLeaveType(int leaveType) {
    AOM_MOD_HOOK(GetAnimationDefObjLeaveType, leaveType);
    return leaveType != 3;
}

// Exact port of GetAnimationDefClass (PREVIEW MANAGER 0x4023C338):
// UPGRADED: mods -- GetAnimationDefClass is hookable
inline AnimationDefClass* GetAnimationDefClass(int objPtr) {
    AOM_MOD_HOOK(GetAnimationDefClass, objPtr);
    const std::uint32_t o = static_cast<std::uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kAnimationDefObj
               ? &::kernel::ps2mem::ps2ptr<AnimationDefObj>(o)->animationDef1C
               : nullptr;
}

// Exact port of getAnimationDefByName (PREVIEW MANAGER 0x4023C358)
extern int32_t DldSysUndefSymbol;
inline int32_t* getAnimationDefByName(const uint32_t* h, const char* name) {
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h));
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);  // 4008c378
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const bool bound = base != 0 && base != static_cast<uint32_t>(::manager::DldSysUndefSymbol);
    const int32_t count = bound ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;  // 4008c3b4
    // 4008c3bc-4008c3f4 recomputes the same two tests and takes +0x10 instead of +0xc.
    uint32_t entry = bound ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs : 0u;  // 4008c3f4
    if (count == 0)
        return nullptr;                                        // 4008c408 -> 4008c434
    for (int32_t i = count - 1; i != -1; --i, entry += 116) {  // 4008c430
        if (std::strcmp(ps2ptr<const char>(*ps2ptr<uint32_t>(entry)), name) == 0)
            return reinterpret_cast<int32_t*>(static_cast<uintptr_t>(entry));  // 4008c3f8/3fc
    }
    return nullptr;
}

void buildAnimBindingTable(int32_t*, uint32_t*);

inline void buildAnimBindingTable(int32_t*, uint32_t*);
// Exact port of InitAnimationDefObj (PREVIEW MANAGER 0x4023c4e8):
// UPGRADED: mods -- InitAnimationDefObj is hookable
inline void InitAnimationDefObj(int32_t param1, int32_t param2, int32_t param3) {
    AOM_MOD_HOOK(InitAnimationDefObj, param1, param2, param3);
    buildAnimBindingTable(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param3)),    // a0 @4008c4f4
                          ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(param1)));  // a1 @4008c4fc
}

// Exact port of GetAnimationDefObjWorkSize (PREVIEW MANAGER 0x4023C510):
// UPGRADED: mods -- GetAnimationDefObjWorkSize is hookable
inline int GetAnimationDefObjWorkSize(int* objPtr) {
    AOM_MOD_HOOK(GetAnimationDefObjWorkSize, objPtr);
    const std::uint32_t resource =
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjModule>(static_cast<std::uint32_t>(*objPtr))->resource;
    return ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(resource)->nodeCount * 0xc + 0x33;
}

#include "../../debug/debug_hooks_backend.h"
#include "../character/anim_frame_accessors.h"
#include "../character/character_class_struct.h"
#include "skel_focus_def_struct.h"

// Forward declarations for inline functions defined later in this file.
// Required because GetMainAnimation calls them before their definitions.
inline int64_t handleMainAnimationMode0(int32_t charId, float dt);
inline int32_t handleMainAnimationMode1(int32_t charId, float dt);

// Exact port of GetMainAnimation (RETAIL MANAGER 0x40258C40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254058 -- one time step (f12), which preview passed in f13
// UPGRADED: mods -- GetMainAnimation is hookable
inline int GetMainAnimation(int charId, float dt) {
    AOM_MOD_HOOK(GetMainAnimation, charId, dt);
    if (dt == 0.0f)
        return 0;
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)));
    if (cc->animation.animationStopped == 0) {
        int64_t result = 0;
        const int animMode = cc->demoMotionMode;
        if (animMode == 0)
            result = handleMainAnimationMode0(charId, dt);
        else if (animMode == 1)
            result = handleMainAnimationMode1(charId, dt);
        if (result == 0)
            return 0;
        if (cc->motionShifted != '\0')
            ResetCharacterClassAnimeFrameTableInfo(cc);
    }
    if (GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId))) != nullptr)
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)));
    return 1;
}

// Exact port of initAnimationObjResource (PREVIEW MANAGER 0x4027e358):
// UPGRADED: mods -- initAnimationObjResource is hookable
inline int32_t initAnimationObjResource(const uint32_t* handle) {
    AOM_MOD_HOOK(initAnimationObjResource, handle);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle));
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t entry = 0;
    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
        entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    return entry != 0 ? static_cast<int32_t>(ps2ptr<::manager::AnimObjDef>(entry)->resourceObj) : 0;
}

// Exact port of GetSkeletonFocusNodeDirect (PREVIEW MANAGER 0x4027e4a8):
// UPGRADED: mods -- GetSkeletonFocusNodeDirect is hookable
inline int GetSkeletonFocusNodeDirect(int skeletonPtr) {
    AOM_MOD_HOOK(GetSkeletonFocusNodeDirect, skeletonPtr);
    if (skeletonPtr == 0)
        return -1;
    return ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(skeletonPtr))->focusNode;
}

// Exact port of skelSegDel (PREVIEW MANAGER 0x4027F050):
// UPGRADED: mods -- skelSegDel is hookable
inline void skelSegDel() {
    AOM_MOD_HOOK(skelSegDel);
    // Empty stub
}

void SetScriptAnimationObjAccessSwitch(int32_t obj, int32_t flag);

extern "C" void aomcc_anim_execSequenceCallback(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h

inline bool IsNonISysObjTypeRes(int32_t type);                             // 0x40288E30
inline int32_t delete_object_animation_camera_region(int32_t targetObj);   // 0x402DC750
void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB);  // 0x402E1A00
inline int32_t StartAnimationSubObjInfinitePart(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t,
                                                int32_t);                                   // 0x40280D50
inline void InitScriptAnimationObjAccessSwitchAllChildOff(int32_t obj);                     // 0x40280C40
extern "C" inline void InitScriptAnimationObjAccessSwitchAllChild(int64_t obj, int param);  // 0x40281060
extern int32_t DldSysUndefSymbol;

namespace execMotionSyncAnimInternal_re {
inline void scriptAnimFollowCollisionSurface(::manager::ScriptAnimationClass* wp, float dt);  // exec_motion_sync_anim.h
}
inline void SetGlobalLightAvailable(uint8_t* globalLight, int32_t available);  // lighting/ambient_from_ambdef.h
struct GameLightClass;
inline void SetGameLightAvailable(GameLightClass* gl, uint8_t value);  // lighting/game_light.h
extern "C" void finalDyncloseHandler(std::int32_t lwsObj, std::int32_t target, std::int32_t nodeSlot, float f12,
                                     float f13);  // particle/create_and_boot_particle_geodisp.h

inline void releaseScriptAnimEntryObjs(int32_t obj);  // delete_script_seg_obj.h

// Exact port of PlayScriptAnimationSequence (RETAIL MANAGER 0x40289508)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40281240 -- the release is releaseScriptAnimEntryObjs; started light entries are switched on; collision-surface follow at +0x365; the mode-3 callback runs last
int32_t PlayScriptAnimationSequence(int32_t animContext, int32_t cleanupObj, int32_t startFrame, int32_t mode) {
    using ::kernel::ps2mem::ps2ptr;
    // sp..sp+0x5F: GetObjectAnimationFloatFrame's output, handed to
    // StartAnimationSubObjInfinitePart as a 4-byte word (t2).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x60, 0x10);
    const int32_t spW = static_cast<int32_t>(static_cast<uint32_t>(s_frame));
    auto slotBase = [&]() -> uint32_t {
        return (ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(animContext))->type == ::kernel::kScriptAnimationObj)
                   ? static_cast<uint32_t>(animContext) + 0x20
                   : 0u;
    };

    releaseScriptAnimEntryObjs(animContext);

    const uint32_t base = slotBase();  // s5
    ::manager::ScriptAnimationClass* const cls = ps2ptr<::manager::ScriptAnimationClass>(base);
    const uint32_t anim = static_cast<uint32_t>(cls->animDefClass);  // sp+104
    const uint32_t motion = static_cast<uint32_t>(cls->resource);    // s1
    bool useSingleBone = false;
    if (ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(animContext)))))
            ->hasGeometryPointer == 0)
        useSingleBone = ps2ptr<::manager::AnimObjResource>(motion)->frameCount < 3;
    cls->useSingleBone = useSingleBone;
    cls->animUpdatedOnce = 0;
    if (mode == 1) {
        InitScriptAnimationObjAccessSwitchAllChildOff(animContext);
        return -1;
    }

    InitScriptAnimationObjAccessSwitchAllChild(static_cast<int64_t>(animContext), 1);
    cls->startFrame = static_cast<int8_t>(startFrame);
    cls->playMode = static_cast<int8_t>(mode);
    if (mode == 7) {
        if (startFrame >= 0) {
            float f = -1.0f;
            if (startFrame + 1 < ps2ptr<::manager::AnimationDefClass>(anim)->startFrameCount)
                f = *ps2ptr<float>(ps2ptr<::manager::AnimationDefClass>(anim)->startFrames +
                                   static_cast<uint32_t>(startFrame + 1) * 4);
            cls->animation2E0.animationFrame = f;
        } else {
            cls->animation2E0.animationFrame =
                static_cast<float>(ps2ptr<::manager::AnimObjResource>(motion)->frameCount - 1);
        }
        cls->animation2E0.pastAnimationFrame = cls->animation2E0.animationFrame;
    } else {
        float f = 0.0f;
        if (startFrame >= 0) {
            if (!(startFrame < ps2ptr<::manager::AnimationDefClass>(anim)->startFrameCount))
                return -2;
            // sll 24 / sra 22: the index is the start frame's low byte, sign-extended
            f = *ps2ptr<float>(ps2ptr<::manager::AnimationDefClass>(anim)->startFrames +
                               static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(startFrame)) * 4));
        }
        cls->animation2E0.pastAnimationFrame = f;
        cls->animation2E0.animationFrame = f;
    }

    // The packed reference at *(base+0x32C)+12.
    int32_t resolved = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(cls->animDefSegElement) +
                             static_cast<uint32_t>(offsetof(::manager::ScriptAnimationObjDef, eventTableRef));
        const uint32_t packed = *ps2ptr<uint32_t>(ref);
        const uint32_t off = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t cont = (off != 0) ? *ps2ptr<int32_t>(ref - off) : 0;
        if (cont != 0 && cont != DldSysUndefSymbol)
            resolved =
                static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(cont))->dataAdrs) +
                static_cast<int32_t>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                     ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(cont))->type->recordSize);
    }
    ResetAnimeFrameTableInfo(reinterpret_cast<int32_t*>(&cls->animation2E0.animeFrameTableInfo), resolved, 0);

    // Start each flagged entry's sub-object animation; light entries are switched on.
    {
        const uint32_t b = slotBase();  // s6
        ::manager::ScriptAnimationClass* const cls2 = ps2ptr<::manager::ScriptAnimationClass>(b);
        const uint32_t anim2 = static_cast<uint32_t>(cls2->animDefClass);
        short* const motion2 = ::kernel::ps2mem::ps2ptr<short>(static_cast<uint32_t>(cls2->resource));
        uint32_t slot = static_cast<uint32_t>(cls2->entryObjs);  // s3
        uint32_t entry = ps2ptr<::manager::AnimationDefClass>(anim2)->elements;
        int32_t i = 0;
        for (int32_t n = static_cast<int32_t>(ps2ptr<::manager::AnimationDefClass>(anim2)->elementCount) - 1; n != -1;
             --n, ++i, entry += 12, slot += 8) {
            if (ps2ptr<::manager::AnimationDefElement>(entry)->infinitePart != 0) {
                const int32_t subObj = ps2ptr<::manager::ScriptAnimationChildEntry>(slot)->childObj;
                const int32_t resource = ps2ptr<::manager::AnimationDefElement>(entry)->param;
                GetObjectAnimationFloatFrame(0.0f, 0.0f, reinterpret_cast<::manager::ObjectAnimationFrame*>(s_frame),
                                             reinterpret_cast<const ::manager::AnimObjResource*>(motion2), i);
                ps2ptr<::manager::ScriptAnimationChildEntry>(slot)->partObj = StartAnimationSubObjInfinitePart(
                    cls2->childEntryGroup, subObj, cleanupObj, animContext, 0,
                    ps2ptr<::manager::AnimationDefElement>(entry)->trackType, spW, resource);
            }
            const int32_t type = ps2ptr<::manager::AnimationDefElement>(entry)->trackType;
            const uint32_t objW = ps2ptr<::manager::ScriptAnimationChildEntry>(slot)->partObj;
            if (objW == 0)
                continue;
            if (type == ::manager::kAnimTrackGlobalLightOutRange)
                SetGlobalLightAvailable(ps2ptr<uint8_t>(objW), 1);
            else if (type == 27 || type == 28 || (type >= 33 && type <= 35))
                SetGameLightAvailable(reinterpret_cast<::manager::GameLightClass*>(ps2ptr<uint8_t>(objW)), 1);
        }
    }

    if (cls->followCollisionSurface != 0) {
        ::manager::execMotionSyncAnimInternal_re::scriptAnimFollowCollisionSurface(
            ps2ptr<::manager::ScriptAnimationClass>(base), 1.0f);
        finalDyncloseHandler(animContext, cleanupObj, static_cast<int32_t>(base), 0.0f, 1.0f);
    }

    if (mode == 3) {
        const int32_t callback =
            ps2ptr<::manager::ScriptAnimationObjDef>(ps2ptr<::manager::AnimationDefClass>(anim)->motionDef)
                ->sequenceStartFunc;
        if (callback != 0)
            aomcc_anim_execSequenceCallback(static_cast<uint32_t>(callback), animContext);
    }
    return 0;
}
