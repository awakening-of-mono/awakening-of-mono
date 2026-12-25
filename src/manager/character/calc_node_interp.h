#pragma once

#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector, ::ZUnitVector
#include "character_class_struct.h"

namespace manager {

// The DldSysUndefSymbol marker (*(int*)0x40032f94), which the chara-geometry pipeline
// compares packed-resource pointers against (link_globals.cpp).
extern int DldSysUndefSymbol;
extern std::uint32_t MotRootDyn_XZ;  // sym_idx=287
extern std::uint32_t MotRootDyn_XZFIT;
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB;

}  // namespace manager

#include "../animation/skel_anim_transform_blend.h"

namespace manager {

// Exact port of SetCharacterObjColSphereOverrideFunc (RETAIL MANAGER 0x40247DB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402438B0 -- character class offsets
// UPGRADED: mods -- SetCharacterObjColSphereOverrideFunc is hookable
// No null test: a type other than 9/22 selects base 0 and both stores land in page 0.
void SetCharacterObjColSphereOverrideFunc(std::int64_t obj, std::int32_t p2, std::int32_t p3) {
    AOM_MOD_HOOK(SetCharacterObjColSphereOverrideFunc, obj, p2, p3);
    const std::uint32_t o = static_cast<std::uint32_t>(static_cast<std::uint64_t>(obj));
    const std::uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type;
    ::manager::CharacterClass* const base =
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(o)->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    base->colSphereOverrideArg = p3;
    base->colSphereOverrideFunc = p2;
}

// Exact port of GetCharacterClassOptionNodeLocalQuaternionPos (RETAIL MANAGER 0x402464A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242050 -- character class offsets
// UPGRADED: mods -- GetCharacterClassOptionNodeLocalQuaternionPos is hookable
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t t0 /*flag (unused)*/) {
    AOM_MOD_HOOK(GetCharacterClassOptionNodeLocalQuaternionPos, quatOut, posOut, cc, idx, t0);
    // 32-bit address arithmetic, as `addu`: a negative idx wraps below the array, not past 4 GB.
    const std::uint32_t i16 = static_cast<std::uint32_t>(idx) << 4;
    const std::uint32_t posArr = static_cast<std::uint32_t>(cc->optionNodeLocalPositions);
    std::memcpy(posOut, ::kernel::ps2mem::ps2ptr<std::uint8_t>(posArr + i16), 16);
    const std::uint32_t quatArr = static_cast<std::uint32_t>(cc->optionNodeLocalQuaternions);
    std::memcpy(quatOut, ::kernel::ps2mem::ps2ptr<std::uint8_t>(quatArr + i16), 16);
}

