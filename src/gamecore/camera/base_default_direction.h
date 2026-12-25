#pragma once
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2ptr

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "cameraman_struct.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "camera_control_block_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// Unknown GAMECORE functions

// Resolved from initNicoEntity placeholder (reloc vaddr 0x401b9558, 0x401b9650):
extern void* getCameraObjById(int32_t actionId, ::gamecore::CameraControlBlock* data);  // 0x401b9e48
// Resolved from initNicoEntity placeholder (reloc vaddr 0x401b95e8, 0x401b960c):
extern uint64_t getCameraFocusNodePosByType(void* outPos, uint32_t typeCode, const uint32_t* refAddr,
                                            ::gamecore::CameraControlBlock* cameraWork);  // 0x401b9900

extern "C" {
int32_t get_base_default_direction(void* outDir, int32_t*, int32_t*, int32_t, void*, int32_t, int32_t, void* data);
}

namespace manager {

int32_t GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);

void GAMEUTIL_get_local_directionX(float* outDir, int32_t obj);
void GAMEUTIL_get_local_directionY(float* outDir, int32_t obj);

void GAMEUTIL_get_local_quaternion(float* outQuat, int32_t obj);

int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out, const float* dir);

float GAMEUTIL_get_yaw_by_direction(const float* dir);

void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* outDir, float yaw, float pitch);

int32_t GetSkeletonFocusNode(uint32_t* refAddr);

void GetCharacterClassControlFrontDirection(float* outDir, const ::manager::CharacterClass* cc);
}  // namespace manager

namespace gamecore {

void nico_playerSightOnDirection(void* outDir, void* obj);
}

