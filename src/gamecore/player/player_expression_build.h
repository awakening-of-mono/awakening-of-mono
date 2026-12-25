#pragma once
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField
#include <cmath>

// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the C source
// order of (a0=object, f12..f15) cannot be recovered from the code.  CHOICE: object first,
// matching the sibling 0x401759F0 in player_expression_type2.h.
// Tie-breaker only; there are no external call sites to keep consistent.
//
// Verification: the C++ call sequence extracted from this body is compared instruction-for-
// instruction against the disassembly of 0x401773E8..0x401792C4 -- 377 operations, 377 exact
// matches (fptodp/dpmul/dpadd/dpsub/dptofp/GAMEUTIL_get_dist_ratio/powf/
// GAMEUTIL_get_interp_value/set_node_data_expression, in order), and all 110 dpmul constants
// re-read from GAMECORE_relocated.bin round-trip bit-exactly through their hex-float literals.
// ============================================================================================

namespace gamecore {
struct ExpressionWork;
}

inline void set_node_data_expression(float heading, float pitch, float bank, ::gamecore::ExpressionWork* base,
                                     int nodeID, int convMode);
inline void set_root_node_data_expression(float heading, float pitch, float bank, float posX, float posY, float posZ,
                                          ::gamecore::ExpressionWork* nodeData);

namespace gamecore {

// Exact port of buildPlayerExpressionType3 (RETAIL GAMECORE 0x40182B88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401773E8 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// (see the banner above).
// UPGRADED: mods -- buildPlayerExpressionType3 is hookable
// Register map at entry: a0 = obj, f12 = yaw, f13 = pitch, f14 = yawScale, f15 = pitchScale.
inline void buildPlayerExpressionType3(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType3, obj, yaw, pitch, yawScale, pitchScale);
    double pitchPart;
    double angle;
    float nodeHeading;
    float nodePitch;
    float nodeBank;
    float pitchHi;
    float yawHi;
    float pitchLo;
    float yawLo;
    float yawFrom;
    float blendedYaw;
    std::uint32_t nodeId = 0;
    ::gamecore::ExpressionWork* const objAddr = static_cast<::gamecore::ExpressionWork*>(obj);

