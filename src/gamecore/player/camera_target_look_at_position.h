#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>

#include "player_start.h"                  // kernel::xff_import rd32 / resolveImport
#include "../../kernel/pad/pad.h"          // kernel::getPadSystem (host pad backend) — leaf #5 seam
#include "../../kernel/math/quaternion.h"  // kernel::SetQuaternionByAxisRotate (0x4000F8B8)
#include "../../kernel/kernel.h"           // kernel::isysGroupForFirst / isysGroupForExit (player-obj fallback)
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace manager {
int GAMEUTIL_get_node_posi_by_id(float* outPos, int objPtr, int nodeId);  // 0x402043c0 (jal 0x43c0)
float GAMEUTIL_get_dist_ratio(float val, float near, float far);          // 0x40208368/420 (jal 0x8368)
float GAMEUTIL_get_interp_value(float a, float b, float t);               // 0x40208488 (jal 0x84d0)
// 0x402436a0 / 0x4026f968: apply a quat to the CharacterClass / LayoutClass root.
void SetCharacterClassRootQuaternionWithInterpolationGeometry(uint8_t* cc, const float* quat);
void SetLayoutClassRootQuaternion(uint8_t* lc, const float* quat);
inline int GAMEUTIL_check_parent_flag(int32_t obj);  // 0x40203D50
}

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);  // 0x40108C28

namespace gamecore {

// Exact port of GAMEUTIL_get_camera_target_look_at_position (RETAIL GAMECORE 0x40108F10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108618 -- container tail offset (no other change)
// UPGRADED: mods -- GAMEUTIL_get_camera_target_look_at_position is hookable
inline void GAMEUTIL_get_camera_target_look_at_position(float* out, std::uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_camera_target_look_at_position, out, obj);
    const ::manager::ScriptCharacterClass* cc =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (cc != nullptr) {
        std::int32_t nodeId = cc->cameraTargetLookAtNodeId;
        ::manager::GAMEUTIL_get_node_posi_by_id(out, static_cast<std::int32_t>(obj), nodeId);  // j 0x43c0
        return;
    }
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x6f1a0
    std::uint32_t qp = lc->posPtr.addr;                                                            // lw 0x134(v0)
    const float* q = ::kernel::ps2mem::ps2ptr<float>(qp);                                          // lq 0(v1)
    out[0] = q[0];
    out[1] = q[1];
    out[2] = q[2];
    out[3] = q[3];  // sq 0(s1)
}

}  // namespace gamecore
