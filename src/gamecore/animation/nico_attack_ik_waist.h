#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../nico/nico_script_funcs_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

// Canonical: src/kernel/thread/thread_backend.h -- the true form is variadic.
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

namespace gamecore {

// Exact port of nico_attackIK_waist (RETAIL GAMECORE 0x40224520)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40201738 -- the two limits scale by one multiply by pi/180
// UPGRADED: mods -- nico_attackIK_waist is hookable
// RETAIL-LAYOUT: character class offsets
//   Attack IK waist solver. Branching: s0_flag==0 -> decay / s0_flag!=0 -> compute aimQuat -> collision+lerp -> write bone.
//   Stack: 416 bytes. VU0: normalize, quat_mul, quat_matrix_rows, mat4*vec4, slerp.
inline int32_t nico_attackIK_waist(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_attackIK_waist, ikParam);
    using namespace vu0;
    extern int32_t DldSysUndefSymbol;
    ::manager::MotIkCtrlWork* const work = reinterpret_cast<::manager::MotIkCtrlWork*>(ikParam);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    ::manager::MotionIkTypeParameterSegment* typeParam;
    {
        const uint32_t ref = work->typeParameterRef;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        typeParam = ps2ptr<::manager::MotionIkTypeParameterSegment>(
            (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                         : 0u);
    }
    uint8_t* charaObj = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->characterObj));
    ::manager::CharacterClass* sk1 = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    ::manager::CharacterClass* sk2 = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    ::manager::SkeletonRec* skelRec = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(work->skeleton);
    uint32_t bi = static_cast<uint32_t>(work->nodeIndex);
    uint32_t motionFlags = sk1->animation.curAnimation->motionFlags;
    uint8_t* bb = ::kernel::ps2mem::ps2ptr<uint8_t>(skelRec->nodes);
    uint8_t* vb = bb + (bi << 6);
    ::manager::AimIKRec* aimRec =
        ::kernel::ps2mem::ps2ptr<::manager::AimIKRec>(static_cast<std::uint32_t>(sk2->workModules[1]));
    int32_t vc = reinterpret_cast<::manager::SkeletonNode*>(vb)->parent;
    uint32_t stabFlag = (motionFlags >> 2) & 1;
    uint32_t aimFlag = (motionFlags >> 1) & 1;
    if (vc != -1)
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strAttackIkWaistRootErr)));
    vec4f aimQuat, toTargetDir, dirQuat, nodeWorldPos, stabQuat, layoutQuat, rayFrom, rayTo, optionPos, optionQuat,
        sp256, hitDir, diffQuat;
    alignas(16) uint8_t clipRecord[0x50];  // ClipCollisionDirect's 80-byte hit record; its +0x40 quad is sp+208

    if (aimFlag) {
        if (!stabFlag) {
            uint8_t* vd = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->matrices)) +
                          (static_cast<uint32_t>(work->nodeIndex) << 6) + 48;
            vec4f d = vsub(load(aimRec->aimPoint), load(vd));
            store(&toTargetDir, d);
            ((uint32_t*)&toTargetDir)[1] = 0;  // 40201870 sw zero,36(sp)
            d = load(&toTargetDir);
            store(&toTargetDir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));  // 40201874..894
            ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(&dirQuat),
                                               reinterpret_cast<const float*>(&toTargetDir), ::YUnitVector);
            ::kernel::DivQuaternion(
                reinterpret_cast<float*>(&aimQuat), reinterpret_cast<const float*>(&dirQuat),
                ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::attackIkRefQuat)));
            float turnLimitRad = ps2_fmul(typeParam->turnLimit, 0x1.1df46ap-6f);    // 0x3C8EFA35, 402246c8
            float pitchLimitRad = ps2_fmul(typeParam->pitchLimit, 0x1.1df46ap-6f);  // 402246d0
            adjustQuaternionYXZForLimit(reinterpret_cast<float*>(&aimQuat), reinterpret_cast<const float*>(&aimQuat),
                                        turnLimitRad, pitchLimitRad);
            vec4f n = load(&aimQuat);
            vec4f s = vmul(n, n);
            s = vaddbc_w(vaddbc_z(vaddbc_y(s, s), s), s);
            store(&aimQuat, vmulq(n, vrsqrt(VF00.w, s.x)));  // 4020190c..92c
        } else
            ::kernel::GetStabYRotQuaternion(reinterpret_cast<float*>(&aimQuat), aimRec->ikQuat);
        uint8_t* ikQuat = reinterpret_cast<uint8_t*>(aimRec->ikQuat);
        uint8_t* ao = reinterpret_cast<uint8_t*>(&typeParam->aimTargetNodeRef);
        uint32_t ak2 = *reinterpret_cast<uint32_t*>(ao);
        uint32_t o2 = ak2 & ::kernel::ps2mem::kBackRefOffsetMask;
        uint32_t targetSheet = 0;
        if (o2)
            targetSheet = *reinterpret_cast<uint32_t*>(ao - o2);
        uint32_t vo2 = 0;
        if (targetSheet != 0 && targetSheet != static_cast<uint32_t>(DldSysUndefSymbol)) {
            uint32_t i2 = (ak2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const ::kernel::SheetHeader* h2 = ps2ptr<::kernel::SheetHeader>(targetSheet);
            vo2 = h2->dataAdrs + i2 * h2->type->recordSize;
        }
        if (vo2 != 0) {
            uint32_t ak3 = *reinterpret_cast<uint32_t*>(ao);
            uint32_t o3 = ak3 & ::kernel::ps2mem::kBackRefOffsetMask;
            uint32_t targetSheetB = 0;
            if (o3)
                targetSheetB = *reinterpret_cast<uint32_t*>(ao - o3);
            uint32_t vo3 = 0;
            if (targetSheetB != 0 && targetSheetB != undef) {
                uint32_t i3 = (ak3 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                const ::kernel::SheetHeader* h3 = ps2ptr<::kernel::SheetHeader>(targetSheetB);
                vo3 = h3->dataAdrs + i3 * h3->type->recordSize;
            }
            uint32_t vm =
                static_cast<uint32_t>(ps2ptr<::manager::SkelFocusDef>(vo3)->focusNode) & ~::manager::kMotionOptionNode;
            ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(&optionQuat, &optionPos, sk1,
                                                                     static_cast<std::int32_t>(vm), 1);
            ::manager::LayoutClass* st = ::manager::GetLayoutClass(charaObj);
            ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(&layoutQuat), ps2ptr<uint8_t>(st->quatPtr.addr));
            store(&stabQuat, quat_mul(load(&layoutQuat), load(ikQuat)));  // 40201a70
            ::kernel::StabilizeToYRotQuaternion(reinterpret_cast<float*>(&stabQuat));
            ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(&stabQuat),
                                            reinterpret_cast<const uint8_t*>(&stabQuat));
            vec4f r0, r1, r2;
            quat_matrix_rows(load(&stabQuat), r0, r1, r2);
            store(&nodeWorldPos, mat4_mul_vec4(r0, r1, r2, VF00, load(&optionPos)));  // 40201b00..10
            ::manager::LayoutClass* st2 = ::manager::GetLayoutClass(charaObj);
            store(&nodeWorldPos,
                  vadd_xyz(load(&nodeWorldPos),
                           load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(st2->posPtr.addr)))));
            store(&rayFrom, vmulbc_xyz_x(load(::YUnitVector), qmtc2(10.0f)));  // 40201b38 lui at,0x4120
            store(&rayTo, vmulbc_xyz_x(load(::YUnitVector), qmtc2(-10.0f)));   // 40201b5c lui at,0xc120
            store(&rayFrom, vadd_xyz(load(&rayFrom), load(&nodeWorldPos)));
            store(&rayTo, vadd_xyz(load(&rayTo), load(&nodeWorldPos)));
            ((float*)&rayFrom)[3] = 1.0f;
            ((float*)&rayTo)[3] = 1.0f;
            if (::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(clipRecord),
                                               reinterpret_cast<float*>(&rayFrom), reinterpret_cast<float*>(&rayTo),
                                               static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                                   reinterpret_cast<uint8_t*>(&gcGlobal()->bossColiGroup))))) {
                uint32_t bi2 = static_cast<uint32_t>(work->nodeIndex);
                uint8_t* vd2 =
                    reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->matrices)) + (bi2 << 6) + 48;
                vec4f dc = load(&nodeWorldPos);
                store(&sp256, vsub(dc, load(vd2)));
                store(&hitDir, vsub(load(clipRecord + 0x40), load(vd2)));
                vec4f n1 = load(&sp256);
                store(&sp256, vmove_xyz(n1, vmulq(n1, vrsqrt(VF00.w, dot3(n1, n1)))));  // 40201c14..34
                vec4f n2 = load(&hitDir);
                store(&hitDir, vmove_xyz(n2, vmulq(n2, vrsqrt(VF00.w, dot3(n2, n2)))));  // 40201c38..58
                ((float*)&sp256)[3] = 1.0f;                                              // 40201c74 swc1 f20,268(sp)
                ((float*)&hitDir)[3] = 1.0f;                                             // 40201c6c swc1 f20,284(sp)
                // YUnitVector = (0,1,0,0); reloc-trap fix (decoded 0x40033060 = wrong slot), see op1-camera-up-reloc-trap
                ::kernel::GetDifferencialQuaternionWithNoRegularize(
                    reinterpret_cast<float*>(&diffQuat), reinterpret_cast<const float*>(&hitDir),
                    reinterpret_cast<const float*>(&sp256), reinterpret_cast<const float*>(::YUnitVector));
                vec4f cf = load(&diffQuat);
                vec4f cs = vmul(cf, cf);
                cs = vaddbc_w(vaddbc_z(vaddbc_y(cs, cs), cs), cs);
                store(&diffQuat, vmulq(cf, vrsqrt(VF00.w, cs.x)));
                store(&aimQuat, quat_mul(load(&aimQuat), load(&diffQuat)));  // 40201cbc
                vec4f cn = load(&aimQuat);
                vec4f cc = vmul(cn, cn);
                cc = vaddbc_w(vaddbc_z(vaddbc_y(cc, cc), cc), cc);
                store(&aimQuat, vmulq(cn, vrsqrt(VF00.w, cc.x)));
            }
            float att = ::manager::getRatioFromInterp(typeParam->rotateSpeed, gcGlobal()->animeDelta);
            store(&sp256, load(ikQuat));
            vec4f d1 = load(&aimQuat), d2 = load(&sp256);
            vec4f dp = vmul(d1, d2);
            dp = vaddbc_w(vaddbc_z(vaddbc_y(dp, dp), dp), dp);
            if (detail_vu0::signBit(dp.x) != 0)  // bgez on the word
                store(&sp256, vmulbc_x(load(&sp256), qmtc2(-1.0f)));
            vec4f qa = qmtc2(att), q1 = load(&aimQuat), q2 = load(&sp256);
            store(ikQuat, vmaddbc_w(vmulbc_x(q1, qa), q2, vsubbc_w(VF00, qa)));
            vec4f o = load(ikQuat);
            vec4f os = vmul(o, o);
            os = vaddbc_w(vaddbc_z(vaddbc_y(os, os), os), os);
            store(ikQuat, vmulq(o, vrsqrt(VF00.w, os.x)));
            uint8_t* tb = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->localQuats)) +
                          (static_cast<uint32_t>(work->nodeIndex) << 4);
            store(tb, quat_mul(load(tb), load(ikQuat)));  // 40201dec
            vec4f fn = load(tb);
            vec4f fs = vmul(fn, fn);
            fs = vaddbc_w(vaddbc_z(vaddbc_y(fs, fs), fs), fs);
            store(tb, vmulq(fn, vrsqrt(VF00.w, fs.x)));
            aimRec->aiming = 1;
            return 1;
        }
        float att = ::manager::getRatioFromInterp(typeParam->rotateSpeed, gcGlobal()->animeDelta);
        store(&sp256, load(ikQuat));
        vec4f d1 = load(&aimQuat), d2 = load(&sp256);
        vec4f dp = vmul(d1, d2);
        dp = vaddbc_w(vaddbc_z(vaddbc_y(dp, dp), dp), dp);
        if (detail_vu0::signBit(dp.x) != 0)  // bgez on the word
            store(&sp256, vmulbc_x(load(&sp256), qmtc2(-1.0f)));
        vec4f qa = qmtc2(att), q1 = load(&aimQuat), q2 = load(&sp256);
        store(ikQuat, vmaddbc_w(vmulbc_x(q1, qa), q2, vsubbc_w(VF00, qa)));
        vec4f o = load(ikQuat);
        vec4f os = vmul(o, o);
        os = vaddbc_w(vaddbc_z(vaddbc_y(os, os), os), os);
        store(ikQuat, vmulq(o, vrsqrt(VF00.w, os.x)));
        uint8_t* tb = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->localQuats)) +
                      (static_cast<uint32_t>(work->nodeIndex) << 4);
        store(tb, quat_mul(load(tb), load(ikQuat)));  // 40201dec
        vec4f fn = load(tb);
        vec4f fs = vmul(fn, fn);
        fs = vaddbc_w(vaddbc_z(vaddbc_y(fs, fs), fs), fs);
        store(tb, vmulq(fn, vrsqrt(VF00.w, fs.x)));
        aimRec->aiming = 1;
        return 1;
    }
    uint8_t* sb = reinterpret_cast<uint8_t*>(aimRec->ikQuat);
    if (aimRec->aiming != 0) {
        aimRec->fade = 1.0f;
        aimRec->fadeOutTime = typeParam->fadeOutTime;
    }
    float tm = aimRec->fade;
    if (tm > 0) {
        float mx = aimRec->fadeOutTime;
        if (mx > 0) {
            tm -= ::vu0::ps2_div(gcGlobal()->animeDelta, mx);
            aimRec->fade = tm;
        } else {
            // 40224c40 bc1fl: the swc1 f0(=0),36(s3) slot runs only when !(0 < +40).
            aimRec->fade = 0;
        }
        tm = aimRec->fade;
        if (tm < 0)
            tm = 0;
        aimRec->fade = tm;
        if (tm > 0) {
            store(&sp256, load((const uint8_t*)::IdentityQuaternion));
            vec4f d1 = load(sb), d2 = load(&sp256);
            vec4f dp = vmul(d1, d2);
            dp = vaddbc_w(vaddbc_z(vaddbc_y(dp, dp), dp), dp);
            if (detail_vu0::signBit(dp.x) != 0)  // bgez on the word
                store(&sp256, vmulbc_x(load(&sp256), qmtc2(-1.0f)));
            vec4f b = qmtc2(tm), q1 = load(sb), q2 = load(&sp256);
            store(sb, vmaddbc_w(vmulbc_x(q1, b), q2, vsubbc_w(VF00, b)));
            vec4f o = load(sb);
            vec4f os = vmul(o, o);
            os = vaddbc_w(vaddbc_z(vaddbc_y(os, os), os), os);
            store(sb, vmulq(o, vrsqrt(VF00.w, os.x)));
            uint8_t* tb = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->localQuats)) +
                          (static_cast<uint32_t>(work->nodeIndex) << 4);
            store(tb, quat_mul(load(tb), load(sb)));  // 40201fa4
            vec4f fn = load(tb);
            vec4f fs = vmul(fn, fn);
            fs = vaddbc_w(vaddbc_z(vaddbc_y(fs, fs), fs), fs);
            store(tb, vmulq(fn, vrsqrt(VF00.w, fs.x)));
            aimRec->aiming = 0;
            return 0;
        }
    }
    store(sb, VF00);
    aimRec->aiming = 0;
    return 0;
}

}  // namespace gamecore