// Exact port of CalcNodeInterp (RETAIL MANAGER 0x40240528)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023C530 -- character class offsets
// UPGRADED: mods -- CalcNodeInterp is hookable
int32_t CalcNodeInterp(std::uint32_t charObj, std::int64_t motion, std::uint8_t* a2_arg /*a2: dead, 0x4008C578 lbu*/,
                       float deltaTime) {
    AOM_MOD_HOOK(CalcNodeInterp, charObj, motion, a2_arg, deltaTime);
    using namespace vu0;
    constexpr float kPi = 0x1.921fb4p+1f;  // 0x40490FDA; the binary multiplies by 32768 THEN divides

    std::uint8_t* base = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(charObj));
    std::uint8_t* obj =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(motion)));

    // The two axes are the imports XUnitVector (0x4023C830) and ZUnitVector (0x4023C6D4..C928).
    std::uint8_t* const xAxis = reinterpret_cast<std::uint8_t*>(const_cast<float*>(::XUnitVector));
    std::uint8_t* const zAxis = reinterpret_cast<std::uint8_t*>(const_cast<float*>(::ZUnitVector));

    // 0x4008c534..c594: s3 = geometry block. type 9/22 -> base+0x90, else 0.
    std::uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(base)->type;  // lbu a2,8(a0)
    ::manager::CharacterClass* cc = nullptr;
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
        cc = &reinterpret_cast<::manager::ScriptCharObj*>(base)->scriptCharacter20.character70;
    if (cc == nullptr)
        return 0;  // type gate (callers always pass chara objs)

    float f22 = deltaTime;  // mov.s f22,f12

    // 0x4008c598..c5fc: s4 = (int16)(*(s3+0x718)*K) ; s1 = (int16)(*(s3+0x430)*K).
    int32_t turnAngle16 = static_cast<int32_t>(static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(  // cvt.w.s; sll 16; sra 16
        ::vu0::ps2_div(::vu0::ps2_fmul(cc->turnSpeed, 32768.0f), kPi))));
    int32_t stabXAngle16 =
        static_cast<int32_t>(static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(  // cvt.w.s; sll 16; sra 16
            ::vu0::ps2_div(::vu0::ps2_fmul(cc->stabXAngle, 32768.0f), kPi))));

    // 0x4008c5a0..c618: sp scratch (sp+0 = identity quat {0,0,0,1}).
    alignas(16) float baseQuat[4];
    alignas(16) float worldOfs[4];
    alignas(16) float stabXRot[4];
    alignas(16) float baseZRot[4];
    alignas(16) float localOfs[4];
    alignas(16) float stabZRot[4];
    alignas(16) float rootOfsVec[4];
    alignas(16) float xzZRot[4];
    alignas(16) float quat[4];
    std::memset(baseQuat, 0, 0x10);
    baseQuat[3] = 1.0f;

    {
        std::uint8_t* posSrc = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(cc->layout.posPtr.addr)));  // lw v1,308(s3)
        std::uint8_t* quatSrc = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(cc->layout.quatPtr.addr)));  // lw a2,316(s3)
        std::memcpy(cc->layout.rootPos, posSrc,
                    16);  // lq *(v1); sq s3+0x40
        std::memcpy(cc->layout.rootQuat, quatSrc,
                    16);  // lq *(a2); sq s3+0x80
    }

    std::uint8_t* nodeRes = nullptr;
    {
        std::uint8_t* refAddr = obj + 8;                                     // addiu a1,s0,8
        std::uint32_t refWord = *reinterpret_cast<std::uint32_t*>(refAddr);  // lw a3,0(a1)
        std::uint32_t masked = refWord & ::kernel::ps2mem::kBackRefOffsetMask;
        std::uint8_t* res = nullptr;
        if (masked != 0)
            res = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
                static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(refAddr - masked))));  // lw a0,0(v0)
        std::uint8_t* marker = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(DldSysUndefSymbol));
        if (res != nullptr && res != marker) {
            std::uint32_t index =
                (refWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(res);
            const ::kernel::SheetType* sheetType =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheet->type.addr);                // lw a1,8(a0)
            std::uint8_t* sheetData = ::kernel::ps2mem::ps2ptr<std::uint8_t>(sheet->dataAdrs);  // lw a0,16(a0)
            std::uint32_t stride = sheetType->recordSize;                                       // lw v1,12(a1)
            nodeRes = sheetData + index * stride;
        }
    }

    std::uint8_t* sentinel0 =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(MotRootDyn_XZ));  // 4023c68c/c690

    if (nodeRes == sentinel0) {
        std::memset(rootOfsVec, 0, 0x10);
        rootOfsVec[1] = cc->motionInterpRootOfs[1];
        // stash captured pos/quat halves (sp+0x20/0x28) from sp+0x30/0x38.
        std::memcpy(&localOfs[2], &rootOfsVec[2], 8);  // ld 56(sp); sd 40(sp)
        std::memcpy(localOfs, rootOfsVec, 8);          // ld 48(sp); sd 32(sp)
        std::uint8_t* capturedQuat =
            reinterpret_cast<std::uint8_t*>(&cc->layout.rootQuat[0]);  // s0 = s3+0x80 (captured quat slot)
        // sp+0x30 = SetQuat(-s4 about ZUnitVector).
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(xzZRot, static_cast<std::int16_t>(-turnAngle16),
                                                             reinterpret_cast<const float*>(zAxis));
        // s3+0x80 = (node-quat *(obj's s3+0x13c)) (*) sp+0x30.
        {
            std::uint8_t* curQuat = ::kernel::ps2mem::ps2ptr<std::uint8_t>(cc->layout.quatPtr.addr);  // lw s1,316(s3)
            store(capturedQuat, vu0::quat_mul(load(xzZRot), load(curQuat)));                          // c6ec..c71c
        }
        {  // 0x4023C728..0x4023C79C: rows of s3+0x80, then the row multiply with row 3 = vf0
            vec4f r0, r1, r2;
            quat_matrix_rows(load(capturedQuat), r0, r1, r2);
            store(worldOfs, mat4_mul_vec4(r0, r1, r2, VF00, load(localOfs)));
        }
        // 0x4023C7A0..0x4023C7F8: the correction into the captured position s3+0x40.
        cc->layout.rootPos[0] = ps2_fadd(cc->layout.rootPos[0], worldOfs[0]);
        cc->layout.rootPos[2] = ps2_fadd(cc->layout.rootPos[2], worldOfs[2]);
        cc->layout.rootPos[1] = ps2_fsub(cc->layout.rootPos[1], ps2_fsub(cc->motionInterpRootOfs[1], worldOfs[1]));
        // 0x4023C7F4: sp+0x40 = SetQuat(-s4 about ZUnitVector), then the shared product at 0x4023C944.
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, static_cast<std::int16_t>(-turnAngle16),
                                                             reinterpret_cast<const float*>(zAxis));
        store(baseQuat, vu0::quat_mul(load(quat), load(baseQuat)));  // c944..c974 with v0 = sp+0x40
    } else {
        // ---- Path B (0x4008c808..c97c): nodeRes is compared with two more kind markers;
        //      it is never dereferenced.  0x4008c698 (bnel delay slot) / 0x4008c808 load
        //      *(&MotRootDyn_XZFIT); 0x4008c810/c814 load *(&MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB). ----
        if (nodeRes ==
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(MotRootDyn_XZFIT))) {  // c80c beq a0,v1 -> c97c
        } else if (nodeRes == reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
                                  MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB))) {  // c818 bne -> c920; else c81c
            // 0x4008c81c..c918: triple-axis rebuild.
            //   sp+0x10 = SetQuat(-s1 about XUnitVector) ; sp = sp (*) sp+0x10
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(stabXRot, static_cast<std::int16_t>(-stabXAngle16),
                                                                 reinterpret_cast<const float*>(xAxis));
            store(baseQuat, vu0::quat_mul(load(stabXRot), load(baseQuat)));  // c848..c878
            //   sp+0x20 = SetQuat(-s4 about ZUnitVector) ; sp = sp (*) sp+0x20
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(stabZRot, static_cast<std::int16_t>(-turnAngle16),
                                                                 reinterpret_cast<const float*>(zAxis));
            store(baseQuat, vu0::quat_mul(load(stabZRot), load(baseQuat)));  // c8a4..c8d4
            //   s3+0x80 = (node-quat *(s3+0x13c)) (*) sp
            {
                std::uint8_t* curQuat =
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(cc->layout.quatPtr.addr);       // lw v0,316(s3)
                store(cc->layout.rootQuat, vu0::quat_mul(load(baseQuat), load(curQuat)));  // c8d8..c910
            }
        } else {  // c920..c97c single-axis rebuild
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(baseZRot, static_cast<std::int16_t>(-turnAngle16),
                                                                 reinterpret_cast<const float*>(zAxis));
            store(baseQuat, vu0::quat_mul(load(baseZRot), load(baseQuat)));  // c944..c974
        }
    }

    std::uint8_t* rootQuatPtr =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(cc->layout.quatPtr.addr);  // lw a2,316(s3); daddu s7,a2
    float interpRatio = cc->motInterpRatio;
    std::uint8_t* motData = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<const std::uint32_t>(cc->skeleton));
    int32_t nodeTotal = reinterpret_cast<const ::manager::SkeletonRec*>(motData)->nodeCount;  // lw s8,4(v0)
    std::uint8_t* nodeTable =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<const ::manager::SkeletonRec*>(motData)->nodes);
    std::uint8_t* frameQuats = ::kernel::ps2mem::ps2ptr<std::uint8_t>(cc->motionFrameQuaternions);
    std::uint8_t* snapQuats = ::kernel::ps2mem::ps2ptr<std::uint8_t>(cc->snapNodeQuaternions);

    if (1.0f <= interpRatio) {
        // ---- snap path (0x4008c9c0..ca68): no blend (weight >= 1.0). Returns 0. ----
        cc->curNodeQuaternions = cc->snapNodeQuaternions;  // sw s0
        if (nodeTotal <= 0)
            return 0;  // blez s8 -> ccf4 (s5=0)
        int32_t nodeIdx = 0;
        std::uint8_t* p2 = frameQuats;  // src cursor
        std::uint8_t* p0 = snapQuats;   // dst cursor
        std::uint8_t* p6 = nodeTable;   // bone-table cursor
        do {
            int32_t boneFlag = reinterpret_cast<const ::manager::SkeletonNode*>(p6)->parent;  // lw v0,56(s6)
            if (boneFlag < 0) {
                // c9d8..ca38: dst = (*(s7) (*) *(sp)) (*) src
                vec4f src = load(p2);
                vec4f r1 = vu0::quat_mul(load(baseQuat), load(rootQuatPtr));  // lqc2 vf29,0(s7); lqc2 vf30,0(sp)
                store(p0, vu0::quat_mul(src, r1));                            // sqc2 vf31,0(s0)
            } else {
                // ca48: dst = raw src
                std::memcpy(p0, p2, 16);  // sq v0,0(s0)
            }
            nodeIdx += 1;
            p2 += 0x10;
            p0 += 0x10;
            p6 += 0x40;
        } while (nodeIdx < nodeTotal);
        return 0;  // ca64 -> ccf8 (s5=0)
    }

    // ---- slerp path (0x4008c9b0 setup + ca70..ccf0 loop): blend, returns 1. ----
    cc->motionMatrixValid = 0;
    std::uint8_t* interpQuats =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<const std::uint32_t>(cc->interpNodeQuaternions));
    cc->curNodeQuaternions = static_cast<const std::uint32_t>(cc->interpNodeQuaternions);  // sw v0
    if (nodeTotal <= 0)
        return 1;  // c9b8 -> cce4: the loop test fails and 0x4023CCF0 still sets s5 = 1

    {
        int32_t nodeIdx = 0;
        std::uint8_t* p2 = frameQuats;   // src cursor (s2)
        std::uint8_t* p0 = snapQuats;    // dst cursor (s0)
        std::uint8_t* p1 = interpQuats;  // prev cursor (s1)
        std::uint8_t* p6 = nodeTable;    // bone-table cursor
        alignas(16) float sp10[4];
        alignas(16) float sp20[4];
        do {
            // ca70 bgezl: a non-root node (node+0x38 >= 0) takes the raw source into s1 (cc34).
            const int32_t boneFlag = reinterpret_cast<const ::manager::SkeletonNode*>(p6)->parent;
            if (boneFlag >= 0) {
                std::memcpy(p1, p2, 16);  // cc34 sq v0,0(s1)
            } else {
                // ca78..cad8: prev = (*(s7) (*) *(sp)) (*) src
                vec4f src = load(p2);
                vec4f r1 = vu0::quat_mul(load(baseQuat), load(rootQuatPtr));  // lqc2 vf29,0(s7); lqc2 vf30,0(sp)
                store(p1, vu0::quat_mul(src, r1));                            // cad8 sqc2 vf31,0(s1)

                // cadc..cbf0: optional per-node twist gated on *(s3+0xa19).
                if (cc->inertiaRotInterpMode != 0) {
                    float twistAngle = cc->inertiaRotStatus.angle;
                    std::uint8_t* axis = reinterpret_cast<std::uint8_t*>(&cc->inertiaRotStatus.axis);
                    // angle1 = int16((f20 * f22 * 32768)/pi)
                    const std::int16_t ang1 = static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(
                        ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fmul(twistAngle, f22), 32768.0f), kPi)));
                    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                        sp10, static_cast<std::int16_t>(ang1),
                        reinterpret_cast<const float*>(axis));       // a0=sp+0x10
                    store(p0, vu0::quat_mul(load(p0), load(sp10)));  // cb38..cb68 *(s0) updated
                    // angle2: f0 = -(1-f21)*49152 ; if (f20<0) f0 = -f0.
                    float v =
                        ::vu0::ps2_fmul(-::vu0::ps2_fsub(1.0f, interpRatio), 49152.0f);  // neg.s; delay-slot mul.s
                    if (twistAngle < 0.0f)
                        v = -v;  // c.olt.s f20,0 ; sign fix
                    const std::int16_t ang2 = static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(v));
                    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                        sp10, static_cast<std::int16_t>(ang2),
                        reinterpret_cast<const float*>(axis));       // cbb0..cbb4
                    store(p1, vu0::quat_mul(load(p1), load(sp10)));  // cbbc..cbec *(s1cur) updated
                }
            }

            // cbf4..cca8: dot4(prev, dst copy); a negative SIGN BIT (bgez on the word) negates the copy.
            std::memcpy(sp20, p0, 16);  // sq v1,32(sp)
            {
                vec4f d = vmul(load(p1), load(sp20));
                d.x = vaddbc_y(d, d).x;
                d.x = vaddbc_z(d, d).x;
                d.x = vaddbc_w(d, d).x;
                std::uint32_t bits;
                std::memcpy(&bits, &d.x, 4);
                if ((bits & 0x80000000u) != 0)
                    store(sp20, vmulbc_x(load(sp20), qmtc2(-1.0f)));  // vmulbc.xyzw.x
                const vec4f vf7 = qmtc2(interpRatio);
                store(p0, vmaddbc_w(vmulabc_x(load(p1), vf7), load(sp20),
                                    vsubbc_x(VF00, vf7)));  // vsubbc.w.x vf8; vmulabc.x; vmaddbc.w
            }
            {  // ccac..cccc
                const vec4f q = load(p0);
                vec4f n = vmul(q, q);
                n.x = vaddbc_y(n, n).x;
                n.x = vaddbc_z(n, n).x;
                n.x = vaddbc_w(n, n).x;
                store(p0, vmulq(q, vrsqrt(VF00.w, n.x)));  // vrsqrt Q,vf0w,vf15x; vmulq.xyzw
            }

            nodeIdx += 1;
            p1 += 0x10;
            p2 += 0x10;
            p0 += 0x10;
            p6 += 0x40;
        } while (nodeIdx < nodeTotal);
    }
    return 1;  // ccf0 s5=1 -> ccf4
}

