#pragma once

#include <cstdint>
#include "../../manager/geometry/layout_class_struct.h"
#include "scr_data_ctrl_work_struct.h"
#include "../path/path_info_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../stage/stage_layout_struct.h"
#include "scr_mode_status_struct.h"

namespace gamecore {

// Exact port of SCRConditionOverAngryValue (RETAIL GAMECORE 0x40213F50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3410 -- script control work offsets
// UPGRADED: mods -- SCRConditionOverAngryValue is hookable
// UNRECOVERABLE: the host parameter ORDER between `threshold` and `scriptObj` is undecidable
// from the disassembly.  PS2 EABI draws GPR (a0 = the object) and FP (f12 = the threshold)
// argument registers from independent pools, so (float, void*) and (void*, float) compile to
// byte-identical PS2 code.  CHOICE: float first, matching the order this body carried before
// the repair and the spelling its sibling now uses; there are no call sites to disagree.
inline bool SCRConditionOverAngryValue(float threshold, void* scriptObj) {
    AOM_MOD_HOOK(SCRConditionOverAngryValue, threshold, scriptObj);
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(scriptObj);
    float value = work->angryValue;
    return threshold <= value;
}

// Exact port of SCRConditionLessAngryValue (RETAIL GAMECORE 0x40213F88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3448 -- script control work offsets
// UPGRADED: mods -- SCRConditionLessAngryValue is hookable
// UNRECOVERABLE: the host parameter ORDER between `threshold` and `scriptObj` is undecidable
// from the disassembly.  PS2 EABI draws GPR (a0 = the object) and FP (f12 = the threshold)
// argument registers from independent pools, so (float, void*) and (void*, float) compile to
// byte-identical PS2 code.  CHOICE: float first, matching the spelling this family already uses
// (SCRFuncSetAngryValue, SCRConditionOverAngryValue) and the parameter order this body carried
// before the repair; there are no call sites to disagree with it.
inline bool SCRConditionLessAngryValue(float threshold, void* scriptObj) {
    AOM_MOD_HOOK(SCRConditionLessAngryValue, threshold, scriptObj);
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(scriptObj);
    float value = work->angryValue;
    return value <= threshold;
}

// Exact port of SCRFuncSetGeoAndSendKey (PREVIEW GAMECORE 0x401F6E78):
// UPGRADED: mods -- SCRFuncSetGeoAndSendKey is hookable
inline void SCRFuncSetGeoAndSendKey(int32_t obj, float posX, float posY, float posZ, float yawDeg, void* ctrlDefRef) {
    AOM_MOD_HOOK(SCRFuncSetGeoAndSendKey, obj, posX, posY, posZ, yawDeg, ctrlDefRef);
    using namespace vu0;

    // 0x401f6e78-0x401f6efc: Convert f15 [0,1] to integer angle
    // f15 = (f15 * 32768.0f) / 180.0f → fixed-point degrees
    float f15_scaled = (yawDeg * 32768.0f) / 180.0f;
    int32_t angle = static_cast<int32_t>(f15_scaled);     // cvt.w.s
    angle = -(angle << 16);                               // neg + shift
    int16_t angle16 = static_cast<int16_t>(angle >> 16);  // sra + low 16 bits

    float quatBuf[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatBuf, angle16, ::YUnitVector);

    vec4f vf11 = load(::IdentityQuaternion);
    vec4f vf12 = load(quatBuf);
    vec4f vf13 = quat_mul(vf12, vf11);  // 401f6f24

    // Store result to sp+16
    // In the low-4GB arena: SetObjectGeo takes it as a 4-byte word.
    static thread_local const std::uintptr_t s_resultQuat = ::kernel::ps2mem::createPartition(16, 0x10);
    float* const resultQuat = reinterpret_cast<float*>(s_resultQuat);
    store(resultQuat, vf13);

    // Save input vector: {f12, f13, f14, 1.0f}
    float inputVec[4] = {posX, posY, posZ, 1.0f};

    ::SetObjectGeo(static_cast<uint64_t>(static_cast<uintptr_t>(static_cast<intptr_t>(obj))),
                   reinterpret_cast<uint64_t>(resultQuat), reinterpret_cast<uint8_t*>(inputVec));

    uint32_t* s2Ptr = reinterpret_cast<uint32_t*>(ctrlDefRef);
    uint32_t tag = *s2Ptr;                                          // 401f6f4c lw a3,0(s2)
    uint32_t backOfs = tag & ::kernel::ps2mem::kBackRefOffsetMask;  // 401f6f50/54/5c
    uint32_t ctrlDef = 0;                                           // 401f6f58 daddu a2,zero,zero
    int32_t record = 0;
    if (backOfs != 0) {  // 401f6f60 beq v0,zero
        // 401f6f64 `subu s2,s2,v0` is that beq's delay slot; 401f6f6c `lw s2,0(s2)`.
        record = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(ctrlDefRef) - backOfs);
    }
    if (record != 0 && record != DldSysUndefSymbol) {  // 401f6f74 / 401f6f80
        uint32_t index = (tag >> ::kernel::ps2mem::kBackRefIndexShift) &
                         ::kernel::ps2mem::kBackRefIndexMask;  // 401f6f84 srl / 401f6f8c andi
        uint8_t* rec = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(record));
        const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(rec);
        int32_t list = static_cast<int32_t>(sheet->type.addr);  // 401f6f88 lw a1,8(s2)
        int32_t base = static_cast<int32_t>(sheet->dataAdrs);   // 401f6f90 lw a2,16(s2)
        int32_t stride = static_cast<int32_t>(                  // 401f6f94 lw v1,12(a1)
            reinterpret_cast<const ::kernel::SheetType*>(static_cast<uintptr_t>(static_cast<uint32_t>(list)))
                ->recordSize);
        ctrlDef = static_cast<uint32_t>(base + static_cast<int32_t>(index) * stride);  // 401f6f98/9c
    }

    if (ctrlDef != 0) {
        uint32_t key = ::kernel::ps2mem::ps2ptr<const ScriptCtrlDef>(ctrlDef)->statusBit;  // 401f6fac lw a1,4(a2)
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(obj)), key);
    }
}

