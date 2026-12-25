#pragma once
#include "../ios/isys_accessors.h"  // self-relative: resolves whether this
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "gex_tail_work_struct.h"
#include "../script/sscript_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../script/event_script_class_struct.h"
#include "small_manager_work_struct.h"
#include "../../manager/character/script_class_struct.h"
// header is included directly or from a
// src/gamecore/ SUBDIRECTORY. The old
// "../ios/..." only worked via MSVC's
// include-stack search from a subdir, and
// C1083'd on direct inclusion.

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
                                                // (was "../../link/..." -- that resolves to
//  <repo>/link/, which does not exist)  // canonical unresolved helper decls
#include "../../kernel/math/ios_math.h"                      // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/math/ios_math_constants.h"            // ::ZeroVector (KERNEL 0x40033030)
#include "../../kernel/isys/xff_import_backend.h"            // importedRecordField
#include "../motion/check_angular_alignment_and_dispatch.h"  // ::gamecore::checkAngularAlignmentAndDispatch (0x401a4928)
#include "velocity_state_update.h"                           // ::gamecore::updateVelocityByState (0x401a3bd0)
#include "../script/scr_mode_status_struct.h"

// Unknown GAMECORE functions in 0x401a0008-0x401a6e00 range.

namespace manager {
void ResetCharacterClassSyncMode(uint8_t* charClass);
void setCharacterObjCollisionProcFlag(uint8_t* obj, int flag);
}
namespace gamecore {
int32_t AI_OptFloatFrameSample(int32_t obj, void* out);
}
extern "C" {
int AI_CheckDamage_Bow(int, void*);
}

namespace gamecore {
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);
}

extern uint32_t g_effectEntryTable[];  // {handle, data_ptr} pairs, 11 entries
extern uint32_t g_configVariantA[8];
extern uint32_t g_configVariantB[8];
extern void* g_configCtxVariantA;
extern void* g_configCtxVariantB;
extern float g_effectFloatCurr;
extern float g_effectFloatTarget;
extern float g_effectFloatScale;
extern void* g_firstPassTable;
extern void* g_firstPassCtx;

namespace manager {
std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                         std::int32_t (*filterCb)(void*, void*),
                                         std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                         std::int32_t (*sweepCb)(void*, void*, void*),
                                         std::int32_t (*recCb)(void*, void*), void* userArg);
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
inline std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
}  // namespace manager
namespace gamecore {
inline int32_t AI_JudgeNotCharaObjFunc(uint32_t obj);
inline uint32_t AI_JudgeColAttrFunc(int32_t collResult);
inline void AI_GetNegaVector(float* out, const float* in);
}  // namespace gamecore
inline int32_t AI_CheckDamage_SoundBow(uintptr_t unused, uintptr_t target);

// Exact port of gexTailProbeLanding (RETAIL GAMECORE 0x401B33B0), unnamed FUN_401b33b0
// Name invented: not in the binary
// The cut tail's landing probe: a ray from the base point (+0x50) past the tail, 0.05 beyond; on a miss,
// the character's own ground record when the tail is above it and the ground faces up.
inline bool gexTailProbeLanding(::gamecore::GexTailWork* work, uint8_t* outPos, uint8_t* outNormal) {
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) float rayEnd[4];
    alignas(16) float tailDir[4];
    alignas(16) float reachVec[4];
    alignas(16) float skinOffset[4];
    alignas(16) uint8_t hitRecord[0x50];
    float* const base = work->rayBase;  // s0
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    constexpr float kSkin = 0x1.999998p-5f;  // 0x3D4CCCCC
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(self));
    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(self));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    const vec4f pos = load(ps2ptr<uint8_t>(layout->posPtr.addr));

    store(tailDir, vmove_xyz(pos, vsub(pos, load(base))));
    const vec4f d = load(tailDir);
    const float reach = ps2_fadd(vsqrt(dot3(d, d)), kSkin);
    store(tailDir, normalize3(d));
    store(reachVec, vmulbc_x(load(tailDir), qmtc2(reach)));
    store(rayEnd, vadd_xyz(load(base), load(reachVec)));
    if (::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(hitRecord), reinterpret_cast<float*>(base), rayEnd,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)) /* gcGlobalVar+0x230 */,
            reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr, nullptr,
            reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr) != 0) {  // 401b34cc
        std::memcpy(outNormal,
                    ::manager::GetCollisionDBPlane(::manager::GetGeometryPointerCollisionDB(
                        reinterpret_cast<::manager::GeometryPointer*>(hitRecord))),
                    16);
        std::memcpy(outPos, hitRecord + 0x40, 16);
        ::gamecore::AI_GetNegaVector(skinOffset, tailDir);
        store(skinOffset, vmulbc_x(load(skinOffset), qmtc2(kSkin)));
        store(outPos, vadd_xyz(load(outPos), load(skinOffset)));
        return true;
    }
    if (ccObj->keepColHit == 0) {
        return false;
    }
    const uint8_t* const posNow = ps2ptr<uint8_t>(layout->posPtr.addr);  // 401b354c
    if (!(ccObj->keepColHitPos[1] < *reinterpret_cast<const float*>(posNow + 4))) {
        return false;
    }
    std::memcpy(outPos, posNow, 16);
    std::memcpy(outNormal, ::manager::GetCollisionDBPlane(cc + 0xFF8), 16);  // 401b356c
    return 0.5f < *reinterpret_cast<const float*>(outNormal + 4);
}

// Exact port of gexTailUpdateState (RETAIL GAMECORE 0x401B35C8), unnamed FUN_401b35c8
// Name invented: not in the binary
// The next tail state into +0x28 from the current one at +0x24 (the jump table at 0x40232710).
inline void gexTailUpdateState(::gamecore::GexTailWork* work) {
    using ::kernel::ps2mem::ps2ptr;
    int32_t& next = work->nextState;
    switch (static_cast<uint32_t>(work->state)) {
    case ::gamecore::kGexTailAttached: {  // 401b3600: attached; the owner flags the cut
        const uint32_t geo = work->ownerObj;
        bool cut = true;
        if (geo != 0) {
            cut = false;
            const uint32_t tail = ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(geo))->aiWork.addr;
            if (tail != 0) {
                const uint32_t entry = static_cast<uint32_t>(ps2ptr<::gamecore::AnimalWork>(tail)->param);
                cut = entry != 0 && ps2ptr<::gamecore::GexCommonWork>(entry)->tailCut != 0;
            }
        }
        if (cut) {
            next = ::gamecore::kGexTailFalling;
        }
        break;
    }
    case ::gamecore::kGexTailFalling: {  // 401b3650: falling until it lands, or the owner is in the tail-death mode
        const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(self));
        bool landed = cc->controlMode ==
                      ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_GEX_TAIL_DEATH"));
        if (!landed) {
            const int32_t hit = gexTailProbeLanding(work, reinterpret_cast<uint8_t*>(work->landPos),
                                                    reinterpret_cast<uint8_t*>(work->landNormal));
            work->landed = hit;
            landed = hit != 0;
        }
        if (landed) {
            next = ::gamecore::kGexTailLanded;
        }
        break;
    }
    case ::gamecore::kGexTailLanded:  // 401b36a0
        next = ::gamecore::kGexTailDone;
        break;
    default:
        break;
    }
}

// Exact port of gexTailApplyStateChange (RETAIL GAMECORE 0x401B36B8), unnamed FUN_401b36b8
// Name invented: not in the binary
// On a change into state 2 the tail detaches and takes damage; into 3 it lands and dies.
inline void gexTailApplyStateChange(::gamecore::GexTailWork* work) {
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());  // s2
    ::manager::GetLayoutClass(ps2ptr<uint8_t>(self));
    const int32_t next = work->nextState;
    if (work->state == next) {
        return;
    }
    if (next == ::gamecore::kGexTailFalling) {  // 401b370c
        const uint32_t geo = work->ownerObj;
        const uint32_t me = static_cast<uint32_t>(::kernel::isysGetThisSubThread());  // s1
        if (geo != 0) {
            const uint32_t tail = ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(geo))->aiWork.addr;
            if (tail != 0) {
                const uint32_t entry = static_cast<uint32_t>(ps2ptr<::gamecore::AnimalWork>(tail)->param);
                if (entry != 0) {
                    ps2ptr<::gamecore::GexCommonWork>(entry)->tailDetached = 1;
                }
            }
            ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(me));
            ::manager::ResetCharacterClassSyncMode(
                reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(ps2ptr<uint8_t>(me))));
        }
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRTailDamage",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::manager::setCharacterObjCollisionProcFlag(ps2ptr<uint8_t>(self), 1);  // 401b3778
    } else if (next == ::gamecore::kGexTailLanded) {                            // 401b3788
        if (work->landed != 0) {
            ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(self));
            std::memcpy(ps2ptr<uint8_t>(layout->posPtr.addr), work->landPos, 16);
        }
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRDeath",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }
}

// Exact port of runBowDamageLoop (RETAIL GAMECORE 0x401B37E0), unnamed FUN_401b37e0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A0008 -- the cut-tail state machine (attached, falling, landed, dead)
// UPGRADED: mods -- runBowDamageLoop is hookable
inline void runBowDamageLoop(uintptr_t workAddr) {
    AOM_MOD_HOOK(runBowDamageLoop, workAddr);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::GexTailWork* const work = reinterpret_cast<::gamecore::GexTailWork*>(workAddr);  // s1
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());               // s5
    for (;;) {
        ::manager::LayoutClass* layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(self));
        work->ownerObj = static_cast<uint32_t>(::manager::GetGeometryPointerObject(&layout->geometryPointer));
        ::manager::CharaCtrlResetAllScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        gexTailUpdateState(work);
        gexTailApplyStateChange(work);
        ::manager::LayoutClass* const lay =
            ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));  // s4
        const int32_t state = work->nextState;                                                                    // s2
        if (state == ::gamecore::kGexTailAttached) {  // 401b3898: attached -- a bow hit on this tail tells the owner
            const uint32_t geo = work->ownerObj;      // s3
            const uint32_t me = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
            bool hit = AI_CheckDamage_Bow(0, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(me))) != 0;
            if (!hit) {
                hit = ::AI_CheckDamage_SoundBow(0, me) != 0;
            }
            if (hit && geo != 0) {
                const uint32_t tail = ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(geo))->aiWork.addr;
                if (tail != 0) {
                    const uint32_t entry = static_cast<uint32_t>(ps2ptr<::gamecore::AnimalWork>(tail)->param);
                    if (entry != 0) {
                        ps2ptr<::gamecore::GexCommonWork>(entry)->tailShot = state;
                    }
                }
            }
            const uint8_t* const quat = ps2ptr<uint8_t>(lay->quatPtr.addr);
            std::memcpy(work->attachedQuat, quat, 16);
            std::memcpy(work->attachBaseQuat, quat, 16);
            ::manager::LayoutClass* const geoLayout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(work->ownerObj));
            std::memcpy(work->rayBase, ps2ptr<uint8_t>(geoLayout->posPtr.addr), 16);
        } else if (state == ::gamecore::kGexTailFalling) {  // 401b3918
            std::memcpy(work->rayBase, ps2ptr<uint8_t>(lay->posPtr.addr), 16);
        } else if (state == ::gamecore::kGexTailLanded) {  // 401b3928
            if (work->landed != 0) {
                std::memcpy(ps2ptr<uint8_t>(lay->posPtr.addr), work->landPos, 16);
            }
        }
        ::gamecore::AI_OptFloatFrameSample(static_cast<int32_t>(self), &work->optimize);  // 401b3944
        work->state = work->nextState;
        const uint32_t me = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
        layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(me));
        if (layout->posPtr.get()[1] < -1000.0f) {
            ::manager::SetLayoutObjAccessSwitch(static_cast<int32_t>(me), static_cast<char>(0));  // 401b3990
            for (;;) {
                ::nico::scrRunM(1);
            }
        }
        ::nico::scrRunM(1);
    }
}

// Exact port of deleteRequestSObjNode (RETAIL GAMECORE 0x401B5B40)
// UPGRADED: mods -- deleteRequestSObjNode is hookable
extern "C" inline uint32_t deleteRequestSObjNode(int obj) {
    AOM_MOD_HOOK(deleteRequestSObjNode, obj);
    const uintptr_t table = cell::gamecore::smallObjPoolB;
    ::gamecore::SmallManager* const mgr = reinterpret_cast<::gamecore::SmallManager*>(table);
    const int32_t count = mgr->list00.count;  // 401a1c1c
    if (count > 0) {
        for (int32_t outer = 0; outer < count; ++outer) {                     // 401a1c88/90/94
            ::gamecore::SmallManagerCandidate* slot = mgr->list00.entries04;  // 401a1c30
            for (int32_t inner = 0; inner < count; ++inner) {                 // 401a1c7c/80
                int32_t node = static_cast<int32_t>(slot->list10.head);       // 401a1c38
                while (node != 0) {
                    const uintptr_t nodeAddr = static_cast<uintptr_t>(static_cast<uint32_t>(node));
                    if (obj == reinterpret_cast<::gamecore::SmallManagerNode*>(nodeAddr)->obj) {  // 401a1c44/48
                        ::removeNodeToFreeList(
                            mgr, &slot->list10,
                            reinterpret_cast<::gamecore::SmallManagerNode*>(nodeAddr));  // 401a1c50/58/cc0
                        return 1;                                                        // 401a1ccc
                    }
                    node = static_cast<int32_t>(
                        reinterpret_cast<::gamecore::SmallManagerNode*>(nodeAddr)->next);  // 401a1c4c
                }
                ++slot;  // 401a1c84
            }
        }
    }
    int32_t node = static_cast<int32_t>(mgr->list238.head);  // 401a1c9c
    while (node != 0) {
        const uintptr_t nodeAddr = static_cast<uintptr_t>(static_cast<uint32_t>(node));
        if (obj == reinterpret_cast<::gamecore::SmallManagerNode*>(nodeAddr)->obj) {  // 401a1ca8/b0
            ::removeNodeToFreeList(mgr, &mgr->list238,
                                   reinterpret_cast<::gamecore::SmallManagerNode*>(nodeAddr));  // 401a1cb8/bc/cc0
            return 1;
        }
        node = static_cast<int32_t>(reinterpret_cast<::gamecore::SmallManagerNode*>(nodeAddr)->next);  // 401a1cb4
    }
    return 0;  // 401a1cd8
}

