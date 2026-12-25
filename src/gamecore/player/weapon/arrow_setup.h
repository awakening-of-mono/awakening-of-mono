#pragma once

#include <cstdint>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::YUnitVector / ::IdentityQuaternion / ::ZeroPoint
#include "../../../kernel/memory/ps2_memory.h"
#include "../../render/lws_texture_setup.h"  // gamecore::_SCRSetupLWS
#include "../player_vitals.h"                // getNowPowerRatio / resetAttackPower
#include "../coop_player_backend.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "arrow_node_struct.h"
#include "../../script/scr_param_struct.h"

extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t dur, std::int32_t mode, std::int32_t flags);
inline void releaseArrowNode(uint32_t node);

namespace gamecore {

// Exact port of clearArrowLwsOnDelete (RETAIL GAMECORE 0x40134D48), unnamed FUN_40134d48
// Name invented: not in the binary
// UPGRADED: mods -- clearArrowLwsOnDelete is hookable
inline void clearArrowLwsOnDelete(std::uint32_t obj, std::uint32_t node) {
    AOM_MOD_HOOK(clearArrowLwsOnDelete, obj, node);
    ArrowNode* const n = ::kernel::ps2mem::ps2ptr<ArrowNode>(node);
    n->lwsEnded = 0;
    n->lws = 0;
}

// Exact port of SCRSetupArrow1ByPlayer2 (RETAIL GAMECORE 0x40133338)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012E9F8 -- one layout object at +0x94 with the trail as its sub-disp hook, velocity in the node, the shoot LWS clears +0x90 on delete
// UPGRADED: coop -- the arrow belongs to the player whose context shoots it
// UPGRADED: mods -- SCRSetupArrow1ByPlayer2 is hookable
// a0 is never read. Weapon kinds: 4 bow, 5 harpoon, 6 sound arrow, 7 explosive arrow.
inline void SCRSetupArrow1ByPlayer2(std::int32_t objHandle, uint32_t weaponType, uint8_t* direction,
                                    uint8_t* position) {
    AOM_MOD_HOOK(SCRSetupArrow1ByPlayer2, objHandle, weaponType, direction, position);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;

    using ::kernel::ps2mem::Ptr32;

    ArrowNodeList* const active = arrowActiveList();
    ArrowNodeList* const freeList = arrowFreeList();
    constexpr std::uint32_t kZeroPointPs2 = cell::kernel::ZeroPoint;
    constexpr std::uint32_t kIdentityQuaternionPs2 = cell::kernel::IdentityQuaternion;

    // The frame's addresses escape as PS2 words: sp+16 and sp into the layout block at sp+48,
    // and sp+128 into _SCRSetupLWS.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x100, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    float* const arrowPos = reinterpret_cast<float*>(sp + 0x10);
    float* const arrowDir = reinterpret_cast<float*>(sp + 0x20);
    std::uint8_t* const sp30 = sp + 0x30;
    float* const flightDir = reinterpret_cast<float*>(sp + 0x70);
    float* const geomPtr = reinterpret_cast<float*>(sp + 0x80);
    const std::uint32_t spPs2 = static_cast<std::uint32_t>(s_frame);

    auto W = [](std::uint32_t a) -> std::uint32_t& { return *ps2ptr<std::uint32_t>(a); };
    auto unlink = [](ArrowNodeList* list, std::uint32_t node) {
        Ptr32<ArrowNode> prev = {0};
        for (Ptr32<ArrowNode> cur = list->head; cur.addr != 0; cur = cur->next) {
            if (cur.addr != node) {
                prev = cur;
                continue;
            }
            if (prev.addr != 0)
                prev->next = cur->next;
            if (list->head.addr == node)
                list->head = cur->next;
            if (list->tail.addr == node)
                list->tail = prev;
            list->count -= 1;
            return true;
        }
        return false;
    };
    auto append = [](ArrowNodeList* list, std::uint32_t node) {
        if (node == 0)
            return;
        const Ptr32<ArrowNode> tail = list->tail;
        if (tail.addr == 0)
            list->head.addr = node;
        else
            tail->next.addr = node;
        ps2ptr<ArrowNode>(node)->next.addr = 0;
        list->tail.addr = node;
        list->count += 1;
    };
    auto takeFree = [&]() -> std::uint32_t {
        const std::uint32_t node = freeList->head.addr;
        if (node == 0 || !unlink(freeList, node))
            return 0;
        append(active, node);
        return node;
    };

    store(arrowDir, load(direction));
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(sp), arrowDir, ::YUnitVector);
    store(arrowPos, load(position));

    std::uint32_t arrowAddr = takeFree();
    if (arrowAddr == 0) {
        releaseArrowNode(active->head.addr);
        arrowAddr = takeFree();
    }
    ArrowNode* const arrow = ps2ptr<ArrowNode>(arrowAddr);

    std::uint32_t* const blk = reinterpret_cast<std::uint32_t*>(sp30);
    for (int i = 0; i < 15; ++i)
        blk[i] = 0;
    blk[1] = spPs2 + 0x10;
    blk[2] = spPs2;
    blk[7] = 1;
    blk[11] = 1;

