#pragma once

// Exact port of DebugDumpMotion (PREVIEW MANAGER 0x402387C8):
// UPGRADED: mods -- DebugDumpMotion is hookable
inline void DebugDumpMotion() {
    AOM_MOD_HOOK(DebugDumpMotion);
}
