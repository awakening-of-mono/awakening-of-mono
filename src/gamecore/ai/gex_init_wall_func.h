#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {
std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                         std::int32_t (*filterCb)(void*, void*),
                                         std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                         std::int32_t (*sweepCb)(void*, void*, void*),
                                         std::int32_t (*recCb)(void*, void*), void* userArg);
}  // namespace manager

namespace manager {
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
}  // namespace manager

namespace gamecore {

std::uint32_t AI_JudgeColAttrFunc(std::int32_t collResult);

std::int32_t AI_JudgeNotCharaObjFunc(std::uint32_t obj);

inline void AI_GetRandomCircleOfsXZ(float minRadius, float maxRadius, float* out);
inline std::int32_t AI_JudgeNotCharaObjFunc(std::uint32_t obj);
inline std::uint32_t AI_JudgeColAttrFunc(std::int32_t collResult);
// Exact port of GexInitCommonFunc (RETAIL GAMECORE 0x401B0C08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019F1C8 -- small animal type entries 0x30 -> 0x34
// UPGRADED: mods -- GexInitCommonFunc is hookable
inline std::uint8_t* GexInitCommonFunc(std::uint8_t* dbPlaneOut,  // a0 -> s6
                                       std::uint8_t* quat,        // a1 -> s3 (in/out)
                                       std::uint8_t* wallOut,     // a2 -> s1/s2 (in/out, ret)
                                       std::uint8_t* obj,         // a3 -> s0
                                       std::int32_t flagT0,       // t0
                                       std::uint8_t* dirVec) {    // t1 -> s2 (initially)
    AOM_MOD_HOOK(GexInitCommonFunc, dbPlaneOut, quat, wallOut, obj, flagT0, dirVec);
    using namespace ::vu0;

    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;

    if (obj == nullptr)
        return nullptr;
    if (tableBase == 0u)
        return nullptr;

    // ---- 0x401B0C68..0x401B0CC4: the clamped falloff radius f22 ---------------------------
    const std::uint32_t flagBit = static_cast<std::uint32_t>(reinterpret_cast<const LayoutPoint*>(obj)->flags) & 1u;
    const std::int32_t typeIdx = reinterpret_cast<const LayoutPoint*>(obj)->animalType;

    float scatterRadius;
    if (flagBit != 0u && flagT0 == 0) {
        scatterRadius = 0.0f;
    } else {
        const float layoutRadius = reinterpret_cast<const LayoutPoint*>(obj)->radius;
        const std::uint32_t entry = tableBase + static_cast<std::uint32_t>(typeIdx) * sizeof(SmallAnimalType);
        const float typeScatterRadius = ::kernel::ps2mem::ps2ptr<const SmallAnimalType>(entry)->scatterRadius;
        scatterRadius = (typeScatterRadius < layoutRadius) ? typeScatterRadius : layoutRadius;
    }

    // ---- 0x401B0CC4..0x401B0CF4: always-computed extras -----------------------------------
    const float halfHeight = reinterpret_cast<const LayoutPoint*>(obj)->halfHeight;
    const std::uint32_t entry2 = tableBase + static_cast<std::uint32_t>(typeIdx) * sizeof(SmallAnimalType);
    const float innerScale = ::kernel::ps2mem::ps2ptr<const SmallAnimalType>(entry2)->scatterInnerScale;
    (void)::kernel::isysGetThisSubThread();  // 0x401B0CF0, unused v0

    // ---- 0x401B0CF8..0x401B0D18: a swing quaternion + a random offset on the XZ circle ----
    float swingQuat[4];  // sp+160
    ::kernel::GetDifferencialQuaternionWithNoRegularize(swingQuat, reinterpret_cast<const float*>(dirVec),
                                                        ::YUnitVector, ::XUnitVector);

    float circleOfs[4];                                                                      // sp+176
    AI_GetRandomCircleOfsXZ(ps2_fmul(scatterRadius, innerScale), scatterRadius, circleOfs);  // f12,f13,a0 @0x401B0D18

    {
        vec4f vf8 = load(circleOfs);  // 401b0d28
        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(swingQuat), vf14, vf15, vf16);  // 401b0d2c..401b0d88
        vec4f acc = vmulabc_x(vf14, vf8);                     // 401b0d8c
        acc = vmaddabc_y(acc, vf15, vf8);                     // 401b0d90
        acc = vmaddabc_z(acc, vf16, vf8);                     // 401b0d94
        const vec4f vf10 = vmaddbc_w(acc, VF00, vf8);         // 401b0d98
        store(circleOfs, vf10);                               // 401b0d9c
    }