// Exact port of get_base_default_direction (RETAIL GAMECORE 0x401D6FA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9498 -- retail record (+0x8C..+0xA4) and control-block offsets; pitch constants one ulp up
// UPGRADED: mods -- get_base_default_direction is hookable
inline int32_t get_base_default_direction(void* outDir, int32_t* a1, int32_t* a2, int32_t unreadA3,
                                          void* controlBlockRaw, int32_t unreadA5, int32_t unreadA6, void* data) {
    AOM_MOD_HOOK(get_base_default_direction, outDir, a1, a2, unreadA3, controlBlockRaw, unreadA5, unreadA6, data);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockRaw);
    using namespace vu0;

    ::gamecore::CameraControlBlock* ctrlBlock = controlBlock;  // arg5 from stack
    const ::gamecore::SCameraModeCommonParam* const commonParam =
        static_cast<const ::gamecore::SCameraModeCommonParam*>(data);
    int32_t nodeRef2 = commonParam->baseDirectionNodeRef2;
    int32_t dirKind = commonParam->baseDirectionKind;  // mode
    int32_t baseDirObj = commonParam->baseDirectionObj;
    int32_t obj2 = commonParam->baseDirectionObj2;
    int32_t nodeRef = commonParam->baseDirectionNodeRef;
    bool found = false;

    float* outF = reinterpret_cast<float*>(outDir);

    if (a1 != 0) {
        *reinterpret_cast<int32_t*>(a1) = 0;
    }
    if (a2 != 0) {
        *reinterpret_cast<int32_t*>(a2) = 0;
    }

    // --- Mode 1: invert vector at s0+0x20 --- (0x401B9500)
    if (dirKind == ::gamecore::kCameraBaseDirPlaceStatus) {
        int32_t callRet =
            ::get_place_status_camera_place_status(reinterpret_cast<const int32_t*>(&ctrlBlock->placeStatus));
        uint8_t* s0_ptr = ctrlBlock->colPlaneInfo;
        if ((callRet ^ 2) == 0) {  // if callRet == 2
            s0_ptr = reinterpret_cast<uint8_t*>(
                &ctrlBlock->placeStatus.colPlaneInfoFilter150);  // movz: conditionally use alternate pointer
        }
        if (reinterpret_cast<const ::gamecore::ColPlaneInfoFilter*>(s0_ptr)->exist == 0) {
            return 0;
        }
        vec4f vf5 = load(s0_ptr + 32);
        vec4f vf6 = qmtc2(-1.0f);
        vf5 = vmulbc_x(vf5, vf6);
        store(outF, vf5);
        outF[3] = 0.0f;
        return 1;
    }

    // --- Mode 2: axis-angle to quaternion --- (0x401B9550)
    if (dirKind == ::gamecore::kCameraBaseDirFocusNode) {
        int32_t call1 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(getCameraObjById(baseDirObj, ctrlBlock)));
        // GAMEUTIL_get_node_quaternion_posi_by_id_extend (MANAGER 0x40204448):
        // GetSkeletonFocusNode's own canonical ABI takes the ADDRESS of the packed node ref,
        // not the value -- s3 already holds that address (loaded from data+0xA4).
        int32_t a3_val =
            ::manager::GetSkeletonFocusNode(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(nodeRef)));
        uint8_t sp_buf[32];
        int32_t result = ::manager::GAMEUTIL_get_node_quaternion_posi_by_id_extend(
            reinterpret_cast<float*>(sp_buf), reinterpret_cast<float*>(sp_buf + 16), a3_val, call1, 1, 1);
        if (result != 1)
            return 0;

        vec4f vf4 = load(sp_buf);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6_rot = vmr32(vf4);
        vec4f vf7 = vmul(vf6_rot, vf4);
        vf6_rot = vmr32(vf6_rot);
        vec4f vf8 = vmul(vf6_rot, vf4);

        vec4f q;
        q.x = vf8.x - vf8.y;   // c*a - d*b
        q.y = vf7.y + vf7.w;   // c*b + a*d
        q.z = -vf5.x - vf5.y;  // -a² - b²
        q.w = 0.0f;
        q.x *= 2.0f;
        q.y *= 2.0f;
        q.z *= 2.0f;
        q.z += 1.0f;

        store(outF, q);
        return 1;
    }

    // --- Mode 3: vector difference --- (0x401B95D8)
    if (dirKind == ::gamecore::kCameraBaseDirNodeToNode) {
        uint8_t sp_buf[16];
        uint64_t gotPos = getCameraFocusNodePosByType(
            sp_buf, baseDirObj, ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(nodeRef)),
            ctrlBlock);
        if (gotPos != 1)
            return 0;

        uint8_t s0_buf[16];
        uint64_t v0_2 = getCameraFocusNodePosByType(
            s0_buf, obj2, ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(nodeRef2)), ctrlBlock);
        if (v0_2 != 1)
            return 0;

        vec4f vf5 = load(s0_buf);
        vec4f vf6 = load(sp_buf);
        vec4f diff = vsub(vf5, vf6);
        diff.w = vf5.w;  // 401b9628 vsub.xyz
        store(outF, diff);

        int32_t normOk = ::manager::GAMEUTIL_check_and_get_normalize_vector(outF, nullptr, outF);
        return (normOk == 1) ? 1 : 0;
    }

    // --- Mode 0 and modes 4-8: jump table dispatch --- (0x401B9650)
    {
        // a0 still holds record+0x90, not the mode.
        void* a1_ptr = getCameraObjById(baseDirObj, ctrlBlock);
        if (a1_ptr == nullptr)
            return 0;
        if (dirKind >= 9)
            return 0;  // break instruction in original — unreachable

        // 401b9668 `addiu s7,zero,1` runs in the delay slot of the `sltiu v0,s0,9` guard, so
        // every case starts with s7 = 1.
        found = true;

        // The table at 0x40233670 is indexed by the mode itself: entries 1-3 are the `break`.
        switch (dirKind) {
        case ::gamecore::kCameraBaseDirCharaFront: {  // 0x401B9688
            // a1_ptr is a raw PS2 pointer VALUE truncated to int32_t for GetCharacterClass's
            // canonical (int32_t)->int32_t ABI (manager/game_util family convention).
            ::manager::CharacterClass* obj = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(a1_ptr));
            if (obj == 0) {
                found = false;
                break;
            }
            // GetCharacterClassControlFrontDirection returns void (0x401b96a0 discards v0
            // and returns s7 unchanged=1, per the shared dispatch prefix) -- the previous
            // port captured a nonexistent return value into s7.
            ::manager::GetCharacterClassControlFrontDirection(outF, obj);
            break;
        }
        // 0x401B96B0 -- reloc-verified name is GAMEUTIL_get_local_directionX, not
        // "addMemoryDebugCallback" (an invented name with no callee here). a1=obj
        // is the same a1_ptr carried over from the shared dispatch prefix; the
        // call's return value is discarded (0x401b96b8, same pattern as case 4).
        case ::gamecore::kCameraBaseDirLocalX:
            ::manager::GAMEUTIL_get_local_directionX(outF, static_cast<int32_t>(reinterpret_cast<intptr_t>(a1_ptr)));
            break;
        case ::gamecore::kCameraBaseDirLocalY:  // 0x401B96C0 -- return value discarded (0x401b96c8), same pattern.
            ::manager::GAMEUTIL_get_local_directionY(outF, static_cast<int32_t>(reinterpret_cast<intptr_t>(a1_ptr)));
            break;
        case ::gamecore::kCameraBaseDirLocalZ:  // 0x401B96D0 -- return value discarded (0x401b96d8), same pattern.
            ::manager::GAMEUTIL_get_local_directionZ(
                reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(outF)),
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a1_ptr))));
            break;
        // 0x401B96E0 -- a1=a1_ptr (unchanged since the shared dispatch prefix,
        // matching nico_playerSightOnDirection's canonical (void*,void*) ABI).
        // Return value discarded (0x401b96e8), same pattern.
        case ::gamecore::kCameraBaseDirPlayerSight:
            ::gamecore::nico_playerSightOnDirection(outDir, a1_ptr);
            break;
        case ::gamecore::kCameraBaseDirLocalQuatMix: {  // 0x401B96F0 — VU0-heavy quaternion + trig path
            uint8_t sp_buf[16];
            // a1=obj is a1_ptr carried over from the shared dispatch prefix.
            ::manager::GAMEUTIL_get_local_quaternion(
                reinterpret_cast<float*>(sp_buf),
                static_cast<int32_t>(reinterpret_cast<intptr_t>(a1_ptr)));  // get base vector → sp+0

            // First quaternion from sp+0 (vf4) → s1_buf (0x401B96FC)
            // VU0: vaddbc.z.y+vsubbc.z.w+vsubbc.y.x+vsubbc.y.z+vaddbc.x.z+*2+vaddbc.y.w
            uint8_t s1_buf[16];
            {
                vec4f vf4 = load(sp_buf);
                vec4f vf5 = vmul(vf4, vf4);     // {a²,b²,c²,d²}
                vec4f vf6_r1 = vmr32(vf4);      // {b,c,d,a}
                vec4f vf7 = vmul(vf6_r1, vf4);  // {b*a,c*b,d*c,a*d}
                vec4f q1;
                q1.x = vf7.x + vf7.z;   // b*a + d*c
                q1.y = -vf5.x - vf5.z;  // 401b9714/18 vsubbc.y.x, vsubbc.y.z: -a² - c²
                q1.z = vf7.y - vf7.w;   // c*b - a*d
                q1.w = 0.0f;
                q1.x *= 2.0f;
                q1.y *= 2.0f;
                q1.z *= 2.0f;
                q1.y += 1.0f;
                store(s1_buf, q1);
            }
            ::kernel::iosGetInverseVectorXYZ(reinterpret_cast<float*>(s1_buf),
                                             reinterpret_cast<const float*>(s1_buf));  // normalize quat

            // Second quaternion from sp+0 → s3_buf (0x401B9744)
            // VU0: same as Mode 2 (vsubbc.z.x+vsubbc.z.y+vaddbc.y.w+vsubbc.x.y+*2+vaddbc.z.w)
            uint8_t s3_buf[16];
            {
                vec4f vf4 = load(sp_buf);
                vec4f vf5 = vmul(vf4, vf4);       // {a²,b²,c²,d²}
                vec4f vf6_r2 = vmr32(vf4);        // {b,c,d,a}
                vec4f vf7_2 = vmul(vf6_r2, vf4);  // {b*a,c*b,d*c,a*d}
                vf6_r2 = vmr32(vf6_r2);           // {c,d,a,b}
                vec4f vf8 = vmul(vf6_r2, vf4);    // {c*a,d*b,a*c,b*d}
                vec4f q2;
                q2.x = vf8.x - vf8.y;      // c*a - d*b
                q2.y = vf7_2.y + vf7_2.w;  // c*b + a*d
                q2.z = -vf5.x - vf5.y;     // -a² - b²
                q2.w = 0.0f;
                q2.x *= 2.0f;
                q2.y *= 2.0f;
                q2.z *= 2.0f;
                q2.z += 1.0f;
                store(s3_buf, q2);
            }

            float yaw, pitch;
            ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, reinterpret_cast<const float*>(s1_buf));

            // 401b9794..a0: |pitch| only in f12; sp+84 keeps the signed pitch, reloaded at 401b97d0/401b9868.
            const float absPitch = (pitch < 0.0f) ? -pitch : pitch;
            const float ratio = ::manager::GAMEUTIL_get_dist_ratio(  // 401b97bc
                absPitch,
                0x1.becde4p-1f,   // 0x3F5F66F2
                0x1.657184p+0f);  // 0x3FB2B8C2

            if (0.0f < ratio) {
                const float invRatio = static_cast<float>(  // 401b97f4 dptofp
                    1.0 - static_cast<double>(ratio));      // 401b97d4 fptodp / 401b97e8 dpsub
                                                            // (a0 = 0xffc0 dsll32 14 = 1.0)

                // Scale s1_buf by (1 - ratio) → s0_buf2   (401b97fc..401b9810)
                uint8_t s0_buf2[16];
                {
                    vec4f vf5 = load(s1_buf);
                    vec4f vf6 = qmtc2(invRatio);
                    vf5 = vmulbc_x(vf5, vf6);
                    store(s0_buf2, vf5);
                }

                // Scale s3_buf by ratio → v0_buf          (401b9814..401b9828)
                uint8_t v0_buf[16];
                {
                    vec4f vf5 = load(s3_buf);
                    vec4f vf6 = qmtc2(ratio);
                    vf5 = vmulbc_x(vf5, vf6);
                    store(v0_buf, vf5);
                }

                // Combine: s0_buf2 + v0_buf → s0_buf2     (401b982c..401b9838)
                {
                    vec4f vf5 = load(s0_buf2);
                    vec4f vf6 = load(v0_buf);
                    vf5 = vadd_xyz(vf5, vf6);
                    store(s0_buf2, vf5);
                }

                // 401b983c/40/44: a0 = a2 = s0_buf2, a1 = 0.  The jal's delay slot
                // (401b984c `swc1 f21,52(sp)`) zeroes s0_buf2+4 BEFORE the call -- the old
                // port passed a throwaway `zeroF` local as a2 and never wrote that word.
                *reinterpret_cast<float*>(s0_buf2 + 4) = 0.0f;
                int32_t normOk = ::manager::GAMEUTIL_check_and_get_normalize_vector(
                    reinterpret_cast<float*>(s0_buf2), nullptr, reinterpret_cast<const float*>(s0_buf2));
                if (normOk == 1) {  // 401b9854 bnel v0,v1 (LIKELY)
                    // 401b985c/64: the result is the new yaw, stored back to sp+80.
                    yaw = ::manager::GAMEUTIL_get_yaw_by_direction(reinterpret_cast<const float*>(s0_buf2));
                } else {
                    found = false;  // 401b9858, the taken delay slot
                }
            }

            // 401b986c..401b98a8 -- ONLY pitch is clamped, to +-0x3FBDE44E; yaw is not touched.
            if (0x1.7bc89cp+0f < pitch)
                pitch = 0x1.7bc89cp+0f;  // 401b9878 c.olt.s f0,f13
            if (pitch < -0x1.7bc89cp+0f)
                pitch = -0x1.7bc89cp+0f;  // 401b9898 c.olt.s f13,f0

            // 401b98b0: a0 = s2 = outDir, f12 = yaw (sp+80), f13 = pitch (sp+84).  The old
            // port passed the two angles first AND cast them to int32_t.
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(outF), yaw, pitch);
            break;
        }
        default:
            // break instruction in original — unreachable
            return 0;
        }
    }

    return found;
}

