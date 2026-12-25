#pragma once
#include "worm_decls.h"
#include "worm_ik_work_struct.h"
#include "../../../manager/motion/motion_ik_struct.h"

namespace gamecore {

// Exact port of nico_calcWormGenealogicalNodeDownHead (RETAIL GAMECORE 0x4022B250)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40207F38 -- worm IK work fields +0x20
// UPGRADED: mods -- nico_calcWormGenealogicalNodeDownHead is hookable
inline void nico_calcWormGenealogicalNodeDownHead(uint8_t* obj) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeDownHead, obj);
    using namespace vu0;

    uint8_t* charaObj = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(obj)));  // Load pointer from offset 0 (lw, 4 bytes)

    // Call 0x001872f0 with s2
    void* aiWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)))));

    WormIKWork* const ikWork =
        reinterpret_cast<WormIKWork*>((reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~0xF);

    // Load global counter pointer
    uint8_t* nodeIndexCell = wormGenealogicalNodeIndex;

    ikWork->reseedNodes = 1;

    // Reset global counter to 0
    *reinterpret_cast<int*>(nodeIndexCell) = 0;

    // Complex quaternion transformation (lines 40207f84-40207fb8)
    // This appears to be a quaternion conjugate-like operation using vmr32 (component rotation)
    const float* v1_quat = ikWork->nodeQuat[0];
    vec4f vf4 = load(v1_quat);  // d8640000  lqc2 vf4,0(v1)

    vec4f vf5 = vmul(vf4, vf4);  // 4be4216a  vmul vf5,vf4,vf4
    vec4f vf6 = vmr32(vf4);      // 4be6233d  vmr32 vf6,vf4
    vec4f vf7 = vmul(vf6, vf4);  // 4be431ea  vmul vf7,vf6,vf4

    vf6.z = vf7.y;          // 4a470181  vaddbc.z.y vf6,vf0,vf7  (vf0.z=0)
    vf6.z = vf6.z - vf7.w;  // 4a473187  vsubbc.z.w vf6,vf6,vf7
    vf6.y = 0.0f - vf5.x;   // 4a850184  vsubbc.y.x vf6,vf0,vf5  (vf0.y=0)
    vf6.y = vf6.y - vf5.z;  // 4a853186  vsubbc.y.z vf6,vf6,vf5
    vf6.x = vf7.x + vf7.z;  // 4b073982  vaddbc.x.z vf6,vf7,vf7

    // vsub.w / vadd.w touch ONLY lane w (earlier misread as whole-vector zero)
    vf6.w = 0.0f;             // 4a2001ac  vsub.w vf6,vf0,vf0
    vf5.w = VF00.w + VF00.w;  // 4a200168  vadd.w vf5,vf0,vf0  (= 2.0)

    vf6.x = vf6.x * vf5.w;  // 4bc5319b  vmulbc.xyz.w vf6,vf6,vf5
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.y = vf6.y + VF00.w;  // 4a803183  vaddbc.y.w vf6,vf6,vf0  (+1.0)

    // Store transformed quaternion to stack
    uint8_t* sp_quat = reinterpret_cast<uint8_t*>(alloca(80));
    store(sp_quat, vf6);  // fba60000  sqc2 vf6,0(sp)

    int8_t v2_flag = ikWork->allSettled;

    if (v2_flag == 0) {
        // Main path: complex transformation chain

        // Call 0x000419e0 with s2
        void* charaClass = reinterpret_cast<void*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj)));

        int v2_counter = *reinterpret_cast<int*>(nodeIndexCell);  // 40207fd8 lw v0,0(s3)

        vec4f v2_data = load(ikWork->node[v2_counter].pos);  // 40208004 lq v0,16(a0)
        uint8_t* a0_src =
            reinterpret_cast<uint8_t*>(ikWork->node[v2_counter + 1].unused_20);  // 40208008 addiu a0,a0,112
        store(ikWork->prevNodePos[v2_counter], v2_data);                         // 4020800c sq v0,3072(v1)

        // Compute bone work pointers
        int t4_counter = *reinterpret_cast<int*>(nodeIndexCell);  // 40208010 lw t4,0(s3)  (counter reloaded)
        int t4_bone_idx = reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex;  // 40208014 lw t3,20(s0)
        int t3_bone_offset = t4_bone_idx << 6;  // * 64          // 40208020 sll t3,t3,6
        uint8_t* t3_bone = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                               reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->matrices)) +
                           t3_bone_offset;
        vec4f v1_bone_data = load(t3_bone + 0x30);  // 40208030 lq v1,48(t3)

        store(ikWork->node[t4_counter].pos, v1_bone_data);  // 4020803c sq v1,16(v0)  (jal delay slot)

        wormNodeGroundSlide(a0_src, obj, charaObj, reinterpret_cast<uint8_t*>(ikWork),
                            reinterpret_cast<uint8_t*>(ikWork), static_cast<std::uint8_t*>(charaClass), 1);

        // Compute direction vector: normalize(pos1 - pos2)
        uint8_t* sp_dir = sp_quat + 0x10;                     // 40208044 addiu a1,sp,16
        int v1_idx = *reinterpret_cast<int*>(nodeIndexCell);  // 40208040 lw v1,0(s3)

        vec4f vf5_pos1 = load(ikWork->node[v1_idx].pos);
        vec4f vf6_pos2 = load(ikWork->node[v1_idx + 1].pos);
        vf5_pos1 = vsub(vf5_pos1, vf6_pos2);
        store(sp_dir, vf5_pos1);

        // Normalize direction vector (lines 40208070-40208090)
        vec4f vf5_dir = load(sp_dir);            // d8a50000  lqc2 vf5,0(a1)
        vec4f vf7_len = vmul(vf5_dir, vf5_dir);  // 4bc529ea  vmul vf7,vf5,vf5

        vec4f acc_x = vmulabc_x(VF00, vf7_len);     // 4a2701bc  vmulabc.x ACC,vf0,vf7
        acc_x = vmaddabc_y(acc_x, VF00, vf7_len);   // 4a2700bd  vmaddabc.y ACC,vf0,vf7
        vf7_len = vmaddbc_z(acc_x, VF00, vf7_len);  // 4a2701ca  vmaddbc.z vf7,vf0,vf7

        float Q_dir = vrsqrt(VF00.w, vf7_len.w);  // 4be703be  vrsqrt Q,vf0w,vf7w
        vf5_dir = vmulq(vf5_dir, Q_dir);          // 4bc0295c  vmulq vf5,vf5,Q
        store(sp_dir, vf5_dir);                   // f8a50000  sqc2 vf5,0(a1)

        // Build quaternion-to-matrix
        int a4_bone = reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex << 4;
        uint8_t* a0_quat = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                               reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats)) +
                           a4_bone;
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(a0_quat), reinterpret_cast<const float*>(sp_dir),
                                           reinterpret_cast<const float*>(sp_quat));

        // Call another transform function
        int32_t a0_work = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->matrices);
        int32_t a1_work = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->quats);
        int32_t a2_work = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->skeleton);
        int32_t a3_work = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats);
        int32_t t0_work = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->rootTrans);
        int32_t t1_work = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->scale);
        ::manager::GetMotionMatrix(a0_work, a1_work, a2_work, a3_work,
                                   ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(t0_work)),
                                   ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(t1_work)));

        // Copy bone transform to result buffer
        int a4_ctr = *reinterpret_cast<int*>(nodeIndexCell);

        int v2_bone_off = reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex << 4;
        uint8_t* v2_bone_mat = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                   reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats)) +
                               v2_bone_off;
        vec4f v1_transform = load(v2_bone_mat);
        store(ikWork->nodeQuat[a4_ctr], v1_transform);

        // Normalize final quaternion result (lines 402080fc-4020811c)
        float* v2_final = ikWork->nodeQuat[a4_ctr];
        vec4f vf14_final = load(v2_final);                // d84e0000  lqc2 vf14,0(v0)
        vec4f vf15_final = vmul(vf14_final, vf14_final);  // 4bee73ea  vmul vf15,vf14,vf14
        vf15_final.x = vf15_final.x + vf15_final.y;       // 4b0f7bc1  vaddbc.x.y vf15,vf15,vf15
        vf15_final.x = vf15_final.x + vf15_final.z;       // 4b0f7bc2  vaddbc.x.z vf15,vf15,vf15
        vf15_final.x = vf15_final.x + vf15_final.w;       // 4b0f7bc3  vaddbc.x.w vf15,vf15,vf15

        float Q_final = vrsqrt(VF00.w, vf15_final.x);  // 4a6f03be  vrsqrt Q,vf0w,vf15x
        vf15_final = vmulq(vf14_final, Q_final);       // 4be073dc  vmulq vf15,vf14,Q
        store(v2_final, vf15_final);                   // f84f0000  sqc2 vf15,0(v0)

        // Increment and reset counter
        int v1_ctr = *reinterpret_cast<int*>(nodeIndexCell);
        v1_ctr++;
        *reinterpret_cast<int*>(nodeIndexCell) = v1_ctr;

        *reinterpret_cast<int*>(wormDownHeadClearedWord) = 0;

    } else {
        // Alternative path: call nico_calcWormGenealogicalNodeHeadBase and increment counter
        nico_calcWormGenealogicalNodeHeadBase(obj);

        int v2_ctr = *reinterpret_cast<int*>(nodeIndexCell);
        v2_ctr++;
        *reinterpret_cast<int*>(nodeIndexCell) = v2_ctr;
    }
}