    // ---- 0x401B0DA0..0x401B0E14: position + rotated offset, then the two ray endpoints ----
    float posPlusOfs[4];  // sp+16
    {
        vec4f pos = load(obj);                  // 401b0da8 lqc2 vf5,0(s0)
        vec4f ofs = load(circleOfs);            // 401b0dac lqc2 vf6,0(v0)
        store(posPlusOfs, vadd_xyz(pos, ofs));  // 401b0db0/401b0db4 vadd.xyz
    }
    float rayB[4];                      // sp+32
    std::memcpy(rayB, posPlusOfs, 16);  // 401b0db8/401b0dc0 lq/sq

    float posDir[4];  // sp+64: dirVec * f21
    {
        vec4f dv = load(dirVec);                                         // 401b0dc8
        vec4f bcast = {halfHeight, halfHeight, halfHeight, halfHeight};  // 401b0dc4 mfc1/qmtc2
        store(posDir, vmulbc_x(dv, bcast));                              // 401b0dd0/401b0dd4
    }
    float negDir[4];  // sp+48: dirVec * (-f21)
    {
        const float negHalfHeight = -halfHeight;                                     // 401b0dd8 neg.s
        vec4f dv = load(dirVec);                                                     // 401b0de4
        vec4f bcast = {negHalfHeight, negHalfHeight, negHalfHeight, negHalfHeight};  // 401b0de0/401b0de8
        store(negDir, vmulbc_x(dv, bcast));                                          // 401b0dec/401b0df0
    }
    {
        vec4f a = load(posPlusOfs);         // 401b0df4
        vec4f b = load(negDir);             // 401b0df8
        store(posPlusOfs, vadd_xyz(a, b));  // 401b0dfc/401b0e00: pos - dir*f21
    }
    {
        vec4f a = load(rayB);         // 401b0e08
        vec4f b = load(posDir);       // 401b0e0c
        store(rayB, vadd_xyz(a, b));  // 401b0e10/401b0e14: pos + dir*f21
    }

    // ---- 0x401B0E18..0x401B0E40: the nine-argument clip call -------------------------------

