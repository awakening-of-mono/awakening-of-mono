// Exact port of scriptIntrSignal (PREVIEW MANAGER 0x402803D0)
namespace manager {
// Exact port of scriptIntrSignal (PREVIEW MANAGER 0x402803D0)
// UPGRADED: mods -- scriptIntrSignal is hookable
inline void scriptIntrSignal(std::uint32_t signalRec) {
    AOM_MOD_HOOK(scriptIntrSignal, signalRec);
    const uint64_t* const recPtr = ::kernel::ps2mem::ps2ptr<uint64_t>(signalRec);
    uint64_t rec = recPtr[0];  // 400d03ec ld v1,0(s1)

    // ---- bit 32: publish this record onto every listener's script class -------------------
    if ((rec >> 32) & 1) {  // 400d03f0..400d03f8
        // 400d03fc `addiu a0,s1,8` -- plain-branch delay slot, so it runs on both arms.  The
        // group argument is the ADDRESS signalRec+8, not a value loaded from it (nothing ever
        // loads from a0 here); the host isys groups are address- or index-keyed.
        const int32_t group = static_cast<int32_t>(signalRec + 8u);
        int32_t cursor = ::kernel::isysGroupForFirst(group);  // 400d0400
        int32_t lastObj = 0;                                  // 400d0410 daddu s2,zero,zero
        if (cursor != 0) {                                    // 400d040c
            lastObj = cursor;                                 // 400d0414 lw s2,0(s0) [folded]
            for (;;) {
                uint8_t* cls = ::manager::GetScriptClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastObj)));  // 400d0418
                int32_t* slot = reinterpret_cast<int32_t*>(
                    &reinterpret_cast<::manager::ScriptClassHeader*>(cls)->intrSignal);  // 400d0428

                // 400d042c: empty slot -> take it.  Otherwise compare the FIRST 32-BIT WORD of
                // the incumbent record against ours -- 400d0434/38 are `lw`, not `ld`, and
                // 400d043c `slt` is a signed compare of the two sign-extended words.
                bool take = (*slot == 0);
                if (!take) {
                    const int32_t incumbent =
                        *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(*slot));  // 400d0434
                    const int32_t ours = *::kernel::ps2mem::ps2ptr<const int32_t>(signalRec);    // 400d0438
                    take = (incumbent < ours);                                                   // 400d043c/40
                }
                if (take) {
                    // 400d0448 `sw s1,0x38(a2)` stores a 32-BIT PS2 pointer; +0x3C is a second,
                    // separate word, so this must not be written as one 64-bit store.
                    *slot = static_cast<int32_t>(signalRec);
                    reinterpret_cast<::manager::ScriptClassHeader*>(cls)->intrSignalParam =  // 400d0450
                        ::kernel::isysWalkLinkParam(cursor);                                 // 400d044c lw v0,8(s0)
                }

                cursor = ::kernel::isysGroupForNext(cursor);  // 400d0454 (a0/a1 hoisted
                                                              //   to 400d0420/0430)
                if (cursor == 0)
                    break;         // 400d0460 bnel
                lastObj = cursor;  // 400d0464 (nullified arm)
            }
        }
        if (lastObj != 0)
            ::kernel::isysGroupForExit(lastObj);  // 400d0468..400d0474
        rec = recPtr[0];                          // 400d0478 ld v1,0(s1)
    }

    // ---- bit 33: spawn the interrupt's script object for every child thread ---------------
    if ((rec >> 33) & 1) {                                            // 400d047c..400d0484
        const int32_t group = static_cast<int32_t>(signalRec + 16u);  // 400d0488
        int32_t cursor = ::kernel::isysGroupForFirst(group);          // 400d048c
        int32_t lastObj = 0;                                          // 400d049c daddu s2,zero,zero
        if (cursor != 0) {                                            // 400d0498
            int32_t param = ::kernel::isysWalkLinkParam(cursor);      // 400d04a4 lw s0,8(s1)
            for (;;) {
                lastObj = cursor;  // 400d04a8 lw s2,0(s1) [folded]
                const int32_t* blk = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(param));
                // blk[4] (param+0x10) is the object scriptIntrEntryChildThread stored at
                // 400d0688 -- the same object the node carries, hence the same value as lastObj.
                uint8_t* const scriptClass = ::manager::GetScriptClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(blk[4])));  // 400d04ac/b0
                const int32_t threadWork =
                    reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->priority;  // 400d04b8

                ::manager::createScriptObj(blk[1],             // 400d04b4 lw a0,4(s0)
                                           blk[2],             // 400d04c8 lw a1,8(s0)
                                           ::kernel::rootPtn,  // 400d04bc a2
                                           0x1000,             // 400d04c4 a3
                                           0,                  // 400d04cc t0
                                           threadWork,         // 400d04b8 t1
                                           blk[4],             // 400d04c0 t2 lw t2,16(s0)
                                           0);                 // 400d04d4 t3 (delay slot)

                cursor = ::kernel::isysGroupForNext(cursor);  // 400d04d8/dc
                if (cursor == 0)
                    break;                                    // 400d04e8 bnel
                param = ::kernel::isysWalkLinkParam(cursor);  // 400d04ec (nullified arm)
            }
        }
        // 400d04f0: empty group -> fall through to the plain epilogue at 400d0518 without
        // calling Exit; otherwise 400d0510 `j 0x40019D38` is a TAIL CALL.
        if (lastObj != 0)
            ::kernel::isysGroupForExit(lastObj);
    }
}
}  // namespace manager

