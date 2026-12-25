#pragma once
#include "weapon_hit_attr.h"
#include "../../../kernel/math/ios_math.h"        // ::kernel::iosGetRandom (KERNEL 0x40012050)
#include "../../../kernel/math/vu0_intrinsics.h"  // vu0::load / vu0::vsub (chkNearStickArrow's COP2 block)
#include <cstring>                                // std::memcpy -- the tree's lq/sq quadword idiom
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "arrow_node_struct.h"
#include "arrow_thrust_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

#ifndef arrow_helpers_manager_imports_DECLARED
#define arrow_helpers_manager_imports_DECLARED
namespace manager {
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);                           // MANAGER 0x4026FDE0
void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass);                     // MANAGER 0x40270260
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // MANAGER 0x402AC6B8
inline int32_t ClipCollisionVariableXZSurface(int32_t outBuf, int32_t startPosPtr, int32_t endPosPtr,
                                              int32_t collParams);
}
#endif
#include "../../../kernel/math/ios_math_constants.h"  // ::ZeroVector
// ---------------------------------------------------------------------------

namespace gamecore {

// Exact port of arrowObjThrustParent (RETAIL GAMECORE 0x40134928)
// UPGRADED: mods -- arrowObjThrustParent is hookable
// BUILD: RETAIL.  'arrowObjThrustParent' is named at 0x40134928 in
inline int32_t arrowObjThrustParent(void* parentObj) {
    AOM_MOD_HOOK(arrowObjThrustParent, parentObj);
    // 40134934: sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x62D4.
    int32_t head = reinterpret_cast<int32_t&>(arrowActiveHead());
    const int32_t parent = static_cast<int32_t>(reinterpret_cast<uintptr_t>(parentObj));  // 4013493c s2

    // 40134950: the beq's delay slot (swc1 f20,48(sp)) is a register save only.
    if (head == 0) {
        return 0;  // 401349c4
    }

    do {
        ArrowNode* const node = ::kernel::ps2mem::ps2ptr<ArrowNode>(static_cast<uint32_t>(head));
        // 40134968/70: a0 = *(head + 0x94); 40134974 (delay) s1 = *(head + 0xC0).
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(node->layoutObj))));
        const int32_t next = static_cast<int32_t>(node->next.addr);

        // 40134978/7c: guard on *(layout + 0x124).  40134980 is that beq's delay slot
        // and always runs, so a0 = layout + 0xC0 on both paths.
        if (layout->hasGeometryPointer != 0) {
            const int32_t geom = ::manager::GetGeometryPointerObject(&layout->geometryPointer);  // 40134984
            if (geom == parent) {
                // 40134994: signed half-word.
                const int16_t state = node->state;
                // 40134998 beql (state == 2, delay slot IS the store) and 401349a0
                // bnel (state != 5 leaves; state == 5 falls through to the store at
                // 401349a8).  Both surviving paths store the same value and return 1.
                if (state == kArrowStateStuck || state == kArrowStateHarpoonStuck) {
                    node->stateTime = 180.0f;
                    return 1;  // 401349ac/b0
                }
            }
        }
        head = next;  // 40134990/a4/b8
    } while (head != 0);  // 401349bc

    return 0;  // 401349c4
}

