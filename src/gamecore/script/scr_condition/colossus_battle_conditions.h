#pragma once
#include "scr_condition_decls.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}

namespace gamecore {

// Exact port of SCRConditionFallRockChack (RETAIL GAMECORE 0x40160F28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A310 -- character work offsets
// UPGRADED: mods -- SCRConditionFallRockChack is hookable
inline bool SCRConditionFallRockChack(void* obj) {
    AOM_MOD_HOOK(SCRConditionFallRockChack, obj);
    ::gamecore::KirinWork* const aiWork = static_cast<::gamecore::KirinWork*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f < aiWork->fallRockTimer;
}

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Exact port of SCRConditionMinoCBridgeRayChack (RETAIL GAMECORE 0x40169AD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401615F0 -- t0/t1 (attribute mask, value) reach the collision callback as its user argument; quaternion at character class +0x470
// UPGRADED: mods -- SCRConditionMinoCBridgeRayChack is hookable
inline bool SCRConditionMinoCBridgeRayChack(void* obj, float length, float upOffset, float backOffset,
                                            std::uint64_t attrMask, std::uint64_t attrValue, std::uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionMinoCBridgeRayChack, obj, length, upOffset, backOffset, attrMask, attrValue, packedRef);
    using namespace vu0;
    // The script's motion reference against each bridge's current motion record (+0x1C0): with both
    // bridges off it the answer is 1 without a ray.
    auto refMotion = [packedRef]() -> std::int32_t {
        const std::uint32_t low = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::int32_t rec =
            low == 0 ? 0 : *reinterpret_cast<std::int32_t*>(reinterpret_cast<char*>(packedRef) - low);
        if (rec == 0 || rec == DldSysUndefSymbol) {
            return 0;
        }
        const std::int32_t table = static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(rec))->type.addr);
        return static_cast<std::int32_t>(
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(rec))->dataAdrs) +
               static_cast<std::int32_t>((*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) &
                                         ::kernel::ps2mem::kBackRefIndexMask) *
                   static_cast<std::int32_t>(
                       ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(table))->recordSize);
    };
    const ::manager::CharacterClass* bridge =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(::kernel::xff_import::importedRecordField(
            "GameObject_PARTHENON_BRIDGE_1", offsetof(::gamecore::GameObject, loadedObj))));
    std::int32_t offMotion =
        refMotion() != static_cast<const std::int32_t>(bridge->animation.curAnimation.addr) ? 1 : 0;
    bridge =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(::kernel::xff_import::importedRecordField(
            "GameObject_PARTHENON_BRIDGE_2", offsetof(::gamecore::GameObject, loadedObj))));
    if (refMotion() != static_cast<const std::int32_t>(bridge->animation.curAnimation.addr)) {
        offMotion += 2;
    }
    if (offMotion == 3) {
        return true;
    }

    // The 272-byte frame: sp+0x20 clip result, sp+0x70 ray start, sp+0x80 ray end, sp+0x90 scaled
    // axis, sp+0xA0 axis, sp+0xB0 the callback's {mask, value}.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x110, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const clip = sp + 0x20;
    std::uint8_t* const start = sp + 0x70;
    std::uint8_t* const end = sp + 0x80;
    std::uint8_t* const scaled = sp + 0x90;
    std::uint8_t* const axis = sp + 0xa0;
    std::uint64_t* const userArg = reinterpret_cast<std::uint64_t*>(sp + 0xb0);
    userArg[0] = attrMask;
    userArg[1] = attrValue;

    vec4f scale{};
    store(axis, quat_axis_y(load(::manager::GetCharacterClass(static_cast<std::uint8_t*>(obj))->rootQuaternion)));
    scale.x = upOffset;
    store(scaled, vmulbc_xyz_x(load(axis), scale));
    const ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<std::uint8_t*>(obj));
    store(start, vadd_xyz(load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->posPtr.addr))),
                          load(scaled)));
    const vec4f q = load(::manager::GetCharacterClass(static_cast<std::uint8_t*>(obj))->rootQuaternion);
    store(axis, quat_axis_z(q));
    scale.x = backOffset;
    store(scaled, vmulbc_xyz_x(load(axis), scale));
    store(start, vmove_xyz(load(start), vsub(load(start), load(scaled))));
    scale.x = length;
    store(scaled, vmulbc_xyz_x(load(axis), scale));
    store(end, vadd_xyz(load(start), load(scaled)));

    return ::manager::ClipCollisionDirectCallBack(
               reinterpret_cast<std::int32_t*>(clip), reinterpret_cast<float*>(start), reinterpret_cast<float*>(end),
               static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)), nullptr,
               nullptr, nullptr,
               aomcc_clip_ccdRecFn(
                   ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::WallThroughCallBack)),
               userArg) == 0;
}

