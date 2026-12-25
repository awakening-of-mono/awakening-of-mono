#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "quat_axis_dispatcher.h"  // quatAxisDispatch (0x40278160)
#include "../character/character_class_struct.h"
#include "../character/script_class_struct.h"
#include "../nico/script_lws_orient_definfo_struct.h"
#include "object_animation_frame_struct.h"
#include "../motion/anim_obj_def_struct.h"

namespace manager {

// matching (re)declarations of the callees (the inline bodies live in the headers
// already pulled into this TU above this include point).
int GetMotKToMotP(int motionKey);
void resourceRot(int32_t a, void* quat, int32_t c, uint32_t d, int32_t e);  // resourceRot
bool IsNonISysObjTypeRes(int32_t type);
void computeNode0Base(::manager::CharacterClass* objPtr, ::manager::CharacterClass* cc,
                      uint8_t* nodeRes);  // compute_node0_base.h
extern int32_t DldSysUndefSymbol;
void GetCharaRootDynamics(std::uint32_t f12bits, std::uint32_t f13bits, std::uint32_t f14bits, std::uint32_t f15bits,
                          std::int64_t charObjArg, std::int32_t tagParam, std::int32_t useCollFinder,
                          std::int32_t windFlag, void* srcVecPtr_in,
                          std::uint8_t* rootDynMove);  // GetCharaRootDynamics
inline void InterPOrObjectAnimation(uint8_t* obj, const float* inputP, const float* inputR, const float* inputS,
                                    const float* inputE, float t);  // 0x40237060
inline void geometryUpdateDispatcher(void* objS2, void* lwsObj, void* kf, void* cameraObj, void* s8loop, void* s2loop,
                                     void* decodeRef, void* lwsDef, float frame, float invFrame);
void walkLwsDemoOrientSecondary(uint8_t* outPos, uint8_t* outRoot, uint8_t* quats, ::manager::CharacterClass* charClass,
                                uint8_t* targetAnim, int32_t count, int32_t animIdx, float rootWeight);

// Exact port of SetTRS_Onake_From_ObjectAnimation (RETAIL MANAGER 0x4023B480)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40237300 -- the same body; cases keyed to the retail jump table 0x40326E90
// UPGRADED: mods -- SetTRS_Onake_From_ObjectAnimation is hookable
inline void SetTRS_Onake_From_ObjectAnimation(int32_t dst, int32_t T, int32_t R, int32_t S, int32_t E) {
    AOM_MOD_HOOK(SetTRS_Onake_From_ObjectAnimation, dst, T, R, S, E);
    using ::kernel::ps2mem::ps2ptr;
    ObjectAnimationFrame* const frame = ps2ptr<ObjectAnimationFrame>(static_cast<uint32_t>(dst));
    const ::vu0::vec4f* const sVec = ps2ptr<const ::vu0::vec4f>(static_cast<uint32_t>(S));
    const ::vu0::vec4f* const eVec = ps2ptr<const ::vu0::vec4f>(static_cast<uint32_t>(E));
    int32_t sel = frame->trackType;  // *(a0)
    if (static_cast<uint32_t>(sel - 1) >= 48u)
        return;  // OOR -> jr ra

    switch (sel) {
    case ::manager::kAnimTrackLayoutObj:
    case ::manager::kAnimTrackLayoutObjDissolve:  // 0x40237328 (dead first write to +0x10 kept faithful)
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 16);
        std::memcpy(frame->scale, ps2ptr<uint8_t>(static_cast<uint32_t>(S)), 16);
        frame->layout.dissolve = eVec->x;
        break;
    case ::manager::kAnimTrackParticleDissolve:  // 0x40237350
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        std::memcpy(frame->rotate, ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 16);
        frame->particle.blendRatio = eVec->x;
        break;
    case ::manager::kAnimTrackDamage:  // 0x40237370
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        std::memcpy(frame->damage.size, ps2ptr<uint8_t>(static_cast<uint32_t>(S)), 16);
        break;
    case ::manager::kAnimTrackEffectSe:  // 0x40237388
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        break;
    case ::manager::kAnimTrackParticle:
    case ::manager::kAnimTrackCameraVibration:
    case ::manager::kAnimTrackLwsTrigger:
    case ::manager::kAnimTrackEffectParticle:
    case ::manager::kAnimTrackSubobjSprit:  // 0x40237398
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        std::memcpy(frame->rotate, ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 16);
        break;
    case ::manager::kAnimTrackGlobalLightDistant:  // 0x402373d0
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 16);
        frame->globalLightDistant.intensity = sVec->y;
        frame->globalLightDistant.color[0] = sVec->w;
        frame->globalLightDistant.color[1] = eVec->x;
        frame->globalLightDistant.color[2] = eVec->y;
        break;
    case ::manager::kAnimTrackLight:
    case ::manager::kAnimTrackGameLightFlag2:
    case ::manager::kAnimTrackGameLightFlag1:
    case ::manager::kAnimTrackClipGameLightDirectional:
    case ::manager::kAnimTrackClipGameLightFlag8:
    case ::manager::kAnimTrackClipGameLightFlag10:  // 0x40237400
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        std::memcpy(frame->rotate, ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 16);
        frame->gameLight.range = sVec->x;
        frame->gameLight.intensity = sVec->y;
        frame->gameLight.colorR = sVec->w;
        frame->gameLight.colorG = eVec->x;
        frame->gameLight.colorB = eVec->y;
        break;
    // Default group (0x402373b0 -> sels 4,10,14-25,32,48): T,R,S all.
    case ::manager::kAnimTrackWind:
    case ::manager::kAnimTrackWindBox:
    case ::manager::kAnimTrackDamageCylinder:
    case ::manager::kAnimTrackSubobjRoot:
    case ::manager::kAnimTrackFogColBall:
    case ::manager::kAnimTrackFogColBox:
    case ::manager::kAnimTrackFogAnim:
    case ::manager::kAnimTrackFogColBallFlag4:
    case ::manager::kAnimTrackFogColBoxFlag4:
    case ::manager::kAnimTrackFogColBallDirectional:
    case ::manager::kAnimTrackFogColBoxDirectional:
    case ::manager::kAnimTrackGlobalLightInRangeBall:
    case ::manager::kAnimTrackGlobalLightInRangeBox:
    case ::manager::kAnimTrackGlobalLightOutRange:
    case ::manager::kAnimTrackGlobalLightAmbient:
    case ::manager::kAnimTrackFogColExtent:
        std::memcpy(frame->translate, ps2ptr<uint8_t>(static_cast<uint32_t>(T)), 16);
        std::memcpy(frame->rotate, ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 16);
        std::memcpy(frame->scale, ps2ptr<uint8_t>(static_cast<uint32_t>(S)), 16);
        break;
    default:  // 0x40237438: no-op
        break;
    }
}

