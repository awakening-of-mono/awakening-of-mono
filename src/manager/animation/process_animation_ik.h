#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

#include <cstdint>
#include "net_mirror_backend.h"
#include "../geometry/script_obj_def_struct.h"
#include "../motion/motion_kind_struct.h"
#include "../motion/motion_ik_struct.h"
#include <cstring>
#include <cstdio>   // [pa-ik] deform diag
#include <cstdlib>  // [pa-ik] deform diag (getenv)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"

namespace manager {

int32_t charrootdyn_getMotionRootInfo(uint32_t rootOffset, uint32_t rootMove, uint32_t obj, uint32_t motionRes,
                                      float rootMotionScale);  // charrootdyn_getMotionRootInfo
// GetMotionIntFrame (0x402351c0): a0=*(s1+0x2cc) a1=s4 a2=(int)f20 a3=s8(=*(s354+4))
void GetMotionIntFrame(uint32_t mot, uint32_t s4, int32_t iframe, uint32_t s354_4);  // GetMotionIntFrame
// GetMotionRootInfo (0x402378f8): TRUE 3-GPR ABI (prologue 0x400878f8: s2=a0,
//   s0=a1, s1=a2). a0=s3 a1=s2 a2=s4 f12=f20 f13=*(ptr0x1c0+0xc) f14=f21.
void GetMotionRootInfo(uint32_t a0, uint32_t a1, uint32_t a2, float f12, float f13, float f14);  // GetMotionRootInfo
// GetMotionFloatFrame (0x40236158): a0=*(s1+0x2cc) a1=s4 a2=ptr0x354 f12=f20
void GetMotionFloatFrame(uint32_t mot, uint32_t s4, uint32_t s354, float f12);  // GetMotionFloatFrame
// GetMotionRootIntFrame (0x402353c0): TRUE ABI is 3 args - a0=s3, a1=s4, a2=(int)f20.
//   The old 4th slot (a3=s8) was a PHANTOM: 400853e0 `lw a3,0(a1)` overwrites a3 before any
//   read, so a3 is callee scratch holding *(a1), never an incoming argument.
void GetMotionRootIntFrame(uintptr_t out, uint32_t motionRes, int32_t frameIdx);  // 0x402353c0
// GetDissolveAnimation (0x40238a20): a0=s4 a1=(int)f20 -> float
float GetDissolveAnimation(uint32_t s4, int32_t iframe);  // GetDissolveAnimation
// GetMorphAnimation (0x402391b0): a0=s4 f12=f20 -> float
float GetMorphAnimation(float frame, const uint32_t* motionRes);
// GetMotionRootDirInfo (0x40235990): a0=s5 a1=s4 f12=f20(old int-frame) -> nonzero=hit
inline int32_t GetMotionRootDirInfo(float* out, uint8_t* resource, float frame);
// MultiGlobalQuaternionToRootSkeleton (0x402389a0): a0=s0(*(s1+0x2cc)) a1=sp+0x20 a2=ptr0x354
void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat, int32_t skelInfo);

void resourceRot(int32_t a, void* quat, int32_t c, uint32_t d, int32_t e);  // resourceRot
void AddSubGeometry(uint32_t srcPos1, float rootMotionScale, float blendWeight, float crossfadeRatio, uint32_t srcPos2,
                    uint32_t outQuatArr, uint8_t* curAnimRef, uint32_t boneData, uint8_t* scaleVec, int32_t t2,
                    uint8_t* t3, uint8_t* sp0, int32_t sp1, int32_t sp2);  // AddSubGeometry
// AddCharacterClassSubGeometries (0x40245970): (a0, a1, a2, cc, t0, t1, f12).
void AddCharacterClassSubGeometries(uint8_t* srcPos1, uint32_t srcPos2, uint32_t outQuatArr,
                                    ::manager::CharacterClass* cc, uint32_t boneData, uint32_t targetNMO,
                                    float rootMotionScale);  // 0x40245970
// UpdateLayoutClassPastGeometry (0x40270260): (cc).
void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass);  // 0x40270260

}  // namespace manager

