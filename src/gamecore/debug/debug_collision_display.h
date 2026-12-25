#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../ios/isys_accessors.h"
#include "../../manager/input/pad_manager_data.h"

#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"        // ps2ptr: a PS2 address held in a variable
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../game_util/look_at_vs_offset_struct.h"

// Unknown GAMECORE functions in 0x40107xxx range

// Exact port of SetObjectGeo (RETAIL GAMECORE 0x40107460)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40106DF8 -- character class offsets
// UPGRADED: mods -- SetObjectGeo is hookable
// Sets object geometry from a source 16-byte quadword.
// If object has a render context, updates it; otherwise sets up basic lighting and fades.
// Tail-calls SetLayoutClassRootQuaternion with object and rootQuat.
inline void SetObjectGeo(uint64_t obj, uint64_t rootQuat, uint8_t* geoSource) {
    AOM_MOD_HOOK(SetObjectGeo, obj, rootQuat, geoSource);
    ::manager::LayoutClass* const objDataObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* objData = reinterpret_cast<uint8_t*>(objDataObj);

    if (objData == 0) {
        return;
    }

    ::manager::LayoutClass* objPtr = objDataObj;

    // Copy 16-byte quadword from geoSource to object's geometry pointer (+0x134)
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* targetGeo = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(objPtr->posPtr.addr));
    uint64_t* srcQW = reinterpret_cast<uint64_t*>(geoSource);
    uint64_t* dstQW = reinterpret_cast<uint64_t*>(targetGeo);
    dstQW[0] = srcQW[0];
    dstQW[1] = srcQW[1];

    // Copy same quadword to object +0x40 (position?)
    uint64_t* posQW = reinterpret_cast<uint64_t*>(&objPtr->rootPos[0]);
    posQW[0] = srcQW[0];
    posQW[1] = srcQW[1];

    const uint64_t* globalQW = reinterpret_cast<const uint64_t*>(::ZeroVector);
    uint64_t* obj30QW = reinterpret_cast<uint64_t*>(&objPtr->velocity[0]);
    obj30QW[0] = globalQW[0];
    obj30QW[1] = globalQW[1];

    uint64_t renderCtx = static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));

    if (renderCtx != 0) {
        uint8_t* ccPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(renderCtx));
        ::manager::CharacterClass* const ccPtrObj = reinterpret_cast<::manager::CharacterClass*>(ccPtr);
        ::manager::UpdateCharacterClassGeometry(ccPtr);

        const float* p3 = reinterpret_cast<const float*>(static_cast<uintptr_t>(objPtr->quatPtr.addr));
        const float* p4 = reinterpret_cast<const float*>(static_cast<uintptr_t>(objPtr->posPtr.addr));
        ::manager::charrootdyn_getRegularColFinderPosition(&ccPtrObj->collisionFinderPos[0], ccPtr, p3, p4);

        ::manager::UpdateCharacterClassPastGeometry(ccPtrObj);
        ::manager::SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(obj), 1);
    } else {
        // 0x40106ea8 a0 = s1 = objData, f12 = 100.0f
        ::manager::UpdateLayoutClassSimpleGeometry(objData, 100.0f);

        // 0x40106ec8 a0 = s2 = obj, f12 = 0.01f (0x3c23d70a), f13 = f20 = 100.0f, a1 = 1, a2 = 0.
        // The previous spelling rotated the first three arguments.
        ::manager::GetClothDynamics(static_cast<int32_t>(obj), 0.01f, 100.0f, 1, 0);

        ::manager::UpdateLayoutClassPastSimpleGeometry(objDataObj);
    }

    ::manager::SetLayoutClassRootQuaternion(
        objData, reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(rootQuat))));
}

