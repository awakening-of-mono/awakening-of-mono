#pragma once

namespace manager {

void frameDescriptorProcess(int64_t mpegCtx, int64_t frameRecAddr);
void frameRenderStateSetup(int64_t mpegCtx, int64_t fieldRecA, int64_t fieldRecB);

// Exact port of _sceMpegOutputFrame (PREVIEW MANAGER 0x402E8298)
// UPGRADED: mods -- _sceMpegOutputFrame is hookable
inline void _sceMpegOutputFrame(uint8_t* obj, int unreadA1, int pictureCount) {
    AOM_MOD_HOOK(_sceMpegOutputFrame, obj, unreadA1, pictureCount);
    if (pictureCount != 0) {
        int mode184 = *reinterpret_cast<int32_t*>(obj + 0x184);
        int mode160 = *reinterpret_cast<int32_t*>(obj + 0x160);

        if (mode184 == 3) {
            uint32_t param;
            if (mode160 == 3) {
                param = *reinterpret_cast<uint32_t*>(obj + 0x1d4);
            } else {
                param = *reinterpret_cast<uint32_t*>(obj + 0x1c8);
            }
            // 0x401382d0 `jal 0x402e7af8` with a0=s0(obj), a1=param.  The 0x401382cc
            // `addiu a2,a3,-1` in the delay-slot region is dead (callee is 2-arg).
            frameDescriptorProcess(reinterpret_cast<int64_t>(obj), static_cast<int32_t>(param));
        } else {
            uint32_t param1, param2;
            if (mode160 == 3) {
                param1 = *reinterpret_cast<uint32_t*>(obj + 0x1e4);
                param2 = *reinterpret_cast<uint32_t*>(obj + 500);  // 0x1f4
            } else {
                param1 = *reinterpret_cast<uint32_t*>(obj + 0x1d8);
                param2 = *reinterpret_cast<uint32_t*>(obj + 0x1e8);
            }
            // 0x401382fc `jal 0x402e7db8` with a0=s0(obj), a1=param1, a2=param2.  The
            // 0x401382f8 `addiu a3,a3,-1` is dead (callee is 3-arg).
            frameRenderStateSetup(reinterpret_cast<int64_t>(obj), static_cast<int32_t>(param1),
                                  static_cast<int32_t>(param2));
        }
    }

    // Transition state from 1 to 2
    int state = *reinterpret_cast<int32_t*>(obj + 0x108);
    if (state == 1) {
        *reinterpret_cast<int32_t*>(obj + 0x108) = 2;
    }
}

}  // namespace manager
