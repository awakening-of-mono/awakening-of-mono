#pragma once
#include <cstddef>
#include <cstdint>
#include "script_lwsorient_obj_def_struct.h"
#include "../motion/anim_obj_def_struct.h"

namespace manager {

// Exact port of initLwsOriDefSegElement (RETAIL MANAGER 0x40282880), unnamed FUN_4027a410
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027A410 -- the body is unchanged (preview extent stopped at the interior FUN_4027a618)
// UPGRADED: mods -- initLwsOriDefSegElement is hookable
inline void initLwsOriDefSegElement(uint32_t def) {
    AOM_MOD_HOOK(initLwsOriDefSegElement, def);
    extern int32_t DldSysUndefSymbol;
    extern int32_t objectManagerResourceInfo;  // 0x4027A6A8/0x4027A6EC: sect-6 cell 0x403106B0
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    uint32_t node = 0;
    int32_t count = 0;
    if ((*ps2ptr<uint32_t>(def + offsetof(::manager::ScriptLwsorientObjDef, nodesRef)) &
         ::kernel::ps2mem::kBackRefOffsetMask) != 0) {
        const uint32_t ref = def + offsetof(::manager::ScriptLwsorientObjDef, nodesRef);
        uint32_t tag = *ps2ptr<uint32_t>(ref);
        uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                            ? *ps2ptr<uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                            : 0u;
        node = (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs : 0u;
        tag = *ps2ptr<uint32_t>(ref);
        base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *ps2ptr<uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0u;
        count = (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
    }

    uint32_t info = 0;
    uint32_t owner = 0;
    {
        const uint32_t ref = def + 4u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            owner = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (owner != 0) {
        uint32_t src = 0;
        {
            const uint32_t ref = def + 8u;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                src = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (src == 0) {
            {
                const uint32_t ref = owner + 0xDCu;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != undef)
                    src = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                          tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
        }
        if (src != 0) {
            uint32_t r = 0;
            {
                const uint32_t ref = src + 0x50u;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != undef)
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            info = r != 0 ? ps2ptr<::manager::AnimObjDef>(r)->resourceObj : 0u;
        }
    }
    if (info == 0 || count <= 0)
        return;

    // sp+0..0xb is passed to the create call as a 32-bit address.
    static thread_local std::uintptr_t s_args = ::kernel::ps2mem::createPartition(0x10, 0x10);
    uint32_t* const args = reinterpret_cast<uint32_t*>(s_args);
    for (int32_t n = count; n != 0; --n, node += 0x2c) {
        args[0] = info;
        args[1] = node;
        args[2] = def;
        if (ps2ptr<::manager::LwsOriDefSegNode>(node)->defObj != 0)
            continue;
        const int32_t obj = CreateScriptLwsOrientDefObj(static_cast<int32_t>(::kernel::rootPtn), 0,
                                                        static_cast<int32_t>(static_cast<uint32_t>(s_args)));
        if (obj != 0) {
            ::kernel::isysAddGroupWithLinkParam(obj, objectManagerResourceInfo + 8, 0, 0);
            ps2ptr<::manager::LwsOriDefSegNode>(node)->defObj = obj;
        }
    }
}

}  // namespace manager
