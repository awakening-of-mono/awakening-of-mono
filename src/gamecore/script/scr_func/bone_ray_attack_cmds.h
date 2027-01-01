#pragma once
#include "../scr_functions_decls.h"
#include <cstdint>
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../scr_mode_status_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"
#include "../../../manager/animation/script_animation_info_struct.h"
#include "../../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

namespace manager {
int64_t ClipCollisionDirectCallBackDoubleSide(int32_t* out, float* pos, float* ray, int32_t params, int32_t dbConfig,
                                              int32_t (*filterCb)(void*, void*),
                                              int32_t (*preCb)(void*, void*, void*, void*, float),
                                              int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                              void* userArg);
int32_t GetScriptAnimationGlobalBaseInfo();  // MANAGER 0x40287CF0
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
}

namespace gamecore {

bool _SCRGetCollisionTwoBoneRay(::manager::GeometryPointer* outResult, int32_t nodeId1, int32_t nodeId2,
                                int32_t collisionCtx, int32_t charObjHandle, void* callbackOrFilter,
                                void* userArgOrParam);

// Exact port of SCRFuncAttackCancelForTwoBoneRay (PREVIEW GAMECORE 0x401F59A8):
// UPGRADED: mods -- SCRFuncAttackCancelForTwoBoneRay is hookable
inline void SCRFuncAttackCancelForTwoBoneRay(uint64_t charaObj, uint64_t unreadA1, uint64_t unreadA2,
                                             uint64_t filterArg0, uint64_t filterArg1, uint64_t unreadT1,
                                             uint32_t* focusRef1, uint32_t* focusRef2, uint32_t* ctrlStatusRef) {
    AOM_MOD_HOOK(SCRFuncAttackCancelForTwoBoneRay, charaObj, unreadA1, unreadA2, filterArg0, filterArg1, unreadT1,
                 focusRef1, focusRef2, ctrlStatusRef);
    extern std::int32_t DldSysUndefSymbol;
    // CharaCtrlSetScriptCtrlStatus declared file-scope above (namespace-opening is illegal at
    // block scope, C2757).

    // Resolve script object reference pattern (matches SCRFuncCheckBoneColAndSendDamage below)

    uint32_t rec1 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(focusRef1));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            rec1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t rec2 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(focusRef2));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            rec2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    // Stack setup: filterArg0 and filterArg1 stored for pointer pass
    // Low-4GB arena: stackArgs goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackArgs =
        ::kernel::ps2mem::createPartition(sizeof(uint64_t) * 2, 0x10);
    uint64_t* const stackArgs = reinterpret_cast<uint64_t*>(s_stackArgs);
    stackArgs[0] = filterArg0;
    stackArgs[1] = filterArg1;

    // Low-4GB arena: collisionOut goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_collisionOut =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 64, 0x10);
    uint8_t* const collisionOut = reinterpret_cast<uint8_t*>(s_collisionOut);

    // _SCRGetCollisionTwoBoneRay call at 0x401f5aa4
    uint32_t bone1 =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rec1)->focusNode);  // 401f5a84
    uint32_t bone2 =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rec2)->focusNode);  // 401f5a94

    const bool result = _SCRGetCollisionTwoBoneRay(
        reinterpret_cast<::manager::GeometryPointer*>(collisionOut), static_cast<int32_t>(bone1),
        static_cast<int32_t>(bone2),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),  // a3, gcGlobalVar+0x238
        static_cast<int32_t>(charaObj),                                                      // t0 = s0
        reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::check_flags_equal))),  // t1, checkFlagsEqual
        stackArgs);                                                       // t2 = sp+64

    if (result != 0) {  // 401f5aac
        uint32_t rec3 = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ctrlStatusRef));
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec3 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (rec3 != 0) {                                                                                  // 401f5b08
            uint32_t statusParam = ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rec3)->statusBit;  // 401f5b14
            ::manager::CharaCtrlSetScriptCtrlStatus(                                                      // 401f5b18
                reinterpret_cast<void*>(static_cast<uintptr_t>(charaObj)), statusParam);
        }
    }
}

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Exact port of SCRFuncAttackCancelForOneBoneRay (PREVIEW GAMECORE 0x401F5B38)
// UPGRADED: mods -- SCRFuncAttackCancelForOneBoneRay is hookable
inline void SCRFuncAttackCancelForOneBoneRay(void* obj, uint64_t a3Word, uint64_t t0Word, float radius, float localX,
                                             float localY, float localZ, uint32_t* boneRef, uint32_t* keyRef) {
    AOM_MOD_HOOK(SCRFuncAttackCancelForOneBoneRay, obj, a3Word, t0Word, radius, localX, localY, localZ, boneRef,
                 keyRef);
    using namespace vu0;
    extern std::int32_t DldSysUndefSymbol;

    alignas(16) uint8_t sp_144[16];
    alignas(16) uint8_t sp_112[16];
    alignas(16) uint8_t sp_128[16];
    alignas(16) uint8_t sp_160[16];
    alignas(16) uint8_t sp_176[16];

    const float saved_f20 = radius;

    // 0x401F5B80..90: sp+0x80 = (f13, f14, f15, 1.0)
    float* sp_128_f = reinterpret_cast<float*>(sp_128);
    sp_128_f[0] = localX;
    sp_128_f[1] = localY;
    sp_128_f[2] = localZ;
    sp_128_f[3] = 1.0f;

    // 0x401F5BDC `lw a3,8(v0)` reads through a null ref too (page 0).
    uint32_t rec1 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(boneRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            rec1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const uint32_t boneEntry = rec1;
    const uint32_t bone_id =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(boneEntry)->focusNode);

    // 0x401F5BF4 GetMotionNodeQuaternionPos(sp+144, sp+112, obj, bone, 1)
    ::manager::GetMotionNodeQuaternionPos(reinterpret_cast<float*>(sp_144), reinterpret_cast<float*>(sp_112),
                                          static_cast<uint8_t*>(obj), static_cast<int32_t>(bone_id), 1);

    // === VU0 quaternion-to-matrix transformation ===
    // Load input vector from sp+128
    vec4f vf8 = load(sp_128);   // d8480000 lqc2 vf8,0(v0)
    vec4f vf18 = load(sp_112);  // da320000 lqc2 vf18,0(s1)

    // vmove.w vf18,vf0 (4a32033c) - set vf18.w = vf0.w (= 1.0)
    vf18.w = VF00.w;

    vec4f vf12;
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vf12.w = 0.0f;

    vec4f vf11 = load(sp_144);  // da0b0000 lqc2 vf11,0(s0)

    vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};

    // vopmula.xyz ACC,vf11,vf12 (4bcc5afe) - cross product accumulate
    vec4f acc = vopmula(vf11, vf12);

    // 401f5c24 4bc002e9  vmadd.xyz vf11,vf0,vf0 -- vf11.xyz = ACC.xyz + 0*0, and vf11.w is
    //   NOT written, so it still carries the quaternion's w.  401f5c34/38 broadcast that
    //   lane, so the unmasked vu0::vmadd (w = ACC.w + 1*1 = 1.0) destroyed the w term.
    vf11 = {acc.x, acc.y, acc.z, vf11.w};

    vec4f vf10 = vmadd(acc, vf11, vf12);

    // vmul.xyz vf13,vf11,vf10 (4bca5b6a)
    vec4f vf13 = vmul(vf11, vf10);

    // vopmula.xyz ACC,vf11,vf10 (4bca5afe)
    acc = vopmula(vf11, vf10);

    // vmaddbc.xyz.w vf15,vf10,vf11 (4bcb53cb) - vf15.xyz = ACC + vf10.xyz * vf11.w
    vec4f temp = vmulbc_w(vf10, vf11);
    vf15.x = acc.x + temp.x;
    vf15.y = acc.y + temp.y;
    vf15.z = acc.z + temp.z;

    // vmsubbc.xyz.w vf16,vf10,vf11 (4bcb540f) - vf16.xyz = ACC - vf10.xyz * vf11.w
    vf16.x = acc.x - temp.x;
    vf16.y = acc.y - temp.y;
    vf16.z = acc.z - temp.z;

    // vopmula.xyz ACC,vf13,vf12 (4bcc6afe)
    acc = vopmula(vf13, vf12);

    // vmadd.xyz vf17,vf13,vf12 (4bcc6c69)
    vec4f vf17 = vmadd(acc, vf13, vf12);

    // vopmula.xyz ACC,vf15,vf12 (4bcc7afe)
    acc = vopmula(vf15, vf12);

    vf15 = {acc.x, acc.y, acc.z, vf15.w};

    // vsub.xyz vf14,vf12,vf17 (4bd163ac)
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // Series of vmove operations to shuffle matrix rows
    // vmove.yz vf17,vf14 (4ad1733c)
    vf17.y = vf14.y;
    vf17.z = vf14.z;

    // vmove.y vf14,vf16 (4a8e833c)
    vf14.y = vf16.y;

    // vmove.y vf16,vf15 (4a907b3c)
    vf16.y = vf15.y;

    // vmove.y vf15,vf17 (4a8f8b3c)
    vf15.y = vf17.y;

    // vmove.z vf14,vf15 (4a4e7b3c)
    vf14.z = vf15.z;

    // vmove.z vf15,vf16 (4a4f833c)
    vf15.z = vf16.z;

    // vmove.z vf16,vf17 (4a508b3c)
    vf16.z = vf17.z;

    // Matrix-vector multiply: result = matrix * vf8
    // vmulabc.xyzw.x ACC,vf14,vf8 (4be871bc)
    acc = vmulabc_x(vf14, vf8);

    // vmaddabc.xyzw.y ACC,vf15,vf8 (4be878bd)
    acc = vmaddabc_y(acc, vf15, vf8);

    // vmaddabc.xyzw.z ACC,vf16,vf8 (4be880be)
    acc = vmaddabc_z(acc, vf16, vf8);

    // vmaddbc.xyzw.w vf10,vf18,vf8 (4be8928b)
    temp = vmulbc_w(vf18, vf8);
    vf10.x = acc.x + temp.x;
    vf10.y = acc.y + temp.y;
    vf10.z = acc.z + temp.z;
    vf10.w = acc.w + temp.w;

    store(sp_128, vf10);  // 0x401F5C7C

    // 0x401F5C80..0x401F5D10: the two ray ends, point +/- YUnitVector * radius, w = 1.0
    // (0x401F5C88 reloc names YUnitVector; the decoded 0x40033060 is the stale import skew).
    vec4f vf5 = load(::YUnitVector);
    vec4f vf6 = load(sp_128);
    vf5.x = vf5.x * saved_f20 + vf6.x;
    vf5.y = vf5.y * saved_f20 + vf6.y;
    vf5.z = vf5.z * saved_f20 + vf6.z;
    store(sp_160, vf5);
    reinterpret_cast<float*>(sp_160)[3] = 1.0f;  // 0x401F5CC4 swc1 f1,172(sp)

    const float neg_scale = -saved_f20;
    vf5 = load(::YUnitVector);
    vf5.x = vf5.x * neg_scale + vf6.x;
    vf5.y = vf5.y * neg_scale + vf6.y;
    vf5.z = vf5.z * neg_scale + vf6.z;
    store(sp_176, vf5);
    reinterpret_cast<float*>(sp_176)[3] = 1.0f;  // 0x401F5D10 swc1 f1,188(sp)

    // 0x401F5D14: a3 = gcGlobalVar+0x2B4 as a value, t3 = 0x401F8048, stack arg = sp+96.
    alignas(16) uint8_t sp_16[0x50];
    alignas(16) uint64_t sp_96[2] = {a3Word, t0Word};  // 0x401F5B78 / 0x401F5B7C

    int64_t callResult = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(sp_16), reinterpret_cast<float*>(sp_160), reinterpret_cast<float*>(sp_176),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)), nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::check_flags_equal)),
        sp_96);

    if (callResult != 0) {
        uint32_t rec2 = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(keyRef));
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (rec2 != 0) {
            uint32_t status = ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rec2)->statusBit;  // 0x401F5D84
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, status);                                    // 0x401F5D88
        }
    }
}