// Exact port of SetObjectGeoAndUnparent (RETAIL GAMECORE 0x40107588)
// UPGRADED: mods -- SetObjectGeoAndUnparent is hookable
inline void SetObjectGeoAndUnparent(uint32_t objId, uint32_t rootQuat, uint8_t* geoSource) {
    AOM_MOD_HOOK(SetObjectGeoAndUnparent, objId, rootQuat, geoSource);
    ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(objId));
    ::manager::LayoutClass* const objObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    uint8_t* obj = reinterpret_cast<uint8_t*>(objObj);

    if (obj == 0) {
        return;
    }

    ::manager::LayoutClass* objPtr = objObj;

    // Copy geometry data (16 bytes quadword) from geoSource to object +0x134 target
    uint8_t* targetGeo = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(objPtr->posPtr.addr));
    uint64_t* srcQW = reinterpret_cast<uint64_t*>(geoSource);
    uint64_t* dstQW = reinterpret_cast<uint64_t*>(targetGeo);
    dstQW[0] = srcQW[0];
    dstQW[1] = srcQW[1];

    // Copy to object +0x40 (64)
    uint64_t* dstObj = reinterpret_cast<uint64_t*>(&objPtr->rootPos[0]);
    dstObj[0] = srcQW[0];
    dstObj[1] = srcQW[1];

    const uint64_t* constVec = reinterpret_cast<const uint64_t*>(::ZeroVector);
    uint64_t* dstObj2 = reinterpret_cast<uint64_t*>(&objPtr->velocity[0]);
    dstObj2[0] = constVec[0];
    dstObj2[1] = constVec[1];

    ::manager::CharacterClass* const ccPtrObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    uint8_t* const ccPtr = reinterpret_cast<uint8_t*>(ccPtrObj);

    if (ccPtr != nullptr) {
        ::manager::UpdateCharacterClassGeometry(ccPtr);

        const float* geoPtr = reinterpret_cast<const float*>(static_cast<uintptr_t>(objPtr->quatPtr.addr));
        const float* targetPtr = reinterpret_cast<const float*>(static_cast<uintptr_t>(objPtr->posPtr.addr));
        ::manager::charrootdyn_getRegularColFinderPosition(&ccPtrObj->collisionFinderPos[0], ccPtr, geoPtr, targetPtr);

        ::manager::UpdateCharacterClassPastGeometry(ccPtrObj);
        ::manager::SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(objId), 1);
    } else {
        ::manager::UpdateLayoutClassSimpleGeometry(obj, 100.0f);
        // retail 0x4010765c: a0 = s2 = objId, f12 = 0.01f, f13 = 100.0f, a1 = 1, a2 = 0 --
        // the same five values SetObjectGeo passes at preview 0x40106ec8.
        ::manager::GetClothDynamics(static_cast<int32_t>(objId), 0.01f, 100.0f, 1, 0);
        ::manager::UpdateLayoutClassPastSimpleGeometry(objObj);
    }

    // retail 0x40107688 j SetLayoutClassRootQuaternion, a0 = s1 = obj, a1 = s3 = rootQuat
    ::manager::SetLayoutClassRootQuaternion(obj, reinterpret_cast<const float*>(static_cast<uintptr_t>(rootQuat)));
}

// Exact port of checkStateForActionFlags (RETAIL GAMECORE 0x40107DE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40107500 -- surface classes 0x6C000000 and 0x24000000 are also rejected
// UPGRADED: mods -- checkStateForActionFlags is hookable
inline uint32_t checkStateForActionFlags(int32_t collResult) {
    AOM_MOD_HOOK(checkStateForActionFlags, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));                  // 40107508
    const uint64_t fullFlags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 40107510 ld

    const uint64_t etcField = fullFlags & ::manager::kCollisionAttrEtcMask;        // 40107528  bits 31-35
    const uint64_t actionField = fullFlags & ::manager::kCollisionAttrActionMask;  // 40107530  bits 26-30

    if (etcField == ::manager::kCollisionEtcHorseOnlyStop ||        // 4010752c  0x8000<<18   state 0x4
        etcField == ::manager::kCollisionEtcHorseStopPasThrough ||  // 4010753c  0xb800<<20   state 0x17
        etcField == ::manager::kCollisionEtcHorseAt ||              // 4010754c  0xc000<<18   state 0x6
        etcField == ::manager::kCollisionEtcHorseAt2 ||             // 4010755c  0xa000<<19   state 0xA
        etcField == ::manager::kCollisionEtcArrowThrough ||         // 4010756c  0xe000<<18   state 0x7
        actionField == ::manager::kCollisionActHorseJump ||         // 40107574  lui 0x0400   pattern 0x01
        actionField == ::manager::kCollisionActJumpWall ||          // 4010757c  lui 0x3400   pattern 0x0D
        actionField == ::manager::kCollisionActFallWall ||          // 40107584  lui 0x6400   pattern 0x19
        actionField == ::manager::kCollisionActBirdWall ||          // 40107e74
        actionField == ::manager::kCollisionActThruByRolling) {     // 40107e7c
        return 0;
    }
    return (actionField != ::manager::kCollisionActFlyWall) ? 1u : 0u;  // 4010758c bne
}

