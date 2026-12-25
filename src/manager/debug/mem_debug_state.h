// Exact port of getObjInitMessageDebugSw (PREVIEW MANAGER 0x4027EF78)
// UPGRADED: mods -- getObjInitMessageDebugSw is hookable
inline int* getObjInitMessageDebugSw() {
    AOM_MOD_HOOK(getObjInitMessageDebugSw);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::objInitMessageDebugSw));
}

// Exact port of getMemoryInfoMode (PREVIEW MANAGER 0x4027FA98)
// UPGRADED: mods -- getMemoryInfoMode is hookable
inline int* getMemoryInfoMode() {
    AOM_MOD_HOOK(getMemoryInfoMode);
    return reinterpret_cast<int*>(&memoryInfoMode());
}

// Exact port of getMemoryInfoLightSw (PREVIEW MANAGER 0x4027FAA8)
// UPGRADED: mods -- getMemoryInfoLightSw is hookable
inline int* getMemoryInfoLightSw() {
    AOM_MOD_HOOK(getMemoryInfoLightSw);
    return reinterpret_cast<int*>(&memoryInfoLightSw());
}

// Exact port of objectmanager_mallocerrorfunc (PREVIEW MANAGER 0x4027FAB8).
// UPGRADED: mods -- objectmanager_mallocerrorfunc is hookable
inline void objectmanager_mallocerrorfunc() {
    AOM_MOD_HOOK(objectmanager_mallocerrorfunc);
    // Use getMemoryInfoMode() instead of a second extern for cell memoryInfoMode to avoid modeling the same cell twice.
    if (*getMemoryInfoMode() == 0)
        return;  // 4027fabc/fac0

    int32_t* p = reinterpret_cast<int32_t*>(&memInfoTotals());  // 4027facc
    int32_t count = 13;                                   // 4027fac8
    int32_t v = *p;                                       // 4027fad0
    for (;;) {
        p += 1;      // 4027fad8
        count -= 1;  // 4027fadc
        if (v == 0) {
            __debugbreak();  // 4027fae4 break (trap to debugger)
        }
        if (count < 0)
            break;  // 4027faf0 bgezl, not taken
        v = *p;     // 4027faf4 (branch-likely delay slot)
    }
}