// Exact port of checkEntryListAcceptance (RETAIL GAMECORE 0x401B5EA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1F60 -- a1 is forwarded as moveActiveNodeToFreeList's a3
// UPGRADED: mods -- checkEntryListAcceptance is hookable
inline void checkEntryListAcceptance(uintptr_t managerAddr, intptr_t includeLocked) {
    AOM_MOD_HOOK(checkEntryListAcceptance, managerAddr, includeLocked);
    int32_t* const acceptFlag = &proximityAccept();  // kGcBss+0x17D50+0x13C8
    if (*acceptFlag == 0) {
        ::gamecore::SmallManager* const work = reinterpret_cast<::gamecore::SmallManager*>(managerAddr);
        intptr_t accepted = static_cast<intptr_t>(moveActiveNodeToFreeList(work, &work->list238, 1, includeLocked));
        *acceptFlag = static_cast<int32_t>(accepted);
        int32_t index = work->list00.count - 1;
        if (accepted == 0 && -1 < index) {
            ::gamecore::SmallManagerCandidate* entry = &work->list00.entries04[index];
            do {
                accepted = static_cast<intptr_t>(moveActiveNodeToFreeList(work, &entry->list10, 1, includeLocked));
                index--;
                if (accepted != 0) {
                    *acceptFlag = 1;
                    return;
                }
                --entry;
            } while (-1 < index);
        }
    }
}

// Helper: quaternion multiply (VU0 pattern used repeatedly in this module)
// Pattern: vmul + vaddbc.y + vaddbc.z + vsubbc.x + vmulbc.w + vopmula + vopmsub + vadd
inline vu0::vec4f quat_multiply(const vu0::vec4f& a, const vu0::vec4f& b) {
    using namespace vu0;

    // Dot product sum (partial)
    vec4f mul = vmul(a, b);
    float dot_sum = mul.x + mul.y + mul.z;

    // Scalar parts (w component contributions)
    vec4f w_a = vmulbc_w(b, a);  // b * a.w
    vec4f w_b = vmulbc_w(a, b);  // a * b.w

    // Cross product (vopmula + vopmsub pattern)
    vec4f cross_part;
    cross_part.x = b.y * a.z - b.z * a.y - (a.y * b.z - a.z * b.y);
    cross_part.y = b.z * a.x - b.x * a.z - (a.z * b.x - a.x * b.z);
    cross_part.z = b.x * a.y - b.y * a.x - (a.x * b.y - a.y * b.x);
    cross_part.w = 0.0f;

    // Combine all parts
    vec4f result = vadd(w_a, w_b);
    result = vadd(result, cross_part);

    return result;
}

// Exact port of compose_rotations (RETAIL GAMECORE 0x401B61C0)
// Name invented: not in the binary
// UPGRADED: mods -- compose_rotations is hookable
inline int32_t compose_rotations(void* obj,     // a0: object (quaternion scratch at +0x270 / +0x280 / +0x290)
                                 float angle1,  // f12: first  angle  -> scaled+clamped -> Z (0x40033060) rotation
                                 float angle2   // f13: second angle  -> obj+0x270 axis rotation
) {
    AOM_MOD_HOOK(compose_rotations, obj, angle1, angle2);
    using namespace vu0;

    ::gamecore::NamazuWork* s1 = reinterpret_cast<::gamecore::NamazuWork*>(obj);
    uint8_t* rotQuat = reinterpret_cast<uint8_t*>(&s1->planeRotQuat[0]);
    float f22 = angle2;
    float f20 = angle1;

    // v0 = isysGetThisSubThread(); a0 = v0; v0 = GetLayoutClass(a0); s2 = v0
    uintptr_t thisObj = ::kernel::isysGetThisSubThread();  // jal 0x1c5d8
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisObj)));  // jal 0x6f1a0

    // v1 = *(s1+0x64); f0 = *(v1+0x10); f2 = *(0x40209190) (gcGlobalVar control float)
    ::gamecore::NamazuEditWorkInitData* editInit = s1->editWorkInitData.get();  // lw v1,100(s1)
    float maxTurn = editInit->swimMaxTurn;                                      // lwc1 f0,16(v1)
    float frameDelta = gcGlobal()->animeDelta;                                  // lwc1 f2,-28272(0x4021_0000)

    f20 = f20 * maxTurn;               // mul.s f20,f20,f0
    float turnDeg = f20 * frameDelta;  // mul.s f21,f20,f2

    // Clamp f21 to [-170, 170] (branch chain 0x2110-0x2168; +/-170 = 0x432a/0xc32a).
    if (turnDeg < 0.0f) {  // c.olt.s f21,0.0 ; bc1f 0x2138
        if (turnDeg < -170.0f)
            turnDeg = -170.0f;  // c.olt.s f21,-170 -> shared clamp block
    } else {
        if (170.0f < turnDeg)
            turnDeg = 170.0f;  // c.olt.s 170,f21 -> shared clamp block
    }

    // Convert both angles to Q16 (cvt.w.s truncates; sll16/sra16 keeps the low signed 16).
    const float PI = 0x1.921fb40000000p+1;                            // 0x40490fda
    float fA = ::vu0::ps2_div((f22 * 32768.0f), PI);                  // f0 = f22*32768 (lui 0x4700) ; div.s /PI
    f20 = (turnDeg * 32768.0f) / 180.0f;                              // f20 = f21*32768 ; div.s /180 (lui 0x4334)
    int32_t angleA = static_cast<int16_t>(static_cast<int32_t>(fA));  // cvt.w.s ; sll ; sra
    int32_t angleB = static_cast<int16_t>(static_cast<int32_t>(f20));

    // f9d8 #1: out = obj+0x280 (s0), axis = obj+0x270
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(rotQuat),
                                                         static_cast<std::int16_t>(angleA),
                                                         &s1->planeRotAxis[0]);  // jal 0xf9d8

    // f9d8 #2: out = stack quaternion (sp+0x00), axis = YUnitVector (LO16 reloc at 0x401A21C0)
    vec4f stackQuat;
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        reinterpret_cast<float*>(&stackQuat), static_cast<std::int16_t>(angleB), ::YUnitVector);  // jal 0xf9d8

    // Layout-class quaternion pointer (a1 = *(s2+0x13c)); scratch (sp+0x10) := *(a1).
    uint8_t* quatPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layout->quatPtr.addr));  // lw a1,316(s2)
    vec4f scratch = load(quatPtr);                                                            // lq v1,0(a1) ; sq 16(sp)

    // --- qmul #1: scratch = QMUL( *(s1+0x290), layoutQuat )  (0x21ec-0x221c) ---
    {
        vec4f a = load(s1->planeRotQuatInv);  // vf11 = lqc2 0(s1+0x290)
        vec4f b = scratch;                    // vf12 = lqc2 0(sp+0x10)
        vec4f m = vmul(a, b);                 // vmul.xyzw vf13,vf11,vf12
        float wq = m.w - (m.x + m.y + m.z);   // vaddbc.x.y ; vaddbc.x.z ; vsubbc.w.x
        vec4f t0 = vmulbc_xyz_w(b, a);        // vmulbc.xyz.w vf14,vf12,vf11
        vec4f t1 = vmulbc_xyz_w(a, b);        // vmulbc.xyz.w vf15,vf11,vf12
        vec4f acc = vopmula(b, a);            // vopmula.xyz ACC,vf12,vf11
        vec4f t2 = vopmsub(acc, a, b);        // vopmsub.xyz vf16,vf11,vf12
        vec4f r = vadd_xyz(t0, t1);           // vadd.xyz vf13,vf14,vf15
        r = vadd_xyz(r, t2);                  // vadd.xyz vf13,vf13,vf16
        r.w = wq;
        scratch = r;  // sqc2 vf13,0(sp+0x10)
    }

    // --- qmul #2: scratch = QMUL( scratch, stackQuat )  (0x2220-0x2250) ---
    {
        vec4f a = scratch;    // vf11 = lqc2 0(sp+0x10)
        vec4f b = stackQuat;  // vf12 = lqc2 0(sp)
        vec4f m = vmul(a, b);
        float wq = m.w - (m.x + m.y + m.z);
        vec4f t0 = vmulbc_xyz_w(b, a);
        vec4f t1 = vmulbc_xyz_w(a, b);
        vec4f acc = vopmula(b, a);
        vec4f t2 = vopmsub(acc, a, b);
        vec4f r = vadd_xyz(t0, t1);
        r = vadd_xyz(r, t2);
        r.w = wq;
        scratch = r;  // sqc2 vf13,0(sp+0x10)
    }

    // --- qmul #3: *(quatPtr) = QMUL( *(s1+0x280), scratch )  (0x2254-0x2288) ---
    {
        vec4f a = load(rotQuat);  // vf11 = lqc2 0(s0)  = f9d8 #1 quat
        vec4f b = scratch;        // vf12 = lqc2 0(sp+0x10)
        vec4f m = vmul(a, b);
        float wq = m.w - (m.x + m.y + m.z);
        vec4f t0 = vmulbc_xyz_w(b, a);
        vec4f t1 = vmulbc_xyz_w(a, b);
        vec4f acc = vopmula(b, a);
        vec4f t2 = vopmsub(acc, a, b);
        vec4f r = vadd_xyz(t0, t1);
        r = vadd_xyz(r, t2);
        r.w = wq;
        store(quatPtr, r);  // sqc2 vf13,0(v1=*(s2+0x13c))
    }

    // Final: *(s1+0x290) = negate_xyz( *(s1+0x280) )  (0x228c-0x2298).
    vec4f vf5 = VF00;               // vf0 = {0,0,0,1}
    vf5.x = VF00.x - VF00.w;        // vsubbc.x.w vf5,vf0,vf0 -> vf5.x = 0-1 = -1
    vec4f q = load(rotQuat);        // lqc2 vf11,0(s0)
    q = vmulbc_xyz_x(q, vf5);       // vmulbc.xyz.x vf11,vf11,vf5 (xyz*=-1, w kept)
    store(s1->planeRotQuatInv, q);  // sqc2 vf11,0(a0=s1+0x290)

    return 0;  // daddu v0,zero,zero
}

