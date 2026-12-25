#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdlib>
#include <SDL.h>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "object_animation_frame_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../character/character_class_struct.h"
#include "../lighting/fog_col_man_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"

namespace manager {

// sel 7 callees: SetGeometryPointerNodePosState (0x402ACB68) and
// SequenceKickCameraVibration (0x402E1C50).
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec);
int32_t SequenceKickCameraVibration(int32_t vibId, int32_t geoPtr);

void updateObjectGeo(int32_t stackParam1, int32_t obj1, int32_t layoutIndexOrPtr, uint8_t* layoutBase, float deltaTime,
                     int32_t collisionLatch);
#ifndef GMNQPTC_DECL
#define GMNQPTC_DECL
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int nodeIdx, int32_t nameOrId,
                                         int flags);  // 0x40237548
#endif
// 0x40281940, 0x402E1ED0, 0x402B9178: sel 2 / sel 45.
inline void updateParticleGeo(int32_t arg1, int32_t arg2, int32_t arg3, uint8_t* layoutObjP, int32_t nodeIndex,
                              int32_t stateW, uint8_t* parentP, int32_t arg8, uint8_t* effectP, int32_t dispatchGate,
                              uint32_t geoCallback, uint32_t emitCallback);
inline uint32_t KickParticleGetResourceId(int particleHandle);
inline void updateWindGeo(int32_t windClass, int32_t obj, int32_t windFlags, uint8_t* windData, int32_t param5,
                          int32_t param6);  // 0x402824E8
inline int32_t updateDamageGeo(int32_t obj, int32_t targetObj, int32_t nodeIndex, uint8_t* geoData, int32_t damageFlags,
                               int32_t selector);  // 0x40284A70
inline int32_t placeLayoutOnCollisionSurface(int32_t workSlot, int32_t effectDef, int32_t collObj, int32_t child,
                                             int32_t owner, int32_t noDirectRay, float* pos, const float* quat,
                                             float* end,
                                             float rayLenSq);  // 0x402821B8
inline bool set_npe_blend_ratio_particle_emitter(float blendRatio, uint64_t param2, uint64_t emitterId);
inline void updateVolumeShapePQSGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t,
                                    void (*callbackFnPtr)(int32_t, int32_t));  // 0x40285CA8
// Global-light envelope leaves.
inline bool IsEnvelopeGlobalLightType(uint8_t* lightClass);                            // 0x40276200
inline bool IsEnvelopeDistantLightType(uint8_t* lightClass, const uint8_t* animData);  // 0x402764E0
inline void UpdateGlobalLightInRange(uint8_t* lightObj, const uint8_t* animData);      // 0x40276280
inline void UpdateGlobalLightOutRange(uint8_t* out, uint8_t* src);                     // 0x402762B0
inline void UpdateGlobalLightAmbient(uint8_t* lightObj, const uint8_t* animData);      // 0x40276390
inline void UpdateGlobalLightDistant(int32_t* lightArray, const uint8_t* animData);    // 0x402763F8
inline bool IsEnvelopeFogType(uint32_t flags_40);                                      // 0x4026B620
inline bool IsEnvelopeGameLightType(uint32_t flags_2c);                                // 0x40274BE0, same file
struct GameLightClass;
inline void UpdateGameLight(GameLightClass* gl,
                            const uint8_t* animData);                          // 0x40274BF8
inline void UpdateClipGameLight(GameLightClass* gl, const uint8_t* animData);  // 0x40273FC0, same file

// Exact port of UpdateFogAnim (PREVIEW MANAGER 0x4026B4A0)
// UPGRADED: mods -- UpdateFogAnim is hookable
inline void UpdateFogAnim(uint8_t* dst, const uint8_t* src) {
    AOM_MOD_HOOK(UpdateFogAnim, dst, src);
    ::manager::FogColClass* const fog = reinterpret_cast<::manager::FogColClass*>(dst);
    const ::manager::ObjectAnimationFrame* const key = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(src);
    std::memcpy(fog->position, key->translate, 16);  // 400BB4A8/BC
    std::memcpy(fog->quaternion, key->rotate, 16);   // 400BB4C4/C8

    const float* keyScale = key->scale;
    float* d2 = fog->inRange;
    for (int i = 0; i < 4; ++i) {
        d2[i] = keyScale[i] * 0.5f;  // 400BB4D8 vmulbc.xyzw.x
    }

    const float* d3 = fog->outRange;
    float m = d3[0];  // 400BB4E0
    if (m < d3[1]) {
        m = d3[1];
    }  // 400BB4E8/EC c.olt.s + bc1tl
    if (m < d3[2]) {
        m = d3[2];
    }  // 400BB4F8/FC

    fog->rangeSq = (m * m + m * m) + m * m;  // 400BB514..528
}

inline void SendVolumeShapeDamageLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, int32_t shapeType,
                                        const float* posData, const float* quatData, const float* extentData,
                                        const float* scaleData);

// Exact port of volumeShapeDamageLetterCallback (PREVIEW MANAGER 0x40289D18)
// Name invented: not in the binary
// UPGRADED: mods -- volumeShapeDamageLetterCallback is hookable
// The callback sel 43 hands updateVolumeShapePQSGeo; it runs there as `jalr` with a0 = the objanim
// object and a1 = the volume object's layout class. 0x40289D54 `lw a1,2136(v0)` is the sect-6 cell
// 0x40310858 (reloc addend 0x6DD8).
inline void volumeShapeDamageLetterCallback(int32_t animObj, int32_t layoutClassRaw) {
    AOM_MOD_HOOK(volumeShapeDamageLetterCallback, animObj, layoutClassRaw);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutClassRaw));
    ::manager::LayoutClass* const lc = layoutClass;
    if (!(0x1.0624dcp-10f < lc->scale[1]))
        return;  // c.olt.s, 0x3A83126E
    const ::manager::VolumeShapeDamageRef* const vol =
        ::kernel::ps2mem::ps2ptr<::manager::VolumeShapeDamageRef>(lc->prevPosPtr.addr);
    SendVolumeShapeDamageLetter(animObj, ::info()->damageRecvGroup, vol->damageDef, vol->shapeType,
                                ::kernel::ps2mem::ps2ptr<const float>(lc->posPtr.addr),
                                ::kernel::ps2mem::ps2ptr<const float>(lc->quatPtr.addr), &lc->scale[0],
                                &lc->rootPos[0]);
}