// Exact port of scriptIntrEntryJump (PREVIEW MANAGER 0x40280538):
// UPGRADED: mods -- scriptIntrEntryJump is hookable
inline void scriptIntrEntryJump(std::uint32_t signalRec, int32_t objPtr, int32_t linkParam) {
    AOM_MOD_HOOK(scriptIntrEntryJump, signalRec, objPtr, linkParam);
    uint64_t* const rec = ::kernel::ps2mem::ps2ptr<uint64_t>(signalRec);
    const int32_t group = static_cast<int32_t>(signalRec + 8u);  // 400d0548 addiu s1,s0,8
    if ((rec[0] & (static_cast<uint64_t>(::manager::kScrIntrJumpGroupInit) << ::manager::kScrIntrGroupFlagsShift)) ==
        0) {  // 400d0560 lwu v0,4(s0)
        kernel::isysInitGroup(group);
        rec[0] |= static_cast<uint64_t>(::manager::kScrIntrJumpGroupInit) << ::manager::kScrIntrGroupFlagsShift;
    }

    kernel::isysAddGroupWithLinkParam(objPtr, group, 0, linkParam);
}

#include "../asset/sheet_fs.h"
#include "../character/character_obj.h"
#include "../collision/clip_finder.h"
#include "../root_dynamics/root_dynamics_motion.h"
#include "../camera/clip_screen.h"
#include "../character/chara_ctrl_messages.h"
#include "../animation/neck_turn.h"
#include "../effects/fs_effect_manager.h"
#include "../effects/boss_effect.h"
#include "../render/screen_overlay_draw.h"
#include "../render/bg_color_lock.h"
#include "../render/fog_target_params.h"
#include "../render/camera_blur_params.h"
#include "../render/kprintf_context.h"
#include "../render/screen_effects_includes.h"
#include "../render/zfog.h"
#include <cstdint>
#include "../motion/motion_includes.h"
#include "../motion/get_jump_speed_limit_enable_flag.h"
#include "../root_dynamics/root_fitting_ik_switch_accessors.h"
#include "../root_dynamics/root_dynamics_mode_handlers.h"
#include "../root_dynamics/reset_expression_local_height_diff.h"
#include "../render/layout_sort.h"
#include "../render/get_stack_view_flag.h"
#include "../model/reparent_child_objects.h"
#include "../geometry/sort_list.h"
#include "../render/micro_code_manager.h"
#include "../particle/particle_effect.h"
#include "../effects/wind_includes.h"
#include "../camera/camera_region.h"
#include "../camera/camera_region_manager.h"
#include "../ai/point_data.h"
#include "../render/obj_resource_includes.h"
#include "../model/mesh_includes.h"
#include "../input/mouse_status.h"
#include "../audio/pcm_output_clear.h"
#include "script_intr.h"
#include "../geometry/update_layout_geo.h"
#include "../sprite/sprite_draw_uv_st.h"
#include "../tex/tex_object.h"
#include "../tex/tex_trans.h"
#include "../tex/tex_scale_clut.h"
#include "../input/usbdev.h"

#include "../collision/collision_db.h"
#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "../motion/motion_includes.h"
#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