// Exact port of computeMotionTimingCoeffs (RETAIL GAMECORE 0x401B7368)
// Name invented: not in the binary
// UPGRADED: mods -- computeMotionTimingCoeffs is hookable
//   Computes motion timing and acceleration coefficients for the movement state.
inline float computeMotionTimingCoeffs(uintptr_t workAddr) {
    AOM_MOD_HOOK(computeMotionTimingCoeffs, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    uintptr_t obj = ::kernel::isysGetThisSubThread();
    uintptr_t motion_work = reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 401a3270
    ::gamecore::NamazuEditWorkInitData* ai_param = work->editWorkInitData.get();
    // 0x401A3284 `lwc1 f12,104(v1)` -- a FLOAT at aiParam+0x68, not its bit pattern.
    float time = ::gamecore::AI_GetTimeOfCurrMotion(ai_param->turnMotRatio, motion_work);
    if (time <= 0.0f) {
        reinterpret_cast<uint32_t&>(work->speedRampTime) = 0;
        reinterpret_cast<uint32_t&>(work->speedAccelA) = 0;
        reinterpret_cast<uint32_t&>(work->speedAccelB) = 0;
        reinterpret_cast<uint32_t&>(work->sideAccelA) = 0;
        reinterpret_cast<uint32_t&>(work->sideAccelB) = 0;
    } else if (static_cast<uint32_t>(work->motion) - 0x1eU < 2) {
        work->speedRampTime = time;
        float current = work->velocity[0];
        float target = current * ai_param->rot180xVelScale;
        float velocity =
            target * time + ((current + target) * 0.5f * time - target * time) * ai_param->rot180xDistRatio;
        float accel_b = ::gamecore::AI_GetAccelB(current, target, velocity, time);
        work->speedAccelB = accel_b;
        work->speedAccelA = ::gamecore::AI_GetAccelA(current, target, time, accel_b);
        reinterpret_cast<uint32_t&>(work->sideAccelB) = 0;
        reinterpret_cast<uint32_t&>(work->sideAccelA) = 0;
    } else {
        float current = work->velocity[0];
        work->speedRampTime = time * ai_param->rot90xTimeRatio;
        work->sideRampDelay = time * (1.0f - ai_param->rot90zTimeRatio);
        float target = current * ai_param->rot90xVelScale;
        float phase_time = time * ai_param->rot90xTimeRatio;
        float velocity = target * phase_time +
                         ((current + target) * 0.5f * phase_time - target * phase_time) * ai_param->rot90xDistRatio;
        float accel_b = ::gamecore::AI_GetAccelB(current, target, velocity, phase_time);
        work->speedAccelB = accel_b;
        work->speedAccelA = ::gamecore::AI_GetAccelA(current, target, phase_time, accel_b);

        ai_param = work->editWorkInitData.get();
        float current_y = work->velocity[2];
        float y_time = time * ai_param->rot90zTimeRatio;
        float y_target = ai_param->rot90zVelBase + work->velocity[0] * ai_param->rot90zVelScale;
        float y_velocity = current_y * y_time + ((y_target * 3.0f - current_y) * 0.5f * y_time - current_y * y_time) *
                                                    ai_param->rot90zDistRatio;
        if (work->motion == ::gamecore::kNamazuRequestGoL) {
            accel_b = ::gamecore::AI_GetAccelB(current_y, y_target, y_velocity, y_time);
            work->sideAccelB = accel_b;
            work->sideAccelA = ::gamecore::AI_GetAccelA(current_y, y_target, y_time, accel_b);
        } else {
            accel_b = ::gamecore::AI_GetAccelB(current_y, -y_target, -y_velocity, y_time);
            work->sideAccelB = accel_b;
            work->sideAccelA = ::gamecore::AI_GetAccelA(current_y, -y_target, y_time, accel_b);
        }
        reinterpret_cast<uint32_t&>(work->speedStart) = reinterpret_cast<uint32_t&>(work->velocity[0]);
        reinterpret_cast<uint32_t&>(work->sideStart) = reinterpret_cast<uint32_t&>(work->velocity[2]);
    }
    return time;
}

namespace gamecore {
// Forward declarations (defined in wildlife/small_animals.h, included later in the
// gamecore.h umbrella than this file). Namespace-scope, not block-scope extern, per
// the same rationale as small_animals.h's own AI_GetRandomCylinderOfs forward decl.
}

// Exact port of applyMotionStateMirroring (RETAIL GAMECORE 0x401B7240)
// Name invented: not in the binary
// UPGRADED: mods -- applyMotionStateMirroring is hookable
inline void applyMotionStateMirroring(uintptr_t workAddr) {
    AOM_MOD_HOOK(applyMotionStateMirroring, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    uint32_t state = static_cast<uint32_t>(work->moveState);
    if (state != ::gamecore::kNamazuMoveReturn && state != ::gamecore::kNamazuMoveWatch &&
        state != ::gamecore::kNamazuMoveWallTurn && state != ::gamecore::kNamazuMoveWallTurnNear &&
        state != ::gamecore::kNamazuMovePlaneRotStart && state != ::gamecore::kNamazuMovePlaneRotEnd &&
        state != ::gamecore::kNamazuMoveUpDownReverse) {
        return;
    }

    int32_t edge = work->prevMotion;

    if (edge == ::gamecore::kNamazuRequestFastL || edge == ::gamecore::kNamazuRequestFastR) {
        work->velocity[0] = -work->velocity[0];
        work->velocity[2] = -work->velocity[2];
    } else if (edge == ::gamecore::kNamazuRequestGoL || edge == ::gamecore::kNamazuRequestGoR) {
        float y = work->velocity[2];
        if (y < 0.0f)
            y = -y;
        float xOrig = work->velocity[0];
        work->velocity[0] = y;
        work->velocity[2] = (edge == ::gamecore::kNamazuRequestGoL) ? -xOrig : xOrig;
    }
    // 0x401a31c4: *(work+0x214) = 0 unconditionally -- all three sub-paths above, and
    // the "neither 28/29/30/31" path via the beql delay slot, converge on this store.
    work->velocity[1] = 0.0f;

    float x = work->velocity[0];
    float z = work->velocity[1];
    ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
    float divisor = aiParam->swimBasicVelocity;
    float mult = aiParam->swimMotRatioResisScale;

    float divTerm = (x < z) ? (::vu0::ps2_div(-x, divisor)) : (::vu0::ps2_div(x, divisor));
    float mulTerm = (x < 0.0f) ? (-x * mult) : (x * mult);

    work->motionSpeedRatio = divTerm + mulTerm;
}

// Exact port of dispatchMovementStateTransition (RETAIL GAMECORE 0x401B7610)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A34E0 -- state 10 converts degrees with one multiply by 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- dispatchMovementStateTransition is hookable
inline void dispatchMovementStateTransition(uintptr_t workAddr, uint32_t unusedZero) {
    AOM_MOD_HOOK(dispatchMovementStateTransition, workAddr, unusedZero);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    using namespace vu0;

    uintptr_t thisThread = ::kernel::isysGetThisSubThread();  // jal 0x4001c5d8
    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));  // jal 0x4006f1a0

    uint32_t requested = static_cast<uint32_t>(work->moveRequest);
    uint32_t current = static_cast<uint32_t>(work->moveState);
    if (current == requested) {
        return;  // beq v0,a0,RET
    }

    reinterpret_cast<uint32_t&>(work->moveStateTime) = 0;
    reinterpret_cast<uint32_t&>(work->blendRerollPeriod) = 0;
    reinterpret_cast<uint32_t&>(work->blendRerollTimer) = 0;
    reinterpret_cast<uint32_t&>(work->speedRate) = 0;
    reinterpret_cast<uint32_t&>(work->sideDampRate) = 0;
    reinterpret_cast<uint32_t&>(work->speedRerollElapsed) = 0;
    reinterpret_cast<uint32_t&>(work->speedRerollTimer) = 0;
    // 0x401b767c `lw a1,364(s0)` overwrites the incoming a1; the turn-side tests below read this.
    const uint32_t nextMotion = static_cast<uint32_t>(work->nextMotion);
    work->motion = nextMotion;
    work->motionBasicVelocity[0] = ::ZeroVector[0];
    work->motionBasicVelocity[1] = ::ZeroVector[1];
    work->motionBasicVelocity[2] = ::ZeroVector[2];
    work->motionBasicVelocity[3] = ::ZeroVector[3];

    if (requested - 1 >= 15) {
        // out-of-range requested state: identical tail to case 5 (0x401a3ba8).
        work->moveStateDuration = 0.0f;
        return;
    }

    switch (requested) {
    case ::gamecore::kNamazuMoveSwim: {
        // 0x401a3608, falls into COMMON_A (0x401a3630-0x401a36ac).
        work->unused_240 = 0;
        work->planeRotState = ::gamecore::kNamazuTurnNone;
        float rand = ::kernel::iosGetRandom();
        ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
        work->moveStateDuration = aiParam->swimOrientTime * rand;
        applyMotionStateMirroring(workAddr);  // jal 0x401a3110

        float nearRadius = work->layout.radius * 0.79999995f;  // 0x3f4ccccc
        float distXZ = work->areaAIParam.distXZ;
        bool anyCond = (distXZ <= nearRadius);
        if (!anyCond) {
            float f1b = work->areaAIParam.dirXZDot;
            anyCond = (f1b < -0.98480767f);  // 0xbf7c1c5b
        }
        if (!anyCond) {
            return;  // v0==0 early exit
        }
        float divisor = distXZ * 0x1.999998p-4f;  // 0x3dcccccc
        float cur = work->moveStateDuration;
        work->moveStateDuration = ::vu0::ps2_div(cur, divisor);
        return;
    }

    case ::gamecore::kNamazuMoveReturn:
    case ::gamecore::kNamazuMoveWatch: {
        // 0x401a36b0 / 0x401a36c8 -- byte-identical bodies, both fall into COMMON_B.
        work->unused_240 = 0;
        work->planeRotState = ::gamecore::kNamazuTurnNone;
        float duration = computeMotionTimingCoeffs(workAddr);  // jal 0x401a3238
        reinterpret_cast<uint32_t&>(work->turnVel) = 0;
        work->moveStateDuration = duration;
        return;
    }

    case ::gamecore::kNamazuMoveRest: {
        // 0x401a3578
        float zeroTarget = 0.0f;
        float rand1 = ::kernel::iosGetRandom();
        work->unused_240 = 0;
        ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
        float actTimeJitter = aiParam->actTimeRand * rand1;
        float actTime = aiParam->actTimeBase + actTimeJitter;
        work->actTimeLimit = actTime;

        float rand2 = ::kernel::iosGetRandom();
        aiParam = work->editWorkInitData.get();
        float f2b = aiParam->restOrientTimeBreak + aiParam->restOrientTimeBase;
        float f1b = aiParam->restOrientTimeRand * rand2;
        f2b = f2b + f1b;
        work->moveStateDuration = f2b;

        float curPos = work->velocity[0];
        float timeA = aiParam->restOrientTimeBreak;
        float accelA = ::gamecore::AI_GetAccelA_at0(curPos, zeroTarget, timeA);  // jal 0x4018b1f0
        work->startAccelA = accelA;

        aiParam = work->editWorkInitData.get();
        curPos = work->velocity[0];
        float timeB = aiParam->restOrientTimeBreak;
        float accelB = ::gamecore::AI_GetAccelB_at0(curPos, zeroTarget, timeB);  // jal 0x4018b238
        work->startAccelB = accelB;

        work->startSpeed = work->velocity[0];
        return;
    }

    case ::gamecore::kNamazuMoveBrake: {
        // 0x401a35f8
        work->moveStateDuration = 0.0f;
        work->unused_240 = 0;  // 0x401b7730, branch delay slot
        return;
    }

    case 5: {
        // 0x401a3ba8 -- same tail as the out-of-range path above.
        work->moveStateDuration = 0.0f;
        return;
    }

    case ::gamecore::kNamazuMoveFlee: {
        // 0x401a36e0
        work->unused_240 = 0;
        work->planeRotState = ::gamecore::kNamazuTurnNone;
        applyMotionStateMirroring(workAddr);  // jal 0x401a3110
        return;                               // EPILOGUE_B
    }

    case ::gamecore::kNamazuMoveWallTurn:
    case ::gamecore::kNamazuMoveWallTurnNear: {
        // 0x401a3700 -- both jump-table entries land at the SAME address in the
        // binary (byte-identical body), both fall into COMMON_B.
        work->unused_240 = 1;
        work->planeRotState = ::gamecore::kNamazuTurnNone;
        float duration = computeMotionTimingCoeffs(workAddr);  // jal 0x401a3238
        reinterpret_cast<uint32_t&>(work->turnVel) = 0;
        work->moveStateDuration = duration;
        return;
    }

    case ::gamecore::kNamazuMovePlaneRotStart: {
        // 0x401a3728: pitch-check + timer -> radians, then a 4-way steep/edge
        // classification (vA, vB below) picking motion state 19 or 20, then an
        // AI_GetAccelB/AI_GetAccelA pair feeding COMMON_C (shared with case 11).
        work->unused_240 = 0;
        reinterpret_cast<uint32_t&>(work->turnVel) = 0;

        uint32_t s2Field = layout->posPtr.addr;
        float depthBelowSurface =
            work->waterSurfaceY -
            *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<uintptr_t>(s2Field) + 4));
        bool nearCond = (depthBelowSurface < work->meanScale);

        float angleRad;
        {
            ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
            float deg;
            if (nearCond) {
                deg = aiParam->planeRotAngleMin;
            } else {
                float rand = ::kernel::iosGetRandom();
                float lo = aiParam->planeRotAngleMin;
                float hi = aiParam->planeRotAngleMax;
                deg = lo + (hi - lo) * rand;
            }
            angleRad = deg * 0x1.1df46ap-6f;  // 0x3C8EFA35
        }
        work->planeRotTargetVel = angleRad;

        uint32_t hasLookahead = static_cast<uint32_t>(work->colHit);

        // vA: L37d0..L386c first classification (delay slot of the non-likely `bne`
        // at L386c ALWAYS sets nextState=19 first, then jumps only if vA is true).
        bool vA;
        if (hasLookahead == 0) {
            float f0c = work->areaAIParam.dY + work->layout.halfHeight;
            vA = (f0c <= 0.0f);
        } else {
            float f1p = work->hitPlane[1];
            bool steep = (f1p <= -0x1.6a09e6p-1f) || (0x1.6a09e6p-1f <= f1p);  // +-0.70710677 (0xbf3504f3/0x3f3504f3)
            vA = steep && (work->localHitVec[1] < 0.0f);
        }

        uint32_t nextState = ::gamecore::kNamazuPlaneRotDown;
        if (!vA) {
            // vB: L3874..L3908 second classification (BNEL, only sets nextState=20
            // and skips the coin flip if vB is true).
            bool vB;
            if (hasLookahead == 0) {
                float f0v = work->areaAIParam.dY - work->layout.halfHeight;
                vB = (0.0f <= f0v);
            } else {
                float f1p = work->hitPlane[1];
                bool steep2 = (f1p <= -0x1.6a09e6p-1f) || (0x1.6a09e6p-1f <= f1p);
                vB = steep2 && (0.0f < work->localHitVec[1]);
            }
            if (vB) {
                nextState = ::gamecore::kNamazuPlaneRotUp;
            } else {
                float rand = ::kernel::iosGetRandom();
                nextState = (rand < 0.5f) ? ::gamecore::kNamazuPlaneRotDown : ::gamecore::kNamazuPlaneRotUp;
            }
        }
        work->planeRotState = nextState;

        uint32_t side = (static_cast<uint32_t>(work->nextMotion) == ::gamecore::kNamazuRequestGoL)
                            ? ::gamecore::kNamazuTurnL
                            : ::gamecore::kNamazuTurnR;
        work->turnState = side;

        reinterpret_cast<uint32_t&>(work->planeRotAxis[0]) = reinterpret_cast<uint32_t&>(work->forwardDir[0]);
        reinterpret_cast<uint32_t&>(work->planeRotAxis[1]) = reinterpret_cast<uint32_t&>(work->forwardDir[1]);
        reinterpret_cast<uint32_t&>(work->planeRotAxis[2]) = reinterpret_cast<uint32_t&>(work->forwardDir[2]);
        reinterpret_cast<uint32_t&>(work->planeRotAxis[3]) = reinterpret_cast<uint32_t&>(work->forwardDir[3]);

        // f21 = +-*(workAddr+0x2a0): negated iff (nextState==19) XOR (side==17)
        // (raw trace: two independent bnel checks that each either negate or pass
        // through the same value depending on which of the four combinations holds).
        bool negate = (nextState == ::gamecore::kNamazuPlaneRotDown) != (side == ::gamecore::kNamazuTurnL);
        float signedTargetVel = work->planeRotTargetVel;
        if (negate)
            signedTargetVel = -signedTargetVel;

        float timeVal = computeMotionTimingCoeffs(workAddr);  // jal 0x401a3238
        work->planeRotVelStart = work->planeRotVel;
        float adjTime = timeVal - 0x1.333332p-2f;  // 0x3e999999
        work->moveStateDuration = adjTime;
        float accelB1 = ::gamecore::AI_GetAccelB(0.0f, 0.0f, signedTargetVel, adjTime);  // jal 0x4018b150
        work->planeRotAccelB = accelB1;

        // COMMON_C (0x401a3a90): shared with case 11's tail.
        float accelA1 = ::gamecore::AI_GetAccelA(0.0f, 0.0f, adjTime, accelB1);  // jal 0x4018b1a8
        work->planeRotAccelA = accelA1;
        return;
    }

    case ::gamecore::kNamazuMovePlaneRotEnd: {
        // 0x401a3a18: side selection from nextMotion==28, two computeMotionTimingCoeffs
        // calls (first's return discarded -- called for its side effects), then the
        // SAME COMMON_C shape as case 10 but with the unadjusted timer value.
        work->unused_240 = 0;
        reinterpret_cast<uint32_t&>(work->turnVel) = 0;
        uint32_t side =
            (nextMotion == ::gamecore::kNamazuRequestGoL) ? ::gamecore::kNamazuTurnL : ::gamecore::kNamazuTurnR;
        work->turnState = side;

        computeMotionTimingCoeffs(workAddr);                   // jal 0x401a3238 (discarded)
        float callTime = computeMotionTimingCoeffs(workAddr);  // jal 0x401a3238

        float planeRotVel = work->planeRotVel;
        work->planeRotVelStart = planeRotVel;
        work->moveStateDuration = callTime - 0x1.333332p-2f;  // 0x3e999999, stored only

        float accelB1 = ::gamecore::AI_GetAccelB(0.0f, 0.0f, -planeRotVel, callTime);  // jal 0x4018b150
        work->planeRotAccelB = accelB1;

        // COMMON_C
        float accelA1 = ::gamecore::AI_GetAccelA(0.0f, 0.0f, callTime, accelB1);  // jal 0x4018b1a8
        work->planeRotAccelA = accelA1;
        return;
    }

    case ::gamecore::kNamazuMoveUpDown: {
        // 0x401a39e0
        float rand = ::kernel::iosGetRandom();
        work->unused_240 = 0;
        ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
        float f2 = aiParam->upDownTimeMin;
        float upDownJitter = (aiParam->upDownTimeMax - f2) * rand;
        f2 = f2 + upDownJitter;
        work->moveStateDuration = f2;
        applyMotionStateMirroring(workAddr);  // jal 0x401a3110
        return;                               // EPILOGUE_B
    }

    case ::gamecore::kNamazuMoveUpDownReverse: {
        // 0x401a3aa0
        work->unused_240 = 1;
        work->moveStateDuration = 1.0f;
        uint32_t side =
            (nextMotion == ::gamecore::kNamazuRequestFastL) ? ::gamecore::kNamazuTurnL : ::gamecore::kNamazuTurnR;
        reinterpret_cast<uint32_t&>(work->turnVel) = 0;
        work->turnState = side;

        uint32_t stateNow = static_cast<uint32_t>(work->planeRotState);
        work->planeRotState = (stateNow != ::gamecore::kNamazuPlaneRotDown) ? ::gamecore::kNamazuPlaneRotDown
                                                                            : ::gamecore::kNamazuPlaneRotUp;

        computeMotionTimingCoeffs(workAddr);  // jal 0x401a3238 (discarded)
        return;                               // EPILOGUE_B
    }

    case ::gamecore::kNamazuMoveDamage: {
        // 0x401a3af8: rotates the vector at workAddr+0x210 by the quaternion at
        // *(s2+0x13c), writing the result to workAddr+0x220. See file-header comment
        // for the VU0 block's relationship to the proven template.
        uint8_t* charClass1 = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread))));  // jal 0x400419e0
        float f0v = ::gamecore::AI_GetTimeOfCurrMotion(1.0f,
                                                       reinterpret_cast<std::uintptr_t>(charClass1));  // jal 0x4018baa8
        work->moveStateDuration = f0v;

        uint32_t quatPtr = layout->quatPtr.addr;
        vec4f vf8 = load(work->velocity);  // lqc2 vf8,0(v1)
        vec4f vf0 = VF00;
        vec4f vf11 =
            load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(quatPtr)));  // lqc2 vf11,0(a0)
        vec4f vf12 = vf0;
        vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0
        vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};  // vmr32.w vf14,vf0
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};  // vmr32.w vf15,vf0
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};  // vmr32.w vf16,vf0
        vec4f acc = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // vmadd.xyz vf11,vf0,vf0
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // vmadd.xyz vf10,vf11,vf12
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // vmul.xyz vf13,vf11,vf10
        acc = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // vmaddbc.xyz.w vf15,vf10,vf11
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // vmsubbc.xyz.w vf16,vf10,vf11
        acc = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // vmadd.xyz vf17,vf13,vf12
        acc = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // vmadd.xyz vf15,vf0,vf0
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        acc = vmulabc_x(vf14, vf8);               // vmulabc.xyzw.x ACC,vf14,vf8
        acc = vmaddabc_y(acc, vf15, vf8);         // vmaddabc.xyzw.y ACC,vf15,vf8
        acc = vmaddabc_z(acc, vf16, vf8);         // vmaddabc.xyzw.z ACC,vf16,vf8
        vec4f result = vmaddbc_w(acc, vf0, vf8);  // vmaddbc.xyzw.w vf10,vf0,vf8
        store(work->worldVelocity, result);       // sqc2 vf10,0(v0)
        return;                                   // EPILOGUE_B
    }

    case ::gamecore::kNamazuMoveDead: {
        // 0x401a3ba0
        work->startAccelB = 0.0f;
        return;
    }

    default:
        return;
    }
}

