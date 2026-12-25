#pragma once
// The last colossus's shot flash in front of the palm (PC upgrade, setting shot_flash; no PS2 equivalent). Its anime
// table kicks the charge (EVIS_PLS_FLARE, _PARTICLE, _LIGHTNING) and the muzzle (EVIS_PLS_MZL, _RING, _CHIP, _SMOKE)
// on the elbow node, 13 and 15 units along the forearm, which leaves them off the hand, to its side; the shot leaves
// SkelFocusDef_BUDDHA_OPT_ATTACK's node at the wrist (calcDirectionToCamera). With the setting on,
// animeTableKickEffKind's descriptor for an EVIS_PLS_ sheet is moved onto the shot's line from the palm of that hand:
// as far from the palm as the elbow's kick point is, toward the place calcDirectionToCamera aims at, fixed in the hand
// node's frame at the kick. Its rotation is turned so the effect's world rotation at the kick is the one the elbow
// gave it. Only that colossus's shot uses EVIS_PLS_ sheets; its bullet's are not kicked by an anime table.
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../gamecore/boss/boss_chara_work_struct.h"
#include "../../gamecore/boss/missile_work_struct.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/settings_backend.h"
#include "../animation/skel_focus_def_struct.h"
#include "../character/character_class_struct.h"
#include "../geometry/geometry_pointer_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../motion/motion_ik_struct.h"
#include "particle_effect_struct.h"

namespace manager {
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
inline void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, std::int32_t nodeSel,
                                                int flags);
std::uint32_t GetMotionOptionNodeParentId(std::int32_t motData, std::int32_t idx);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
}  // namespace manager
namespace gamecore {
void* GetSCRCharaAIWorkPtr(void* obj);
}  // namespace gamecore

namespace manager::shot_flash {

inline bool isShotFlash(std::int32_t sheet) {
    if (sheet == 0)
        return false;
    const SParticleSheetData* const s = ::kernel::ps2mem::ps2ptr<SParticleSheetData>(static_cast<std::uint32_t>(sheet));
    if (s->name.addr == 0)
        return false;
    return std::strncmp(s->name.get(), "EVIS_PLS_", 9) == 0;
}

// The palm of the hand the shot leaves from, in its hand node's frame: the centroid of the hand node (the child of the
// node the shot's option node hangs from, Bone_WRIST_L -> Bone_HAND_A_L) and of its children, the roots of the four
// fingers and of the thumb. Rigid in the hand node's frame, so it stays in the palm as the hand turns.
inline bool palmOf(std::int32_t obj, std::int32_t shotNode, std::int32_t& hand, float* palm) {
    if (shotNode <= 0 || (static_cast<std::uint32_t>(shotNode) & kMotionOptionNode) == 0)
        return false;
    CharacterClass* const cc =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
    if (cc == nullptr || cc->skeleton == 0)
        return false;
    const SkeletonRec* const sk = ::kernel::ps2mem::ps2ptr<const SkeletonRec>(static_cast<std::uint32_t>(cc->skeleton));
    const SkeletonNode* const nodes = ::kernel::ps2mem::ps2ptr<const SkeletonNode>(sk->nodes);
    const std::int32_t wrist = static_cast<std::int32_t>(GetMotionOptionNodeParentId(
        cc->skeleton, static_cast<std::int32_t>(static_cast<std::uint32_t>(shotNode) & ~kMotionOptionNode)));
    if (wrist < 0 || wrist >= sk->nodeCount)
        return false;
    hand = nodes[wrist].firstChild;
    if (hand < 0 || hand >= sk->nodeCount)
        return false;
    alignas(16) float handQuat[4], handPos[4], q[4], p[4];
    GetMotionNodeQuaternionPosToolCoord(handQuat, handPos, obj, hand, 1);
    float sum[3] = {0.0f, 0.0f, 0.0f};
    int n = 1;  // the hand node's own place, at the origin
    for (std::int32_t c = nodes[hand].firstChild; c >= 0 && c < sk->nodeCount && n <= sk->nodeCount;
         c = nodes[c].nextSibling, ++n) {
        GetMotionNodeQuaternionPosToolCoord(q, p, obj, c, 1);
        for (int i = 0; i < 3; ++i)
            sum[i] += p[i] - handPos[i];
    }
    if (n < 2)
        return false;
    const ::vu0::vec4f d = {sum[0] / n, sum[1] / n, sum[2] / n, 0.0f};
    ::vu0::vec4f r0, r1, r2;
    ::vu0::quat_matrix_rows(::vu0::load(handQuat), r0, r1, r2);
    palm[0] = ::vu0::dot3(d, r0);
    palm[1] = ::vu0::dot3(d, r1);
    palm[2] = ::vu0::dot3(d, r2);
    palm[3] = 1.0f;
    return true;
}

// The line a shot leaving now would take, as calcDirectionToCamera aims it: from the shot node toward the player's
// place, raised by the aim height unless the colossus fires kMissileBuddha.
inline bool shotLine(std::int32_t obj, std::int32_t shotNode, float* dir) {
    const ::gamecore::BuddhaWork* const work = static_cast<const ::gamecore::BuddhaWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    if (work == nullptr)
        return false;
    const LayoutClass* const player = work->scrDataCtrlWork10.playerLayout.get();
    if (player == nullptr || player->posPtr.addr == 0)
        return false;
    const float* const target = player->posPtr.get();
    alignas(16) float q[4], from[4];
    GetMotionNodeQuaternionPosToolCoord(q, from, obj, shotNode, 1);
    const float lift = work->aimMode == ::gamecore::kMissileBuddha ? 0.0f : work->aimHeightOffset;
    const float d[3] = {target[0] - from[0], target[1] + lift - from[1], target[2] - from[2]};
    const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(len > 0.0f))
        return false;
    for (int i = 0; i < 3; ++i)
        dir[i] = d[i] / len;
    return true;
}

