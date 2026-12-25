#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/kernel.h"                   // kernel::isysSleepSubThread, iosMallocAlign, iosFree
#include "../../kernel/memory/ps2_memory.h"        // ps2ptr
#include "fs_effect_rec_struct.h"

namespace manager {
extern int DldSysUndefSymbol;
}

// Exact port of fsEffectListInsert (RETAIL MANAGER 0x4020CF08)
// Name invented: not in the binary
// UPGRADED: mods -- fsEffectListInsert is hookable
// Warning: a record whose priority is below the head's is linked in front of the head but the head is
// never updated (0x4020D018 skips the store when there is no previous node), so it is never applied.
inline void fsEffectListInsert(int32_t record) {
    AOM_MOD_HOOK(fsEffectListInsert, record);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t* const head = &::fsEffectListHead();
    int32_t* const count = &fsEffectListCount();
    if (*head == 0) {
        uint32_t* const node =
            static_cast<uint32_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 8, 4));
        ++*count;
        node[0] = static_cast<uint32_t>(record);
        node[1] = 0;
        *head = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
        return;
    }
    uint32_t cur = *head;
    uint32_t prev = 0;
    for (;;) {
        if (cur == 0)
            return;
        const uint32_t curRecord = *ps2ptr<uint32_t>(cur);
        const int32_t newPriority =
            static_cast<int32_t>(ps2ptr<::manager::FsEffect>(static_cast<uint32_t>(record))->enableFlags << 4);
        const int32_t curPriority = static_cast<int32_t>(ps2ptr<::manager::FsEffect>(curRecord)->enableFlags << 4);
        if (newPriority < curPriority) {
            uint32_t* const node = static_cast<uint32_t*>(
                ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 8, 4));
            ++*count;
            node[0] = static_cast<uint32_t>(record);
            node[1] = 0;
            if (prev != 0)
                ps2ptr<uint32_t>(prev)[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
            node[1] = cur;
            return;
        }
        const uint32_t next = ps2ptr<uint32_t>(cur)[1];
        prev = cur;
        if (next == 0) {
            uint32_t* const node = static_cast<uint32_t*>(
                ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 8, 4));
            ++*count;
            node[0] = static_cast<uint32_t>(record);
            node[1] = 0;
            ps2ptr<uint32_t>(cur)[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
            return;
        }
        cur = next;
    }
}

// Exact port of fsEffectDefault (RETAIL MANAGER 0x4020DCE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D2C0 -- the .bss+0x10 default copy is inserted into the effect list
// UPGRADED: mods -- fsEffectDefault is hookable
inline void fsEffectDefault() {
    AOM_MOD_HOOK(fsEffectDefault);
    const uint32_t shDefault = static_cast<uint32_t>(::kernel::xff_import::resolveImport("SH_FsEffectDEFAULT"));
    uint32_t defaultSheet = shDefault;
    if ((static_cast<uint32_t>(::manager::DldSysUndefSymbol) ^ shDefault) == 0)  // movz v1,zero,a0
        defaultSheet = 0;
    if (defaultSheet == 0)
        return;
    const uint32_t nodeAddr = cell::manager::fsEffectCurrent;
    if (nodeAddr == 0)
        return;
    fsEffectListInsert(static_cast<int32_t>(nodeAddr));
}

// Exact port of fsEffectInstallReset (RETAIL MANAGER 0x4020E130)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D748 -- FsEffect_RESET is inserted into the effect list
// UPGRADED: mods -- fsEffectInstallReset is hookable
inline void fsEffectInstallReset() {
    AOM_MOD_HOOK(fsEffectInstallReset);
    const uint32_t shDefault = static_cast<uint32_t>(::kernel::xff_import::resolveImport("SH_FsEffectDEFAULT"));
    uint32_t defaultSheet = shDefault;
    if ((static_cast<uint32_t>(::manager::DldSysUndefSymbol) ^ shDefault) == 0)  // movz v1,zero,a0
        defaultSheet = 0;
    if (defaultSheet == 0)
        return;
    const int32_t record =
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("FsEffect_RESET")));
    if (record == 0)
        return;
    fsEffectListInsert(record);
}

// Exact port of fsEffectScriptFiber (RETAIL MANAGER 0x4020E180)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D7A0 -- the record is inserted into the effect list each frame
// UPGRADED: mods -- fsEffectScriptFiber is hookable
inline void fsEffectScriptFiber(int32_t record) {
    AOM_MOD_HOOK(fsEffectScriptFiber, record);
    for (;;) {
        if (record != 0)
            fsEffectListInsert(record);
        ::kernel::isysSleepSubThread();
    }
}

// Exact port of fsEffectPlayModeFiber (RETAIL MANAGER 0x4020E1B0)
// Name invented: not in the binary
// UPGRADED: mods -- fsEffectPlayModeFiber is hookable
// a0 is fsEffectCreateSetScriptWithPlayMode's 8-byte block {record, play-mode byte address}.
inline void fsEffectPlayModeFiber(int32_t block) {
    AOM_MOD_HOOK(fsEffectPlayModeFiber, block);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t local[2];
    std::memcpy(local, ps2ptr<uint8_t>(static_cast<uint32_t>(block)), 8);  // ldl/ldr into sp+0
    ::kernel::iosFree(ps2ptr<uint8_t>(static_cast<uint32_t>(block)));
    for (;;) {
        if (*ps2ptr<const int8_t>(local[1]) != 1 && local[0] != 0)
            fsEffectListInsert(static_cast<int32_t>(local[0]));
        ::kernel::isysSleepSubThread();
    }
}

// Exact port of GetNowFogColorR (PREVIEW MANAGER 0x4020DCF8)
// `lui v1,0x0000` is an unapplied HI16 against sect 13 (.bss 0x4031B200): the cell is .bss + 0x10C.
// UPGRADED: mods -- GetNowFogColorR is hookable
// Returns the int in v0, not a float.
inline int32_t GetNowFogColorR() {
    AOM_MOD_HOOK(GetNowFogColorR);
    return fogNowColorR();
}

// Exact port of GetNowFogColorG (PREVIEW MANAGER 0x4020dd08)
// UPGRADED: mods -- GetNowFogColorG is hookable
inline int GetNowFogColorG() {
    AOM_MOD_HOOK(GetNowFogColorG);
    return *::kernel::ps2mem::ps2ptr<const int32_t>(
        static_cast<std::uint32_t>(cell::manager::fogNowColorG));  // .bss + 0x110
}

// Exact port of GetNowFogColorB (PREVIEW MANAGER 0x4020DD18)
// UPGRADED: mods -- GetNowFogColorB is hookable
// Reads .bss + 0x110, the same cell as GetNowFogColorG: the instruction word (0x8c620110) and the LO16
// addend agree, and retail repeats it (0xC0 for both G and B). Faithful, not a slip.
inline int32_t GetNowFogColorB() {
    AOM_MOD_HOOK(GetNowFogColorB);
    return *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::fogNowColorG));
}