namespace gamecore {
extern int DldSysUndefSymbol;
}

// Exact port of get_best_mode_manager (RETAIL GAMECORE 0x401EF198)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D11E8 -- retail record offsets; degrees scaled by 0x3C8EFA35 instead of pi/180 divides
// UPGRADED: mods -- get_best_mode_manager is hookable
inline int32_t get_best_mode_manager(int32_t modeCondParam, int32_t paramManager, int32_t cameraWork) {
    AOM_MOD_HOOK(get_best_mode_manager, modeCondParam, paramManager, cameraWork);
    ::gamecore::CameraControlBlock* const cameraWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(cameraWork));
    using namespace vu0;

    int32_t candidates[2];
    int32_t candCount = 0;
    int32_t validCount = 0;
    int32_t bestId = 0;
    bool bothValid = false;

    // Populate candidates from modeCondParam+0x3c (up to 2).  modeCondParam is a PS2 address that can be 0
    // (cameraModeConditionMatcher's SCameraModeConditionParam_INSURANCE import unresolved): a page-0 read.
    int32_t* candidateCursor = candidates;
    for (int32_t i = 0; i < 2; i++) {
        const uint32_t refCell = static_cast<uint32_t>(modeCondParam + 0x3c + i * 4);
        uint32_t val = *::kernel::ps2mem::ps2ptr<uint32_t>(refCell);
        uint32_t tag = val & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t ptr;
        if (tag == 0) {
            ptr = 0;
        } else {
            ptr = *::kernel::ps2mem::ps2ptr<int32_t>(refCell - tag);
        }
        // Reject a candidate that IS the DldSysUndefSymbol sentinel.
        if (ptr != 0 && ptr == ::gamecore::DldSysUndefSymbol) {
            ptr = 0;
        }
        if (ptr != 0) {
            ptr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(ptr))->dataAdrs +
                ((val >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(ptr))
                        ->type->recordSize);
        }
        *candidateCursor++ = ptr;
        if (ptr != 0)
            validCount++;
    }

    bothValid = (validCount >= 2);

    if (bothValid) {
        // Load target direction from cameraWork+0xc0
        vec4f targetDir = load(cameraWorkObj->camData[1].direction);
        int32_t ownerId =
            ::kernel::ps2mem::ps2ptr<::gamecore::GameCameraParamManager>(static_cast<std::uint32_t>(paramManager))
                ->curParam.baseModeManager;
        float bestDot = -2.0f;

        for (int32_t i = 0; i < 2; i++) {
            int32_t candId = candidates[i];
            float curDot = bestDot;
            int32_t curBest = bestId;

            if (candId != 0) {
                const uint32_t field14 = ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeManagerParam>(
                                             static_cast<std::uint32_t>(candId))
                                             ->recordRefs[1];
                uint32_t val2 = *::kernel::ps2mem::ps2ptr<uint32_t>(field14);
                uint32_t tag2 = val2 & ::kernel::ps2mem::kBackRefOffsetMask;
                int32_t ptr2;
                if (tag2 == 0) {
                    ptr2 = 0;
                } else {
                    ptr2 = *::kernel::ps2mem::ps2ptr<int32_t>(field14 - tag2);
                }
                if (ptr2 == 0 || ptr2 == ::gamecore::DldSysUndefSymbol) {
                    ptr2 = 0;
                } else {
                    ptr2 = static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(ptr2))
                            ->dataAdrs +
                        ((val2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(ptr2))
                                ->type->recordSize);
                }

                if (candId == ownerId)
                    return candId;

                uint8_t dirBuf[16];
                int32_t result = get_base_default_direction(
                    dirBuf, 0, 0, 0, reinterpret_cast<void*>(static_cast<intptr_t>(cameraWork)), 0, 0,
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ptr2)));

                if (bestId == 0)
                    bestId = candId;

                if (result == 1) {
                    // yaw/pitch are float: GAMEUTIL_get_yaw_pitch_by_direction's canonical ABI
                    // is float*,float*,const float* (see the declaration block above) -- the
                    // previous int32_t typing didn't match that shape.
                    float yaw, pitch;
                    result = ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch,
                                                                            reinterpret_cast<const float*>(dirBuf));
                    if (result == 1) {
                        uint8_t buf80[8];
                        const ::gamecore::SCameraModeCommonParam* const ptr2Param =
                            ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeCommonParam>(
                                static_cast<uint32_t>(ptr2));
                        if (ptr2Param->baseDirectionYawOnly == 1) {
                            pitch = 0;
                        }
                        yaw = ::manager::GAMEUTIL_increase_yaw(yaw, ptr2Param->yawOffset * 0.017453292f, nullptr);
                        pitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(
                            pitch, ptr2Param->pitchOffset * 0.017453292f, ptr2Param->targetPitchMaxUp * 0.017453292f,
                            ptr2Param->targetPitchMaxDown * 0.017453292f, nullptr, 0);
                        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(dirBuf), yaw,
                                                                       pitch);

                        // VU0: dot3 between computed direction and target
                        vec4f dirVec = load(dirBuf);
                        float dot = dot3(dirVec, targetDir);

                        if (dot > bestDot) {
                            curDot = dot;
                            curBest = candId;
                        } else {
                            curBest = bestId;
                        }
                    }
                }
            }
            bestDot = curDot;
            bestId = curBest;
        }
    } else {
        // Only one valid: select the non-zero one
        for (int32_t i = 0; i < 2; i++) {
            if (candidates[i] != 0) {
                bestId = candidates[i];
                break;
            }
        }
    }

    return bestId;
}
