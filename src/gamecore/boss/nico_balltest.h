#pragma once
#include "../gamecore_cells_scalar.h"
#include <cstdint>
#include "../boot/gc_global_var_struct.h"
#include "../nico/nico_script_funcs_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/kernel.h"                   // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../player/player_start.h"
#include "../../manager/geometry/script_layout_obj_init.h"
#include "../../manager/geometry/layout_class_struct.h"

inline std::int32_t getPointPosFromEvent(int pathInfo, std::int16_t eventId, void* outPos);

namespace gamecore {

inline void scrRun();
// Exact port of nico_balltest (RETAIL GAMECORE 0x4014AF78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40145460 -- 384-byte frame; the 0x78-byte slide record at sp+0x40
// UPGRADED: mods -- nico_balltest is hookable
inline void nico_balltest() {
    AOM_MOD_HOOK(nico_balltest);
    using namespace vu0;

    // One array so the finder, the axis, the step and the slide record keep the binary's sp offsets.
    // Low-4GB arena: GetCollisionDB hands the finder at sp+0 to DeleteCollisionFinder as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0xF0, 0x10);
    std::uint8_t* const spArena = reinterpret_cast<std::uint8_t*>(s_frame);
    std::memset(spArena, 0, 0xF0);
    float* const buf_sp = reinterpret_cast<float*>(spArena);        // sp+0x00 collision finder
    float* const buf10 = reinterpret_cast<float*>(spArena + 0x20);  // sp+0x20
    float* const buf20 = reinterpret_cast<float*>(spArena + 0x30);  // sp+0x30
    float* const buf30 = reinterpret_cast<float*>(spArena + 0x40);  // sp+0x40 slide record [0x40,0xB8)
    float* const buf70 = reinterpret_cast<float*>(spArena + 0xC0);  // sp+0xC0
    float* const buf80 = reinterpret_cast<float*>(spArena + 0xD0);  // sp+0xD0
    float* const buf90 = reinterpret_cast<float*>(spArena + 0xE0);  // sp+0xE0

    int32_t framesLeft = 299;  // Loop counter

    // Float register setup
    float gravity = -0x1.d66664p+3f;  // 0xC16B3332, one ulp off -14.7f
    float angleScale = 32768.0f;      // 0x47000000 angle scale
    float piApprox = 0x1.921fb4p+1f;  // 0x40490FDA, one ulp below pi
    float transXZ = 0.0f;
    float spinRate = 0.0f;
    float f21 = 0.5f;  // 0x3F000000
    float f20;

    // Get current NICO object
    void* s6_obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    // Get derived object
    ::manager::LayoutClass* const s0_objObj = ::manager::GetLayoutClass(static_cast<uint8_t*>(s6_obj));
    uint8_t* s0_obj = reinterpret_cast<uint8_t*>(s0_objObj);

    // Initialize buf10 to zero (0x10 bytes = 16)
    std::memset(buf10, 0, 16);

    // Set buf10[2] = 1.0
    buf10[2] = 1.0f;

    // Call setup functions
    ::manager::UpdateLayoutClassPastSimpleGeometry(s0_objObj);

    uint32_t* s6_u32 = reinterpret_cast<uint32_t*>(s6_obj);
    const uint32_t s6_data = *s6_u32;
    ::manager::InitCollisionFinder(reinterpret_cast<uint32_t*>(buf_sp), s6_data, 128);

    auto* const s3_global = gcGlobal();

    // Setup pointers
    ::manager::LayoutClass* s0_u8 = s0_objObj;
    uint8_t* velocity = reinterpret_cast<uint8_t*>(&s0_u8->velocity[0]);  // 0x30
    uint8_t* stepVec = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(buf20));
    uint8_t* moveDir = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(buf80));
    uint8_t* s2 = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(buf70));
    uint8_t* s7_ptr = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(buf90));

    // section 5 + 0x110C, gcGlobalVar + 0xEAC -- getPendulumGravityRatio's cell.
    const float* const gravityRatio = &pendulumGravityRatio();
    transXZ = spinRate;
    while (framesLeft != -1) {
        ::manager::UpdateLayoutClassPastSimpleGeometry(s0_objObj);
        f20 = s3_global->gameDelta;

        s0_u8->velocity[1] = ps2_fadd(s0_u8->velocity[1], ps2_fmul(ps2_fmul(*gravityRatio, gravity), f20));
        store(stepVec, vmulbc_xyz_x(load(velocity), qmtc2(f20)));

        uint8_t* pos = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->posPtr.addr);
        store(pos, vadd_xyz(load(pos), load(stepVec)));

        pos = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->posPtr.addr);
        *reinterpret_cast<float*>(pos + 4) =
            ps2_fadd(*reinterpret_cast<float*>(pos + 4),
                     ps2_fmul(ps2_fmul(ps2_fmul(ps2_fmul(*gravityRatio, gravity), f21), f20), f20));

        void* col_pos = ::kernel::ps2mem::ps2ptr<void>(s0_u8->prevPosPtr.addr);

        ::manager::GetCollisionDB(reinterpret_cast<int32_t*>(buf_sp),
                                  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&s3_global->worldColiGroup)),
                                  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s6_obj)), f21,
                                  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pos)),
                                  static_cast<uint32_t>(reinterpret_cast<uintptr_t>(col_pos)));

        int64_t collided = ::manager::SlideCollisionFinder4D(
            reinterpret_cast<uint8_t*>(buf30), static_cast<const float*>(col_pos), reinterpret_cast<const float*>(pos),
            reinterpret_cast<uint8_t*>(buf_sp), nullptr, f21,
            0x1.0624dcp-10f);  // 0x3A83126E, one ulp below 0.001f

        if (collided != 0) {
            store(pos, load(buf30));

            uint8_t* pos2 = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->posPtr.addr);
            uint8_t* col_pos2 = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->prevPosPtr.addr);
            store(moveDir, vsub(load(pos2), load(col_pos2)));

            vec4f vf7 = vmul(load(moveDir), load(moveDir));
            vec4f acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            f20 = vsqrt(vf7.w);
            f20 = ps2_fadd(f20, f20);

            vec4f vf5 = load(moveDir);
            vf7 = vmul(vf5, vf5);
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(moveDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));

            vf5 = load(moveDir);
            const vec4f vf6 = load(::YUnitVector);
            store(s2, vopmsub(vopmula(vf5, vf6), vf6, vf5));

            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                reinterpret_cast<float*>(buf90),
                static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(f20, angleScale), piApprox))),
                reinterpret_cast<const float*>(buf70));

            uint8_t* quat_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->quatPtr.addr);
            store(quat_ptr, quat_mul(load(quat_ptr), load(s7_ptr)));

            store(buf10, load(buf70));
            spinRate = ps2_fmul(f20, s3_global->gameDeltaInv);
        } else {
            // The rotation lands in sp+0xC0 (a0 = s2), about the stored axis sp+0x20.
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                reinterpret_cast<float*>(buf70),
                static_cast<int16_t>(
                    ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fmul(spinRate, s3_global->gameDelta), angleScale), piApprox))),
                reinterpret_cast<const float*>(buf10));

            uint8_t* quat_ptr2 = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->quatPtr.addr);
            store(quat_ptr2, quat_mul(load(quat_ptr2), load(s2)));
        }

        {
            uint8_t* quat_ptr3 = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->quatPtr.addr);
            const vec4f vf14 = load(quat_ptr3);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            store(quat_ptr3, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));
        }

        uint8_t* ptr138_3v = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->prevPosPtr.addr);
        uint8_t* ptr134_3v = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->posPtr.addr);
        ::manager::charrootdyn_getvelocity(reinterpret_cast<float*>(velocity),
                                           reinterpret_cast<const float*>(ptr134_3v),
                                           reinterpret_cast<const float*>(ptr138_3v), s3_global->gameDeltaInv);
        ::manager::UpdateLayoutClassSimpleGeometry(s0_obj, s3_global->gameDeltaInv);

        void* attain = ::kernel::ps2mem::ps2ptr<uint8_t>(s0_u8->nodeMatrices2.addr);
        ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(attain),
                                  *reinterpret_cast<const ::kernel::Mat4*>(attain), transXZ, 0.5f, transXZ);

        ::manager::UpdateLayoutClassGeometry(s0_objObj);

        ::gamecore::scrRun();

        framesLeft--;
    }
}

}  // namespace gamecore
