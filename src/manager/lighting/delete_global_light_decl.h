#pragma once

// Exact port of DeleteGlobalLight (PREVIEW MANAGER 0x402754C8):
void DeleteGlobalLight(
    int32_t
        lightClass);  // re-emit collapsed -> canonical in src/manager/lighting/global_light_man.h (disasm-RE PICK_FAITHFUL)