// Exact port of SCRFuncSetAttainPosForEscapeToPlayer (RETAIL GAMECORE 0x40219758)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7AB0 -- script control work offsets; the angle times pi/180 (0x3C8EFA35)
// UPGRADED: mods -- SCRFuncSetAttainPosForEscapeToPlayer is hookable
inline void SCRFuncSetAttainPosForEscapeToPlayer(void* ctx, float angleDeg, float minDist) {
    AOM_MOD_HOOK(SCRFuncSetAttainPosForEscapeToPlayer, ctx, angleDeg, minDist);
    using namespace vu0;

    void* ctrlWork = getSCRDataCtrlWork(ctx);
    ::gamecore::SCRDataCtrlWork* const ctrl = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(
        static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(ctrlWork)));
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(ctrlWork);
    bool bossPresent = false;
    int32_t pathInfo = static_cast<int32_t>(::getPathInfo(ctrlWork));  // 0x401f7b00

    vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(ctrl->playerLayout->quatPtr.addr));

    vec4f vf5 = vmul(vf4, vf4);  // vf5 = (qx², qy², qz², qw²)
    vec4f vf6 = vmr32(vf4);      // vf6 = (qy, qz, qw, qx)
    vec4f vf7 = vmul(vf6, vf4);  // vf7 = (qy*qx, qz*qy, qw*qz, qx*qw)
    vf6 = vmr32(vf6);            // vf6 = (qz, qw, qx, qy)
    vec4f vf8 = vmul(vf6, vf4);  // vf8 = (qz*qx, qw*qy, qx*qz, qy*qw)

    // Every lane of vf6 is rewritten below.
    vec4f view_dir = vf6;
    view_dir.z = vsubbc_x(VF00, vf5).z;       // vsubbc.z.x: 0 - qx²
    view_dir.z = vsubbc_y(view_dir, vf5).z;   // vsubbc.z.y
    view_dir.y = vaddbc_w(vf7, vf7).y;        // vaddbc.y.w: qz*qy + qx*qw
    view_dir.x = vsubbc_y(vf8, vf8).x;        // vsubbc.x.y: qz*qx - qw*qy
    view_dir.w = vsub(VF00, VF00).w;          // vsub.w
    vf5 = vmove_w(vf5, vadd(VF00, VF00));     // vadd.w: 2
    view_dir = vmulbc_xyz_w(view_dir, vf5);   // vmulbc.xyz.w
    view_dir.z = vaddbc_w(view_dir, VF00).z;  // vaddbc.z.w: + 1
    // Result: view_dir = (2*(qz*qx - qw*qy), 2*(qz*qy + qx*qw), 1 - 2*(qx² + qy²), 0)
    // This is the third column of the rotation matrix from quaternion vf4.

    uint8_t bossDir[16];
    int64_t firstBoss = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (firstBoss != 0) {
        bossPresent = true;
        uint64_t bossObj = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
        ::manager::LayoutClass* bossLayout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<intptr_t>(bossObj))));

        // Compute player-to-boss direction
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        vec4f bossPos = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(bossLayout->posPtr.addr)));
        vec4f playerPos =
            load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ctrl->playerLayout->posPtr.addr)));
        vec4f delta = vsub(bossPos, playerPos);

        vec4f normalized = normalize3(delta);  // 0x401f7bb0 vrsqrt + vmulq.xyz
        normalized.w = 1.0f;                   // 0x401f7bc8

        std::memcpy(bossDir, &normalized, 16);
    }

    int32_t areaIndex = 0;
    float cosLimit = ::kernel::iosGetCosf(ps2_fmul(angleDeg, 0x1.1df46ap-6f));  // pi/180, bit pattern 0x3C8EFA35
    int32_t areaCount =
        ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(pathInfo))->entryCount;
    // 0x401F7C08 `lwc1 f21,-1896(v1)` sect 8 -> 0x4020F898 = 0x7FFFFFFF, the R5900 max finite
    // (a host NaN, which no `<` would pass); host max finite.
    const float kBestDistSeed = 3.4028235e38f;
    float bestDist = kBestDistSeed;

    uint8_t bestPos[16];  // Best position found

    if (areaCount > 0) {
        int32_t areaPointsBase = pathInfo + 4;
        int32_t areaOffset = 0;

        do {
            // 402198c0 `lw s1,0(v0)`: a 4-byte word; an 8-byte host pointer read takes the next field
            // as its upper half (the user crash, a non-canonical address).
            uint32_t* areaPoints = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
                *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(areaPointsBase + areaOffset))));
            uint32_t curAreaType = static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<PathDataHead>(static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(
                                                           static_cast<std::uint32_t>(pathInfo + areaOffset))))
                    ->areaType);

            if (areaPoints != nullptr) {
                uint32_t pointIdx = 0;
                uint32_t count = *areaPoints;

                while (pointIdx < count) {
                    uint8_t* pointPos = reinterpret_cast<uint8_t*>(
                        getPointDataByAreaIdx(pathWork, pointIdx, static_cast<int32_t>(curAreaType)));

                    // Compute distance from player position to point
                    vec4f pt = load(pointPos);
                    vec4f playerPosNow = load(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ctrl->playerLayout->posPtr.addr)));
                    vec4f dir_bp = vsub(pt, playerPosNow);                // sp+48
                    const float pointDist = vsqrt(dot3(dir_bp, dir_bp));  // 0x401f7c94 vsqrt Q,vf7w
                    dir_bp.y = 0.0f;                                      // 0x401f7ca4 sw zero,52(sp)
                    dir_bp = normalize3(dir_bp);                          // 0x401f7cbc vrsqrt + vmulq.xyz
                    dir_bp.w = 1.0f;                                      // 0x401f7cd4 (delay slot)

                    // 0x401f7ccc c.olt.s f23,f1: minDist < dist, strictly.
                    if (minDist < pointDist && pointDist < bestDist) {
                        // 0x401f7cec: vaddabc.x.x ACC,vf0,vf6 then vmaddabc by vf7.x = 1 -- the x->y->z dot.
                        float dot_view = dot3(dir_bp, view_dir);

                        if (dot_view < cosLimit) {  // Angle check
                            bool accept = false;

                            if (!bossPresent) {
                                // No boss: accept directly
                                accept = true;
                            } else {
                                // Check angle from the player-to-boss direction
                                vec4f player_dir;
                                std::memcpy(&player_dir, bossDir, 16);

                                // 0x401f7d44 c.olt.s f0,f20 / bc1fl skip: accepted only when dot < cos.
                                accept = dot3(dir_bp, player_dir) < cosLimit;
                            }

                            if (accept) {
                                // Update best position
                                std::memcpy(bestPos, pointPos, 16);
                                bestDist = pointDist;
                            }
                        }
                    }

                    pointIdx++;
                }
            }

            areaIndex++;
            areaOffset += 0x24;
        } while (areaIndex < areaCount);
    }

    // Set attainment position if a valid point was found
    if (bestDist != kBestDistSeed) {  // 0x401F7D88, the same cell re-read
        setAttainmentPos(reinterpret_cast<intptr_t>(ctrlWork), bestPos);
    }
}

