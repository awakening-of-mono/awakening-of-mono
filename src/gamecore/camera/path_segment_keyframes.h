#pragma once
#include "path_segments_decls.h"
#include "../effects/death_tentacle_work_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {
inline void* texSearchMopByName(const char* name);
}  // 0x4022CD88

namespace manager {
inline void meshDisp(int meshObj);
inline void meshFlip(int meshObj);
inline void modelResetSurface(int32_t index);
}

// Resolved from initNicoEntity placeholder (reloc vaddr 0x40142d4c):
extern void generateRibbonStripMesh(::gamecore::DeathTentacleNodeWork* obj, uintptr_t handle2, uintptr_t handle3,
                                    int32_t mode,
                                    int32_t index);  // 0x40142598
// Resolved from initNicoEntity placeholder (reloc vaddr 0x40142e2c):
extern void generateRibbonPathOffsets(::gamecore::DeathTentacleNodeWork* obj, uint8_t* outBuf);  // 0x40142078
// Resolved from initNicoEntity placeholder (reloc vaddr 0x40142e38):
extern void debugDrawPathLines(void* obj, void* vertexData);  // 0x40142300

// Exact port of drawDeathTentacleRibbon (RETAIL GAMECORE 0x40148808)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40142CB8 -- resets surface 18 after the layer push; micro code 10
// UPGRADED: mods -- drawDeathTentacleRibbon is hookable
//   For active path entries, emits segment dispatch calls for each nonzero
//   element at +0x14 and then renders/updates each referenced segment object.
//   Mode +0x10 == 1 runs the alternate two-call dispatch for field +0x34.
inline void drawDeathTentacleRibbon(std::uintptr_t nodeWork, std::uintptr_t unreadA1, std::uintptr_t unreadA2,
                                    int32_t pointIdx) {
    AOM_MOD_HOOK(drawDeathTentacleRibbon, nodeWork, unreadA1, unreadA2, pointIdx);
    ::gamecore::DeathTentacleNodeWork* const nodeWorkObj =
        reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(nodeWork);
    if (nodeWorkObj->pointCount <= pointIdx) {
        return;
    }

    int32_t mode = nodeWorkObj->drawMode;
    if (mode == 0) {
        int32_t count = nodeWorkObj->owner->segmentMeshCount;
        int32_t previous = 0;
        int32_t segment_ofs = 0;
        int32_t* entry = &nodeWorkObj->segmentMeshes[0];

        for (int32_t i = 0; i < count; ++i) {
            bool last = (i == count - 1);
            int32_t next = last ? 0 : entry[1];
            int32_t current = 0;
            if (*entry != 0) {
                // 0x40142d4c: a0 obj, a1 *entry, a2 previous, a3 next, t0 segment start (t1 is set, unread)
                generateRibbonStripMesh(nodeWorkObj, *entry, previous, next, segment_ofs);
                current = *entry;
            }
            previous = current;
            segment_ofs += 0x1d;
            ++entry;
        }

        entry = &nodeWorkObj->segmentMeshes[0];
        for (int32_t i = 0; i < count; ++i, ++entry) {
            int32_t object = *entry;
            if (object == 0) {
                continue;
            }

            ::kernel::iosDlPushLayer(0x12);
            ::manager::modelResetSurface(0x12);
            uint64_t handle =
                reinterpret_cast<uint64_t>(::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(
                    static_cast<std::uint32_t>(cell::gamecore::strBossWorm))));  // reloc 0x40142d9c -> (anon sect8)
            ::manager::texTransRequest(static_cast<int32_t>(handle), 0, 0);
            ::kernel::gsRegBegin();
            ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x51001);
            ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
            ::kernel::gsRegEnd();
            ::manager::transMicroCode(10);
            ::manager::meshDisp(object);
            ::manager::meshFlip(object);
            ::kernel::iosDlPopLayer();
        }
    } else if (mode == 1) {
        int32_t value = nodeWorkObj->ribbonPathTable;
        generateRibbonPathOffsets(nodeWorkObj, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(value)));
        debugDrawPathLines(reinterpret_cast<void*>(nodeWork),
                           ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(value)));
    }
}

