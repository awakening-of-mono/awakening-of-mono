#pragma once

#include "../kernel_decls.h"
#include "sub_thread_env_struct.h"

namespace kernel {
// Exact port of InitSubThread (PREVIEW KERNEL 0x4001BC50)
// UPGRADED: mods -- InitSubThread is hookable
inline void InitSubThread() {
    AOM_MOD_HOOK(InitSubThread);
    isysInitGroup(static_cast<int32_t>(cell::kernel::subThreadGroup));  // subThreadGroup
}

// Exact port of _isysDeleteGroup (PREVIEW KERNEL 0x40018F78)
// UPGRADED: mods -- _isysDeleteGroup is hookable
inline void _isysDeleteGroup(int32_t objPtr, int32_t grp, int32_t quiet) {
    AOM_MOD_HOOK(_isysDeleteGroup, objPtr, grp, quiet);
    auto& mgr = getIsysManager();

    // 40018ff8..40019074 -- the first node on the OBJECT's chain (obj+0x0C, node+0x12) whose group is
    // `grp`, i.e. the oldest of that object's nodes in the group, flagged or not.
    uint16_t idx = 0;
    for (uint16_t i = mgr.groups[mgr.resolveGroupIndex(grp)].firstLink; i != 0 && i < ISYS_MAX_NODES;
         i = mgr.nodes[i].nextLink) {
        if (mgr.nodes[i].objDataPtr == objPtr && (idx == 0 || mgr.nodes[i].addSeq < mgr.nodes[idx].addSeq))
            idx = i;
    }

    if (idx == 0) {        // 4001902c / 40019070 fall-through
        if (quiet == 0) {  // 40019078 bne s4,zero
            iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::kernel::strDeleteGroupNotIncluded)));  // 40019084/88
        }
        return;  // PS2 longjmps -- see above
    }

    IsysLinkNode& node = mgr.nodes[idx];
    if (node.deleteFlag == 1)
        return;                                                             // 40019090/94 -> 400190dc
    node.deleteFlag = 1;                                                    // 4001909c sb v1,12(s0)
    node.pendingDeletePrev = static_cast<uint16_t>(mgr.pendingDeleteHead);  // 400190cc / 400190d4 sh v0,22(s0)
    mgr.pendingDeleteHead = idx;                                            // 400190d8 sw s0,13508(a1)
}

// Exact port of isysCreateSubThreadS (PREVIEW KERNEL 0x4001C6B8)
// rule 4(b): the host fiber is made after the group add, as in isysInitSubThreadObj.
inline int32_t isysCreateSubThreadS(int32_t entry, int32_t partition, int32_t stackSize) {
    const int32_t objPtr = _isysCreateObj(partition, ::kernel::kIsysSubThreadObj, 64, stackSize + 16,  // 4001c6f0
                                          static_cast<int32_t>(::kernel::name_registry::handleOf(
                                              ::kernel::name_registry::fn::kernel::isysDeleteSubThread)),
                                          4);  // isysDeleteSubThread
    if (objPtr == 0)
        return 0;
    const std::uint32_t obj = static_cast<std::uint32_t>(objPtr);
    const std::uint32_t sel = static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type) - 6u;
    const std::uint32_t ctx = (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? obj + 0x20u : 0u;
    void* const stack = iosMallocAlign(  // 4001c744
        static_cast<Partition>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->partition),
        static_cast<size_t>(static_cast<std::uint32_t>(stackSize)), 16);
    const std::uint32_t stackWord = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack));
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackBase = stackWord;  // 4001c754 delay slot
    if (stack == nullptr)
        return 0;
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->ownsStack = 1u;
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackTop =
        stackWord + static_cast<std::uint32_t>(stackSize);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->entry = static_cast<std::uint32_t>(entry);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackSize = static_cast<std::uint32_t>(stackSize);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->resumePc = static_cast<std::uint32_t>(entry);
    isysAddGroupWithLinkParam(objPtr, static_cast<int32_t>(cell::kernel::subThreadGroup), 0, 0);  // subThreadGroup
    aomcc_isysSubThreadHostFiber(objPtr, entry, stackSize);
    return objPtr;
}

// Exact port of isysDebugSetSubThreadSleepProtection (PREVIEW KERNEL 0x4001C9D0):
// UPGRADED: mods -- isysDebugSetSubThreadSleepProtection is hookable
inline void isysDebugSetSubThreadSleepProtection(int32_t protect) {
    AOM_MOD_HOOK(isysDebugSetSubThreadSleepProtection, protect);
    subThreadSleepProtection() = protect;
}

