#pragma once

#include "demo_flow_decls.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../effects/arrow_water.h"  // gamecore::EndArrowWater
#include "../player/weapon/arrow_node_struct.h"

extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t dur, std::int32_t mode, std::int32_t flags);

namespace manager {
struct ScriptAnimationClass;
inline ScriptAnimationClass* GetScriptAnimationClass(uint8_t* obj);
}

// Exact port of arrowManagerInit (RETAIL GAMECORE 0x401330F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012E7C8 -- 0xD0 pool linked at +0xC0, one layout object per arrow sized from four base defs, starts the ARROW_EXP_HIT LWS
// UPGRADED: mods -- arrowManagerInit is hookable
inline void arrowManagerInit() {
    AOM_MOD_HOOK(arrowManagerInit);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;

    const int32_t scriptId = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(scriptId)));

    ::gamecore::ArrowNodeList* const active = arrowActiveList();
    ::gamecore::ArrowNodeList* const freeList = arrowFreeList();
    active->count = 0;
    active->head.addr = 0;
    active->tail.addr = 0;
    freeList->count = 0;
    freeList->head.addr = 0;
    freeList->tail.addr = 0;

    uint32_t node = cell::gamecore::arrowNodePool;
    for (int32_t i = 24; i >= 0; --i, node += static_cast<uint32_t>(sizeof(::gamecore::ArrowNode))) {
        if (node != 0) {
            const ::kernel::ps2mem::Ptr32<::gamecore::ArrowNode> tail = freeList->tail;
            if (tail.addr == 0)
                freeList->head.addr = node;
            else
                tail->next.addr = node;
            ps2ptr<::gamecore::ArrowNode>(node)->next.addr = 0;
            freeList->tail.addr = node;
            freeList->count += 1;
        }
    }

    uint32_t config[15] = {};
    config[1] = cell::kernel::ZeroPoint;           // ZeroPoint
    config[2] = cell::kernel::IdentityQuaternion;  // IdentityQuaternion
    config[7] = 1;
    config[11] = 1;

    static thread_local uintptr_t s_layoutInitScratch = ::kernel::ps2mem::createPartition(0x80, 0x40);
    uint64_t* const initBlock = reinterpret_cast<uint64_t*>(s_layoutInitScratch);
    const int32_t initBlockA = static_cast<int32_t>(s_layoutInitScratch);
    constexpr uint32_t kArrowObjName = cell::gamecore::strArrowObj;

    auto def = [&](const char* name) {
        return reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(rd32(resolveImport(name))));
    };

    ::manager::setLayoutClassInitParam(initBlock, kArrowObjName, def("LayoutObjDef_BASE_ARROW"), config);
    int32_t size = ::manager::GetLayoutObjWorkSize(initBlockA) + 633;
    for (int32_t i = 0; i < 3; ++i) {
        const char* const name = (i == 0)   ? "LayoutObjDef_BASE_EXPARROW"
                                 : (i == 1) ? "LayoutObjDef_BASE_SOUNDARROW"
                                            : "LayoutObjDef_BASE_HARPOON";
        ::manager::setLayoutClassInitParam(initBlock, kArrowObjName, def(name), config);
        const int32_t s = ::manager::GetLayoutObjWorkSize(initBlockA) + 633;
        if (size < s)
            size = s;
    }

    arrowPartition() = ::kernel::iosCreatePartition(::kernel::rootPtn, static_cast<size_t>(size * 27));

    const uint64_t expHit = ::gamecore::_SCRSetupLWS(rd32(resolveImport("ScriptAnimationObjDef_ARROW_EXP_HIT")), 0,
                                                     cell::kernel::ZeroVector /* ZeroVector */,
                                                     cell::kernel::IdentityQuaternion /* IdentityQuaternion */, 0);
    arrowExpHitLws() = static_cast<uint32_t>(expHit);
    ::_SCRStartLWS(expHit, -1, 1, 0);

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::arrowProjectileUpdateLoop))),
                                nullptr);
}

