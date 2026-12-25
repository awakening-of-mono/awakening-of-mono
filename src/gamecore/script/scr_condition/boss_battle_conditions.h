#pragma once
#include "script_conditions_path_decls.h"
#include <cstdint>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/memory/ps2_memory.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../../player/weapon/arrow_node_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"

namespace kernel {
float iosGetCosf(float rad);
}
namespace manager {
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
}
extern int getGameClearCnt();  // defined at global scope (save/save_data.h callers)

namespace gamecore {

// Exact port of SCRConditionCheckGameClearCnt (RETAIL GAMECORE 0x40220908)
// UPGRADED: mods -- SCRConditionCheckGameClearCnt is hookable
//   Checks if game clear count >= threshold.
//   jal 0x00115548 -> getGameClearCnt at 0x40115548
//   return (clearCnt < threshold) XOR 1, which is (clearCnt >= threshold)
inline int SCRConditionCheckGameClearCnt(void* selfObj, int threshold) {
    AOM_MOD_HOOK(SCRConditionCheckGameClearCnt, selfObj, threshold);
    int clearCnt = ::getGameClearCnt();
    return (clearCnt >= threshold) ? 1 : 0;
}

void setSCRAttainRange(uint64_t pathWorkAddr, uint32_t* rangeRef);
void setAttainRangeStruct(int pathWork, uint64_t* attainRange);

// Exact port of SCRConditionAttainRange (RETAIL GAMECORE 0x40220AD0).
// UPGRADED: mods -- SCRConditionAttainRange is hookable
inline int SCRConditionAttainRange(void* obj, void* unreadA1, void* unreadA2, void* unreadA3, int rangeParam) {
    AOM_MOD_HOOK(SCRConditionAttainRange, obj, unreadA1, unreadA2, unreadA3, rangeParam);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);  // Get entity from script obj

    uint64_t rangeData[4];  // sp+0x00 .. sp+0x18 -- four `sd`, 32 bytes

    void* entity = ::gamecore::getSCRDataCtrlWork(obj);

    // 40220af8-40220b1c: four ld/sd pairs, entity+0x3E0/0x3E8/0x3F0/0x3F8 -> sp+0/8/16/24.
    const uint64_t* entityData = reinterpret_cast<const uint64_t*>(entity);
    rangeData[0] = entityData[0x3e0 / 8];
    rangeData[1] = entityData[0x3e8 / 8];
    rangeData[2] = entityData[0x3f0 / 8];
    rangeData[3] = entityData[0x3f8 / 8];

    setSCRAttainRange(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entity)),
                      ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(rangeParam)));

    const int32_t objId = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    const ::manager::LayoutClass* objInfo =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    const ::manager::CharacterClass* objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    const uint8_t* const entityBytes = reinterpret_cast<const uint8_t*>(entity);
    int attainResult = ::chkAttainExecLayout(entityBytes, entityBytes + 0x60, objInfo, objData);

    setAttainRangeStruct(static_cast<int>(reinterpret_cast<uintptr_t>(entity)), rangeData);

    return ((attainResult ^ ::gamecore::kAttainExecInside) == 0) ? 1 : 0;
}

extern int DldSysUndefSymbol;

