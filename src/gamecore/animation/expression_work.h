#pragma once
#include "../demo/demo_flow_decls.h"
#include "../game_util/status_manager.h"
#include "expression_work_struct.h"

#include "root_xyzhpb.h"
#include "node_hpb.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

// Exact port of init_expression (PREVIEW GAMECORE 0x4014C270) -- the whole function, re-read from
// UPGRADED: mods -- init_expression is hookable
inline void init_expression(::gamecore::ExpressionWork* expression, uint32_t objRef) {
    AOM_MOD_HOOK(init_expression, expression, objRef);
    expression->obj = objRef;
    ::gamecore::GAMEUTIL_reset_status_manager(expression->status04, 0);
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(expression->interpRatio14);

    expression->unused_34 = 0;
    expression->rootBank = 0.0f;
    expression->rootPitch = 0.0f;
    expression->rootHeading = 0.0f;
    // `lwc1 f12,12(s0)` loads the word just zeroed above AS a float bit pattern, not as an
    // integer conversion -- the two agree only because the cell is 0, so keep the load.
    ::manager::GAMEUTIL_reset_interp_value_cntrl(expression->interpValue44, expression->rootBank);
    ::manager::GAMEUTIL_reset_interp_value_cntrl(expression->interpValue50, 0.0f);
    ::manager::GAMEUTIL_reset_interp_value_cntrl(expression->interpValue5C, 0.0f);

    expression->unused_68 = 0;
    expression->rootZ = 0.0f;
    expression->rootY = 0.0f;
    expression->rootX = 0.0f;
    ::manager::GAMEUTIL_reset_interp_value_cntrl(expression->interpValue78, expression->rootZ);  // lwc1 f12,64(s0)
    ::manager::GAMEUTIL_reset_interp_value_cntrl(expression->interpValue84, 0.0f);
    ::manager::GAMEUTIL_reset_interp_value_cntrl(expression->interpValue90, 0.0f);

    expression->nodeCount = 0;

    ::gamecore::ExpressionNode* node = expression->nodeA0;
    for (int32_t nodesLeft = 29; nodesLeft >= 0; --nodesLeft) {  // addiu s3,zero,29 / addiu s3,s3,-1 / bgez s3
        node->bank = 0.0f;
        node->node = 0;
        node->pitch = 0.0f;
        node->heading = 0.0f;
        ::manager::GAMEUTIL_reset_interp_value_cntrl(node->interpValue10, node->bank);  // lwc1 f12,172(s2)
        ::manager::GAMEUTIL_reset_interp_value_cntrl(node->interpValue1C, 0.0f);
        ::manager::GAMEUTIL_reset_interp_value_cntrl(node->interpValue28, 0.0f);
        node->convMode = 0;
        ++node;  // addiu s2,s2,56
    }
}

// Exact port of get_pre_type_expression (PREVIEW GAMECORE 0x4014C7A8) -- the whole function is 6 instructions:
// UPGRADED: mods -- get_pre_type_expression is hookable
inline int32_t get_pre_type_expression(::gamecore::ExpressionWork* expression) {
    AOM_MOD_HOOK(get_pre_type_expression, expression);
    return ::gamecore::GAMEUTIL_get_pre_changed_status_status_manager(expression->status04);
}

// Exact port of update_type_expression (PREVIEW GAMECORE 0x4014C6F8) -- the whole function is 7 instructions:
// UPGRADED: mods -- update_type_expression is hookable
inline void update_type_expression(::gamecore::ExpressionWork* expression, int32_t newStatus, float dt) {
    AOM_MOD_HOOK(update_type_expression, expression, newStatus, dt);
    ::gamecore::GAMEUTIL_doit_status_manager(dt, expression->status04, newStatus, 0);
}

