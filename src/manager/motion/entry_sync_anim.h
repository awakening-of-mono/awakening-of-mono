#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::createPartition (32-bit geo-block backing)
#include "../character/character_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

extern int DldSysUndefSymbol;
int32_t GetMotionResourceFrames(int32_t motionPtr);
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec);
void* CreateScriptAnimationSequence(std::uint8_t* seqParams);
inline void SetScariptAnimationObjMotSyncSlotId(int objPtr, int slotId);
int32_t PlayScriptAnimationSequence(int32_t animContext, int32_t cleanupObj, int32_t startFrame, int32_t mode);
inline void SetScriptAnimationObjChildEntryGroup(int objPtr, int group);
inline int ExecMotionSyncAnimation(void* parentObj, void* syncData, float blendWeight, float timeDelta);
inline void EntryScriptAnimationObjJudgeVolumeGroup(int32_t obj, uint8_t* volumeGroup);

// Exact port of entrySyncAnim (RETAIL MANAGER 0x402584E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402538F0 -- character class and script-anim sequence block offsets
// UPGRADED: mods -- entrySyncAnim is hookable
inline void entrySyncAnim(float timeScale, int32_t parentLink, int32_t charObj, int32_t motionDef, int32_t slotId) {
    AOM_MOD_HOOK(entrySyncAnim, timeScale, parentLink, charObj, motionDef, slotId);
    const ::kernel::ps2mem::BackRef<void>* resPtr =
        &::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(motionDef))->syncAnimA;
    for (int32_t iter = 1; iter >= 0; iter--) {
        // Resolve resource handle
        const ::kernel::ps2mem::BackRef<void> val = *resPtr;
        int32_t c =
            val.back() ? *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(resPtr) - val.back()) : 0;
        int32_t resolved =
            (c && c != DldSysUndefSymbol)
                ? static_cast<int32_t>(
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(c))->dataAdrs +
                      val.index() *
                          ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(c))->type->recordSize)
                : 0;

        if (resolved != 0) {
            ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(
                    GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj))))));
            // sp+0 geo block — 32-bit-handle-backed (see banner).  Thread-local: the
            // create path consumes it synchronously (copied into the created obj).
            static thread_local uintptr_t s_geoScratch = ::kernel::ps2mem::createPartition(0x40 + 0x40, 0x40);
            const int32_t geoBuf = static_cast<int32_t>(static_cast<uint32_t>(s_geoScratch));
            SetGeometryPointerNodePosState(
                reinterpret_cast<::manager::GeometryPointer*>(s_geoScratch), charObj, -1,
                ::kernel::ps2mem::ps2ptr<float>(cell::kernel::IdentityQuaternion),  // IdentityQuaternion
                ::kernel::ps2mem::ps2ptr<float>(cell::kernel::ZeroPoint));          // ZeroPoint
            int32_t seqParams[11];
            seqParams[0] = resolved;
            seqParams[1] = ::kernel::rootPtn;
            seqParams[2] = geoBuf;
            seqParams[3] = 0;
            seqParams[4] = 0;
            seqParams[5] = 0;
            seqParams[6] = charObj;
            seqParams[7] = cc->animSequenceThreadEntry;
            seqParams[8] = 0;
            seqParams[9] = 0;
            seqParams[10] = -1;
            int32_t seq = static_cast<int32_t>(static_cast<uint32_t>(
                reinterpret_cast<uintptr_t>(CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(seqParams)))));
            if (seq != 0) {
                SetScariptAnimationObjMotSyncSlotId(seq, slotId);
                PlayScriptAnimationSequence(seq, 0, -1, 2);
                SetScriptAnimationObjChildEntryGroup(seq, parentLink);
                ExecMotionSyncAnimation(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(seq))),
                                        nullptr, timeScale, ::vu0::ps2_div(1.0f, timeScale));
                EntryScriptAnimationObjJudgeVolumeGroup(seq, cc->judgeVolumeClass);
                ::kernel::isysAddGroupWithLinkParam(seq, parentLink, 0, 0);
            }
        }
        resPtr++;
    }
}

