#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "user_path_work_struct.h"
#include "coop_path_backend.h"

// Unknown GAMECORE functions in 0x401daxxx range

namespace kernel {
struct Mat4;
inline void iosUnitMatrix(Mat4& mat);
inline void StabilizeToYRotQuaternion(float* quat);
inline float iosGetATan2fExact(float y, float x);
}

// Exact port of getPathDataAddr (RETAIL GAMECORE 0x401FA050)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DAF80 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getPathDataAddr is hookable
inline int* getPathDataAddr(int pathWorkAddr, int areaType) {
    AOM_MOD_HOOK(getPathDataAddr, pathWorkAddr, areaType);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    ::gamecore::PathInfo* const base = &::gamecore::coopPathTableOf(pathWork)[pathWork->areaIdx];
    int count = base->entryCount;
    if (count < 1) {
        return nullptr;
    }
    ::gamecore::PathAreaInfo* entry = base->rec00;
    ::gamecore::PathDataHead* recPtr = entry->pathData.get();
    for (int i = 0; i < count; i++) {
        if (recPtr->areaType == areaType) {
            return reinterpret_cast<int*>(entry);
        }
        ++entry;
        if (i + 1 >= count) {
            break;  // bnel NOT taken -> its `lw a0,0(a2)` delay slot is NULLIFIED
        }
        recPtr = entry->pathData.get();
    }
    return nullptr;
}

// Exact port of chkAttainExecLayout (RETAIL GAMECORE 0x401F9BF0)
// UPGRADED: mods -- chkAttainExecLayout is hookable
inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource) {
    AOM_MOD_HOOK(chkAttainExecLayout, dataStruct, targetPoint, layout, quatSource);
    return ::chkAttainExecOffsetData(0.0f,                                            // f12 = tolerance
                                     dataStruct,                                      // a0
                                     targetPoint,                                     // a1
                                     layout,                                          // a2
                                     reinterpret_cast<const uint8_t*>(::ZeroVector),  // a3 = offsetData
                                     quatSource                                       // t0 (from old a3)
    );
}

// Exact port of chkAttainExecOffsetRadius (PREVIEW GAMECORE 0x401DA9A8)
// UPGRADED: mods -- chkAttainExecOffsetRadius is hookable
inline int32_t chkAttainExecOffsetRadius(float tolerance, const uint8_t* dataStruct, const uint8_t* targetPoint,
                                         const ::manager::CharacterClass* charObj,
                                         const ::manager::CharacterClass* quatSource) {
    AOM_MOD_HOOK(chkAttainExecOffsetRadius, tolerance, dataStruct, targetPoint, charObj, quatSource);
    return ::chkAttainExecOffsetData(tolerance,                                       // f12 (unchanged)
                                     dataStruct,                                      // a0
                                     targetPoint,                                     // a1
                                     &charObj->layout,                                // a2
                                     reinterpret_cast<const uint8_t*>(::ZeroVector),  // a3 = offsetData
                                     quatSource                                       // t0 (from old a3)
    );
}

// Exact port of chkAttainExecOffsetPos (PREVIEW GAMECORE 0x401DA9C8)
// UPGRADED: mods -- chkAttainExecOffsetPos is hookable
inline int32_t chkAttainExecOffsetPos(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                      const ::manager::CharacterClass* charObj, const uint8_t* offsetData,
                                      const ::manager::CharacterClass* quatSource) {
    AOM_MOD_HOOK(chkAttainExecOffsetPos, dataStruct, targetPoint, charObj, offsetData, quatSource);
    return ::chkAttainExecOffsetData(0.0f,              // f12 = tolerance
                                     dataStruct,        // a0
                                     targetPoint,       // a1
                                     &charObj->layout,  // a2
                                     offsetData,        // a3 (unchanged)
                                     quatSource         // t0 (unchanged)
    );
}