// Exact port of doit_expression (RETAIL GAMECORE 0x40151180)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014C380 -- character class offsets
// UPGRADED: mods -- doit_expression is hookable
// Total: 180 instructions (entry 0x4014c380, last extent 0x4014c64c).
//
// Arity: a0 (expression work pointer), f12 and f13 (two float parameters).
// UNRECOVERABLE: float argument order.  PS2 EABI draws GPR and FP arguments from independent
// pools, so (float, float, void*) and (void*, float, float) compile to identical code. CHOICE:
// (void*, float, float) to keep the one existing call site in this file's init_expression
// unchanged -- CLAUDE.md rule 8's tie-breaker.
//
// Callees (all verified by definition check, not just grep):
//   - ::gamecore::getCharacterClassFromLayoutObject: ios/isys_accessors.h:86
//   - GAMEUTIL_is_status_change_status_manager (0x40109CD0): spelled ::gamecore::isStatusChange
//     (game_util/status_manager.h) -- the GAMEUTIL_* name has no body anywhere under src/
//   - _setRootXYZHPB (included at the top)
//   - _setNodeHPB (included at the top)
inline void doit_expression(::gamecore::ExpressionWork* expression, float param1, float param2) {
    AOM_MOD_HOOK(doit_expression, expression, param1, param2);
    // 4014c390: s8 = a0, 4014c398: f22 = f13, 4014c3a0: f21 = f12
    // 4014c3a8: s7 = s8+20
    auto* ratioCtrl = expression->interpRatio14;

    // 4014c3d4-4014c3e0: Call getCharacterClassFromLayoutObject(expression[0])
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(expression->obj)));

    uint8_t* cc_boneInfo =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<const uint32_t>(charClass->skeleton)));
    uint8_t* cc_quatBase =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<const uint32_t>(charClass->fkNodeQuaternions)));

    if (::gamecore::isStatusChange(expression->status04)) {
        ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(ratioCtrl));  // 4014c404
    }

    // 4014c40c-4014c434: Setup and advance interpolation
    float zero = 0.0f;                                                          // 4014c40c: mtc1 zero,f20
    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(ratioCtrl, zero, param1);  // 4014c420: jal 0x40008fb0
    ::manager::GAMEUTIL_doit_interp_ratio_cntrl(param2, reinterpret_cast<int32_t*>(ratioCtrl));

    // 4014c438-4014c4fc: six doit_interp_value_cntrl, then six get_interp_value_interp_value_cntrl
    auto* ctrl_0x44 = expression->interpValue44;
    auto* ctrl_0x50 = expression->interpValue50;
    auto* ctrl_0x5c = expression->interpValue5C;
    auto* ctrl_0x78 = expression->interpValue78;
    auto* ctrl_0x84 = expression->interpValue84;
    auto* ctrl_0x90 = expression->interpValue90;

    ::manager::GAMEUTIL_doit_interp_value_cntrl(ctrl_0x44, ratioCtrl,
                                                expression->rootHeading);  // 4014c448: lwc1 f12,4(s0) / jal 0x400090f8
    ::manager::GAMEUTIL_doit_interp_value_cntrl(ctrl_0x50, ratioCtrl, expression->rootPitch);  // 4014c460
    ::manager::GAMEUTIL_doit_interp_value_cntrl(ctrl_0x5c, ratioCtrl, expression->rootBank);   // 4014c47c
    ::manager::GAMEUTIL_doit_interp_value_cntrl(ctrl_0x78, ratioCtrl, expression->rootX);      // 4014c490
    ::manager::GAMEUTIL_doit_interp_value_cntrl(ctrl_0x84, ratioCtrl, expression->rootY);      // 4014c4a0
    ::manager::GAMEUTIL_doit_interp_value_cntrl(ctrl_0x90, ratioCtrl, expression->rootZ);      // 4014c4b0

    float val1 =
        ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(ctrl_0x78);  // 4014c4b8: jal 0x400091a8, result f25
    float val2 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(ctrl_0x84);  // 4014c4c4, result f24
    float val3 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(ctrl_0x90);  // 4014c4d0, result f23
    float val4 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(ctrl_0x44);  // 4014c4dc, result f22
    float val5 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(ctrl_0x50);  // 4014c4e8, result f21
    float val6 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(ctrl_0x5c);  // 4014c4f4, result f20 then f0

    ::gamecore::_setRootXYZHPB(val1, val2, val3, val4, val5, 0.0f,  // 4014c51c: f17 = 0.0f (f0 moved to f17)
                               cc_boneInfo, cc_quatBase, &charClass->rootQuaternion[0],
                               &charClass->layout.rootPos[0],  // 4014c528: addiu a3,s6,64
                               &charClass->layout.scale[0]     // 4014c520: addiu t0,s6,144 -> stack arg
    );

    // 4014c52c-4014c544: Clear fields
    expression->rootHeading = 0.0f;
    expression->rootZ = 0.0f;
    expression->rootPitch = 0.0f;
    expression->rootBank = 0.0f;
    expression->unused_68 = 0;  // 4014c53c: sw zero,52(s0) where s0=expression[13], +52/4=13
    expression->rootX = 0.0f;
    expression->rootY = 0.0f;

    // 4014c548-4014c608: Loop through nodes if count > 0
    int32_t count = expression->nodeCount;
    if (count > 0) {
        for (int32_t i = 0; i < count; ++i) {
            ::gamecore::ExpressionNode* node = &expression->nodeA0[i];  // 4014c604: addiu s3,s3,56

            auto* nCtrl1 = node->interpValue10;
            auto* nCtrl2 = node->interpValue1C;
            auto* nCtrl3 = node->interpValue28;

            ::manager::GAMEUTIL_doit_interp_value_cntrl(nCtrl1, ratioCtrl, node->heading);  // 4014c564
            ::manager::GAMEUTIL_doit_interp_value_cntrl(nCtrl2, ratioCtrl, node->pitch);    // 4014c57c
            ::manager::GAMEUTIL_doit_interp_value_cntrl(nCtrl3, ratioCtrl, node->bank);     // 4014c598

            float nVal1 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(nCtrl1);  // 4014c5a0, f21
            float nVal2 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(nCtrl2);  // 4014c5ac, f20
            float nVal3 = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(nCtrl3);  // 4014c5b8, f0

            int32_t boneIdx = ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(node->node)->focusNode;
            // s3 = node - 0xA0, so 212(s3) is node+0x34.
            int32_t convMode = node->convMode;  // 4014c5c4: lw t0,212(s3)

            // QUALIFIED for the same global-vs-gamecore scope gap as _setRootXYZHPB above.
            ::gamecore::_setNodeHPB(nVal1, nVal2, nVal3,  // f12/f13/f14 (4014c5d8: mov.s f14,f0)
                                    boneIdx,              // a0
                                    cc_boneInfo, cc_quatBase,
                                    &charClass->rootQuaternion[0],  // a3 from sp+16
                                    convMode                        // t0 -> stack argument
            );

            // 4014c5e8-4014c5f0: Clear node fields
            node->heading = 0.0f;
            node->pitch = 0.0f;
            node->bank = 0.0f;

            // 4014c5f4: Re-read count each iteration
            count = expression->nodeCount;
        }
    }
    // Epilogue 4014c60c-4014c64c: restore registers and return
}