    yawScale = yawScale * 0x1.657184p-4f;
    yawFrom = -yawScale;
    yawHi = yaw;
    if (yaw <= 0x1.333332p+0f) {
        yawHi = 0x1.333332p+0f;
    }
    yawLo = -0x1.333332p+0f;
    if (yaw < -0x1.333332p+0f) {
        yawLo = yaw;
    }
    pitchHi = 1.0f;
    if (1.0f < pitch) {
        pitchHi = pitch;
    }
    pitchLo = -1.0f;
    if (pitch < -1.0f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0x1.657184p-4f, pitchHi);
    } else {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0x1.657184p-4f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = ::kernel::powf(pitchRatio, 1.5f);  // 0x401774e4/e8: lui at,0x3fc0 ; mtc1 at,f13  =>  exponent 1.5f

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

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.32a6d698fe692p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.e31ec3dab5c39p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.d5c31593e5fb7p-17);
    } else {
        angle = 0.0 - (pitchPart + 0.0);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0d4e5d5b24e9cp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.26fb3d8e00086p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.3879c4113c686p-13;
    } else {
        angle = pitchPart + 0.0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.5b3317efe0ce0p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.1bedb61bb05fap+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.ed99d12cadddfp+5;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.3333343fa2ad3p+4;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA")), 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.92c4c37e6f71ap+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.7df8c868b9fdbp+5;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.8ccc9a77e5eaap+2);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.76666ec9e236cp+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.dc45dfa871a3bp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.137c2e33eff19p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.711947cfa26a2p-17;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.20000431bde82p+2;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.f572e6a76965fp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.df81ce6c093d9p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.3332ce89656eep+0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.b3330941c8216p+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.16661b6d43d03p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.b9972474538efp+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.d5c31593e5fb7p-18;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.10000eae18ac9p+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.87fdfe32a0663p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.4ccbc2fc69728p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.d5c31593e5fb7p-18;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI"));
    angle = static_cast<double>(pitch) * -0x1.1c2a023209678p-12;
    if (0.0f <= pitch) {
        angle = 0.0 - angle;
    }
    nodeBank = static_cast<float>(angle);
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.7d6921ccd9620p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.476379b77c02ap+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.0e8858ff75968p-12);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.9999567dbb16cp-1);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.75b2378ab0c88p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.8b64883fd5022p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.6999d66adb402p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.7999999999999p+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.7ec644523f67fp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.6b4d76ab5807fp+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.92a737110e453p-16;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.8cccc25072085p+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD")), 0);

    if (0.0f <= pitch) {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.5054ac29bf162p-10;
    } else {
        pitchPart = static_cast<double>(pitch) * 0x1.5054ac29bf162p-10;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.14d2f5dbb9cf9p-13;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.67ea161e4f765p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.012aa087ca643p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.92a737110e453p-19;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.6b333a8a3f898p+4;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.cbf7564302b40p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.703b70ef56649p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.e68a0d349be8fp-16;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.58f5c0767d34dp+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.ad1f01b866e43p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.c4fc1df3300dep-16;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.6666666666666p+0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.42fd438d1d8a5p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.ef94057082491p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.0c6f7a0b5ed8dp-19;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.a3332f01754b0p+4;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L"));
    if (0.0f <= pitch) {
        angle = 0.0 - static_cast<double>(pitch) * -0x1.1accd530489d2p-3;
    } else {
        angle = static_cast<double>(pitch) * -0x1.3702be8bc169cp+4;
    }
    nodeBank = static_cast<float>(angle);
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_L"));
    nodeHeading = 0.0f;
    if (pitch < 0.0f) {
        nodeHeading = static_cast<float>(0.0 - static_cast<double>(pitch) * -0x1.96667b5f1bef4p+3);
    }
    nodePitch = 0.0f;
    if (pitch < 0.0f) {
        nodePitch = static_cast<float>(0.0 - static_cast<double>(pitch) * -0x1.3333333333333p+3);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, 0.0f, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.bdcec41dd1a21p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.3ceba30121682p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.4f8b588e368f0p-17);
    } else {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.0666601bc98a2p+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.b5daceee0f3cbp+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.a0cb9ecf63800p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4f8b588e368f0p-16;
    } else {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.0000192a73711p+1;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.e12ed783dff3fp+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.4c2978d4fdf3bp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.b43526527a205p-16;
    } else {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.999984a0e410bp+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_L")), 0);

    pitchPart = static_cast<double>(pitch) * 0x1.52b0a6fc58ab9p-7;
    if (pitch < 0.0f) {
        pitchPart = 0.0 - pitchPart;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.81e03f705857ap-16);
    } else {
        angle = 0.0 - (pitchPart + 0.0);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.6939496249a13p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8366dbd72bcb5p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.2666698bb4d48p+5;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.975754b05b7cfp+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.162cd39da1661p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.e68a0d349be8fp-16;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.48c5004fb1183p-4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.72903c8e25c81p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.de26916440f23p-15);
    } else {
        angle = 0.0 - (pitchPart + 0.0);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.b46e06d938151p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8ef4fb549f948p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.d5c31593e5fb7p-16;
    } else {
        angle = pitchPart + 0.0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.577fa0945f9dfp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.8fef73c0c1fc8p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.77cf44765195fp-20;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.d3330941c8216p+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.fd76dfc5cdd50p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8a448adeebb34p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.d3332acfb762dp+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.711947cfa26a2p-17;
    }
    nodePitch = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R"));
    nodeHeading = 0.0f;
    if (0.0f <= pitch) {
        nodeHeading = static_cast<float>(static_cast<double>(pitch) * -0x1.0cccc46950fc7p+2);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, 0.0f, objAddr, nodeId, 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.78ac9d16fc9bcp+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.da1042d8c2a45p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.0c6f7a0b5ed8dp-18);
    } else {
        angle = 0.0 - (pitchPart + 0.0);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.4c71feeb2d0a2p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.82d79d0a67620p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4000346dc5d63p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.33332acfb762dp+2;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.9213ccd0fe8abp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.bc2db61bb05fap+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.92a737110e453p-19;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.8ccccccccccccp+1;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R")), 0);
}