// Exact port of updateVerticalVelocity (RETAIL GAMECORE 0x401B7F08)
// Name invented: not in the binary
// UPGRADED: mods -- updateVerticalVelocity is hookable
//   Updates vertical velocity for paired motion states, otherwise evaluates the cubic trajectory.
inline void updateVerticalVelocity(uintptr_t workAddr, intptr_t planeRotState, intptr_t turnState) {
    AOM_MOD_HOOK(updateVerticalVelocity, workAddr, planeRotState, turnState);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    float speed = work->planeRotTargetVel;
    float time = 0.0f;
    if (planeRotState == ::gamecore::kNamazuPlaneRotDown) {
        if (turnState == ::gamecore::kNamazuTurnL) {
            time = work->moveStateTime;
            if (work->moveStateDuration < time) {
                ::gamecore::AI_UpdateVelocity(speed, work->editWorkInitData->planeRotAngleVelocity, &work->planeRotVel);
                return;
            }
        } else {
            if (turnState != ::gamecore::kNamazuTurnR) {
                return;
            }
            time = work->moveStateTime;
            if (work->moveStateDuration < time) {
                ::gamecore::AI_UpdateVelocity(-speed, work->editWorkInitData->planeRotAngleVelocity,
                                              &work->planeRotVel);
                return;
            }
        }
    } else {
        if (planeRotState != ::gamecore::kNamazuPlaneRotUp) {
            return;
        }
        if (turnState == ::gamecore::kNamazuTurnL) {
            time = work->moveStateTime;
            if (work->moveStateDuration < time) {
                ::gamecore::AI_UpdateVelocity(-speed, work->editWorkInitData->planeRotAngleVelocity,
                                              &work->planeRotVel);
                return;
            }
        } else {
            if (turnState != ::gamecore::kNamazuTurnR) {
                return;
            }
            time = work->moveStateTime;
            if (work->moveStateDuration < time) {
                ::gamecore::AI_UpdateVelocity(speed, work->editWorkInitData->planeRotAngleVelocity, &work->planeRotVel);
                return;
            }
        }
    }
    work->planeRotVel = work->planeRotVelStart + work->planeRotAccelA * 0.16666666f * time * time * time +
                        work->planeRotAccelB * 0.5f * time * time;
}