// Exact port of updateArrowThrustWork (RETAIL GAMECORE 0x40213FC0)
// UPGRADED: mods -- updateArrowThrustWork is hookable
inline void updateArrowThrustWork(void* obj, uint8_t* work) {
    AOM_MOD_HOOK(updateArrowThrustWork, obj, work);
    ::gamecore::ArrowThrustWork* const tw = reinterpret_cast<::gamecore::ArrowThrustWork*>(work);
    // 40213fe4/e8: work[0x00] is the source record createArrowThrustWork stored.
    uint8_t* src = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(tw->motList));
    if ((static_cast<uint32_t>(tw->motList)) == 0) {
        return;
    }

    const int32_t count = static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(src)->count);  // 40213ff0 s2
    uint8_t* entry = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(reinterpret_cast<::kernel::SheetHeader*>(src)->dataAdrs));  // 40213ff8 (delay) s0

    // 40213ff4: a0 is still the incoming a0 at this call; 40213ffc reloads it for
    // the second.  Both take the same object.
    uint8_t* const animClass = ::kernel::ps2mem::ps2ptr<uint8_t>(
        reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(reinterpret_cast<uint8_t*>(obj))));  // 40213ff4 -> s3
    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 40214000 -> t0

    if (count <= 0) {  // 4021400c
        return;
    }

    // 40214018: a3 = *(animClass + 0x00) -- the object every entry is matched against.
    const int32_t wanted =
        static_cast<int32_t>(reinterpret_cast<::manager::AnimationClass*>(animClass)->curAnimation.addr);

    for (int32_t i = 0; i < count; ++i, entry += sizeof(::gamecore::SCRArrowThrustMotList)) {  // 40214110/14/18
        // ---- resolve the entry's packed link word ------------------------
        const int32_t word = static_cast<int32_t>(
            reinterpret_cast<::gamecore::SCRArrowThrustMotList*>(entry)->motionRef.word);  // 40214028
        const int32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;                  // 4021402c..34
        int32_t linked;
        if (back == 0) {  // 40214038
            linked = 0;   // 40214048
        } else {
            linked = *reinterpret_cast<int32_t*>(entry - back);  // 4021403c/44
        }

        int32_t resolved;
        const int32_t nullMarker = ::gamecore::DldSysUndefSymbol;
        if (linked == 0 || linked == nullMarker) {  // 4021404c / 40214054
            resolved = 0;                           // 40214078
        } else {
            const int32_t cls = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(linked))->type.addr);  // 4021405c
            const int32_t base = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(linked))->dataAdrs);  // 40214064
            const int32_t idx =
                (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 40214058/60
            const int32_t step = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(cls))->recordSize);  // 40214068
            resolved = base + idx * step;                                                                // 4021406c/74
        }

        if (wanted != resolved) {  // 4021407c
            continue;
        }

        // ---- the matching entry ------------------------------------------
        // 40214094 is the delay slot of a PLAIN beq, so the multiply always runs.
        const float invStretch =
            reinterpret_cast<::manager::AnimationClass*>(animClass)->invMotionStretchRatio;     // 40214084
        float limit = reinterpret_cast<::manager::AnimationClass*>(animClass)->animationFrame;  // 40214088
        limit = limit * invStretch;                                                             // 40214094
        if (charClass->motionShifted == 0) {                                                    // 4021408c/90
            tw->timer = 0.0f;                                                                   // 40214098
        }

        float timer;
        bool respawn = false;
        if (reinterpret_cast<::gamecore::SCRArrowThrustMotList*>(entry)->startFrame <= limit) {        // 4021409c/a0/a4
            const float span = reinterpret_cast<::gamecore::SCRArrowThrustMotList*>(entry)->endFrame;  // 402140ac
            timer = tw->timer;   // 402140bc (delay, always)
            if (span <= 0.0f) {  // 402140b0/b4/b8
                respawn = true;
            } else if (limit <= span) {  // 402140c0/c4
                respawn = true;
            }
            if (respawn && !(timer <= 0.0f)) {  // 402140cc/d0
                respawn = false;
            }
        } else {
            timer = tw->timer;  // 402140a8 (delay)
        }

        if (respawn) {
            arrowObjThrustParent(obj);                 // 402140d8/dc
            const float r = ::kernel::iosGetRandom();  // 402140e0
            timer = reinterpret_cast<::gamecore::SCRArrowThrustMotList*>(entry)->intervalBase +
                    reinterpret_cast<::gamecore::SCRArrowThrustMotList*>(entry)->intervalRandom * r;  // 402140e8..f4
            tw->timer = timer;                                                                        // 402140f8
        }

        // 402140fc / 40214100 / 40214108 -- reached by EVERY path out of the
        // match, including the respawn fall-through.
        tw->timer = timer - gcGlobal()->animeDelta;
        return;  // 40214104
    }
}

// Exact port of createArrowThrustWork (RETAIL GAMECORE 0x40214140):
// UPGRADED: mods -- createArrowThrustWork is hookable
// Initializes arrow thrust work structure: stores motList at work+0, clears work+4.
inline void createArrowThrustWork(void* obj, uint8_t* work, int motList) {
    AOM_MOD_HOOK(createArrowThrustWork, obj, work, motList);
    reinterpret_cast<::gamecore::ArrowThrustWork*>(work)->motList = motList;
    reinterpret_cast<::gamecore::ArrowThrustWork*>(work)->timer = 0.0f;
}

// Exact port of sprWeaponGetMarkerPos (PREVIEW GAMECORE 0x401B4A00)
// UPGRADED: mods -- sprWeaponGetMarkerPos is hookable
//   lui 0x4021 / addiu -22880 = 0x4020A6A0, then lq/sq (sprWeaponSetMarker's position cell).
//   Retail's twin is 0x401CE018, which in PREVIEW is is_boss_interest_mode_game_camera.
inline void sprWeaponGetMarkerPos(void* out) {
    AOM_MOD_HOOK(sprWeaponGetMarkerPos, out);
    std::memcpy(out, ::weaponMarkerPos(), 16);
}