inline void alignToShot(GeometryPointer* desc, std::int32_t sheet) {
    if (!::kernel::platform::shotFlashOn())
        return;
    if (desc->state != kGeoPtrObjectNode && desc->state != kGeoPtrNodePosGlobalRot)
        return;
    if (!isShotFlash(sheet))
        return;
    const std::uint32_t def = ::kernel::xff_import::resolveImport("SkelFocusDef_BUDDHA_OPT_ATTACK");
    const std::uint32_t focus = def != 0 ? ::kernel::xff_import::rd32(def) : 0u;
    if (focus == 0)
        return;
    const std::int32_t shotNode = ::kernel::ps2mem::ps2ptr<SkelFocusDef>(focus)->focusNode;
    std::int32_t hand = -1;
    alignas(16) float palm[4];
    if (!palmOf(desc->object, shotNode, hand, palm))
        return;
    float dir[3];
    if (!shotLine(desc->object, shotNode, dir))
        return;
    alignas(16) float kick[4], handQuat[4], handPos[4];
    GetGeometryPointerPosition(kick, desc);
    GetMotionNodeQuaternionPosToolCoord(handQuat, handPos, desc->object, hand, 1);
    ::vu0::vec4f r0, r1, r2;
    ::vu0::quat_matrix_rows(::vu0::load(handQuat), r0, r1, r2);
    const ::vu0::vec4f axes[3] = {r0, r1, r2};
    float palmWorld[3];
    for (int i = 0; i < 3; ++i)
        palmWorld[i] = handPos[i] + palm[0] * (&r0.x)[i] + palm[1] * (&r1.x)[i] + palm[2] * (&r2.x)[i];
    const float out = std::sqrt((kick[0] - palmWorld[0]) * (kick[0] - palmWorld[0]) +
                                (kick[1] - palmWorld[1]) * (kick[1] - palmWorld[1]) +
                                (kick[2] - palmWorld[2]) * (kick[2] - palmWorld[2]));
    const ::vu0::vec4f push = {out * dir[0], out * dir[1], out * dir[2], 0.0f};
    if (desc->state == kGeoPtrObjectNode) {
        alignas(16) float kickQuat[4], kickPos[4];
        GetMotionNodeQuaternionPosToolCoord(kickQuat, kickPos, desc->object, desc->parentNodeId, 1);
        const ::vu0::vec4f world = ::vu0::quat_mul(::vu0::load(desc->position), ::vu0::load(kickQuat));
        const ::vu0::vec4f toHand = {-handQuat[0], -handQuat[1], -handQuat[2], handQuat[3]};
        ::vu0::store(desc->position, ::vu0::quat_mul(world, toHand));
    }
    desc->parentNodeId = hand;
    for (int i = 0; i < 3; ++i)
        desc->localOffset[i] = palm[i] + ::vu0::dot3(push, axes[i]);
    desc->localOffset[3] = 1.0f;
}

}  // namespace manager::shot_flash