// Exact port of chkAttainExecColumn (RETAIL GAMECORE 0x401F9C50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA9E0 -- user path work and character class offsets
// UPGRADED: mods -- chkAttainExecColumn is hookable
inline int32_t chkAttainExecColumn(int32_t pathWorkAddr, float* passagePoint, int32_t layoutClassAddr,
                                   int32_t charaClassAddr) {
    AOM_MOD_HOOK(chkAttainExecColumn, pathWorkAddr, passagePoint, layoutClassAddr, charaClassAddr);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    ::manager::CharacterClass* const charaClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charaClassAddr));
    using namespace vu0;

    alignas(16) float stackVec[4];
    alignas(16) float mat[16];

    memcpy(stackVec, charaClass->rootQuaternion, 16);
    if (pathWork->stabilizeY != 0) {
        ::kernel::StabilizeToYRotQuaternion(stackVec);
    }

    vec4f vf11 = load(stackVec);
    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = vmadd(ACC, vf11, vf12);
    vec4f vf13 = vmul(vf11, vf10);
    ACC = vopmula(vf11, vf10);
    vec4f vf15 = vmaddbc_w(ACC, vf10, vf11);
    vec4f vf16 = vmsubbc_w(ACC, vf10, vf11);
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = vmadd(ACC, vf13, vf12);
    ACC = vopmula(vf15, vf12);
    vf15 = vmadd(ACC, VF00, VF00);
    vec4f vf14 = vsub(vf12, vf17);
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    store(&mat[0], vf14);
    store(&mat[4], vf15);
    store(&mat[8], vf16);

    float* quatPtr = ::kernel::ps2mem::ps2ptr<float>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutClassAddr))->posPtr.addr);
    vec4f vf4 = load(quatPtr);
    vf4 = vmove_w(vf4, VF00);
    store(&mat[12], vf4);

    float c0x = mat[0], c0y = mat[1], c0z = mat[2];
    float c1x = mat[4], c1y = mat[5], c1z = mat[6];
    float c2x = mat[8], c2y = mat[9], c2z = mat[10];

    vec4f row0 = {c0x, c1x, c2x, 0.0f};
    vec4f row1 = {c0y, c1y, c2y, 0.0f};
    vec4f row2 = {c0z, c1z, c2z, 0.0f};

    vec4f vf28 = {-mat[12], -mat[13], -mat[14], 0.0f};

    ACC = vmulabc_x(row0, vf28);
    ACC = vmaddabc_y(ACC, row1, vf28);
    ACC = vmaddabc_z(ACC, row2, vf28);
    vec4f vf29 = vmaddbc_w(ACC, VF00, vf28);
    vf29.w = 1.0f;

    store(&mat[0], row0);
    store(&mat[4], row1);
    store(&mat[8], row2);
    store(&mat[12], vf29);

    float* outQuat = passagePoint;
    outQuat[3] = 1.0f;

    vec4f vf8 = load(outQuat);
    vec4f vf14_n = load(&mat[0]);
    vec4f vf15_n = load(&mat[4]);
    vec4f vf16_n = load(&mat[8]);
    vec4f vf17_n = load(&mat[12]);

    ACC = vmulabc_x(vf14_n, vf8);
    ACC = vmaddabc_y(ACC, vf15_n, vf8);
    ACC = vmaddabc_z(ACC, vf16_n, vf8);
    vec4f resultVf = vmaddbc_w(ACC, vf17_n, vf8);

    // 0x401F9DC0: y is cleared before the dot, so the radius test is in XZ.
    const float ry = resultVf.y;
    resultVf.y = 0.0f;
    const float dotResult = dot3(resultVf, resultVf);

    float threshold1 = pathWork->passageRange;
    float threshold1Sq = threshold1 * threshold1;

    if (threshold1Sq < dotResult) {
        return 0;
    }

    float threshold2 = pathWork->passageRangeMax;
    float negRy = (ry < 0.0f) ? -ry : ry;
    if (threshold2 < negRy) {
        return 0;
    }

    return 1;
}