    const char* baseDef = nullptr;
    switch (static_cast<std::int32_t>(weaponType)) {
    case kArrowKindBow:
        baseDef = "LayoutObjDef_BASE_ARROW";
        break;
    case kArrowKindHarpoon:
        baseDef = "LayoutObjDef_BASE_HARPOON";
        break;
    case kArrowKindSoundBow:
        baseDef = "LayoutObjDef_BASE_SOUNDARROW";
        break;
    case kArrowKindBombBow:
        baseDef = "LayoutObjDef_BASE_EXPARROW";
        break;
    default:
        break;
    }
    if (baseDef != nullptr)
        arrow->layoutObj = static_cast<std::uint32_t>(
            ::manager::initLayoutObj(static_cast<int32_t>(cell::gamecore::strArrowObj /* "arrow_obj" */),
                                     static_cast<int32_t>(W(cell::gamecore::arrowPartition)),
                                     static_cast<int32_t>(rd32(resolveImport(baseDef))), blk));

    if (arrow->layoutObj == 0) {
        if (arrowAddr != 0 && unlink(active, arrowAddr)) {
            append(freeList, arrowAddr);
            arrow->layoutObj = 0;
        }
        return;
    }

    coopTagToActive(arrow->layoutObj);
    ::kernel::isysAddGroupWithLinkParam(
        static_cast<std::int32_t>(arrow->layoutObj),
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 0, 0);
    ::manager::SetLayoutObjSubDispFunc(
        static_cast<std::int32_t>(arrow->layoutObj),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::renderProjectileTrail))),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(arrowAddr)));
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(arrow->layoutObj));
    arrow->kind = static_cast<std::int32_t>(weaponType);
    arrow->trailDisp = 1;
    arrow->hitKind = -1;
    arrow->age = 0.0f;
    arrow->state = 0;
    arrow->unused_A2 = 1;
    arrow->lwsEnded = 0;
    arrow->dropping = 0;
    arrow->inWater = 0;
    arrow->waterSurfaceY = 0.0f;
    arrow->floatStartY = 0.0f;
    arrow->floatTurnSpeed = 0.0f;
    arrow->waterEffectOn = 0;
    arrow->stateTime = 0.0f;

    if (1.0f < ::gamecore::getNowPowerRatio()) {
        arrow->powerRatio = ::gamecore::getNowPowerRatio();
    } else {
        float p = ::gamecore::getNowPowerRatio();
        const float b = ::gamecore::getNowPowerRatio();
        const float c = ::gamecore::getNowPowerRatio();
        p = p * b;
        p = p * c;
        arrow->powerRatio = p;
    }
    ::gamecore::resetAttackPower();
    arrow->straightTime = 0.0f;

    store(flightDir, quat_axis_z(load(ps2ptr<std::uint8_t>(lc->quatPtr.addr))));

    float speed = 0.0f;
    float range = 0.0f;
    const char* speedName = nullptr;
    const char* rangeName = nullptr;
    switch (arrow->kind) {
    case kArrowKindBow:
    case kArrowKindSoundBow:
        speedName = "ScrParam_bow_speed";
        rangeName = "ScrParam_bow_range";
        break;
    case kArrowKindHarpoon:
        speedName = "ScrParam_harpoon_speed";
        rangeName = "ScrParam_harpoon_range";
        break;
    case kArrowKindBombBow:
        speedName = "ScrParam_bombbow_speed";
        rangeName = "ScrParam_bombbow_range";
        break;
    default:
        break;
    }
    if (speedName != nullptr) {
        const std::uint32_t sb =
            ::kernel::xff_import::importedRecordField(speedName, offsetof(::gamecore::ScrParam, value));
        const std::uint32_t rb =
            ::kernel::xff_import::importedRecordField(rangeName, offsetof(::gamecore::ScrParam, value));
        std::memcpy(&speed, &sb, 4);
        std::memcpy(&range, &rb, 4);
    }
    if (speed != 0.0f)
        arrow->straightTime = range / (speed / 0x1.ccccccp+1f);
    const float vel = speed * 1000.0f / 3600.0f;
    store(arrow->velocity, vmulbc_xyz_x(load(flightDir), qmtc2(vel)));

    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(geomPtr), static_cast<std::int32_t>(arrow->layoutObj), 0,
        const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
    arrow->lws = 0;

    const char* shootDef = nullptr;
    switch (arrow->kind) {
    case kArrowKindBow:
        shootDef = "ScriptAnimationObjDef_ARROW_SHOOT";
        break;
    case kArrowKindHarpoon:
        shootDef = "ScriptAnimationObjDef_HARPOON_SHOOT";
        break;
    case kArrowKindSoundBow:
        shootDef = "ScriptAnimationObjDef_ARROW_SOUND_SHOOT";
        break;
    case kArrowKindBombBow:
        shootDef = "ScriptAnimationObjDef_ARROW_EXP_SHOOT";
        break;
    default:
        break;
    }
    if (shootDef != nullptr)
        arrow->lws = static_cast<std::uint32_t>(::gamecore::_SCRSetupLWS(rd32(resolveImport(shootDef)), spPs2 + 0x80u,
                                                                         kZeroPointPs2, kIdentityQuaternionPs2, 0u));
    if (arrow->lws != 0) {
        ::_SCRStartLWS(arrow->lws, -1, 5, static_cast<std::int32_t>(arrowAddr + 0x9Cu));
        ::manager::SetScriptObjDeleteCallBackFunc(
            ps2ptr<std::uint8_t>(arrow->lws),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearArrowLwsOnDelete), arrowAddr);
    }
}

}  // namespace gamecore
