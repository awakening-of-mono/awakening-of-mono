#pragma once

#include "../kernel_decls.h"

namespace kernel {
// Exact port of iosDlGetCreateAdrs (PREVIEW KERNEL 0x40013468)
// UPGRADED: mods -- iosDlGetCreateAdrs is hookable
inline int32_t iosDlGetCreateAdrs() {
    AOM_MOD_HOOK(iosDlGetCreateAdrs);
    const DlStateRecord* const dls = dlState();  // 40013468/70
    const std::int32_t idx = dls->workBufId;        // 40013474
    const std::int32_t sel = (idx != 0) ? 0 : 1;    // 4001346c, 4001347c
    return dls->transAdrs[sel];                     // 40013478/80/84
}

// Exact port of iosDlGetEndAdrs (PREVIEW KERNEL 0x40013178)
// UPGRADED: mods -- iosDlGetEndAdrs is hookable
inline int32_t iosDlGetEndAdrs() {
    AOM_MOD_HOOK(iosDlGetEndAdrs);
    const DlStateRecord* const dls = dlState();  // 40013178/80
    const std::int32_t sizeG = ::dlPacketQwords();  // 4001317c/84
    const std::int32_t idx = dls->workBufId;     // 40013188
    const std::int32_t base = dls->bufferBase[idx];  // 40013190/94/98
    return base + (sizeG << 4) - 4096;  // 4001318c, 4001319c, 400131a4
}

// Exact port of iosDlGetLayer (PREVIEW KERNEL 0x400131A8)
// UPGRADED: mods -- iosDlGetLayer is hookable
inline int32_t iosDlGetLayer() {
    AOM_MOD_HOOK(iosDlGetLayer);
    return dlState()->layer;
}

// Exact port of iosDlGetLayerNum (PREVIEW KERNEL 0x400132D8)
// UPGRADED: mods -- iosDlGetLayerNum is hookable
inline int32_t iosDlGetLayerNum() {
    AOM_MOD_HOOK(iosDlGetLayerNum);
    // 400132d8/dc -> DLS = 0x40055718; 400132e0 lw v0,20(v1) -> DLS + 0x14 = 0x4005572C.
    return dlState()->layerNum;
}

// Exact port of iosDlGetTransAdrs (PREVIEW KERNEL 0x40012B90)
// UPGRADED: mods -- iosDlGetTransAdrs is hookable
inline int32_t iosDlGetTransAdrs() {
    AOM_MOD_HOOK(iosDlGetTransAdrs);
    DlStateRecord* const dls = dlState();
    const std::int32_t idx = dls->workBufId;  // 40012b98
    return dls->transAdrs[idx];
}

// Exact port of iosDlGetTransBufId (PREVIEW KERNEL 0x40013160)
// UPGRADED: mods -- iosDlGetTransBufId is hookable
inline int32_t iosDlGetTransBufId() {
    AOM_MOD_HOOK(iosDlGetTransBufId);
    const DlStateRecord* const dls = dlState();
    const std::int32_t idx = dls->workBufId;                                      // 40013168
    return static_cast<std::uint32_t>(idx) < 1u ? 1 : 0;                          // 40013170
}

// Exact port of iosDlGetWorkBufId (PREVIEW KERNEL 0x40013148)
// UPGRADED: mods -- iosDlGetWorkBufId is hookable
inline int32_t iosDlGetWorkBufId() {
    AOM_MOD_HOOK(iosDlGetWorkBufId);
    const DlStateRecord* const dls = dlState();
    return dls->workBufId;  // 40013150 lw v0,24(v1)
}

// Exact port of iosDlLockObj (PREVIEW KERNEL 0x400130D8)
// UPGRADED: mods -- iosDlLockObj is hookable
inline void iosDlLockObj(int32_t ptr) {
    AOM_MOD_HOOK(iosDlLockObj, ptr);
    DlStateRecord* const dls = dlState();

    isysObjDeleteLock(ptr);

    const std::int32_t idx = dls->workBufId;
    const std::int32_t group =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&dls->lockGroup[idx]));  // DLS + 0x20 + idx*4
    isysAddGroupWithLinkParamNoWait(ptr, group, 0, 0);                               // a2 = 0, a3 = 0

    const std::int32_t idx2 = dls->workBufId;
    std::int32_t* const counter = &dls->lockCount[idx2];  // DLS+0x28+idx*4
    *counter = *counter + 1;  // 40013134 lw / 40013138 addiu v0,v0,1 / 4001313c sw
}

extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);

// Exact port of iosDlPopLayer (PREVIEW KERNEL 0x400128D0)
// UPGRADED: mods -- iosDlPopLayer is hookable
inline int32_t iosDlPopLayer() {
    AOM_MOD_HOOK(iosDlPopLayer);
    // 400128dc/e4 lui s3,0x4003 / addiu s0,s3,12624 -> s0 = the depth cell (sect-5 PROGBITS).
    std::int32_t* const depthCell = reinterpret_cast<std::int32_t*>(&dlLayerDepth());

    // 400128f0/f4 lw v0,0(s0) / addiu v0,v0,-1, then 40012900 sw v0,0(s0) in the DELAY SLOT of
    // a PLAIN bgez -- so the store always happens and the decrement is UNCONDITIONAL.
    const std::int32_t d = *depthCell - 1;
    *depthCell = d;

    if (d < 0) {  // 400128fc bgez v0,0x40012938
        const std::int32_t slot = dlState()->layerStack[d];
        // 4001291c lw a1,28(v0) with v0 = DLS -> the current layer; 40012920/24 a0 = 0x40034C70.
        // Routed through iosDlGetLayer(), which IS that load now -- same reason the ceiling goes
        // through iosDlGetLayerNum() below: one cell stays on one expression.
        LoaderSysPrintf("dl:\tdl layer stack error. %d->%d\n", iosDlGetLayer(), slot);
    }

    // 40012930 (underflow arm) and 40012940 (normal arm) BOTH re-load the depth from the cell
    // rather than reusing the decremented register, so the reload is reproduced.
    const std::int32_t d2 = *depthCell;
    std::int32_t popped = dlState()->layerStack[d2];

    if (popped < 0) {  // 40012954 bgezl (branch-likely)
        // 4001295c/60/64 jal LoaderSysPrintf, a0 = 0x40034C30 -- the same string iosDlCheckSize
        // and iosDlSetLayer already spell.  No correction is applied on this arm.
        LoaderSysPrintf("dl:\tillegal dl buffer.\n");
    } else {
        const std::int32_t ceiling = iosDlGetLayerNum();  // 40012970 lw v0,20(v1)  (DLS+0x14)
        if (!(popped < ceiling)) {                        // 40012974/78 slt v0,s0,v0 / bnel
            popped = iosDlGetLayerNum() - 1;              // 40012980/84 -- the binary RE-LOADS
        }
    }

    // 4001296c / 4001297c / 40012988: every arm reloads the depth cell into v1 before the store.
    const std::int32_t d3 = *depthCell;
    dlState()->layer = popped;
    return dlState()->layerStack[d3];
}

// Exact port of iosDlPushLayer (PREVIEW KERNEL 0x40013220)
// UPGRADED: mods -- iosDlPushLayer is hookable
inline void iosDlPushLayer(int32_t layer) {
    AOM_MOD_HOOK(iosDlPushLayer, layer);
    // 40013224/34 lui v1,0x4003 / addiu v1,v1,12624 -> v1 = the depth cell (sect-5 PROGBITS).
    std::int32_t* const depthCell = reinterpret_cast<std::int32_t*>(&dlLayerDepth());

    // 4001323c/44 -> s1 = DLS; 40013248 lw a3,28(s1) -> a3 = the current layer (DLS+0x1C).
    const std::int32_t cur = iosDlGetLayer();

    // 40013250/54 lw v0,0(v1) / addiu a1,v0,1 ; 40013258 sll v0,v0,2 (the OLD depth).
    const std::int32_t d = *depthCell;
    const bool inRange = (d + 1) < 256;
    // 40013260/64/68 lui at,0x0002 / addu at,at,v0 / sw a3,-5368(at): stack[depth] = current.
    dlState()->layerStack[d] = cur;
    *depthCell = d + 1;
    if (!inRange) {  // 4001326c bne a0,zero,0x40013284
        LoaderSysPrintf("dl:\tdl layer stack overflow. %d->%d)\n", iosDlGetLayer(), layer);
    }

    if (layer < 0) {  // 40013284 bgez s0,0x400132a0
        // 4001328c/90 jal LoaderSysPrintf, a0 = 0x40034C30.
        LoaderSysPrintf("dl:\tillegal dl buffer.\n");
    } else {
        const std::int32_t ceiling = iosDlGetLayerNum();  // 400132a0 lw v0,20(s1)  (DLS+0x14)
        if (!(layer < ceiling)) {                         // 400132a4/a8 slt v0,s0,v0 / bne
            layer = iosDlGetLayerNum() - 1;               // 400132b0/b4 -- the binary RE-LOADS
        }
    }
    dlState()->layer = layer;
}