// Exact port of AddSubGeometry (PREVIEW MANAGER 0x402474D0)
// UPGRADED: mods -- AddSubGeometry is hookable
void AddSubGeometry(std::uint32_t srcPos1, float rootMotionScale, float blendWeight, float crossfadeRatio,
                    std::uint32_t srcPos2, std::uint32_t outQuatArr, std::uint8_t* curAnimRef, std::uint32_t boneData,
                    std::uint8_t* scaleVec, std::int32_t t2, std::uint8_t* t3, std::uint8_t* sp0, std::int32_t sp1,
                    std::int32_t sp2) {
    AOM_MOD_HOOK(AddSubGeometry, srcPos1, rootMotionScale, blendWeight, crossfadeRatio, srcPos2, outQuatArr, curAnimRef,
                 boneData, scaleVec, t2, t3, sp0, sp1, sp2);
    std::uint32_t curAnim = *reinterpret_cast<std::uint32_t*>(curAnimRef);  // lw t4,0(a3)
    std::uint8_t* outPosDelta = t3;  // daddu t7,t3 (save incoming t3 before t3<-t4)
    std::uint32_t srcAnimRec = 0;    // packed-decode result (-> skel1)
    if (curAnim != 0) {              // 0x400974E4 beq t4,zero
        using ::kernel::ps2mem::ps2ptr;
        const std::uint32_t ref = curAnim + 0x28u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            srcAnimRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    skelAnimTransformBlend(
        srcPos1, rootMotionScale, blendWeight, crossfadeRatio,                      // srcPos1, f12, f13, f14
        srcPos2,                                                                    // srcPos2
        outQuatArr,                                                                 // outQuatArr
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curAnimRef)),   // motRes (a3 passthrough)
        boneData,                                                                   // boneData
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(scaleVec)),     // scaleVec
        static_cast<std::uint32_t>(t2),                                             // quatP10
        curAnim,                                                                    // skel2 = *(a3)
        srcAnimRec,                                                                 // skel1 = packed-decode
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(outPosDelta)),  // outPosDelta = saved incoming t3
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sp0)),          // outPos
        static_cast<std::uint32_t>(sp1),                                            // refQuatArr
        sp2);                                                                       // modeFlag
}

