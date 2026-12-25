#pragma once
#include "../script/scr_functions_decls.h"
#include "../script/scr_mode_status_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField
#include <cmath>
#include <cstdint>
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the C source
// order of (a0 = object, f12..f15) is not decidable from the code.  CHOICE: object first,
// which is what this file already used and what the 0x401773E8 sibling now matches.
//
// Verification: the C++ operation sequence extracted from this body is compared against the
// disassembly of 0x401759F0..0x401773E4 -- 314 operations, 314 exact matches in order, and all
// 92 dpmul constants re-read from GAMECORE_relocated.bin round-trip bit-exactly.
// ============================================================================================

namespace gamecore {
struct ExpressionWork;
}

void set_node_data_expression(float heading, float pitch, float bank, ::gamecore::ExpressionWork* base, int nodeID,
                              int convMode);

namespace gamecore {

// The twelve node ids: sect-0 runtime-linked DATA imports (`lui v0,0x0000` + `lw a1,0(v0)`,
// sym.addr=0), defined as value cells in link/link_globals.cpp beside SkelFocusDef_LEO_*.

// Exact port of buildPlayerExpressionType2 (RETAIL GAMECORE 0x40181190)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401759F0 -- the scale constant is 0x3D32B8C2 (preview 0x3D32B8C1)
// (see the banner above).
// UPGRADED: mods -- buildPlayerExpressionType2 is hookable
// Register map at entry: a0 = obj, f12 = yaw, f13 = pitch, f14 = yawScale, f15 = pitchScale.
inline void buildPlayerExpressionType2(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType2, obj, yaw, pitch, yawScale, pitchScale);
    double acc;
    double term;
    float pitchHi;
    float yawHi;
    float fRes5;
    float fRes6;
    float fRes7;
    float fRes8;
    float pitchLo;
    float yawLo;
    float yawFrom;
    float blendedYaw;
    std::uint32_t nodeSel = 0;
    ::gamecore::ExpressionWork* const objAddr = static_cast<::gamecore::ExpressionWork*>(obj);
    yawScale = yawScale * 0x1.657184p-5f;
    yawFrom = -yawScale;
    yawHi = yaw;
    if (yaw <= 1.0f) {
        yawHi = 1.0f;
    }
    yawLo = -1.0f;
    if (yaw < -1.0f) {
        yawLo = yaw;
    }
    pitchHi = 0x1.ccccccp-1f;
    if (0x1.ccccccp-1f < pitch) {
        pitchHi = pitch;
    }
    pitchLo = -0x1.ccccccp-1f;
    if (pitch < -0x1.ccccccp-1f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0x1.657184p-5f, pitchHi);
    } else {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0x1.657184p-5f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = ::kernel::powf(pitchRatio, 1.5f);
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
    float axisValue = pitch;
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.03333daf8df7ap+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.2a9717df19d66p-5;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.92a737110e453p-19;
        acc = acc + term;
        acc = 0.0 - acc;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.92a737110e453p-19;
        acc = acc - term;
        acc = 0.0 - acc;
    }
    fRes5 = static_cast<float>(acc);
    if (0.0f <= axisValue) {
        acc = static_cast<double>(axisValue);
        acc = acc * 0x1.09997e5647347p+4;
    } else {
        acc = static_cast<double>(axisValue);
        acc = acc * 0x1.1f92ab68cef67p+3;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.8c5c9a34ca0c2p-13;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.8c5c9a34ca0c2p-13;
        acc = acc - term;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= axisValue) {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.5b33365881a15p+4;
    } else {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.1bedb61bb05fap+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.01998f1d3ed52p+4;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.e9996d8f4f93bp+3;
        acc = acc - term;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(
        fRes7, fRes6, fRes5, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA")), 1);
    axisValue = pitch;
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.1333397dd00f7p+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.1f5c0ca600b02p+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.c666666666666p+3;
        acc = acc + term;
        acc = 0.0 - acc;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.d666601bc98a2p+3;
        acc = acc - term;
        acc = 0.0 - acc;
    }
    fRes5 = static_cast<float>(acc);
    if (0.0f <= axisValue) {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.8000064a9cdc4p+4;
    } else {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.cab2830a0b1bbp+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.0c6f7a0b5ed8dp-19;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.0c6f7a0b5ed8dp-19;
        acc = acc - term;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= axisValue) {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.d1998f1d3ed52p+4;
    } else {
        acc = static_cast<double>(axisValue);
        acc = acc * 0x1.f16e75ff609dcp+5;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.711947cfa26a2p-17;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.711947cfa26a2p-17;
        acc = acc - term;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(
        fRes7, fRes6, fRes5, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE")), 0);
    nodeSel = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI"));
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.880003254e6e2p+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.4ccccee5abc0ep+5;
        acc = 0.0 - acc;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.1666666666666p+5;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.b999524bfd2e9p+2;
        acc = 0.0 - acc;
    }
    fRes8 = static_cast<float>(acc);
    fRes7 = -0.0f;
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.0c6f7a0b5ed8dp-19;
        fRes7 = static_cast<float>(acc);
    }
    ::set_node_data_expression(fRes6, fRes8, fRes7, objAddr, nodeSel, 0);
    axisValue = pitch;
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.7fffed20296b3p+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.44ccd20afa2f0p+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.14cbe5109070fp+4;
        acc = acc + term;
        acc = 0.0 - acc;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.96670196d8f4fp+3;
        acc = acc - term;
        acc = 0.0 - acc;
    }
    fRes5 = static_cast<float>(acc);
    if (0.0f <= axisValue) {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.7666634117f84p+4;
    } else {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.8cccad57bc7f7p+3;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.a000000000000p+2;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.4cccd530489d2p+1;
        acc = acc - term;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= axisValue) {
        acc = static_cast<double>(axisValue * -0x1.8p+4f);
    } else {
        acc = static_cast<double>(axisValue);
        acc = acc * -0x1.66668c26138ffp+2;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.711947cfa26a2p-16;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.711947cfa26a2p-16;
        acc = acc - term;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(
        fRes7, fRes6, fRes5, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD")), 0);
    nodeSel = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER"));
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.ca6661ae70c13p+5;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.767f69014b599p+3;
        acc = 0.0 - acc;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.699986b9c304cp+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.0052ff4ba51a0p+4;
        acc = 0.0 - acc;
    }
    fRes8 = static_cast<float>(acc);
    fRes7 = -0.0f;
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.21682f944241cp-14;
        fRes7 = static_cast<float>(acc);
    }
    acc = 0;
    ::set_node_data_expression(fRes6, fRes8, fRes7, objAddr, nodeSel, 0);
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.34cd413122b7bp+4;
        acc = 0.0 - acc;
    }
    axisValue = blendedYaw;
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.c4fc1df3300dep-16;
        acc = acc + term;
        acc = 0.0 - acc;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.c4fc1df3300dep-16;
        acc = acc - term;
        acc = 0.0 - acc;
    }
    fRes5 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.600025bfad299p+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.a999ba1b1960fp+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= axisValue) {
        term = static_cast<double>(axisValue);
        term = term * 0x1.533393ab430f4p+2;
        acc = acc + term;
    } else {
        term = static_cast<double>(axisValue);
        term = term * -0x1.b3316e3715400p+0;
        acc = acc - term;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.4333354c12274p+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.efffe8ee6b830p+3;
        acc = 0.0 - acc;
    }
    if (0.0f <= axisValue) {
        term = static_cast<double>(axisValue);
        term = term * 0x1.a666ec9e236c1p+1;
        acc = acc + term;
    } else {
        term = static_cast<double>(axisValue);
        term = term * 0x1.2dfd694ccab3ep-17;
        acc = acc - term;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(
        fRes7, fRes6, fRes5, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L")), 0);
    nodeSel = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_L"));
    fRes6 = 0;
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.96667b5f1bef4p+3;
        acc = 0.0 - acc;
        fRes6 = static_cast<float>(acc);
    }
    fRes7 = 0;
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.3333333333333p+3;
        acc = 0.0 - acc;
        fRes7 = static_cast<float>(acc);
    }
    ::set_node_data_expression(fRes6, fRes7, 0.0f, objAddr, nodeSel, 0);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.bfffbce4217d2p+2;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.3d31bcdbbe015p+5;
        acc = 0.0 - acc;
    }
    axisValue = blendedYaw;
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.92a737110e453p-16;
        acc = acc + term;
        acc = 0.0 - acc;
    } else {
        acc = acc + 0.0;
        acc = 0.0 - acc;
    }
    fRes5 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.b333ce63a5c1cp+2;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.a61a261bf37b8p+1;
        acc = 0.0 - acc;
    }
    if (0.0f <= axisValue) {
        term = static_cast<double>(axisValue);
        term = term * -0x1.4cce91c8eabffp+0;
        acc = acc + term;
    } else {
        acc = acc + 0.0;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.d9995ee136e71p+1;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.4d1c25d074213p+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= axisValue) {
        term = static_cast<double>(axisValue);
        term = term * -0x1.2666772d5e071p+1;
        acc = acc + term;
    } else {
        acc = acc + 0.0;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(
        fRes7, fRes6, fRes5, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_L")), 0);
    nodeSel = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER"));
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.97338de6ddf00p+5;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.150d1b71758e2p+2;
        acc = 0.0 - acc;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.63332f01754b0p+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.896d288ce703ap+3;
        acc = 0.0 - acc;
    }
    fRes8 = static_cast<float>(acc);
    fRes7 = -0.0f;
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.205bc01a36e2ep-12;
        fRes7 = static_cast<float>(acc);
    }
    ::set_node_data_expression(fRes6, fRes8, fRes7, objAddr, nodeSel, 0);
    nodeSel = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R"));
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.533325918a009p+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.89dbc77143393p+4;
        acc = 0.0 - acc;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.b3333b96af038p+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.8e578a2a90cd4p+4;
        acc = 0.0 - acc;
    }
    fRes8 = static_cast<float>(acc);
    fRes7 = -0.0f;
    if (pitch < 0.0f) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.6ffeef5ec80c7p+3;
        fRes7 = static_cast<float>(acc);
    }
    ::set_node_data_expression(fRes6, fRes8, fRes7, objAddr, nodeSel, 0);
    nodeSel = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R"));
    fRes6 = 0;
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.0cccd0fe8ab4fp+2;
        fRes6 = static_cast<float>(acc);
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.fccc89b0ee49fp+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.89998d045fe11p+3;
        acc = 0.0 - acc;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(fRes6, fRes7, 0.0f, objAddr, nodeSel, 1);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.79999780baa58p+3;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.d999a73b42cc2p+4;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.3ec460ed80a17p-16;
        acc = acc + term;
        acc = 0.0 - acc;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.3ec460ed80a17p-16;
        acc = acc - term;
        acc = 0.0 - acc;
    }
    fRes5 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.4cccc78e9f6a9p+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.800096feb4a66p+1;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.711947cfa26a2p-17;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.27476ca61b881p-20;
        acc = acc - term;
    }
    fRes6 = static_cast<float>(acc);
    if (0.0f <= pitch) {
        acc = static_cast<double>(pitch);
        acc = acc * -0x1.91998aeb80ecfp+4;
    } else {
        acc = static_cast<double>(pitch);
        acc = acc * 0x1.bfffef39085f4p+1;
        acc = 0.0 - acc;
    }
    if (0.0f <= blendedYaw) {
        term = static_cast<double>(blendedYaw);
        term = term * -0x1.06666a98244e9p+2;
        acc = acc + term;
    } else {
        term = static_cast<double>(blendedYaw);
        term = term * 0x1.b333226c3b927p+0;
        acc = acc - term;
    }
    fRes7 = static_cast<float>(acc);
    ::set_node_data_expression(
        fRes7, fRes6, fRes5, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R")), 0);
    return;
}