namespace gamecore {
extern void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);
}

// Remaining callees of updateVuColiDispWork below, forward-declared for the same reason.
namespace gamecore {
void* get_main_cameraman();
}  // 0x401C5898, camera/cameraman_manager.h:1098
std::int32_t get_cur_camera_target(const char* cameraman);  // 0x401C5390, camera/cameraman_manager.h:1186
void glColor4f(float r, float g, float b, float a);         // MANAGER 0x40212910, manager/render/gl.h:1483
namespace manager {
inline void GetCollisionDB(std::int32_t* finder, std::uint32_t groupHandle, std::uint32_t unusedA2, float radius1,
                           std::uint32_t vec1, std::uint32_t vec2);  // MANAGER 0x4029FC58,
}

namespace gamecore {
// Exact port of updateVuColiDispWork (PREVIEW GAMECORE 0x4010DE70).
// UPGRADED: mods -- updateVuColiDispWork is hookable
inline void updateVuColiDispWork() {
    AOM_MOD_HOOK(updateVuColiDispWork);
    void* const cameraman = get_main_cameraman();  // 4010de7c
    if (vuColiDispEnabled() == 0) {                // 4010de8c / de90
        return;
    }

    // Low-4GB arena: pos goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_pos = ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 16, 0x10);
    std::uint8_t* const pos = reinterpret_cast<std::uint8_t*>(s_pos);
    if (::get_cur_camera_target(static_cast<const char*>(cameraman)) != 0) {  // 4010de98 / dea0
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                    ::get_cur_camera_target(static_cast<const char*>(cameraman)))))));  // 4010dea8 / deb0
        const std::uint32_t src = layout->posPtr.addr;                                  // 4010deb8
        std::memcpy(pos, ::kernel::ps2mem::ps2ptr<std::uint8_t>(src), 16);              // 4010debc lq / dec4 sq
    } else {
        ::vu0::store(pos, ::vu0::VF00);  // 4010dec8 sqc2 vf0
    }

    ::glColor4f(1.0f, 0.0f, 0.0f, 1.0f);                                 // 4010dee4
    ::gamecore::DebugDispRadiusIndicator(pos, 10.0f, 0.0f, 0.0f, 0.0f);  // 4010def4

    const std::uint32_t* const work = ::kernel::ps2mem::ps2ptr<const std::uint32_t>(
        static_cast<std::uint32_t>(cell::gamecore::vuColiDispWork));  // 4010df08
    const std::uint32_t posAddr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pos));
    ::manager::GetCollisionDB(
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::gamecore::vuColiDispCollisionDb)),
        work[0] + (work[1] << 2),      // 4010df20 / df28
        0u, 10.0f, posAddr, posAddr);  // 4010df24
}
}  // namespace gamecore

// Exact port of drawGazeTool (PREVIEW GAMECORE 0x401E9468)
// UPGRADED: mods -- drawGazeTool is hookable
inline void drawGazeTool(float param) {
    AOM_MOD_HOOK(drawGazeTool, param);
    uint32_t* enableFlag = &gazeToolEnabled();
    if (*enableFlag == 0) {
        return;
    }

    // 0x401E947C..90: f12 = 0, f13 = f12, f14 = 1.0, f15 = f14.
    ::glColor4f(0.0f, 0.0f, 1.0f, 1.0f);

    uint32_t* markerData = reinterpret_cast<uint32_t*>(::gazeToolPos());

    ::gamecore::DebugDispRadiusIndicator(markerData, 0.5f, 0.0f, 1.0f, 1.0f);
}

// External declarations for linked list operations
extern "C" {}

namespace manager {
inline uint32_t InitCollisionFinder(uint32_t* finder, uint32_t partition, int32_t capacity);
}

// Exact port of initVuColiDispWork (RETAIL GAMECORE 0x4010E880)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E0F0 -- enable flag after the collision finder +0x18 -> +0x1C
// UPGRADED: mods -- initVuColiDispWork is hookable
// The work block is GAMECORE .bss (sect 11) + 8; the tail `j` is the import InitCollisionFinder.
inline uint32_t initVuColiDispWork(uint32_t mode) {
    AOM_MOD_HOOK(initVuColiDispWork, mode);
    uint32_t* const work = ::kernel::ps2mem::ps2ptr<uint32_t>(cell::gamecore::vuColiDispWork);
    work[0] = mode;  // 4010e104
    work[1] = 2;     // 4010e11c
    work[(8 + sizeof(::manager::CollisionFinder)) / 4] = 0;
    return ::manager::InitCollisionFinder(work + 2, ::kernel::rootPtn, 1024);  // 4010e124 j, a1 = rootPtn
}

