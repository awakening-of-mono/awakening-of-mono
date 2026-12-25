#pragma once
#include "../script/walk_table_dispatch_state.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField
#include <cmath>
#include <cstdint>

// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the C source
// order of (a0 = object, f12..f15) is not decidable from the code.  CHOICE: object first, which
// is what the two ported siblings use and what the five callers in this file now match.
//
// Arity is measured, not assumed: all five call sites set up a0 and f12..f15 (e.g. 0x40182978..
// 0x4018298C), so the prototype takes four floats -- but this body reads only f12 (-> f22) and
// f13 (-> f21).  f14/f15 are never read before being overwritten as scratch.  They are kept as
// named-but-unread parameters so no call site has to drop an argument.
// ============================================================================================

namespace gamecore {
struct ExpressionWork;
}

void set_node_data_expression(float heading, float pitch, float bank, ::gamecore::ExpressionWork* base, int nodeID,
                              int convMode);

namespace gamecore {
// The ten node ids this core writes: sect-0 runtime-linked DATA imports
// (`lui v0,0x0000` + `lw a1,0(v0)`, sym.addr = 0), defined as value cells in
// link/link_globals.cpp.  Reloc sites for THIS copy:
}  // namespace gamecore

// Exact port of buildPlayerExpressionCore (RETAIL GAMECORE 0x4018D2E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40181B40 -- a HARA node first (a2 = 1), and new coefficients for every node
// UPGRADED: mods -- buildPlayerExpressionCore is hookable
// Register map at entry: a0 = obj (-> s0), f12 = yaw (-> f22), f13 = pitch (-> f21).
inline void buildPlayerExpressionCore(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionCore, obj, yaw, pitch, yawScale, pitchScale);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    ::gamecore::ExpressionWork* const objAddr = static_cast<::gamecore::ExpressionWork*>(obj);
    const float fX = yaw;    // f22
    const float fY = pitch;  // f21
    const bool xPos = 0.0f <= fX;
    const bool yPos = 0.0f <= fY;
    float f12;
    float f13;
    float f14;

    // ---- node HARA (0x4018D2E0..0x4018D344) -------------------------------------------------
    f12 = xPos ? fX * -0x1.4p+3f : fX * -0x1.4p+5f;  // -10.0f / -40.0f
    ::set_node_data_expression(f12, 0.0f, 0.0f, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_HARA")), 1);

    // ---- node MUNE (0x4018D34C..0x4018D40C) -------------------------------------------------
    f13 = yPos ? fY * 0x1.dcccccp+3f : 0.0f;                    // 14.9f
    f14 = -(f13 + (xPos ? fX * -0x1.4p+3f : fX * -0x1.4p+5f));  // -10.0f / -40.0f
    f12 = yPos ? fY * -0x1.46p+4f : -(fY * 0x1.2p+4f);          // -20.375f / 18.0f
    f13 = yPos ? fY * 0x1.159168p+4f : -(fY * -0x1.0cp+5f);     // 17.348f / -33.5f
    ::set_node_data_expression(f12, f13, f14, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_MUNE")), 0);

    // ---- node KUBI (0x4018D414..0x4018D4A0) -------------------------------------------------
    f12 = yPos ? fY * -0x1.b5c28ep+0f : -(fY * 0x1p+3f);  // -1.71f / 8.0f
    f13 = yPos ? fY * -0x1.b33332p+1f : 0.0f;             // -3.4f
    // 0x4018D498 `lwc1 f14` reads .rodata 0x40231C18 = 0x80000000.
    f14 = yPos ? -(fY * -0x1.019998p+3f) : -0.0f;  // -8.05f
    ::set_node_data_expression(f12, f13, f14, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_KUBI")), 0);

    // ---- node HEAD (0x4018D4A8..0x4018D548) -------------------------------------------------
    {
        const float fx30 = fX * -0x1.ep+4f;                                       // -30.0f
        f14 = -(yPos ? fY * 0x1.80f5c2p+4f + fx30 : fx30 - fY * 0x1.b33332p+1f);  // 24.06f / 3.4f
    }
    f12 = yPos ? fY * -0x1.1fae14p+4f : -(fY * 0x1.299998p+3f);  // -17.98f / 9.3f
    f13 = yPos ? fY * 0x1.ep+2f : 0.0f;                          // 7.5f
    ::set_node_data_expression(f12, f13, f14, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_HEAD")), 0);

    // ---- node LEFT_SHOULDER (0x4018D550..0x4018D5B8) ----------------------------------------
    f12 = yPos ? fY * -0x1.d8a3d6p+3f : -(fY * 0x1.999998p+2f);  // -14.77f / 6.4f
    f13 = yPos ? fY * 0x1.1fd70ap+4f : 0.0f;                     // 17.99f
    ::set_node_data_expression(f12, f13, 0.0f, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER")), 0);

    // ---- node JOWA_L (0x4018D5C0..0x4018D674) -----------------------------------------------
    f12 = yPos ? fY * 0x1.b0a3d6p+0f : -(fY * 0x1.699998p+4f);    // 1.69f / 22.6f
    f13 = yPos ? fY * 0x1.3e147ap+2f : -(fY * -0x1.4cccccp+1f);   // 4.97f / -2.6f
    f14 = yPos ? -(fY * -0x1.b19998p+4f) : fY * -0x1.4a6666p+5f;  // -27.1f / -41.3f
    ::set_node_data_expression(f12, f13, f14, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_JOWA_L")), 0);

    // ---- node UDE_L (0x4018D67C..0x4018D6B0) ------------------------------------------------
    f13 = yPos ? fY * -0x1.feb85p+2f : 0.0f;  // -7.98f
    ::set_node_data_expression(0.0f, f13, 0.0f, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_UDE_L")), 0);

    // ---- node RIGHT_SHOULDER (0x4018D6B8..0x4018D760) ---------------------------------------
    f12 = yPos ? fY * -0x1.2f0a3cp+4f : -(fY * 0x1.2p+3f);      // -18.94f / 9.0f
    f13 = f12 + (xPos ? fX * -0x1.ep+4f : fX * -0x1.4p+3f);     // -30.0f / -10.0f
    f12 = yPos ? fY * -0x1.76b85p+4f : -(fY * 0x1.199998p+2f);  // -23.42f / 4.4f
    ::set_node_data_expression(f12, f13, 0.0f, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER")), 0);

    // ---- node JOWA_R (0x4018D768..0x4018D81C) -----------------------------------------------
    f12 = yPos ? fY * -0x1.75c28ep+2f : -(fY * 0x1.199998p+4f);  // -5.84f / 17.6f
    f13 = yPos ? fY * -0x1.5322dp+4f : -(fY * 0x1.e66666p+3f);   // -21.196f / 15.2f
    f14 = yPos ? -(fY * 0x1.1e49bap+5f) : fY * 0x1.ecccccp+2f;   // 35.786f / 7.7f
    ::set_node_data_expression(f12, f13, f14, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_JOWA_R")), 0);

    // ---- node HAND_A_R (0x4018D824..0x4018D8B8) -- reached by the TAIL CALL ------------------
    f12 = yPos ? fY * 0x1.26147ap+3f : -(fY * 0x1.1cp+5f);       // 9.19f / 35.5f
    f14 = yPos ? -(fY * -0x1.9d1eb8p+3f) : fY * 0x1.666666p+3f;  // -12.91f / 11.2f
    ::set_node_data_expression(f12, 0.0f, f14, objAddr, rd32(resolveImport("SkelFocusDef_PLAYER_HAND_A_R")), 0);
}

// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the C source
// order of (a0 = object, f12..f15) is not decidable.  CHOICE: object first, matching the two
// ported siblings and the core above.
// ============================================================================================
// Exact port of buildPlayerExpressionType13 (RETAIL GAMECORE 0x4018DD40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401827E8 -- the scale constant is 0x3D32B8C2 (preview 0x3D32B8C1)
// UPGRADED: mods -- buildPlayerExpressionType13 is hookable
inline void buildPlayerExpressionType13(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType13, obj, yaw, pitch, yawScale, pitchScale);
    const float hScaled = yawScale * 0x1.657184p-5f;    // f23, 0x3D32B8C2
    const float hScaledNeg = -hScaled;                  // f26
    const float vScaled = pitchScale * 0x1.657184p-5f;  // f2
    const float vScaledNeg = -vScaled;                  // f0

    float maxX = 1.0f;  // f25
    if (1.0f < yaw) {
        maxX = yaw;
    }
    float minX = -1.0f;  // f24
    if (yaw < -1.0f) {
        minX = yaw;
    }
    float maxY = 0x1.ccccccp-1f;  // f14, 0x3F666666
    if (0x1.ccccccp-1f < pitch) {
        maxY = pitch;
    }
    float minY = -0x1.ccccccp-1f;  // f13, 0xBF666666
    if (pitch < -0x1.ccccccp-1f) {
        minY = pitch;
    }

    float fVert;  // f22
    if (0.0f <= pitch) {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, vScaled, maxY);
    } else {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, minY, vScaledNeg);
        fVert = 1.0f - fVert;
    }
    fVert = ::kernel::powf(fVert, 0x1.8p+0f);  // 0x3FC00000 = 1.5f

    float fHoriz;  // f1
    if (0.0f <= yaw) {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, hScaled, maxX);
        fHoriz = 1.0f - fHoriz;
    } else {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, minX, hScaledNeg);
    }

    float smoothedX = yaw;  // the [sp+0] slot
    if (fHoriz < fVert) {
        float target = hScaledNeg;
        if (0.0f <= yaw) {
            target = hScaled;
        }
        smoothedX = ::manager::GAMEUTIL_get_interp_value(target, yaw, fVert - fHoriz);
    }

    buildPlayerExpressionCore(obj, smoothedX, pitch, yawScale, pitchScale);
}

// Exact port of buildPlayerExpressionType14 (RETAIL GAMECORE 0x4018DF28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401829D0 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// UPGRADED: mods -- buildPlayerExpressionType14 is hookable
inline void buildPlayerExpressionType14(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType14, obj, yaw, pitch, yawScale, pitchScale);
    const float hScaled = yawScale * 0x1.657184p-4f;    // f23, 0x3DB2B8C2
    const float hScaledNeg = -hScaled;                  // f26
    const float vScaled = pitchScale * 0x1.657184p-4f;  // f2
    const float vScaledNeg = -vScaled;                  // f0

    float maxX = 0x1.333332p+0f;  // f25, 0x3F999999
    if (0x1.333332p+0f < yaw) {
        maxX = yaw;
    }
    float minX = -0x1.333332p+0f;  // f24, 0xBF999999
    if (yaw < -0x1.333332p+0f) {
        minX = yaw;
    }
    float maxY = 1.0f;  // f14, 0x3F800000
    if (1.0f < pitch) {
        maxY = pitch;
    }
    float minY = -1.0f;  // f13, 0xBF800000
    if (pitch < -1.0f) {
        minY = pitch;
    }

    float fVert;  // f22
    if (0.0f <= pitch) {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, vScaled, maxY);
    } else {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, minY, vScaledNeg);
        fVert = 1.0f - fVert;
    }
    fVert = ::kernel::powf(fVert, 0x1.8p+0f);  // 0x3FC00000 = 1.5f

    float fHoriz;  // f1
    if (0.0f <= yaw) {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, hScaled, maxX);
        fHoriz = 1.0f - fHoriz;
    } else {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, minX, hScaledNeg);
    }

    float smoothedX = yaw;  // the [sp+0] slot
    if (fHoriz < fVert) {
        float target = hScaledNeg;
        if (0.0f <= yaw) {
            target = hScaled;
        }
        smoothedX = ::manager::GAMEUTIL_get_interp_value(target, yaw, fVert - fHoriz);
    }

    buildPlayerExpressionCore(obj, smoothedX, pitch, yawScale, pitchScale);
}