// Exact port of buildPlayerExpressionType7 (RETAIL GAMECORE 0x40187098)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4017B8F8 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// (see the banner above).
// UPGRADED: mods -- buildPlayerExpressionType7 is hookable
// Register map at entry: a0 = obj, f12 = yaw, f13 = pitch, f14 = yawScale, f15 = pitchScale.
inline void buildPlayerExpressionType7(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType7, obj, yaw, pitch, yawScale, pitchScale);
    double pitchPart;
    double yawPart;
    double angle;
    float rootHeading;
    float rootPitch;
    float rootBank;
    float rootX;
    float rootZ;
    float nodeHeading;
    float nodePitch;
    float nodeBank;
    float pitchHi;
    float yawHi;
    std::uint32_t nodeId;
    float pitchLo;
    float yawLo;
    float yawFrom;
    float blendedYaw;
    ::gamecore::ExpressionWork* const objAddr = static_cast<::gamecore::ExpressionWork*>(obj);

    yawScale = yawScale * 0x1.657184p-4f;
    yawFrom = -yawScale;
    yawHi = yaw;
    if (yaw <= 0x1.333332p+0f) {
        yawHi = 0x1.333332p+0f;
    }
    yawLo = -0x1.333332p+0f;
    if (yaw < -0x1.333332p+0f) {
        yawLo = yaw;
    }
    pitchHi = 1.0f;
    if (1.0f < pitch) {
        pitchHi = pitch;
    }
    pitchLo = -1.0f;
    if (pitch < -1.0f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = (float)::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0x1.657184p-4f, pitchHi);
    } else {
        pitchRatio = (float)::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0x1.657184p-4f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = ::kernel::powf(pitchRatio, 1.5f);
    float yawRatio;
    if (0.0f <= yaw) {
        yawRatio = (float)::manager::GAMEUTIL_get_dist_ratio(yaw, yawScale, yawHi);
        yawRatio = 1.0f - yawRatio;
    } else {
        yawRatio = (float)::manager::GAMEUTIL_get_dist_ratio(yaw, yawLo, yawFrom);
    }
    blendedYaw = yaw;
    if (yawRatio < pitchRatio) {
        if (0.0f <= yaw) {
            yawFrom = yawScale;
        }
        blendedYaw = (float)::manager::GAMEUTIL_get_interp_value(yawFrom, yaw, pitchRatio - yawRatio);
    }
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.54c985f06f694p-8;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.02a3486f049a9p-7;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.e29b6b2af1455p-9;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.7d4e09784ec63p-6;
    }
    rootZ = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.4b87bdcf0307fp-6;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.2d3415b1422ccp-8;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.ae2da554b8befp-10;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.3fd0d0678c005p-11;
    }
    rootX = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.7ffffde7210bep+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8ccccccccccccp+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.b3330941c8216p+1;
    }
    rootBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.4666666666666p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.b332d6ece13f4p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.26665e02ea960p+2;
    }
    pitchPart = 0.0;
    rootPitch = static_cast<float>(angle);
    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.06665492ff4bap+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.7ccdc011d3671p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.c8011e42e1262p+4;
    }
    rootHeading = static_cast<float>(angle);
    ::set_root_node_data_expression(rootHeading, rootPitch, rootBank, rootX, 0, rootZ, objAddr);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0333333333333p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.39999aa60913ap+5;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0x1.1d3671ac14c66p-16);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.8cccab3edd8b6p+2);
    }
    nodeBank = static_cast<float>(angle);
    yawPart = static_cast<double>(blendedYaw) * 0x1.b43526527a205p-15;
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * -0x1.3999aa60913a4p+2 + yawPart;
    } else {
        angle = yawPart - static_cast<double>(pitch) * -0x1.2b32bcb5fe542p+5;
    }
    pitchPart = 0.0;
    nodePitch = static_cast<float>(angle);
    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.33332c7d368c8p-2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.0333215fcc187p+4;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA")), 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.b333721d53cddp+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.3cccab3edd8b6p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.a66675147f130p+5);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.433365881a155p+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0000053e2d623p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.46666234a87e3p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.16666a98244e9p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.2000064a9cdc4p+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.00cccccccccccp+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.bcccfbfc6540cp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.8666666666666p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.46666234a87e3p+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.d4ccdea033e78p+4;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.d5c31593e5fb7p-16;
    } else {
        angle = pitchPart + 0.0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.66670e2c12ad8p+0;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.b33313be22e5dp+3;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI"));
    nodeBank = -0.0f;
    if (0.0f <= blendedYaw) {
        nodeBank = static_cast<float>(0.0 - static_cast<double>(blendedYaw) * 0x1.f999ae924f227p+3);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.cccad57bc7f77p-1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.accc7f3493858p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.4cc968943e100p+2);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.97ffe4bcad9adp+4);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.b3338f7985271p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.81e03f705857ap-16;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.00000431bde82p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.81e03f705857ap-16;
    }
    nodePitch = static_cast<float>(angle);
    yawPart = static_cast<double>(blendedYaw) * 0x1.b43526527a205p-16;
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * -0x1.2cccc78e9f6a9p+4 + yawPart;
    } else {
        angle = yawPart - static_cast<double>(pitch) * 0x1.b43526527a205p-16;
    }
    pitchPart = 0.0;
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD")), 0);

    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.083dbc23315d7p-13;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.083dbc23315d7p-13);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.3ffffbce4217dp+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.1e666772d5e07p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.67fff9b56323bp+4;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.a80008637bd05p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.2199817b95a29p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.d9994185058ddp+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER")), 0);

    yawPart = static_cast<double>(blendedYaw) * 0x1.8c5c9a34ca0c2p-13;
    if (0.0f <= pitch) {
        angle = 0.0 - (yawPart + 0.0);
    } else {
        angle = 0.0 - (yawPart - static_cast<double>(pitch) * 0x1.8c5c9a34ca0c2p-13);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.2cccea28fe260p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.9cccda6e75ff6p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4cccab3edd8b6p+1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.73331a08bfc22p+1;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.acccd530489d2p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.6cccd96206855p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.7999934efcbd5p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.8cccdfaca3619p+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.d666666666666p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.d5c31593e5fb7p-17;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.d5c31593e5fb7p-17);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.b3330941c8216p+2);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.c001040bfe3b0p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.599930be0ded2p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4cccf6be37de9p+1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.00014f8b588e3p+0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.199a95421c044p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.6cccab3edd8b6p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.73335d249e44fp+1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.2666dbd72bcb5p+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_L")), 0);

    yawPart = static_cast<double>(blendedYaw) * -0x1.c92ddbdb5d894p-13;
    if (0.0f <= pitch) {
        angle = 0.0 - (yawPart + 0.0);
    } else {
        angle = 0.0 - (yawPart - static_cast<double>(pitch) * -0x1.c92ddbdb5d894p-13);
    }
    pitchPart = 0.0;
    nodeBank = static_cast<float>(angle);
    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.0c6f7a0b5ed8dp-19;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.43331a08bfc22p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.40049667b5f1bp+2;
    }
    nodePitch = static_cast<float>(angle);
    yawPart = static_cast<double>(blendedYaw) * -0x1.ecd4aa10e0221p-13;
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * -0x1.f99996fa82e87p+5 + yawPart;
    } else {
        angle = yawPart - static_cast<double>(pitch) * 0x1.e999e518f3eccp+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER")), 0);

    yawPart = static_cast<double>(blendedYaw) * -0x1.c92ddbdb5d894p-13;
    if (0.0f <= pitch) {
        angle = 0.0 - (static_cast<double>(pitch) * -0x1.07fff25e56cd6p+4 + yawPart);
    } else {
        angle = 0.0 - (yawPart - static_cast<double>(pitch) * -0x1.c92ddbdb5d894p-13);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.27fffac1d29dcp+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.1999b0ab2e169p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.4f8b588e368f0p-17;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.999b0ab2e1693p-1;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.97fff69014b59p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.a6662131a8ef7p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.99998288051c9p+4;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.b800346dc5d63p+4;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.1fffe4bcad9adp+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.d999a1fd1569fp+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.4cccc89b0ee49p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.119a47a9e2bcfp+4;
    }
    nodePitch = static_cast<float>(angle);
    ::set_node_data_expression(
        0, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R")), 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.d333365881a15p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.84ccc89b0ee49p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.cffff36ac6477p+3);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.b43526527a205p-16);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0c6f7a0b5ed8dp-20;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.a6666234a87e3p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.1333269df97aap+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.fffff79c842fap+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.b33354c122749p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.e666234a87e38p+0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4666e43aa79bbp+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.9999567dbb16cp-2;
    }
    pitchPart = 0.0;
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R")), 0);

    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.dccf11b60ae96p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.083dbc23315d7p-14);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.0199cf13cee9dp+4);
    }
    nodeBank = static_cast<float>(angle);
    yawPart = static_cast<double>(blendedYaw) * 0x1.4f8b588e368f0p-13;
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * -0x1.4ccc07aaef2c7p+2 + yawPart;
    } else {
        angle = yawPart - static_cast<double>(pitch) * -0x1.4f8b588e368f0p-13;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.3999c38b04ab6p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.e2584f4c6e6d9p-14;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.0669984a0e410p+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.e2584f4c6e6d9p-14;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_WAIST")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.1199934efcbd5p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.866290eed02cdp+2;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.8e66d9be4cd74p+4);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.a99aa3f034b0ep+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.3332acfb762d8p-1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.3ec460ed80a17p-16;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.3cccad57bc7f7p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.e666b1e5c0b99p+2;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.1199c38b04ab6p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.d996a26e54717p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.800142f61ed5ap+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.4664345cfede9p+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MOMO_L")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.f9996744b2b77p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.433320535c9e6p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.7ccbba12b5e52p+3;
    }
    nodeHeading = 0.0f;
    nodePitch = static_cast<float>(angle);
    ::set_node_data_expression(
        0, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_SUNE_L")), 0);

    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_TOE_L"));
    if (blendedYaw < 0.0f) {
        nodeHeading = static_cast<float>(0.0 - static_cast<double>(blendedYaw) * -0x1.f0002e2328f9fp+3);
    }
    nodePitch = 0.0f;
    if (blendedYaw < 0.0f) {
        nodePitch = static_cast<float>(0.0 - static_cast<double>(blendedYaw) * 0x1.92a737110e453p-16);
    }
    nodeBank = -0.0f;
    if (blendedYaw < 0.0f) {
        nodeBank = static_cast<float>(static_cast<double>(blendedYaw) * -0x1.6fff8769ec2cep+4);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.a000303c07ee0p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.dccce3de6149cp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.96d8f4f93bc0ap-14);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.80010624dd2f1p+3);
    }
    pitchPart = 0.0;
    nodeBank = static_cast<float>(angle);
    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.9998676a7264ap+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.33239a38fbca1p+0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.ccdb59578a2a9p+0;
    }
    pitchPart = 0.0;
    nodePitch = static_cast<float>(angle);
    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.04000c9539b88p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.56669270b06c4p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.633324851a869p+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MOMO_R")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.0000064a9cdc4p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.d001626b2f230p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.0333311a543f1p+3;
    }
    nodeHeading = 0.0f;
    nodePitch = static_cast<float>(angle);
    ::set_node_data_expression(
        0, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_SUNE_R")), 0);

    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_TOE_R"));
    if (pitch < 0.0f) {
        nodeHeading = static_cast<float>(0.0 - static_cast<double>(pitch) * -0x1.b43526527a205p-16);
    }
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * -0x1.9cccbe1eb4202p+3;
    } else {
        angle = 0.0 - static_cast<double>(pitch) * 0x1.67ffb480a5accp+4;
    }
    nodePitch = static_cast<float>(angle);
    nodeBank = -0.0f;
    if (pitch < 0.0f) {
        nodeBank = static_cast<float>(static_cast<double>(pitch) * -0x1.1d3671ac14c66p-16);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);
}