// Exact port of SCRConditionNaragaBodyRot (RETAIL GAMECORE 0x4016BF20)
// UPGRADED: mods -- SCRConditionNaragaBodyRot is hookable
inline int32_t SCRConditionNaragaBodyRot(uint8_t* obj, const uint32_t* nodeRef) {
    AOM_MOD_HOOK(SCRConditionNaragaBodyRot, obj, nodeRef);
    using namespace vu0;

    // 4016c204..4016c220 -- dot over x,y,z in the accumulator's order.  The qmfc2/mtc1 pair at
    // 4016c220/4016c224 moves the X lane's bits into an FPR; it is not a conversion.

    uint32_t nodesU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeRef));  // 4016bf5c
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            nodesU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t nodes = static_cast<int32_t>(nodesU);  // s6, the node-ref array
    uint32_t nodeCountU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeRef));  // 4016bfbc..4016bfec
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            nodeCountU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    const int32_t nodeCount = static_cast<int32_t>(nodeCountU);  // s4

    // 4016bff4 / 4016c008: `mtc1` feeds f12 the exact words 0x40278D36 and 0x3F490FDA, i.e.
    // 150 and 45 degrees in radians.
    const float cosWide = ::kernel::iosGetCosf(0x1.4f1a6cp+1f);
    const float cosNarrow = ::kernel::iosGetCosf(0x1.921fb4p-1f);

    alignas(16) float refDir[4];   // sp+0
    alignas(16) float quat[4];     // sp+16  (s7, and s3 in both loops)
    alignas(16) float pos[4];      // sp+32  -- written by the callee, never read
    alignas(16) float nodeDir[4];  // sp+48  (s0)

    // 4016c01c..4016c0a0 -- node 0 fixes the reference direction.
    {
        const uint32_t* nodeRefCursor = ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(nodes));
        uint32_t rec = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeRefCursor));  // 4016c01c
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        const int32_t nodeId = ::kernel::ps2mem::ps2ptr<const ::manager::SkelFocusDef>(rec)->focusNode;  // 4016c084
        ::manager::GetMotionNodeQuaternionPos(quat, pos, obj, nodeId, 1);                                // 4016c09c
        {
            const vec4f vq = load(quat);     // 4016c0a4
            const vec4f sq = vmul(vq, vq);   // 4016c0a8  (x*x, y*y, z*z, w*w)
            vec4f rot = vmr32(vq);           // 4016c0ac  (y, z, w, x)
            const vec4f p1 = vmul(rot, vq);  // 4016c0b0
            rot = vmr32(rot);                // 4016c0b4  (z, w, x, y)
            const vec4f p2 = vmul(rot, vq);  // 4016c0b8

            vec4f dir = rot;          // vf6 is rewritten lane by lane below
            dir.z = VF00.z - sq.x;    // 4016c0bc
            dir.z = dir.z - sq.y;     // 4016c0c0
            dir.y = p1.y + p1.w;      // 4016c0c4
            dir.x = p2.x - p2.y;      // 4016c0c8
            dir.w = VF00.w - VF00.w;  // 4016c0cc -> 0.0f
            vec4f two = sq;
            two.w = VF00.w + VF00.w;       // 4016c0d0 -> 2.0f
            dir = vmulbc_xyz_w(dir, two);  // 4016c0d4
            dir.z = dir.z + VF00.w;        // 4016c0d8 -> +1.0f

            store(refDir, dir);                                    // 4016c0dc
            refDir[1] = 0.0f;                                      // 4016c0e0 sw zero,4(sp)
            const vec4f f = load(refDir);                          // 4016c0e4
            const float len2 = f.x * f.x + f.y * f.y + f.z * f.z;  // 4016c0e8..4016c0f4
            const float rq = vrsqrt(VF00.w, len2);                 // 4016c0f8
            refDir[0] = f.x * rq;                                  // 4016c100 vmulq.xyz -- the W lane survives
            refDir[1] = f.y * rq;
            refDir[2] = f.z * rq;  // 4016c104
        }
    }

    if (!(1 < nodeCount))
        return 0;  // 4016c10c/4016c110

    int32_t i = 1;  // s2
    const uint32_t* nodeRefCursor =
        &::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(nodes))[i];  // 4016c124

    // 4016c12c..4016c38c -- PHASE 1: advance until a node points more than 150 degrees away from
    // node 0.  The `addiu s1,s1,4` at 4016c230 is a bc1f delay slot, so it runs on both paths,
    // as do the increment and bound test that follow on each side of the branch.
    for (;;) {
        uint32_t rec = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeRefCursor));  // 4016c12c
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        const int32_t nodeId = ::kernel::ps2mem::ps2ptr<const ::manager::SkelFocusDef>(rec)->focusNode;  // 4016c184
        ::manager::GetMotionNodeQuaternionPos(quat, pos, obj, nodeId, 1);                                // 4016c198
        {
            const vec4f vq = load(quat);
            const vec4f sq = vmul(vq, vq);
            vec4f rot = vmr32(vq);
            const vec4f p1 = vmul(rot, vq);
            rot = vmr32(rot);
            const vec4f p2 = vmul(rot, vq);

            vec4f dir = rot;
            dir.z = VF00.z - sq.x;
            dir.z = dir.z - sq.y;
            dir.y = p1.y + p1.w;
            dir.x = p2.x - p2.y;
            dir.w = VF00.w - VF00.w;
            vec4f two = sq;
            two.w = VF00.w + VF00.w;
            dir = vmulbc_xyz_w(dir, two);
            dir.z = dir.z + VF00.w;

            store(nodeDir, dir);
            nodeDir[1] = 0.0f;
            const vec4f f = load(nodeDir);
            const float len2 = f.x * f.x + f.y * f.y + f.z * f.z;
            const float rq = vrsqrt(VF00.w, len2);
            nodeDir[0] = f.x * rq;
            nodeDir[1] = f.y * rq;
            nodeDir[2] = f.z * rq;
        }
        const bool past =
            (((nodeDir[0] * refDir[0] + nodeDir[1] * refDir[1]) + nodeDir[2] * refDir[2]) < cosWide);  // 4016c228
        ++nodeRefCursor;                                                                               // 4016c230
        ++i;  // 4016c234 / 4016c380
        if (!(i < nodeCount))
            return 0;  // 4016c23c / 4016c388
        if (past)
            break;  // 4016c22c fell through
    }

    // 4016c244..4016c378 -- PHASE 2: from there on the first node back inside 45 degrees answers
    // 1.  s1 is re-derived at 4016c24c because 4016c260 overwrites s6 with the sentinel's base.
    nodeRefCursor =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(nodes) + static_cast<uint32_t>(i) * 4u);
    for (;;) {
        uint32_t rec = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeRefCursor));  // 4016c264
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        const int32_t nodeId = ::kernel::ps2mem::ps2ptr<const ::manager::SkelFocusDef>(rec)->focusNode;  // 4016c2b4
        ::manager::GetMotionNodeQuaternionPos(quat, pos, obj, nodeId, 1);                                // 4016c2c8
        {
            const vec4f vq = load(quat);
            const vec4f sq = vmul(vq, vq);
            vec4f rot = vmr32(vq);
            const vec4f p1 = vmul(rot, vq);
            rot = vmr32(rot);
            const vec4f p2 = vmul(rot, vq);

            vec4f dir = rot;
            dir.z = VF00.z - sq.x;
            dir.z = dir.z - sq.y;
            dir.y = p1.y + p1.w;
            dir.x = p2.x - p2.y;
            dir.w = VF00.w - VF00.w;
            vec4f two = sq;
            two.w = VF00.w + VF00.w;
            dir = vmulbc_xyz_w(dir, two);
            dir.z = dir.z + VF00.w;

            store(nodeDir, dir);
            nodeDir[1] = 0.0f;
            const vec4f f = load(nodeDir);
            const float len2 = f.x * f.x + f.y * f.y + f.z * f.z;
            const float rq = vrsqrt(VF00.w, len2);
            nodeDir[0] = f.x * rq;
            nodeDir[1] = f.y * rq;
            nodeDir[2] = f.z * rq;
        }
        const bool inside =
            (cosNarrow < ((nodeDir[0] * refDir[0] + nodeDir[1] * refDir[1]) + nodeDir[2] * refDir[2]));  // 4016c358
        ++i;                                                                                             // 4016c35c
        ++nodeRefCursor;                                                                                 // 4016c368
        if (inside)
            return 1;  // 4016c364 -> 4016c078
        if (!(i < nodeCount))
            return 0;  // 4016c36c / 4016c374
    }
}

