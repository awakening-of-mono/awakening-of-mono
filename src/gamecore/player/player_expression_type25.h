#pragma once
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField
#include <cmath>

extern float horse_hoist_sword(float p1, float p2, float p3, float p4, float p5, float p6, float p7, float p8);
namespace gamecore {
struct ExpressionWork;
}

void set_node_data_expression(float heading, float pitch, float bank, ::gamecore::ExpressionWork* base, int nodeID,
                              int convMode);

// Skeleton focus definitions for player body parts (runtime-linked DATA imports)
namespace gamecore {}

// Exact port of buildPlayerExpressionType25 (PREVIEW GAMECORE 0x40181190)
// Name invented: not in the binary
// UPGRADED: mods -- buildPlayerExpressionType25 is hookable
// Sets up skeleton focus expression data for 10 player body parts.
// Computes interpolated values, then calls horse_hoist_sword 3x per node to get coordinates,
// followed by set_node_data_expression to store them.
inline void buildPlayerExpressionType25(float yaw, float pitch, float yawScale, float pitchScale,
                                        ::gamecore::ExpressionWork* base) {
    AOM_MOD_HOOK(buildPlayerExpressionType25, yaw, pitch, yawScale, pitchScale, base);
    float pitchHi;
    float yawHi;
    float yawFrom;
    float blendedYaw;

    yawScale = yawScale * 0.0f;
    yawFrom = -yawScale;
    yawHi = yaw;
    if (yaw <= 1.15f) {
        yawHi = 1.15f;
    }
    float yawLo = -1.15f;
    if (yaw < -1.15f) {
        yawLo = yaw;
    }
    pitchHi = 0.9f;
    if (0.9f < pitch) {
        pitchHi = pitch;
    }
    float pitchLo = -0.9f;
    if (pitch < -0.9f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0.0f, pitchHi);
    } else {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0.0f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = std::powf(pitchRatio, 1.0f);
    float yawRatio;
    if (0.0f <= yaw) {
        yawRatio = ::manager::GAMEUTIL_get_dist_ratio(yaw, yawScale, yawHi);
        yawRatio = 1.0f - yawRatio;
    } else {
        yawRatio = ::manager::GAMEUTIL_get_dist_ratio(yaw, yawLo, yawFrom);
    }
    blendedYaw = yaw;
    if (yawRatio < pitchRatio) {
        if (0.0f <= yaw) {
            yawFrom = yawScale;
        }
        blendedYaw = ::manager::GAMEUTIL_get_interp_value(yawFrom, yaw, pitchRatio - yawRatio);
    }

    // Node 1: PLAYER_HARA
    float v1 = ::horse_hoist_sword(10.6f, 10.6f, -0.88f, 0.0f, -9.0f, 14.8f, pitch, blendedYaw);
    float v2 = ::horse_hoist_sword(-4.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    float v3 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v1, v2, -v3, base, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA")),
        0);

    // Node 2: PLAYER_MUNE
    float v4 = ::horse_hoist_sword(8.9f, 20.2f, 0.0f, -12.4f, -8.6f, 2.45f, pitch, blendedYaw);
    float v5 = ::horse_hoist_sword(0.0f, 0.0f, -20.5f, -20.5f, -7.7f, -4.9f, pitch, blendedYaw);
    float v6 = ::horse_hoist_sword(6.7f, 6.7f, 0.0f, 21.0f, -23.1f, 39.6f, pitch, blendedYaw);
    ::set_node_data_expression(
        v4, v5, -v6, base, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE")),
        0);

    // Node 3: PLAYER_KUBI
    float v7 = ::horse_hoist_sword(0.0f, 0.0f, -5.1f, 12.3f, 0.0f, 0.0f, pitch, blendedYaw);
    float v8 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    float v9 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v7, v8, -v9, base, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI")),
        0);

    // Node 4: PLAYER_HEAD
    float v10 = ::horse_hoist_sword(0.0f, -5.1f, 2.5f, -5.1f, 0.0f, 6.7f, pitch, blendedYaw);
    float v11 = ::horse_hoist_sword(17.5f, 29.8f, 0.0f, 0.0f, 0.0f, 1.8f, pitch, blendedYaw);
    float v12 = ::horse_hoist_sword(0.0f, 0.0f, 8.1f, 8.1f, -32.45f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v10, v11, -v12, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD")), 0);

    // Node 5: PLAYER_RIGHT_SHOULDER
    float v13 = ::horse_hoist_sword(7.2f, 22.0f, -12.4f, -25.7f, 0.0f, 0.0f, pitch, blendedYaw);
    float v14 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 11.6f, pitch, blendedYaw);
    float v15 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v13, v14, -v15, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER")), 0);

    // Node 6: PLAYER_JOWA_R
    float v16 = ::horse_hoist_sword(0.0f, -20.3f, -17.8f, -17.75f, 0.0f, -18.8f, pitch, blendedYaw);
    float v17 = ::horse_hoist_sword(5.2f, 7.4f, -11.8f, -50.8f, 8.3f, -4.5f, pitch, blendedYaw);
    float v18 = ::horse_hoist_sword(-27.7f, 0.0f, 0.0f, 0.0f, -29.0f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v16, v17, -v18, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R")), 0);

    // Node 7: PLAYER_UDE_R
    float v19 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    float v20 = ::horse_hoist_sword(0.0f, -9.8f, 27.3f, 0.0f, 33.1f, 20.3f, pitch, blendedYaw);
    float v21 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v19, v20, -v21, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R")), 1);

    // Node 8: PLAYER_HAND_A_R
    float v22 = ::horse_hoist_sword(2.6f, 22.1f, 11.7f, -20.0f, -24.3f, -18.0f, pitch, blendedYaw);
    float v23 = ::horse_hoist_sword(9.9f, -14.6f, 21.0f, -32.6f, -1.35f, 25.6f, pitch, blendedYaw);
    float v24 = ::horse_hoist_sword(-31.8f, -62.2f, -30.77f, 15.9f, -29.5f, 12.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v22, v23, -v24, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R")), 0);

    // Node 9: PLAYER_LEFT_SHOULDER
    float v25 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    float v26 = ::horse_hoist_sword(0.0f, 10.6f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    float v27 = ::horse_hoist_sword(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    ::set_node_data_expression(
        v25, v26, -v27, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER")), 0);

    // Node 10: PLAYER_JOWA_L
    float v28 = ::horse_hoist_sword(0.0f, -3.2f, -14.8f, -14.8f, -10.3f, 12.3f, pitch, blendedYaw);
    float v29 = ::horse_hoist_sword(8.6f, 17.9f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    float v30 = ::horse_hoist_sword(0.0f, 25.1f, 13.8f, 13.8f, 14.8f, 28.4f, pitch, blendedYaw);
    ::set_node_data_expression(
        v28, v29, -v30, base,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L")), 0);
}