void GetMotionRootShiftInfo(std::uint32_t scratch, std::uint32_t outDelta, std::uint32_t motionRes1,
                            std::uint32_t motionRes2, std::uint32_t blendQuat, float frame1, float prevFrame1,
                            float frame2, float prevFrame2, float scale);
// GetMotionRootInfo (0x402378f8) — shared 3-GPR decl (skel_anim_transform_blend.h).
// (already declared in this TU via skel_anim_transform_blend.h)

// The three NICO-runtime "no root dynamics" motion-kind markers (reloc sym_idx
// 1919/2420/1870, sect=0 — like MotRootDyn_ADDITIONAL; 0 in the unwired preview).
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB;
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL;
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE;

// Exact port of charrootdyn_getMotionRootInfo (RETAIL MANAGER 0x40263A40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025E4A8 -- character class offsets
// UPGRADED: mods -- charrootdyn_getMotionRootInfo is hookable
int32_t charrootdyn_getMotionRootInfo(std::uint32_t rootOffset, std::uint32_t rootMove, std::uint32_t cc,
                                      std::uint32_t motionRes, float rootMotionScale) {
    AOM_MOD_HOOK(charrootdyn_getMotionRootInfo, rootOffset, rootMove, cc, motionRes, rootMotionScale);
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
    ::manager::CharacterClass* ccp = ccObj;
    const ::manager::AnimationClass* const anim = &ccp->animation;
    float f16 = rootMotionScale;  // mov.s f16,f12

    // 0x400ae4c0: if (*(int8)(cc+0x35c) == 0) -> GetMotionRootInfo only.
    bool hasRootDyn = (ccp->motionShifted != 0);

    bool useShift = false;
    if (hasRootDyn) {
        // 0x400ae4d0..ae50c: packed-decode the motion-kind at *(t1+4)+8.
        std::uint32_t lastMotionAddr = static_cast<std::uint32_t>(anim->lastMotion);  // lw v1,4(t1)
        std::uint8_t* decPtr =
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(lastMotionAddr + 8));  // addiu v1,v1,8
        std::uint32_t packedRef = (reinterpret_cast<std::uintptr_t>(decPtr) < 0x10000u)
                                      ? 0u
                                      : *reinterpret_cast<std::uint32_t*>(decPtr);  // lw t2,0(v1)
        std::uint32_t masked = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
        std::uint32_t sheetAddr = 0;
        if (masked != 0)
            sheetAddr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(
                static_cast<std::uint32_t>(lastMotionAddr + 8 - masked));  // lw a0,0(v1-masked)
        std::uint32_t marker = static_cast<std::uint32_t>(DldSysUndefSymbol);
        std::uint32_t motKind = 0;
        if (sheetAddr != 0 && sheetAddr != marker) {
            std::uint32_t index =
                (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            std::uint32_t sheetTypeAddr = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(sheetAddr)->type.addr;
            std::uint32_t sheetData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(sheetAddr)->dataAdrs;
            std::uint32_t stride = ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheetTypeAddr)->recordSize;
            motKind = sheetData + index * stride;
        }
        // 0x400ae544..ae564: if motKind is NOT one of the 3 no-root-dynamics markers,
        //   use GetMotionRootShiftInfo; else fall to GetMotionRootInfo.
        useShift = (motKind != MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB) && (motKind != MotRootDyn_NOROOTDYNAMICS_VEL) &&
                   (motKind != MotRootDyn_NOROOTDYNAMICS_POS_FREE);
    }

    if (useShift) {
        // 0x400ae56c..ae584 (true 10-arg ABI): a0=scratch(s3), a1=outDelta(s2),
        //   a2=motionRes1(s4), a3=motionRes2(=*(cc+0x1c4)+0x50), t0=blendQuat(cc+0x590),
        //   f12..f15=frames at t1+8/0xc/0x10/0x14, f16=scale(f16=charrootdyn f12).
        std::uint32_t motionRes2 = static_cast<std::uint32_t>(anim->lastMotion + 0x50);
        GetMotionRootShiftInfo(rootOffset, rootMove, motionRes, motionRes2,
                               cc + offsetof(::manager::CharacterClass, rootShiftBlendQuat), anim->animationFrame,
                               anim->pastAnimationFrame, anim->shiftAnimationFrame, anim->shiftPastAnimationFrame, f16);
        return 1;
    }
    GetMotionRootInfo(rootOffset, rootMove, motionRes, anim->animationFrame, anim->pastAnimationFrame, f16);
    return 1;
}