// Exact port of debugCollisionDisplayMainLoop (RETAIL GAMECORE 0x40107FC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401076C8 -- the retail gcGlobalVar group cell
// UPGRADED: mods -- debugCollisionDisplayMainLoop is hookable
inline void debugCollisionDisplayMainLoop() {
    AOM_MOD_HOOK(debugCollisionDisplayMainLoop);
    ::initVuColiDispWork(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->charTypeColiGroup0)));

    // Infinite debug display loop (0x401076e8 .. 0x40107728)
    while (true) {
        ::kernel::iosDlPushLayer(0x18);

        ::manager::doit_debug_utility(gcGlobal()->systemDelta);

        ::manager::disp_debug_utility();

        // 0x40107700 / 0x40107708
        ::gamecore::updateVuColiDispWork();
        ::render::dispVuColiDispWork();

        drawGazeTool(gcGlobal()->systemTime);

        ::kernel::iosDlPopLayer();

        ::gamecore::scrRun();
    }
}

// GAMEUTIL_doit_look_at_vs_offset_vec — PREVIEW GAMECORE 0x40107930 (retail 0x40108228).
// UNRECOVERABLE: the C-level ARG ORDER.  PS2 EABI fills GPR and FP argument registers
// from INDEPENDENT pools, so a dead a1 plus a dead f12 is byte-identical to several
// different C prototypes and the disassembly cannot say which one was written.  CHOICE
// (labelled as a choice): the signature below reproduces the REGISTER MAPPING literally,
// carrying the two dead slots as named-but-unread parameters.  Tie-breaker: there are no
// call sites in-tree to keep consistent (`computeSignedAngleValue` is itself an INVENTED name
// for this unnamed function), and on
// the x64 host the pools are NOT independent, so a signature that dropped the dead slots
// would silently shift every later argument.
// ====================================================================================
// RENAMED + REPAIRED 2026-08-17: the DB carries the real symbol for 0x40107930 —
// GAMEUTIL_doit_look_at_vs_offset_vec — and the two LIVE call sites
// (camera/camera_angles_from_offset.h) fixed the UNRECOVERABLE host arg
// order as FLOATS FIRST and consume the f0 FLOAT RETURN (0x40107d30 `mov.s f0,f20`);
// this definition now matches both.  Five defects in the prior body fixed:
//   (1) the vecB normalize-check call (0x401079cc) was MISSING entirely;
//   (2) the acos dot used the PRE-normalize vectors (binary: lqc2 from sp/s2 AFTER
//       both check_and_get_normalize calls) — same for the cross-product operands;
//   (3) the interp gate hardcoded (obj[0x18]==1): the binary's 0x40107b28 bnel
//       compares obj[0x18] against WHATEVER v0 holds — 1 on the normal and fail-2
//       paths, but the raw check RESULT on the fail-1 path (0x401079bc jumps straight
//       to the bnel), so fail-1 with obj[0x18]==0 takes +threshold, not -threshold;
//   (4) the ratio gate `gxv < 0.0f` was INVERTED (0x40107b60 c.olt.s f21(=0),f0:
//       block runs when gxv > 0);
//   (5) void return dropped f0 = f20.
inline float GAMEUTIL_doit_look_at_vs_offset_vec(float unusedF12,     // f12 -- dead on entry (see above)
                                                 float threshold,     // f13 -> f23
                                                 uint8_t* obj,        // a0 -> s1
                                                 uint8_t* unusedA1,   // a1 -- dead on entry (see above)
                                                 uint8_t* vecSrcA,    // a2 -> a1 of the 0x40107988 call
                                                 uint8_t* dataPtr,    // a3 -> s4
                                                 uint8_t* vecSrcB,    // t0 -> s0, a1 of the 0x4010799c call
                                                 uint8_t* axisVec) {  // t1 -> s3
    using namespace vu0;
    ::gamecore::LookAtVsOffset* const work = reinterpret_cast<::gamecore::LookAtVsOffset*>(obj);

    alignas(16) float vecA[4];
    alignas(16) float vecB[4];
    alignas(16) float crossBuf[4];
    alignas(16) float projBuf[4];
    float sp_40 = 0.0f;

    float newAngle = work->angle;
    float lookAngle = 0.0f;
    int32_t gateCmp;  // v0 as it reaches the 0x40107b28 bnel (see defect (3) above)

    ::kernel::iosGetExceptAxisVector(vecA, reinterpret_cast<const float*>(vecSrcA),
                                     reinterpret_cast<const float*>(axisVec));
    ::kernel::iosGetExceptAxisVector(vecB, reinterpret_cast<const float*>(vecSrcB),
                                     reinterpret_cast<const float*>(axisVec));

    const int32_t r1 = ::manager::GAMEUTIL_check_and_get_normalize_vector(vecA, &sp_40, vecA);
    if (r1 != 1) {
        gateCmp = r1;  // 0x401079bc: v0 = r1 at the gate
    } else if (::manager::GAMEUTIL_check_and_get_normalize_vector(vecB, nullptr, vecB) != 1) {
        gateCmp = 1;  // 0x40107b24 addiu v0,zero,1
    } else {
        {
            newAngle = work->angle;
            // 0x401079e0/e4: lqc2 from sp and s2 — the NORMALIZED vectors
            lookAngle = ::kernel::iosGetACosfExact(dot3(load(vecA), load(vecB)));

            float f0_44 = work->angleRange;

            if (lookAngle <= work->nearAngle) {
                newAngle = work->nearValue;
            } else if (f0_44 <= lookAngle) {
                newAngle = work->farValue;
            } else {
                float t = (lookAngle - work->nearAngle) / f0_44;
                newAngle = ::manager::GAMEUTIL_get_interp_value(work->farValue, work->nearValue, t);
            }

            // 0x40107a64 `c.ole.s f22,f0` (f0 = obj[0x50]) + 0x40107a68 BC1T-LIKELY, then on the
            // fall-through 0x40107a74 `c.eq.s f21,f0` (f0 = 0) + 0x40107a78 plain BC1F.  f21 is
            // obj[0] as captured at 0x401079dc, i.e. the value f20 was seeded from.
            const float prevAngle = work->angle;
            if (lookAngle <= work->enableSideChangeAngle || prevAngle == 0.0f) {
                // 0x40107a90 vopmula.xyz + 0x40107a94 vopmsub.xyz: the pair computes the cross
                // product once; 0x40107a98 `vsub.w` clears .w.  Operands are lqc2 from sp/s2 —
                // the NORMALIZED vectors (defect (2) fix).
                vec4f nA = load(vecA);
                vec4f nB = load(vecB);
                vec4f acc = vopmula(nA, nB);
                vec4f cross_v = vopmsub(acc, nB, nA);
                cross_v.w = 0.0f;
                store(crossBuf, cross_v);

                // 0x40107aa0 `lqc2 vf5,0(v1)` (the cross) and 0x40107aa4 `lqc2 vf6,0(s3)` -- the
                // second operand is t1, NOT t0.
                vec4f cv = load(crossBuf);
                vec4f av = load(axisVec);
                // 0x40107ac8 `c.olt.s f0,f1` (f1 = 0) + 0x40107acc BC1T-LIKELY, whose delay slot
                // 0x40107ad0 `neg.s f20,f20` therefore runs only when the dot is negative.
                if (dot3(cv, av) < 0.0f)
                    newAngle = -newAngle;

                if (prevAngle * newAngle < 0.0f) {
                    // 0x40107ae4 `c.olt.s f22,f2` with f2 = obj[0x3c] (loaded at 0x40107a6c or
                    // 0x40107a80).  Only the NOT-taken side of the likely branch reaches the
                    // reload below.
                    if (lookAngle < work->sideChangeKeepAngle) {
                        // 0x40107af4 is a PLAIN bc1f, so its delay slot 0x40107af8
                        // `lwc1 f20,72(s1)` ALWAYS runs: f20 comes from obj[0x48] on both sides
                        // and is negated (0x40107afc) only when f21 < 0.
                        newAngle = work->nearValue;
                        if (prevAngle < 0.0f)
                            newAngle = -newAngle;
                    }
                }
                work->sideChangeOn = 1;
            } else {
                // Small block 0x40107b10-0x40107b1c.  0x40107b14 is BC1T-LIKELY, so its delay slot
                // 0x40107b18 `neg.s f20,f20` runs only when f21 < 0.  This is the ONLY site that
                // stores 0 into obj[0x14] (0x40107b1c `sw zero,20(s1)`).
                if (prevAngle < 0.0f)
                    newAngle = -newAngle;
                work->sideChangeOn = 0;
            }
            gateCmp = 1;  // 0x40107b24 (normal path)
        }
    }
    ::manager::GAMEUTIL_doit_interp_ratio_cntrl((work->needDirRatioFlag != gateCmp) ? -threshold : threshold,
                                                reinterpret_cast<int32_t*>(&work->ratioCntrl));

    float gxv = ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&work->ratioCntrl));

    if (gxv > 0.0f && dataPtr != nullptr) {
        ::manager::GAMEUTIL_get_local_directionZ(
            reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(crossBuf)),
            static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(dataPtr))));

        // 0x40107b80 `lqc2 vf5,0(s0)` and 0x40107b84 `lqc2 vf6,0(s3)`; the scale operand at
        // 0x40107bac is `lqc2 vf5,0(s3)` too.  s3 is t1 (axisVec), NOT t0.
        vec4f s0_v = load(crossBuf);
        vec4f s3_v = load(axisVec);
        float dot0 = dot3(s0_v, s3_v);

        vec4f scaled = vmulbc_x(s3_v, qmtc2(dot0));
        store(projBuf, scaled);
        vec4f proj_v = vmove_xyz(s0_v, vsub(s0_v, scaled));
        store(crossBuf, proj_v);

        if (::manager::GAMEUTIL_check_and_get_normalize_vector(crossBuf, nullptr, crossBuf) == 1) {
            float dot1 = dot3(load(crossBuf), load(vecA));
            float f12 = (dot1 < 0.0f) ? -dot1 : dot1;
            f12 = ::kernel::iosGetACosfExact(f12);

            float result = (1.5707964f - f12) / 1.5707964f;
            work->dirRatio = result;

            result = ::manager::GAMEUTIL_get_dist_ratio(result, 0.1f, 0.8f);
            work->dirRatio = result;

            float gxv2 =
                ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&work->ratioCntrl));
            float finalVal = ::manager::GAMEUTIL_get_interp_value(work->dirRatio, 1.0f, gxv2);
            work->dirRatio = finalVal;
        }
    } else {
        work->dirRatio = 1.0f;
    }

    float f1_f = work->angle;
    work->signChanged = (f1_f != newAngle && f1_f * newAngle <= 0.0f) ? 1 : 0;

    work->lookAngle = lookAngle;
    work->angle = newAngle;
    work->aimLength = sp_40;
    return newAngle;  // 0x40107d30 mov.s f0,f20 — the FP return value
}