namespace gamecore {
void SCRRequestMotionDirect(std::uintptr_t obj, std::uintptr_t motion);
}
namespace manager {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
}

// Exact port of doit_expression_change (PREVIEW GAMECORE 0x4014C868) -- ALL 43 instructions.
// UPGRADED: mods -- doit_expression_change is hookable
// UNRECOVERABLE: the ARGUMENT ORDER.  a0/a1/a2 and f12 come from the EABI's two independent
// register pools.  CHOICE: yaw first, keeping the one existing call site
// (buildPlayerExpressionChange 0x40182660)
// unchanged -- CLAUDE.md rule 8's tie-breaker.  Its GPR order (work, index, object) is FIXED by
// the binary and is not a choice.
inline int64_t doit_expression_change(float yaw, ::gamecore::ExpressionChangeWork* w, int64_t index, uint64_t param) {
    AOM_MOD_HOOK(doit_expression_change, yaw, w, index, param);
    std::int32_t count = w->count;  // 4014c8a0
    if (count <= 0) {
        return 0;  // 4014c8a4/944
    }

    ::gamecore::ExpressionChangeElement* slot = w->elements04;  // 4014c8b4
    for (std::int32_t i = 0; i < count; ++i) {
        if (slot->expressionType ==  // 4014c8b8/c0
            static_cast<std::int32_t>(index)) {
            float delta = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(slot->baseYaw, yaw);  // 4014c8c8/cc/d0

            if (0.0f <= delta) {                         // 4014c8d8/dc
                if (slot->posDeltaLimit <= delta) {      // 4014c8e4/e8/ec
                    ::gamecore::SCRRequestMotionDirect(  // 4014c8f4/f8/fc
                        static_cast<std::uintptr_t>(param),
                        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(slot->posMotion)));
                }
            } else {
                if (delta <= slot->negDeltaLimit) {      // 4014c8e0/908/90c
                    ::gamecore::SCRRequestMotionDirect(  // 4014c914/918/91c
                        static_cast<std::uintptr_t>(param),
                        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(slot->negMotion)));
                }
            }

            // 4014c924/928: v1 == 1 on every matched sub-path -> return this slot
            return static_cast<int64_t>(reinterpret_cast<std::intptr_t>(slot));
        }

        ++slot;            // 4014c92c
        count = w->count;  // 4014c930, re-read
    }
    return 0;  // 4014c944
}

// Exact port of add_element_expression_change (PREVIEW GAMECORE 0x4014C818).
// UPGRADED: mods -- add_element_expression_change is hookable
inline void add_element_expression_change(int baseYawBits, int posDeltaLimitBits, int negDeltaLimitBits,
                                          ::gamecore::ExpressionChangeWork* changeWork, int expressionType,
                                          int posMotion, int negMotion) {
    AOM_MOD_HOOK(add_element_expression_change, baseYawBits, posDeltaLimitBits, negDeltaLimitBits, changeWork,
                 expressionType, posMotion, negMotion);
    int count = changeWork->count;
    if (count < 5) {
        ::gamecore::ExpressionChangeElement* const element = &changeWork->elements04[count];
        element->negMotion = negMotion;
        element->expressionType = expressionType;
        reinterpret_cast<int&>(element->baseYaw) = baseYawBits;
        reinterpret_cast<int&>(element->posDeltaLimit) = posDeltaLimitBits;
        element->posMotion = posMotion;
        reinterpret_cast<int&>(element->negDeltaLimit) = negDeltaLimitBits;
        changeWork->count = count + 1;
    }
}