inline void updateAttackWaistIKWork(void* charaObj, uint8_t* ikSource);
// Exact port of SCRFuncSetAttakIKPosForMotionCheck (RETAIL GAMECORE 0x40218578)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F6BF8 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttakIKPosForMotionCheck is hookable
// a1 to updateAttackWaistIKWork is the position POINTER held at +0x134.
inline void SCRFuncSetAttakIKPosForMotionCheck(uint64_t charaObj, uint32_t* motionRef) {
    AOM_MOD_HOOK(SCRFuncSetAttakIKPosForMotionCheck, charaObj, motionRef);
    extern std::int32_t DldSysUndefSymbol;
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* param);

    ::manager::CharacterClass* const characterClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
    ::gamecore::SCRDataCtrlWork* dataCtrlWork = getSCRDataCtrlWork(reinterpret_cast<void*>(charaObj));

    uint32_t resolvedObj = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(motionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolvedObj = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                          tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    if (resolvedObj == characterClass->animation.curAnimation.addr) {
        ::manager::LayoutClass* const geom = dataCtrlWork->playerLayout.get();
        uint8_t* ikSource = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(geom->posPtr.addr));
        updateAttackWaistIKWork(reinterpret_cast<void*>(charaObj), ikSource);
    }
}

// Exact port of SCRFuncCheckBoneColAndSendDamage (RETAIL GAMECORE 0x40215E08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F4C20 -- script control work offsets
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRFuncCheckBoneColAndSendDamage is hookable
//   Walks consecutive packed bone-collision entries from $t1, checks whether either
//   endpoint is within segment length + reachMargin of the current/player reference
//   positions, ray-tests the segment, and sends damage to the packed $t2 target.
inline void SCRFuncCheckBoneColAndSendDamage(uint32_t sphereRadiusBits, float reachMargin, uint64_t charaObj,
                                             uint32_t* boneListRef, uint32_t* damageTargetRef) {
    AOM_MOD_HOOK(SCRFuncCheckBoneColAndSendDamage, sphereRadiusBits, reachMargin, charaObj, boneListRef,
                 damageTargetRef);
    uintptr_t currentWork = ::manager::GetScriptAnimationGlobalBaseInfo();
    ::gamecore::SCRDataCtrlWork* scrWork =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(charaObj)));
    uint32_t rec2 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(boneListRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            rec2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uintptr_t listData = static_cast<uintptr_t>(rec2);
    uint32_t cnt1 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(boneListRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            cnt1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    int32_t pairCount = static_cast<int32_t>(cnt1) - 1;

    float referencePos[4];
    std::int32_t firstObj = static_cast<std::int32_t>(
        ::kernel::platform::coop::riddenHorse(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))));
    if (firstObj == 0) {
        uintptr_t posPtr = static_cast<uintptr_t>(scrWork->playerLayout->posPtr.addr);
        std::memcpy(referencePos, reinterpret_cast<void*>(posPtr), sizeof(float) * 4);
    } else {
        ::manager::LayoutClass* objData =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(firstObj)));
        uintptr_t posPtr = static_cast<uintptr_t>(objData->posPtr.addr);
        std::memcpy(referencePos, reinterpret_cast<void*>(posPtr), sizeof(float) * 4);
    }

    if (pairCount <= 0) {
        return;
    }

    uint8_t boneScratch[16];
    uint8_t hitBuffer[0x50];
    float startPos[4];
    float endPos[4];
    float currentPos[4];

    for (int32_t i = 0; i < pairCount; ++i) {
        uint32_t rec3 = 0;
        {
            const uint32_t ref =
                static_cast<uint32_t>(listData) + static_cast<uint32_t>(i) * sizeof(::kernel::ps2mem::BackRef<void>);
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec3 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        uint32_t rec4 = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(listData) +
                                 static_cast<uint32_t>(i + 1) * sizeof(::kernel::ps2mem::BackRef<void>);
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                rec4 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }

        // 401f4e48 / 401f4e64: a0=sp+64, a1=s2/s1, a2=s6 (object), a3=*(bone+8), t0=1.
        ::manager::GetMotionNodeQuaternionPos(
            reinterpret_cast<float*>(boneScratch), reinterpret_cast<float*>(startPos),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(charaObj))),
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rec3)->focusNode, 1);
        ::manager::GetMotionNodeQuaternionPos(
            reinterpret_cast<float*>(boneScratch), reinterpret_cast<float*>(endPos),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(charaObj))),
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rec4)->focusNode, 1);

        const ::vu0::vec4f dSE = ::vu0::vsub(::vu0::load(startPos), ::vu0::load(endPos));
        float reach = ::vu0::ps2_fadd(::vu0::vsqrt(::vu0::dot3(dSE, dSE)), reachMargin);  // 0x401f4e88 vsqrt; add.s
        uintptr_t currentPosPtr = static_cast<uintptr_t>(scrWork->playerLayout->posPtr.addr);
        std::memcpy(currentPos, reinterpret_cast<void*>(currentPosPtr), sizeof(float) * 4);

        // 0x401f4ec4 / 0x401f4efc / 0x401f4f38 / 0x401f4f70: vsqrt Q,vf7w over the vmulabc.w dot.
        const ::vu0::vec4f dSC = ::vu0::vsub(::vu0::load(startPos), ::vu0::load(currentPos));
        const ::vu0::vec4f dEC = ::vu0::vsub(::vu0::load(endPos), ::vu0::load(currentPos));
        const ::vu0::vec4f dSR = ::vu0::vsub(::vu0::load(startPos), ::vu0::load(referencePos));
        const ::vu0::vec4f dER = ::vu0::vsub(::vu0::load(endPos), ::vu0::load(referencePos));
        bool nearSegment = ::vu0::vsqrt(::vu0::dot3(dSC, dSC)) < reach || ::vu0::vsqrt(::vu0::dot3(dEC, dEC)) < reach ||
                           ::vu0::vsqrt(::vu0::dot3(dSR, dSR)) < reach || ::vu0::vsqrt(::vu0::dot3(dER, dER)) < reach;
        if (!nearSegment) {
            continue;
        }

        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        int64_t hit = ::manager::ClipCollisionDirectCallBackDoubleSide(
            reinterpret_cast<int32_t*>(hitBuffer), startPos, endPos,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)), 1, nullptr,
            static_cast<int32_t (*)(void*, void*, void*, void*, float)>(nullptr), nullptr, nullptr, nullptr);
        if (hit != 0) {
            uint32_t rec5 = 0;
            {
                const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(damageTargetRef));
                const ::kernel::ps2mem::BackRef<void> tag =
                    *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    rec5 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            uintptr_t damageTarget = static_cast<uintptr_t>(rec5);
            uint32_t damagePayload[4];
            std::memcpy(damagePayload, hitBuffer + 0x40, sizeof(uint32_t) * 3);
            damagePayload[3] = sphereRadiusBits;
            ::manager::SendDamageLetter(
                0,
                ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationGlobalBaseInfo>(static_cast<uint32_t>(currentWork))
                    ->damageRecvGroup,
                static_cast<int32_t>(static_cast<uint32_t>(damageTarget)),
                reinterpret_cast<const float*>(damagePayload));
            glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
        }
    }
}
}  // namespace gamecore