void* GetAnimObjResource(std::uint32_t animHandle);  // GetAnimObjResource

// Exact port of GetDissolveAnimation (RETAIL MANAGER 0x4023C9E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40238A20 -- a one-frame table reads entry 0 instead of dividing by zero
// UPGRADED: mods -- GetDissolveAnimation is hookable
float GetDissolveAnimation(std::uint32_t animHandle, std::int32_t iframe) {
    AOM_MOD_HOOK(GetDissolveAnimation, animHandle, iframe);
    // No null test in the binary: a 0 resource reads the page-0 shadow.
    std::uint8_t* const res = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetAnimObjResource(animHandle))));  // 4023c9ec
    const AnimObjResource* const resHdr = reinterpret_cast<const AnimObjResource*>(res);
    if (resHdr->version < 10)
        return 0.0f;  // 4023ca00 slti / bnel
    std::uint8_t* const tbl =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(resHdr->dissolveKeys));  // 4023ca0c lw a1,64(v1)
    if (tbl == nullptr)
        return 0.0f;                                     // 4023ca10 beql
    const std::int16_t frameCount = resHdr->frameCount;  // 4023ca18 lh v0,4(v1)
    std::int32_t index = 0;                              // 4023ca48
    if (frameCount != 1)
        index = iframe % (static_cast<std::int32_t>(frameCount) - 1);  // 4023ca28 div / 4023ca40 subu
    return static_cast<float>(tbl[index]) * 0x1.0101p-8f;              // 0x3B808080; cvt.s.w / mul.s
}

}  // namespace manager