// Exact port of nico_calcWormGenealogicalNodeDownNext (RETAIL GAMECORE 0x4022B480)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208168 -- worm IK work fields +0x20; the spline call's new axis argument is 0
// UPGRADED: mods -- nico_calcWormGenealogicalNodeDownNext is hookable
inline void nico_calcWormGenealogicalNodeDownNext(uint8_t* obj) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeDownNext, obj);
    using namespace vu0;

    uint8_t* charaObj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(obj)));
    void* aiWork = GetSCRCharaAIWorkPtr(charaObj);  // 4022b49c
    WormIKWork* const ikWork =
        reinterpret_cast<WormIKWork*>((reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~0xF);
    void* charaClass =
        reinterpret_cast<void*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj)));  // 4022b4b0

    uint8_t* s0_ptr = wormGenealogicalNodeIndex;
    int nodeIdx = *reinterpret_cast<int*>(s0_ptr);
    const int8_t allSettled = ikWork->allSettled;

    if (allSettled == 0) {
        wormNodeGroundSlide(reinterpret_cast<uint8_t*>(ikWork->node[nodeIdx + 1].unused_20), obj, charaObj,
                            reinterpret_cast<uint8_t*>(ikWork), reinterpret_cast<uint8_t*>(ikWork),
                            static_cast<std::uint8_t*>(charaClass), 0);  // 4022b4fc

        // 4022b504-4022b550: t1 strides 80 bytes per node, t0 16.
        uint8_t* bonePos = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                               reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->matrices)) +
                           (reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex << 6) + 0x30;
        WormIKNode* t1_base = &ikWork->node[nodeIdx];
        uint8_t* splinePrevQuat = reinterpret_cast<uint8_t*>(ikWork->nodeQuat[nodeIdx - 1]);
        const float limit = t1_base->limit;
        interpSplinePosition(reinterpret_cast<uint8_t*>(t1_base->pos), obj, reinterpret_cast<uint8_t*>(t1_base[-1].pos),
                             bonePos, splinePrevQuat, reinterpret_cast<uint8_t*>(t1_base[1].pos), limit,
                             nullptr);  // 4022b54c, t2 = 0 (4022b534)

        // 4022b554-4022b5dc: node quaternion = bone quaternion * (block+0xA10), renormalised.
        const float* prevNodeQuat = ikWork->nodeQuat[nodeIdx - 1];
        uint8_t* boneQuat = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats)) +
                            (reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex << 4);
        float* v1_store = ikWork->nodeQuat[nodeIdx];
        store(v1_store, vu0::quat_mul(load(boneQuat), load(prevNodeQuat)));
        {
            const vec4f q = load(v1_store);
            store(v1_store, vmulq(q, vrsqrt(VF00.w, dot4(q, q))));
        }
        *reinterpret_cast<int*>(s0_ptr) = *reinterpret_cast<int*>(s0_ptr) + 1;
    } else {
        nico_calcWormGenealogicalNodeNextBase(obj);  // 4022b5f0, a0 = s1 = obj (4022b4ec, before the branch)
        *reinterpret_cast<int*>(s0_ptr) = *reinterpret_cast<int*>(s0_ptr) + 1;
    }
}