    std::uint8_t collBuf[0x50];  // sp+80
    const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<std::int32_t*>(collBuf),                                                  // a0 out
        posPlusOfs,                                                                                // a1 pos (sp+16)
        rayB,                                                                                      // a2 ray (sp+32)
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),  // a3 params
        reinterpret_cast<std::int32_t (*)(void*, void*)>(&AI_JudgeNotCharaObjFunc),                // t0
        nullptr,                                                                                   // t1 preCb
        nullptr,                                                                                   // t2 sweepCb
        reinterpret_cast<std::int32_t (*)(void*, void*)>(&AI_JudgeColAttrFunc),                    // t3
        nullptr);                                                                                  // sp+0 userArg

    if (hit == 0)
        return nullptr;
    std::memcpy(wallOut, collBuf, 0x40);  // 401b0e6c..401b0e8c

    // ---- 0x401B0E9C..0x401B0EB4: seed dbPlaneOut with ZeroPoint, fetch the DB plane -------
    std::memcpy(dbPlaneOut, ::ZeroPoint, 16);  // v1=ZeroPoint; sq v0,0(s6)

    std::uint8_t* const plane = ::manager::GetCollisionDBPlane(wallOut);  // 401b0eb0, a0=wallOut

    // 0x401B0EC0..0x401B0ED4: plane quad copied out, w forced to 1.0.
    float planeQuad[4];
    std::memcpy(planeQuad, plane, 16);
    planeQuad[3] = 1.0f;

    // 0x401B0ED0 GetGeometryPointerQuaternion(out=sp+32, geo=wallOut's PS2 address).
    float gpQuat[4];  // sp+32
    ::manager::GetGeometryPointerQuaternion(gpQuat, reinterpret_cast<::manager::GeometryPointer*>(wallOut));

    // 0x401B0EE4 GetDifferencialQuaternionWithNoRegularize(out=quat, a=planeQuad, b=YUnit,
    // fallbackAxis=XUnit).
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(quat), planeQuad, ::YUnitVector,
                                                        ::XUnitVector);

    // ---- 0x401B0EEC..0x401B0F40: a random yaw, in PS2 16-bit angle units ------------------
    const std::int16_t angle16 = static_cast<std::int16_t>(
        ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fmul(::kernel::iosGetRandom(), 0x1.921fb4p+2f), 0x1p+15f), 0x1.921fb4p+1f)));

    float twistQuat[4];                                                                       // sp+48
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(twistQuat, angle16, ::YUnitVector);  // 401b0f3c

    // ---- 0x401B0F44..0x401B0F74: quaternion product, quat = twistQuat (x) quat ------------
    // (byte-identical to GetInitWallFunc's tail quat-multiply block below)
    store(quat, quat_mul(load(twistQuat), load(quat)));  // 401b0f44..401b0f74

    // ---- 0x401B0F78..0x401B0F88: quat = quat / gpQuat, return wallOut ---------------------
    ::kernel::DivQuaternion(reinterpret_cast<float*>(quat), reinterpret_cast<float*>(quat),
                            gpQuat);  // 401b0f80
    return wallOut;                   // 401b0f88
}

