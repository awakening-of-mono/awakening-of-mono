#pragma once
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/motion/motion_kind_struct.h"

#include <cstdint>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/math/ios_math_constants.h"
#include "../../../kernel/memory/ps2_memory.h"
#include "../../boot/gamecore_data.h"
#include "../../../manager/character/character_class_struct.h"
#include "tail_ik_work_struct.h"

namespace gamecore {

extern int32_t DldSysUndefSymbol;

// Exact port of nico_calcTailGenealogicalNodeNext (RETAIL GAMECORE 0x40228A28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40205AD8 -- the angle limit is one multiply by pi/180, not *pi then /180
// UPGRADED: mods -- nico_calcTailGenealogicalNodeNext is hookable
inline void nico_calcTailGenealogicalNodeNext(uint32_t* entity) {
    AOM_MOD_HOOK(nico_calcTailGenealogicalNodeNext, entity);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    uint32_t* const nodeCount = &tailGenealogicalNodeCount();

    alignas(16) float alignedBoneQuat[4] = {};
    alignas(16) float mtxRow0[4] = {};
    alignas(16) float mtxRow1[4] = {};
    alignas(16) float mtxRow2[4] = {};
    alignas(16) float mtxRow3[4] = {};
    alignas(16) float invRow0[4] = {};
    alignas(16) float invRow1[4] = {};
    alignas(16) float invRow2[4] = {};
    alignas(16) float invRow3[4] = {};
    alignas(16) float localDir[4] = {};
    alignas(16) float diffQuat[4] = {};
    vec4f vf4{}, vf5{}, vf6{}, vf7{}, vf8{}, vf9{}, vf10{}, vf11{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
    vec4f vf24{}, vf25{}, vf26{}, vf28{}, vf29{}, acc{};
    float q = 0.0f;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const int32_t charObj = static_cast<int32_t>(entity[0]);
    const uint32_t tailWorkAddr =
        ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                              ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))))
            ->workModules[3];
    uint8_t* const wk = ps2ptr<uint8_t>(tailWorkAddr);

    const uint32_t ref = entity[6];
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t paramRec = 0;
    if (base != 0 && base != undef)
        paramRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;

    if (reinterpret_cast<TailIKWork*>(wk)->chainStarted == 0) {
        std::memcpy(wk + (*nodeCount << 4) + 640, ps2ptr<uint8_t>((entity[5] << 6) + entity[2] + 48u), 16);
        std::memcpy(wk + (*nodeCount << 4), ps2ptr<uint8_t>((entity[5] << 4) + entity[3]), 16);
        std::memcpy(wk + (*nodeCount << 4) + 320, ps2ptr<uint8_t>((entity[5] << 4) + entity[1]), 16);
        ++*nodeCount;
        return;
    }

    const uint32_t ctrl =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))
            ->animation.curAnimation->motionFlags;
    if (((ctrl >> 3) & 1u) == 0) {
        const float blend = reinterpret_cast<TailIKWork*>(wk)->blend;
        if (0.0f < blend) {
            uint8_t* const boneQuat = ps2ptr<uint8_t>((entity[5] << 4) + entity[1]);
            std::memcpy(alignedBoneQuat, boneQuat, 16);
            uint8_t* const prevQuat = wk + (*nodeCount << 4) + 320;
            vf14 = load(prevQuat);
            vf15 = load(alignedBoneQuat);
            vf15 = vmul(vf14, vf15);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            int32_t dotBits;
            std::memcpy(&dotBits, &vf15.x, 4);
            if (dotBits < 0) {
                vf5 = load(alignedBoneQuat);
                vf6 = qmtc2(-1.0f);
                vf5 = vmulbc_x(vf5, vf6);
                store(alignedBoneQuat, vf5);
            }
            vf7 = qmtc2(blend);
            vf5 = load(prevQuat);
            vf6 = load(alignedBoneQuat);
            vf8.w = vsubbc_x(VF00, vf7).w;
            acc = vmulbc_x(vf5, vf7);
            vf9 = vmaddbc_w(acc, vf6, vf8);
            store(boneQuat, vf9);
            uint8_t* const outQuat = ps2ptr<uint8_t>((entity[5] << 4) + entity[1]);
            vf14 = load(outQuat);
            vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            q = vrsqrt(VF00.w, vf15.x);
            vf15 = vmulq(vf14, q);
            store(outQuat, vf15);
            ::manager::GetMotionMatrixOfTargetFromParent(
                ps2ptr<float>(entity[2]), ps2ptr<float>(entity[3]), static_cast<int32_t>(entity[4]),
                ps2ptr<const float>(entity[1]), ps2ptr<const float>(entity[45]), ps2ptr<const float>(entity[46]),
                entity[5]);
        } else {
            std::memcpy(wk + (*nodeCount << 4) + 320, ps2ptr<uint8_t>((entity[5] << 4) + entity[1]), 16);
        }
        std::memcpy(wk + (*nodeCount << 4) + 640, ps2ptr<uint8_t>((entity[5] << 6) + entity[2] + 48u), 16);
        std::memcpy(wk + (*nodeCount << 4), ps2ptr<uint8_t>((entity[5] << 4) + entity[3]), 16);
        ++*nodeCount;
        return;
    }

    ::manager::GetMotionMatrixOfTargetFromParent(
        ps2ptr<float>(entity[2]), ps2ptr<float>(entity[3]), static_cast<int32_t>(entity[4]),
        ps2ptr<const float>(entity[1]), ps2ptr<const float>(entity[45]), ps2ptr<const float>(entity[46]), entity[5]);
    const uint32_t n = *nodeCount;
    uint8_t* const nodePos = wk + (n << 4) + 640;
    std::memcpy(nodePos, ps2ptr<uint8_t>((entity[5] << 6) + entity[2] + 48u), 16);
    *reinterpret_cast<float*>(nodePos + 12) = 1.0f;
    float angle = *ps2ptr<float>(paramRec);

    vf12 = vmove_xyz(vf12, vaddbc_w(VF00, VF00));
    vf11 = load(wk + (n << 4) - 16);
    vf14.w = vmr32(VF00).w;
    vf15.w = vmr32(VF00).w;
    vf16.w = vmr32(VF00).w;
    acc = vmove_xyz(acc, vopmula(vf11, vf12));
    vf11 = vmove_xyz(vf11, vmadd(acc, VF00, VF00));
    vf10 = vmove_xyz(vf10, vmadd(acc, vf11, vf12));
    vf13 = vmove_xyz(vf13, vmul(vf11, vf10));
    acc = vmove_xyz(acc, vopmula(vf11, vf10));
    vf15 = vmove_xyz(vf15, vmaddbc_w(acc, vf10, vf11));
    vf16 = vmove_xyz(vf16, vmsubbc_w(acc, vf10, vf11));
    acc = vmove_xyz(acc, vopmula(vf13, vf12));
    vf17 = vmove_xyz(vf17, vmadd(acc, vf13, vf12));
    acc = vmove_xyz(acc, vopmula(vf15, vf12));
    vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));
    vf14 = vmove_xyz(vf14, vsub(vf12, vf17));
    vf17.y = vf14.y;
    vf17.z = vf14.z;
    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17.y;
    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17.z;
    store(mtxRow0, vf14);
    store(mtxRow1, vf15);
    store(mtxRow2, vf16);
    vf4 = load(nodePos);
    vf4.w = VF00.w;
    store(mtxRow3, vf4);

    vf24 = load(mtxRow3);
    vf25.x = vsubbc_w(VF00, VF00).x;
    vf28 = vmove_xyz(vf28, vmulbc_x(vf24, vf25));
    vf28.w = vsub(vf28, vf28).w;
    {
        const vec4i t0 = load_i(mtxRow0);
        const vec4i t1 = load_i(mtxRow1);
        const vec4i t2 = load_i(mtxRow2);
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        const vec4i t4 = pextlw(t1, t0);
        const vec4i t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2);
        const vec4i t7 = pextuw(t3, t2);
        const vec4i c0 = pcpyld(t6, t4);
        const vec4i c1 = pcpyud(t4, t6);
        const vec4i c2 = pcpyld(t7, t5);
        std::memcpy(&vf24, &c0, 16);
        std::memcpy(&vf25, &c1, 16);
        std::memcpy(&vf26, &c2, 16);
    }
    acc = vmulbc_x(vf24, vf28);
    acc = vmaddbc_y(acc, vf25, vf28);
    acc = vmaddbc_z(acc, vf26, vf28);
    vf29 = vmaddbc_w(acc, VF00, vf28);
    vf29.w = vsub(vf29, vf29).w;
    vf29.w = vadd(vf29, VF00).w;
    store(invRow0, vf24);
    store(invRow1, vf25);
    store(invRow2, vf26);
    store(invRow3, vf29);

    vf8 = load(nodePos + 16);
    vf14 = load(invRow0);
    vf15 = load(invRow1);
    vf16 = load(invRow2);
    vf17 = load(invRow3);
    acc = vmulbc_x(vf14, vf8);
    acc = vmaddbc_y(acc, vf15, vf8);
    acc = vmaddbc_z(acc, vf16, vf8);
    vf10 = vmaddbc_w(acc, vf17, vf8);
    store(localDir, vf10);
    vf5 = load(localDir);
    vf7 = vmove_xyz(vf7, vmul(vf5, vf5));
    acc.w = vmulbc_x(VF00, vf7).w;
    acc.w = vmaddbc_y(acc, VF00, vf7).w;
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    q = vrsqrt(VF00.w, vf7.w);
    vf5 = vmove_xyz(vf5, vmulq(vf5, q));
    store(localDir, vf5);
    vf5 = load(localDir);
    vf6 = qmtc2(-1.0f);
    vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
    store(localDir, vf5);
    localDir[3] = 1.0f;
    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, localDir, ::ZUnitVector, ::YUnitVector);
    vf14 = load(diffQuat);
    vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    q = vrsqrt(VF00.w, vf15.x);
    vf15 = vmulq(vf14, q);
    store(diffQuat, vf15);

    angle = angle * kDegToRad;  // 40228d08
    ::kernel::GetLimitationQuaternion(ps2ptr<float>((entity[5] << 4) + entity[1]), diffQuat, angle + angle);

    uint8_t* const nodeQuat = wk + (*nodeCount << 4);
    vf11 = load(nodeQuat - 16);
    vf12 = load(ps2ptr<uint8_t>((entity[5] << 4) + entity[1]));
    vf13 = quat_mul(vf12, vf11);
    store(nodeQuat, vf13);
    uint8_t* const normQuat = wk + (*nodeCount << 4);
    vf14 = load(normQuat);
    vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    q = vrsqrt(VF00.w, vf15.x);
    vf15 = vmulq(vf14, q);
    store(normQuat, vf15);
    std::memcpy(wk + (*nodeCount << 4) + 320, ps2ptr<uint8_t>((entity[5] << 4) + entity[1]), 16);
    ::manager::GetMotionMatrixOfTargetFromParent(
        ps2ptr<float>(entity[2]), ps2ptr<float>(entity[3]), static_cast<int32_t>(entity[4]),
        ps2ptr<const float>(entity[1]), ps2ptr<const float>(entity[45]), ps2ptr<const float>(entity[46]), entity[5]);
    ++*nodeCount;
}

}  // namespace gamecore