// Exact port of chkAttainExecOffsetData (RETAIL GAMECORE 0x401F43C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D62E0 -- user path work and character class offsets
// UPGRADED: mods -- chkAttainExecOffsetData is hookable
inline int32_t chkAttainExecOffsetData(float tolerance, const uint8_t* dataStruct, const uint8_t* targetPoint,
                                       const ::manager::LayoutClass* layout, const uint8_t* offsetData,
                                       const ::manager::CharacterClass* quatSource) {
    AOM_MOD_HOOK(chkAttainExecOffsetData, tolerance, dataStruct, targetPoint, layout, offsetData, quatSource);
    const ::gamecore::UserPathWork* const dataStructObj = reinterpret_cast<const ::gamecore::UserPathWork*>(dataStruct);
    using namespace vu0;

    const uint8_t* attainRangeRaw = reinterpret_cast<const uint8_t*>(&dataStructObj->attainRange);
    float minDist;
    std::memcpy(&minDist, attainRangeRaw + 0x10, 4);
    float distSpan;
    std::memcpy(&distSpan, attainRangeRaw + 0x14, 4);
    distSpan = distSpan - minDist;
    alignas(16) float unitMat[16];
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(unitMat));
    const float maxDist = minDist + distSpan;  // 401d634c
    // 401d6350..68: sp+112 is the unit matrix's row 3 (it starts at sp+64), so the attain offset
    // +0x3C0 becomes its translation.
    std::memcpy(&unitMat[12], attainRangeRaw, 16);
    unitMat[15] = 1.0f;

    const float* charPos = ::kernel::ps2mem::ps2ptr<const float>(  // 401d6364
        layout->posPtr.addr);
    vec4f localPos = vadd(load(charPos), load(offsetData));
    localPos.w = 1.0f;  // 401d6384

    alignas(16) float quatBuf[4];
    std::memcpy(quatBuf, quatSource->rootQuaternion, 16);
    int32_t stabilize;
    std::memcpy(&stabilize, dataStruct + 0xE8, 4);
    if (stabilize != 0) {
        ::kernel::StabilizeToYRotQuaternion(quatBuf);
    }

    // 0x401d63b4-0x401d6410: the shared quat->matrix block (as chkAttainExecColumn).
    vec4f vf11 = load(quatBuf);
    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = vmadd(ACC, vf11, vf12);
    vec4f vf13 = vmul(vf11, vf10);
    ACC = vopmula(vf11, vf10);
    vec4f vf15 = vmaddbc_w(ACC, vf10, vf11);
    vec4f vf16 = vmsubbc_w(ACC, vf10, vf11);
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = vmadd(ACC, vf13, vf12);
    ACC = vopmula(vf15, vf12);
    vf15 = vmadd(ACC, VF00, VF00);
    vec4f vf14 = vsub(vf12, vf17);
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    vf14.w = 0.0f;  // 401d63bc vmr32.w
    vf15.w = 0.0f;
    vf16.w = 0.0f;
    vf17 = vmove_w(localPos, VF00);  // 401d6424

    // 0x401d644c-0x401d6488: rows = unit * M.
    vec4f m[4];
    for (int i = 0; i < 4; ++i) {
        const vec4f u = load(&unitMat[i * 4]);
        vec4f a = vmulabc_x(vf14, u);
        a = vmaddabc_y(a, vf15, u);
        a = vmaddabc_z(a, vf16, u);
        m[i] = vmaddbc_w(a, vf17, u);
    }

    // 0x401d649c-0x401d64fc: inverse = transposed 3x3, translation -T * R^T, w = 1.
    vec4f vf28 = {-m[3].x, -m[3].y, -m[3].z, 0.0f};
    const vec4f vf24 = {m[0].x, m[1].x, m[2].x, 0.0f};
    const vec4f vf25 = {m[0].y, m[1].y, m[2].y, 0.0f};
    const vec4f vf26 = {m[0].z, m[1].z, m[2].z, 0.0f};
    ACC = vmulabc_x(vf24, vf28);
    ACC = vmaddabc_y(ACC, vf25, vf28);
    ACC = vmaddabc_z(ACC, vf26, vf28);
    vec4f vf29 = vmaddbc_w(ACC, VF00, vf28);
    vf29.w = 1.0f;  // 401d64f8/fc

    float* target = reinterpret_cast<float*>(const_cast<uint8_t*>(targetPoint));
    target[3] = 1.0f;  // 401d651c
    const vec4f vf8 = load(target);
    ACC = vmulabc_x(vf24, vf8);
    ACC = vmaddabc_y(ACC, vf25, vf8);
    ACC = vmaddabc_z(ACC, vf26, vf8);
    vec4f local = vmaddbc_w(ACC, vf29, vf8);

    const float localY = local.y;                    // 401d6548 f21
    local.y = 0.0f;                                  // 401d654c
    const float length = vsqrt(dot3(local, local));  // 401d6564 vsqrt Q,vf7w -> f20
    const float inv = ::vu0::ps2_div(1.0f, length);  // 401d657c div.s
    local = vmulbc_xyz_x(local, qmtc2(inv));
    const float angle = ::kernel::iosGetATan2fExact(local.x, local.z);  // 401d6598

    const float maxWithTol = maxDist + tolerance;
    float maxAbsAngle;
    std::memcpy(&maxAbsAngle, attainRangeRaw + 0x18, 4);
    float maxAbsY;
    std::memcpy(&maxAbsY, attainRangeRaw + 0x1C, 4);
    const float absAngle = std::fabs(angle);
    const float absY = std::fabs(localY);

    if (minDist <= length && length <= maxWithTol && absY <= maxAbsY) {
        return (absAngle <= maxAbsAngle) ? 1 : 5;
    }
    if (!(absAngle <= maxAbsAngle))
        return 0;
    if (length < minDist)
        return 3;
    if (maxWithTol < length)
        return 2;
    if (absY < maxAbsY)
        return 4;
    return 0;
}