// Exact port of checkShift (RETAIL MANAGER 0x40258768)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253B80 -- character class offsets
// UPGRADED: mods -- checkShift is hookable
inline int32_t checkShift(int32_t shiftEntry, int32_t outParams, int32_t charClassRaw, int32_t* motionDef) {
    AOM_MOD_HOOK(checkShift, shiftEntry, outParams, charClassRaw, motionDef);
    ::manager::CharacterClass* const charClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClassRaw));
    const ::manager::AnimationClass* const anim = reinterpret_cast<const ::manager::AnimationClass*>(motionDef);
    const ::manager::MotionOrient* const ent =
        ::kernel::ps2mem::ps2ptr<::manager::MotionOrient>(static_cast<std::uint32_t>(shiftEntry));
    ::manager::MotionChangeState* const out =
        ::kernel::ps2mem::ps2ptr<::manager::MotionChangeState>(static_cast<std::uint32_t>(outParams));
    int32_t motDef = static_cast<int32_t>(anim->curAnimation.addr);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fsub;
    using ::vu0::ps2_fmul;
    // Folds the four identical inlined resolves at 0x400a3c84, 0x400a3cec, 0x400a3f34 and 0x400a3f9c.
    auto resolve = [&](uint32_t addr) -> int32_t {
        const ::kernel::ps2mem::BackRef<void> v = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(addr);
        int32_t c = v.back() ? *::kernel::ps2mem::ps2ptr<int32_t>(addr - v.back()) : 0;
        if (!c || c == DldSysUndefSymbol)
            return 0;
        const ::kernel::SheetHeader* const h =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(c));
        return static_cast<int32_t>(h->dataAdrs + v.index() * h->type->recordSize);
    };
    if (motDef == -0x50) {
        out->shiftTime = 0.0f;
        out->shiftFound = 1;
        out->shiftFrame = 0.0f;
    } else {
        int32_t totalFrames = GetMotionResourceFrames(motDef + 0x50);  // jal 0x40237528
        float blendParam = ent->shiftFrame;
        if (blendParam < 100000.0f) {
            if (blendParam < 0.0f || ps2_fmul(blendParam, anim->motionStretchRatio) < 0.0f) {
                // Negative-blend branch (disasm reloc2 0x400a3c00..0x400a3d64). Has its OWN
                // resolve tail (0x400a3c84..) ending in outParams+0x28 = 0 (sw zero,40(s1)
                // @0x400a3d64), and returns v0=1 (addiu v0,1 @0x400a3d44).
                if (anim->motionEnd == 0)
                    return 0;  // beq v0,zero @0x400a3c04 -> return 0
                // speed = (float)(int32)motDef[0x5c] * cc[0x364] * motionDef[7] * cc[0x514].
                //   lwc1 f0,92(s4)@0x400a3c0c + cvt.s.w f0,f0@0x400a3c10 => INT->float
                //   (NOT a raw-bits reinterpret; matches the positive f3==0 sub-branch).
                float speed =
                    ps2_fmul(ps2_fmul(ps2_fmul(static_cast<float>(::kernel::ps2mem::ps2ptr<::manager::MotionKind>(
                                                                      static_cast<std::uint32_t>(motDef))
                                                                      ->frameRate),
                                               charClass->motionSpeedScale),
                                      anim->motionSpeed),
                             charClass->motionPlaySpeedRatio);
                float invSpeed = (speed == 0.0f) ? 0.0f : ::vu0::ps2_div(1.0f, speed);
                out->shiftFound = 1;                                        // sw v0,8(s1); v0=1 (unconditional)
                out->shiftFrame = static_cast<float>(totalFrames);          // swc1 f1,16(s1)
                out->shiftTime = ps2_fmul(anim->animationFrame, invSpeed);  // swc1 f0,12(s1)
                // Negative-branch OWN tail (0x400a3c84..0x400a3d64):
                out->nextMotion = static_cast<uint32_t>(
                    resolve(static_cast<uint32_t>(shiftEntry + offsetof(::manager::MotionOrient, toMotion))));
                out->shiftKind = static_cast<uint32_t>(
                    resolve(static_cast<uint32_t>(shiftEntry + offsetof(::manager::MotionOrient, oriKind))));
                out->interpFrames = ent->interpFramesBits;
                out->shiftCallback = ent->shiftCallback;
                out->shiftCallbackArg =
                    static_cast<uint32_t>(shiftEntry + offsetof(::manager::MotionOrient, shiftCallbackParam));
                out->shiftByFrame = 0;  // sw zero,40(s1)
                return 1;               // v0=1 @0x400a3d44
            } else {
                float scaledBlend = ps2_fmul(blendParam, anim->motionStretchRatio);
                float endFrame = anim->play;
                // c.ole.s f3,f2 ; bc1f 0x400a4018 (v0=0) -> return 0 unless f3 <= endFrame
                if (scaledBlend > endFrame)
                    return 0;
                // c.eq.s f3,f4 ; bc1f 0x400a3e28 (BC1FL, raw 0x4502002b): taken when f3 != 0.
                if (scaledBlend == 0.0f) {
                    // f3 == 0 sub-branch (0x400a3d80): inverse speed, wrapped+clamped shift.
                    float speed =
                        ps2_fmul(ps2_fmul(ps2_fmul(static_cast<float>(::kernel::ps2mem::ps2ptr<::manager::MotionKind>(
                                                                          static_cast<std::uint32_t>(motDef))
                                                                          ->frameRate),
                                                   charClass->motionSpeedScale),
                                          anim->motionSpeed),
                                 charClass->motionPlaySpeedRatio);
                    // BC1TL at 0x400a3da4 (raw 0x45030008): invSpeed(f3)=0 only when speed==0.
                    float invSpeed = (speed == 0.0f) ? 0.0f : ::vu0::ps2_div(1.0f, speed);
                    // shift = motionDef[2] - motionDef[3]
                    float shift = ps2_fsub(anim->animationFrame, anim->pastAnimationFrame);
                    // BC1FL at 0x400a3ddc (raw 0x45020004): shift>=0 runs a no-op (+0.0) filler
                    // in the delay slot; shift<0 nullifies it and adds totalFrames (wrap).
                    shift = (shift < 0.0f) ? ps2_fadd(shift, static_cast<float>(totalFrames)) : ps2_fadd(shift, 0.0f);
                    // BC1FL at 0x400a3df8 (raw 0x45020001): clamp to >= 0 (f0 stays 0 when shift<0).
                    float clampedShift = (shift < 0.0f) ? 0.0f : shift;
                    out->shiftFound = 1;
                    out->shiftTime = ps2_fmul(clampedShift, invSpeed);
                    out->shiftFrame = anim->pastAnimationFrame;
                } else {
                    // f3 != 0 sub-branch (0x400a3e28): f1 = motionDef[3] arrives via the
                    // BC1FL delay slot at 0x400a3d7c. lo = motionDef[6]-(motionDef[6]-m3),
                    // computed as two subtractions to match the disasm exactly.
                    float m3 = anim->pastAnimationFrame;
                    float lo = ps2_fsub(endFrame, ps2_fsub(endFrame, m3));
                    // BC1FL at 0x400a3e34 (raw 0x45020001): mov.s f1,f3 only when f3>=lo;
                    // otherwise f1 keeps the delay-loaded motionDef[3].
                    float shiftFrame = (scaledBlend < lo) ? m3 : scaledBlend;
                    out->shiftFrame = shiftFrame;
                    out->shiftFound = 1;
                    out->shiftTime = 0.0f;
                }
            }
        } else {
            float blendOfs = ps2_fmul(ps2_fsub(blendParam, 100000.0f), anim->motionStretchRatio);
            // f2 = motionDef[0x18] - *(float*)(charClass+0x424)  (lwc1 f0,1060(s2)@0x400a3e5c)
            float playDelta = ps2_fsub(anim->play, charClass->lastRequestedMotionPlay);
            float frameShift = ps2_fsub(playDelta, blendOfs);  // sub.s f6,f2,f3 @0x400a3e78
            // f4 = motionDef[0x08] - f6 (sub.s f1,f4,f6 @0x400a3e7c); BC1FL @0x400a3e84
            //   (raw 0x45020004): f1>=0 runs delay `add.s f4,f1,f0`(+0.0)=>f4=f1; f1<0
            //   nullifies it and adds (float)totalFrames (wrap).
            float shiftedFrame = ps2_fsub(anim->animationFrame, frameShift);
            float wrappedFrame = (shiftedFrame < 0.0f) ? ps2_fadd(shiftedFrame, static_cast<float>(totalFrames))
                                                       : ps2_fadd(shiftedFrame, 0.0f);
            // c.ole.s f3,f2 ; bc1f 0x400a4018 @0x400a3e9c (delay addiu v0,zero,2) =>
            //   RETURN 2 when f3 > f2 (skips the whole tail: outParams+0x14..+0x28 UNWRITTEN).
            if (blendOfs > playDelta)
                return 2;
            // speed = (float)(int32)motDef[0x5c] * cc[0x364] * motionDef[7] * cc[0x514]
            //   (lwc1 f0,92(s4)+cvt.s.w @0x400a3ea4).
            float speed = ps2_fmul(ps2_fmul(ps2_fmul(static_cast<float>(::kernel::ps2mem::ps2ptr<::manager::MotionKind>(
                                                                            static_cast<std::uint32_t>(motDef))
                                                                            ->frameRate),
                                                     charClass->motionSpeedScale),
                                            anim->motionSpeed),
                                   charClass->motionPlaySpeedRatio);
            // BC1TL @0x400a3ecc (raw 0x45030008): speed==0 -> invSpeed=0; else 1.0/speed.
            float invSpeed = (speed == 0.0f) ? 0.0f : ::vu0::ps2_div(1.0f, speed);
            out->shiftFound = 1;                              // sw v0(=1),8(s1)
            out->shiftFrame = wrappedFrame;                   // swc1 f4,16(s1)@0x400a3f00
            out->shiftTime = ps2_fmul(frameShift, invSpeed);  // swc1 f0,12(s1)@0x400a3f10
        }
    }
    // Common tail (0x400a3f34..0x400a4014) — reached by motDef==-0x50, positive-blend,
    // and extended-blend (NOT the negative branch, NOT the extended-blend return-2 exit).
    // Ends with outParams+0x28 = 1 (sw a0(=1),40(s1)@0x400a400c) and returns v0=1.
    out->nextMotion =
        static_cast<uint32_t>(resolve(static_cast<uint32_t>(shiftEntry + offsetof(::manager::MotionOrient, toMotion))));
    out->shiftKind =
        static_cast<uint32_t>(resolve(static_cast<uint32_t>(shiftEntry + offsetof(::manager::MotionOrient, oriKind))));
    out->interpFrames = ent->interpFramesBits;
    out->shiftCallback = ent->shiftCallback;
    out->shiftCallbackArg = static_cast<uint32_t>(shiftEntry + offsetof(::manager::MotionOrient, shiftCallbackParam));
    out->shiftByFrame = 1;
    return 1;
}

}  // namespace manager