// Exact port of SCRConditionCheckAngleToNextPoint (RETAIL GAMECORE 0x4021D6B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FB668 -- the threshold is one multiply by pi/180, not *pi then /180
// UPGRADED: mods -- SCRConditionCheckAngleToNextPoint is hookable
inline int32_t SCRConditionCheckAngleToNextPoint(uint8_t* scrWork, float angleDeg) {
    AOM_MOD_HOOK(SCRConditionCheckAngleToNextPoint, scrWork, angleDeg);
    using namespace vu0;

    // Stack layout (matches original 112-byte frame):
    // sp+0:  4×4 transform matrix (64 bytes)
    // sp+64: result vector (16 bytes, gets normalized, Y zeroed)

    alignas(16) float mat[16];    // sp+0 to sp+63
    alignas(16) float result[4];  // sp+64 to sp+79

    // --- Step 1: Get entity info and object ---
    // 401fb680-401fb6a0
    uint8_t* entityInfo = reinterpret_cast<uint8_t*>(getSCRDataCtrlWork(scrWork));
    ::manager::LayoutClass* obj = ::manager::GetLayoutClass(scrWork);

    void* nextPoint = reinterpret_cast<void*>(getPassageWork(entityInfo, 0));
    if (nextPoint == nullptr) {
        return 0;
    }

    // --- Step 3: Load object position and quaternion ---
    // 401fb6b0-401fb6b4
    float* objPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(obj->posPtr.addr));
    float* objQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(obj->quatPtr.addr));

    // 401fb6b8..72c (sp+0): rows of the quaternion, row 3 = the position with w = 1; 401fb730..7a0
    // inverts it in place -- 3x3 transposed (pextlw/pcpyld, vf0 as the 4th row), translation -row3
    // through it, w forced to 1.
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(objQuat), r0, r1, r2);
        vec4f negT = vmulbc_xyz_x(vmove_w(load(objPos), VF00), vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
        inv3.w = vsub(inv3, inv3).w;
        inv3.w = vadd(inv3, VF00).w;
        store(&mat[0], inv0);
        store(&mat[4], inv1);
        store(&mat[8], inv2);
        store(&mat[12], inv3);
    }

    store(result, mat4_mul_vec4(load(&mat[0]), load(&mat[4]), load(&mat[8]), load(&mat[12]),
                                load(nextPoint)));  // 401fb7a4..cc
    result[1] = 0.0f;                               // 401fb7d0
    {
        vec4f v = load(result);
        store(result, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));  // 401fb7d4..f4
    }

    float angle = ::kernel::iosGetATan2fExact(result[0], result[2]);  // 401fb7f8 f12 = x, 401fb800 f13 = z

    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    float absAngle = std::fabs(angle);
    float threshold = ps2_fmul(angleDeg, kDegToRad);  // 4021d85c

    if (absAngle <= threshold) {
        return 1;  // within threshold
    }
    return 0;  // exceeds threshold
}