// Exact port of buildPlayerExpressionType9 (RETAIL GAMECORE 0x40189DD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4017E638 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// (see the banner above).
// UPGRADED: mods -- buildPlayerExpressionType9 is hookable
// Register map at entry: a0 = obj, f12 = yaw, f13 = pitch, f14 = yawScale, f15 = pitchScale.
inline void buildPlayerExpressionType9(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType9, obj, yaw, pitch, yawScale, pitchScale);
    double pitchPart;
    double yawPart;
    double angle;
    float nodeHeading;
    float nodePitch;
    float nodeBank;
    float pitchLo;
    float pitchHi;
    float yawHi;
    std::uint32_t nodeId;
    float yawLo;
    float yawFrom;
    float blendedYaw;
    ::gamecore::ExpressionWork* const objAddr = static_cast<::gamecore::ExpressionWork*>(obj);

    yawScale = yawScale * 0x1.657184p-4f;
    yawFrom = -yawScale;
    yawHi = yaw;
    if (yaw <= 0x1.333332p+0f) {
        yawHi = 0x1.333332p+0f;
    }
    yawLo = -0x1.333332p+0f;
    if (yaw < -0x1.333332p+0f) {
        yawLo = yaw;
    }
    pitchHi = 1.0f;
    if (1.0f < pitch) {
        pitchHi = pitch;
    }
    pitchLo = -1.0f;
    if (pitch < -1.0f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = (float)::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0x1.657184p-4f, pitchHi);
    } else {
        pitchRatio = (float)::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0x1.657184p-4f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = ::kernel::powf(pitchRatio, 1.5f);
    float yawRatio;
    if (0.0f <= yaw) {
        yawRatio = (float)::manager::GAMEUTIL_get_dist_ratio(yaw, yawScale, yawHi);
        yawRatio = 1.0f - yawRatio;
    } else {
        yawRatio = (float)::manager::GAMEUTIL_get_dist_ratio(yaw, yawLo, yawFrom);
    }
    blendedYaw = yaw;
    if (yawRatio < pitchRatio) {
        if (0.0f <= yaw) {
            yawFrom = yawScale;
        }
        blendedYaw = (float)::manager::GAMEUTIL_get_interp_value(yawFrom, yaw, pitchRatio - yawRatio);
    }
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0999999999999p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.1fae147ae147ap+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.3333333333333p-1;
    } else {
        angle = pitchPart + 0.0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.5b33333333333p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.1c00000000000p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.5199999999999p+4;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.6ccccccccccccp+4;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA"));
    if (0.0f <= pitch) {
        angle = 0.0 - static_cast<double>(pitch) * 0x1.0333333333333p+3;
    } else {
        angle = static_cast<double>(pitch) * -0x1.47ae147ae147ap-5;
    }
    nodeBank = static_cast<float>(angle);
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.1333333333333p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.1f5c28f5c28f5p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.78cccccccccccp+5);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.1e66666666666p+5);
    }
    nodeBank = static_cast<float>(angle);
    float yawTerm;
    if (0.0f <= blendedYaw) {
        yawTerm = blendedYaw * -12.0f;
    } else {
        yawTerm = -(blendedYaw * 3.0f);
    }
    yawPart = static_cast<double>(yawTerm);
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch * -24.0f) + yawPart;
    } else {
        angle = yawPart - static_cast<double>(pitch) * -0x1.cab851eb851ebp+4;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.d199999999999p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.f170a3d70a3d7p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.e666666666666p+0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.d333333333333p+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE")), 0);

    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI"));
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * -0x1.8800000000000p+4;
    } else {
        angle = 0.0 - static_cast<double>(pitch) * -0x1.4ccccccccccccp+5;
    }
    nodeHeading = static_cast<float>(angle);
    if (0.0f <= pitch) {
        angle = static_cast<double>(pitch) * 0x1.1666666666666p+5;
    } else {
        angle = 0.0 - static_cast<double>(pitch) * 0x1.b999999999999p+2;
    }
    nodePitch = static_cast<float>(angle);
    ::set_node_data_expression(nodeHeading, nodePitch, 0, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch * -24.0f);
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.44cccccccccccp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.1a66666666666p+5);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.3333333333333p+0);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.7666666666666p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.8ccccccccccccp+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.a000000000000p+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.4ccccccccccccp+1;
    }
    nodePitch = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD"));
    if (0.0f <= pitch) {
        nodeHeading = pitch * -24.0f;
    } else {
        nodeHeading = static_cast<float>(0.0 - static_cast<double>(pitch) * -0x1.6666666666666p+2);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.6999999999999p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.0051eb851eb85p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw * 12.0f);
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.5999999999999p+4;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.ca66666666666p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.7666666666666p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.6666666666666p-1;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch * 11.0f);
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.a999999999999p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.5333333333333p+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.8ccccccccccccp+1;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.4333333333333p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.f000000000000p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.a666666666666p+1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.6999999999999p+3;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L"));
    nodeBank = -0.0f;
    if (pitch < 0.0f) {
        nodeBank = static_cast<float>(static_cast<double>(pitch) * -0x1.34cccccccccccp+4);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_L"));
    nodeHeading = 0.0f;
    if (pitch < 0.0f) {
        nodeHeading = static_cast<float>(0.0 - static_cast<double>(pitch) * -0x1.96667b5f1bef4p+3);
    }
    nodePitch = 0.0f;
    if (pitch < 0.0f) {
        nodePitch = static_cast<float>(0.0 - static_cast<double>(pitch) * -0x1.3333333333333p+3);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, 0, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch * 7.0f);
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.3d33333333333p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.2ccccccccccccp+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.b333333333333p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.a666666666666p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4ccccccccccccp+0;
    } else {
        angle = pitchPart + static_cast<double>(-blendedYaw);
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.d999999999999p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.4d1eb851eb851p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.2666666666666p+1;
    } else {
        angle = pitchPart + static_cast<double>(-(blendedYaw * 4.0f));
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_L")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.6333333333333p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8947ae147ae14p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4e66666666666p+4;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.2ccccccccccccp+4;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.9733333333333p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.151eb851eb851p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.4000000000000p+1;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.b333333333333p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8e66666666666p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.9999999999999p-2;
    } else {
        angle = pitchPart + 0.0;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.5333333333333p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.89eb851eb851ep+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.e666666666666p+0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.3999999999999p+4;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R"));
    nodeBank = -0.0f;
    if (pitch < 0.0f) {
        nodeBank = static_cast<float>(static_cast<double>(pitch) * -0x1.7000000000000p+3);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.fccccccccccccp+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.8999999999999p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.4ccccccccccccp+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.0ccccccccccccp+2;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.e666666666666p+1;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R")), 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.4ccccccccccccp+4;
    } else {
        pitchPart = static_cast<double>(-(pitch * 3.0f));
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.3333333333333p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.2666666666666p+1;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.9199999999999p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.c000000000000p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.2000000000000p+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.1999999999999p+1;
    }
    nodeHeading = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R"));
    if (0.0f <= pitch) {
        angle = 0.0 - static_cast<double>(pitch) * -0x1.7999999999999p+3;
    } else {
        angle = static_cast<double>(pitch) * 0x1.d999999999999p+4;
    }
    nodeBank = static_cast<float>(angle);
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);
}

