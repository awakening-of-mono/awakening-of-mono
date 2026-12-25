#pragma once

#include "../../manager/camera/camera_context_struct.h"
#include "camera_decls.h"
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/platform/coop_view_backend.h"

namespace gamecore {
// Forward declarations for st_camfinalizer.
extern void scrRun();  // canonical: script/scr_condition.h (0x40187200) — fiber yield

// Exact port of st_camfinalizer (PREVIEW GAMECORE 0x401100A8):
// UPGRADED: coop -- on P2's split frames the eye and direction come from P1's kept camera context
// UPGRADED: mods -- st_camfinalizer is hookable
[[noreturn]] inline void st_camfinalizer() {
    AOM_MOD_HOOK(st_camfinalizer);
    // --- INIT (one-time) ---
    // Source: gcGlobalVar+0x490 = 0x40209490
    // Dest:   gcGlobalVar+0x340 = 0x40209340
    std::uint64_t* src = &camFinalizerTargetSrc();
    std::uint64_t* dst = reinterpret_cast<std::uint64_t*>(&gcGlobal()->cameraPos[0]);
    // Copy 0x30 bytes (6 x 64-bit words): offsets 0x00, 0x08, 0x10, 0x18, 0x20, 0x28
    dst[0] = src[0];  // +0x00
    dst[1] = src[1];  // +0x08
    dst[2] = src[2];  // +0x10
    dst[3] = src[3];  // +0x18
    dst[4] = src[4];  // +0x20
    dst[5] = src[5];  // +0x28

    // Store All1Vector (1,1,1,1) at gcGlobalVar+0x370 = 0x40209370 (sq t0,48(v0))
    // All1Vector is at KERNEL 0x40033080: {1.0f, 1.0f, 1.0f, 1.0f}
    float* all1 = &gcGlobal()->frameCameraPos[0];
    all1[0] = 1.0f;
    all1[1] = 1.0f;
    all1[2] = 1.0f;
    all1[3] = 1.0f;

    // Clear gcGlobalVar+0x480 = 0x40209480 (sw zero,-27520(t2))
    camFinalizerReady() = 0;

    std::uint8_t* const gv340 = reinterpret_cast<std::uint8_t*>(&gcGlobal()->cameraPos[0]);
    std::uint8_t* const gv350 = gv340 + 0x10;  // 0x40209350
    std::int32_t* const flagPtr = &camFinalizerPause();

    // --- LOOP (infinite, yields via scrRun) ---
    while (true) {
        std::memcpy(gv350, gv340, 16);  // *(+0x350) = *(+0x340), 128-bit

        std::int32_t flag = *flagPtr;
        if (flag == 0) {
            // Get camera context (called twice in binary, but returns same global pointer)
            ::manager::CameraContext* camCtx =
                reinterpret_cast<::manager::CameraContext*>(::kernel::platform::coop::simCameraContext(
                    reinterpret_cast<std::uint8_t*>(::manager::iosgluGetCameraContext())));
            // Store camCtx+0x140 (eye point, 128-bit) to +0x340
            std::memcpy(gv340, camCtx->position, 16);
            // Store camCtx+0x150 (direction, 128-bit) to +0x360
            std::memcpy(gv340 + 0x20, camCtx->direction, 16);  // gv340+0x20 = 0x40209360
        }

        // Common path: get camera context and snapshot eye to +0x370
        ::manager::CameraContext* camCtx =
            reinterpret_cast<::manager::CameraContext*>(::kernel::platform::coop::simCameraContext(
                reinterpret_cast<std::uint8_t*>(::manager::iosgluGetCameraContext())));
        std::memcpy(gv340 + 0x30, camCtx->position, 16);  // gv340+0x30 = 0x40209370
        AOM_DBG_CAMERA_FINALIZE(gv340, flag);

        // Cooperative yield — scrRun suspends this fiber until next frame
        ::gamecore::scrRun();
    }
}
}  // namespace gamecore