namespace manager {

// Exact port of processAnimationIK (RETAIL MANAGER 0x40241BD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023DA58 -- the retail character class layout; motion flag bits 24/15 are 26/17
// UPGRADED: online -- a remote player on a colossus is placed on the body, not by its motion's root dynamics
// UPGRADED: mods -- processAnimationIK is hookable
int32_t processAnimationIK(uint8_t* base, float f12, float f13) {
    AOM_MOD_HOOK(processAnimationIK, base, f12, f13);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    // [pa-ik] DEFORM diag (AOM_DIAG_SCHAR): trace whether the keyframe decode (which fills
    // cc+0x2cc) runs for the player.  cc+0x2cc was proven (0,0,0,0) at the geometry step.
    auto paLog = [](const char* tag, unsigned a, unsigned b, unsigned c, unsigned d) {
        static int n = 0;
        if (!AOM_DBG_ON(DiagSchar) || n >= 60)
            return;
        ++n;
        AOM_DBG_ERR("[pa-ik] %s base=0x%08x %u %u %u\n", tag, a, b, c, d);
    };
    const uint32_t baseW = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(base));
    paLog("CALLED", baseW, base ? reinterpret_cast<const ::kernel::IsysObj*>(base)->type : 0xFFu, 0, 0);

    // 0x4008da5c..dab8: s1 = base+0x90 for type 9 / 22, else 0 (movz) -- and the body runs on
    // with s1 = 0, reading page 0.
    const uint32_t type = reinterpret_cast<const ::kernel::IsysObj*>(base)->type;
    const uint32_t ccAddr =
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) ? baseW + 0x90u : 0u;
    uint8_t* const ccBytes = ps2ptr<uint8_t>(ccAddr);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccBytes);

    // 0x4008dabc..dae0:
    const uint32_t w354 = static_cast<uint32_t>(cc->skeleton);
    uint8_t* const ptr_0x354 = ps2ptr<uint8_t>(w354);
    uint8_t* const ptr_0x1c0 = cc->animationClass;                            // addiu a0,s1,448
    const uint32_t motionKindAddr = *reinterpret_cast<uint32_t*>(ptr_0x1c0);  // lw s6,0(a0)
    const uint32_t boneCount = static_cast<uint32_t>(ps2ptr<::manager::SkeletonRec>(w354)->nodeCount);  // lw s8,4(a1)

    // sq ZeroVector -> s1+0x9d0 (reloc ZeroVector; the stale decode 0x40033040 is XUnitVector's cell).
    vec4f id_quat = load(::ZeroVector);
    store(cc->motionBasicVelocity, id_quat);

    const uint32_t w1068 = cc->classDef;

    // v0 = 0 at 0x4008dad4, so both early exits return 0.
    if (motionKindAddr == 0)
        return 0;  // beq s6,zero,epilogue
    uint8_t* const motionKind = ps2ptr<uint8_t>(motionKindAddr);
    const uint32_t motionResAddr = motionKindAddr + 0x50;  // addiu s4,s6,80
    if (motionResAddr == 0)
        return 0;  // beq s4,zero,epilogue

    float animFrame = cc->animation.animationFrame;  // lwc1 f20,8(a0)
    float velocityScale = f12;                       // mov.s f22,f12
    float rootMotionScale = f13;                     // mov.s f21,f13

    uint8_t* rootOffsetVec = reinterpret_cast<uint8_t*>(&cc->rootOffset[0]);
    uint8_t* rootMoveVec = reinterpret_cast<uint8_t*>(&cc->rootDynamicsMove[0]);
    uint8_t* scaleVec = reinterpret_cast<uint8_t*>(&cc->layout.scale[0]);  // addiu s7,s1,144
    uint8_t* rootQuat = reinterpret_cast<uint8_t*>(&cc->rootQuatOffset[0]);
    const uint32_t rootOffsetAddr = ccAddr + offsetof(::manager::CharacterClass, rootOffset),
                   rootMoveAddr = ccAddr + offsetof(::manager::CharacterClass, rootDynamicsMove),
                   scaleAddr = ccAddr + offsetof(::manager::CharacterClass, layout.scale);

    // 0x4008dafc..db44: flags at *(s6+0x68).
    uint32_t flags = ps2ptr<::manager::MotionKind>(motionKindAddr)->motionFlags;  // lw v1,104(s6)
    // 0x4008DB24 / 0x4008DB40 `sltiu x,1` on the sign-extended byte: only 0 passes.
    bool doRootDyn = false;
    if (((flags >> 26) & 1) == 0) {
        int8_t v = cc->isFar;
        doRootDyn = v == 0;
    }
    uint32_t sampleFloatFrame = 0;
    if (((flags >> 17) & 1) == 0) {
        int8_t v = cc->screenSmall;
        sampleFloatFrame = (v == 0) ? 1u : 0u;
    }

    paLog("entry", baseW, doRootDyn, sampleFloatFrame, motionKindAddr);
    // [pa-res] DEFORM resolution diag: dump the player's motion-resource structure to see
    // whether the keyframe/ANB sub-resource chain is bound (resolution) or absent (streaming).
    if (AOM_DBG_ON(DiagSchar) && baseW == 0x380154f0u) {
        static int rn = 0;
        if (rn < 6) {
            ++rn;
            auto RD = [](uint8_t* p) -> unsigned {
                return (reinterpret_cast<uintptr_t>(p) < 0x10000u) ? 0u : *reinterpret_cast<uint32_t*>(p);
            };
            AOM_DBG_ERR("[pa-res] mc(s6)=0x%08x +0=0x%08x +8=0x%08x +0x10=0x%08x +0x14=0x%08x +0x50=0x%08x\n",
                        static_cast<unsigned>(reinterpret_cast<uintptr_t>(motionKind)), RD(motionKind),
                        RD(motionKind + 8), RD(motionKind + 0x10), RD(motionKind + 0x14), RD(motionKind + 0x50));
            // motion-control timing (cc+0x1c0 region) — hunt the unwrapped play-frame (204).
            // dump int + float views of cc+0x1c4..0x1e8.
            for (int b = 0x1c4; b <= 0x1e8; b += 0x4) {
                unsigned iv = RD(ccBytes + b);
                float fv;
                std::memcpy(&fv, &iv, 4);
                AOM_DBG_ERR("[pa-res]   cc+0x%03x = 0x%08x (%.3f)\n", b, iv, fv);
            }
            AOM_DBG_ERR(
                "[pa-res] motData(cc+0x354)=0x%08x +0=0x%08x +4(bonecnt)=0x%08x +8=0x%08x +0x10=0x%08x +0x20=0x%08x\n",
                static_cast<unsigned>(reinterpret_cast<uintptr_t>(ptr_0x354)), RD(ptr_0x354), RD(ptr_0x354 + 4),
                RD(ptr_0x354 + 8), RD(ptr_0x354 + 0x10), RD(ptr_0x354 + 0x20));
            // Full dump of the motion-resource (s6) header region around +0x50 to judge whether
            // it's a valid ANB-ish struct or garbage/wrong.
            for (int b = 0x18; b <= 0x58; b += 0x10) {
                AOM_DBG_ERR("[pa-res]   s6+0x%02x: %08x %08x %08x %08x\n", b, RD(motionKind + b),
                            RD(motionKind + b + 4), RD(motionKind + b + 8), RD(motionKind + b + 0xc));
            }
            // resolveBase of the +0x50 packed keyframe ref (what GetMotionFloatFrame decodes):
            //   chainAddr = s4 = s6+0x50 ; packed = *chainAddr ; base = *(chainAddr - (packed&0x3ffff))
            uint8_t* chainAddr = motionKind + 0x50;
            unsigned packed = RD(chainAddr);
            unsigned off = packed & ::kernel::ps2mem::kBackRefOffsetMask;
            uint8_t* baseAddr = chainAddr - off;
            unsigned base = RD(baseAddr);
            AOM_DBG_ERR(
                "[pa-res] +0x50 decode: chainAddr=0x%08x packed=0x%08x off=0x%05x baseAddr=0x%08x base=*baseAddr=0x%08x\n",
                static_cast<unsigned>(reinterpret_cast<uintptr_t>(chainAddr)), packed, off,
                static_cast<unsigned>(reinterpret_cast<uintptr_t>(baseAddr)), base);
            if (base > 0x10000u) {
                uint8_t* bp = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(base));
                AOM_DBG_ERR("[pa-res]   base+0=0x%08x +8(leaf?)=0x%08x +0xc=0x%08x +0x10=0x%08x +0x14=0x%08x\n", RD(bp),
                            RD(bp + 8), RD(bp + 0xc), RD(bp + 0x10), RD(bp + 0x14));
                // current = arrayBase(base+0x10) + frameIndex*stride(descriptor[3]); is it sane?
                unsigned descp = RD(bp + 8);    // descriptor = base[2]
                unsigned arrB = RD(bp + 0x10);  // arrayBase = base[4]
                unsigned frameIdx =
                    (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                unsigned stride =
                    (descp > 0x10000u) ? RD(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(descp)) + 0xc) : 0;
                unsigned long long cur = (unsigned long long)arrB + (unsigned long long)frameIdx * stride;
                AOM_DBG_ERR(
                    "[pa-res]   decode: arrayBase=0x%08x descriptor=0x%08x stride=0x%x frameIdx=0x%x -> current=0x%llx (frame0=0x%08x)\n",
                    arrB, descp, stride, frameIdx, cur, arrB);
                if (descp > 0x10000u) {
                    uint8_t* dp = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(descp));
                    AOM_DBG_ERR("[pa-res]   descriptor[0]=0x%08x [1]=0x%08x(framecnt?) [2]=0x%08x [3](stride)=0x%08x\n",
                                RD(dp), RD(dp + 4), RD(dp + 8), RD(dp + 0xc));
                }
            }
        }
    }
    // 0x4008db44..dc20: root-motion sampling.
    if (doRootDyn) {
        // jal charrootdyn_getMotionRootInfo(s3,s2,s1,s4,f12=f21); if 0 -> return.
        if (charrootdyn_getMotionRootInfo(rootOffsetAddr, rootMoveAddr, ccAddr, motionResAddr, rootMotionScale) == 0) {
            paLog("BAIL-rootinfo", baseW, 0, 0, motionResAddr);
            return 0;  // beql v0,zero,epilogue (returns 0 — caller bails)
        }
        if (sampleFloatFrame != 0) {
            // 0x4008DB78 branches to 0x4008DBC8, the float-frame call shared with the arm below,
            // and so also runs its resourceRot at 0x4008DBE0.
            GetMotionFloatFrame(cc->motionFrameQuaternions, motionResAddr, w354, animFrame);
            resourceRot(static_cast<int32_t>(cc->motionFrameQuaternions), rootOffsetVec,
                        static_cast<int32_t>(rootMoveAddr), ps2ptr<::manager::MotionKind>(motionKindAddr)->rootRotMode,
                        static_cast<int32_t>(w354));
        } else {
            // GetMotionIntFrame(*(s1+0x2cc), s4, (int)f20, s8)
            GetMotionIntFrame(cc->motionFrameQuaternions, motionResAddr, static_cast<int32_t>(animFrame), boneCount);
        }
    } else {
        if (sampleFloatFrame != 0) {
            // a1 = s2: 0x4008db4c `daddu a1,s2,zero` is the delay slot of the plain beq at db48.
            float pastFrame = cc->animation.pastAnimationFrame;  // lwc1 f13,12(a0)
            GetMotionRootInfo(rootOffsetAddr, rootMoveAddr, motionResAddr, animFrame, pastFrame, rootMotionScale);
            // GetMotionFloatFrame(*(s1+0x2cc), s4, ptr_0x354, f12=f20)
            GetMotionFloatFrame(cc->motionFrameQuaternions, motionResAddr, w354, animFrame);
            // resourceRot(a0=*(s1+0x2cc), a1=s3, a2=s2, a3=*(s6+0x34), t0=ptr_0x354)
            resourceRot(static_cast<int32_t>(cc->motionFrameQuaternions), rootOffsetVec,
                        static_cast<int32_t>(rootMoveAddr), ps2ptr<::manager::MotionKind>(motionKindAddr)->rootRotMode,
                        static_cast<int32_t>(w354));
        } else {
            int32_t iframe = static_cast<int32_t>(animFrame);
            // GetMotionRootIntFrame(s3, s4, (int)f20, s8)
            GetMotionRootIntFrame(rootOffsetAddr, motionResAddr, iframe);
            std::memset(rootMoveVec, 0, 16);  // 4008dc08 sq zero,0(s2)
            // GetMotionIntFrame(*(s1+0x2cc), s4, (int)f20, s8)
            GetMotionIntFrame(cc->motionFrameQuaternions, motionResAddr, iframe, boneCount);
        }
    }

    {  // [pa-ik] post-decode: did GetMotionFloatFrame/IntFrame fill cc+0x2cc?
        const uint32_t kb = cc->motionFrameQuaternions;
        paLog("post-decode-q0bits", baseW, kb ? *ps2ptr<uint32_t>(kb) : 0u, kb ? *ps2ptr<uint32_t>(kb + 4) : 0u,
              kb ? *ps2ptr<uint32_t>(kb + 12) : 0u);
    }

    // 0x4008dc24: doRootDyn == 0 takes the short arm (0x4008DF50) to the shared tail at 0x4008DF58.
    if (!doRootDyn) {
        // 0x4008DF50 `sw zero,580(v0)`: no null test on v0 (loaded in the delay slot at 0x4008DC28).
        reinterpret_cast<uint32_t&>(cc->layout.dispBlock->transparency) = 0;
        cc->hasMotionRootDir = 0;
    } else {
        // 0x4008dc28..dc60: dissolve and morph animation into the layout-class. The dissolve store
        // 0x4008dc54 `swc1 f0,580(v0)` sits in GetMorphAnimation's delay slot, so it stores
        // GetDissolveAnimation's result before the morph call replaces f0.
        if (cc->layout.dispBlock.addr != 0) {  // lw v0,324(s1)
            const float dissolve = GetDissolveAnimation(motionResAddr, static_cast<int32_t>(animFrame));
            cc->layout.dispBlock->transparency = dissolve;
            const float morph = GetMorphAnimation(animFrame, ps2ptr<const uint32_t>(motionResAddr));
            cc->layout.dispBlock->morphWeight = morph;
        }

        uint8_t* addVelocityVec = reinterpret_cast<uint8_t*>(&cc->additionMotionVelocity[0]);
        const uint32_t addVelocityAddr = ccAddr + offsetof(::manager::CharacterClass, additionMotionVelocity);
        store(addVelocityVec, id_quat);

        // 0x4008dc74..dd44: addition sub-geometries (gated on *(int8)(s1+0x51b)).
        if (cc->additionMotionEnable != 0) {
            // s8 = *(MotRootDyn_ADDITIONAL) — the NICO runtime-linked additional-motion
            //   target resource (disasm: lui v1,hi(sym); lw s8,lo(sym)(v1), reloc
            //   sym_idx=1918). 0 until the boot linker installs the module.
            uint32_t additionalMotion =
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MotRootDyn_ADDITIONAL"));

            // AddSubGeometry, reached when val_0xc40 == 2 AND
            //   (val_0xc60 != 0  OR  *(float)(s1+0x724) < 1.0).
            if (cc->syncMode == ::manager::kSyncModeAdd) {
                uint32_t val_0xc60 = cc->syncAddAnimation.curAnimation.addr;
                float crossfadeRatio = cc->syncCrossfadeRatio;
                bool doCall = (val_0xc60 != 0) || (crossfadeRatio < 1.0f);
                if (doCall) {
                    AddSubGeometry(rootOffsetAddr, rootMotionScale, 1.0f, crossfadeRatio, addVelocityAddr, 0,
                                   reinterpret_cast<uint8_t*>(&cc->syncAddAnimation.curAnimation), w354,
                                   reinterpret_cast<uint8_t*>(&cc->layout.scale[0]),
                                   static_cast<std::int32_t>(cell::kernel::IdentityQuaternion),
                                   reinterpret_cast<uint8_t*>(&cc->syncAddRootPosDelta[0]),
                                   reinterpret_cast<uint8_t*>(&cc->syncAddRootFrameDelta[0]),
                                   cc->syncAddNodeQuaternions, 0);
                }
            }

            // 0x4008DD1C AddCharacterClassSubGeometries; t0 = IdentityQuaternion (reloc 0x4023DD00/04).
            AddCharacterClassSubGeometries(rootOffsetVec, addVelocityAddr, 0, cc,
                                           static_cast<std::int32_t>(cell::kernel::IdentityQuaternion),
                                           additionalMotion, rootMotionScale);

            store(rootMoveVec, vadd_xyz(load(rootMoveVec), load(addVelocityVec)));
            // 0x4008dd38: s0 *= f22 (broadcast x, xyzw mask -> full multiply)
            store(addVelocityVec, vmulbc_x(load(addVelocityVec), qmtc2(velocityScale)));
        }

        // 0x4008dd48..ddf4: first packed-asset lookup at s6+0x10 -> add offset to s3.
        {
            const uint32_t refAddr = motionKindAddr + 0x10;         // addiu v1,s6,16
            const uint32_t packedRef = *ps2ptr<uint32_t>(refAddr);  // lw a2,0(v1)
            const uint32_t masked = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
            const uint32_t sheetBase = masked != 0 ? *ps2ptr<uint32_t>(refAddr - masked) : 0u;  // subu; lw a0,0(v0)
            extern int32_t DldSysUndefSymbol;
            if (sheetBase != 0 && sheetBase != static_cast<uint32_t>(DldSysUndefSymbol)) {
                const uint32_t index =
                    (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                const uint32_t stride = ps2ptr<::kernel::SheetHeader>(sheetBase)->type->recordSize;
                const float* const offsetRec =
                    ps2ptr<const float>(ps2ptr<::kernel::SheetHeader>(sheetBase)->dataAdrs + index * stride);
                // ddb4..ddf4: load 3 floats + w=1.0 into sp scratch, vadd.xyz s3 += offset
                vec4f off = {offsetRec[0], offsetRec[1], offsetRec[2], 1.0f};
                store(rootOffsetVec, vadd_xyz(load(rootOffsetVec), off));
            }
        }

        // 0x4008ddf8..de44: scale root by char-scale (vmul.xyz), then by 0x55c, then by f22 -> 0x9d0.
        {
            const vec4f a = load(rootOffsetVec);
            store(rootOffsetVec, vmove_xyz(a, vmul(a, load(scaleVec))));  // vmul.xyz s3 *= s7
        }
        {
            const vec4f a = load(rootMoveVec);
            store(rootMoveVec, vmove_xyz(a, vmul(a, load(scaleVec))));  // vmul.xyz s2 *= s7
        }
        {
            float scale = cc->rootScaleRatio;
            store(rootMoveVec, vmulbc_xyz_x(load(rootMoveVec), qmtc2(scale)));  // vmulbc.xyz.x s2 *= scale.x
        }
        store(cc->motionBasicVelocity, vmulbc_x(load(rootMoveVec), qmtc2(velocityScale)));

        // 0x4008de48..df54: gaze-direction quaternion fit-up (gated on *(ptr_0x1068+0x38) bit3).
        uint32_t flags2 = ps2ptr<::manager::CharacterClassDef>(w1068)->charFlags;  // lw v0,56(v1)
        if (((flags2 >> 3) & 1) != 0) {
            float dirFrame = animFrame;  // f12 = OLD f20 (delay slot, before reload)
            float turnScaleRatio = cc->rootTurnScaleRatio;
            const uint32_t frameQuats = cc->motionFrameQuaternions;

            if (GetMotionRootDirInfo(reinterpret_cast<float*>(rootQuat), ps2ptr<uint8_t>(motionResAddr), dirFrame) !=
                0) {
                if (turnScaleRatio != 1.0f) {  // c.eq.s f20,1.0 ; bc1t 0x4008DF28
                    // 0x4008de8c..df24: build slerp-ish partial quat.
                    uint8_t axisAngle[16];  // sp+0x30 scratch (axis-out)
                    // GetQuaternionAxisRotInfo(a0=axisAngle, a1=s5) RETURNS the angle in $f0.
                    float angleF =
                        ::kernel::GetQuaternionAxisRotInfo(reinterpret_cast<float*>(axisAngle),
                                                           reinterpret_cast<const float*>(rootQuat));  // jal 0x00010ca8

                    // angle16 = (int16)((f0 * (f20new-1.0) * 32768.0) / pi)
                    float diff = turnScaleRatio - 1.0f;
                    float scaled = angleF * diff;
                    scaled = scaled * 32768.0f;
                    scaled = scaled / 0x1.921fb4p+1f;
                    int32_t angleI = static_cast<int32_t>(scaled);  // cvt.w.s
                    int32_t angle16 = (angleI << 16) >> 16;         // sll 16; sra 16

                    // sp+0x20 scratch, in the low-4GB arena.
                    static thread_local const std::uintptr_t s_resultQuat = ::kernel::ps2mem::createPartition(16, 0x10);
                    uint8_t* const resultQuat = reinterpret_cast<uint8_t*>(s_resultQuat);
                    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                        reinterpret_cast<float*>(resultQuat), static_cast<std::int16_t>(angle16),
                        reinterpret_cast<const float*>(axisAngle));  // jal 0x0000f9d8
                    MultiGlobalQuaternionToRootSkeleton(ps2ptr<float>(frameQuats),
                                                        reinterpret_cast<const float*>(resultQuat),
                                                        static_cast<int32_t>(w354));

                    vec4f vf11 = load(rootQuat);
                    vec4f vf12 = load(resultQuat);
                    vec4f vf13 = quat_mul(vf12, vf11);
                    store(rootQuat, vf13);  // sqc2 vf13,0(s5)

                    cc->hasMotionRootDir = 1;
                } else {
                    cc->hasMotionRootDir = 1;
                }
            } else {
                store(rootQuat, VF00);
                cc->hasMotionRootDir = 0;
            }
        } else {
            store(rootQuat, VF00);  // 0x4008df40: sqc2 vf0,0(s5)
            cc->hasMotionRootDir = 0;
        }
    }

    // 0x4008df58..dfbc: second packed-asset lookup at s6+8 -> store ptr at s1+0x500.
    {
        extern int32_t DldSysUndefSymbol;
        const uint32_t ref = motionKindAddr + 8u;  // addiu v1,s6,8
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base8 = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        uint32_t result = 0;
        if (base8 != 0 && base8 != static_cast<uint32_t>(DldSysUndefSymbol))
            result = ps2ptr<::kernel::SheetHeader>(base8)->dataAdrs +
                     tag.index() * ps2ptr<::kernel::SheetHeader>(base8)->type->recordSize;
        cc->curMotionRootDyn = ::gamecore::aom_netPuppetRootDynamics(
            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(base)), result);
    }

    // 0x4008dfc0..dfdc: copy past-geometry vecs + UpdateLayoutClassPastGeometry.
    store(cc->prevPrevPos,
          load(ps2ptr<uint8_t>(cc->layout.prevPosPtr.addr)));  // lw v0,312(s1); lq; sq
    UpdateLayoutClassPastGeometry((&cc->layout));
    store(cc->prevCollisionFinderPos, load(cc->collisionFinderPos));
    return 1;  // addiu v0,zero,1
}

}  // namespace manager