// Exact port of buildPlayerExpressionType5 (RETAIL GAMECORE 0x40184A68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401792C8 -- the scale constant is 0x3DB2B8C2 (preview 0x3DB2B8C1)
// (see the banner above).
// UPGRADED: mods -- buildPlayerExpressionType5 is hookable
// Register map at entry: a0 = obj, f12 = yaw, f13 = pitch, f14 = yawScale, f15 = pitchScale.
inline void buildPlayerExpressionType5(void* obj, float yaw, float pitch, float yawScale, float pitchScale) {
    AOM_MOD_HOOK(buildPlayerExpressionType5, obj, yaw, pitch, yawScale, pitchScale);
    double pitchPart;
    double angle;
    float rootHeading;
    float rootX;
    float rootY;
    float rootZ;
    float nodeHeading;
    float nodePitch;
    float nodeBank;
    float pitchHi;
    float yawHi;
    std::uint32_t nodeId;
    float pitchLo;
    float yawLo;
    float yawFrom;
    float blendedYaw;
    ::gamecore::ExpressionWork* const objAddr = static_cast<::gamecore::ExpressionWork*>(obj);

    yawScale = yawScale * 0x1.657184p-4f;
    yawFrom = -yawScale;
    yawHi = yaw;
    if (yaw <= 0x1.333332p+0f) {
        yawHi = 0x1.333332p+0f;
    }
    yawLo = -0x1.333332p+0f;
    if (yaw < -0x1.333332p+0f) {
        yawLo = yaw;
    }
    pitchHi = 1.0f;
    if (1.0f < pitch) {
        pitchHi = pitch;
    }
    pitchLo = -1.0f;
    if (pitch < -1.0f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = (float)::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0x1.657184p-4f, pitchHi);
    } else {
        pitchRatio = (float)::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0x1.657184p-4f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = ::kernel::powf(pitchRatio, 1.5f);
    float yawRatio;
    if (0.0f <= yaw) {
        yawRatio = (float)::manager::GAMEUTIL_get_dist_ratio(yaw, yawScale, yawHi);
        yawRatio = 1.0f - yawRatio;
    } else {
        yawRatio = (float)::manager::GAMEUTIL_get_dist_ratio(yaw, yawLo, yawFrom);
    }
    blendedYaw = yaw;
    if (yawRatio < pitchRatio) {
        if (0.0f <= yaw) {
            yawFrom = yawScale;
        }
        blendedYaw = (float)::manager::GAMEUTIL_get_interp_value(yawFrom, yaw, pitchRatio - yawRatio);
    }
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.e1e2de8709741p-6;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.569f4906034f3p-10;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.00ffda4052d66p-6;
    }
    rootZ = static_cast<float>(angle);
    if (0.0f <= blendedYaw) {
        angle = static_cast<double>(blendedYaw) * -0x1.5a22291fb3fa6p+2;
    } else {
        angle = 0.0 - static_cast<double>(blendedYaw) * 0x1.f6668c26138ffp+3;
    }
    rootHeading = static_cast<float>(angle);
    if (0.0f <= blendedYaw) {
        angle = static_cast<double>(blendedYaw) * 0x1.07b784662bae0p-11;
    } else {
        angle = 0.0 - static_cast<double>(blendedYaw) * -0x1.8bb4d48882f0ep-8;
    }
    rootX = static_cast<float>(angle);
    rootY = 0.0f;
    if (0.0f <= pitch) {
        rootY = static_cast<float>(static_cast<double>(pitch) * -0x1.26e978d4fdf3bp-8);
    }
    ::set_root_node_data_expression(rootHeading, 0, 0, rootX, rootY, rootZ, objAddr);

    pitchPart = static_cast<double>(pitch) * 0x1.e2584f4c6e6d9p-14;
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.466698bb4d488p+4);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.9335c9e6687f4p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.d6641919ac797p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.5fffe6d58c8eep+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.1fff77af64063p+3;
    }
    nodePitch = static_cast<float>(angle);
    pitchPart = static_cast<double>(pitch) * -0x1.ecd4aa10e0221p-13;
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.a33365881a155p+4;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.8665614df8b15p+4;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA")), 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.a6667839cd812p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.566659d12caddp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * -0x1.1333482be8bc1p+5);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.1e6663c74fb54p+5);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.6333300de4c51p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.133305100a393p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.cccccccccccccp-1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.2fffe4bcad9adp+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.e666687f455a7p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.58cd5d80e496ep+5;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.1ccccee5abc0ep+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.2cccf28c79f66p+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE")), 0);

    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI"));
    nodeHeading = 0.0f;
    if (0.0f <= pitch) {
        nodeHeading = static_cast<float>(static_cast<double>(pitch) * 0x1.04ccc144028e4p+4);
    }
    nodePitch = 0.0f;
    nodeBank = -0.0f;
    if (0.0f <= pitch) {
        nodePitch = static_cast<float>(static_cast<double>(pitch) * 0x1.9ffff36ac6477p+2);
        nodeBank = static_cast<float>(0.0 - static_cast<double>(pitch) * 0x1.0c6f7a0b5ed8dp-20);
    }
    ::set_node_data_expression(nodeHeading, nodePitch, nodeBank, objAddr, nodeId, 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.e331a2a4db163p+3;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.1999999999999p+1);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.a666516db0dd8p+2);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.93330941c8216p+2;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.7000000000000p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.5999ae924f227p+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.4b332bdc26dcep+4;
    } else {
        pitchPart = 0.0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.0999999999999p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.733343fa2ad3ep+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD")), 0);

    pitchPart = static_cast<double>(pitch) * 0x1.083dbc23315d7p-13;
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.083dbc23315d7p-13);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.9fff972474538p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.199934efcbd55p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.69997e5647347p+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.a666d7a56de33p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.133445ed4a1adp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.233163baba7b9p+3;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.5ffff79c842fap+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.1d998d8a979e1p+5;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.8fffda4052d66p+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.c666a98244e93p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.ccccc46950fc7p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.999cbee807bbbp-4;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.8666e86c6583ep+2;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0fffbce4217d2p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.93333764f11b6p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.5cccb7d41743ep+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.9999bb2788db0p+0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.a5870da5daf07p-13;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.c4ce0c9d9d345p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.a5870da5daf07p-13);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0cccb3a2595bbp+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.566675147f130p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.92a737110e453p-19;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.b331f46ed245bp+0;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.9998d045fe111p-2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.3333ebbfd71b0p+1;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_L")), 0);

    pitchPart = static_cast<double>(pitch) * 0x1.81e03f705857ap-16;
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.81e03f705857ap-16);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.b43526527a205p-16;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.7ffe2a3cea6c1p+0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.e000000000000p+2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.38000eae18ac9p+4;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.000070329802cp+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.0ccbc382a12f9p+4;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.b43526527a205p-15;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.499949e8815e3p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.f33126e978d4fp+2;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.99a4ce8101f31p+1);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.a66594af4f0d8p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.6ccc9a77e5eaap+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.a36e2eb1c432cp-16;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.e667839cd8127p+0;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.3999ae924f227p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.6665cf67b1c00p+0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.e661ae70c1333p+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.40035371971c1p+2;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.a664e054690dep+2;
    }
    nodePitch = static_cast<float>(angle);
    ::set_node_data_expression(
        0, nodePitch, 0, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R")), 1);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.0733365881a15p+5;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.16666dbd72bcbp+4;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.81e03f705857ap-16);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.399991361dc93p+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.5999999999999p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.26665e02ea960p+1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.e333482be8bc1p+3;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.2999a847b2463p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.8000218def416p+0;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.3333333333333p-2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.46661ae70c133p+2;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R")), 0);

    pitchPart = static_cast<double>(pitch) * -0x1.ecd4aa10e0221p-13;
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * 0x1.c33558a761027p+3);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * -0x1.dcce831ad2135p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * 0x1.333b7521144cbp+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + 0.0;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.bff811f4f50a0p+1;
    }
    nodePitch = static_cast<float>(angle);
    pitchPart = static_cast<double>(pitch) * 0x1.e2584f4c6e6d9p-14;
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.6cccbe1eb4202p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.e2584f4c6e6d9p-14;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_WAIST")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.71995feda6612p+4;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.6ccddd6e04c05p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + 0.0);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.1ffffbce4217dp+2);
    }
    nodeBank = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.800218def416bp+1;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.b32f123c42a66p+1;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.3333764f11b60p-2;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.de26916440f23p-15;
    }
    nodePitch = static_cast<float>(angle);
    pitchPart = static_cast<double>(pitch) * -0x1.0c6f7a0b5ed8dp-20;
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.1666698bb4d48p+4;
    } else {
        angle = pitchPart + 0.0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MOMO_L")), 0);

    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.8cc8c0ce91c8ep+2;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.8032c046ac8cbp-16;
    }
    if (0.0f <= blendedYaw) {
        angle = 0.0 - (pitchPart + static_cast<double>(blendedYaw) * 0x1.c665dbfceb788p+2);
    } else {
        angle = 0.0 - (pitchPart - static_cast<double>(blendedYaw) * -0x1.e03f705857afep-13);
    }
    nodeBank = static_cast<float>(angle);
    pitchPart = static_cast<double>(pitch) * 0x1.0c6f7a0b5ed8dp-19;
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.63332f01754b0p+3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.399973d9ec700p+2;
    }
    nodePitch = static_cast<float>(angle);
    if (0.0f <= pitch) {
        pitchPart = static_cast<double>(pitch) * 0x1.dccf41f212d77p+3;
    } else {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.5cccc25072085p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * 0x1.2666d373affb0p+1;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * -0x1.2000d5e8d5410p+2;
    }
    pitchPart = 0.0;
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(
        nodeHeading, nodePitch, nodeBank, objAddr,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MOMO_R")), 0);

    if (pitch < 0.0f) {
        pitchPart = 0.0 - static_cast<double>(pitch) * -0x1.133499d0203e6p+3;
    }
    if (0.0f <= blendedYaw) {
        angle = pitchPart + static_cast<double>(blendedYaw) * -0x1.998bf7f06705cp-3;
    } else {
        angle = pitchPart - static_cast<double>(blendedYaw) * 0x1.b32bba98eda22p+0;
    }
    nodePitch = static_cast<float>(angle);
    nodeId = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_SUNE_R"));
    if (0.0f <= blendedYaw) {
        angle = static_cast<double>(blendedYaw) * 0x1.cccccccccccccp+0;
    } else {
        angle = 0.0 - static_cast<double>(blendedYaw) * 0x1.199988d2a1f8ep+0;
    }
    nodeHeading = static_cast<float>(angle);
    ::set_node_data_expression(nodeHeading, nodePitch, 0, objAddr, nodeId, 0);
}

}  // namespace gamecore