// Exact port of updateMovementState (RETAIL GAMECORE 0x401B8060)
// Name invented: not in the binary
// UPGRADED: mods -- updateMovementState is hookable
//   Updates movement state from speedScale/turnVel and the velocity vector at
//   velocityAddr, choosing one of three motion ids at work+0x268.
inline void updateMovementState(float speedScale, float turnVel, uintptr_t workAddr, uintptr_t velocityAddr) {
    AOM_MOD_HOOK(updateMovementState, speedScale, turnVel, workAddr, velocityAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    auto* velocity = reinterpret_cast<float*>(velocityAddr);
    float delta = work->targetSpeed - velocity[0];
    ::gamecore::NamazuEditWorkInitData* ai_param = nullptr;
    float blend = 0.0f;
    float turn_velocity = 0.0f;
    float target = 0.0f;
    if (delta > 0.0f) {
        ai_param = work->editWorkInitData.get();
        work->swimMotion = 0x26;
        if (turnVel < 0.0f) {
            turnVel = -turnVel;
        }
        blend = ai_param->swimMotRatioAccel;
        turn_velocity = ai_param->swimAccelMax * work->accelFactor;
        target = speedScale + ai_param->swimAccelMax * ai_param->swimMotRatioAccelScale +
                 turnVel * ai_param->swimMotRatioTurnScale + velocity[0] * ai_param->swimMotRatioResisScale +
                 work->motionSpeedBias;
    } else if (delta < 0.0f) {
        ai_param = work->editWorkInitData.get();
        work->swimMotion = 0x27;
        if (turnVel < 0.0f) {
            turnVel = -turnVel;
        }
        blend = ai_param->swimMotRatioAccel;
        turn_velocity = ai_param->swimAccelMax;
        target = speedScale - ai_param->swimAccelMax * ai_param->swimMotRatioBreakScale +
                 turnVel * ai_param->swimMotRatioTurnScale + velocity[0] * ai_param->swimMotRatioResisScale +
                 work->motionSpeedBias;
    } else if (work->turnVel == 0.0f) {
        work->swimMotion = 0x28;
        turn_velocity = 0.0f;
        target = speedScale + velocity[0] * work->editWorkInitData->swimMotRatioResisScale + work->motionSpeedBias;
        work->speedRate = 0.0f;
        blend = work->editWorkInitData->swimMotRatioAccel;
    } else {
        ai_param = work->editWorkInitData.get();
        work->swimMotion = 0x28;
        if (turnVel < 0.0f) {
            turnVel = -turnVel;
        }
        reinterpret_cast<uint32_t&>(work->speedRate) = 0;
        blend = ai_param->swimMotRatioAccel;
        turn_velocity = work->speedRate;
        target = speedScale + turnVel * ai_param->swimMotRatioTurnScale +
                 velocity[0] * ai_param->swimMotRatioResisScale + work->motionSpeedBias;
    }
    ::gamecore::AI_UpdateVelocity(target, blend, &work->motionSpeedRatio);
    work->targetSpeed = work->editWorkInitData->swimBasicVelocity * work->speedScale;
    work->targetSpeed = work->targetSpeed * work->speedFactor;
    ::gamecore::AI_UpdateVelocity(turn_velocity, work->editWorkInitData->swimAccelAc, &work->speedRate);
    ::gamecore::AI_UpdateVelocity(work->targetSpeed, work->speedRate, reinterpret_cast<float*>(velocityAddr));
    ::gamecore::AI_UpdateVelocity(work->editWorkInitData->swimSideAccelMax, work->editWorkInitData->swimSideAccelAc,
                                  &work->sideDampRate);
    ::gamecore::AI_UpdateVelocity(0.0f, work->sideDampRate, velocity + 2);
}

// Exact port of updateMovementAccelerations (RETAIL GAMECORE 0x401B82B0)
// Name invented: not in the binary
// UPGRADED: mods -- updateMovementAccelerations is hookable
//   Updates movement scale, horizontal/vertical accelerations, and samples motion time when needed.
inline void updateMovementAccelerations(uintptr_t workAddr) {
    AOM_MOD_HOOK(updateMovementAccelerations, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    uintptr_t obj = ::kernel::isysGetThisSubThread();
    ::gamecore::NamazuEditWorkInitData* ai_param = work->editWorkInitData.get();
    float scale = ai_param->turnMotRatio;
    work->speedScale = scale;
    ::gamecore::AI_UpdateVelocity(scale, ai_param->turnMotRatioAccel, &work->motionSpeedRatio);
    if (static_cast<uint32_t>(work->motion) - 0x1eU < 2) {
        float time = work->moveStateTime;
        work->velocity[0] = work->speedStart + work->speedAccelA * 0.5f * time * time + work->speedAccelB * time;
        ::gamecore::AI_UpdateVelocity(ai_param->swimSideAccelMax, ai_param->swimSideAccelAc, &work->sideDampRate);
        ::gamecore::AI_UpdateVelocity(0.0f, work->sideDampRate, &work->velocity[2]);
        return;
    }
    float time = work->moveStateTime;
    if (time <= work->speedRampTime) {
        work->velocity[0] = work->speedStart + work->speedAccelA * 0.5f * time * time + work->speedAccelB * time;
    } else {
        ::gamecore::AI_UpdateVelocity(0.0f, 0x1.999998p-4f,  // 0x3dcccccc
                                      &work->velocity[0]);
        time = work->moveStateTime;
    }
    if (work->sideRampDelay <= time) {
        time -= work->sideRampDelay;
        work->velocity[2] = work->sideStart + work->sideAccelA * 0.5f * time * time + work->sideAccelB * time;
    }
    if (work->animal.skipMotionTime == 0) {
        // 0x401a4314 `jal 0x400419e0` is a sect=0 import; the reloc names GetCharacterClass.
        uintptr_t motion_work = reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        ::gamecore::AI_GetTimeOfCurrMotion(1.0f, motion_work);  // 401a4320 lui at,0x3f80
    }
}

// Exact port of initMovementFields (RETAIL GAMECORE 0x401B8460)
// Name invented: not in the binary
// UPGRADED: mods -- initMovementFields is hookable
//   Initializes movement fields and applies the precomputed trajectory or velocity fallback.
inline void initMovementFields(uintptr_t workAddr) {
    AOM_MOD_HOOK(initMovementFields, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    reinterpret_cast<uint32_t&>(work->actTime) = 0;
    work->speedScale = 1.0f;
    ::gamecore::NamazuEditWorkInitData* ai_param = work->editWorkInitData.get();
    ::gamecore::AI_UpdateVelocity(1.0f, ai_param->swimMotRatioAccel, &work->motionSpeedRatio);
    reinterpret_cast<uint32_t&>(work->targetSpeed) = 0;
    float time = work->moveStateTime;
    if (time <= ai_param->restOrientTimeBreak) {
        work->velocity[0] = work->startSpeed + work->startAccelA * 0.5f * time * time + work->startAccelB * time;
    } else {
        ::gamecore::AI_UpdateVelocity(work->targetSpeed, 1.0f, &work->velocity[0]);
        ai_param = work->editWorkInitData.get();
    }
    ::gamecore::AI_UpdateVelocity(ai_param->swimSideAccelMax, ai_param->swimSideAccelAc, &work->sideDampRate);
    ::gamecore::AI_UpdateVelocity(0.0f, work->sideDampRate, &work->velocity[2]);
    ::gamecore::AI_UpdateVelocity(0.0f, work->editWorkInitData->swimTurnAccel, &work->turnVel);
}

// Exact port of updateSpeedAndVelocity (RETAIL GAMECORE 0x401B8550)
// Name invented: not in the binary
// UPGRADED: mods -- updateSpeedAndVelocity is hookable
//   Updates movement scale, horizontal speed, and vertical velocity from AI parameters.
inline void updateSpeedAndVelocity(uintptr_t workAddr) {
    AOM_MOD_HOOK(updateSpeedAndVelocity, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    ::gamecore::NamazuEditWorkInitData* ai_param = work->editWorkInitData.get();
    ::gamecore::AI_UpdateVelocity(0.0f, ai_param->swimTurnAccel, &work->turnVel);
    ai_param = work->editWorkInitData.get();
    float scale = ai_param->slowMotRatioTrg;
    work->speedScale = scale;
    ::gamecore::AI_UpdateVelocity(scale, ai_param->slowMotRatioAccel, &work->motionSpeedRatio);
    ai_param = work->editWorkInitData.get();
    work->targetSpeed = ai_param->swimBasicVelocity * work->speedScale;
    ::gamecore::AI_UpdateVelocity(ai_param->slowAccelMax, ai_param->slowAccelAc, &work->speedRate);
    ::gamecore::AI_UpdateVelocity(work->targetSpeed, work->speedRate, &work->velocity[0]);
    ai_param = work->editWorkInitData.get();
    ::gamecore::AI_UpdateVelocity(ai_param->swimSideAccelMax, ai_param->swimSideAccelAc, &work->sideDampRate);
    ::gamecore::AI_UpdateVelocity(0.0f, work->sideDampRate, &work->velocity[2]);
}

// Exact port of chooseMotionFromDirection (RETAIL GAMECORE 0x401B87B0)
// Name invented: not in the binary
// UPGRADED: mods -- chooseMotionFromDirection is hookable
//   Chooses the next motion id from direction, slope, timer, and random state.
inline uint32_t chooseMotionFromDirection(uintptr_t workAddr) {
    AOM_MOD_HOOK(chooseMotionFromDirection, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    bool steep_back = false;
    if ((work->layout.radius * 0.79999995f < work->areaAIParam.distXZ) &&
        (steep_back = true, -0.98480767f <= work->areaAIParam.dirXZDot)) {
        steep_back = false;
    }
    int32_t side = 0;
    uint32_t left = 0;
    uint32_t right = 0;
    if (steep_back) {
        side = ::gamecore::kNamazuTurnL;
        if (work->areaAIParam.quat[2] < 0.0f) {
            side = ::gamecore::kNamazuTurnR;
        }
        right = 0x1f;
        if (work->areaAIParam.dirXZDot < -0.19999999f) {
            left = 0x1e;
            return side == ::gamecore::kNamazuTurnL ? left : right;
        }
    } else if (work->layout.radius * 0.79999995f < work->areaAIParam.distXZ) {
        side = ::gamecore::kNamazuTurnR;
        if (0.0f <= work->areaAIParam.quat[2]) {
            side = ::gamecore::kNamazuTurnL;
        }
    } else {
        float random = ::kernel::iosGetRandom();
        side = work->turnState;
        if ((work->blendRerollPeriod < work->blendRerollTimer) && (side = ::gamecore::kNamazuTurnL, 0.5f <= random) &&
            (side = ::gamecore::kNamazuTurnR, 1.0f <= random)) {
            side = ::gamecore::kNamazuTurnNone;
        }
    }
    right = 0x1d;
    left = 0x1c;
    return side == ::gamecore::kNamazuTurnL ? left : right;
}

// Exact port of chooseMotionFromSpeed (RETAIL GAMECORE 0x401B8920)
// Name invented: not in the binary
// UPGRADED: mods -- chooseMotionFromSpeed is hookable
inline uintptr_t chooseMotionFromSpeed(uintptr_t workAddr) {
    AOM_MOD_HOOK(chooseMotionFromSpeed, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    ::kernel::isysGetThisSubThread();
    if (work->layout.radius * 0.79999995f < work->areaAIParam.distXZ) {
        uintptr_t result = 0x1a;
        if (work->areaAIParam.dirXZDot < 0.70710665f) {
            result = chooseMotionFromDirection(workAddr);
        }
        return result;
    }
    int32_t side = 0;
    if (work->playerAIParam.dist < 8.0f) {
        side = 0x15;
        if (0.0f <= work->playerAIParam.quat[2]) {
            side = 0x16;
        }
    } else {
        side = 0x16;
        if (work->playerAIParam.quat[2] < 0.0f) {
            side = 0x15;
        }
    }
    uintptr_t result = 0x1c;
    if (((side != 0x15) && (result = 0x1d, side != 0x16)) && (result = 0x1e, side != 0x17)) {
        result = (side == 0x18) ? 0x1f : 0x1a;
    }
    return result;
}

// Exact port of resetMovementAndDamp (RETAIL GAMECORE 0x401B8BB0), unnamed FUN_401b8bb0
// Name invented: not in the binary
// UPGRADED: mods -- resetMovementAndDamp is hookable
inline int32_t resetMovementAndDamp(uintptr_t workAddr) {
    AOM_MOD_HOOK(resetMovementAndDamp, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    reinterpret_cast<uint32_t&>(work->targetSpeed) = 0;
    work->speedScale = 1.0f;
    work->motionSpeedRatio = 1.0f;
    ::gamecore::NamazuEditWorkInitData* ai_param = work->editWorkInitData.get();
    ::gamecore::AI_UpdateVelocity(ai_param->slowAccelMax, ai_param->slowAccelAc, &work->speedRate);
    ::gamecore::AI_UpdateVelocity(0.0f, 1.0f, &work->turnVel);
    work->blendRerollTimer = 0.0f;
    work->speedRerollElapsed = 0.0f;

    float value = work->worldVelocity[0];
    if (value < 0.0f) {
        value = -value;
    }
    ::gamecore::AI_UpdateVelocity(0.0f, value, &work->worldVelocity[0]);

    value = work->worldVelocity[1];
    if (value < 0.0f) {
        value = -value;
    }
    ::gamecore::AI_UpdateVelocity(0.0f, value, &work->worldVelocity[1]);

    value = work->worldVelocity[2];
    if (value < 0.0f) {
        value = -value;
    }
    return ::gamecore::AI_UpdateVelocity(0.0f, value, &work->worldVelocity[2]);
}

// Exact port of resetMovementStateTimed (RETAIL GAMECORE 0x401B8C88)
// Name invented: not in the binary
// UPGRADED: mods -- resetMovementStateTimed is hookable
//   UNRECOVERABLE: the timed-out path's true v0 (return value) depends on
//   setCharacterObjCollisionProcFlag's own internal computation, which
//   this function's own bytes never determine (its `j` doesn't set v0 itself first) --
//   and the project already models that callee as void everywhere else it is called.
//   Tie-breaker: return 0 (matches AI_UpdateVelocity's "settled/clamped" value); there
//   is currently no in-tree call site that reads this function's return value.
inline int32_t resetMovementStateTimed(uintptr_t workAddr) {
    AOM_MOD_HOOK(resetMovementStateTimed, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    using namespace vu0;

    ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
    reinterpret_cast<uint32_t&>(work->targetSpeed) = 0;
    reinterpret_cast<uint32_t&>(work->speedScale) = 0x3f800000;        // 1.0f
    reinterpret_cast<uint32_t&>(work->motionSpeedRatio) = 0x3f800000;  // 1.0f

    ::gamecore::AI_UpdateVelocity(aiParam->slowAccelMax, aiParam->slowAccelAc, &work->speedRate);
    ::gamecore::AI_UpdateVelocity(0.0f, 1.0f, &work->turnVel);

    work->blendRerollTimer = 0.0f;
    work->speedRerollElapsed = 0.0f;

    if (60.0f <= work->moveStateTime) {
        uintptr_t thread = ::kernel::isysGetThisSubThread();  // jal 0x4001c5d8
        store(work->worldVelocity, VF00);                     // sqc2 vf0,0(v1)
        ::manager::setCharacterObjCollisionProcFlag(          // j 0x40042ef0 (tail)
            reinterpret_cast<uint8_t*>(thread), 0);
        return 0;  // UNRECOVERABLE: see comment above.
    }

    ::gamecore::AI_UpdateVelocity(1.0f, 0x1.999998p-4f,  // 0x3dcccccc
                                  &work->startAccelB);
    ::gamecore::AI_UpdateVelocity(0.0f, 1.0f, &work->worldVelocity[0]);
    ::gamecore::AI_UpdateVelocity(-0x1.999998p-3f,  // 0xbe4ccccc
                                  work->startAccelB, &work->worldVelocity[1]);
    return ::gamecore::AI_UpdateVelocity(0.0f, 1.0f,
                                         &work->worldVelocity[2]);  // j 0x4018afa8 (tail)
}

// Defined below at "Exact port of computeAnimationBlendWeights (0x401a4510)"; forward-declared
// here (same linkage, same scope, same inline-ness) because 0x401a53a0 `jal`s it at 0x401a5460.
inline void computeAnimationBlendWeights(uint8_t* workBytes);

// Exact port of updateMotionStateAndScriptCtrl (RETAIL GAMECORE 0x401B9498)
// Name invented: not in the binary
// UPGRADED: mods -- updateMotionStateAndScriptCtrl is hookable
inline void updateMotionStateAndScriptCtrl(uintptr_t workAddr) {
    AOM_MOD_HOOK(updateMotionStateAndScriptCtrl, workAddr);
    using namespace vu0;

    // 401a53a0-401a53bc prologue (s1 = a0, f20 spilled); 401a53b8 jal / 401a53c0 daddu s2,v0
    const uintptr_t s1 = workAddr;
    ::gamecore::NamazuWork* const s1Obj = reinterpret_cast<::gamecore::NamazuWork*>(s1);
    const uintptr_t thisThread = ::kernel::isysGetThisSubThread();  // jal 0x4001c5d8

    // Register-file locals -- ONE declaration each, at function scope.
    uint32_t v0;     // state accumulator / scratch
    uint32_t v1;     // compare scratch
    uint32_t key;    // rec[1] of the ScriptCtrlDef_* record the tail selects
    float f1;        // FPU scratch
    float moveTime;  // 401a5ce0 lwc1 f4,396(s1) -- motion time
    float coin;      // 401a5900 mov.s f20,f0 -- iosGetRandom result (callee-saved
                     // on PS2, so its entry value belongs to the caller; every
                     // read here is preceded by that mov)
    bool cc;         // the FPU condition bit the c.olt.s / c.ole.s chains set
    vec4f vf5, vf6;  // the 401a5518/401a551c lqc2 pair

    // 401a54dc/401a54f8 lui at,0xbf35|0x3f35 + ori at,at,0x04f1 -- 0xBF3504F1 / 0x3F3504F1.
    const float kThreshNeg = -0x1.6a09e2p-1f;  // 0xBF3504F1 = -0.70710665f
    const float kThreshPos = 0x1.6a09e2p-1f;   // 0x3F3504F1 =  0.70710665f

    // Set by the arms that branch to the shared store at 401a5da4.
    bool storeNextMotion = false;
    v0 = static_cast<uint32_t>(s1Obj->moveRequest) - 1u;
    if (v0 < 15u) {
        // 401a53d8-401a53e8: v0*4 + T1 (0x4020e920), jr v1 (delay slot 401a53ec is a nop).
        switch (v0) {
        // ---- T1[0] = 0x401a5460  (motion kind 1) ----
        case ::gamecore::kNamazuMoveSwim - 1:
            computeAnimationBlendWeights(reinterpret_cast<uint8_t*>(s1));  // 401a5460 jal 0x401a4510
            v1 = static_cast<uint32_t>(s1Obj->mode);                       // 401a5468
            if (v1 == ::gamecore::kNamazuMoveReturn) {                     // 401a5470 bne v1,2
                s1Obj->nextMotion = chooseMotionFromDirection(s1);         // 401a5478 jal / 401a5484 sw
                break;                                                     // 401a5480
            }
            if (v1 == ::gamecore::kNamazuMoveBrake) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5488/5490/5494
            if (v1 == ::gamecore::kNamazuMoveWatch) {                                  // 401a5498 bne v1,6
                s1Obj->nextMotion = static_cast<uint32_t>(chooseMotionFromSpeed(s1));  // 401a54a0 jal / 401a54ac sw
                break;                                                                 // 401a54a8
            }
            if (v1 == ::gamecore::kNamazuMoveFlee) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a54b0/54b8/54bc
            if (v1 == ::gamecore::kNamazuMoveWallTurn) {
                // ---- alignment test, copy 1 of 5: 0x401a54c8 - 0x401a55c4 ----
                f1 = s1Obj->hitPlane[1];     // 401a54c8
                if (f1 < 0.0f) {             // 401a54d0/54d4
                    cc = (f1 < kThreshNeg);  // 401a54e8
                } else {
                    cc = (kThreshPos < f1);  // 401a5504
                }
                if (cc) {     // 401a5508 bc1t
                    v0 = 0u;  // 401a550c (delay, always)
                } else {
                    vf5 = load(s1Obj->hitPlane);    // 401a5518 lqc2 vf5
                    vf6 = load(s1Obj->forwardDir);  // 401a551c lqc2 vf6
                    f1 = vf5.x * vf6.x + vf5.y * vf6.y + vf5.z * vf6.z;
                    if (f1 < 0.0f) {                       // 401a5540/5544
                        v0 = (f1 < kThreshNeg) ? 1u : 0u;  // 401a5558-5568
                    } else {
                        v0 = (kThreshPos < f1) ? 1u : 0u;  // 401a557c-5588
                    }
                }
                f1 = s1Obj->localHitVec[2];  // 401a5590 (delay, always)
                if (v0 != 0u) {              // 401a558c beq v0,zero
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestFastR
                                      : ::gamecore::kNamazuRequestFastL;  // 401a5598-55a8
                } else {
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestGoR : ::gamecore::kNamazuRequestGoL;  // 401a55b4-55c4
                }
                storeNextMotion = true;
                break;
            }
            if (v1 == ::gamecore::kNamazuMoveWallTurnNear) {
                // ---- alignment test, copy 2 of 5: 0x401a55d0 - 0x401a56cc ----
                f1 = s1Obj->hitPlane[1];     // 401a55d0
                if (f1 < 0.0f) {             // 401a55d8/55dc
                    cc = (f1 < kThreshNeg);  // 401a55f0
                } else {
                    cc = (kThreshPos < f1);  // 401a560c
                }
                if (cc) {     // 401a5610 bc1t
                    v0 = 0u;  // 401a5614
                } else {
                    vf5 = load(s1Obj->hitPlane);                         // 401a5620
                    vf6 = load(s1Obj->forwardDir);                       // 401a5624
                    f1 = vf5.x * vf6.x + vf5.y * vf6.y + vf5.z * vf6.z;  // 401a5628-563c
                    if (f1 < 0.0f) {                                     // 401a5648/564c
                        v0 = (f1 < kThreshNeg) ? 1u : 0u;                // 401a5660-5670
                    } else {
                        v0 = (kThreshPos < f1) ? 1u : 0u;  // 401a5684-5690
                    }
                }
                f1 = s1Obj->localHitVec[2];  // 401a5698
                if (v0 != 0u) {              // 401a5694
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestFastR
                                      : ::gamecore::kNamazuRequestFastL;  // 401a56a0-56b0
                } else {
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestGoR : ::gamecore::kNamazuRequestGoL;  // 401a56bc-56cc
                }
                storeNextMotion = true;
                break;
            }
            if (v1 == ::gamecore::kNamazuMovePlaneRotStart) {
                v0 = ::gamecore::kNamazuRequestGoL;
                storeNextMotion = true;
                break;
            }  // 401a56d0/56d8/56dc
            v0 = ::gamecore::kNamazuRequestGoF;  // 401a56d4 (beql delay)
            storeNextMotion = true;
            break;

        // ---- T1[1] = 0x401a56e0  (motion kind 2) ----
        case ::gamecore::kNamazuMoveReturn - 1:
            updateMovementAccelerations(s1);  // 401a56e0 jal 0x401a41a8
            ::gamecore::AI_UpdateVelocity(0.0f, s1Obj->editWorkInitData->planeRotAngleVelocity, &s1Obj->planeRotVel);
            v1 = static_cast<uint32_t>(s1Obj->mode);  // 401a56fc
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5704/570c/5710
            if (v1 == ::gamecore::kNamazuMoveWatch) {                                  // 401a5718 bne v1,6
                s1Obj->nextMotion = static_cast<uint32_t>(chooseMotionFromSpeed(s1));  // 401a5720 jal / 401a572c sw
                break;                                                                 // 401a5728
            }
            if (v1 == ::gamecore::kNamazuMoveFlee) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5730/5738/573c
            if (v1 == ::gamecore::kNamazuMoveWallTurn) {
                // ---- alignment test, copy 3 of 5: 0x401a5748 - 0x401a5844 ----
                f1 = s1Obj->hitPlane[1];     // 401a5748
                if (f1 < 0.0f) {             // 401a5750/5754
                    cc = (f1 < kThreshNeg);  // 401a5768
                } else {
                    cc = (kThreshPos < f1);  // 401a5784
                }
                if (cc) {     // 401a5788 bc1t
                    v0 = 0u;  // 401a578c
                } else {
                    vf5 = load(s1Obj->hitPlane);                         // 401a5798
                    vf6 = load(s1Obj->forwardDir);                       // 401a579c
                    f1 = vf5.x * vf6.x + vf5.y * vf6.y + vf5.z * vf6.z;  // 401a57a0-57b4
                    if (f1 < 0.0f) {                                     // 401a57c0/57c4
                        v0 = (f1 < kThreshNeg) ? 1u : 0u;                // 401a57d8-57e8
                    } else {
                        v0 = (kThreshPos < f1) ? 1u : 0u;  // 401a57fc-5808
                    }
                }
                f1 = s1Obj->localHitVec[2];  // 401a5810
                if (v0 != 0u) {              // 401a580c
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestFastR
                                      : ::gamecore::kNamazuRequestFastL;  // 401a5818-5828
                } else {
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestGoR : ::gamecore::kNamazuRequestGoL;  // 401a5834-5844
                }
                storeNextMotion = true;
                break;
            }
            break;

        // ---- T1[2] = 0x401a53f0  (motion kind 3) ----
        case ::gamecore::kNamazuMoveRest - 1:
            initMovementFields(s1);                   // 401a53f0 jal 0x401a4358
            v1 = static_cast<uint32_t>(s1Obj->mode);  // 401a53f8
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5400/5408/540c
            if (v1 == ::gamecore::kNamazuMoveFlee) {
                v0 = ::gamecore::kNamazuRequestStop;
                storeNextMotion = true;
                break;
            }  // 401a5410/5418/541c
            break;

        // ---- T1[3] = 0x401a5420  (motion kind 4) ----
        case ::gamecore::kNamazuMoveBrake - 1:
            updateSpeedAndVelocity(s1);               // 401a5420 jal 0x401a4448
            v1 = static_cast<uint32_t>(s1Obj->mode);  // 401a5428
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5430/5438/543c
            if (v1 == ::gamecore::kNamazuMoveFlee) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5440/5448/544c
            if (v1 == ::gamecore::kNamazuMoveRest) {
                v0 = ::gamecore::kNamazuRequestStop;
                storeNextMotion = true;
                break;
            }  // 401a5450/5458/545c
            break;

        // ---- T1[4] = 0x401a5da8  (motion kind 5): straight to the reload, no handler ----
        case 4:
            break;

        // ---- T1[5] = 0x401a5848  (motion kind 6) ----
        case ::gamecore::kNamazuMoveWatch - 1:
            ::kernel::isysGetThisSubThread();                       // 401a5848 (result discarded)
            v1 = static_cast<uint32_t>(chooseMotionFromSpeed(s1));  // 401a5850 jal / 401a5858 daddu v1,v0
            s1Obj->nextMotion = v1;                                 // 401a5864 (delay, always)
            // 401a5860-401a589c: map the returned state onto the secondary field at +0x170.
            // 401a5898 `bne v1,31,0x401a58a4` skips the store entirely for any other value.
            if (v1 == ::gamecore::kNamazuRequestGoL) {
                s1Obj->turnState = ::gamecore::kNamazuTurnGoL;  // 401a586c/58a0
            } else if (v1 == ::gamecore::kNamazuRequestGoR) {
                s1Obj->turnState = ::gamecore::kNamazuTurnGoR;  // 401a5880/58a0
            } else if (v1 == ::gamecore::kNamazuRequestFastL) {
                s1Obj->turnState = ::gamecore::kNamazuTurnFastL;  // 401a5894/58a0
            } else if (v1 == ::gamecore::kNamazuRequestFastR) {
                s1Obj->turnState = ::gamecore::kNamazuTurnFastR;  // 401a589c/58a0
            }
            updateMovementAccelerations(s1);  // 401a58a4 jal 0x401a41a8
            ::gamecore::AI_UpdateVelocity(0.0f, s1Obj->editWorkInitData->planeRotAngleVelocity, &s1Obj->planeRotVel);
            v1 = static_cast<uint32_t>(s1Obj->mode);  // 401a58c0
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a58c8/58d0/58d4
            if (v1 == ::gamecore::kNamazuMoveFlee) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a58d8/58e0/58e4
            break;

        // ---- T1[6] = 0x401a58e8  (motion kind 7) ----
        case ::gamecore::kNamazuMoveFlee - 1:
            if (s1Obj->playerParented != 0) {      // 401a58e8/58ec beql
                coin = ::kernel::iosGetRandom();   // 401a58f4 jal / 401a5900 mov.s f20,f0
                ::kernel::isysGetThisSubThread();  // 401a58fc (result discarded)
                // 401a5904/5908/590c/5910: only when +0x190 < +0x194.
                if (s1Obj->blendRerollPeriod < s1Obj->blendRerollTimer) {
                    if (coin < 0.5f) {                  // 401a5918-5924 (0x3F000000)
                        v0 = ::gamecore::kNamazuTurnL;  // 401a5928 (delay, always)
                    } else if (coin < 1.0f) {           // 401a592c-5938 (0x3F800000)
                        v0 = ::gamecore::kNamazuTurnR;  // 401a5940
                    } else {
                        v0 = ::gamecore::kNamazuTurnNone;  // 401a593c (bc1fl delay)
                    }
                    s1Obj->turnState = v0;                                      // 401a5944
                    reinterpret_cast<uint32_t&>(s1Obj->blendRerollTimer) = 0u;  // 401a5950
                    s1Obj->blendRerollPeriod = 2.0f;                            // 401a5958 (0x40000000)
                }
            } else {
                f1 = s1Obj->playerAIParam.quat[2];                                        // 401a58f0 (beql delay)
                v0 = (0.0f <= f1) ? ::gamecore::kNamazuTurnR : ::gamecore::kNamazuTurnL;  // 401a5964-5970
                s1Obj->turnState = v0;                                                    // 401a5974
            }
            ::gamecore::updateVelocityByState(s1Obj, s1Obj->editWorkInitData->swimTurnAccel, 1.0f);
            f1 = s1Obj->editWorkInitData->swimMotRatioMax;
            s1Obj->speedScale = f1;                                                 // 401a59a8 (delay, always)
            updateMovementState(f1,                                                 // 401a59a4 jal 0x401a3f58
                                s1Obj->turnVel,                                     // 401a5994 lwc1 f13,572(s1)
                                s1,                                                 // 401a5998 a0
                                reinterpret_cast<uintptr_t>(&s1Obj->velocity[0]));  // 401a59a0 a1
            v1 = static_cast<uint32_t>(s1Obj->mode);                                // 401a59ac
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a59b4/59bc/59c0
            if (v1 == ::gamecore::kNamazuMoveWatch) {                                  // 401a59c8 bne v1,6
                s1Obj->nextMotion = static_cast<uint32_t>(chooseMotionFromSpeed(s1));  // 401a59d0 jal / 401a59dc sw
                break;                                                                 // 401a59d8
            }
            if (v1 == ::gamecore::kNamazuMoveWallTurn) {
                // ---- alignment test, copy 4 of 5: 0x401a59e8 - 0x401a5ae4 ----
                f1 = s1Obj->hitPlane[1];     // 401a59e8
                if (f1 < 0.0f) {             // 401a59f0/59f4
                    cc = (f1 < kThreshNeg);  // 401a5a08
                } else {
                    cc = (kThreshPos < f1);  // 401a5a24
                }
                if (cc) {     // 401a5a28 bc1t
                    v0 = 0u;  // 401a5a2c
                } else {
                    vf5 = load(s1Obj->hitPlane);                         // 401a5a38
                    vf6 = load(s1Obj->forwardDir);                       // 401a5a3c
                    f1 = vf5.x * vf6.x + vf5.y * vf6.y + vf5.z * vf6.z;  // 401a5a40-5a54
                    if (f1 < 0.0f) {                                     // 401a5a60/5a64
                        v0 = (f1 < kThreshNeg) ? 1u : 0u;                // 401a5a78-5a88
                    } else {
                        v0 = (kThreshPos < f1) ? 1u : 0u;  // 401a5a9c-5aa8
                    }
                }
                f1 = s1Obj->localHitVec[2];  // 401a5ab0
                if (v0 != 0u) {              // 401a5aac
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestFastR
                                      : ::gamecore::kNamazuRequestFastL;  // 401a5ab8-5ac8
                } else {
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestGoR : ::gamecore::kNamazuRequestGoL;  // 401a5ad4-5ae4
                }
                storeNextMotion = true;
                break;
            }
            if (v1 == ::gamecore::kNamazuMoveWallTurnNear) {
                // ---- alignment test, copy 5 of 5: 0x401a5af0 - 0x401a5bec ----
                f1 = s1Obj->hitPlane[1];     // 401a5af0
                if (f1 < 0.0f) {             // 401a5af8/5afc
                    cc = (f1 < kThreshNeg);  // 401a5b10
                } else {
                    cc = (kThreshPos < f1);  // 401a5b2c
                }
                if (cc) {     // 401a5b30 bc1t
                    v0 = 0u;  // 401a5b34
                } else {
                    vf5 = load(s1Obj->hitPlane);                         // 401a5b40
                    vf6 = load(s1Obj->forwardDir);                       // 401a5b44
                    f1 = vf5.x * vf6.x + vf5.y * vf6.y + vf5.z * vf6.z;  // 401a5b48-5b5c
                    if (f1 < 0.0f) {                                     // 401a5b68/5b6c
                        v0 = (f1 < kThreshNeg) ? 1u : 0u;                // 401a5b80-5b90
                    } else {
                        v0 = (kThreshPos < f1) ? 1u : 0u;  // 401a5ba4-5bb0
                    }
                }
                f1 = s1Obj->localHitVec[2];  // 401a5bb8
                if (v0 != 0u) {              // 401a5bb4
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestFastR
                                      : ::gamecore::kNamazuRequestFastL;  // 401a5bc0-5bd0
                } else {
                    v0 = (0.0f <= f1) ? ::gamecore::kNamazuRequestGoR : ::gamecore::kNamazuRequestGoL;  // 401a5bdc-5bec
                }
                storeNextMotion = true;
                break;
            }
            if (v1 == ::gamecore::kNamazuMovePlaneRotStart) {
                v0 = ::gamecore::kNamazuRequestGoL;
                storeNextMotion = true;
                break;
            }  // 401a5bf0/5bf8/5bfc
            break;

        // ---- T1[7] = 0x401a5c00  (motion kind 8) ----
        case ::gamecore::kNamazuMoveWallTurn - 1:
            ::gamecore::checkAngularAlignmentAndDispatch(reinterpret_cast<void*>(s1));  // 401a5c00 jal 0x401a4928
            v1 = static_cast<uint32_t>(s1Obj->mode);                                    // 401a5c08
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5c10/5c18/5c1c
            break;

        // ---- T1[8] = 0x401a5c20  (motion kind 9) -- same body as T1[7] ----
        case ::gamecore::kNamazuMoveWallTurnNear - 1:
            ::gamecore::checkAngularAlignmentAndDispatch(reinterpret_cast<void*>(s1));  // 401a5c20 jal 0x401a4928
            v1 = static_cast<uint32_t>(s1Obj->mode);                                    // 401a5c28
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5c30/5c38/5c3c
            break;

        // ---- T1[9] = 0x401a5c40  (motion kind 10) ----
        case ::gamecore::kNamazuMovePlaneRotStart - 1:
            updateMovementAccelerations(s1);              // 401a5c40 jal 0x401a41a8
            updateVerticalVelocity(s1,                    // 401a5c48 a0
                                   s1Obj->planeRotState,  // 401a5c4c a1
                                   s1Obj->turnState);     // 401a5c54 a2 (delay)
            v1 = static_cast<uint32_t>(s1Obj->mode);      // 401a5c58
            if (v1 == ::gamecore::kNamazuMoveUpDown) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5c60/5c68/5c6c
            break;

        // ---- T1[10] = 0x401a5cd8  (motion kind 11) ----
        case ::gamecore::kNamazuMovePlaneRotEnd - 1:
            updateMovementAccelerations(s1);             // 401a5cd8 jal 0x401a41a8
            moveTime = s1Obj->moveStateTime;             // 401a5ce0
            if (moveTime <= s1Obj->moveStateDuration) {  // 401a5ce4/5ce8/5cec
                // 401a5cf4-401a5d3c: cubic in f4, with 0x3E2AAAAA and 0x3F000000.
                // Multiply order is exactly as emitted: a*(1/6) then three *t, b*(1/2)
                // then two *t, then (c + a-term) + b-term.
                float fa = s1Obj->planeRotAccelA * 0x1.555554p-3f;  // 0x3E2AAAAA
                float fb = s1Obj->planeRotAccelB * 0.5f;            // 0x3F000000
                fa = fa * moveTime;
                fb = fb * moveTime;  // 401a5d1c/5d20
                fa = fa * moveTime;
                fb = fb * moveTime;                  // 401a5d24/5d28
                fa = fa * moveTime;                  // 401a5d2c
                float fc = s1Obj->planeRotVelStart;  // 401a5d0c
                fc = fc + fa;                        // 401a5d30
                fc = fc + fb;                        // 401a5d34
                s1Obj->planeRotVel = fc;             // 401a5d3c (a0 from 401a5cf0)
            } else {
                ::gamecore::AI_UpdateVelocity(0.0f, s1Obj->editWorkInitData->planeRotAngleVelocity,
                                              &s1Obj->planeRotVel);
            }
            v1 = static_cast<uint32_t>(s1Obj->mode);  // 401a5d50
            if (v1 == ::gamecore::kNamazuMoveSwim) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5d58/5d60/5d64
            break;

        // ---- T1[11] = 0x401a5c70  (motion kind 12) ----
        case ::gamecore::kNamazuMoveUpDown - 1:
            ::gamecore::AI_GetRandomVelocity(s1Obj->editWorkInitData->swimMotRatioMin,  // 401a5c84
                                             s1Obj->editWorkInitData->swimMotRatioMax,  // 401a5c8c
                                             1.0f,                                      // 401a5c7c
                                             s1Obj->editWorkInitData->swimAccelTime,    // 401a5c98
                                             &s1Obj->speedScale,                        // 401a5c90
                                             &s1Obj->speedRerollTimer,                  // 401a5c80
                                             &s1Obj->speedRerollElapsed);               // 401a5c88
            updateMovementState(s1Obj->speedScale,                                      // 401a5ca0 lwc1 f12,0(s0)
                                s1Obj->turnVel,                                         // 401a5cac lwc1 f13,572(s1)
                                s1,                                                     // 401a5c9c a0
                                reinterpret_cast<uintptr_t>(&s1Obj->velocity[0]));      // 401a5ca4 a1
            v1 = static_cast<uint32_t>(s1Obj->mode);                                    // 401a5cb0
            if (v1 == ::gamecore::kNamazuMovePlaneRotEnd) {
                v0 = ::gamecore::kNamazuRequestGoL;
                storeNextMotion = true;
                break;
            }  // 401a5cb8/5cc0/5cc4
            if (v1 == ::gamecore::kNamazuMoveUpDownReverse) {
                v0 = ::gamecore::kNamazuRequestFastL;
                storeNextMotion = true;
                break;
            }  // 401a5cc8/5cd0/5cd4
            break;

        // ---- T1[12] = 0x401a5d68  (motion kind 13) ----
        case ::gamecore::kNamazuMoveUpDownReverse - 1:
            updateMovementAccelerations(s1);          // 401a5d68 jal 0x401a41a8
            v1 = static_cast<uint32_t>(s1Obj->mode);  // 401a5d70
            if (v1 == ::gamecore::kNamazuMoveUpDown) {
                v0 = ::gamecore::kNamazuRequestGoF;
                storeNextMotion = true;
                break;
            }  // 401a5d78/5d80/5d84
            break;

        // ---- T1[13] = 0x401a5d88  (motion kind 14) ----
        case ::gamecore::kNamazuMoveDamage - 1:
            resetMovementAndDamp(s1);              // 401a5d88 jal 0x401a4aa8
            v0 = ::gamecore::kNamazuRequestDeath;  // 401a5d94 (delay)
            storeNextMotion = true;
            break;  // 401a5d90

        // ---- T1[14] = 0x401a5d98  (motion kind 15) ----
        case ::gamecore::kNamazuMoveDead - 1:
            resetMovementStateTimed(s1);           // 401a5d98 jal 0x401a4b80
            v0 = ::gamecore::kNamazuRequestDeath;  // 401a5da0
            storeNextMotion = true;
            break;
        }
    }
    if (storeNextMotion)
        reinterpret_cast<uint32_t&>(s1Obj->nextMotion) = v0;  // 401a5da4 sw v0,364(s1)

    v0 = static_cast<uint32_t>(s1Obj->nextMotion);  // 401a5da8 lw v0,364(s1)
    v0 -= ::gamecore::kNamazuRequestGoF;
    if (v0 >= 7u) {
        return;  // 401a5f28-401a5f3c epilogue
    }
    // 401a5dbc-401a5dcc: v0*4 + T2 (0x4020e960), jr v1 (delay slot 401a5dd0 is a nop).
    // Every arm is `lui/lw` on its record cell, `lw a1,4(v0)`, then a tail `j` to
    // CharaCtrlSetScriptCtrlStatus with a0 = s2 (set before the load, at +4 of each block).
    if (v0 == ::gamecore::kNamazuRequestGoF - ::gamecore::kNamazuRequestGoF) {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRGoF", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5e08 (state 26)
    } else if (v0 == ::gamecore::kNamazuRequestStop - ::gamecore::kNamazuRequestGoF) {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5dd8 (state 27)
    } else if (v0 == ::gamecore::kNamazuRequestGoL - ::gamecore::kNamazuRequestGoF) {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5e38 (state 28)
    } else if (v0 == ::gamecore::kNamazuRequestGoR - ::gamecore::kNamazuRequestGoF) {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5e68 (state 29)
    } else if (v0 == ::gamecore::kNamazuRequestFastL - ::gamecore::kNamazuRequestGoF) {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRFastL", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5e98 (state 30)
    } else if (v0 == ::gamecore::kNamazuRequestFastR - ::gamecore::kNamazuRequestGoF) {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRFastR", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5ec8 (state 31)
    } else {
        key = ::kernel::xff_import::importedRecordField(
            "ScriptCtrlDef_SCRDeath", offsetof(::gamecore::ScriptCtrlDef, statusBit));  // 401a5ef8 (state 32)
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(thisThread), key);
}

// Exact port of runFrameScriptLoop (RETAIL GAMECORE 0x401BA038)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401a5f40 -- waits each frame for SCRGetFirstObj(gcGlobalVar+0x2B0) into +0x40
// UPGRADED: mods -- runFrameScriptLoop is hookable
inline void runFrameScriptLoop(uintptr_t workAddr) {
    AOM_MOD_HOOK(runFrameScriptLoop, workAddr);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workAddr);
    // 0x401a5f44 `lui v0,0x4021` / 0x401a5f60 `addiu s2,v0,-28672` are an R_MIPS_HI16/LO16 pair
    // on sym#449 'gcGlobalVar' (sect=5, symBase=0x40209000), so every `lwc1 f0,400(s2)` here is
    // gcGlobalVar+0x190 = 0x40209190, the per-frame delta.
    const float* const frameDelta = &gcGlobal()->animeDelta;
    for (;;) {
        while (1.0f <= *frameDelta) {  // 401a5f78 / 401a5f9c
            ::nico::scrRunM(1);
        }
        for (;;) {
            const uint64_t player =
                ::gamecore::SCRGetFirstObj(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup));
            work->playerObj = static_cast<std::int32_t>(player);
            if (player != 0)
                break;
            ::gamecore::scrRun();
        }
        uintptr_t obj = ::kernel::isysGetThisSubThread();
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(obj), 0.0f);
        ::gamecore::initCollisionTransformData(reinterpret_cast<void*>(workAddr));
        evaluateCharacterActionState(reinterpret_cast<void*>(workAddr));
        ::gamecore::namazuSelectMoveRequest(work);
        dispatchMovementStateTransition(workAddr, 0);
        updateMotionStateAndScriptCtrl(workAddr);
        ::gamecore::updateEntityPositionWithRotation(reinterpret_cast<void*>(workAddr));
        obj = ::kernel::isysGetThisSubThread();
        ::gamecore::AI_OptFloatFrameSample(static_cast<int32_t>(static_cast<uint32_t>(obj)),
                                           reinterpret_cast<void*>(&work->optimize.active));
        work->prevControlMode = static_cast<uint32_t>(work->controlMode);
        work->moveState = static_cast<uint32_t>(work->moveRequest);
        work->prevMode = static_cast<uint32_t>(work->mode);
        work->prevMotion = static_cast<uint32_t>(work->motion);
        work->moveStateTime = work->moveStateTime + *frameDelta;
        work->blendRerollTimer = work->blendRerollTimer + *frameDelta;
        work->speedRerollElapsed = work->speedRerollElapsed + *frameDelta;
        work->actTime = work->actTime + *frameDelta;
        ::kernel::isysGetThisSubThread();  // jal 0x4001c5d8
        ::nico::scrRunM(1);                // jal 0x40187220
    }  // 401a607c beq zero,zero
}

// Exact port of callTerminateSmallManager (RETAIL GAMECORE 0x401BB030)
// Name invented: not in the binary
// UPGRADED: mods -- callTerminateSmallManager is hookable
inline void callTerminateSmallManager() {
    AOM_MOD_HOOK(callTerminateSmallManager);
    ::gamecore::terminateSmallManager();
}

// Exact port of computeAnimationBlendWeights (RETAIL GAMECORE 0x401B8618), unnamed FUN_401b8618
// Name invented: not in the binary
// UPGRADED: mods -- computeAnimationBlendWeights is hookable
inline void computeAnimationBlendWeights(uint8_t* workBytes) {
    AOM_MOD_HOOK(computeAnimationBlendWeights, workBytes);
    ::gamecore::NamazuWork* const work = reinterpret_cast<::gamecore::NamazuWork*>(workBytes);
    float weight;                             // f2
    if (0.0f <= work->areaAIParam.quat[2]) {  // 401a453c c.ole.s f2,f0
        float v = work->areaAIParam.dirXZDot;
        if (v < 0.0f) {
            v = -v;
        }
        weight = 1.0f - v * 0.5f;
    } else {
        float v = work->areaAIParam.dirXZDot;
        if (v < 0.0f) {
            v = -v;
        }
        weight = v * 0.5f;
    }

    ::gamecore::NamazuEditWorkInitData* aiParam = work->editWorkInitData.get();
    const float span = aiParam->swimYawRatio;
    const float lowWeight = weight * span;            // f21
    const float highWeight = (1.0f - weight) * span;  // f22

    const float timer = ::kernel::iosGetRandom() * 5.0f;  // f23, 401a45d0 lui at,0x40a0
    const float roll = ::kernel::iosGetRandom();          // f20
    ::kernel::isysGetThisSubThread();                     // 401a45e0, result unused

    if (work->blendRerollPeriod < work->blendRerollTimer) {
        int32_t state;
        if (roll < lowWeight) {
            state = 17;
        } else if (roll < lowWeight + highWeight) {
            state = 18;
        } else {
            state = 16;
        }
        work->turnState = state;
        work->blendRerollPeriod = timer;
        reinterpret_cast<uint32_t&>(work->blendRerollTimer) = 0;
    }
    aiParam = work->editWorkInitData.get();

    ::gamecore::updateVelocityByState(work, aiParam->swimTurnAccel,
                                      1.0f);  // 401a4644 jal 0x401a3bd0

    aiParam = work->editWorkInitData.get();
    ::gamecore::AI_GetRandomVelocity(aiParam->swimMotRatioMin, aiParam->swimMotRatioMax, 1.0f, aiParam->swimAccelTime,
                                     &work->speedScale, &work->speedRerollTimer, &work->speedRerollElapsed);

    updateMovementState(work->speedScale,                                // f12
                        work->turnVel,                                   // f13
                        reinterpret_cast<uintptr_t>(workBytes),          // a0
                        reinterpret_cast<uintptr_t>(&work->velocity[0])  // a1
    );
}

// Exact port of AI_CheckDamage_SoundBow (RETAIL GAMECORE 0x4019A028)
// UPGRADED: mods -- AI_CheckDamage_SoundBow is hookable
inline int32_t AI_CheckDamage_SoundBow(uintptr_t unused, uintptr_t target) {
    AOM_MOD_HOOK(AI_CheckDamage_SoundBow, unused, target);
    // Retail 0x4019A030 (and 0x4019A078 / A0D8 / A138): R_MIPS_26 name='GetDamageClass', MANAGER.
    ::manager::DamageClass* damageInfo =
        ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)));
    if (damageInfo == 0) {
        return 0;
    }

    int32_t damageType = static_cast<int32_t>(damageInfo->damageType);
    if (damageType != 3) {  // 3 = bow damage
        return 0;
    }

    int32_t secondaryType = damageInfo->weaponType;
    if (secondaryType == damageType) {  // Both == 3: reject
        return 0;
    }

    return 1;
}

#include "small_manager_globals_struct.h"

inline void aom_coopPickupsPoints();    // link/bridges/coop_pickups.h
inline void aom_skinsWatermelonTick();  // link/bridges/skins_watermelon.h

// Exact port of updateSmallManager (RETAIL GAMECORE 0x401B3C40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A0348 -- four acceptance calls replace the fill-ratio arms; terminate stores +0x13D0 = 1
// UPGRADED: coop -- the extra co-op lizard points join their area's point table before the range searches
// UPGRADED: skins -- the Western Cape watermelon is placed, and its fruit stage held, before the range searches
// UPGRADED: mods -- updateSmallManager is hookable
inline void updateSmallManager(uint32_t param) {
    AOM_MOD_HOOK(updateSmallManager, param);
    SmallManagerGlobals* const mgr = ::kernel::ps2mem::ps2ptr<SmallManagerGlobals>(
        static_cast<std::uint32_t>(cell::gamecore::smallObjPoolA));  // kGcBss+0x17D50

    if (param == 0) {
        if (mgr->active != 0) {
            ::gamecore::terminateSmallManager();
            ::gamecore::smallManagerResetSlots(reinterpret_cast<void*>(mgr), 10, 0);
            ::gamecore::smallManagerResetSlots(reinterpret_cast<uint8_t*>(mgr) + 0x9e0, 20, 1);
            mgr->active = 0;
            mgr->systemLock = 1;
        }
        return;
    }

    void* objData = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param)));
    mgr->active = 1;
    mgr->proximityAccept = 0;
    mgr->proximityLoadDone = 0;
    mgr->proximityGeoDone = 0;

    // 0x401B3CFC..3D14 dsll32/dsll32/dsrl32: the high word is chk(9), the low word chk(10).
    const uint32_t work9 = static_cast<uint32_t>(::gamecore::_gameWorkChk(9));
    const uint32_t work10 = static_cast<uint32_t>(::gamecore::_gameWorkChk(10));
    std::int64_t clockScratch = 0;
    ::kernel::iosGetClock(&clockScratch);
    const std::int64_t second = ::kernel::iosGetClockSecond(&clockScratch);
    if (second != 0) {
        const uint64_t stamp = (static_cast<uint64_t>(work9) << 32) | static_cast<uint64_t>(work10);
        if (stamp != 0) {
            const double elapsed = ::gamecore::difftime(static_cast<long long>(stamp), static_cast<long long>(second));
            // 0x401B3D2C `ld a1,10024(at)`: one 8-byte .rodata double, not a pointer to chase.
            double limit;
            const uint64_t limitBits = tailsResetSecondsLimit();
            std::memcpy(&limit, &limitBits, sizeof(limitBits));
            // `jal dpcmp` then `blez v0`: the soft-double three-way compare is the host's `>`.
            if (elapsed > limit) {
                ::gamecore::tailsFlagsAllClr();
                ::gamecore::_gameWorkSet(9, 0);
                ::gamecore::_gameWorkSet(10, 0);
            }
        }
    }

    const int32_t objDataPs2 = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(objData)));
    ::gamecore::aom_coopPickupsPoints();
    ::gamecore::aom_skinsWatermelonTick();
    ::gamecore::searchObjectsInRangeVU0(reinterpret_cast<int32_t*>(mgr), objDataPs2);
    ::gamecore::searchObjectsInRangeVU0(
        reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::SmallManager*>(mgr) + 1), objDataPs2);

    if (::kernel::iosGetMallocRootPtnRemainSize() > 0x000FFFFF) {
        return;
    }
    checkEntryListAcceptance(reinterpret_cast<uintptr_t>(mgr) + 0x9e0, 0);
    checkEntryListAcceptance(reinterpret_cast<uintptr_t>(mgr), 0);
    checkEntryListAcceptance(reinterpret_cast<uintptr_t>(mgr) + 0x9e0, 1);
    checkEntryListAcceptance(reinterpret_cast<uintptr_t>(mgr), 1);
}