// Exact port of DebugDispTargetStatusForce (PREVIEW GAMECORE 0x40106C08).
// UPGRADED: mods -- DebugDispTargetStatusForce is hookable
// UNRECOVERABLE: the RETURN TYPE.  `jal` leaves GetCharacterClass's result in v0 and nothing
// after it writes v0, so `int32_t f(...) { return GetCharacterClass(b); }` and
// `void f(...) { GetCharacterClass(b); }` compile to these exact seven instructions.  Nothing
// disambiguates them here because the symbol has ZERO call sites in either module.
// CHOICE: return the value, because that preserves the
// observable v0 at `jr ra`; a void return would silently discard state the binary leaves live.
// UNRECOVERABLE: the TYPE OF THE UNUSED FIRST PARAMETER.  It is never touched, so only its GPR
// slot is known.  CHOICE: int32_t, matching the second parameter.
inline std::int32_t DebugDispTargetStatusForce(std::int32_t unread /* unused: a0 is overwritten */, std::int32_t obj) {
    AOM_MOD_HOOK(DebugDispTargetStatusForce, unread, obj);
    return static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
}

namespace manager {
inline void SetCameraResetSw(int value);
}
namespace gamecore {
inline void getStageAreaName(char* outName, float* pos);
}

// UNRECOVERABLE (both functions below): what username, getDemoCutName, SnapShotDebug, SnapShotHigh and
// getDebugCameraBlurSw return. No module exports them, so the loader binds each to the
// DldSysUndefSymbol trap, which is unported rule 4(b). CHOICE: the import resolver's null route,
// v0 = 0, as demoUpdateFrame does for checkUser. Tie-breaker: one convention for every
// unexported debug import.

