#pragma once
#include <cstdint>
#include "window_class_struct.h"
#include "window_system.h"

namespace manager {

// Forward declarations
void RequestDeleteWindowObj(uint8_t* obj);

// Exact port of windowCloseAfterChildren (RETAIL MANAGER 0x402DB890)
// Name invented: not in the binary
// UPGRADED: mods -- windowCloseAfterChildren is hookable
inline void windowCloseAfterChildren(uint8_t* win) {
    AOM_MOD_HOOK(windowCloseAfterChildren, win);
    ::manager::WindowClass* const a0Obj = reinterpret_cast<::manager::WindowClass*>(win);
    uint32_t t0_u32, v1_u32, v0_u32, a3_u32, a0_u32, a1_u32, a2_u32;
    uint8_t* a3_ptr{};
    uint64_t v0_64{};
    uint32_t s0_u32, s1_u32, s2_u32, s3_u32;

    t0_u32 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(win));
    ::manager::WindowClass* t0_ptr = a0Obj;

    s2_u32 = t0_ptr->handle;
    uint8_t* s2_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(s2_u32);

    // Unlink from doubly-linked list
    v1_u32 = reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->prev.addr;
    if (v1_u32 != 0) {
        a3_u32 = static_cast<uint32_t>(reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->parent);
        v0_u32 = reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->next.addr;
        reinterpret_cast<::manager::WindowHandle*>(static_cast<std::uintptr_t>(v1_u32))->next.addr = v0_u32;
    } else {
        a3_u32 = static_cast<uint32_t>(reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->parent);
    }
    v1_u32 = reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->next.addr;
    if (v1_u32 != 0) {
        v0_u32 = reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->prev.addr;
        reinterpret_cast<::manager::WindowHandle*>(static_cast<std::uintptr_t>(v1_u32))->prev.addr = v0_u32;
    }

    WindowSystemState* const global_base =
        ::kernel::ps2mem::ps2ptr<WindowSystemState>(static_cast<std::uint32_t>(cell::manager::windowState));
    a0_u32 = cell::manager::windowState;

    v1_u32 = static_cast<uint32_t>(global_base->listHead);
    if (s2_u32 == v1_u32) {
        v0_u32 = reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->next.addr;
        global_base->listHead = static_cast<int32_t>(v0_u32);
    }

    v0_u32 = static_cast<uint32_t>(global_base->listTail);
    if (s2_u32 == v0_u32) {
        v0_u32 = reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->prev.addr;
        global_base->listTail = static_cast<int32_t>(v0_u32);
    }

    reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->next.addr = 0;
    reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->prev.addr =
        0;  // delay slot of the plain beq: runs on both paths
    if (a3_u32 != 0) {
        a3_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(a3_u32);
        {
            ::manager::WindowClass* const parentObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(
                reinterpret_cast<::manager::WindowHandle*>(a3_ptr)->window.addr);

            a0_u32 = 0xFFFFFEFF;
            a1_u32 = 512;
            a2_u32 = 1;

            v0_64 = parentObj->flags;
            v0_64 = v0_64 &
                    static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(a0_u32)));  // addiu sign-extends
            parentObj->flags = v0_64;

            v0_64 = parentObj->flags;
            v0_64 = v0_64 | static_cast<uint64_t>(a1_u32);
            parentObj->flags = v0_64;

            parentObj->raiseRequest = static_cast<int32_t>(a2_u32);
            parentObj->hitMask = 0;

            v0_u32 = parentObj->controls;

            if (v0_u32 != 0) {
                reinterpret_cast<::manager::WindowControl*>(static_cast<std::uintptr_t>(v0_u32))->hitFlags = 0;
                while (true) {
                    v0_u32 = reinterpret_cast<::manager::WindowControl*>(static_cast<std::uintptr_t>(v0_u32))->next;
                    if (v0_u32 == 0)
                        break;
                    reinterpret_cast<::manager::WindowControl*>(static_cast<std::uintptr_t>(v0_u32))->hitFlags = 0;
                }
            }
        }
    }
    s3_u32 = t0_u32 + static_cast<uint32_t>(offsetof(::manager::WindowClass, group));

    for (;;) {  // 4011d934
        a0_u32 = s3_u32;
        a1_u32 = 0;
        v0_u32 = static_cast<uint32_t>(::kernel::isysGroupForFirst(static_cast<int32_t>(a0_u32)));

        s1_u32 = 0;
        // 4011d944 `daddu s0,zero,zero` is the delay slot of the PLAIN beq at 4011d940, so it runs
        // on BOTH paths -- including the one that skips the loop entirely.
        s0_u32 = 0;
        if (v0_u32 != 0) {
            do {  // 4011d948
                a0_u32 = v0_u32;
                a1_u32 = 0;
                // 4011d954 `lw s0,0(v0)` is the jal's DELAY SLOT: it reads the PRE-call v0, i.e. the node
                // being passed in, not the one coming back. node->obj is folded into the host iterator.
                s0_u32 = a0_u32;
                v0_u32 = static_cast<uint32_t>(::kernel::isysGroupForNext(static_cast<int32_t>(a0_u32)));

                s1_u32 = s1_u32 + 1;
            } while (v0_u32 != 0);
        }
        if (s0_u32 != 0) {
            a0_u32 = s0_u32;
            a1_u32 = 0;
            ::kernel::isysGroupForExit(static_cast<int32_t>(a0_u32));
        }
        if (s1_u32 == 0)
            break;
        ::kernel::isysSleepSubThread();
    }

    // Epilogue and tail call
    a0_u32 = static_cast<uint32_t>(reinterpret_cast<::manager::WindowHandle*>(s2_ptr)->obj);
    RequestDeleteWindowObj(::kernel::ps2mem::ps2ptr<uint8_t>(a0_u32));
    // Tail call - function does not return
}

}  // namespace manager