// Exact port of processSubObjectPair (RETAIL GAMECORE 0x40134BA0), unnamed FUN_40134ba0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FF70 -- one layout object at node+0x94
// UPGRADED: mods -- processSubObjectPair is hookable
inline void processSubObjectPair(ArrowNode* node) {
    AOM_MOD_HOOK(processSubObjectPair, node);
    ::manager::UpdateLayoutClassPastGeometry(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(node->layoutObj)));
}

// Exact port of copySubObjectData (RETAIL GAMECORE 0x40134BC0), unnamed FUN_40134bc0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FFB0 -- updates the one layout object, then its velocity = (pos - past) * gcGlobalVar+0x184, zero when gcGlobalVar+0x180 is 0
// UPGRADED: mods -- copySubObjectData is hookable
inline void copySubObjectData(ArrowNode* node) {
    AOM_MOD_HOOK(copySubObjectData, node);
    using namespace vu0;

    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(node->layoutObj));
    ::manager::UpdateLayoutClassGeometry(lc);
    if (gcGlobal()->gameDelta == 0.0f) {
        std::memcpy(lc->velocity, ::ZeroVector, 16);
        return;
    }
    const vec4f d = vsub(load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->posPtr.addr)),
                         load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->prevPosPtr.addr)));
    store(lc->velocity, vmulbc_xyz_x(d, qmtc2(gcGlobal()->gameDeltaInv)));
}

// Exact port of tryFillBufferProcess (RETAIL GAMECORE 0x40134C58), unnamed FUN_40134c58
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130028 -- ClipCollisionVariableXZSurface replaces CheckUnderVariableXZSurface
// UPGRADED: mods -- tryFillBufferProcess is hookable
inline int tryFillBufferProcess(::manager::GeometryPointer* out, const uint8_t* p1, const uint8_t* p2,
                                const uint8_t* collParams) {
    AOM_MOD_HOOK(tryFillBufferProcess, out, p1, p2, collParams);
    static thread_local const std::uintptr_t s_buffer = ::kernel::ps2mem::createPartition(96, 0x10);
    ::manager::GeometryPointer* const buffer = reinterpret_cast<::manager::GeometryPointer*>(s_buffer);
    const int32_t hit = ::manager::ClipCollisionVariableXZSurface(
        static_cast<int32_t>(s_buffer), static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(p1)),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(p2)),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(collParams)));
    if (hit == 0)
        return 0;
    ::manager::CopyGeometryPointer(out, buffer);
    return 1;
}

// Exact port of chkNearStickArrow (RETAIL GAMECORE 0x40134770)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FD88 -- arrow record fields moved, state 6 replaces 7, +0x98 <= 0.5 required
// UPGRADED: mods -- chkNearStickArrow is hookable
inline uint64_t chkNearStickArrow(float radius, uint32_t* outPos, uint8_t* checkPos) {
    AOM_MOD_HOOK(chkNearStickArrow, radius, outPos, checkPos);
    ::kernel::isysGetThisSubThread();
    const float radiusSq = radius * radius;

    int32_t node = reinterpret_cast<int32_t&>(arrowActiveHead());

    while (node != 0) {
        ArrowNode* const n = ::kernel::ps2mem::ps2ptr<ArrowNode>(static_cast<uint32_t>(node));

        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(n->layoutObj));
        const int32_t next = static_cast<int32_t>(n->next.addr);
        const uint16_t raw = static_cast<uint16_t>(n->state);
        const int32_t state = static_cast<int16_t>(raw);

        const bool stuck = (static_cast<uint32_t>(static_cast<int32_t>(raw) - 1) < 2u) || state == 4 ||
                           state == kArrowStateHarpoonStuck || state == kArrowStateFloating;
        if (!stuck) {
            node = next;
            continue;
        }

        uint8_t* pos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(lc->posPtr.addr));

        const vu0::vec4f d = vu0::vsub(vu0::load(pos), vu0::load(checkPos));
        const float sum = d.x * d.x + d.y * d.y + d.z * d.z;

        if (sum < radiusSq && n->stateTime <= 0.5f) {
            std::memcpy(outPos, pos, 16);
            return 1;
        }

        node = next;
    }

    return 0;
}
}  // namespace gamecore