// Exact port of GetTRS_Onake_From_ObjectAnimation (RETAIL MANAGER 0x4023AC90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40236B10 -- the same body; cases keyed to the retail jump table 0x40326D10
// UPGRADED: mods -- GetTRS_Onake_From_ObjectAnimation is hookable
inline void GetTRS_Onake_From_ObjectAnimation(int32_t kf, int32_t T, int32_t R, int32_t S, int32_t E) {
    AOM_MOD_HOOK(GetTRS_Onake_From_ObjectAnimation, kf, T, R, S, E);
    using ::kernel::ps2mem::ps2ptr;
    ObjectAnimationFrame* const frame = ps2ptr<ObjectAnimationFrame>(static_cast<uint32_t>(kf));
    ::vu0::vec4f* const sVec = ps2ptr<::vu0::vec4f>(static_cast<uint32_t>(S));
    ::vu0::vec4f* const eVec = ps2ptr<::vu0::vec4f>(static_cast<uint32_t>(E));
    int32_t sel = frame->trackType;  // *(kf)
    if (static_cast<uint32_t>(sel - 1) >= 48u)
        return;  // OOR -> jr ra (no writes)

    switch (sel) {
    case ::manager::kAnimTrackLayoutObj:
    case ::manager::kAnimTrackLayoutObjDissolve:  // 0x40236b40
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->rotate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), frame->scale, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        eVec->x = frame->layout.dissolve;
        break;
    case ::manager::kAnimTrackParticle:  // 0x40236b68
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->rotate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), ::All1Vector, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        break;
    case ::manager::kAnimTrackParticleDissolve:  // 0x40236b98
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->rotate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), ::All1Vector, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        eVec->x = frame->particle.blendRatio;
        break;
    case ::manager::kAnimTrackEffectParticle:   // 0x40236bc8
    case ::manager::kAnimTrackCameraVibration:  // 0x40236c68
    case ::manager::kAnimTrackLwsTrigger:
    case ::manager::kAnimTrackSubobjSprit:  // 0x40236cf8
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->rotate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), ::All1Vector, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        break;
    case ::manager::kAnimTrackDamage:  // 0x40236bf8: `sqc2 vf0` -- R is the identity quaternion (0,0,0,1), not zero
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        ::vu0::store(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), ::vu0::VF00);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), frame->damage.size, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        break;
    case ::manager::kAnimTrackEffectSe:  // 0x40236c98: R = 0, S = All1
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), 0, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), ::All1Vector, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        break;
    case ::manager::kAnimTrackLight:
    case ::manager::kAnimTrackGameLightFlag2:
    case ::manager::kAnimTrackGameLightFlag1:
    case ::manager::kAnimTrackClipGameLightDirectional:
    case ::manager::kAnimTrackClipGameLightFlag8:
    case ::manager::kAnimTrackClipGameLightFlag10: {  // shapeC (0x40236cc0 et al.)
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->rotate, 16);
        sVec->x = frame->gameLight.range;
        sVec->y = frame->gameLight.intensity;
        sVec->w = frame->gameLight.colorR;
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        eVec->x = frame->gameLight.colorG;
        eVec->y = frame->gameLight.colorB;
        break;
    }
    case ::manager::kAnimTrackGlobalLightDistant: {  // 0x40236f08: writes R + partial S + E (no T)
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->translate, 16);
        sVec->y = frame->globalLightDistant.intensity;
        sVec->w = frame->globalLightDistant.color[0];
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        eVec->x = frame->globalLightDistant.color[1];
        eVec->y = frame->globalLightDistant.color[2];
        break;
    }
    // Default group (sels 4,10,14-25,32,48 -> 0x40236c18/c40/d28..ee0): T,R,S = raw.
    case ::manager::kAnimTrackWind:
    case ::manager::kAnimTrackWindBox:
    case ::manager::kAnimTrackDamageCylinder:
    case ::manager::kAnimTrackSubobjRoot:
    case ::manager::kAnimTrackFogColBall:
    case ::manager::kAnimTrackFogColBox:
    case ::manager::kAnimTrackFogAnim:
    case ::manager::kAnimTrackFogColBallFlag4:
    case ::manager::kAnimTrackFogColBoxFlag4:
    case ::manager::kAnimTrackFogColBallDirectional:
    case ::manager::kAnimTrackFogColBoxDirectional:
    case ::manager::kAnimTrackGlobalLightInRangeBall:
    case ::manager::kAnimTrackGlobalLightInRangeBox:
    case ::manager::kAnimTrackGlobalLightOutRange:
    case ::manager::kAnimTrackGlobalLightAmbient:
    case ::manager::kAnimTrackFogColExtent:
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(T)), frame->translate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(R)), frame->rotate, 16);
        std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(S)), frame->scale, 16);
        std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(E)), 0, 16);
        break;
    default:  // 0x40237054: 8,13,29,30,31,36,37,39-44,46,47 -> no-op
        break;
    }
}