// Exact port of buildPlayerExpressionType16 (RETAIL GAMECORE 0x4018E110)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40182BB8 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// UPGRADED: mods -- buildPlayerExpressionType16 is hookable
inline void buildPlayerExpressionType16(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType16, obj, yaw, pitch, yawScale, pitchScale);
    const float hScaled = yawScale * 0x1.657184p-4f;    // f23, 0x3DB2B8C2
    const float hScaledNeg = -hScaled;                  // f26
    const float vScaled = pitchScale * 0x1.657184p-4f;  // f2
    const float vScaledNeg = -vScaled;                  // f0

    float maxX = 0x1.333332p+0f;  // f25, 0x3F999999
    if (0x1.333332p+0f < yaw) {
        maxX = yaw;
    }
    float minX = -0x1.333332p+0f;  // f24, 0xBF999999
    if (yaw < -0x1.333332p+0f) {
        minX = yaw;
    }
    float maxY = 1.0f;  // f14, 0x3F800000
    if (1.0f < pitch) {
        maxY = pitch;
    }
    float minY = -1.0f;  // f13, 0xBF800000
    if (pitch < -1.0f) {
        minY = pitch;
    }

    float fVert;  // f22
    if (0.0f <= pitch) {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, vScaled, maxY);
    } else {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, minY, vScaledNeg);
        fVert = 1.0f - fVert;
    }
    fVert = ::kernel::powf(fVert, 0x1.8p+0f);  // 0x3FC00000 = 1.5f

    float fHoriz;  // f1
    if (0.0f <= yaw) {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, hScaled, maxX);
        fHoriz = 1.0f - fHoriz;
    } else {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, minX, hScaledNeg);
    }

    float smoothedX = yaw;  // the [sp+0] slot
    if (fHoriz < fVert) {
        float target = hScaledNeg;
        if (0.0f <= yaw) {
            target = hScaled;
        }
        smoothedX = ::manager::GAMEUTIL_get_interp_value(target, yaw, fVert - fHoriz);
    }

    buildPlayerExpressionCore(obj, smoothedX, pitch, yawScale, pitchScale);
}

