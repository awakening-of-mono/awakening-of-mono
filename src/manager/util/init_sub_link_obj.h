#pragma once

void InitTwoWayLink(uint8_t* link, uint8_t* owner);

// Exact port of InitSubLinkObj (PREVIEW MANAGER 0x4028FE80):
// UPGRADED: mods -- InitSubLinkObj is hookable
inline void InitSubLinkObj(int32_t obj, uint32_t deleteFuncPtr, uint32_t setupFunc, int64_t param4) {
    AOM_MOD_HOOK(InitSubLinkObj, obj, deleteFuncPtr, setupFunc, param4);
    // iosMallocAlign is a KERNEL import, NOT a MANAGER symbol (MANAGER.XFF R_MIPS_26 sym 'iosMallocAlign' sym.addr=0x00003848 sect=0). Call ::kernel:: directly.

    // s1 = (byte at obj+8 == 0x15) ? obj+0x1c : 0
    int32_t workPtr1 = 0;
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type ==
        ::kernel::kSubLinkObj) {
        workPtr1 = obj + 0x1c;
    }

    // Always call InitTwoWayLink, even if workPtr1 is 0 (0x400dfed0 `jal 0x402c12f0` is
    // unconditional; the `movz` above leaves s1 == 0 for every type but 0x15, and the callee's
    // three stores then land on absolute 0/4/8 — the low-RAM shadow, hence ps2ptr).
    InitTwoWayLink(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(workPtr1)),
                   ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // Allocate: iosMallocAlign(*(obj)=heapID, param4=size, 16=align). Size is param4, NOT a
    // hardcoded 16 (the prior 3-arg port dropped param4 and hardcoded the size).
    int32_t heapID = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(obj));
    void* sublinkData = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(heapID),
                                                 static_cast<size_t>(static_cast<uint32_t>(param4)), 16);

    // Store allocation result at workPtr1+0x10
    // 400dfeec `sw v0,16(s1)` -- 4 bytes; ps2ptr because workPtr1 is 0 for every type but
    // 0x15, the same reason the InitTwoWayLink call above uses it.
    ::kernel::ps2mem::ps2ptr<SubLinkClass>(static_cast<uint32_t>(workPtr1))->deleteFuncInfo =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sublinkData));

    // s4 = (byte at obj+8 == 0x15) ? obj+0x1c : 0 (re-checked)
    int32_t workPtr2 = 0;
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type ==
        ::kernel::kSubLinkObj) {
        workPtr2 = obj + 0x1c;
    }

    // Store deleteFuncPtr at workPtr2+0xc (unconditional — it is the delay slot of `beq setup,0`)
    ::kernel::ps2mem::ps2ptr<SubLinkClass>(static_cast<std::uint32_t>(workPtr2))->deleteFunc = deleteFuncPtr;

    // If setupFunc != 0, tail-call memcpy(buffer, setupFunc, param4). The `j` at 0x4028ff30
    // resolves (XFF R_MIPS_26) to the runtime-linked symbol `memcpy` — the prior port
    // fabricated a 2-arg `extern void memcpy(int32_t,uint32_t)` (rule #3 violation).
    if (setupFunc != 0) {
        std::memcpy(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(sublinkData)),
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(setupFunc)),
                    static_cast<size_t>(param4));
    }
}