// Exact port of interpolatePathKeyframes (PREVIEW GAMECORE 0x401438B8)
// Name invented: not in the binary
// UPGRADED: mods -- interpolatePathKeyframes is hookable
inline int32_t interpolatePathKeyframes(::gamecore::DeathTentacleNodeWork* obj, uint8_t* outValue,
                                        int32_t keyframeIndex) {
    AOM_MOD_HOOK(interpolatePathKeyframes, obj, outValue, keyframeIndex);
    using namespace vu0;
    alignas(16) float q[4];                               // sp+16
    alignas(16) float v[4];                               // sp+0
    ::kernel::GetDifferencialQuaternionWithNoRegularize(  // 401438fc
        q, ::YUnitVector, &obj->baseDir[0], ::XUnitVector);
    const uint32_t keyframes = obj->points.addr;  // 40143900 (delay)
    float& pos9c = obj->endPointPos;
    float& pos94 = obj->startPointPos;
    int32_t idx = keyframeIndex;  // s1

    if (obj->emergingFromBase == 0) {  // 40143908 bnel
        float endPos = pos9c;          // 40143910
        idx = 1;                       // 40143914
        const float step = ::vu0::ps2_div(obj->motion.targetDist,
                                          obj->segmentLength);  // 40143934
        const int32_t whole = ::vu0::ps2_cvt_w_s(endPos);       // 4014391c
        const float frac = endPos - static_cast<float>(whole);  // 40143940
        endPos = endPos + step;                                 // 40143944
        if (frac == 0.0f)
            idx = 0;                                     // 40143948..54
        pos9c = endPos;                                  // 40143950 (delay)
        const int32_t count = obj->pointCount;           // 40143958
        const float countF = static_cast<float>(count);  // 4014396c
        idx += ::vu0::ps2_cvt_w_s(endPos);               // 40143974
        if (count < idx)
            idx = count;       // 40143978..80
        pos94 = pos94 + step;  // 40143988 (delay)
        if (countF < endPos)
            pos9c = countF;  // 4014397c..8c
        if (countF < pos94)
            pos94 = countF;  // 40143990..9c
        return idx;
    }

    *reinterpret_cast<float*>(outValue) = 0.0f;                                  // 4014390c (likely delay)
    const uint8_t* const origin = reinterpret_cast<uint8_t*>(&obj->basePos[0]);  // 401439a8
    int32_t count = obj->pointCount;                                             // 401439b0
    while (idx < count) {                                                        // 40143ad8
        const vec4f kf = load(::kernel::ps2mem::ps2ptr<const void>(
            static_cast<std::uint32_t>(keyframes + static_cast<uint32_t>(idx << 4))));  // 401439cc
        const vec4f o = load(origin);
        store(v, {kf.x - o.x, kf.y - o.y, kf.z - o.z, kf.w});  // 401439d4 vsub.xyz
        v[3] = 1.0f;                                           // 401439ec
        const vec4f vf8 = load(v);

        // 401439f4..40143a50: the quaternion at sp+16 -> rows vf14/vf15/vf16.
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
        vec4f vf11 = load(q);
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf17 = {0.0f, 0.0f, 0.0f, 0.0f};
        vec4f acc = vopmula(vf11, vf12);
        vf11 = {acc.x, acc.y, acc.z, vf11.w};
        const vec4f vf10a = {acc.x + vf11.x * vf12.x, acc.y + vf11.y * vf12.y, acc.z + vf11.z * vf12.z, 0.0f};
        const vec4f vf13 = {vf11.x * vf10a.x, vf11.y * vf10a.y, vf11.z * vf10a.z, 0.0f};
        acc = vopmula(vf11, vf10a);
        vf15 = {acc.x + vf10a.x * vf11.w, acc.y + vf10a.y * vf11.w, acc.z + vf10a.z * vf11.w, vf15.w};
        vf16 = {acc.x - vf10a.x * vf11.w, acc.y - vf10a.y * vf11.w, acc.z - vf10a.z * vf11.w, vf16.w};
        acc = vopmula(vf13, vf12);
        vf17 = {acc.x + vf13.x * vf12.x, acc.y + vf13.y * vf12.y, acc.z + vf13.z * vf12.z, vf17.w};
        acc = vopmula(vf15, vf12);
        vf15 = {acc.x, acc.y, acc.z, vf15.w};
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
        vf17.y = vf14.y;
        vf17.z = vf14.z;  // 40143a38 vmove.yz vf17,vf14
        vf14.y = vf16.y;  // 40143a3c
        vf16.y = vf15.y;  // 40143a40
        vf15.y = vf17.y;  // 40143a44
        vf14.z = vf15.z;  // 40143a48
        vf15.z = vf16.z;  // 40143a4c
        vf16.z = vf17.z;  // 40143a50

        // 40143a54..60: vf10 = vf14*x + vf15*y + vf16*z + vf0*w
        store(v, {vf14.x * vf8.x + vf15.x * vf8.y + vf16.x * vf8.z + VF00.x * vf8.w,
                  vf14.y * vf8.x + vf15.y * vf8.y + vf16.y * vf8.z + VF00.y * vf8.w,
                  vf14.z * vf8.x + vf15.z * vf8.y + vf16.z * vf8.z + VF00.z * vf8.w,
                  vf14.w * vf8.x + vf15.w * vf8.y + vf16.w * vf8.z + VF00.w * vf8.w});

        const float y = v[1];                                   // 40143a68
        const float d = ::vu0::ps2_div(y, obj->segmentLength);  // 40143a84
        int32_t pointIdx = obj->startPointIndex;                // 40143a78
        const int32_t next = pointIdx + 1;                      // 40143a90
        pos94 = static_cast<float>(pointIdx) + d;               // 40143aa4
        pos9c = static_cast<float>(idx) + d;                    // 40143aac (delay)
        if (y < 0.0f) {                                         // 40143a98 / aa8
            *reinterpret_cast<float*>(outValue) = -y;           // 401439b8 / c0
            return idx;                                         // 40143ae8
        }
        if (obj->advanceStartPoint != 0) {  // 40143ab0
            obj->startPointIndex = next;    // 40143abc
            pointIdx = next;
        }
        count = obj->pointCount;  // 40143ab8 / ac4
        if (pointIdx == count)
            obj->startPointIndex = count - 1;  // 40143ac8..d0
        ++idx;                                 // 40143ad4
    }
    obj->emergingFromBase = 0;  // 40143ae4
    return idx;
}
