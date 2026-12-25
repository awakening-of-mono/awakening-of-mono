#pragma once
#include <cstdint>
#include "../../manager/character/character_class_struct.h"
#include "player_expression_params_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

// nico_playerExpression (body below):
// UNRECOVERABLE: the builders' C source argument ORDER.  PS2 EABI draws GPR and FP argument
// registers from independent pools, so (a0 = object, f12..f15) is byte-identical to any
// interleaving of the object among the four floats, and the binary cannot decide it.  The tree
// has ALREADY made the choice, and made it TWO different ways, so this file cannot pick one --
// it must agree with each callee's existing definition, and does:
//   * object FIRST -- buildPlayerExpressionType2, buildPlayerExpressionType3, buildPlayerExpressionType5, buildPlayerExpressionType7,
//     buildPlayerExpressionType9, buildPlayerExpressionType13, buildPlayerExpressionType14, buildPlayerExpressionType16, buildPlayerExpressionType18,
//     buildPlayerExpressionType20
//   * object LAST  -- playerSkelFocusClamp (player/player_control.h) and buildPlayerExpressionType25
//     (player/player_expression_type25.h)
// The register assignment is identical at all thirteen call sites; only the host spelling
// differs.  This is a real inconsistency in the tree, not in the binary.
//
// CALLEES -- every jal target below was taken from the RELOCATION, never from the decoded
// operand, so no bare-module-base or wrong-module reading is possible.  Two are sect=0 runtime
// imports (the NAME is authoritative, the decoded address is in MANAGER's space); the rest are
// sect=1 local:
//   0x4017569C GAMEUTIL_is_player_obj                    sect=1  0x40108C28
//   0x401756B0 nico_playerGetSightOn                     sect=1  0x401708F0
//   0x401756BC GetCharacterClass                         sect=0  -> MANAGER 0x402419E0
//   0x401756E0 nico_playerGetExpression                  sect=1  0x40170B00
//   0x401756FC update_type_expression                    sect=1  0x4014C6F8
//   0x4017570C (unnamed) initPlayerExpressionParams                 sect=1  0x401752B0
//   0x40175714 is_doing_nico_sight_on                    sect=1  0x40164C70
//   0x40175728 get_object_local_merge_yaw_nico_sight_on  sect=1  0x40164610
//   0x40175734 get_merge_pitch_nico_sight_on             sect=1  0x40164D28
//   0x40175748 (unnamed) buildPlayerExpressionChange     sect=1  0x40182660
//   0x40175754 GAMEUTIL_get_move_radi_from_yaw1_to_yaw2  sect=0  -> MANAGER 0x402057D0
//   0x40175794 (unnamed) isExpressionTypeUsePrev                 sect=1  0x40182798
//   0x401757AC GAMEUTIL_get_cur_interp_ratio_expression  sect=1  0x4014C7C0
//   0x401757C8 get_pre_type_expression                   sect=1  0x4014C7A8
//   0x401757D4 (unnamed) isExpressionTypeUsePrev                 sect=1  0x40182798
//   0x401759B4 doit_expression                           sect=1  0x4014C380
//   + the thirteen builders listed in the switch below.

// ---- callee declarations -------------------------------------------------------------------
// Declared, not included: each declaration agrees with its definition on signature, namespace
// and inline-ness (the definition's file and line is given for every one).

namespace manager {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
}  // namespace manager

extern "C" {
inline std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);
std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);
}  // extern "C"

namespace gamecore {
void* nico_playerGetExpression(void* obj);
}

namespace gamecore {
struct ExpressionWork;
}
inline void update_type_expression(::gamecore::ExpressionWork* expression, std::int32_t newStatus, float dt);
inline std::int32_t get_pre_type_expression(::gamecore::ExpressionWork* expression);
inline void doit_expression(::gamecore::ExpressionWork* expression, float param1, float param2);

inline float buildPlayerExpressionChange(std::uint64_t playerObj, std::int64_t expressionType, std::uint64_t sightWork);

inline std::uint32_t isExpressionTypeUsePrev(std::uint32_t index);