// Exact port of iosDlRelease (PREVIEW KERNEL 0x400132F0)
// UPGRADED: mods -- iosDlRelease is hookable
inline void iosDlRelease() {
    AOM_MOD_HOOK(iosDlRelease);
    DlStateRecord* const dls = dlState();
    std::int32_t i = 0;  // 4001330c daddu s1,zero,zero
    do {
        const std::int32_t idx = i;  // 40013318/64 sll s0,s1,2  (byte offset i*4)
        ++i;                         // 40013320 addiu s1,s1,1   (BEFORE the body)
        const std::int32_t p =       // 40013328 lw v0,0(s0+s3)  ; DLS + 8 + 4i
            dls->transAdrs[idx];
        if (p != 0) {  // 4001332c beql v0,zero,40013344
            iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(p)));
        }
        const std::int32_t q =  // 40013344 lw v0,0(s0+s2)  ; DLS + 0 + 4i
            dls->bufferBase[idx];
        if (q != 0) {  // 40013348 beql v0,zero,40013360
            iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(q)));
        }
    } while (i < 2);  // 4001335c slti v0,s1,2 / 40013360 bne
}

// Two symbol tables place iosDlSetLayer differently; only 0x400131C0 is a real function entry
// (the other, 0x400257B0, sits mid-frame inside an unrelated epilogue). See the derivation and
// the full instruction list on the banner directly below the LoaderSysPrintf declaration.
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);

// Exact port of iosDlSetLayer (PREVIEW KERNEL 0x400131C0)
// UPGRADED: mods -- iosDlSetLayer is hookable
inline void iosDlSetLayer(int32_t layer) {
    AOM_MOD_HOOK(iosDlSetLayer, layer);
    if (layer < 0) {  // 400131cc bgez s0,0x400131e8
        LoaderSysPrintf("dl:\tillegal dl buffer.\n");
    } else {
        const int32_t ceiling = iosDlGetLayerNum();
        if (layer >= ceiling) {
            layer = iosDlGetLayerNum() - 1;
        }  //   (the binary re-loads +0x14 here)
    }
    dlState()->layer = layer;
}