// Exact port of SCRConditionMinoCBridgeRayChack2 (RETAIL GAMECORE 0x40169DA8)
inline bool SCRConditionMinoCBridgeRayChack2(void* obj, float length, float upOffset, float backOffset,
                                             std::uint64_t attrMask, std::uint64_t attrValue,
                                             std::uint32_t* packedRef) {
    using namespace vu0;
    // The script's motion reference against each bridge's current motion record (+0x1C0): with both
    // bridges off it the answer is 1 without a ray.
    auto refMotion = [packedRef]() -> std::int32_t {
        const std::uint32_t low = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::int32_t rec =
            low == 0 ? 0 : *reinterpret_cast<std::int32_t*>(reinterpret_cast<char*>(packedRef) - low);
        if (rec == 0 || rec == DldSysUndefSymbol) {
            return 0;
        }
        const std::int32_t table = static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(rec))->type.addr);
        return static_cast<std::int32_t>(
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(rec))->dataAdrs) +
               static_cast<std::int32_t>((*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) &
                                         ::kernel::ps2mem::kBackRefIndexMask) *
                   static_cast<std::int32_t>(
                       ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(table))->recordSize);
    };
    const ::manager::CharacterClass* bridge =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(::kernel::xff_import::importedRecordField(
            "GameObject_PARTHENON_BRIDGE_1", offsetof(::gamecore::GameObject, loadedObj))));
    std::int32_t offMotion =
        refMotion() != static_cast<const std::int32_t>(bridge->animation.curAnimation.addr) ? 1 : 0;
    bridge =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(::kernel::xff_import::importedRecordField(
            "GameObject_PARTHENON_BRIDGE_2", offsetof(::gamecore::GameObject, loadedObj))));
    if (refMotion() != static_cast<const std::int32_t>(bridge->animation.curAnimation.addr)) {
        offMotion += 2;
    }
    if (offMotion == 3) {
        return true;
    }

    // The 272-byte frame: sp+0x20 clip result, sp+0x70 ray start, sp+0x80 ray end, sp+0x90 scaled
    // axis, sp+0xA0 axis, sp+0xB0 the callback's {mask, value}.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x110, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const clip = sp + 0x20;
    std::uint8_t* const start = sp + 0x70;
    std::uint8_t* const end = sp + 0x80;
    std::uint8_t* const scaled = sp + 0x90;
    std::uint8_t* const axis = sp + 0xa0;
    std::uint64_t* const userArg = reinterpret_cast<std::uint64_t*>(sp + 0xb0);
    userArg[0] = attrMask;
    userArg[1] = attrValue;

    vec4f scale{};
    store(axis, quat_axis_y(load(::manager::GetCharacterClass(static_cast<std::uint8_t*>(obj))->rootQuaternion)));
    scale.x = upOffset;
    store(scaled, vmulbc_xyz_x(load(axis), scale));
    const ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<std::uint8_t*>(obj));
    store(start, vadd_xyz(load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->posPtr.addr))),
                          load(scaled)));
    const vec4f q = load(::manager::GetCharacterClass(static_cast<std::uint8_t*>(obj))->rootQuaternion);
    // 0x40169F98..0x40169FD0: the X axis of q.
    const vec4f sq = vmul(q, q);
    vec4f r = vmr32(q);
    const vec4f m1 = vmul(r, q);
    r = vmr32(r);
    const vec4f m2 = vmul(r, q);
    r.x = vsubbc_z(m1, m1).x;
    r.y = vaddbc_x(VF00, r).y;
    r.x = vsubbc_y(VF00, sq).x;
    r.x = vsubbc_z(r, sq).x;
    r.z = vaddbc_w(m2, m2).z;
    r.w = 0.0f;
    r = vmulbc_xyz_w(r, vmove_w(sq, vadd(VF00, VF00)));
    r.x = vaddbc_w(r, VF00).x;
    store(axis, r);
    scale.x = backOffset;
    store(scaled, vmulbc_xyz_x(load(axis), scale));
    store(start, vmove_xyz(load(start), vsub(load(start), load(scaled))));
    scale.x = length;
    store(scaled, vmulbc_xyz_x(load(axis), scale));
    store(end, vadd_xyz(load(start), load(scaled)));

    return ::manager::ClipCollisionDirectCallBack(
               reinterpret_cast<std::int32_t*>(clip), reinterpret_cast<float*>(start), reinterpret_cast<float*>(end),
               static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)), nullptr,
               nullptr, nullptr,
               aomcc_clip_ccdRecFn(
                   ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::WallThroughCallBack)),
               userArg) == 0;
}