// Forward declaration for getBossWeakLifeRatio
extern float getBossWeakLifeRatio(int32_t bossId, uint64_t weakPointId);

// Exact port of SCRConditionPoseidonAngryCountChack (RETAIL GAMECORE 0x40193440):
// UPGRADED: mods -- SCRConditionPoseidonAngryCountChack is hookable
// RETAIL-ONLY: not present in preview build
inline int SCRConditionPoseidonAngryCountChack(void* ctx, int32_t threshold) {
    AOM_MOD_HOOK(SCRConditionPoseidonAngryCountChack, ctx, threshold);
    int32_t angryCount = static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(ctx))->angryCount;
    return (angryCount < threshold) ? 1 : 0;
}

// Exact port of SCRConditionMinoCTargetWallChangeChack (RETAIL GAMECORE 0x4016A108):
// UPGRADED: mods -- SCRConditionMinoCTargetWallChangeChack is hookable
// Assembly: call GetSCRCharaAIWorkPtr, lw v0,16888(v0)
// RETAIL-ONLY: not present in preview build
inline int SCRConditionMinoCTargetWallChangeChack(void* ctx) {
    AOM_MOD_HOOK(SCRConditionMinoCTargetWallChangeChack, ctx);
    return static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(ctx))->targetWallChange;
}