// Exact port of buildPlayerExpressionType18 (RETAIL GAMECORE 0x4018E2F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40182DA0 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// UPGRADED: mods -- buildPlayerExpressionType18 is hookable
inline void buildPlayerExpressionType18(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType18, obj, yaw, pitch, yawScale, pitchScale);
    const float hScaled = yawScale * 0x1.657184p-4f;    // f23, 0x3DB2B8C2
    const float hScaledNeg = -hScaled;                  // f26
    const float vScaled = pitchScale * 0x1.657184p-4f;  // f2
    const float vScaledNeg = -vScaled;                  // f0

    float maxX = 0x1.333332p+0f;  // f25, 0x3F999999
    if (0x1.333332p+0f < yaw) {
        maxX = yaw;
    }
    float minX = -0x1.333332p+0f;  // f24, 0xBF999999
    if (yaw < -0x1.333332p+0f) {
        minX = yaw;
    }
    float maxY = 1.0f;  // f14, 0x3F800000
    if (1.0f < pitch) {
        maxY = pitch;
    }
    float minY = -1.0f;  // f13, 0xBF800000
    if (pitch < -1.0f) {
        minY = pitch;
    }

    float fVert;  // f22
    if (0.0f <= pitch) {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, vScaled, maxY);
    } else {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, minY, vScaledNeg);
        fVert = 1.0f - fVert;
    }
    fVert = ::kernel::powf(fVert, 0x1.8p+0f);  // 0x3FC00000 = 1.5f

    float fHoriz;  // f1
    if (0.0f <= yaw) {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, hScaled, maxX);
        fHoriz = 1.0f - fHoriz;
    } else {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, minX, hScaledNeg);
    }

    float smoothedX = yaw;  // the [sp+0] slot
    if (fHoriz < fVert) {
        float target = hScaledNeg;
        if (0.0f <= yaw) {
            target = hScaled;
        }
        smoothedX = ::manager::GAMEUTIL_get_interp_value(target, yaw, fVert - fHoriz);
    }

    buildPlayerExpressionCore(obj, smoothedX, pitch, yawScale, pitchScale);
}