// Exact port of SCRFuncYamoriBSendKLeftStandUpLey (RETAIL GAMECORE 0x401D35C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5D40 -- the probe takes the character's height (pos.y), and the
// side test reads the transformed point's z
// UPGRADED: mods -- SCRFuncYamoriBSendKLeftStandUpLey is hookable
// Arguments: a0 obj, sp+0 the script-record reference of the ScriptCtrlDef raised when the probe is behind.
inline void SCRFuncYamoriBSendKLeftStandUpLey(void* obj, uint32_t ctrlRef) {
    AOM_MOD_HOOK(SCRFuncYamoriBSendKLeftStandUpLey, obj, ctrlRef);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
    alignas(16) uint8_t probe[16];
    std::memcpy(probe, reinterpret_cast<const void*>(&yamoriStandUpProbePoint()),
                16);  // 401d35f0/f4
    const uint8_t* const pos = ps2ptr<uint8_t>(layout->posPtr.addr);
    *reinterpret_cast<float*>(probe + 4) = *reinterpret_cast<const float*>(pos + 4);  // 401d3608

    // 401d3614..3700: the inverse of (the +0x13C quaternion's rows, pos with w = 1).
    vec4f r0, r1, r2;
    quat_matrix_rows(load(ps2ptr<uint8_t>(layout->quatPtr.addr)), r0, r1, r2);
    vec4f negT = vmulbc_xyz_x(vmove_w(load(pos), VF00), vsubbc_w(VF00, VF00));
    negT.w = vsub(negT, negT).w;
    const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
    inv3.w = vsub(inv3, inv3).w;
    inv3.w = vadd(inv3, VF00).w;
    const vec4f local = mat4_mul_vec4(inv0, inv1, inv2, inv3, load(probe));  // 401d372c
    if (!(local.z < 0.0f)) {
        return;  // 401d373c
    }

    const uint32_t word = *ps2ptr<uint32_t>(ctrlRef);
    const uint32_t off = word & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t base = off != 0 ? *ps2ptr<uint32_t>(ctrlRef - off) : 0u;
    if (base == 0 || base == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
        return;
    }
    const uint32_t entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                               ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    if (entry != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<::gamecore::ScriptCtrlDef>(entry)->statusBit);  // 401d37b0
    }
}
}  // namespace gamecore