// Exact port of iosDlSwap (PREVIEW KERNEL 0x40012F60)
// ending in a tail call
// UPGRADED: mods -- iosDlSwap is hookable
inline void iosDlSwap() {
    AOM_MOD_HOOK(iosDlSwap);
    const std::int32_t semaId = ivArbitrationSema();  // 40012f8c lw a0,0(v0)
    iosWaitSema(semaId);  // 40012f90 jal WaitSema (sect=65521)

    // 40012f98 lui v1,0x0002 / 40012f9c addiu s1,v1,-5416 -> s1 = DLS = 0x40055718, the same
    // sect-11 + 0x1EAD8 record iosDlCheckSize, iosDlGetTransAdrs and the two buffer-id
    // accessors resolve.
    DlStateRecord* const dls = dlState();
    dls->workBufId ^= 1;

    const std::int32_t idx = dls->workBufId;  // 40012fb0 lw v1
    const std::int32_t group =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&dls->lockGroup[idx]));  // s4 = DLS + 0x20 + idx*4

    isysObjWaitSema();  // 40012fb8 jal (takes no arguments)

    std::int32_t node = isysGroupForFirstForce(group);  // 40012fc4 jal, a1=0 in the slot
    std::int32_t obj = 0;                               // 40012f74 daddu s3,zero,zero
    if (node != 0) {                                    // 40012fd0 beq s0,zero,40013010
        std::int32_t* const counter = &dls->lockCount[idx];
        obj = node;  // 40012fdc lw s3,0(s0) -- the node->obj fold
        for (;;) {
            isysObjDeleteUnLock(obj);            // 40012fe0 jal, a0=s3 set in the slot
            *counter = *counter - 1;             // 40012fe8 lw / 40012ff4 addiu -1 / 40012ff8 sw
            node = isysGroupForNextForce(node);  // 40012ffc jal; a0=s0, a1=0 set at fec/ff0
            if (node == 0)
                break;   // 40013008 bnel -- BRANCH-LIKELY:
            obj = node;  // 4001300c slot, NULLIFIED when not taken
        }
    }
    if (obj != 0) {             // 40013010 beq s3,zero,40013024
        isysGroupForExit(obj);  // 4001301c jal, a1=0 in the slot
    }
    isysDeleteGroupAllObj(group);  // 40013024 jal, a0=s4 in the slot
    isysObjSignalSema();           // 4001302c jal (takes no arguments)
    dlChainNodeInit();          // 40013034 jal 0x400125A0 -- THE CURSOR RESET

    iosSignalSema(ivArbitrationSema());  // 40013060 j SignalSema -- TAIL call
}

// Exact port of iosGetPacketPtrPath1 (PREVIEW KERNEL 0x40012BB8)
// UPGRADED: mods -- iosGetPacketPtrPath1 is hookable
inline int32_t iosGetPacketPtrPath1() {
    AOM_MOD_HOOK(iosGetPacketPtrPath1);
    int32_t* const cursor = &dlState()->packetPtrPath1;
    const int32_t low = *cursor & 0x0f;  // 40012bc0/c4
    if (low != 0) {                      // 40012bc8
        *cursor = (*cursor - low) + 16;  // 40012bd8/dc/e0 + sw 40012be4
    }
    return *cursor;  // 40012be8 / 40012bf4
}

// Exact port of iosSetDlTransFunc (PREVIEW KERNEL 0x40015D48)
// UPGRADED: mods -- iosSetDlTransFunc is hookable
inline int32_t iosSetDlTransFunc(void* func) {
    AOM_MOD_HOOK(iosSetDlTransFunc, func);
    getDLState().dlTransFunc = reinterpret_cast<DLState::CallbackFn>(func);  // 40015d54 sw a0,12808(v1)
    return 1;                                                                // 40015d4c addiu v0,zero,1
}

// Exact port of iosSetIStartFunc (PREVIEW KERNEL 0x40015D00)
// UPGRADED: mods -- iosSetIStartFunc is hookable
inline int32_t iosSetIStartFunc(void* func) {
    AOM_MOD_HOOK(iosSetIStartFunc, func);
    getDLState().iStartFunc = reinterpret_cast<DLState::CallbackFn>(func);  // 40015d0c sw a0 -> 0x400331FC
    return 1;
}

// Exact port of iosSetGpFinishFunc (PREVIEW KERNEL 0x40015D10)
// UPGRADED: mods -- iosSetGpFinishFunc is hookable
inline int32_t iosSetGpFinishFunc(void* func) {
    AOM_MOD_HOOK(iosSetGpFinishFunc, func);
    getDLState().gpFinishFunc = reinterpret_cast<DLState::CallbackFn>(func);  // 40015d1c sw a0 -> 0x40033204
    return 1;
}

// Exact port of iosSetIFinishFunc (PREVIEW KERNEL 0x40015D20)
// UPGRADED: mods -- iosSetIFinishFunc is hookable
inline int32_t iosSetIFinishFunc(void* func) {
    AOM_MOD_HOOK(iosSetIFinishFunc, func);
    getDLState().iFinishFunc = reinterpret_cast<DLState::CallbackFn>(func);  // 40015d2c sw a0 -> 0x40033200
    return 1;
}