// Exact port of SCRConditionMinoCAtkWallEx (RETAIL GAMECORE 0x4016A128):
// UPGRADED: mods -- SCRConditionMinoCAtkWallEx is hookable
// Assembly: call GetSCRCharaAIWorkPtr, lw v0,16900(v0)
// RETAIL-ONLY: not present in preview build
inline int SCRConditionMinoCAtkWallEx(void* ctx) {
    AOM_MOD_HOOK(SCRConditionMinoCAtkWallEx, ctx);
    return static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(ctx))->atkWallEx;
}

// Exact port of SCRConditionMinoCAtkCountChack (RETAIL GAMECORE 0x4016A1B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161B30 -- SCRFuncMinoCAtkCountChack renamed; count at +0x41E8 (preview +0x41AC)
// UPGRADED: mods -- SCRConditionMinoCAtkCountChack is hookable
inline int SCRConditionMinoCAtkCountChack(void* ctx, int32_t threshold) {
    AOM_MOD_HOOK(SCRConditionMinoCAtkCountChack, ctx, threshold);
    int32_t atkCount = static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(ctx))->atkCount;
    return (threshold < atkCount) ? 1 : 0;
}

// Exact port of SCRConditionKnightGetStandKeyFlag (RETAIL GAMECORE 0x40161978).
// UPGRADED: mods -- SCRConditionKnightGetStandKeyFlag is hookable
inline int32_t SCRConditionKnightGetStandKeyFlag(int32_t scriptVM) {
    AOM_MOD_HOOK(SCRConditionKnightGetStandKeyFlag, scriptVM);
    void* aiWork =
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVM)));

    return static_cast<int32_t>(static_cast<::gamecore::KnightWork*>(aiWork)->keyFlags) & ::gamecore::kKnightKeyStand;
}

// Exact port of SCRConditionMinoCWallCaseFlagChack (RETAIL GAMECORE 0x4016A240):
// UPGRADED: mods -- SCRConditionMinoCWallCaseFlagChack is hookable
// Assembly: call GetSCRCharaAIWorkPtr, lw v0,16880(v0)
// RETAIL-ONLY: not present in preview build
inline int SCRConditionMinoCWallCaseFlagChack(void* ctx) {
    AOM_MOD_HOOK(SCRConditionMinoCWallCaseFlagChack, ctx);
    return static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(ctx))->wallCaseFlag;
}

// Exact port of SCRConditionPoseidonDamageCoreTime (RETAIL GAMECORE 0x40193470):

// Exact port of SCRConditionPoseidonDamageCoreTimeMain (RETAIL GAMECORE 0x401934F8):

// Exact port of SCRConditionUnageBossNotParentTime (RETAIL GAMECORE 0x401CD590):
// UPGRADED: mods -- SCRConditionUnageBossNotParentTime is hookable
// Assembly: call GetSCRCharaAIWorkPtr, lwc1 f0,23344(v0), c.olt.s f20,f0
// RETAIL-ONLY: not present in preview build
inline int SCRConditionUnageBossNotParentTime(void* ctx, float threshold) {
    AOM_MOD_HOOK(SCRConditionUnageBossNotParentTime, ctx, threshold);
    float notParentTime = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(ctx))->bossNotParentTime;
    return (threshold < notParentTime) ? 1 : 0;
}

