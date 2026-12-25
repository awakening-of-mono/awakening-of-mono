#pragma once
// Exact port of cameraEmptyEntry (PREVIEW GAMECORE 0x401C5A18)
// Name invented: not in the binary
// UPGRADED: mods -- cameraEmptyEntry is hookable
//   Empty function - just returns immediately.
//   Likely a vtable entry for a no-op implementation.
inline void cameraEmptyEntry() {
    AOM_MOD_HOOK(cameraEmptyEntry);
    // jr ra; nop
    return;
}