inline void AI_GetRandomRectOfsXY(float innerW, float outerW, float innerH, float outerH, float* out);
inline std::int32_t AI_JudgeNotCharaObjFunc(std::uint32_t obj);
inline std::uint32_t AI_JudgeColAttrFunc(std::int32_t collResult);
// Exact port of GetInitWallFunc (RETAIL GAMECORE 0x401B0FC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019F578 -- small animal type entries 0x30 -> 0x34
// UPGRADED: mods -- GetInitWallFunc is hookable
// UNRECOVERABLE: the float parameter's POSITION in the C prototype.  PS2 EABI draws GPR and FP
// argument registers from INDEPENDENT pools, so f(float, ptr...) and f(ptr..., float) compile to
// byte-identical PS2 code and no disassembly can decide between them.  CHOICE MADE (and it is a
// choice): the float stays FIRST, the tree's AI_GetRandomRectOfsXY convention.  Every call site
// (damage_checks.h) must agree with this order, because the pools are NOT independent on x64.
inline std::uint8_t* GetInitWallFunc(float scale,               // f12
                                     std::uint8_t* dbPlaneOut,  // a0 -> s6
                                     std::uint8_t* quat,        // a1 -> s4
                                     std::uint8_t* wallOut,     // a2 -> s2
                                     std::uint8_t* obj,         // a3 -> s1
                                     std::int32_t flagT0,       // t0
                                     std::uint8_t* dirVec) {    // t1 -> s3
    AOM_MOD_HOOK(GetInitWallFunc, scale, dbPlaneOut, quat, wallOut, obj, flagT0, dirVec);
    using namespace ::vu0;

    // 0x401B0FC8..0x401B1008: 272-byte frame.  Modelled as one array because sp+0x70 is written
    // by ClipCollisionDirectCallBack as a 64-byte block and then RE-USED as a single quad at
    // 0x401B1278 once that block has been copied out.
    alignas(16) float rectOffset[4];
    alignas(16) float rayFrom[4];
    alignas(16) float rayTo[4];
    alignas(16) float fwdStep[4];
    alignas(16) float backStep[4];
    alignas(16) float diffQuat[4];
    alignas(16) uint8_t clipRecord[0x50];
    alignas(16) float wallNormal[4];
    alignas(16) float geoQuat[4];
    alignas(16) float axisRotQuat[4];

    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;

    if (obj == nullptr)
        return nullptr;
    if (tableBase == 0u)
        return nullptr;

    // ---- 0x401B101C..0x401B1090: the clamped wall half-extent -------------------------------
    const std::uint32_t flagBit = static_cast<std::uint32_t>(reinterpret_cast<const LayoutPoint*>(obj)->flags) & 1u;
    // The loads of obj+0x14 on the lookup path are SIGNED (`lh`); the others are zero-extended and
    // then sign-extended by the 0x401B1084/0x401B108C sll/sra pair, so one signed read covers all.
    const std::int32_t index = reinterpret_cast<const LayoutPoint*>(obj)->animalType;

    // f20 is obj+0x10 on BOTH paths (0x401B1048 is the bypass branch's delay slot); the ray below
    // uses it unclamped, where preview used the clamped extent.
    float stepLen = reinterpret_cast<const LayoutPoint*>(obj)->radius;
    float rectHalfWidth;   // the first AI_GetRandomRectOfsXY float pair
    float rectHalfHeight;  // the second
    if (flagBit != 0u && flagT0 == 0) {
        rectHalfHeight = 0.0f;  // 401b1038 mtc1 zero,f1
        rectHalfWidth = 0.0f;   // 401b1040 mov.s f0,f1
    } else {
        rectHalfHeight = reinterpret_cast<const LayoutPoint*>(obj)->halfHeight;  // 401b1058
        const std::uint32_t entry = tableBase + static_cast<std::uint32_t>(index) * sizeof(SmallAnimalType);
        rectHalfWidth = ::kernel::ps2mem::ps2ptr<const SmallAnimalType>(entry)->scatterRadius;  // 401b1070
        if (!(rectHalfWidth < stepLen))
            rectHalfWidth = stepLen;  // 401b1080
    }

    const std::uint32_t entry2 = tableBase + static_cast<std::uint32_t>(index) * sizeof(SmallAnimalType);
    const float innerScale = ::kernel::ps2mem::ps2ptr<const SmallAnimalType>(entry2)->scatterInnerScale;  // 401b10b4

    AI_GetRandomRectOfsXY(ps2_fmul(scale, innerScale), rectHalfWidth, ps2_fmul(rectHalfHeight, innerScale),
                          rectHalfHeight,
                          rectOffset);  // 401b10bc, a0 = sp+0x10

    // 0x401B10D0..0x401B10DC: out = sp+0x60, a1 = dirVec, a2 = ZUnitVectorInv, a3 = YUnitVector.
    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, reinterpret_cast<const float*>(dirVec),
                                                        ::ZUnitVectorInv, ::YUnitVector);

    vec4f vf8 = load(rectOffset);  // 401b10e4
    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(diffQuat), vf14, vf15, vf16);  // 401b10e8..401b1144
    vec4f acc = vmulabc_x(vf14, vf8);                    // 401b1148
    acc = vmaddabc_y(acc, vf15, vf8);                    // 401b114c
    acc = vmaddabc_z(acc, vf16, vf8);                    // 401b1150
    const vec4f vf10 = vmaddbc_w(acc, VF00, vf8);        // 401b1154
    store(rectOffset, vf10);                             // 401b1158

    // ---- 0x401B1164..0x401B11D0: build the two ray endpoints -------------------------------
    vec4f vf5 = load(obj);            // 401b1164 lqc2 vf5,0(s1)
    vec4f vf6 = load(rectOffset);     // 401b1168
    vec4f vf7 = vadd(vf5, vf6);       // 401b116c vadd.xyzw
    store(rayFrom, vf7);              // 401b1170
    std::memcpy(rayTo, rayFrom, 16);  // 401b1174 lq / 401b1180 sq

    vec4f bcast = {stepLen, stepLen, stepLen, stepLen};
    vf5 = load(dirVec);          // 401b1184 lqc2 vf5,0(s3)
    vf5 = vmulbc_x(vf5, bcast);  // 401b118c vmulbc.xyzw.x
    store(fwdStep, vf5);         // 401b1190

    stepLen = -stepLen;                            // 401b1194 neg.s
    bcast = {stepLen, stepLen, stepLen, stepLen};  // 401b119c/401b11a4
    vf5 = load(dirVec);                            // 401b11a0
    vf5 = vmulbc_x(vf5, bcast);                    // 401b11a8
    store(backStep, vf5);                          // 401b11ac

    vf5 = load(rayFrom);       // 401b11b0
    vf6 = load(backStep);      // 401b11b4
    vf5 = vadd_xyz(vf5, vf6);  // 401b11b8 vadd.xyz
    store(rayFrom, vf5);       // 401b11bc

    vf5 = load(rayTo);         // 401b11c4
    vf6 = load(fwdStep);       // 401b11c8
    vf5 = vadd_xyz(vf5, vf6);  // 401b11cc vadd.xyz
    store(rayTo, vf5);         // 401b11d0

    // ---- 0x401B11D4..0x401B1200: the nine-argument clip call --------------------------------
    const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<std::int32_t*>(clipRecord),  // 401b11d4/401b11f0 a0
        rayFrom,                                      // 401b115c      a1
        rayTo,                                        // 401b11c0      a2
        static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),          // 401b11d8/401b11e4  a3
        reinterpret_cast<std::int32_t (*)(void*, void*)>(&AI_JudgeNotCharaObjFunc),  // 401b11dc/401b11e8 t0
        nullptr,                                                                     // 401b11f4      t1
        nullptr,                                                                     // 401b11f8      t2
        reinterpret_cast<std::int32_t (*)(void*, void*)>(&AI_JudgeColAttrFunc),      // 401b11e0/401b11ec t3
        nullptr);                                                                    // 401b1200      sp+0
    // `lw v0,404(sp)` -> 0 miss / 1 hit; the old `void*` result compared against nullptr.
    if (hit == 0)
        return nullptr;  // 401b1204, v0 still 0

    std::memcpy(wallOut, clipRecord, 0x40);
    std::memcpy(dbPlaneOut, ::ZeroPoint, 16);  // 401b1258 lq / 401b1260 sq

    std::uint8_t* const plane = ::manager::GetCollisionDBPlane(wallOut);

    std::memcpy(wallNormal, plane, 16);
    wallNormal[3] = 1.0f;  // 401b1264/401b1268/401b1280

    ::manager::GetGeometryPointerQuaternion(  // 401b127c, a0/a1
        geoQuat, reinterpret_cast<::manager::GeometryPointer*>(wallOut));

    // 401b1290..401b1298: out = quat (s4), a1 = sp+0x70, a2 = YUnitVector, a3 = XUnitVector.
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(quat), wallNormal, ::YUnitVector,
                                                        ::XUnitVector);

    // ---- 0x401B129C..0x401B12F0: a random yaw, in PS2 16-bit angle units --------------------
    // rnd * 2*pi * 32768 / pi, truncated to int (the EE FPU always rounds toward zero) and then
    // narrowed to 16 bits by the sll/sra pair at 0x401B12E8/0x401B12F0.
    const std::int16_t angle16 = static_cast<std::int16_t>(
        ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fmul(::kernel::iosGetRandom(), 0x1.921fb4p+2f), 0x1p+15f), 0x1.921fb4p+1f)));

    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(axisRotQuat, angle16,
                                                         ::YUnitVector);  // 401b12ec, a0/a1/a2

    // ---- 0x401B12F8..0x401B1328: quaternion product, quat = quat * sp+0x90 ------------------
    store(quat, quat_mul(load(axisRotQuat), load(quat)));  // 401b12f8..401b1328

    ::kernel::DivQuaternion(reinterpret_cast<float*>(quat), reinterpret_cast<const float*>(quat),
                            geoQuat);  // 401b1334, a0/a1/a2
    return wallOut;                    // 401b133c daddu v0,s2
}

}  // namespace gamecore