// Exact port of buildSnapShotName (RETAIL GAMECORE 0x40104828)
// Name invented: not in the binary
// UPGRADED: mods -- buildSnapShotName is hookable
// out = "user_time_area_suffix" with the camera position, look-at and player position.
inline std::int32_t buildSnapShotName(char* out, const char* suffix) {
    AOM_MOD_HOOK(buildSnapShotName, out, suffix);
    using ::kernel::ps2mem::ps2ptr;
    void* const cameraman = ::gamecore::get_main_cameraman();
    if (cameraman == nullptr)
        return 0;
    alignas(16) float camPos[4];  // sp+96
    alignas(16) float lookAt[4];  // sp+112
    alignas(16) float up[8];      // sp+128
    alignas(16) float angle[4];   // sp+160
    ::get_camera_parameter_cameraman(camPos, lookAt, up, angle, cameraman);
    std::int32_t object = 0;  // s1
    std::int32_t player = 0;  // s2
    for (std::int32_t n = ::kernel::isysGroupForFirst(::get_camera_target_group(static_cast<const char*>(cameraman)));
         n != 0; n = ::kernel::isysGroupForNext(n)) {
        object = n;
        if (GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(object)) == 1) {
            player = object;
            break;
        }
    }
    if (object != 0)
        ::kernel::isysGroupForExit(object);
    if (player == 0)
        return 0;

    char* const timeText = ps2ptr<char>(cell::gamecore::gamecoreBssBase);  // GAMECORE .bss + 0
    alignas(16) float playerPos[4];                                        // sp+144
    std::memcpy(playerPos,
                ps2ptr<std::uint8_t>(
                    ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player)))->posPtr.addr),
                16);
    char area[16];  // sp+80
    area[0] = 0;
    ::gamecore::getStageAreaName(area, camPos);
    out[0] = 0;
    ::kernel::xff_import::resolveImport("username");
    const std::uint32_t user = 0;  // v0 of the null route
    std::int64_t clockWord = 0;    // sp+168
    ::kernel::iosGetClock(&clockWord);
    const std::uint8_t* const clockBytes = reinterpret_cast<const std::uint8_t*>(&clockWord);
    ::kernel::iosSPrintf(timeText, ps2ptr<const char>(cell::gamecore::strSnapShotTimeFmt), clockBytes[6],
                         clockBytes[5]);  // "%02x%02x"
    ::kernel::iosSPrintf(out, ps2ptr<const char>(cell::gamecore::strSnapShotNameFmt), ps2ptr<const char>(user),
                         timeText, area, suffix, static_cast<double>(camPos[0]), static_cast<double>(camPos[1]),
                         static_cast<double>(camPos[2]), static_cast<double>(lookAt[0]), static_cast<double>(lookAt[1]),
                         static_cast<double>(lookAt[2]), static_cast<double>(playerPos[0]),
                         static_cast<double>(playerPos[1]), static_cast<double>(playerPos[2]));
    return 1;
}