// Exact port of renderAnimDispatch (RETAIL MANAGER 0x402808F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402784F8 -- the motion flag bits at +0x68 move up by two (24 -> 26, 17 -> 19, 18 -> 20)
// UPGRADED: mods -- renderAnimDispatch is hookable
void renderAnimDispatch(int32_t lwsObj, int32_t cameraObj, float frame, float invFrame) {
    AOM_MOD_HOOK(renderAnimDispatch, lwsObj, cameraObj, frame, invFrame);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const float f22 = frame;
    const float f20 = invFrame;

    // sp scratch buffers (byte-exact layout of the PS2 stack frame the sampler +
    // TRS helpers read/write): kf @sp+0 (>=0x50), then sp+0x60..0xb0.
    // Low-4GB arena: kfBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_kfBuf = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 0x60, 0x10);
    uint8_t* const kfBuf = reinterpret_cast<uint8_t*>(s_kfBuf);
    // Low-4GB arena: sp60 goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp60 = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const sp60 = reinterpret_cast<uint8_t*>(s_sp60);
    // Low-4GB arena: sp70 goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp70 = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const sp70 = reinterpret_cast<uint8_t*>(s_sp70);
    // Low-4GB arena: sp80 goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp80 = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const sp80 = reinterpret_cast<uint8_t*>(s_sp80);
    // Low-4GB arena: trsRot goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_trsRot = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const trsRot = reinterpret_cast<uint8_t*>(s_trsRot);
    // Low-4GB arena: trsScale goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_trsScale = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const trsScale = reinterpret_cast<uint8_t*>(s_trsScale);
    // Low-4GB arena: trsE goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_trsE = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const trsE = reinterpret_cast<uint8_t*>(s_trsE);
    const int32_t KF = static_cast<int32_t>(reinterpret_cast<uintptr_t>(kfBuf));
    ObjectAnimationFrame* const kfFrame = ps2ptr<ObjectAnimationFrame>(static_cast<uint32_t>(KF));
    const int32_t SP60 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(sp60));
    const int32_t SP70 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(sp70));
    const int32_t SP80 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(sp80));
    const int32_t trsRotAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(trsRot));
    const int32_t trsScaleAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(trsScale));
    const int32_t trsEAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(trsE));

    ::manager::ScriptLwsOriClass* const lwsOri = ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(
        reinterpret_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)))))));  // lwsObj+0x20
    ::manager::ScriptLwsOrientDefinfo* const orientDef =
        ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(lwsOri->definfo));  // motion resource holder
    const int32_t ccAddr = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)))));  // charClass (lwsObj+0x90)
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccAddr));
    ::manager::AnimationClass* const animClass = &cc->animation;

    const int32_t motNode0 = static_cast<int32_t>(animClass->curAnimation.addr);  // *(charClass+0x1c0)
    const int32_t optNodeArr = orientDef->optionNodes;                            // option-node array base
    const int32_t nodeTrsArr = lwsOri->nodeTrsArray;                              // per-node TRS array (stride 0x50)

    const int32_t val_0xc8 = (motNode0 != 0) ? GetMotKToMotP(motNode0) : 0;  // anim resource

    std::memcpy(cc->motionBasicVelocity, ::ZeroVector, 16);
    int32_t val_0xcc = -1;                          // type-14 node index
    const int32_t val_0xd0 = orientDef->nodeCount;  // node count (main loop)
    bool hasAdditionalRootDyn = false;

    std::memcpy(cc->prevPrevPos,
                ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(cc->layout.prevPosPtr.addr))), 16);
    // De-hooked 1-arg body performs the flag-0x20 CopyMultiMatrix tail itself.
    UpdateLayoutClassPastGeometry((&cc->layout));
    std::memcpy(cc->prevCollisionFinderPos, cc->collisionFinderPos, 16);

    const int32_t motNode = static_cast<int32_t>(animClass->curAnimation.addr);  // reload
    if (motNode == 0)
        return;
    cc->latestMotion = motNode;
    const int32_t curMotion = motNode;
    ::manager::MotionKind* const curMotionKind = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotion));
    if (curMotion == -0x50)
        return;  // (s6+0x50 == 0)

    bool doBody = true;
    if (((curMotionKind->motionFlags >> 26) & 3) == 3) {
        if (cc->motionShifted != 0) {
            if (curMotion != animClass->lastMotion)
                lwsOri->motionPassCount = 0;
        }
        int32_t c = lwsOri->motionPassCount;
        if (c < 2)
            lwsOri->motionPassCount = c + 1;
        else
            doBody = false;
    }

    if (doBody) {
        // s1 = decode packed-ref @ (s6+8) (the FK base-quat resource).
        int32_t s1res = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&curMotionKind->rootDynamics));
            const ::kernel::ps2mem::BackRef<void> tag = curMotionKind->rootDynamics;
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                s1res = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                             tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
        }

        const int32_t ptr34 = orientDef->hasOptionNode;
        if (ptr34 != 0) {
            const int32_t t0node = animClass->lastMotion;  // *(cc+0x1c4)
            if (t0node == 0)
                return;
            // scan val_0xc8 node array for the first type-14 node -> val_0xcc.
            const ::manager::AnimObjResource* const animRes =
                ps2ptr<const ::manager::AnimObjResource>(static_cast<uint32_t>(val_0xc8));
            const int32_t nCount = animRes->nodeCount;
            if (nCount > 0) {
                const ::manager::AnimObjResourceNode* const nBase =
                    ps2ptr<const ::manager::AnimObjResourceNode>(animRes->nodeRecs);
                for (int32_t i = 0; i < nCount; i++) {
                    if (nBase[i].nodeType == ::manager::kAnimObjNodeOption) {
                        val_0xcc = i;
                        break;
                    }
                }
            }
            if (cc->motionShifted != 0) {
                const int32_t a3res = (t0node != 0) ? GetMotKToMotP(t0node) : 0;
                // GetMotionNS_RootShiftInfo (0x40238618): a0=sp60,a1=sp70,a2=val_0xc8,
                //   a3=a3res,t0=val_0xcc, f12..f16 = *(s5+8/0xc/0x10/0x14), invFrame.
                GetMotionNS_RootShiftInfo(ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)),
                                          reinterpret_cast<float*>(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70))),
                                          ps2ptr<uint8_t>(static_cast<uint32_t>(val_0xc8)),
                                          ps2ptr<uint8_t>(static_cast<uint32_t>(a3res)), val_0xcc,
                                          animClass->animationFrame, animClass->pastAnimationFrame,
                                          animClass->shiftAnimationFrame, animClass->shiftPastAnimationFrame, f20);
            } else {
                // GetMotionNS_RootInfo (0x40238560): a0=sp60,a1=sp70,a2=val_0xc8,
                //   a3=val_0xcc, f12=*(s5+8),f13=*(s5+0xc),f14=invFrame.
                GetMotionNS_RootInfo(ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)),
                                     reinterpret_cast<float*>(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70))),
                                     ps2ptr<uint8_t>(static_cast<uint32_t>(val_0xc8)), val_0xcc,
                                     animClass->animationFrame, animClass->pastAnimationFrame, f20);
            }
        } else {
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)), VF00);
            std::memset(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70)), 0, 16);
        }

        // resourceRot (0x40239298): a0=*(cc+0x2cc), a1=sp60, a2=sp70, a3=*(s6+0x34), t0=0.
        resourceRot(static_cast<int32_t>(cc->motionFrameQuaternions), ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)),
                    SP70, curMotionKind->rootRotMode, 0);

        // VU0: sp60.xyz *= cc+0x90 ; sp70.xyz *= cc+0x90 ; sp70.xyz *= (cc+0x55c).x ;
        //      cc+0x9d0 = sp70 * f22 (broadcast x, all 4 lanes).
        {
            vec4f sc = load(cc->layout.scale);
            vec4f a = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)));
            a = {a.x * sc.x, a.y * sc.y, a.z * sc.z, a.w};
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)), a);
            vec4f b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70)));
            b = {b.x * sc.x, b.y * sc.y, b.z * sc.z, b.w};
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70)), b);
            float s55c = cc->rootScaleRatio;
            b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70)));
            b = {b.x * s55c, b.y * s55c, b.z * s55c, b.w};
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70)), b);
            b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP70)));
            b = {b.x * f22, b.y * f22, b.z * f22, b.w * f22};
            store(cc->motionBasicVelocity, b);
        }

        // 0x400c8808..0x400c888c: GetCharaRootDynamics(a0=lwsObj, a1=s1res, a2, a3, t0=sp60,
        //   t1=sp70, f12=*(s6+0x70), f13, f14=f22, f15=f20).
        {
            uint32_t flags = curMotionKind->motionFlags;
            if (((flags >> 26) & 1) == 0 && cc->motRootDyn != 0) {
                const bool useFinder = ((flags >> 19) & 1) ? cc->collisionFinderCapacity != 0 : false;
                const int32_t a3 = static_cast<int32_t>((flags >> 20) & 1);
                const float unusedArg70 = curMotionKind->unused_70;
                const float rootInterpRatio = (lwsDemoOrientInterpFlag() != 0) ? cc->motInterpRatio : 1.0f;
                uint32_t b12, b13, b14, b15;
                std::memcpy(&b12, &unusedArg70, 4);
                std::memcpy(&b13, &rootInterpRatio, 4);
                std::memcpy(&b14, &f22, 4);
                std::memcpy(&b15, &f20, 4);
                GetCharaRootDynamics(b12, b13, b14, b15, lwsObj, s1res, useFinder, a3,
                                     ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)), sp70);
            }
        }

        // computeNode0Base: node-0 base transform — writes cc+0x40 and cc+0x80.
        // Full port in compute_node0_base.h (140 VU0 instructions).
        computeNode0Base(cc, cc, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(curMotion)));

        // ---- cc+0x3ec addition-motion scan -> hasAdditionalRootDyn (0x402788a0..8960) ----
        const int32_t n3ec = cc->additionMotionCount;
        if (n3ec > 0) {
            const int32_t base308 = cc->additionMotions;
            for (int32_t i = 0; i < n3ec; i++) {
                const ::manager::AdditionMotion* const entry =
                    ps2ptr<const ::manager::AdditionMotion>(static_cast<uint32_t>(base308 + i * 0x80));
                if (entry->state >= 0) {
                    int32_t resolved = 0;
                    {
                        const ::manager::MotionKind* const entryMotion =
                            ps2ptr<const ::manager::MotionKind>(static_cast<uint32_t>(entry->curAnimation));
                        const uint32_t ref =
                            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&entryMotion->rootDynamics));
                        const ::kernel::ps2mem::BackRef<void> tag = entryMotion->rootDynamics;
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != undef)
                            resolved = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                            tag.index() *
                                                                ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
                    }
                    if (resolved == static_cast<int32_t>(::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("MotRootDyn_ADDITIONAL")))) {
                        hasAdditionalRootDyn = true;
                        break;
                    }
                }
            }
        }

        if (hasAdditionalRootDyn) {
            // zero *(cc+0x2d8) array of *(s0res+0x30) x 16 bytes.
            const int32_t p2d8 = static_cast<int32_t>(cc->snapNodeQuaternions);
            const int32_t cnt = orientDef->nodeCount;
            for (int32_t i = 0; i < cnt; i++)
                store(ps2ptr<uint8_t>(static_cast<uint32_t>(p2d8 + i * 16)), VF00);
            // 0x400c89c8: t1 and t2 both carry the node count (t2 = t1 in the delay slot).
            walkLwsDemoOrientSecondary(
                reinterpret_cast<uint8_t*>(&cc->layout.rootPos[0]), ps2ptr<uint8_t>(static_cast<uint32_t>(SP80)),
                ps2ptr<uint8_t>(static_cast<uint32_t>(p2d8)), cc,
                ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(
                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MotRootDyn_ADDITIONAL"))))),
                cnt, cnt, f20);
        }

        // *(cc+0x460) = *( *(cc+0x13c) )  (lq/sq).
        std::memcpy(cc->rootQuaternion,
                    ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(cc->layout.quatPtr.addr))), 16);

        if (orientDef->hasOptionNode != 0) {
            GetMotionNS_RootDirInfo(reinterpret_cast<float*>(ps2ptr<uint8_t>(static_cast<uint32_t>(SP80))), val_0xc8,
                                    animClass->animationFrame, val_0xcc);
            vec4f vf11 = load(cc->rootQuaternion);
            vec4f vf12 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP80)));
            store(cc->rootQuaternion, quat_mul(vf12, vf11));  // 40278a38
        }

        // sp80 = sp60 with xyz negated (0x400C8A58 vmulbc.xyz.x keeps w).
        {
            vec4f v = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP60)));
            v = vmulbc_xyz_x(v, vsubbc_w(VF00, VF00));
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(SP80)), v);
        }

        // 0x40278A60..0x40278AE8: *(cc+0x450) = the rows of R(*(cc+0x13c)) combined by sp80's
        // lanes (R^T v) + *(cc+0x134) (w forced to 1) * v.w.
        {
            const int32_t q13c = static_cast<int32_t>(cc->layout.quatPtr.addr);
            const int32_t p134 = static_cast<int32_t>(cc->layout.posPtr.addr);
            const vec4f vf8 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(SP80)));
            vec4f vf18 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(p134)));
            vf18 = vmove_w(vf18, VF00);
            vec4f vf11 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(q13c)));
            vec4f vf10{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
            vf12.x = VF00.x + VF00.w;
            vf12.y = VF00.y + VF00.w;
            vf12.z = VF00.z + VF00.w;
            vec4f ac = vopmula(vf11, vf12);
            {
                const vec4f t = vmadd(ac, VF00, VF00);
                vf11.x = t.x;
                vf11.y = t.y;
                vf11.z = t.z;
            }
            {
                const vec4f t = vmadd(ac, vf11, vf12);
                vf10.x = t.x;
                vf10.y = t.y;
                vf10.z = t.z;
            }
            {
                const vec4f t = vmul(vf11, vf10);
                vf13.x = t.x;
                vf13.y = t.y;
                vf13.z = t.z;
            }
            ac = vopmula(vf11, vf10);
            {
                const vec4f t = vmaddbc_w(ac, vf10, vf11);
                vf15.x = t.x;
                vf15.y = t.y;
                vf15.z = t.z;
            }
            {
                const vec4f t = vmsubbc_w(ac, vf10, vf11);
                vf16.x = t.x;
                vf16.y = t.y;
                vf16.z = t.z;
            }
            ac = vopmula(vf13, vf12);
            {
                const vec4f t = vmadd(ac, vf13, vf12);
                vf17.x = t.x;
                vf17.y = t.y;
                vf17.z = t.z;
            }
            ac = vopmula(vf15, vf12);
            {
                const vec4f t = vmadd(ac, VF00, VF00);
                vf15.x = t.x;
                vf15.y = t.y;
                vf15.z = t.z;
            }
            {
                const vec4f t = vsub(vf12, vf17);
                vf14.x = t.x;
                vf14.y = t.y;
                vf14.z = t.z;
            }
            vf17 = vmove_yz(vf17, vf14);
            vf14 = vmove_y(vf14, vf16);
            vf16 = vmove_y(vf16, vf15);
            vf15 = vmove_y(vf15, vf17);
            vf14 = vmove_z(vf14, vf15);
            vf15 = vmove_z(vf15, vf16);
            vf16 = vmove_z(vf16, vf17);
            ac = vmulabc_x(vf14, vf8);
            ac = vmaddabc_y(ac, vf15, vf8);
            ac = vmaddabc_z(ac, vf16, vf8);
            store(cc->rootBasePos, vmaddbc_w(ac, vf18, vf8));
        }

        // GetCharaRootDynamicsAfter when flag bit 26 is clear:
        //   a0=cc, a1=s1res, f12=f22, f13=f20 ; then *(cc+0x428)=s1res.
        if (((curMotionKind->motionFlags >> 26) & 1) == 0) {
            GetCharaRootDynamicsAfter(ps2ptr<uint8_t>(static_cast<uint32_t>(ccAddr)), s1res, f22, f20);
            cc->motRootDyn = s1res;
        }

        // regularizeMatAry(*(cc+0x2d8), 1).
        regularizeMatAry(
            ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(cc->snapNodeQuaternions))), 1);

        bool holdPose = false;
        const float interpRatio = cc->motInterpRatio;
        const int32_t fkMatArr = static_cast<int32_t>(cc->snapNodeQuaternions);  // s1 REASSIGNED to the FK matrix array
        if (interpRatio < 1.0f)
            cc->motionMatrixValid = 0;

        // UpdateLayoutClassSimpleGeometry(cc, f20).
        UpdateLayoutClassSimpleGeometry(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ccAddr)), f20);

        if (val_0xd0 > 0) {
            int32_t trsCursor = nodeTrsArr;
            int32_t optNodeCursor = optNodeArr;
            int32_t fkCursor = fkMatArr;
            for (int32_t nodeIdx = 0; nodeIdx < val_0xd0; nodeIdx++) {
                // GetObjectAnimationFloatFrame(f12=*(s5+8),f13=*(s5+0xc),out=kf,res=val_0xc8,idx=s4).
                GetObjectAnimationFloatFrame(
                    animClass->animationFrame, animClass->pastAnimationFrame,
                    reinterpret_cast<::manager::ObjectAnimationFrame*>(ps2ptr<uint8_t>(static_cast<uint32_t>(KF))),
                    reinterpret_cast<const ::manager::AnimObjResource*>(
                        ps2ptr<uint8_t>(static_cast<uint32_t>(val_0xc8))),
                    nodeIdx);

                ::manager::ScriptLwsOriNodeTrs* const s2Rec =
                    ps2ptr<::manager::ScriptLwsOriNodeTrs>(static_cast<uint32_t>(trsCursor));
                const int32_t sel = kfFrame->trackType;
                // 216(sp) is zeroed once before the loop (0x40280F2C) and only ever set to 1 inside it.

                // byte-gate table @0x40318280 (sels {1,5,6,27,28,33,34,35}).
                const uint8_t gate = *reinterpret_cast<uint8_t*>(ps2ptr<uint8_t>(
                    static_cast<uint32_t>(static_cast<std::int32_t>(cell::manager::lwsDemoOrientSelGate) + sel)));
                if (gate != 0) {
                    GetTRS_Onake_From_ObjectAnimation(KF, SP80, trsRotAddr, trsScaleAddr, trsEAddr);
                    // 0x40280fb4: lui/ori 0x47434600 = 49990.0f
                    if (reinterpret_cast<const float*>(trsScale)[1] >= 49990.0f) {  // scale.y sentinel: hold node pose
                        holdPose = true;
                        SetTRS_Onake_From_ObjectAnimation(
                            KF, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->pos)),
                            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->quat)),
                            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->scale)),
                            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->dissolve)));
                    }
                }

                if (!holdPose) {
                    if (interpRatio < 1.0f) {
                        // 0x400c8c00..0x400c8c40: a0 = kf, a1..t0 = the node slots, f12 = f21;
                        // the normalize after it is of the node's quat slot, not the kf's.
                        InterPOrObjectAnimation(ps2ptr<uint8_t>(static_cast<uint32_t>(KF)), s2Rec->pos, s2Rec->quat,
                                                s2Rec->scale, s2Rec->dissolve, interpRatio);
                        {  // 0x400C8C20
                            const vec4f vf14 = load(s2Rec->quat);
                            vec4f vf15 = vmul(vf14, vf14);
                            vf15 = vmove_x(vf15, vaddbc_y(vf15, vf15));
                            vf15 = vmove_x(vf15, vaddbc_z(vf15, vf15));
                            vf15 = vmove_x(vf15, vaddbc_w(vf15, vf15));
                            store(s2Rec->quat, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
                        }
                    }
                }
                // 0x40280FF4 bnel: a set hold flag still reaches the 0x40281060 scale test.
                if (lwsOri->quatBlend != 1.0f)
                    quatAxisDispatch(ps2ptr<uint8_t>(static_cast<uint32_t>(KF)),
                                     lwsOri->quatBlend);  // 0x4028106C

                const int32_t objS2 = s2Rec->object;
                if (objS2 != 0) {
                    if (hasAdditionalRootDyn && static_cast<uint32_t>(sel - 1) < 45u) {
                        // Jump table @0x40318440: these entries land on 0x400C8CA0, the rest on 0x400C8CDC.
                        switch (sel) {
                        case ::manager::kAnimTrackLayoutObj:
                        case ::manager::kAnimTrackParticle:
                        case ::manager::kAnimTrackWind:
                        case ::manager::kAnimTrackLayoutObjDissolve:
                        case ::manager::kAnimTrackLight:
                        case ::manager::kAnimTrackCameraVibration:
                        case ::manager::kAnimTrackLwsTrigger:
                        case ::manager::kAnimTrackEffectParticle:
                        case ::manager::kAnimTrackSubobjSprit:
                        case ::manager::kAnimTrackParticleDissolve: {
                            const vec4f vf11 = load(kfFrame->rotate);
                            const vec4f vf12 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(fkCursor)));
                            store(kfFrame->rotate, quat_mul(vf12, vf11));
                            break;
                        }
                        default:
                            break;
                        }
                    }
                    // 0x400c8cdc..0x400c8d50
                    int32_t refC8Rec = 0;
                    {
                        const uint32_t ref =
                            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&curMotionKind->refC8));
                        const ::kernel::ps2mem::BackRef<void> tag = curMotionKind->refC8;
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != undef)
                            refC8Rec = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                            tag.index() *
                                                                ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
                    }
                    geometryUpdateDispatcher(
                        ps2ptr<uint8_t>(static_cast<uint32_t>(objS2)), ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)),
                        ps2ptr<uint8_t>(static_cast<uint32_t>(KF)), ps2ptr<uint8_t>(static_cast<uint32_t>(cameraObj)),
                        ps2ptr<uint8_t>(static_cast<uint32_t>(optNodeCursor)),
                        ps2ptr<uint8_t>(static_cast<uint32_t>(trsCursor)),
                        ps2ptr<uint8_t>(static_cast<uint32_t>(refC8Rec)),
                        ps2ptr<uint8_t>(static_cast<uint32_t>(lwsOri->lwsDef)), f22, f20);
                } else {
                    // 0x400c8d60..0x400c8de8: a0 reloads *(s2loop), still 0 here.
                    if (IsNonISysObjTypeRes(
                            ps2ptr<::manager::ScriptLwsOriOptionNode>(static_cast<uint32_t>(optNodeCursor))->type) !=
                        0) {
                        int32_t refC8Rec = 0;
                        {
                            const uint32_t ref =
                                static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&curMotionKind->refC8));
                            const ::kernel::ps2mem::BackRef<void> tag = curMotionKind->refC8;
                            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                            if (base != 0 && base != undef)
                                refC8Rec = static_cast<int32_t>(
                                    ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
                        }
                        geometryUpdateDispatcher(ps2ptr<uint8_t>(static_cast<uint32_t>(s2Rec->object)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(KF)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(cameraObj)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(optNodeCursor)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(trsCursor)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(refC8Rec)),
                                                 ps2ptr<uint8_t>(static_cast<uint32_t>(lwsOri->lwsDef)), f22, f20);
                    }
                }

                if (!holdPose) {
                    // FINAL node-TRS WRITE: extract sampled kf -> node slots.
                    GetTRS_Onake_From_ObjectAnimation(
                        KF, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->pos)),
                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->quat)),
                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->scale)),
                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s2Rec->dissolve)));
                }

                trsCursor += 0x50;
                optNodeCursor += 0xc;
                fkCursor += 0x10;
            }
        }

        // post-loop fixups (0x40278e30).
        cc->motionNodeMatrices = static_cast<int32_t>(cc->layout.nodeMatrices2.addr);
        cc->motionNodeQuaternions = static_cast<int32_t>(cc->layout.nodeQuats.addr);
        cc->motionMatrixValid = 1;
    }

    // tail (0x40278e48).
    UpdateCharacterClassGeometry(ps2ptr<uint8_t>(static_cast<uint32_t>(ccAddr)));
    acceptMotionShiftFunc(lwsObj);
}

}  // namespace manager
