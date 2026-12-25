#pragma once
#include "seamless_stage_env_struct.h"
#include "stage_camera_decls.h"

namespace gamecore {

inline uint16_t stagemanager_checkstageAlreadyLoadedByStrptr(const uint32_t* strPtr);
extern int32_t DldSysUndefSymbol;

// Exact port of finishLoadMotList (PREVIEW GAMECORE 0x401FB088)
// UPGRADED: mods -- finishLoadMotList is hookable
inline int finishLoadMotList(uint32_t* motListRef) {
    AOM_MOD_HOOK(finishLoadMotList, motListRef);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t list = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(motListRef));  // 401fb0a0
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            list = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (list == 0)
        return 1;  // 401fb0f8
    // 401fb100..124 tests the first entry, then the loop re-tests at 401fb148..164: only the
    // back-reference target, never the sentinel.
    for (uint32_t entry = list;; entry += 4u) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(entry);
        const uint32_t target = tag.back() != 0 ? *ps2ptr<uint32_t>(entry - tag.back()) : 0u;
        if (target == 0)
            return entry == list ? 0 : 1;  // 401fb124 (v0 = 0) / 401fb168 (v0 = 1)
        if (stagemanager_checkstageAlreadyLoadedByStrptr(ps2ptr<const uint32_t>(entry)) == 0)
            return 0;  // 401fb138 / 140
    }
}

extern int32_t getModuleSize(int32_t obj);

// Exact port of seamlessstage_mallocerrorfunc (PREVIEW GAMECORE 0x401217A8)
// UPGRADED: mods -- seamlessstage_mallocerrorfunc is hookable
inline void seamlessstage_mallocerrorfunc() {
    AOM_MOD_HOOK(seamlessstage_mallocerrorfunc);
    int32_t lastPtr = 0;
    // a0 = 0x40209854 (sect5 symBase 0x40208df0 + 0xa64) — see relocs above.
    int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(cell::gamecore::seamlessStageObjectGroup));

    if (node != 0) {
        do {
            lastPtr = node;                // 401217d8 / 401217fc lw s1,0(s0): folded into the host iterator
            (void)getModuleSize(lastPtr);  // return discarded in original
            node = ::kernel::isysGroupForNext(node);
        } while (node != 0);
    }

    if (lastPtr != 0) {
        ::kernel::isysGroupForExit(lastPtr);  // tail call in original
    }
}

// Exact port of isSeamlessStage (PREVIEW GAMECORE 0x40121838)
// leaf, no frame.
// UPGRADED: mods -- isSeamlessStage is hookable
inline int isSeamlessStage() {
    AOM_MOD_HOOK(isSeamlessStage);
    return seamlessStageEnv()->isSeamlessStage;
}
}  // namespace gamecore