namespace gamecore {
void updateSScriptSystem(void* scriptObj);
}
namespace gamecore {
void execSCRBaseFunc(void* param1, void* funcIdPtr);
}
namespace gamecore {
void PauseGame(int bits);
}

extern uint32_t& g_nowExecEventScriptObj;  // GAMECORE .data 0x4020A3AC (link_globals.cpp)
extern "C" std::int32_t aomcc_loadingCheck_exec(std::uint32_t ps2CodeWord, std::uint32_t param);  // link_bridges.h

namespace gamecore {
extern std::int32_t DldSysUndefSymbol;
}

// Exact port of updateKiteAdvertiseManager (RETAIL GAMECORE 0x401BB010)
// Name invented: not in the binary
// UPGRADED: mods -- updateKiteAdvertiseManager is hookable
//   updateSmallManager on the advertise-demo kite: the word at +8 of the GameObject_KITE_ADVERTISE record.
inline void updateKiteAdvertiseManager() {
    AOM_MOD_HOOK(updateKiteAdvertiseManager);
    const uint32_t kite = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("GameObject_KITE_ADVERTISE"));
    updateSmallManager(::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(kite)->loadedObj);
}

namespace gamecore {
inline void aom_coopEventHintsCheckPlayer2(std::uint32_t scriptObj);  // link/bridges/coop_hints.h
inline void aom_coopEventHintsForPlayer2(std::uint32_t scriptObj);    // link/bridges/coop_hints.h
}

