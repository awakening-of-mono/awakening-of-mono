#pragma once
#include "ai_util_decls.h"
#include "../../../manager/animation/skel_focus_def_struct.h"
#include <cstdint>
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../perception_work_struct.h"

namespace gamecore {

extern std::int32_t equipmentInvisibilityCloak();
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*,
                                                                          void*);  // link/bridges/aomcc_dispatch.h
extern std::int32_t SCRGetCollisionCallBack(::manager::GeometryPointer* resultDest, uint64_t* startPos,
                                            uint64_t* endPos, void* colGroup, void* judgeFunc, void* judgeArg);

// Exact port of perceptionExec (RETAIL GAMECORE 0x402232A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402004A8 -- character class offsets; radians times 180/pi (0x42652EE0)
// UPGRADED: mods -- perceptionExec is hookable
inline std::int32_t perceptionExec(uint64_t objectId, void* paramStruct, void* outResult, void* posTransform) {
    AOM_MOD_HOOK(perceptionExec, objectId, paramStruct, outResult, posTransform);
    using namespace vu0;
    ::manager::CharacterClass* characterPtr =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objectId)));
    ::manager::LayoutClass* layoutPtr =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objectId)));
    const PerceptionWork* const work = static_cast<const PerceptionWork*>(paramStruct);
    PerceptionResult* const result = static_cast<PerceptionResult*>(outResult);
    const SCRPerceptionParam* thresholds = ::kernel::ps2mem::ps2ptr<SCRPerceptionParam>(work->param);
    result->inNearRange = 0;
    result->inView = 0;
    if (equipmentInvisibilityCloak() != 0) {
        return 0;
    }
    // Hoist variables to avoid goto-over-initialization (C2362)
    float yval, thresh1, div2;
    alignas(16) float sp_quat0[4], sp_quat1[4], sp_matrix1[16], sp_rmat1[16], sp_vec1[4];
    alignas(16) float sp_matrix2[16], sp_rmat2[16], sp_vec2[4], sp_vec3[4];
    // Low-4GB arena: SCRGetCollisionCallBack copies the hit into it through CopyGeometryPointer,
    // which takes the destination as a 4-byte word.
    static thread_local const std::uintptr_t s_collision = ::kernel::ps2mem::createPartition(64, 0x10);
    uint8_t* const sp_collision = reinterpret_cast<uint8_t*>(s_collision);
    void* nodePtr = reinterpret_cast<void*>(static_cast<std::uintptr_t>(work->focusDef));
    if (nodePtr != nullptr) {
        ::manager::GetMotionNodeQuaternionPos(sp_quat1, sp_quat0,
                                              reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(objectId)),
                                              static_cast<const ::manager::SkelFocusDef*>(nodePtr)->focusNode, 1);
    } else {
        store(sp_quat1, load(characterPtr->rootQuaternion));
        uint32_t innerPtr32 = layoutPtr->posPtr.addr;
        store(sp_quat0, load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(innerPtr32))));
    }
    // Line 45: vaddbc.xyz.w vf12,vf0,vf0 � write xyz from vf0+vf0.w broadcast
    vec4f vf12_tmp = vaddbc_w(VF00, VF00);
    vec4f vf12 = {vf12_tmp.x, vf12_tmp.y, vf12_tmp.z, 0.0f};
    vec4f vf11 = load(characterPtr->rootQuaternion);
    vec4f vf0 = VF00, vf14 = vmr32(vf0), vf15 = vmr32(vf0), vf16 = vmr32(vf0), acc = vopmula(vf11, vf12);
    vf11 = {acc.x, acc.y, acc.z, vf11.w};
    vec4f vf10 = vmadd(acc, vf11, vf12), vf13 = vmul(vf11, vf10);
    acc = vopmula(vf11, vf10);
    vf15 = vmaddbc_w(acc, vf10, vf11);
    vf16 = vmsubbc_w(acc, vf10, vf11);
    acc = vopmula(vf13, vf12);
    vec4f vf17 = vmadd(acc, vf13, vf12);
    acc = vopmula(vf15, vf12);
    vf15 = vmadd(acc, vf0, vf0);
    vf14 = vsub(vf12, vf17);
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(sp_rmat1 + 0, vf14);
    store(sp_rmat1 + 4, vf15);
    store(sp_rmat1 + 8, vf16);
    vec4f vf4 = load(sp_quat0);
    vf4 = vmove_w(vf4, vf0);
    store(sp_rmat1 + 12, vf4);
    vec4f vf24 = load(sp_rmat1 + 12), vf25 = {vf0.x - vf0.w, 0.0f, 0.0f, 0.0f},
          vf28 = vmulbc_x(vf24, vf25);  // 0x402005DC vsubbc.x.w / 0x402005E0 vmulbc.xyz.x: vf28 = -pos
    vf28.w = 0.0f;                      // Line 80: vsub.w vf28,vf28,vf28 � dest mask w only
    __m128i r0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_rmat1 + 0)),
            r1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_rmat1 + 4)),
            r2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_rmat1 + 8)),
            r3 = _mm_set_epi32(0, 0, 0, *reinterpret_cast<const uint32_t*>(&vf0.x));
    __m128i t4 = _mm_unpacklo_epi32(r0, r1), t5 = _mm_unpackhi_epi32(r0, r1), t6 = _mm_unpacklo_epi32(r2, r3),
            t7 = _mm_unpackhi_epi32(r2, r3);
    __m128i c0 = _mm_unpacklo_epi64(t4, t6), c1 = _mm_unpackhi_epi64(t4, t6), c2 = _mm_unpacklo_epi64(t5, t7);
    vf24 = *reinterpret_cast<const vec4f*>(&c0);
    vf25 = *reinterpret_cast<const vec4f*>(&c1);
    vec4f vf26 = *reinterpret_cast<const vec4f*>(&c2);
    acc = vmulabc_x(vf24, vf28);
    acc = vmaddabc_y(acc, vf25, vf28);
    acc = vmaddabc_z(acc, vf26, vf28);
    vec4f vf29 = vmaddbc_w(acc, vf0, vf28);
    vf29.w = 1.0f;  // Lines 100-101: vsub.w + vadd.w vf29,vf29,vf0
    store(sp_matrix1 + 0, vf24);
    store(sp_matrix1 + 4, vf25);
    store(sp_matrix1 + 8, vf26);
    store(sp_matrix1 + 12, vf29);
    vec4f vf8 = load(reinterpret_cast<const float*>(posTransform));
    vf14 = load(sp_matrix1 + 0);
    vf15 = load(sp_matrix1 + 4);
    vf16 = load(sp_matrix1 + 8);
    vf17 = load(sp_matrix1 + 12);
    acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vf10 = vmaddbc_w(acc, vf17, vf8);
    store(sp_vec1, vf10);
    // Line 117: ZeroPoint is (0,0,0,1) = VF00
    vec4f vf5 = VF00, vf6 = load(sp_vec1), vf7 = vsub(vf5, vf6);
    vf7 = vmul(vf7, vf7);  // vmul.xz, then vaddbc.x.z
    float dist1 = vsqrt(vaddbc_z(vf7, vf7).x), thresh0 = thresholds->nearRange;
    if (!(!(dist1 <= thresh0))) {
        yval = sp_vec1[1];
        thresh1 = thresholds->nearHeight;
        if (!(!(std::abs(yval) <= thresh1))) {
            result->inNearRange = 1;
        }
    }
    // Line 142: vaddbc.xyz.w vf12,vf0,vf0
    vf12_tmp = vaddbc_w(vf0, vf0);
    vf12 = {vf12_tmp.x, vf12_tmp.y, vf12_tmp.z, vf12.w};
    vf11 = load(sp_quat1);
    vf14 = vmr32(vf0);
    vf15 = vmr32(vf0);
    vf16 = vmr32(vf0);
    acc = vopmula(vf11, vf12);
    vf11 = {acc.x, acc.y, acc.z, vf11.w};
    vf10 = vmadd(acc, vf11, vf12);
    vf13 = vmul(vf11, vf10);
    acc = vopmula(vf11, vf10);
    vf15 = vmaddbc_w(acc, vf10, vf11);
    vf16 = vmsubbc_w(acc, vf10, vf11);
    acc = vopmula(vf13, vf12);
    vf17 = vmadd(acc, vf13, vf12);
    acc = vopmula(vf15, vf12);
    vf15 = vmadd(acc, vf0, vf0);
    vf14 = vsub(vf12, vf17);
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(sp_rmat2 + 0, vf14);
    store(sp_rmat2 + 4, vf15);
    store(sp_rmat2 + 8, vf16);
    vf4 = load(sp_quat0);
    vf4 = vmove_w(vf4, vf0);
    store(sp_rmat2 + 12, vf4);
    vf24 = load(sp_rmat2 + 12);
    vf25 = {vf0.x - vf0.w, 0.0f, 0.0f, 0.0f};
    vf28 = vmulbc_x(vf24, vf25);
    vf28.w = 0.0f;  // Line 177: vsub.w vf28,vf28,vf28
    r0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_rmat2 + 0));
    r1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_rmat2 + 4));
    r2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_rmat2 + 8));
    r3 = _mm_set_epi32(0, 0, 0, *reinterpret_cast<const uint32_t*>(&vf0.x));
    t4 = _mm_unpacklo_epi32(r0, r1);
    t5 = _mm_unpackhi_epi32(r0, r1);
    t6 = _mm_unpacklo_epi32(r2, r3);
    t7 = _mm_unpackhi_epi32(r2, r3);
    c0 = _mm_unpacklo_epi64(t4, t6);
    c1 = _mm_unpackhi_epi64(t4, t6);
    c2 = _mm_unpacklo_epi64(t5, t7);
    vf24 = *reinterpret_cast<const vec4f*>(&c0);
    vf25 = *reinterpret_cast<const vec4f*>(&c1);
    vf26 = *reinterpret_cast<const vec4f*>(&c2);
    acc = vmulabc_x(vf24, vf28);
    acc = vmaddabc_y(acc, vf25, vf28);
    acc = vmaddabc_z(acc, vf26, vf28);
    vf29 = vmaddbc_w(acc, vf0, vf28);
    vf29.w = 1.0f;  // Lines 197-198: vsub.w + vadd.w
    store(sp_matrix2 + 0, vf24);
    store(sp_matrix2 + 4, vf25);
    store(sp_matrix2 + 8, vf26);
    store(sp_matrix2 + 12, vf29);
    vf8 = load(reinterpret_cast<const float*>(posTransform));
    vf14 = load(sp_matrix2 + 0);
    vf15 = load(sp_matrix2 + 4);
    vf16 = load(sp_matrix2 + 8);
    vf17 = load(sp_matrix2 + 12);
    acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vf10 = vmaddbc_w(acc, vf17, vf8);
    store(sp_vec2, vf10);
    *reinterpret_cast<__m128i*>(sp_vec3) = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_vec2));
    *reinterpret_cast<uint32_t*>(reinterpret_cast<std::uintptr_t>(sp_vec3) + 4) = 0;
    vf5 = load(sp_vec3);
    vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(vf0, vf7);
    acc = vmaddabc_y(acc, vf0, vf7);
    vf7 = vmaddbc_z(acc, vf0, vf7);
    float inv_len1 = vrsqrt(vf0.w, vf7.w);
    vf5 = vmove_xyz(vf5, vmulq(vf5, inv_len1));
    store(sp_vec3, vf5);
    float angle1 = ::kernel::iosGetATan2fExact(sp_vec3[0], sp_vec3[2]);
    result->yaw = angle1;
    *reinterpret_cast<__m128i*>(sp_vec3) = _mm_loadu_si128(reinterpret_cast<const __m128i*>(sp_vec2));
    *reinterpret_cast<uint32_t*>(reinterpret_cast<std::uintptr_t>(sp_vec3)) = 0;
    vf5 = load(sp_vec3);
    vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(vf0, vf7);
    acc = vmaddabc_y(acc, vf0, vf7);
    vf7 = vmaddbc_z(acc, vf0, vf7);
    float inv_len2 = vrsqrt(vf0.w, vf7.w);
    vf5 = vmove_xyz(vf5, vmulq(vf5, inv_len2));
    store(sp_vec3, vf5);
    float angle2 = ::kernel::iosGetATan2fExact(sp_vec3[1], sp_vec3[2]);
    const float kRadToDeg = 0x1.ca5dcp+5f;  // bit pattern 0x42652EE0
    result->pitch = angle2;
    if (!(!(std::abs(angle1 * kRadToDeg) <= thresholds->viewYawLimitDeg))) {
        div2 = angle2 * kRadToDeg;
        if (!(!(div2 <= thresholds->viewPitchMaxDeg))) {
            if (!(!(thresholds->viewPitchMinDeg <= div2))) {
                vf7 = load(sp_vec2);
                vf7 = vmul(vf7, vf7);
                acc = vmulabc_x(vf0, vf7);
                acc = vmaddabc_y(acc, vf0, vf7);
                vf7 = vmaddbc_z(acc, vf0, vf7);
                if (!(!(vsqrt(vf7.w) <= thresholds->viewRange))) {
                    if (SCRGetCollisionCallBack(
                            reinterpret_cast<::manager::GeometryPointer*>(sp_collision),
                            reinterpret_cast<uint64_t*>(sp_quat0), reinterpret_cast<uint64_t*>(posTransform),
                            reinterpret_cast<void*>(&gcGlobal()->perceptionColiGroup),
                            reinterpret_cast<void*>(aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                                ::kernel::name_registry::fn::gamecore::checkCollisionTypeFilter))),
                            nullptr) == 0)
                        result->inView = 1;
                }
            }
        }
    }
    uint32_t flag4 = result->inNearRange;
    if (flag4 != 0)
        return 1;
    return (result->inView == 0) ? 0 : 1;
}
// Exact port of perceptionExec2 (RETAIL GAMECORE 0x40223800)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40200A20 -- character class offsets
// UPGRADED: mods -- perceptionExec2 is hookable
//   Builds a start/end ray either from current object geometry or a requested
//   node transform, then returns true when SCRGetCollisionCallBack reports no hit.
inline bool perceptionExec2(uint64_t objectId, int paramStruct, uint64_t endPos) {
    AOM_MOD_HOOK(perceptionExec2, objectId, paramStruct, endPos);
    // 0x40200a44: jal 0x400419e0; reloc GetCharacterClass
    // a0 forwarded (saved to s2 at 0x40200a28, then untouched).
    // through uint32_t so a 32-bit PS2 address is never sign-extended
    ::manager::CharacterClass* chara =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objectId)));

    // 0x40200a50: GetLayoutClass(a0 = objectId); v0 -> s0, dereferenced below as *(s0+0x134).
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objectId)));
    ::manager::LayoutClass* const layout = layoutClass;

    // 0x40200a58 / 0x40200a60: v0 -> s0, `bne v0,zero` skips the whole body (returning 0).
    std::intptr_t cloakEquipped = equipmentInvisibilityCloak();
    bool noHit = false;

    if (cloakEquipped == 0) {
        alignas(16) uint32_t posAndQuat[8];  // sp+0x00..0x1F: two quadwords, read as one block by both callees
        // Low-4GB arena: hitGeom goes out as a 4-byte word.
        static thread_local const std::uintptr_t s_hitGeom =
            ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 64, 0x10);
        uint8_t* const hitGeom = reinterpret_cast<uint8_t*>(s_hitGeom);

        if (*::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(paramStruct + 0x44)) == 0) {
            posAndQuat[6] = reinterpret_cast<uint32_t&>(chara->rootQuaternion[2]);
            posAndQuat[7] = reinterpret_cast<uint32_t&>(chara->rootQuaternion[3]);
            uint64_t currentPos = reinterpret_cast<uint64_t&>(chara->rootQuaternion[0]);
            posAndQuat[4] = static_cast<uint32_t>(currentPos);
            posAndQuat[5] = static_cast<uint32_t>(currentPos >> 0x20);

            // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
            // would carry the neighbouring field in its upper word.
            uint64_t* layoutPos = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(layout->posPtr.addr));
            posAndQuat[2] = *reinterpret_cast<uint32_t*>(layoutPos + 1);
            posAndQuat[3] = *reinterpret_cast<uint32_t*>(reinterpret_cast<std::uintptr_t>(layoutPos) + 0xc);
            uint64_t basePos = *layoutPos;
            posAndQuat[0] = static_cast<uint32_t>(basePos);
            posAndQuat[1] = static_cast<uint32_t>(basePos >> 0x20);
        } else {
            int target = *::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(paramStruct + 0x44));
            ::manager::GetMotionNodeQuaternionPos(
                reinterpret_cast<float*>(&posAndQuat[4]), reinterpret_cast<float*>(posAndQuat),
                reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(objectId)),
                ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(target))->focusNode, 1);
        }

        const std::intptr_t hit = SCRGetCollisionCallBack(
            reinterpret_cast<::manager::GeometryPointer*>(hitGeom), reinterpret_cast<uint64_t*>(posAndQuat),
            reinterpret_cast<uint64_t*>(static_cast<std::uintptr_t>(endPos)),
            reinterpret_cast<void*>(&gcGlobal()->perceptionColiGroup),
            reinterpret_cast<void*>(aomcc_clip_ccdRecFn(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::checkCollisionTypeFilter))),
            nullptr);
        noHit = hit == 0;
    }
    return noHit;
}
}  // namespace gamecore