// 0x40281E80
inline void placeLayoutAtMotionNode(int32_t activeEntry, int32_t obj, int32_t nodeSel, uint8_t* keyframeBuf,
                                    int32_t param);

inline void updateWindBoxGeo(int32_t windClass, int32_t obj, int32_t windFlags, uint8_t* windData, int32_t param5,
                             int32_t param6);  // 0x40282860
inline void updateSEGeo(int32_t linkGroup, int32_t layoutObj, int32_t effectObj, int32_t nodeOwner, int32_t nodeIdx,
                        uint8_t* frameTranslate, int32_t animeNode, int32_t infinitePart);  // 0x40282C00
inline int32_t execEffOnSurfaceEnter(int32_t linkGroup, int32_t animeNode, int32_t charaObj, int32_t layoutObj,
                                     int32_t parentObj, int32_t unreadT1);  // 0x402899C0
inline int32_t execEffOnSurfaceLeave(int32_t linkGroup, int32_t animeNode, int32_t charaObj, int32_t layoutObj,
                                     int32_t parentObj, int32_t unreadT1);  // 0x40289AF0
inline void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec,
                                    int flag);  // 0x402704C0
int GetTwoWayLinkNext(int linkNode);            // 0x402C1420
int GetTwoWayLinkData(int linkNode);            // 0x402C1440
void ForceParentLayoutObj(int32_t obj, void* geoPtr);
inline int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* lc, const float* posOffset,
                                               const float* localOffset);

