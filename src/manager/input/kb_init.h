#pragma once

#include <cstdint>
#include "kb_work_struct.h"

namespace manager {

inline void usbdevAddCallbackFunc(void* callback, int32_t type);

// Exact port of kbInit (RETAIL MANAGER 0x402CF038)
// UPGRADED: mods -- kbInit is hookable
inline void kbInit() {
    AOM_MOD_HOOK(kbInit);
    KbWork* const work = ::kernel::ps2mem::ps2ptr<KbWork>(cell::manager::kbWork);

    work->bank = 0;             // 402cf048 sw zero,9224(v0)
    work->latchedModifier = 0;  // 402cf050 sw zero,9220(v0)
    work->modifier = 0;         // 402cf058 sw zero,3072(v0)

    KbKeyState* const banks[3] = {work->history[0], work->history[1], work->keys};
    for (int32_t b = 0; b < 3; ++b) {
        KbKeyState* p = banks[b];
        for (int32_t i = 255; i >= 0; --i) {  // 402cf068 a0=255, bgez
            p->flags &= 0xFFFFFFF0u;
            ++p;  // 402cf090 addiu v1,v1,12
        }
    }

    usbdevAddCallbackFunc(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::manager::mcSlotBitArraySync))),
                          1);  // 401117ec j 0x402c4ca8
}

}  // namespace manager
