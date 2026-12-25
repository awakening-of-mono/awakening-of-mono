#pragma once
#include "scr_functions_unresolved_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "scr_param_struct.h"
#include "../../kernel/kernel.h"          // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../render/lws_texture_setup.h"  // Canonical _SCRSetupLWS declaration (uint64_t return type)
#include "../../kernel/math/ios_math.h"   // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"

extern "C" {
extern const float ZUnitVector[4];  // KERNEL preview 0x40033060 (retail 0x40035150) = (0,0,1,0)
extern const float YUnitVector[4];  // KERNEL preview 0x40033050 (retail 0x40035140) = (0,1,0,0)
}

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);  // KERNEL 0x4000F9D8
}

namespace gamecore {

// Exact port of AI_GetAreaDistScale2 (PREVIEW GAMECORE 0x4018BD80):
inline float clampAndDivide(float f12, float f13) {
    float result;
    if (f12 < f13) {
        result = f12;
    } else {
        result = f13;
    }
    return result / f12;
}

// Exact port of AI_GetRandomCircleOfsXY (PREVIEW GAMECORE 0x4018C078):
inline void AI_GetRandomCircleOfsXY(void* outVec, float minRadius, float maxRadius) {
    float* out = static_cast<float*>(outVec);

    float r1 = ::kernel::iosGetRandom();
    float r2 = ::kernel::iosGetRandom();

    constexpr float PI = 0x1.921fb40000000p+1;  // 0x40490fda
    constexpr float SCALE = 32768.0f;           // 0x47000000

    float angle_raw = 2.0f * r1 * PI;
    float scale = minRadius + (maxRadius - minRadius) * r2;
    angle_raw = angle_raw * SCALE;
    angle_raw = angle_raw / PI;

    int16_t angle_int = static_cast<int16_t>(static_cast<int32_t>(angle_raw));

    float sin_val = iosGetTableCos(static_cast<int32_t>(angle_int));
    float cos_val = iosGetTableSin(static_cast<int32_t>(angle_int));

    out[0] = sin_val * scale;
    out[1] = -cos_val * scale;
    out[2] = 0.0f;
    out[3] = 0.0f;
}

// Forward declarations used by physicalOp
extern "C" {
void SetScriptLayoutObjLetterProcMode(void* obj, int param);
uint32_t _SCRMallocAlign(uintptr_t memory, uint32_t size, uint32_t align);
void SCRPlayerGetWeapon(std::int32_t weaponId);
uint32_t sendArrowInfo(uint64_t obj);
void sendArrowPos(uint32_t* out, uint64_t obj);
float iosGetSinf(float val);
}
float SCRGetXZAngle(void* vectorPtr);

// GAMECORE sect=0 runtime-linked DATA imports (sym.addr=0, addend=0), so the relocation's
// NAME is the whole identity -- no symbol table defines them.  Each cell holds the WORD AT
// the import; physicalOp does the second load itself.  Definitions in link/link_globals.cpp.

// Exact port of physicalOp (RETAIL GAMECORE 0x40173BD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016C140 -- the group is gcGlobalVar+0x2B0 (preview +0x268)
inline void physicalOp() {
    using namespace vu0;

    void* ctx = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // s1
    uintptr_t work =
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x33)));  // s2
    ::manager::ScriptLayoutClass* mgr = ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(ctx));
    mgr->workPartition = static_cast<uint32_t>(work);
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    mgr = ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(ctx));  // s0
    mgr->work = _SCRMallocAlign(work, 0, 0x10);

    float f22_accum = 0.0f;  // approach accumulator f22
    scrRunM(1);

    uintptr_t firstObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // s2 (a0 = s3)
    float f26_three = 3.0f;                                                                       // f26
    SCRPlayerGetWeapon(5);
    SCRPlayerGetWeapon(4);
    SCRPlayerGetWeapon(1);

    ::manager::LayoutClass* workData0 = ::manager::GetLayoutClass(ctx);  // s0 (reloaded)
    ::manager::LayoutClass* workData1 = ::manager::GetLayoutClass(ctx);  // v0

    // 0x4016c238 `lui v1,%hi` + 0x4016c240 `lw a0,%lo(v1)` -- a0 is the WORD AT the import,
    // not its address.
    uintptr_t lws =
        _SCRSetupLWS(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_BALL_STOP")),
                     0, workData0->posPtr.addr, workData1->quatPtr.addr,
                     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ctx)));  // s8 (t0 = s1)

    ::manager::LayoutClass* lwsData = ::manager::GetLayoutClass(reinterpret_cast<void*>(lws));  // s6

    uint8_t curPos[16];
    uint8_t curQuat[16];
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    store(curPos, load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(lwsData->posPtr.addr))));
    store(curQuat, load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(lwsData->quatPtr.addr))));

    ::_SCRStartLWS(reinterpret_cast<void*>(lws), -1, 2, nullptr);  // _SCRStartLWS

    uint8_t* targetWork = nullptr;
    ::manager::LayoutClass* targetWorkObj = reinterpret_cast<::manager::LayoutClass*>(targetWork);
    int targetWorkIdx = 0;
    if (firstObj != 0) {
        targetWork = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(reinterpret_cast<void*>(firstObj)));
        targetWorkObj = reinterpret_cast<::manager::LayoutClass*>(targetWork);
        targetWorkIdx = reinterpret_cast<int>(targetWork);
    }

    float f27_negThree = -f26_three;  // = -3.0f
    uint8_t* matPtr = nullptr;        // sp+0xf4 → points to sp+0x50
    // 40173d40 addiu s3,s3,-688 re-bases the s3 set at 40173c84 (gcGlobalVar+0x2B0), so s3
    // is gcGlobalVar.  Every `lwc1 f,384(s3)` below is the +0x180 cell, NOT the +0x190 most of
    // this family reads.
    float f24_half = 0.5f;   // f24
    float f23_zero = 0.0f;   // f23
    float f25_180 = 180.0f;  // f25

    uint8_t* velSource =
        (targetWork != nullptr) ? (reinterpret_cast<uint8_t*>(&targetWorkObj->velocity[0])) : nullptr;  // s7

    uint8_t matStorage[64];  // sp+0x50: 4x4 matrix

    do {
        float approachDist;
        uint8_t targetPos[16];

        if (firstObj != 0) {
            uint32_t arrowState = sendArrowInfo(firstObj);  // a0 = s2 (0x4016C2EC)
            if (arrowState == 1) {
                uint32_t arrowBuf[4];
                sendArrowPos(arrowBuf, firstObj);
                store(targetPos, load(arrowBuf));
                approachDist = 100.0f;
            } else {
                store(targetPos,
                      load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(targetWorkObj->posPtr.addr))));
                // Compute velocity magnitude from work+0x30
                vec4f vf7 = load(velSource);
                vf7 = vmul(vf7, vf7);
                vec4f acc = vmulabc_x(VF00, vf7);
                acc = vmaddabc_y(acc, VF00, vf7);
                vf7 = vmaddbc_z(acc, VF00, vf7);
                vsqrt(vf7.w);
                approachDist = vf7.w;
            }

            vec4f vf5 = load(targetPos);
            vec4f vf6 = load(curPos);
            vec4f delta = vsub(vf5, vf6);
            uint8_t deltaBuf[16];
            store(deltaBuf, delta);

            // 0x4016c364/368 `lui v1,%hi` + `lw v0,%lo(v1)` then 0x4016c36c `lwc1 f0,4(v0)`:
            // TWO loads, so the import's value is a POINTER.
            float scaledDist =
                approachDist * ::kernel::ps2mem::ps2ptr<::gamecore::ScrParam>(
                                   ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrParam_maxSpeed")))
                                   ->value;

            float timeStep = gcGlobal()->gameDelta;

            // Approach smoothing
            if (scaledDist <= f22_accum || approachDist <= f24_half) {
                f22_accum += f27_negThree * timeStep;
                if (f22_accum < f23_zero)
                    f22_accum = 0.0f;
            } else {
                f22_accum += timeStep * f26_three;
            }

            vec4f vf11 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(lwsData->quatPtr.addr)));
            vec4f vf12 = vaddbc_w(VF00, VF00);
            // 4016c3c0/c4/c8  4a2e/2f/30 033d  vmr32.w vf14/vf15/vf16,vf0 -- lane .w ONLY,
            //   = vf0.x = 0.  .xyz are rewritten below before any read.
            vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};
            vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};
            vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};

            vec4f acc = vopmula(vf11, vf12);
            // 4016c3d0 4bc002e9  vmadd.xyz vf11,vf0,vf0 -- vf11.xyz = ACC.xyz + 0*0, and
            //   vf11.w is NOT written, so it still carries the quaternion's w, which
            //   4016c3e0/e4 broadcast.
            vf11 = {acc.x, acc.y, acc.z, vf11.w};
            vec4f vf10 = {acc.x + vf11.x * vf12.x, acc.y + vf11.y * vf12.y, acc.z + vf11.z * vf12.z, 0.0f};
            vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
            acc = vopmula(vf11, vf10);
            vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
            vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};
            acc = vopmula(vf13, vf12);
            vec4f vf17 = {acc.x + vf13.x * vf12.x, acc.y + vf13.y * vf12.y, acc.z + vf13.z * vf12.z, 0.0f};
            acc = vopmula(vf15, vf12);
            vf15 = {acc.x, acc.y, acc.z, vf15.w};
            vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

            // 4016c3fc-4016c414: the seven dest-masked vmove instructions.  The first had
            // destination and source both spelled vf14_f, so vf17's value never entered the
            // chain and two of the three matrix rows came out of the wrong register.
            vf17 = vmove_yz(vf17, vf14);
            vf14 = vmove_y(vf14, vf16);
            vf16 = vmove_y(vf16, vf15);
            vf15 = vmove_y(vf15, vf17);
            vf14 = vmove_z(vf14, vf15);
            vf15 = vmove_z(vf15, vf16);
            vf16 = vmove_z(vf16, vf17);

            // 4016c418/1c/20  sqc2 vf14/vf15/vf16,0/16/32(v1)
            store(matStorage + 0x00, vf14);
            store(matStorage + 0x10, vf15);
            store(matStorage + 0x20, vf16);

            // Row 3 (translation): position with w=1 from VF00
            vec4f vf4 = load(curPos);
            vf4 = vmove_w(vf4, VF00);
            store(matStorage + 0x30, vf4);

            float decayScale = f22_accum * gcGlobal()->gameDelta;
            uint8_t globalVel[16];
            store(globalVel, load(::ZUnitVector));
            vec4f vf5_vel = load(globalVel);
            vec4f vf6_s = qmtc2(decayScale);
            vf5_vel = vmulbc_x(vf5_vel, vf6_s);
            uint8_t scaledVel[16];
            store(scaledVel, vf5_vel);
            *(reinterpret_cast<float*>(scaledVel) + 3) = 0.0f;

            // Transform scaled velocity through matrix
            vec4f vf8 = load(scaledVel);
            vec4f mr0 = load(matStorage + 0x00);
            vec4f mr1 = load(matStorage + 0x10);
            vec4f mr2 = load(matStorage + 0x20);
            vec4f mr3 = load(matStorage + 0x30);

            acc = vmulabc_x(mr0, vf8);
            acc = vmaddabc_y(acc, mr1, vf8);
            acc = vmaddabc_z(acc, mr2, vf8);
            vec4f vf10_t = vmaddbc_w(acc, mr3, vf8);

            // New position = old + transformed velocity
            vec4f vf7_new = vadd(vf10_t, vf6);
            store(curPos, vf7_new);

            // --- Inverse matrix of current orientation ---
            uint8_t invMat[64];
            ::iosInverseMatrix(invMat, matStorage);

            // Transform delta into local space
            vec4f vf8_d = load(deltaBuf);
            mr0 = load(invMat + 0x00);
            mr1 = load(invMat + 0x10);
            mr2 = load(invMat + 0x20);
            mr3 = load(invMat + 0x30);

            acc = vmulabc_x(mr0, vf8_d);
            acc = vmaddabc_y(acc, mr1, vf8_d);
            acc = vmaddabc_z(acc, mr2, vf8_d);
            vec4f localDelta = vmaddbc_w(acc, mr3, vf8_d);
            uint8_t localDeltaBuf[16];
            store(localDeltaBuf, localDelta);

            // --- Compute rotation to face target ---
            // 0x4016c4d4/d8 `lui v1,%hi` + `lw v0,%lo(v1)`, then 0x4016c4e8 `lwc1 f20,4(v0)`
            // in the delay slot of the SCRGetXZAngle call -- so both loads precede it.
            float rotateAngleMax =
                ::kernel::ps2mem::ps2ptr<::gamecore::ScrParam>(
                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrParam_rotateAngleMax")))
                    ->value;  // f20
            float xzAngle = SCRGetXZAngle(localDeltaBuf);
            float angleScaled = xzAngle * f25_180 / 3.1415925f;
            float deltaRate = rotateAngleMax * gcGlobal()->gameDelta;  // f3

            float rotAngle;
            if (angleScaled < f23_zero) {
                float negAng = -angleScaled;
                if (negAng <= deltaRate) {
                    rotAngle = angleScaled * gcGlobal()->gameDelta;
                } else {
                    // 4016c548/550 re-read +0x180 and re-form f20*f0 rather than reusing f3.
                    float step = rotateAngleMax * gcGlobal()->gameDelta;
                    rotAngle = (angleScaled < f23_zero) ? -step : step;
                }
            } else {
                if (deltaRate < angleScaled) {
                    float step = rotateAngleMax * gcGlobal()->gameDelta;
                    rotAngle = (angleScaled < f23_zero) ? -step : step;
                } else {
                    rotAngle = angleScaled * gcGlobal()->gameDelta;
                }
            }

            // Convert to fixed-point angle and create rotation quaternion
            int16_t angleInt =
                static_cast<int16_t>((static_cast<int32_t>(rotAngle * 32768.0f / f25_180) * -0x10000) >> 16);
            uint8_t rotQuat[16];
            // 0x4016c570 R_MIPS_LO16 sym_idx=1375 name='YUnitVector'; the operand's 0x33060 is
            // the DATA import's +0x10-stale address, which reads as ZUnitVector by number.
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(rotQuat), angleInt,
                                                                 ::YUnitVector);

            vec4f vf11_q = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(lwsData->quatPtr.addr)));
            vec4f vf12_r = load(rotQuat);

            vec4f vf13_d = vmul(vf11_q, vf12_r);
            vf13_d.x = vaddbc_y(vf13_d, vf13_d).x;  // 4016c5b8 vaddbc.x.y
            vf13_d.x = vaddbc_z(vf13_d, vf13_d).x;  // 4016c5bc vaddbc.x.z
            vf13_d.w = vsubbc_x(vf13_d, vf13_d).w;  // 4016c5c0 vsubbc.w.x
            vec4f vf14_w = vmulbc_w(vf12_r, vf11_q);
            vec4f vf15_w = vmulbc_w(vf11_q, vf12_r);
            acc = vopmula(vf12_r, vf11_q);
            vec4f vf16_cr = vopmsub(acc, vf11_q, vf12_r);

            vf13_d.x = vf14_w.x + vf15_w.x;
            vf13_d.y = vf14_w.y + vf15_w.y;
            vf13_d.z = vf14_w.z + vf15_w.z;
            vf13_d.x += vf16_cr.x;
            vf13_d.y += vf16_cr.y;
            vf13_d.z += vf16_cr.z;
            store(curQuat, vf13_d);
        }

        float pulseTerm = iosGetSinf(gcGlobal()->gameTime * 8.0f) * 0.25f * f22_accum;
        float scaleW;
        if (pulseTerm < f23_zero) {
            scaleW = f24_half - (iosGetSinf(gcGlobal()->gameTime * 8.0f) * 0.25f * f22_accum);
        } else {
            scaleW = (iosGetSinf(gcGlobal()->gameTime * 8.0f) * 0.25f * f22_accum) + f24_half;
        }
        reinterpret_cast<float*>(curPos)[1] = scaleW;

        SCRSetLWSGeometry(lws, 0, reinterpret_cast<uint64_t*>(curPos), reinterpret_cast<uint64_t*>(curQuat));
        scrRunM(1);
    } while (true);
}
}  // namespace gamecore
