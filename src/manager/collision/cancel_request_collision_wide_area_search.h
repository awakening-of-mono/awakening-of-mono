#pragma once

// Exact port of CancelRequestCollisionWideAreaSearch (PREVIEW MANAGER 0x402A4DD0)
// UPGRADED: mods -- CancelRequestCollisionWideAreaSearch is hookable
// The empty body is faithful: the binary is `jr ra` + `nop`, and the next symbol is 8 bytes on.
inline void CancelRequestCollisionWideAreaSearch() {
    AOM_MOD_HOOK(CancelRequestCollisionWideAreaSearch);
    /* 0x402A4DD0: jr ra; nop — genuinely empty */
}