// Exact port of getWormIKWork (RETAIL GAMECORE 0x4022B620)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208308 -- character work offsets
// UPGRADED: mods -- getWormIKWork is hookable
inline uint32_t getWormIKWork(void* obj) {
    AOM_MOD_HOOK(getWormIKWork, obj);
    int32_t aiWorkAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(obj)));
    return (aiWorkAddr + kWormIKWorkOffset + 3U) & 0xfffffff0;
}

// Exact port of setWormIKBoundDynamics (RETAIL GAMECORE 0x4022B648)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208330 -- worm IK work fields +0x1280..+0x1288 (preview +0x1260..)
// UPGRADED: mods -- setWormIKBoundDynamics is hookable
// UNRECOVERABLE: int/float parameter ORDER (independent PS2 EABI pools).  CHOICE: the three
// values first, work last, as the previous signature had it; no in-tree call site constrains it.
inline void setWormIKBoundDynamics(float value1, float value2, float value3, int wormIKWork) {
    AOM_MOD_HOOK(setWormIKBoundDynamics, value1, value2, value3, wormIKWork);
    WormIKWork* const work = ::kernel::ps2mem::ps2ptr<WormIKWork>(static_cast<std::uint32_t>(wormIKWork));
    work->boundDynamics[2] = value3;
    work->boundDynamics[0] = value1;
    work->boundDynamics[1] = value2;
}