// Exact port of isysDumpSubThreadStatus (PREVIEW KERNEL 0x4001BDB8):
// UPGRADED: mods -- isysDumpSubThreadStatus is hookable
inline void isysDumpSubThreadStatus(int32_t objPtr) {
    AOM_MOD_HOOK(isysDumpSubThreadStatus, objPtr);
    const std::uint32_t sel =
        static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objPtr))->type) -
        6u;

    std::int32_t src;
    if (sel < 28u) {
        switch (sel) {  // table 0x40035DE0, all 28 entries
        case kScriptObj - 6:
        case kScriptCharObj - 6:
        case kScriptLayoutObj - 6:
        case kWindowObj - 6:
        case kScriptAnimationObj - 6:
        case kScriptSpriteObj - 6:
        case kScriptLwsOrientObj - 6:
        case kLwsDemoOrientManagerObj - 6:
        case kScriptSpriteMenuObj - 6:
            src = objPtr + 32;  // 4001bdfc
            break;
        default:
            src = 0;  // 4001be00
            break;
        }
    } else {
        src = 0;  // 4001bddc, branch-likely delay slot
    }

    // 4001be04..4001be2c: two 256-byte, 4-aligned blocks from rootPtn
    void* moduleNameOut = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), 256, 4);
    void* funcNameOut = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), 256, 4);

    const std::int32_t addr = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(src));

    isysSearchModuleFuncNameByAddr(static_cast<char*>(moduleNameOut), static_cast<char*>(funcNameOut),
                                   static_cast<std::intptr_t>(addr));

    iosFree(funcNameOut);    // 4001be44 (a0 = s0)
    iosFree(moduleNameOut);  // 4001be60 tail call (a0 = s1)
}

// Exact port of isysGetSubThreadStackSize (PREVIEW KERNEL 0x4001C980)
// UPGRADED: mods -- isysGetSubThreadStackSize is hookable
inline int32_t isysGetSubThreadStackSize(int32_t objPtr) {
    AOM_MOD_HOOK(isysGetSubThreadStackSize, objPtr);
    const std::uint32_t obj = static_cast<std::uint32_t>(objPtr);
    const std::uint32_t sel = static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type) - 6u;
    const std::uint32_t ctx = (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? obj + 0x20u : 0u;
    return static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackSize);  // 4001c9c0
}

// Exact port of isysGetSubThreadWorkSize (PREVIEW KERNEL 0x4001C8C8):
// UPGRADED: mods -- isysGetSubThreadWorkSize is hookable
inline int32_t isysGetSubThreadWorkSize(int32_t dataSize) {
    AOM_MOD_HOOK(isysGetSubThreadWorkSize, dataSize);
    return dataSize + SUBTHREAD_OVERHEAD;
}

// Exact port of isysInitSubThreadObj (PREVIEW KERNEL 0x4001C5E8)
// rule 4(b): the sub-thread's context is a host fiber, made by aomcc_isysSubThreadHostFiber after
// UPGRADED: mods -- isysInitSubThreadObj is hookable
//   the group add; the stack allocated here is the PS2 one and the fiber does not run on it.
inline int32_t isysInitSubThreadObj(int32_t objPtr, int32_t entry, int32_t a2, int32_t stackSize) {
    AOM_MOD_HOOK(isysInitSubThreadObj, objPtr, entry, a2, stackSize);
    const std::uint32_t obj = static_cast<std::uint32_t>(objPtr);
    const std::uint32_t sel = static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type) - 6u;
    const std::uint32_t ctx = (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? obj + 0x20u : 0u;
    void* const stack = iosMallocAlign(  // 4001c64c
        static_cast<Partition>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->partition),
        static_cast<size_t>(static_cast<std::uint32_t>(stackSize)), 16);
    const std::uint32_t stackWord = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack));
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackBase = stackWord;  // 4001c660 delay slot
    if (stack == nullptr)
        return -1;
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackTop =
        stackWord + static_cast<std::uint32_t>(stackSize);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->ownsStack = 1u;
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->entry = static_cast<std::uint32_t>(entry);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackSize = static_cast<std::uint32_t>(stackSize);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->resumePc = static_cast<std::uint32_t>(entry);
    isysAddGroupWithLinkParam(objPtr, static_cast<int32_t>(cell::kernel::subThreadGroup), 0, 0);  // subThreadGroup
    aomcc_isysSubThreadHostFiber(objPtr, entry, stackSize);
    return 0;
}

// Exact port of isysSleepSubThreadM (PREVIEW KERNEL 0x4001C7B8)
// UPGRADED: mods -- isysSleepSubThreadM is hookable
inline void isysSleepSubThreadM(int32_t frames) {
    AOM_MOD_HOOK(isysSleepSubThreadM, frames);
    if (frames <= 0)
        return;
    for (int32_t n = frames; n != 0; --n)
        isysSleepSubThread();
}

// Exact port of isysDumpSubThreadPC (PREVIEW KERNEL 0x4001C9C8) -- jr ra; nop.
// UPGRADED: mods -- isysDumpSubThreadPC is hookable
inline void isysDumpSubThreadPC(int32_t objPtr) {
    AOM_MOD_HOOK(isysDumpSubThreadPC, objPtr);
}

}  // namespace kernel
