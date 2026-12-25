#pragma once

#include <cstdint>
#include <cstring>                           // std::memcpy (float bits into the work block)
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp -- literal PS2 address-0 counter

namespace manager {
inline void* texSearchMopByName(const char* name);  // 0x4022CD88
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);
}  // namespace manager

namespace gamecore {

inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);

inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);

inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);
// Exact port of DisplayCaptionTableChild (RETAIL GAMECORE 0x40111EB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401112D8 -- a2 is the priority word of a 28-byte list node; parent 0 spawns a root task
// UPGRADED: mods -- DisplayCaptionTableChild is hookable
inline int32_t DisplayCaptionTableChild(uint32_t captionTableRef, void* parent, uint32_t priority) {
    AOM_MOD_HOOK(DisplayCaptionTableChild, captionTableRef, parent, priority);
    uint32_t* node = static_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 28, 16));
    const uint32_t nodeAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
    const uint32_t parentObj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parent));
    node[3] = priority;
    node[0] = captionTableRef;
    node[4] = 25;
    node[1] = parentObj;
    node[2] = 0;
    node[5] = 0;
    uint32_t* const listHead = &captionListHead();
    uint32_t* const captionCount = &::captionCount();
    node[6] = *listHead;
    *listHead = nodeAddr;
    *captionCount = *captionCount + 1;

    const uint32_t entry =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_dispcaptiontable);
    int32_t obj;
    if (parentObj != 0) {
        obj = _gcCreateChildScriptObj(entry, node, ::kernel::rootPtn, 0x1000u, 0, 10, cell::gamecore::strStDispcaptiontableWithParent, parent);
    } else {
        obj = gcCreateScriptObj(reinterpret_cast<void*>(static_cast<uintptr_t>(entry)), node,
                                static_cast<int>(::kernel::rootPtn), 0x1000, 0, 10,
                                ::kernel::ps2mem::ps2ptr<void>(
                                    static_cast<std::uint32_t>(cell::gamecore::strStDispcaptiontableWithParent)));
    }
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteCaptionNode), nodeAddr);
    return obj;
}

}  // namespace gamecore

#include "../demo/demo_common.h"
#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===