// Exact port of iosSetSyncNoReturnFunc (PREVIEW KERNEL 0x40015860)
// UPGRADED: mods -- iosSetSyncNoReturnFunc is hookable
inline int32_t iosSetSyncNoReturnFunc(void* func) {
    AOM_MOD_HOOK(iosSetSyncNoReturnFunc, func);
    getDLState().syncNoReturnFunc = reinterpret_cast<DLState::CallbackFn>(func);  // 4001586c sw a0 -> 0x400331C0
    return 1;
}

// Exact port of iosSetVSchedulerFunc (PREVIEW KERNEL 0x40015D58)
// UPGRADED: mods -- iosSetVSchedulerFunc is hookable
inline int32_t iosSetVSchedulerFunc(void* func) {
    AOM_MOD_HOOK(iosSetVSchedulerFunc, func);
    getDLState().vSchedulerFunc = reinterpret_cast<DLState::CallbackFn>(func);  // 40015d64 sw a0 -> 0x4003320C
    return 1;
}

// Exact port of iosSetPacketPtrPath1 (PREVIEW KERNEL 0x40012C00)
// 4 instructions plus 2 pad
// UPGRADED: mods -- iosSetPacketPtrPath1 is hookable
inline void iosSetPacketPtrPath1(int32_t ptr) {
    AOM_MOD_HOOK(iosSetPacketPtrPath1, ptr);
    dlState()->packetPtrPath1 = ptr;
}

// Exact port of iosAllocPacketPtrPath1 (PREVIEW KERNEL 0x40012C18)
// UPGRADED: mods -- iosAllocPacketPtrPath1 is hookable
inline int32_t iosAllocPacketPtrPath1(int32_t size) {
    AOM_MOD_HOOK(iosAllocPacketPtrPath1, size);
    int32_t* const cursor = &dlState()->packetPtrPath1;
    const int32_t p = *cursor;  // 40012c20 lw v0,16(v1)
    *cursor = p + size;         // 40012c28 addu a1,a1,a0 / 40012c2c sw a1,16(v1)
    return p;                   // v0 is the PRE-bump pointer
}

// Exact port of iosAllocPacketPtrPath1UnCachedA (PREVIEW KERNEL 0x40013490)
// UPGRADED: mods -- iosAllocPacketPtrPath1UnCachedA is hookable
inline int32_t iosAllocPacketPtrPath1UnCachedA(int32_t size) {
    AOM_MOD_HOOK(iosAllocPacketPtrPath1UnCachedA, size);
    int32_t* const cursor = &dlState()->packetPtrPath1;
    const int32_t p = *cursor;
    *cursor = p + size;
    return p | 0x30000000;  // UCAB segment alias
}

// Exact port of iosDlCheckAdrs (PREVIEW KERNEL 0x400133C8)
// UPGRADED: mods -- iosDlCheckAdrs is hookable
inline int32_t iosDlCheckAdrs(int32_t addr) {
    AOM_MOD_HOOK(iosDlCheckAdrs, addr);
    const DlStateRecord* const dls = dlState();
    const std::int32_t sizeG = ::dlPacketQwords();
    const std::int32_t idx = dls->workBufId;
    const std::int32_t base = dls->bufferBase[idx];
    const std::uint32_t limit = static_cast<std::uint32_t>(base) + (static_cast<std::uint32_t>(sizeG) << 4) - 4096u;
    return static_cast<std::uint32_t>(addr) < limit ? 1 : 0;  // 400133f8 sltu
}

// Exact port of iosDlCheckSize (PREVIEW KERNEL 0x40013400)
// UPGRADED: mods -- iosDlCheckSize is hookable
inline int32_t iosDlCheckSize() {
    AOM_MOD_HOOK(iosDlCheckSize);
    DlStateRecord* dls = dlState();
    const std::int32_t sizeG = ::dlPacketQwords();
    const std::int32_t idx = dls->workBufId;
    const std::int32_t base = dls->bufferBase[idx];
    const std::int32_t limit = base + (sizeG << 4) - 4096;  // 40013434, always
    const std::int32_t wp = dls->packetPtrPath1;
    if ((wp & 0x0F) != 0) {
        dls->packetPtrPath1 = dls->packetPtrPath1 - (dls->packetPtrPath1 & 0x0F) + 16;
    }
    return limit - dls->packetPtrPath1;
}

}  // namespace kernel
