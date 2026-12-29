// Exact port of displayClothSegmentMesh (RETAIL MANAGER 0x402BF120), unnamed FUN_402b1e38
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B1E38 -- cloth chain offsets; microcode index 10 (retail table)
// UPGRADED: online -- notes whose cloth is drawn, for the colour of a mane and a tail
// UPGRADED: mods -- displayClothSegmentMesh is hookable
inline void displayClothSegmentMesh(int* chain) {
    AOM_MOD_HOOK(displayClothSegmentMesh, chain);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::manager::ClothChain* const chainObj = reinterpret_cast<::manager::ClothChain*>(chain);
    const uint32_t def = static_cast<uint32_t>(chainObj->clothDef);
    const uint32_t owner = chainObj->layoutClass.addr;
    ::manager::clothOwner() = owner;
    const uint32_t rows = static_cast<uint32_t>(chainObj->strands);
    if (ps2ptr<::manager::ClothChainDef>(def)->chainType != 0)
        return;

    const int32_t rowCount = ps2ptr<::manager::ClothChainDef>(def)->strandCount;
    for (int32_t r = 0; r < rowCount; ++r) {
        const uint32_t row = rows + static_cast<uint32_t>(r) * 0x18u;
        for (int32_t c = 0; c < ps2ptr<::manager::ClothChainDef>(def)->nodeCount; ++c) {
            const uint32_t off = static_cast<uint32_t>(c) * 0x10u;
            const vec4f cur = load(ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row)->curPositions) + off)));
            vec4f vert, horiz;  // vsub.xyz: only xyz feed the cross product
            if (r == 0)
                vert = vsub(load(ps2ptr<uint8_t>(static_cast<uint32_t>(
                                static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(rows)[1].curPositions) + off))),
                            cur);
            else
                vert = vsub(
                    cur, load(ps2ptr<uint8_t>(static_cast<uint32_t>(
                             static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row - 0x18u)->curPositions) + off))));
            if (c == 0)
                horiz =
                    vsub(load(ps2ptr<uint8_t>(static_cast<uint32_t>(
                             static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row)->curPositions) + off + 0x10u))),
                         cur);
            else
                horiz = vsub(
                    cur, load(ps2ptr<uint8_t>(static_cast<uint32_t>(
                             static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row)->curPositions) + off - 0x10u))));
            vec4f n = vopmsub(vopmula(vert, horiz), horiz, vert);
            n.w = 0.0f;  // 0x402B1F2C vsub.w vf7,vf7,vf7 clears w only
            store(ps2ptr<uint8_t>(
                      static_cast<uint32_t>(static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row)->normals) + off)),
                  n);
        }
    }

    const int32_t mesh = chainObj->meshObject;
    for (int32_t r = 0; r < ps2ptr<::manager::ClothChainDef>(def)->strandCount; ++r) {
        const uint32_t row = rows + static_cast<uint32_t>(r) * 0x18u;
        for (int32_t c = 0; c < ps2ptr<::manager::ClothChainDef>(def)->nodeCount; ++c) {
            // The mesh record is located twice, three GetMeshClass calls each time.
            uint32_t rec;
            {
                const ::manager::MeshWork* const bufs =
                    ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
                const ::manager::MeshWork* const flip =
                    ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
                const ::manager::MeshWork* const dims =
                    ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
                rec = bufs->buffers[flip->bufferIndex] + static_cast<uint32_t>(c) * 0x40u +
                      static_cast<uint32_t>(r) * (dims->cols * 0x40u + 0x10u);
            }
            std::memcpy(ps2ptr<uint8_t>(static_cast<uint32_t>(rec + 0xB0u)),
                        ps2ptr<uint8_t>(static_cast<uint32_t>(
                            static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row)->curPositions) +
                            static_cast<uint32_t>(c) * 0x10u)),
                        16);

            uint32_t dst;
            {
                const ::manager::MeshWork* const bufs =
                    ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
                const ::manager::MeshWork* const flip =
                    ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
                const ::manager::MeshWork* const dims =
                    ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
                dst = bufs->buffers[flip->bufferIndex] + static_cast<uint32_t>(c) * 0x40u +
                      static_cast<uint32_t>(r) * (dims->cols * 0x40u + 0x10u);
            }
            dst += 0xC0u;
            vec4f n = load(ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<uint32_t>(ps2ptr<::manager::ClothStrand>(row)->normals) +
                                      static_cast<uint32_t>(c) * 0x10u)));
            n = vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n))));  // vmul.xyz; w-lane dot; vrsqrt; vmulq.xyz
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(dst)), n);
        }
    }

    const int32_t surface = ps2ptr<::manager::ClothChainDef>(def)->surface;
    const ::manager::DispModelClass* const matBlock = ps2ptr<::manager::LayoutClass>(owner)->dispBlock.get();
    const bool lit = 0.0f < matBlock->currentPacket->shadingParams[3];
    ::kernel::iosDlPushLayer(modelGetDlLayerIndex(
        static_cast<int32_t>(ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(matBlock->model.addr))->entry),
        surface, lit));
    transMicroCode(0);
    modelSetSurface(
        static_cast<int32_t>(ps2ptr<::kernel::IsysModuleObj>(
                                 static_cast<uint32_t>(ps2ptr<::manager::LayoutClass>(owner)->dispBlock->model.addr))
                                 ->entry),
        ps2ptr<::manager::ClothChainDef>(def)->surface);
    transMicroCode(10);
    const ::manager::MeshWork* const bufs =
        ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
    const ::manager::MeshWork* const flip =
        ps2ptr<::manager::MeshWork>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(mesh))));
    const uint32_t cur = bufs->buffers[flip->bufferIndex];
    const ::manager::CameraContext* const cam = ::manager::iosgluGetCameraContext();
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(ps2ptr<uint8_t>(static_cast<uint32_t>(cur + 0x40u))),
                            *reinterpret_cast<const ::kernel::Mat4*>(cam->viewMatrix));
    meshDisp(mesh);
    meshFlip(mesh);
    ::kernel::iosDlPopLayer();
}

