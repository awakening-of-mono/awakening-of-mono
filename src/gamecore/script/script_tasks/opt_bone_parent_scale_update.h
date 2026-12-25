#pragma once
#include "../../../kernel/math/ios_math_constants.h"
#include "script_tasks_boss_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace kernel {
int32_t _isysSendSubMsg(void* queue, const void* msg, int32_t size);
}

namespace gamecore {

// Exact port of nico_optBoneParentScaleUpdateScript (PREVIEW GAMECORE 0x4013E240):
// UPGRADED: mods -- nico_optBoneParentScaleUpdateScript is hookable
//   Script task that normalizes object quaternion and optionally updates bone parent scale.
//   Runs in infinite loop (coroutine), normalizing quaternion each frame using VU0 normalize4.
inline void nico_optBoneParentScaleUpdateScript() {
    AOM_MOD_HOOK(nico_optBoneParentScaleUpdateScript);
    using namespace vu0;

    // Every jal here is a sect=0 MANAGER/KERNEL import, bound by its relocation NAME.
    const int32_t scriptObj = ::kernel::isysGetThisSubThread();  // 4013e260
    ::manager::LayoutClass* const objAddrObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptObj)));  // 4013e26c
    uint8_t* const objAddr = reinterpret_cast<uint8_t*>(objAddrObj);
    uint8_t* const obj = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(objAddr));

    // Setup pointers (lines 4013e274-4013e28c)
    const uint8_t* identityMatrix = reinterpret_cast<const uint8_t*>(::All1Vector);  // All1Vector (see banner)
    uint8_t* obj0x90 = reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::LayoutClass*>(obj)->scale);    // obj+144
    ::manager::GeometryPointer* obj0xc0 = &reinterpret_cast<::manager::LayoutClass*>(obj)->geometryPointer;  // obj+192

    // Main loop (lines 4013e290-4013e318)
    while (true) {
        // Call setup function (line 4013e290)
        ::manager::UpdateLayoutClassPastSimpleGeometry(objAddrObj);  // 4013e290

        // Reset state (lines 4013e298-4013e2a4)
        ::manager::UpdateLayoutClassParentGeometry(objAddrObj, 0,
                                                   0);  // 4013e2a0

        // Normalize quaternion at obj+0x13c (316) using VU0 (lines 4013e2a8-4013e2cc)
        uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(  // 4013e2a8 lw v1,316(s0)
            reinterpret_cast<::manager::LayoutClass*>(obj)->quatPtr.addr));
        vec4f vf14 = load(quatPtr);

        // Normalize4: sum all 4 components (full quaternion normalization)
        vec4f vf15 = vmul(vf14, vf14);  // vf15 = qÂ²
        vf15.x = vf15.x + vf15.y;       // vaddbc.x.y
        vf15.x = vf15.x + vf15.z;       // vaddbc.x.z
        vf15.x = vf15.x + vf15.w;       // vaddbc.x.w

        float Q = vrsqrt(1.0f, qmfc2_x(vf15));  // Q = 1/sqrt(|q|Â²)
        vf15 = vmulq(vf14, Q);                  // normalized quaternion
        store(quatPtr, vf15);

        // Conditional bone parent scale update (lines 4013e2d0-4013e2f8)
        int flag = reinterpret_cast<::manager::LayoutClass*>(obj)->hasGeometryPointer;  // obj+292
        if (flag != 0) {
            // Copy bone transform (line 4013e2e0)
            ::manager::GetGeometryPointerScale(reinterpret_cast<float*>(obj0x90), obj0xc0);  // 4013e2e0
        } else {
            // Load the default parent-scale quad (lines 4013e2f0-4013e2f4):
            // All1Vector (1,1,1,1) per reloc @0x4013e27c/80.
            vec4f identity = load(identityMatrix);
            store(obj0x90, identity);
        }

        float timeScale = gcGlobal()->gameDeltaInv;
        ::manager::UpdateLayoutClassSimpleGeometry(objAddr,
                                                   timeScale);  // 4013e2fc
        ::manager::FlushCollisionWork(scriptObj);               // 4013e304
        ::gamecore::scrRun();

        // Loop continues (line 4013e314 branches back to 4013e290)
    }
}

}  // namespace gamecore