// -----------------------------------------------------------------------------
// Exact port of ExecObjectAnimationApplyEntry (RETAIL MANAGER 0x4028E230)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40285FB0 -- type 5 parents the object at layout class +0x17C to the node and updates it; the type-17 envelope null test comes first
// UPGRADED: mods -- ExecObjectAnimationApplyEntry is hookable
//   (Parameter names keep the saved-register roles from the prologue.)
// -----------------------------------------------------------------------------
inline void ExecObjectAnimationApplyEntry(void* workPtr /*a0->s3*/, int32_t activeEntry /*a1->s6*/,
                                          void* obj_a2 /*a2->992(sp)*/, void* obj_a3 /*a3->s4*/,
                                          int32_t nodeSel /*t0->s1*/, void* keyframeBuf /*t1->s2*/,
                                          int32_t param2 /*t2->s8*/, void* entryPtr /*t3->s0*/,
                                          float f12_arg /*arg_f12 — DEAD: 0x400d5fb4 `mov.s f12,f13`*/, float arg_f13,
                                          int32_t envelope /*stk0 1120(sp)->s5*/) {
    AOM_MOD_HOOK(ExecObjectAnimationApplyEntry, workPtr, activeEntry, obj_a2, obj_a3, nodeSel, keyframeBuf, param2,
                 entryPtr, f12_arg, arg_f13, envelope);
    using namespace vu0;

    const float f12 = arg_f13;  // every callee sees f12 = caller f13
    const ::manager::AnimationDefElement* const s0 = reinterpret_cast<const ::manager::AnimationDefElement*>(entryPtr);
    ::manager::ScriptAnimationClass* const scrAnim = reinterpret_cast<::manager::ScriptAnimationClass*>(workPtr);
    ::manager::ObjectAnimationFrame* const key = reinterpret_cast<::manager::ObjectAnimationFrame*>(keyframeBuf);
    const int32_t s1 = nodeSel;
    uint8_t* s2 = reinterpret_cast<uint8_t*>(keyframeBuf);
    const int32_t s4 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a3));
    const int32_t s6 = activeEntry;
    const int32_t s5 = envelope;
    const int32_t trackType = key->trackType;  // selector = *(keyBuf)

    // 0x400d6004-0x400d600c: range check (1..48), OOR -> epilogue.
    if (static_cast<uint32_t>(trackType - 1) >= 48u)
        return;

    using ::kernel::ps2mem::ps2ptr;

    switch (trackType) {
    // ---- sel 1 (0x400d6030): updateObjectGeo(a0=s6,a1=s4,a2=s1,a3=s2, f12) ----
    // (t1=*(s0+4), t0=s8 staged; the audited body consumes a0..a3+f12.)
    case ::manager::kAnimTrackLayoutObj: {
        // [objanim-apply] sel-1 diag (AOM_DIAG_SWORDCASE): the sampled keyframe the
        // transform-apply writes onto the child — proves per-frame dispatch + shows
        // whether the objanim clock advances (keyPos/keyQuat changing).
        static const bool s_selDiag = AOM_DBG_ON(DiagSwordcase);
        if (s_selDiag) {
            static int s_n = 0;
            if (s_n < 8 || (s_n % 60) == 0) {
                const float* kp = key->translate;
                const float* kq = key->rotate;
                AOM_DBG_LOG("[objanim-apply] sel1 #%d child=0x%08x obj=0x%08x keyPos=(%.4f,%.4f,%.4f) "
                            "keyQuat=(%.4f,%.4f,%.4f,%.4f) k40=%.4f f12=%.4f "
                            "clk(wp+0x2e8/2ec)=%.3f/%.3f mode(+0x368)=%d st(+0x364)=%d",
                            s_n, static_cast<uint32_t>(s6), static_cast<uint32_t>(s4), kp[0], kp[1], kp[2], kq[0],
                            kq[1], kq[2], kq[3], key->layout.dissolve, f12, scrAnim->animation2E0.animationFrame,
                            scrAnim->animation2E0.pastAnimationFrame, scrAnim->useSingleBone, scrAnim->playMode);
            }
            ++s_n;
        }
        updateObjectGeo(s6, s4, s1, s2, f12, 0);
        if (s_selDiag) {
            static int s_wn = 0;
            if ((s_wn++ % 120) == 0) {
                ::manager::LayoutClass* const childLc =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s6)));
                if (childLc != 0) {
                    const int32_t posSlot = static_cast<const int32_t>(childLc->posPtr.addr);
                    const float* wpos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(posSlot));
                    if (posSlot != 0)
                        AOM_DBG_LOG("[objanim-apply] sel1 WORLD child=0x%08x obj=0x%08x "
                                    "*(lc+0x134)=(%.3f, %.3f, %.3f)",
                                    static_cast<uint32_t>(s6), static_cast<uint32_t>(s4), wpos[0], wpos[1], wpos[2]);
                }
            }
        }
        return;
    }

    // ---- sel 5 (0x400d6140): updateObjectGeo + the negative-ref tail ----
    case ::manager::kAnimTrackLayoutObjDissolve: {
        updateObjectGeo(s6, s4, s1, s2, f12, 0);
        // 0x400d615c-0x400d6164: bgezl *(s0+4) -> epilogue (tail only for a
        // NEGATIVE ref = the 0x80000000-flagged SearchLwsOrientObjDefByName arm).
        if (s0->param >= 0)
            return;
        // 0x400d6168-0x400d6178: if (!(0.5f < *(s2+0x40))) -> epilogue.
        if (!(0.5f < key->layout.dissolve))
            return;
        {
            ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s6)));
            const int32_t attached = static_cast<int32_t>(lc->collisionEntry.addr);
            if (attached == 0)
                return;
            static thread_local const std::uintptr_t s_pos = ::kernel::ps2mem::createPartition(0x40, 0x10);  // sp+32
            SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(s_pos), s6, 0,
                                           const_cast<float*>(&::IdentityQuaternion[0]),
                                           const_cast<float*>(&::ZeroPoint[0]));
            ForceParentLayoutObj(attached, reinterpret_cast<void*>(s_pos));
            UpdateLayoutClassParentGeometry(GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(attached))),
                                            &::ZeroPoint[0], &::ZeroPoint[0]);
            // lw v0,0(&ScriptCtrlDef_SCRGflagOnStart) (reloc name); a1 = *(v0+4).
            const uint32_t ctrlDef =
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGflagOnStart"));
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                ps2ptr<uint8_t>(static_cast<uint32_t>(attached)),
                static_cast<int32_t>(ps2ptr<::gamecore::ScriptCtrlDef>(ctrlDef)->statusBit));
        }
        return;
    }

    // ---- no-op selectors (table entries -> epilogue 0x400d7720) ----
    case 8:
    case ::manager::kAnimTrackFogColExtent:
    case ::manager::kAnimTrackMaskedTrs:
    case ::manager::kAnimTrackMaskedPose:
    case ::manager::kAnimTrackSubobjSprit:
        return;

    // ---- envelope FOG: sel 15,16,18,19,20,21 (0x400d7188) ----
    // lc=GetLayoutClass(s4); if (s5==0) return; if (!IsEnvelopeFogType(s5) &&
    // *(lc+0x124)==0) return; UpdateFogCol(s5, s2+0x10).
    case ::manager::kAnimTrackFogColBall:
    case ::manager::kAnimTrackFogColBox:
    case ::manager::kAnimTrackFogColBallFlag4:
    case ::manager::kAnimTrackFogColBoxFlag4:
    case ::manager::kAnimTrackFogColBallDirectional:
    case ::manager::kAnimTrackFogColBoxDirectional: {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)));
        if (s5 == 0)
            return;
        if (!::manager::IsEnvelopeFogType(ps2ptr<::manager::FogColClass>(static_cast<uint32_t>(s5))->flags) &&
            lc->hasGeometryPointer == 0)
            return;
        ::manager::UpdateFogCol(ps2ptr<::manager::FogColClass>(static_cast<uint32_t>(s5)),
                                key->translate);  // 0x400d71b8
        return;
    }

    // ---- sel 17: no +0x124 fallback here.
    case ::manager::kAnimTrackFogAnim: {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)));
        if (s5 == 0)
            return;
        if (!::manager::IsEnvelopeFogType(ps2ptr<::manager::FogColClass>(static_cast<uint32_t>(s5))->flags))
            return;
        store(key->rotate,
              quat_mul(load(key->rotate),
                       load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr))))));
        {
            const float* const m = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr)));
            store(key->translate, mat4_mul_vec4(load(m), load(m + 4), load(m + 8), load(m + 12), load(key->translate)));
        }  // 0x400d71ec..0x400d7250
        UpdateFogAnim(reinterpret_cast<uint8_t*>(ps2ptr<float>(static_cast<uint32_t>(s5))), s2);  // 0x400d7258
        return;
    }

    // ---- global light: sel 22,23 (0x400d7268), 24 (0x400d72a8), 25 (0x400d7350) ----
    // Each: lc = GetLayoutClass(s4); s5 == 0 -> return; neither the envelope bit nor
    // *(lc+0x124) -> return; else the update.
    case ::manager::kAnimTrackGlobalLightInRangeBall:
    case ::manager::kAnimTrackGlobalLightInRangeBox:
    case ::manager::kAnimTrackGlobalLightOutRange:
    case ::manager::kAnimTrackGlobalLightAmbient:
    case ::manager::kAnimTrackGlobalLightDistant: {  // sel 26 (0x400d7390): distant light, the Is* test takes (s5, s2)
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)));
        if (s5 == 0)
            return;
        uint8_t* const light = reinterpret_cast<uint8_t*>(ps2ptr<float>(static_cast<uint32_t>(s5)));
        const bool envelope = (trackType == ::manager::kAnimTrackGlobalLightDistant)
                                  ? IsEnvelopeDistantLightType(light, s2)
                                  : IsEnvelopeGlobalLightType(light);
        if (!envelope && lc->hasGeometryPointer == 0)
            return;
        if (trackType == ::manager::kAnimTrackGlobalLightOutRange) {
            store(key->rotate,
                  quat_mul(load(key->rotate),
                           load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr))))));
            {
                const float* const m =
                    ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr)));
                store(key->translate,
                      mat4_mul_vec4(load(m), load(m + 4), load(m + 8), load(m + 12), load(key->translate)));
            }  // 0x400d72d4..0x400d7338
            UpdateGlobalLightOutRange(light, s2);
        } else if (trackType == ::manager::kAnimTrackGlobalLightAmbient) {
            UpdateGlobalLightAmbient(light, s2);
        } else if (trackType == ::manager::kAnimTrackGlobalLightDistant) {
            UpdateGlobalLightDistant(reinterpret_cast<int32_t*>(light), s2);
        } else {
            UpdateGlobalLightInRange(light, s2);
        }
        return;
    }

    // ---- game light: sel 27,28 (0x400d73d0) / clip game light: sel 33-35 (0x400d7478) ----
    case ::manager::kAnimTrackGameLightFlag2:
    case ::manager::kAnimTrackGameLightFlag1:
    case ::manager::kAnimTrackClipGameLightDirectional:
    case ::manager::kAnimTrackClipGameLightFlag8:
    case ::manager::kAnimTrackClipGameLightFlag10: {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)));
        if (s5 == 0)
            return;
        if (!::manager::IsEnvelopeGameLightType(ps2ptr<::manager::GameLightClass>(static_cast<uint32_t>(s5))->flags) &&
            lc->hasGeometryPointer == 0)
            return;
        store(key->rotate,
              quat_mul(load(key->rotate),
                       load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr))))));
        {
            const float* const m = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr)));
            store(key->translate, mat4_mul_vec4(load(m), load(m + 4), load(m + 8), load(m + 12), load(key->translate)));
        }  // 0x400d73fc..0x400d7460
        if (trackType <= 28)
            ::manager::UpdateGameLight(
                reinterpret_cast<::manager::GameLightClass*>(ps2ptr<float>(static_cast<uint32_t>(s5))),
                s2);  // 0x400d7468
        else
            ::manager::UpdateClipGameLight(
                reinterpret_cast<::manager::GameLightClass*>(ps2ptr<float>(static_cast<uint32_t>(s5))),
                s2);  // 0x400d7510
        return;
    }

    case ::manager::kAnimTrackParticle:
    case ::manager::kAnimTrackParticleDissolve: {
        const int32_t effect = s0->param;
        const int32_t gate = s0->infinitePart;
        ::manager::updateParticleGeo(
            0, s6, static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a2)),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(s4))), s1,
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(key->translate)),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(param2))), s5,
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(effect))), gate,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::kickParticle),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::particleOnOff));
        if (trackType == ::manager::kAnimTrackParticle || s5 == 0)
            return;                                                            // 0x400d6548 beql s5,zero
        const uint32_t resourceId = ::manager::KickParticleGetResourceId(s5);  // 0x400d6550
        ::manager::set_npe_blend_ratio_particle_emitter(                       // 0x400d6560
            key->particle.blendRatio,                                          // lwc1 f12,64(s3)
            static_cast<uint64_t>(static_cast<uint32_t>(effect)), static_cast<uint64_t>(resourceId));
        return;
    }
    // ---- sel 3 / 10 / 13 (0x40286058): updateDamageGeo(s6, s4, s1, s2, lw *(s0+4), s7) ----
    // t1 = s7 is set in the jal's delay slot (0x40286070); the int32_t return is discarded.
    case ::manager::kAnimTrackDamage:
    case ::manager::kAnimTrackDamageCylinder:
    case ::manager::kAnimTrackDamageBox:
        ::manager::updateDamageGeo(s6, s4, s1, s2, s0->param, trackType);
        return;
    // ---- sel 4 (0x40286210): updateWindGeo(s6, s4, s1, s2, lw *(s0+4), lb *(s0+8)) ----
    case ::manager::kAnimTrackWind:
        ::manager::updateWindGeo(s6, s4, s1, s2, s0->param, s0->infinitePart);
        return;
    // ---- sel 48 (0x400d6238): updateWindBoxGeo with sel 4's operands ----
    case ::manager::kAnimTrackWindBox:
        ::manager::updateWindBoxGeo(s6, s4, s1, s2, s0->param, s0->infinitePart);
        return;
    // ---- sel 11 (0x400d6080): updateParticleGeo(*(s3+0x360), s6, a2, s4, s1, s2+16, s8, 0,
    // lw *(s0+4), lb *(s0+8), 0x40288B18 kickEffect, 0). With bit 0x10000 of the word at s0+8,
    // a2 is child (word >> 17) of the s3+0x338 array when its lc+0x90 reads exactly 1.0, else 0.
    case ::manager::kAnimTrackEffectParticle: {
        namespace pm = ::kernel::ps2mem;
        const uint32_t w8 = s0->effectParticleChild;                             // lw v1,8(s0)
        int32_t a2 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a2));  // lw a2,992(sp)
        if ((w8 & ::manager::kAnimDefEffectFromChild) != 0) {
            const uint32_t child =
                static_cast<uint32_t>(pm::ps2ptr<::manager::ScriptAnimationChildEntry>(static_cast<uint32_t>(
                    scrAnim->entryObjs))[w8 >> ::manager::kAnimDefEffectChildShift]
                                          .childObj);
            ::manager::LayoutClass* const lc =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                    GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)))));
            a2 = (lc->scale[0] == 1.0f) ? static_cast<int32_t>(child) : 0;
        }
        ::manager::updateParticleGeo(
            scrAnim->childEntryGroup, s6, a2,
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(s4))), s1,
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(key->translate)),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(param2))), 0,
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(s0->param))), s0->infinitePart,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::kickEffect), 0u);
        return;
    }
    // ---- sel 12 (0x400d6470): updateSEGeo(*(s3+0x360), s6, a2, s4, s1, s2+16, lw *(s0+4), lb *(s0+8)) ----
    case ::manager::kAnimTrackEffectSe:
        ::manager::updateSEGeo(scrAnim->childEntryGroup, s6, static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a2)),
                               s4, s1, reinterpret_cast<uint8_t*>(key->translate), s0->param, s0->infinitePart);
        return;
    // ---- sel 44 / 47 (0x400d6260): updateVolumeShapePQSGeo(s6, s4, s1, s2, lw *(s0+4),
    // lb *(s0+8), t2 = 0) -- 0x400d627c `daddu t2,zero,zero` in the jal's delay slot.
    case ::manager::kAnimTrackJudgeVolumeShape:
    case ::manager::kAnimTrackWindVolumeShape:
        ::manager::updateVolumeShapePQSGeo(s6, s4, s1, s2, s0->param, s0->infinitePart, nullptr);
        return;
    // ---- sel 46 (0x400d61f0): placeLayoutAtMotionNode(s6, s4, s1, s2, lw *(s0+4)) ----
    case ::manager::kAnimTrackMotionNodeLayout:
        ::manager::placeLayoutAtMotionNode(s6, s4, s1, s2, s0->param);
        return;
    // ---- sel 43 (0x400d61c0): the same call with t2 = 0x40289d18 ----
    case ::manager::kAnimTrackDamageVolumeShape:
        ::manager::updateVolumeShapePQSGeo(s6, s4, s1, s2, s0->param, s0->infinitePart,
                                           &volumeShapeDamageLetterCallback);
        return;
    // ---- sel 6 (0x400d6f60..0x400d70dc): the child's pose under node s1, sel 39's without the scale ----
    case ::manager::kAnimTrackLight: {
        ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s6)));
        float* const posSlot = ps2ptr<float>(lc->posPtr.addr);
        float* const quatSlot = ps2ptr<float>(lc->quatPtr.addr);
        ::manager::LayoutClass* const olc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));
        alignas(16) float toolQuat[4];
        alignas(16) float toolPos[4];
        alignas(16) float toolMtx[16];
        const float* nodeQuat;
        const float* nodeMtx;
        if (s1 < 0 || (s1 > 0 && (s1 & ::manager::kMotionOptionNode) != 0)) {
            GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, s4, s1, 1);
            vec4f r0, r1, r2;
            quat_matrix_rows(load(toolQuat), r0, r1, r2);
            store(toolMtx + 0, r0);
            store(toolMtx + 4, r1);
            store(toolMtx + 8, r2);
            store(toolMtx + 12, vmove_w(load(toolPos), VF00));  // vmove.w vf4,vf0
            nodeQuat = toolQuat;
            nodeMtx = toolMtx;
        } else {
            nodeMtx = &olc->nodeMatrices4.get()[s1].m[0][0];
            nodeQuat = ps2ptr<float>(olc->nodeQuats.addr + static_cast<uint32_t>(s1 << 4));
        }
        store(quatSlot, quat_mul(load(key->rotate), load(nodeQuat)));
        {
            const vec4f vf14 = load(quatSlot);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;                       // vaddbc.x.y
            vf15.x = vaddbc_z(vf15, vf15).x;                       // vaddbc.x.z
            vf15.x = vaddbc_w(vf15, vf15).x;                       // vaddbc.x.w
            store(quatSlot, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // vrsqrt Q,vf0w,vf15x; vmulq.xyzw
        }
        store(posSlot, mat4_mul_vec4(load(nodeMtx), load(nodeMtx + 4), load(nodeMtx + 8), load(nodeMtx + 12),
                                     load(key->translate)));
        return;
    }
    case ::manager::kAnimTrackCameraVibration: {
        const int32_t kickTarget = s0->param;      // s8
        const int8_t bindFlag = s0->infinitePart;  // s7 (lb)
        ::manager::LayoutClass* const lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s6)))));              // s3
        float* const posSlot = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));  // s5
        ::manager::LayoutClass* const olc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));
        const float* const keyPos = key->translate;  // s2 += 16

        alignas(16) float toolQuat[4];  // sp+112
        alignas(16) float toolPos[4];   // sp+96
        alignas(16) float toolMtx[16];  // sp+32
        const float* nodeMtx;           // s0
        if (s1 <= 0 || (s1 & ::manager::kMotionOptionNode) != 0) {
            GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, s4, s1, 1);  // 0x400d62ec
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(toolQuat), r0, r1, r2);
                float* const mtx = toolMtx;
                store(mtx + 0, r0);
                store(mtx + 4, r1);
                store(mtx + 8, r2);
                store(mtx + 12, vmove_w(load(toolPos), VF00));  // vmove.w vf4,vf0
            }
            nodeMtx = toolMtx;
        } else {
            nodeMtx = &olc->nodeMatrices4.get()[s1].m[0][0];  // 0x400d62c4..d0
        }
        store(posSlot, mat4_mul_vec4(load(nodeMtx), load(nodeMtx + 4), load(nodeMtx + 8), load(nodeMtx + 12),
                                     load(keyPos)));  // 0x400d637c..63a0

        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)))), r0, r1,
                             r2);
            float* const mtx = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr)));
            store(mtx + 0, r0);
            store(mtx + 4, r1);
            store(mtx + 8, r2);
            store(mtx + 12, vmove_w(load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)))),
                                    VF00));  // vmove.w vf4,vf0
        }

        if (bindFlag != 0)
            return;  // 0x400d6428 bnel
        if (key->trigger.kick == 0)
            return;  // 0x400d6430 lb
        // sp+128: the geometry pointer the camera-LWS boot copies; a PS2 word address.
        static thread_local const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0x40, 0x10);
        // IdentityQuaternion / ZeroPoint: KERNEL DATA imports by reloc NAME (0x40286438..4c).
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(s_geo), s6, 0,
                                       const_cast<float*>(&::IdentityQuaternion[0]),
                                       const_cast<float*>(&::ZeroPoint[0]));  // 0x400d6450
        SequenceKickCameraVibration(kickTarget,
                                    static_cast<int32_t>(static_cast<uint32_t>(s_geo)));  // 0x400d645c
        return;
    }
    case ::manager::kAnimTrackLwsTrigger: {
        const int32_t mgr = scrAnim->childEntryGroup;  // sp+1020
        const int32_t binding = s0->param;             // sp+1024
        ::manager::LayoutClass* const lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s6)))));                // s5
        float* const quatSlot = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)));  // s3
        float* const posSlot = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));  // sp+1028
        ::manager::LayoutClass* const olc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));

        alignas(16) float toolQuat[4];  // sp+656
        alignas(16) float toolPos[4];   // sp+672
        alignas(16) float toolMtx[16];  // sp+592
        const float* nodeQuat;
        const float* nodeMtx;
        if (s1 < 0 || (s1 > 0 && (s1 & ::manager::kMotionOptionNode) != 0)) {
            GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, s4, s1, 1);  // 0x400d6d74
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(toolQuat), r0, r1, r2);
                float* const mtx = toolMtx;
                store(mtx + 0, r0);
                store(mtx + 4, r1);
                store(mtx + 8, r2);
                store(mtx + 12, vmove_w(load(toolPos), VF00));  // vmove.w vf4,vf0
            }
            nodeQuat = toolQuat;
            nodeMtx = toolMtx;
        } else {
            nodeMtx = &olc->nodeMatrices4.get()[s1].m[0][0];
            nodeQuat = ps2ptr<float>(
                static_cast<uint32_t>(static_cast<int32_t>(olc->nodeQuats.addr + static_cast<uint32_t>(s1 << 4))));
        }
        store(quatSlot, quat_mul(load(key->rotate), load(nodeQuat)));  // 0x400d6e00..6e34
        {
            const vec4f vf14 = load(quatSlot);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;  // vaddbc.x.y
            vf15.x = vaddbc_z(vf15, vf15).x;  // vaddbc.x.z
            vf15.x = vaddbc_w(vf15, vf15).x;  // vaddbc.x.w
            store(quatSlot, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
        }
        store(posSlot, mat4_mul_vec4(load(nodeMtx), load(nodeMtx + 4), load(nodeMtx + 8), load(nodeMtx + 12),
                                     load(key->translate)));  // 0x400d6e5c..6e84

        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)))), r0, r1,
                             r2);
            float* const mtx = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr)));
            store(mtx + 0, r0);
            store(mtx + 4, r1);
            store(mtx + 8, r2);
            store(mtx + 12, vmove_w(load(ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)))),
                                    VF00));  // vmove.w vf4,vf0
        }

        if (key->trigger.kick == 0)
            return;  // 0x400d6f0c lb
        if (binding == 0)
            return;                                                                                      // 0x400d6f18
        static thread_local const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0x40, 0x10);  // sp+688
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(s_geo), s6, 0,
                                       const_cast<float*>(&::IdentityQuaternion[0]),
                                       const_cast<float*>(&::ZeroPoint[0]));  // 0x400d6f34
        // a0 = binding, a1 = a2 of this entry, a2 = s4, a3 = s8, t0 = *(s3+0x360), t1 = the node-pos state.
        ::kickLWS(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(binding))),
                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a2)), static_cast<int32_t>(s4), param2, mgr,
                  static_cast<int32_t>(static_cast<uint32_t>(s_geo)));  // 0x400d6f50
        return;
    }
    // ---- sel 14 (0x400d70e8..0x400d717c): the child takes the object's quat (x) key quat, the object's
    // matrix x key pos, and the key scale through SetLayoutClassScaleElem ----
    case ::manager::kAnimTrackSubobjRoot: {
        ::manager::LayoutClass* const olc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s4)));    // s0
        ::manager::LayoutClass* const lcObj = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s6)));  // v0
        store(ps2ptr<float>(lcObj->quatPtr.addr),
              quat_mul(load(key->rotate),
                       load(ps2ptr<float>(olc->quatPtr.addr))));  // 0x400d7114..713c
        const float* const m = ps2ptr<float>(olc->nodeMatrices2.addr);
        store(ps2ptr<float>(lcObj->posPtr.addr), mat4_mul_vec4(load(m), load(m + 4), load(m + 8), load(m + 12),
                                                               load(key->translate)));  // 0x400d715c..716c
        SetLayoutClassScaleElem(lcObj, key->scale,
                                1);  // 0x400d7178
        return;
    }
    // ---- sel 29 (0x400d6a80..0x400d6cdc): the key pose under node s1, a ray from the key pos
    // along key+0x30 in that pose, and placeLayoutOnCollisionSurface's ground placement + effect kick.
    case ::manager::kAnimTrackWaterOnlyEffect: {
        const int32_t effectDef = s0->param;                      // sp+1016
        const int32_t workSlot = scrAnim->childEntryGroup;        // s8
        const int32_t noDirect = s0->placeOnSurface.noDirectRay;  // sp+1012
        ::manager::LayoutClass* const olc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));
        alignas(16) float toolQuat[4];  // sp+560
        alignas(16) float toolPos[4];   // sp+576
        alignas(16) float toolMtx[16];  // sp+496
        const float* nodeQuat;          // s0
        const float* nodeMtx;           // s1
        if (s1 < 0 || (s1 > 0 && (s1 & ::manager::kMotionOptionNode) != 0)) {
            GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, s4, s1, 1);  // 0x400d6b00
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(toolQuat), r0, r1, r2);
                float* const mtx = toolMtx;
                store(mtx + 0, r0);
                store(mtx + 4, r1);
                store(mtx + 8, r2);
                store(mtx + 12, vmove_w(load(toolPos), VF00));  // vmove.w vf4,vf0
            }
            nodeQuat = toolQuat;
            nodeMtx = toolMtx;
        } else {
            nodeMtx = &olc->nodeMatrices4.get()[s1].m[0][0];
            nodeQuat = ps2ptr<float>(
                static_cast<uint32_t>(static_cast<int32_t>(olc->nodeQuats.addr + static_cast<uint32_t>(s1 << 4))));
        }
        // sp+448 pos, sp+464 ray end, sp+480 quat: placeLayoutOnCollisionSurface hands pos/end on as PS2 words.
        static thread_local const std::uintptr_t s_ray = ::kernel::ps2mem::createPartition(0x30, 0x10);
        float* const pos = reinterpret_cast<float*>(s_ray);
        float* const rayEnd = pos + 4;
        float* const quat = pos + 8;
        store(quat, quat_mul(load(key->rotate), load(nodeQuat)));  // 0x400d6b88..6bb8
        {
            const vec4f vf14 = load(quat);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;  // vaddbc.x.y
            vf15.x = vaddbc_z(vf15, vf15).x;  // vaddbc.x.z
            vf15.x = vaddbc_w(vf15, vf15).x;  // vaddbc.x.w
            store(quat, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
        }
        store(pos, mat4_mul_vec4(load(nodeMtx), load(nodeMtx + 4), load(nodeMtx + 8), load(nodeMtx + 12),
                                 load(key->translate)));  // 0x400d6be0..6c04
        alignas(16) float rayMtx[16];
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            float* const mtx = rayMtx;
            store(mtx + 0, r0);
            store(mtx + 4, r1);
            store(mtx + 8, r2);
            store(mtx + 12, vmove_w(load(pos), VF00));  // vmove.w vf4,vf0
        }  // 0x400d6c14..6c7c
        store(rayEnd, mat4_mul_vec4(load(rayMtx), load(rayMtx + 4), load(rayMtx + 8), load(rayMtx + 12),
                                    load(key->scale)));  // 0x400d6c80..6c90
        const float* ray = key->scale;
        const float lenSq = (ray[0] * ray[0] + ray[1] * ray[1]) + ray[2] * ray[2];  // 0x400d6c98..6ca8
        placeLayoutOnCollisionSurface(workSlot, effectDef, static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a2)),
                                      s6, s4, noDirect, pos, quat, rayEnd, lenSq);  // 0x400d6cd4
        return;
    }
    // ---- sel 30 (0x400d6570) / sel 31 (0x400d67f8): two copies of one body ending in the surface-effect
    // enter / leave kick: sel 6's pose, then the quat turned half a turn about XUnitVector (reloc name at
    // 0x40286700) and its rows + pos stored at *(lc+0x158). The callee's t1 is never read.
    case ::manager::kAnimTrackWaterEnterEffect:
    case ::manager::kAnimTrackWaterLeaveEffect: {
        const int32_t mgr = scrAnim->childEntryGroup;
        const int32_t effect = s0->param;
        ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s6)));
        float* const posSlot = ps2ptr<float>(lc->posPtr.addr);
        float* const quatSlot = ps2ptr<float>(lc->quatPtr.addr);
        ::manager::LayoutClass* const olc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));
        alignas(16) float toolQuat[4];
        alignas(16) float toolPos[4];
        alignas(16) float toolMtx[16];
        const float* nodeQuat;
        const float* nodeMtx;
        if (s1 < 0 || (s1 > 0 && (s1 & ::manager::kMotionOptionNode) != 0)) {
            GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, s4, s1, 1);
            vec4f r0, r1, r2;
            quat_matrix_rows(load(toolQuat), r0, r1, r2);
            store(toolMtx + 0, r0);
            store(toolMtx + 4, r1);
            store(toolMtx + 8, r2);
            store(toolMtx + 12, vmove_w(load(toolPos), VF00));  // vmove.w vf4,vf0
            nodeQuat = toolQuat;
            nodeMtx = toolMtx;
        } else {
            nodeMtx = &olc->nodeMatrices4.get()[s1].m[0][0];
            nodeQuat = ps2ptr<float>(olc->nodeQuats.addr + static_cast<uint32_t>(s1 << 4));
        }
        store(quatSlot, quat_mul(load(key->rotate), load(nodeQuat)));
        {
            const vec4f vf14 = load(quatSlot);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;                       // vaddbc.x.y
            vf15.x = vaddbc_z(vf15, vf15).x;                       // vaddbc.x.z
            vf15.x = vaddbc_w(vf15, vf15).x;                       // vaddbc.x.w
            store(quatSlot, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // vrsqrt Q,vf0w,vf15x; vmulq.xyzw
        }
        store(posSlot, mat4_mul_vec4(load(nodeMtx), load(nodeMtx + 4), load(nodeMtx + 8), load(nodeMtx + 12),
                                     load(key->translate)));
        alignas(16) float halfTurn[4];  // sp+320 / sp+432
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(halfTurn, static_cast<std::int16_t>(-32768),
                                                             ::XUnitVector);  // jal 0x4000f9d8
        float* const q = ps2ptr<float>(lc->quatPtr.addr);
        store(q, quat_mul(load(halfTurn), load(q)));
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(q), r0, r1, r2);
            float* const mtx = ps2ptr<float>(lc->nodeMatrices2.addr);
            store(mtx + 0, r0);
            store(mtx + 4, r1);
            store(mtx + 8, r2);
            store(mtx + 12, vmove_w(load(ps2ptr<float>(lc->posPtr.addr)), VF00));
        }
        const int32_t a2 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj_a2));
        if (trackType == ::manager::kAnimTrackWaterEnterEffect)
            execEffOnSurfaceEnter(mgr, effect, a2, s6, s4, 0);  // 0x400d67e4
        else
            execEffOnSurfaceLeave(mgr, effect, a2, s6, s4, 0);  // 0x400d6a6c
        return;
    }
    // ---- sel 39..42 (0x400d7520..0x400d771c): the child's local pose under node s1 of the
    // objanim object: quat slot = node quat ⊗ key quat (normalised), pos slot = node matrix x
    // key pos, lc+0x90 = key scale x the object's lc+0x90. No dissolve, no geometry update.
    case ::manager::kAnimTrackCameraRegionSphere:
    case ::manager::kAnimTrackCameraRegionBox:
    case ::manager::kAnimTrackCameraRegionCylinder:
    case ::manager::kAnimTrackCameraRegionEllipsoid: {
        // 0x40318d10, not the decoded 0x40308d10: `addiu v0,v0,0x8d10` @0x40287528 relocates
        // against sect10 symBase 0x40314740 + addend 0x45D0; the quad there is (1,1,1,1).
        alignas(16) float parentScale[4];
        std::memcpy(
            parentScale,
            ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::volumeShapeUnitScale)), 16);
        ::manager::LayoutClass* const lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s6)))));  // s0
        if (s4 != 0) {
            ::manager::LayoutClass* const plc =
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)));
            if (plc != 0)                                  // 0x400d7550 beql
                std::memcpy(parentScale, plc->scale, 16);  // lq v0,144(v0)
        }
        alignas(16) float keyPos[4];  // sp+848
        std::memcpy(keyPos, key->translate, 16);
        alignas(16) float scale[4];  // sp+864 (vmul.xyz keeps .w)
        {
            vec4f vf5 = load(key->scale);
            const vec4f vf6 = load(parentScale);
            vf5.x *= vf6.x;
            vf5.y *= vf6.y;
            vf5.z *= vf6.z;
            store(scale, vf5);
        }
        float* const posSlot = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));    // s3
        float* const quatSlot = ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)));  // s2
        ::manager::LayoutClass* const olc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));  // a0

        alignas(16) float toolQuat[4];  // sp+960
        alignas(16) float toolPos[4];   // sp+976
        alignas(16) float toolMtx[16];  // sp+896
        const float* nodeQuat;          // s0
        const float* nodeMtx;           // a1
        if (s1 < 0 || (s1 > 0 && (s1 & ::manager::kMotionOptionNode) != 0)) {
            GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, s4, s1, 1);  // 0x400d760c
            // 0x400d7620..0x400d7694: the quaternion -> basis block of updateObjectGeo
            // (0x402816a0..0x40281714), instruction for instruction.
            vec4f r0, r1, r2;
            quat_matrix_rows(load(toolQuat), r0, r1, r2);
            store(toolMtx + 0, r0);
            store(toolMtx + 4, r1);
            store(toolMtx + 8, r2);
            store(toolMtx + 12, vmove_w(load(toolPos), VF00));  // vmove.w vf4,vf0
            nodeQuat = toolQuat;
            nodeMtx = toolMtx;
        } else {
            nodeMtx = &olc->nodeMatrices4.get()[s1].m[0][0];
            nodeQuat = ps2ptr<float>(
                static_cast<uint32_t>(static_cast<int32_t>(olc->nodeQuats.addr + static_cast<uint32_t>(s1 << 4))));
        }
        store(quatSlot, quat_mul(load(key->rotate), load(nodeQuat)));  // 0x400d7698..76c8
        {
            const vec4f vf14 = load(quatSlot);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;  // vaddbc.x.y
            vf15.x = vaddbc_z(vf15, vf15).x;  // vaddbc.x.z
            vf15.x = vaddbc_w(vf15, vf15).x;  // vaddbc.x.w
            store(quatSlot, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
        }
        store(posSlot, mat4_mul_vec4(load(nodeMtx), load(nodeMtx + 4), load(nodeMtx + 8), load(nodeMtx + 12),
                                     load(keyPos)));  // 0x400d76f0..7714
        std::memcpy(lc->scale, scale, 16);            // 0x400d7718 sq v0,0(s6)
        return;
    }

    default:
        return;
    }
}

}  // namespace manager