// Exact port of arrowFilter (RETAIL GAMECORE 0x40134538)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FB58 -- attribute 0x24000000 is rejected too
// UPGRADED: mods -- arrowFilter is hookable
inline uint32_t arrowFilter(int32_t collResult) {
    AOM_MOD_HOOK(arrowFilter, collResult);
    const uint64_t attr =
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));

    const uint64_t kind = attr & ::manager::kCollisionAttrActionMask;
    const uint64_t surface = attr & ::manager::kCollisionAttrEtcMask;
    const uint64_t group = attr & ::manager::kCollisionAttrCamOptMask;

    if (kind == ::manager::kCollisionActHorseJump || kind == ::manager::kCollisionActFallWall ||
        kind == ::manager::kCollisionActFlyWall || kind == ::manager::kCollisionActBirdWall ||
        kind == ::manager::kCollisionActThruByRolling)
        return 0;
    if (surface == ::manager::kCollisionEtcHorseOnlyStop || surface == ::manager::kCollisionEtcHorseStopPasThrough ||
        surface == ::manager::kCollisionEtcHorseAt || surface == ::manager::kCollisionEtcHorseAt2 ||
        surface == ::manager::kCollisionEtcArrowThrough || surface == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;
    return (group != ::manager::kCollisionCamOptLeave) ? 1u : 0u;
}

// Exact port of releaseArrowNode (RETAIL GAMECORE 0x40131B50), unnamed FUN_40131b50
// Name invented: not in the binary
// UPGRADED: mods -- releaseArrowNode is hookable
inline void releaseArrowNode(uint32_t node) {
    AOM_MOD_HOOK(releaseArrowNode, node);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::ps2mem::Ptr32;
    using ::gamecore::ArrowNode;
    using ::gamecore::ArrowNodeList;

    ArrowNode* const n = ps2ptr<ArrowNode>(node);
    const uint32_t lws = n->lws;
    if (lws != 0 && n->lwsEnded == 0)
        ::kernel::isysRequestDeleteObj(static_cast<int32_t>(lws));
    n->lws = 0;
    n->lwsEnded = 0;
    if (n->waterEffectOn != 0)
        ::gamecore::EndArrowWater(static_cast<int32_t>(n->layoutObj));
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(n->layoutObj));
    if (node == 0)
        return;

    ArrowNodeList* const active = arrowActiveList();
    bool found = false;
    Ptr32<ArrowNode> prev = {0};
    for (Ptr32<ArrowNode> cur = active->head; cur.addr != 0; cur = cur->next) {
        if (cur.addr != node) {
            prev = cur;
            continue;
        }
        if (prev.addr != 0)
            prev->next = n->next;
        if (active->head.addr == node)
            active->head = n->next;
        if (active->tail.addr == node)
            active->tail = prev;
        active->count -= 1;
        found = true;
        break;
    }
    if (!found)
        return;

    ArrowNodeList* const freeList = arrowFreeList();
    const Ptr32<ArrowNode> tail = freeList->tail;
    if (tail.addr == 0)
        freeList->head.addr = node;
    else
        tail->next.addr = node;
    n->next.addr = 0;
    freeList->tail.addr = node;
    freeList->count += 1;
    n->layoutObj = 0;
}

// Exact port of allArrowRelease (RETAIL GAMECORE 0x40134898)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FA08 -- runs only once the partition exists, releases through releaseArrowNode, restarts ARROW_EXP_HIT
// UPGRADED: mods -- allArrowRelease is hookable
inline void allArrowRelease() {
    AOM_MOD_HOOK(allArrowRelease);
    using ::kernel::ps2mem::ps2ptr;

    if (reinterpret_cast<uint32_t&>(arrowPartition()) == 0)
        return;
    for (uint32_t node = arrowActiveHead(); node != 0;) {
        const uint32_t next = ps2ptr<::gamecore::ArrowNode>(node)->next.addr;
        releaseArrowNode(node);
        node = next;
    }
    const uint32_t expHit = arrowExpHitLws();
    if (::manager::GetScriptAnimationClass(ps2ptr<uint8_t>(expHit))->playMode != 1)
        ::_SCRStartLWS(arrowExpHitLws(), -1, 1, 0);
}