// Exact port of setWormIKNodeLimit (PREVIEW GAMECORE 0x40208340).  Retail 0x4022B658 is
// UPGRADED: mods -- setWormIKNodeLimit is hookable
// UNRECOVERABLE: int/float parameter ORDER (independent PS2 EABI pools).  CHOICE: value first,
// work last, as the two siblings above have it; no in-tree call site constrains it, and the
// only declaration that spells the other order cannot bind (C linkage, block scope, dead file).
inline void setWormIKNodeLimit(float limit, int wormIKWork) {
    AOM_MOD_HOOK(setWormIKNodeLimit, limit, wormIKWork);
    WormIKWork* const work = ::kernel::ps2mem::ps2ptr<WormIKWork>(static_cast<std::uint32_t>(wormIKWork));
    for (int i = 31; i >= 0; i--) {
        work->node[i].limit = limit;
    }
}

// Exact port of setWormIKBankInterpSec (RETAIL GAMECORE 0x4022B688)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208370 -- worm IK work field +0x128C (preview +0x126C)
// UPGRADED: mods -- setWormIKBankInterpSec is hookable
// UNRECOVERABLE: int/float parameter ORDER.  CHOICE: value first, as before.
inline void setWormIKBankInterpSec(float interpSec, int wormIKWork) {
    AOM_MOD_HOOK(setWormIKBankInterpSec, interpSec, wormIKWork);
    ::kernel::ps2mem::ps2ptr<WormIKWork>(static_cast<std::uint32_t>(wormIKWork))->bankInterpSec = interpSec;
}

// Exact port of nico_restartWormGenealogicalNodeFromDemo (RETAIL GAMECORE 0x4022B6D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402083A8 -- worm IK work flag byte +0x1298 (preview +0x1278)
// UPGRADED: mods -- nico_restartWormGenealogicalNodeFromDemo is hookable
inline void nico_restartWormGenealogicalNodeFromDemo(uint32_t* params) {
    AOM_MOD_HOOK(nico_restartWormGenealogicalNodeFromDemo, params);
    auto aiWorkAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(*params))))));
    ::kernel::ps2mem::ps2ptr<WormIKWork>((aiWorkAddr + kWormIKWorkOffset + 3U) & 0xfffffff0U)->nodesSeeded = 0;
}

// Exact port of nico_calcWormGenealogicalNodeDownTail (RETAIL GAMECORE 0x4022B868)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208538 -- worm IK work fields +0x20
// UPGRADED: mods -- nico_calcWormGenealogicalNodeDownTail is hookable
inline void nico_calcWormGenealogicalNodeDownTail(uint8_t* params) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeDownTail, params);
    void* aiWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(params)));
    WormIKWork* const work = reinterpret_cast<WormIKWork*>(
        (reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~static_cast<uintptr_t>(0xF));

    nico_calcWormGenealogicalNodeTailBase(params);  // 4022b88c

    const int32_t count = work->segmentCount;
    bool allSet = true;
    if (1 < count - 2) {
        int32_t n = count - 3;
        const int8_t* flag = &work->nodeSettled[1];  // 4022b8b0
        do {
            if (*flag++ == 0) {
                allSet = false;
            }
        } while (--n != 0);
    }
    if (allSet) {
        work->allSettled = 1;
    }
}
// Exact port of nico_calcWormGenealogicalNodeDownNextLast (PREVIEW GAMECORE 0x402085C0).
// UPGRADED: mods -- nico_calcWormGenealogicalNodeDownNextLast is hookable
inline void nico_calcWormGenealogicalNodeDownNextLast(uint8_t* obj) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeDownNextLast, obj);
    nico_calcWormGenealogicalNodeDownNext(obj);
}

}  // namespace gamecore