// Exact port of buildPlayerExpressionType20 (RETAIL GAMECORE 0x4018E4E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40182F88 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// UPGRADED: mods -- buildPlayerExpressionType20 is hookable
inline void buildPlayerExpressionType20(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType20, obj, yaw, pitch, yawScale, pitchScale);
    const float hScaled = yawScale * 0x1.657184p-4f;    // f23, 0x3DB2B8C2
    const float hScaledNeg = -hScaled;                  // f26
    const float vScaled = pitchScale * 0x1.657184p-4f;  // f2
    const float vScaledNeg = -vScaled;                  // f0

    float maxX = 0x1.333332p+0f;  // f25, 0x3F999999
    if (0x1.333332p+0f < yaw) {
        maxX = yaw;
    }
    float minX = -0x1.333332p+0f;  // f24, 0xBF999999
    if (yaw < -0x1.333332p+0f) {
        minX = yaw;
    }
    float maxY = 1.0f;  // f14, 0x3F800000
    if (1.0f < pitch) {
        maxY = pitch;
    }
    float minY = -1.0f;  // f13, 0xBF800000
    if (pitch < -1.0f) {
        minY = pitch;
    }

    float fVert;  // f22
    if (0.0f <= pitch) {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, vScaled, maxY);
    } else {
        fVert = ::manager::GAMEUTIL_get_dist_ratio(pitch, minY, vScaledNeg);
        fVert = 1.0f - fVert;
    }
    fVert = ::kernel::powf(fVert, 0x1.8p+0f);  // 0x3FC00000 = 1.5f

    float fHoriz;  // f1
    if (0.0f <= yaw) {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, hScaled, maxX);
        fHoriz = 1.0f - fHoriz;
    } else {
        fHoriz = ::manager::GAMEUTIL_get_dist_ratio(yaw, minX, hScaledNeg);
    }

    float smoothedX = yaw;  // the [sp+0] slot
    if (fHoriz < fVert) {
        float target = hScaledNeg;
        if (0.0f <= yaw) {
            target = hScaled;
        }
        smoothedX = ::manager::GAMEUTIL_get_interp_value(target, yaw, fVert - fHoriz);
    }

    buildPlayerExpressionCore(obj, smoothedX, pitch, yawScale, pitchScale);
}