extern float getBossWeakCurDamage(int32_t bossId, uint64_t weakPointId);

// Exact port of getArrowObjParent (RETAIL GAMECORE 0x401349F0)
// UPGRADED: mods -- getArrowObjParent is hookable
inline int32_t getArrowObjParent(void* parentObj) {
    AOM_MOD_HOOK(getArrowObjParent, parentObj);
    // sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x62D4.
    int32_t head = reinterpret_cast<int32_t&>(arrowActiveHead());  // 401349fc
    const int32_t parent = static_cast<int32_t>(reinterpret_cast<uintptr_t>(parentObj));
    int32_t count = 0;  // 40134a04 s2

    if (head == 0) {  // 40134a1c
        return count;
    }

    do {
        ::gamecore::ArrowNode* const node =
            ::kernel::ps2mem::ps2ptr<::gamecore::ArrowNode>(static_cast<uint32_t>(head));
        // 40134a2c/30: a0 = *(head + 0x94); 40134a34 (delay) s1 = *(head + 0xC0).
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(node->layoutObj))));
        const int32_t next = static_cast<int32_t>(node->next.addr);

        // 40134a38/3c: guard on *(layout + 0x124); 40134a40 is that beq's delay
        // slot and always runs, so a0 = layout + 0xC0 on both paths.
        if (layout->hasGeometryPointer != 0) {
            const int32_t geom = ::manager::GetGeometryPointerObject(&layout->geometryPointer);  // 40134a44
            if (geom == parent) {                                                                // 40134a4c
                // 40134a54: signed half-word.  s5 = 2 (40134a24), s4 = 5 (40134a28).
                const int16_t state = node->state;
                if (state == kArrowStateStuck || state == kArrowStateHarpoonStuck) {  // 40134a58 / 40134a60
                    ++count;                                                          // 40134a5c / 40134a68
                }
            }
        }
        head = next;  // 40134a50/64/6c
    } while (head != 0);  // 40134a70

    return count;  // 40134a78
}

// Exact port of SCRConditionArrowParentOverNum (RETAIL GAMECORE 0x40220980)
// UPGRADED: mods -- SCRConditionArrowParentOverNum is hookable
inline int SCRConditionArrowParentOverNum(void* obj, int32_t threshold) {
    AOM_MOD_HOOK(SCRConditionArrowParentOverNum, obj, threshold);
    int32_t count = getArrowObjParent(obj);
    return (count >= threshold) ? 1 : 0;
}

inline std::int32_t _gameWorkChk(int index);
// Exact port of SCRConditionOverGameWork (RETAIL GAMECORE 0x40220950)
// UPGRADED: mods -- SCRConditionOverGameWork is hookable
inline int SCRConditionOverGameWork(int32_t index, int32_t threshold) {
    AOM_MOD_HOOK(SCRConditionOverGameWork, index, threshold);
    int32_t value = static_cast<int32_t>(_gameWorkChk(index));
    return (value >= threshold) ? 1 : 0;
}

// Exact port of SCRConditionPlayerLessGlobalY (RETAIL GAMECORE 0x4021E670):
// UPGRADED: mods -- SCRConditionPlayerLessGlobalY is hookable
inline int SCRConditionPlayerLessGlobalY(void* ctx, float threshold) {
    AOM_MOD_HOOK(SCRConditionPlayerLessGlobalY, ctx, threshold);
    ::gamecore::SCRDataCtrlWork* work = ::gamecore::getSCRDataCtrlWork(ctx);
    // 4021e684 `lw v1,16508(v0)` -- 4 bytes, exactly like the +0x134 read below.
    ::manager::LayoutClass* ptr1 = work->playerLayout.get();
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    void* ptr2 = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ptr1->posPtr.addr));
    float yPos = *reinterpret_cast<float*>(reinterpret_cast<char*>(ptr2) + 4);
    return (yPos <= threshold) ? 1 : 0;
}

}  // namespace gamecore