inline void buildPlayerExpressionType13(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType14(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType16(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType18(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType20(void* obj, float yaw, float pitch, float yawScale, float pitchScale);

inline void buildPlayerExpressionType25(float yaw, float pitch, float yawScale, float pitchScale,
                                        ::gamecore::ExpressionWork* base);

namespace gamecore {

inline void* nico_playerGetSightOn(std::uint32_t obj);
inline float get_object_local_merge_yaw_nico_sight_on(std::uint8_t* work);
inline float get_merge_pitch_nico_sight_on(void* obj);
struct PlayerExpressionParams;
inline void initPlayerExpressionParams(PlayerExpressionParams* params, std::uint32_t expressionType);

inline void buildPlayerExpressionType2(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType3(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType7(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType9(void* obj, float yaw, float pitch, float yawScale, float pitchScale);
inline void buildPlayerExpressionType5(void* obj, float yaw, float pitch, float yawScale, float pitchScale);

inline void playerSkelFocusClamp(float yaw, float pitch, float yawScale, float pitchScale,
                                 ::gamecore::ExpressionWork* expression);

inline float GAMEUTIL_get_cur_interp_ratio_expression(void* base);

inline void mainThreadDispatchTrampoline(float yaw, float pitch, float yawScale, float pitchScale,
                                         ::gamecore::ExpressionWork* expressionWork);

// Exact port of nico_playerExpression (RETAIL GAMECORE 0x40180E10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40175670 -- character class offsets; the type field is bits 10..14 (0x40180E74 srl 10)
// UPGRADED: mods -- nico_playerExpression is hookable
inline void nico_playerExpression(std::uint32_t obj) {
    AOM_MOD_HOOK(nico_playerExpression, obj);
    if (::GAMEUTIL_is_player_obj(obj) != 1) {
        return;
    }

    void* const sightWork = nico_playerGetSightOn(obj);

    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    std::uint32_t expressionType;
    const std::uint32_t typeSource = static_cast<std::uint32_t>(charClass->latestMotion);
    if (typeSource == 0) {
        expressionType = kPlayerExpressionDefault;
    } else {
        expressionType = (static_cast<std::uint32_t>(
                              ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(typeSource))
                                  ->cameraFlags) >>
                          ::manager::kMotionCameraExpressionShift) &
                         ::manager::kMotionCameraExpressionMask;
    }

    void* const expression =
        ::gamecore::nico_playerGetExpression(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));

    const float gcGlobal180 = gcGlobal()->gameDelta;

    float pitch = 0.0f;

    ::update_type_expression(reinterpret_cast<::gamecore::ExpressionWork*>(expression),
                             static_cast<std::int32_t>(expressionType), gcGlobal180);

    // 40175704 a1 = s2 / 40175708 a0 = sp / 4017570C jal initPlayerExpressionParams.
    // The block is the 40 bytes at sp+0x00..0x27 (the frame is 128 bytes and the callee-saved
    // registers start at sp+0x30, so the block is entirely in the local area).
    alignas(16) PlayerExpressionParams params;  // sp is 16-byte aligned on the R5900
    initPlayerExpressionParams(&params, expressionType);

    // 40175710 (delay slot) mov.s f21,f22
    float yaw = pitch;

    const std::int64_t sightOn =
        ::is_doing_nico_sight_on(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sightWork)));
    float f23 = pitch;
    if (sightOn == 1) {
        yaw = get_object_local_merge_yaw_nico_sight_on(reinterpret_cast<std::uint8_t*>(sightWork));
        pitch = get_merge_pitch_nico_sight_on(sightWork);
    }

    const float expressionChange =
        ::buildPlayerExpressionChange(static_cast<std::uint64_t>(obj), static_cast<std::int64_t>(expressionType),
                                      static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(sightWork)));

    yaw = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(expressionChange, yaw);

    const float yawScale = (f23 <= yaw) ? params.yawScalePos : params.yawScaleNeg;

    f23 = (0.0f <= pitch) ? params.pitchScalePos : params.pitchScaleNeg;

    std::int32_t dispatchType = static_cast<std::int32_t>(expressionType);
    pitch = pitch * f23;
    const float negYawScale = -yawScale;

    const std::uint32_t typeSelectsPrevious = ::isExpressionTypeUsePrev(static_cast<std::uint32_t>(dispatchType));
    yaw = yaw * negYawScale;
    if (typeSelectsPrevious == 1) {
        pitch = 0.0f;
        const float interpRatio = GAMEUTIL_get_cur_interp_ratio_expression(expression);
        // 401757C4 (NON-likely delay slot, so it always runs) mov.s f21,f22
        yaw = pitch;
        // 401757B4/B8 f1 = 1.0f / 401757BC c.olt.s f0,f1 / 401757C0 bc1f 0x401757D4
        if (interpRatio < 1.0f) {
            dispatchType = ::get_pre_type_expression(reinterpret_cast<::gamecore::ExpressionWork*>(expression));
        }
    }

    bool dispatch = (::isExpressionTypeUsePrev(static_cast<std::uint32_t>(dispatchType)) == 0);

    const std::uint32_t slot = static_cast<std::uint32_t>(dispatchType) - 2u;
    if (slot >= 25u) {
        dispatch = false;
    }

    if (dispatch) {
        // 401757F4/F8/FC/40175800 build the .rodata jump-table load:
        //   v1 = *(int*)(0x40210000 + (slot << 2) - 13200) = *(int*)(0x4020CC70 + slot*4)
        // 40175804 jr v1.  Every arm loads f12=f21, f13=f22, f14=f20, f15=f23 and a0 = s1.
        switch (slot) {
        case kPlayerExpressionBow - 2:  // 40175810 -> 0x401759F0
            buildPlayerExpressionType2(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseBow - 2:  // 40175830 -> 0x401773E8
            buildPlayerExpressionType3(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseBowLeft - 2:  // 40175850 -> 0x401792C8
            buildPlayerExpressionType5(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseBowRight - 2:  // 40175870 -> 0x4017B8F8
            buildPlayerExpressionType7(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseStandBow - 2:  // 40175890 -> 0x4017E638
        case kPlayerExpressionHorseStandBowBack - 2:
            buildPlayerExpressionType9(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHarpoon - 2:  // 401758B0 -> 0x401827E8
            ::buildPlayerExpressionType13(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseHarpoon - 2:  // 401758D0 -> 0x401829D0
            ::buildPlayerExpressionType14(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseHarpoonLeft - 2:  // 401758F0 -> 0x40182BB8
            ::buildPlayerExpressionType16(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseHarpoonRight - 2:  // 40175910 -> 0x40182DA0
            ::buildPlayerExpressionType18(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionHorseStandHarpoon - 2:  // 40175930 -> 0x40182F88
        case kPlayerExpressionHorseStandHarpoonBack - 2:
            ::buildPlayerExpressionType20(expression, yaw, pitch, yawScale, f23);
            break;
        case kPlayerExpressionSwordHoist - 2:  // 40175950 -> 0x40180230 -- object-LAST spelling
            playerSkelFocusClamp(yaw, pitch, yawScale, f23, static_cast<::gamecore::ExpressionWork*>(expression));
            break;
        case kPlayerExpressionHorseSwordHoist - 2:  // 40175970 -> 0x40181190 -- object-LAST spelling
            ::buildPlayerExpressionType25(yaw, pitch, yawScale, f23,
                                          static_cast<::gamecore::ExpressionWork*>(expression));
            break;
        case kPlayerExpressionHorseStandSwordHoist - 2:  // 40175990 -> 0x401827D0 -- the trampoline, banner note (1)
            mainThreadDispatchTrampoline(yaw, pitch, yawScale, f23,
                                         static_cast<::gamecore::ExpressionWork*>(expression));
            break;
        default:  // every End type's slot points at 0x401759A8, which is the
                  // single `addiu v0,s4,-28672` that falls into the tail below.
            break;
        }
    }

    ::doit_expression(reinterpret_cast<::gamecore::ExpressionWork*>(expression), params.interpDuration,
                      gcGlobal()->gameDelta);
    // 401759BC..401759E8 restore s0..s4, ra, f20..f23 and return.
}

}  // namespace gamecore
