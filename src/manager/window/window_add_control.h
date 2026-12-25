#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"  // kernel::iosMallocAlign (0x40003848), kernel::iosSPrintf (0x40006138)
#include "window_class_struct.h"

namespace manager {

// Exact port of windowAddControl (PREVIEW MANAGER 0x402CBDF0)
// UPGRADED: mods -- windowAddControl is hookable
inline int32_t windowAddControl(int32_t window, const WindowAddControlRec* p) {
    AOM_MOD_HOOK(windowAddControl, window, p);
    // 4011BDF0..4011BE1C prologue; a2=16 and a1=208 are the malloc alignment and size.
    const WindowHandle* const node = ::kernel::ps2mem::ps2ptr<const WindowHandle>(static_cast<uint32_t>(window));

    const int32_t* obj = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(node->obj));
    WindowControl* rec =
        static_cast<WindowControl*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(obj[0]), 208, 16));

    if (rec == nullptr)
        return 0;

    WindowClass* winClass = node->window.get();
    rec->window = node->window;
    ::kernel::iosSPrintf(
        rec->name,
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::windowFmtStr)),  // "%s"
        reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(p->name))));

    // 4011BE50 / 4011BE58
    rec->index = p->index;
    rec->type = p->type;

    // 4011BE5C..4011BE78: ldl/ldr + sdl/sdr pairs -- two UNALIGNED 64-bit moves, i.e. a
    // 16-byte copy.  (LE MIPS: `ldr rt,N` + `ldl rt,N+7` = load at N.)
    std::memcpy(&rec->x, p->rect, 16);

    // 4011BE7C..4011BED4: the two source quads fanned out into four destination quads, in
    // binary store order.
    const uint64_t q0lo = p->backColorRG;
    const uint64_t q0hi = p->backColorBA;
    const uint64_t q1lo = p->foreColorRG;
    const uint64_t q1hi = p->foreColorBA;
    rec->backColorRG = q0lo;        // 4011BE80
    rec->backColorBA = q0hi;        // 4011BE88
    rec->normalBackColorRG = q0lo;  // 4011BE90
    rec->normalBackColorBA = q0hi;  // 4011BE98
    rec->hoverBackColorRG = q0lo;   // 4011BEA0
    rec->hoverBackColorBA = q0hi;   // 4011BEA8
    rec->foreColorRG = q1lo;        // 4011BEB0
    rec->foreColorBA = q1hi;        // 4011BEB8
    rec->normalForeColorRG = q1lo;  // 4011BEC0
    rec->normalForeColorBA = q1hi;  // 4011BEC8
    rec->hoverForeColorRG = q1lo;   // 4011BED0
    rec->unused_normalFontColor5 = 1;  // 4011BED8 sw a1 (a1 = 1 @4011BE48)
    rec->hoverForeColorBA = q1hi;  // 4011BEDC
    rec->unused_fontColor5 = 1;    // 4011BEE0
    rec->unused_hoverFontColor5 = 0;  // 4011BEE4

    // 4011BEE8..4011BF04
    rec->content = p->content;
    rec->itemRecord = p->itemRecord;
    rec->callback = p->callback;
    rec->actionCallback = p->actionCallback;

    // 4011BF08..4011BF18: singly-linked push onto the window class's control list head
    // (the same word CreateWindowObj zeroes -- window.h W32(0x3e4, 0)).
    const int32_t recId = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rec)));
    rec->next = winClass->controls;
    winClass->controls = recId;

    return recId;  // 4011BE4C daddu v0,s0,zero
}

}  // namespace manager