// Exact port of SCRFuncVolumeCheckByGameObj (RETAIL GAMECORE 0x4021EFF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FCD58 -- script control work offsets
// UPGRADED: mods -- SCRFuncVolumeCheckByGameObj is hookable
inline uint32_t
SCRFuncVolumeCheckByGameObj(void* ctx,
                            uint32_t* volumeObjRef,  // Script parameter 1 (the object holding the volume)
                            uint32_t* volumeRef      // Script parameter 2 (volume data offset)
) {
    AOM_MOD_HOOK(SCRFuncVolumeCheckByGameObj, ctx, volumeObjRef, volumeRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);

    // Resolve volume geometry pointer from volumeObjRef
    int32_t objSheet;
    if ((*volumeObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(volumeObjRef) -
                                               (*volumeObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int32_t gameObj;
    if (objSheet == 0 || objSheet == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    // Check invisibility cloak
    int64_t cloakOn = equipmentInvisibilityCloak();
    if (cloakOn != 0) {
        return 0;  // Invisible — always outside volume
    }

    // Get boss camera position
    uint64_t* playerPosCell =
        ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(ctrl->playerLayout->posPtr.addr));
    alignas(16) uint32_t playerPos[4];
    std::memcpy(playerPos, playerPosCell, 16);

    // Check if volume geometry valid
    if (gameObj != 0 && ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj != 0) {
        // Resolve volume data offset
        uint32_t volumeRelOffset = *volumeRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t volumeSheet;

        if (volumeRelOffset == 0) {
            volumeSheet = 0;
        } else {
            volumeSheet = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(volumeRef) - volumeRelOffset);
        }

        int32_t volumeRecord;
        if (volumeSheet == 0 || volumeSheet == DldSysUndefSymbol) {
            volumeRecord = 0;
        } else {
            uint32_t index = (*volumeRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            int32_t struct_ptr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(volumeSheet))->type.addr);
            uint32_t stride =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(struct_ptr))->recordSize;
            volumeRecord = static_cast<int32_t>(
                               ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(volumeSheet))
                                   ->dataAdrs) +
                           (index * stride);
        }

        // Perform volume containment test
        if (volumeRecord != 0) {
            uint8_t volumeResult[96];
            int64_t inside = ::manager::CheckPositionInsideOfJudgeVolumeObject(
                reinterpret_cast<int32_t*>(volumeResult),
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj),
                volumeRef,
                reinterpret_cast<const float*>(playerPos));  // a3 = sp+0x60 (401fce60)
            if (inside != 0) {
                return 1;  // Inside volume
            }
        }
    }

    return 0;  // Outside volume
}
}  // namespace gamecore