// Exact port of DispCloth (PREVIEW MANAGER 0x402b2df0):
// UPGRADED: mods -- DispCloth is hookable
inline int DispCloth(int* clothWork) {
    AOM_MOD_HOOK(DispCloth, clothWork);
    int64_t count = static_cast<int64_t>(static_cast<short>(clothWork[1]));
    int segmentPtr = clothWork[0];

    for (int64_t i = 0; i < count; i++) {
        if (::kernel::ps2mem::ps2ptr<::manager::ClothChain>(static_cast<std::uint32_t>(segmentPtr))->skipDrawOnce ==
            0) {
            // Render this cloth segment
            displayClothSegmentMesh(::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(segmentPtr)));
        } else {
            // Clear skip flag
            ::kernel::ps2mem::ps2ptr<::manager::ClothChain>(static_cast<std::uint32_t>(segmentPtr))->skipDrawOnce = 0;
        }
        segmentPtr += 0x90;  // Next segment
    }

    return 1;
}

// Forward declarations for GetMotionRootDirInfo dependencies

// Exact port of getMotionRootDirInfoFloatFrame (RETAIL MANAGER 0x402326E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022EEF0 -- a one-frame track wraps by its integer part; the lerps are the VU0 forms
// UPGRADED: mods -- getMotionRootDirInfoFloatFrame is hookable
extern "C" inline void* getMotionRootDirInfoFloatFrame(void* outBuf, void* motionRes, float frame) {
    AOM_MOD_HOOK(getMotionRootDirInfoFloatFrame, outBuf, motionRes, frame);
    using namespace vu0;
    const int16_t* mr = reinterpret_cast<const int16_t*>(motionRes);
    const uint8_t* mrb = reinterpret_cast<const uint8_t*>(motionRes);
    const int32_t fmt = reinterpret_cast<const AnimObjResource*>(mrb)->rootDirFormat;
    // The null test is on the raw word: ps2ptr maps a PS2 0 into the low-RAM shadow.
    const uint32_t mdAddr = reinterpret_cast<const AnimObjResource*>(mrb)->rootDirData;
    void* const motionData = ::kernel::ps2mem::ps2ptr<void>(mdAddr);
    const bool hasData = (mr[0] >= 4) && (mdAddr != 0);

    const int32_t n = mr[2];
    int32_t m;
    if (n == 1)
        m = ps2_cvt_w_s(frame);
    else
        m = (n - 1) * ps2_cvt_w_s(ps2_div(frame, static_cast<float>(n - 1)));
    float wrapped = ps2_fsub(frame, static_cast<float>(m));
    if (wrapped == 0.0f && 0.0f < frame)
        wrapped = static_cast<float>(n - 1);
    const int frameFloor = ps2_cvt_w_s(wrapped);
    const float frac = ps2_fsub(wrapped, static_cast<float>(frameFloor));

    if (!hasData)
        return nullptr;
    float* const out = reinterpret_cast<float*>(outBuf);
    if (frac == 0.0f) {
        decodeAnimKeyframeQuat(out, fmt, motionData, frameFloor);
        return reinterpret_cast<void*>(1);
    }
    alignas(16) float kf0[4], kf1[4], kfc[4];  // sp+0, sp+16, sp+32
    decodeAnimKeyframeQuat(kf0, fmt, motionData, frameFloor);
    decodeAnimKeyframeQuat(kf1, fmt, motionData, frameFloor + 1);
    // The other key is flipped onto the dominant one's hemisphere: the sign bit of the 4-lane dot.
    auto flipIfOpposite = [](const float* ref, float* q) {
        const vec4f p = vmul(load(ref), load(q));
        const float dot = ((p.x + p.y) + p.z) + p.w;
        if ((__builtin_bit_cast(uint32_t, dot) & 0x80000000u) != 0)
            store(q, vmulbc_x(load(q), qmtc2(-1.0f)));
    };
    if (frac < 0.5f) {
        std::memcpy(kfc, kf1, 16);
        flipIfOpposite(kf0, kfc);
        const float w = ps2_fsub(1.0f, frac);
        store(out, vmaddbc_w(vmulabc_x(load(kf0), qmtc2(w)), load(kfc), vsubbc_x(VF00, qmtc2(w))));
    } else {
        std::memcpy(kfc, kf0, 16);
        flipIfOpposite(kf1, kfc);
        store(out, vmaddbc_w(vmulabc_x(load(kf1), qmtc2(frac)), load(kfc), vsubbc_x(VF00, qmtc2(frac))));
    }
    return reinterpret_cast<void*>(1);
}