// Exact port of SCRConditionKameBattleAreaEscape (RETAIL GAMECORE 0x401CAF08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B25E0 -- script control work offsets; two more battle areas and a last status test
// UPGRADED: mods -- SCRConditionKameBattleAreaEscape is hookable
inline uint32_t SCRConditionKameBattleAreaEscape(void* ctx, uint32_t* parentRef) {
    AOM_MOD_HOOK(SCRConditionKameBattleAreaEscape, ctx, parentRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);

    // Extract packed pointer
    uint32_t relOffset = *parentRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet;
    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(parentRef) - relOffset);
    }

    int gameObj;
    if (sheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs);
    }

    bool parentMatch;
    if (gameObj == 0) {
        // Fallback: check if parentRef itself is null
        relOffset = *parentRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int sheetAgain;
        if (relOffset == 0) {
            sheetAgain = 0;
        } else {
            sheetAgain = *reinterpret_cast<int*>(reinterpret_cast<char*>(parentRef) - relOffset);
        }
        parentMatch = (sheetAgain == 0);
    } else {
        // Check if player is parent of this object
        void* colCont2 = reinterpret_cast<void*>(static_cast<intptr_t>(getPlayerColCont2(ctrl->playerObj.addr)));
        bool isParent = ColCont2_IsParentObj(colCont2, gameObj);
        parentMatch = isParent;
    }

    if (!parentMatch) {
        return 0;
    }

    const uint64_t areaStatuses[] = {0x1000000000000ULL, 0x1800000000000ULL, 0x2000000000000ULL, 0x2800000000000ULL,
                                     0x3000000000000ULL, 0x3800000000000ULL, 0x4000000000000ULL, 0x4800000000000ULL,
                                     0xA800000000000ULL, 0xB000000000000ULL};
    for (uint64_t status : areaStatuses) {
        int32_t colCont = getPlayerColCont2(ctrl->playerObj.addr);
        if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrDpMask, status) != 0) {
            return 0;
        }
    }
    int32_t colCont = getPlayerColCont2(ctrl->playerObj.addr);
    if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrEventMask, 0x200000ULL) != 0) {
        return 0;
    }

    return 1;  // Player has escaped all battle areas
}

// Exact port of SCRConditionKameFallPatienceCunterCheck (RETAIL GAMECORE 0x401CB4C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2A78 -- character work offsets
// UPGRADED: mods -- SCRConditionKameFallPatienceCunterCheck is hookable
inline bool SCRConditionKameFallPatienceCunterCheck(void* obj) {
    AOM_MOD_HOOK(SCRConditionKameFallPatienceCunterCheck, obj);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f < aiWork->fallPatienceCunter;
}

// Exact port of SCRConditionKameCrackAnimChack (RETAIL GAMECORE 0x401CB6A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2BE0 -- character work offsets
// UPGRADED: mods -- SCRConditionKameCrackAnimChack is hookable
inline bool SCRConditionKameCrackAnimChack(void* obj) {
    AOM_MOD_HOOK(SCRConditionKameCrackAnimChack, obj);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f < aiWork->crackAnimTimer;
}
}  // namespace gamecore
