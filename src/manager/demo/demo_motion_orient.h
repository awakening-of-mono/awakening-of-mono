#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "demo_orient_info_struct.h"

namespace manager {

// Exact port of SetDemoMotionOrientInfo (PREVIEW MANAGER 0x40269d70):
// UPGRADED: mods -- SetDemoMotionOrientInfo is hookable
inline int32_t SetDemoMotionOrientInfo(int32_t* out, int32_t geoHandle, const int32_t* geoData) {
    AOM_MOD_HOOK(SetDemoMotionOrientInfo, out, geoHandle, geoData);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    ::manager::DemoOrientInfo* const info = reinterpret_cast<::manager::DemoOrientInfo*>(out);
    if (geoHandle == 0) {
        info->handle = 0;
        info->entry = 0;
        std::memcpy(out, ::ZeroPoint, 16);  // 0x40269E84 reloc 'ZeroPoint'
        return 0;
    }

    const uint32_t handle = static_cast<uint32_t>(geoHandle);
    info->handle = static_cast<uint32_t>(geoHandle);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(handle);
    const uint32_t container = tag.back() != 0 ? *ps2ptr<uint32_t>(handle - tag.back()) : 0u;
    uint32_t node = 0;
    if (container != 0 && container != undef)
        node = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(container)->type->recordSize;
    info->entry = node;

    // 0x40269DE0..40269E34: the handle is decoded again; a null or sentinel container returns 0
    // with out[0..3] untouched.
    if (container == 0 || container == undef)
        return 0;
    // 0x40269E3C..40269E68: the node's own word is decoded; only the sentinel rejects.
    const ::kernel::ps2mem::BackRef<void> nodeTag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
    const uint32_t nodeContainer = nodeTag.back() != 0 ? *ps2ptr<uint32_t>(node - nodeTag.back()) : 0u;
    if (nodeContainer == undef)
        return 0;
    std::memcpy(out, ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(geoData))), 16);  // lq 0(a2)
    return static_cast<int32_t>(node);
}

// Exact port of GetDemoOrientNext (PREVIEW MANAGER 0x40269c80):
// UPGRADED: mods -- GetDemoOrientNext is hookable
inline uint8_t* GetDemoOrientNext(uint8_t* iter) {
    AOM_MOD_HOOK(GetDemoOrientNext, iter);
    using ::kernel::ps2mem::ps2ptr;
    extern int DldSysUndefSymbol;
    ::manager::DemoOrientInfo* const it = ps2ptr<::manager::DemoOrientInfo>(reinterpret_cast<uintptr_t>(iter));
    const uint32_t handleRef = it->handle;  // lw a1,16(a3)
    const uint32_t entryRef = it->entry;    // lw t1,20(a3)
    const uint32_t packed = *ps2ptr<uint32_t>(handleRef);
    const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;

    int32_t count = 0;
    uint32_t container = back != 0 ? *ps2ptr<uint32_t>(handleRef - back) : 0u;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol))
        count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(container)->count);

    uint32_t base = 0;
    container = back != 0 ? *ps2ptr<uint32_t>(handleRef - back) : 0u;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol))
        base = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs +
               ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ps2ptr<::kernel::SheetHeader>(container)->type->recordSize;

    const int32_t index = static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(entryRef - base) >> 2) *
                                               0xaaaaaaabu);  // /12 via mult
    if (index < count - 1) {
        const uint32_t next = entryRef + 0xcu;
        it->entry = next;  // sw v0,20(a3)
        return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(next));
    }
    return nullptr;
}

}  // namespace manager