// Forward declaration for GetCharacterClassNodeMatQuaternionPos dependency
namespace {}

}  // namespace manager

#include "../asset/sheet_fs.h"
#include "../character/character_obj.h"
#include "../collision/clip_finder.h"
#include "../debug/debug.h"
#include "../game_util.h"
#include "../geometry/geometry_pointer.h"
#include "../root_dynamics/charrootdyn_chainhang_freefall.h"
#include "../root_dynamics/root_dynamics_motion.h"
#include "../camera/clip_screen.h"
#include "../render/gl_state.h"
#include "../video/mpeg_backend.h"
#include "../render/render_state.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include <cstdint>
#include "../character/character_class.h"
#include "../character/chara_ctrl_control.h"
#include "../character/chara_ctrl_messages.h"
#include "../geometry/layout_obj_debug_reset.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../collision/get_judge_volume_class.h"
#include "../collision/check_collision_inside_of_surface_xz.h"
#include "../geometry/layout_obj_work_size.h"
#include "../nico/create_script_obj.h"
#include <cstdint>
#include "../animation/animation.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../ui/dialogs.h"
#include "../debug/debug_line_object.h"
#include "../lighting/game_light.h"
#include "../math/get_plene_fitting_point_with_normal.h"
#include "../character/get_opt_node_physical_node_id.h"
#include "../collision/judge_volume_class.h"
#include "../geometry/layout_obj_parent_link.h"
#include <cstdint>
#include "../effects/boss_effect.h"
#include "../render/screen_overlay_draw.h"
#include "../render/bg_color_lock.h"
#include "../render/fog_target_params.h"
#include "../render/kprintf_context.h"
#include "../render/screen_effects_includes.h"
#include "../render/zfog.h"
#include "../animation/pqs_anim_frame.h"
#include <cstdint>
#include "motion_includes.h"
#include <cstdint>
#include "motion_includes.h"
#include "../animation/get_size_gaze_ik_work.h"
#include <cstdint>
#include "../animation/animation.h"
#include "get_average_normal.h"
#include "../root_dynamics/root_fitting_ik_switch_accessors.h"
#include "../root_dynamics/root_dynamics_mode_handlers.h"
#include "../root_dynamics/reset_expression_local_height_diff.h"
#include "../lighting/fog_col_man.h"
#include "../geometry/layout_user_clip_func.h"
#include "../geometry/get_layout_root_matrix.h"
#include "../render/layout_sort.h"
#include "../lighting/light_col_man.h"
#include "../lighting/ambient_distant_light.h"
#include "../geometry/init_object_manager_resource_info.h"
#include "../model/reparent_child_objects.h"
#include "../geometry/script_layout.h"
#include "../geometry/sort_list.h"
#include "../model/sub_link_obj.h"
#include "../collision/collision_edge.h"
#include "../collision/col_multi_dep_vtx_info_vertex_normal.h"
#include "../collision/obj_filter.h"
#include "../particle/particle_effect.h"
#include "../effects/wind_includes.h"
#include "../camera/camera_region.h"
#include "../camera/camera_vibration_sequence.h"
#include "../debug/edit_work_tool.h"
#include "../ai/point_data.h"
#include "../lighting/light_param.h"
#include "../geometry/layout_obj_init_flush.h"
#include "../demo/lws_demo_orient_manager_obj.h"
#include "../geometry/script_layout_obj_init.h"
#include "../render/obj_resource_includes.h"
#include "../model/line_object_disp_immediate.h"
#include "../model/line_object_create_delete.h"
#include "../asset/load_cd_files.h"
#include "../save/memory_card.h"
#include "../model/mesh_includes.h"
#include "../model/model_displaylist_init.h"
#include <cstdint>
#include "motion_includes.h"
#include "../root_dynamics/update_parent_point_gp_info.h"
#include "../demo/demo_motion_orient.h"
#include "../demo/child_group_manager_obj.h"
#include "../input/mouse_status.h"
#include "../nico/nicosysd_device_comm.h"
#include "../particle/ptclman_build_mat_packet.h"
#include "../animation/get_turn_limit_interp.h"
#include "../util/rintf.h"
#include "../video/sce_mpeg_decoder_api.h"
#include "../video/sce_mpeg_demux_pss.h"
#include "../audio/se_bd_file.h"
#include "../geometry/layout_class_scale_elem.h"
#include "../nico/exec_script.h"
#include "../geometry/update_layout_geo.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../video/movie_init.h"
#include "../input/pad_history.h"
#include "../sprite/sprite_draw_sprite.h"
#include "../render/particle_sprite_includes.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../video/play_pss.h"
#include "../sprite/sprite_draw_uv_st.h"
#include "../tex/tex_object.h"
#include "../tex/tex_trans.h"
#include "../tex/tex_scale_clut.h"
#include "../geometry/layout_obj_child_links.h"
#include "../animation/update_object_geo.h"
#include <cstdint>
#include "../camera/update_geo_cam_vib_light_trigger.h"
#include "../input/usbdev.h"
#include "../window/window_add_control.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../window/window.h"

#include "../animation/animation.h"
#include "../character/character_class.h"
#include "../collision/collision_db.h"
#include "../geometry/layout_class_geometry_includes.h"
#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "motion_includes.h"
#include "../render/particle_sprite_includes.h"
#include "../window/window.h"
// === end transitional wrapper ===
