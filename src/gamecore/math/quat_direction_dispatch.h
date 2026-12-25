#pragma once

#include <cstdint>
#include <cmath>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../player/player_start.h"             // importedRecordField (import fix-up)
#include "../ai/ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

// Unknown GAMECORE functions in 0x4019dxxx range

// Exact port of computeQuatDirectionAndDispatch (RETAIL GAMECORE 0x401AEBC8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019D900 -- the turn is stored at +0x204 and only one under 0.5 drives the
// script turn; a larger one sets the motion +0x1A0 to 44/45; work fields +0x10
// UPGRADED: mods -- computeQuatDirectionAndDispatch is hookable
inline void computeQuatDirectionAndDispatch(std::uintptr_t gexWork, std::uintptr_t dirAddr, int32_t turnMode,
                                            float turnSpeed) {
    AOM_MOD_HOOK(computeQuatDirectionAndDispatch, gexWork, dirAddr, turnMode, turnSpeed);
    using namespace vu0;

    ::gamecore::GexWork* gex = reinterpret_cast<::gamecore::GexWork*>(gexWork);
    uint8_t* dir = reinterpret_cast<uint8_t*>(dirAddr);

    const uintptr_t selfObj = ::kernel::isysGetThisSubThread();  // 401aebf0

    vec4f col0, col1, col2;
    quat_matrix_rows(load(gex->invQuat), col0, col1, col2);  // 401aec0c..64
    const vec4f result = mat4_mul_vec4(col0, col1, col2, VF00, load(dir));
    const float x = result.x;  // 401aec84 lwc1 f1,0(sp)

    // 401aec7c..401aece0: toward the left (6) when x is positive for mode 12, negative otherwise.
    const bool left = (turnMode == 12) ? (0.0f < x) : (x < 0.0f);
    float turn;
    if (left) {
        gex->turn = 6;
        turn = ps2_fmul(-turnSpeed, gex->speedRate);
    } else {
        gex->turn = 7;
        turn = ps2_fmul(turnSpeed, gex->speedRate);
    }
    gex->turnInput = turn;  // 401aece4

    const bool small = (turn < 0.0f) ? (-0.5f < turn) : (turn < 0.5f);  // 401aecf0..401aed24
    if (small) {
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(selfObj)),
                                                ::gamecore::player_start_re::importedRecordField(
                                                    turn < 0.0f ? "ScriptCtrlDef_SCRGoL" : "ScriptCtrlDef_SCRGoR",
                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(selfObj), gex->turnInput);
        return;
    }
    gex->motion = (turn < 0.0f) ? 44 : 45;  // 401aed94
}