// Exact port of execCallbackLoop (RETAIL GAMECORE 0x401BAD90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6BF8 -- the event scripts run only while 0x4022D9C0 is set, and the small manager follows opflowAdvertiseDemoStat
// UPGRADED: coop -- the hints of the scripts of player 2's area, checked and then run in player 2's context
// UPGRADED: mods -- execCallbackLoop is hookable
//   Main event script execution loop. Runs forever, checking a loading function
//   each iteration, updating the script system, iterating through event scripts
//   that match the current stage area, and executing them.
inline void execCallbackLoop() {
    AOM_MOD_HOOK(execCallbackLoop);
    // s5 and s6 are formed once in the prologue and held for the whole body, which is what these
    // two base pointers model.
    uint32_t* const loadingCheckFunc = &::loadingCheckFunc();
    uint32_t* const loadingCheckParam = &::loadingCheckParam();
    const int32_t* const eventScriptsOn = &eventScriptEnable();
    const int32_t* const advertiseDemoStat = &::opflowAdvertiseDemoStat();  // opflowAdvertiseDemoStat

    uintptr_t scriptObj = ::kernel::isysGetThisSubThread();

    while (true) {
        bool pausedForLoading = false;

        // Check if loading check function is set
        if (*loadingCheckFunc != 0) {
            // Call loading check function repeatedly until it returns non-zero
            while (true) {
                const int32_t result = aomcc_loadingCheck_exec(*loadingCheckFunc, *loadingCheckParam);
                if (result != 0)
                    break;

                if (!pausedForLoading) {
                    pausedForLoading = true;
                    ::gamecore::PauseGame(1);
                }
                ::nico::scrRunM(1);
            }

            if (pausedForLoading) {
                ::gamecore::ReleaseGame(1);
            }
            *loadingCheckFunc = 0;
            *loadingCheckParam = 0;
        }

        ::gamecore::updateSScriptSystem(reinterpret_cast<void*>(scriptObj));

        if (*eventScriptsOn != 0) {  // 0x401BAE3C
            int32_t stageArea = -1;  // addiu s4,zero,-1
            const ::gamecore::SScriptWork* const scriptWork = ::kernel::ps2mem::ps2ptr<::gamecore::SScriptWork>(
                static_cast<std::uint32_t>(::gamecore::getSScriptWork()));
            if (scriptWork->playerObj != 0) {
                const ::gamecore::SScriptWork* const workPtr = ::kernel::ps2mem::ps2ptr<::gamecore::SScriptWork>(
                    static_cast<std::uint32_t>(::gamecore::getSScriptWork()));
                uint32_t posPtr =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(workPtr->playerLayout))
                        ->posPtr.addr;
                stageArea =
                    ::gamecore::GetStageAreaNumberByPos(reinterpret_cast<void*>(static_cast<uintptr_t>(posPtr)));
            }

            ::gamecore::aom_coopEventHintsCheckPlayer2(static_cast<std::uint32_t>(scriptObj));
            // Iterate the event-script group whose head is gcGlobalVar+0x2FC
            uintptr_t node =
                ::kernel::isysGroupForFirst(reinterpret_cast<std::uintptr_t>(&gcGlobal()->eventScriptGroup));
            intptr_t lastScript = 0;
            if (node != 0) {
                do {
                    lastScript =
                        static_cast<intptr_t>(node);  // lw s1,0(s0): folded, the host iterator returns the object
                    intptr_t eventClass = ::gamecore::getEventScriptClass(lastScript);

                    // Check if event script's area matches current area
                    if (stageArea == reinterpret_cast<::gamecore::EventScriptClass*>(eventClass)->stageArea) {
                        g_nowExecEventScriptObj = static_cast<uint32_t>(lastScript);  // sw s1,0(s2)
                        uint32_t funcId = reinterpret_cast<::gamecore::EventScriptClass*>(eventClass)->scriptFunc;
                        ::gamecore::execSCRBaseFunc(reinterpret_cast<void*>(scriptObj),
                                                    reinterpret_cast<void*>(static_cast<uintptr_t>(funcId)));
                        g_nowExecEventScriptObj = 0;  // sw zero,0(s2)
                    }

                    node = ::kernel::isysGroupForNext(node);
                } while (node != 0);
            }

            if (lastScript != 0) {
                ::kernel::isysGroupForExit(static_cast<int32_t>(lastScript));
            }
            ::gamecore::aom_coopEventHintsForPlayer2(static_cast<std::uint32_t>(scriptObj));
        }

        if (*advertiseDemoStat == 1) {
            updateSmallManager(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));  // gcGlobalVar+0x2B4
        } else if (*advertiseDemoStat == 2) {
            if (static_cast<uint32_t>(::gamecore::DldSysUndefSymbol) !=
                ::kernel::xff_import::resolveImport("SH_GameObjectKITE_ADVERTISE"))
                updateKiteAdvertiseManager();
        } else {
            updateSmallManager(static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SScriptWork>(
                                                         static_cast<std::uint32_t>(::gamecore::getSScriptWork()))
                                                         ->playerObj));
        }

        ::nico::scrRunM(1);
    }
}

#include "small_manager.h"  // was ../ -> resolves above src/gamecore, which does not exist

#include "../boss/boss_common.h"      // was ../ -> resolves above src/gamecore, which does not exist
#include "../stage/seamless_stage.h"  // was ../ -> resolves above src/gamecore, which does not exist

#include "../boss/eel.h"  // was ../ -> resolves above src/gamecore, which does not exist
// === end transitional wrapper ===
