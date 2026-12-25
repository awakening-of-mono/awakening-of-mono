#pragma once

// Exact port of CreateEndAutoModFile (PREVIEW MANAGER 0x402D3060):
// UPGRADED: mods -- CreateEndAutoModFile is hookable
//   Empty stub — jr ra; nop in MANAGER binary.
inline void CreateEndAutoModFile() {
    AOM_MOD_HOOK(CreateEndAutoModFile);
}