// Exact port of DebugSnapShot (RETAIL GAMECORE 0x40104A38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40106C28 -- a pad-1 double press takes a stage, collision or demo
// shot; pad 2 takes the local shot, or a multi-frame camera sweep of SnapShotHigh
// UPGRADED: mods -- DebugSnapShot is hookable
inline void DebugSnapShot() {
    AOM_MOD_HOOK(DebugSnapShot);
    using ::kernel::ps2mem::ps2ptr;
    float& pressTime = snapShotPressTime();
    const float& clock = gcGlobal()->systemTime;  // gcGlobalVar+0x168
    auto cell = [](std::uint32_t a) {
        return *::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(a));
    };
    const ::manager::PadManagerChannel* const pad = ::manager::padManagerData();
    char name[256];                                 // sp+0
    constexpr float kDoublePress = 0x1.333332p-2f;  // 0x3E999999

    if (0.0f < pressTime && kDoublePress <= ::vu0::ps2_fsub(clock, pressTime)) {
        pressTime = 0.0f;
        return;
    }
    if ((pad->state.pressed & ::kernel::kIosPadR3) != 0) {
        if (!(0.0f < pressTime)) {
            pressTime = clock;
            return;
        }
        if (!(::vu0::ps2_fsub(clock, pressTime) < kDoublePress)) {
            pressTime = 0.0f;
            return;
        }
        ::kernel::xff_import::resolveImport("getDemoCutName");
        const std::uint32_t demoCut = 0;  // v0 of the null route
        if (demoCut != 0) {
            ::kernel::xff_import::resolveImport("username");
            const std::uint32_t user = 0;
            char* const timeText = ps2ptr<char>(cell::gamecore::gamecoreBssBase);
            std::int64_t clockWord = 0;  // sp+256
            ::kernel::iosGetClock(&clockWord);
            const std::uint8_t* const clockBytes = reinterpret_cast<const std::uint8_t*>(&clockWord);
            ::kernel::iosSPrintf(timeText, ps2ptr<const char>(cell::gamecore::strSnapShotTimeFmt), clockBytes[6],
                                 clockBytes[5]);
            ::kernel::xff_import::resolveImport("getDemoCutName");
            ::kernel::iosSPrintf(name, ps2ptr<const char>(cell::gamecore::strSnapShotDemoNameFmt),
                                 ps2ptr<const char>(user), timeText,
                                 ps2ptr<const char>(demoCut));     // "%s_%s_demo %s"
            ::kernel::xff_import::resolveImport("SnapShotDebug");  // (name, 512, 384, 90, 3)
            pressTime = 0.0f;
            return;
        }
        if (buildSnapShotName(name, ps2ptr<const char>(cell::gamecore::strEmpty)) != 0) {  // ""
            const bool held = (pad->state.held & 8u) != 0;
            if (held ? (cell(cell::gamecore::collisionDispMode) < 1) : !(cell(cell::gamecore::collisionDispMode) < 1)) {
                buildSnapShotName(name, ps2ptr<const char>(cell::gamecore::strCol));  // "col"
                ::kernel::xff_import::resolveImport("SnapShotDebug");                 // (name, 512, 384, 90, 2)
            } else {
                buildSnapShotName(name, ps2ptr<const char>(cell::gamecore::strStg));  // "stg"
                ::kernel::xff_import::resolveImport("SnapShotDebug");                 // (name, 512, 384, 90, 1)
            }
        }
        pressTime = 0.0f;
        return;
    }

    if ((pad[1].state.pressed & ::kernel::kIosPadR3) == 0)
        return;
    if ((pad[1].state.held & 2u) != 0) {
        // (name, w, w * 3 / 4 rounded toward zero, 70, 0) with w = the word at 0x4022C2FC
        if (buildSnapShotName(name, ps2ptr<const char>(cell::gamecore::strLocal)) != 0)  // "local"
            ::kernel::xff_import::resolveImport("SnapShotDebug");
        return;
    }
    // SnapShotHigh's arguments: (1 << [0x4022C2E8], [0x4022C2EC], frame, [0x4022C2F8]).
    if (cell(cell::gamecore::snapShotSweepCount) < 2) {
        ::kernel::xff_import::resolveImport("SnapShotHigh");  // frame 0
        return;
    }
    ::kernel::xff_import::resolveImport("getDebugCameraBlurSw");
    const std::uint32_t blurSw = 0;  // v0 of the null route
    const std::uint32_t savedBlur = *ps2ptr<std::uint32_t>(blurSw);
    [[maybe_unused]] const std::int32_t frame =  // SnapShotHigh's third argument
        ::get_cur_camera_mode(static_cast<const char*>(::gamecore::get_main_cameraman())) == 6 ? 270 : 0;
    ::gamecore::scrRunM(10);
    ::gamecore::set_debug_camera_move_diff(::vu0::ps2_fmul(snapShotSweepAngle(), 0x1.1df468p-6f),
                                           0.0f);  // 0x3C8EFA34
    ::gamecore::scrRunM(2);
    ::kernel::xff_import::resolveImport("getDebugCameraBlurSw");
    *ps2ptr<std::uint32_t>(blurSw) = 0;
    if (0 < cell(cell::gamecore::snapShotSweepCount) &&
        (pad[1].state.held & (::kernel::kIosPadSelect | ::kernel::kIosPadStart)) !=
            (::kernel::kIosPadSelect | ::kernel::kIosPadStart)) {
        std::int32_t shot = 0;
        do {
            ::manager::SetCameraResetSw(1);
            ++shot;
            ::kernel::xff_import::resolveImport("SnapShotHigh");
            ::gamecore::scrRun();
        } while (shot < cell(cell::gamecore::snapShotSweepCount) &&
                 (pad[1].state.held & (::kernel::kIosPadSelect | ::kernel::kIosPadStart)) !=
                     (::kernel::kIosPadSelect | ::kernel::kIosPadStart));
    }
    ::gamecore::set_debug_camera_move_diff(0.0f, 0.0f);
    ::kernel::xff_import::resolveImport("getDebugCameraBlurSw");
    *ps2ptr<std::uint32_t>(blurSw) = savedBlur;
}
