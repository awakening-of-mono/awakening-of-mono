#pragma once
#include <cstdint>
#include "../../kernel/isys/strhash_resolve.h"  // kernel::isysSearchSymbol / MakeStrHashValue
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/geometry/script_obj_def_struct.h"

namespace gamecore {
extern int DldSysUndefSymbol;
}

// Deps declared against their real ported bodies (redeclaration of the inline
// definitions already present in the manager graph — legal, and binds by argument
// type to the exact overload the binary calls).
namespace manager {
int32_t GetSkeletonFocusNode(uint32_t* refAddr);                               // (0x4027e438)
int32_t GetScriptAnimationObjChildObjWithName(int32_t obj, const char* name);  // (0x40288ba8)
uint64_t GetLayoutObjChildWithName(int32_t obj, const char* name);             // (0x4026eba0)
}

// Exact port of resolvePackedObjectReference (PREVIEW GAMECORE 0x40118A08)
// Name invented: not in the binary
// UPGRADED: mods -- resolvePackedObjectReference is hookable
inline uint64_t resolvePackedObjectReference(int* outNode, uint64_t obj, uint32_t* refAddr) {
    AOM_MOD_HOOK(resolvePackedObjectReference, outNode, obj, refAddr);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(gamecore::DldSysUndefSymbol);
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(refAddr));
    const ::kernel::ps2mem::BackRef<void> tag =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);  // 0x40118a28, held in t0 for all three decodes

    uint32_t entry = 0;  // a1
    {
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != sentinel)
            entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (entry == 0) {  // 0x40118a84: beq a1,zero
        *outNode = 0;
        return obj;
    }

    // Runtime-linked type descriptors (host-equivalent of the PS2 XFF-patched globals).
    int32_t skelFocusDef = 0;
    ::kernel::isysSearchSymbol(&skelFocusDef, ::kernel::MakeStrHashValue("_SkelFocusDef"));
    int32_t layoutObjDef = 0;
    ::kernel::isysSearchSymbol(&layoutObjDef, ::kernel::MakeStrHashValue("_LayoutObjDef"));

    uint32_t focusSheet = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;  // 0x40118a8c
    if (focusSheet == sentinel)
        focusSheet = 0;

    // ---- 0x40118ac4-ad0: if *(a3+8) == _SkelFocusDef (fall through) else -> 0x40118b08 ----
    if (static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(focusSheet)->type.addr) == skelFocusDef) {
        const int32_t focusNode = ::manager::GetSkeletonFocusNode(refAddr);  // 0x40118ad8
        uint8_t* const cc = reinterpret_cast<uint8_t*>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 0x40118ae4
        if (cc != 0) {
            *outNode = focusNode;
            return obj;
        }  // 0x40118aec bnel
        if (focusNode >= 0) {
            *outNode = focusNode;
            return obj;
        }  // 0x40118af4 bgezl
        *outNode = 0;  // 0x40118afc
        return obj;
    }

    // ---- 0x40118b08-b48: decode base pointer #3 -> a2; if *(a2+8) == _LayoutObjDef ----
    uint32_t layoutSheet = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    if (layoutSheet == sentinel)
        layoutSheet = 0;
    if (static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(layoutSheet)->type.addr) == layoutObjDef) {
        const uint32_t name = ps2ptr<::manager::LayoutObjDef>(entry)->name;  // 0x40118b58 lw s0,0(a1)
        ::manager::ScriptAnimationClass* const sac =
            ::manager::GetScriptAnimationClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40118b54
        if (sac != nullptr) {                                                                 // 0x40118b5c beq
            obj = static_cast<uint64_t>(
                static_cast<uint32_t>(::manager::GetScriptAnimationObjChildObjWithName(  // 0x40118b64
                    static_cast<int32_t>(obj),
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(name)))));
        } else {
            obj = static_cast<uint64_t>(static_cast<uint32_t>(::manager::GetLayoutObjChildWithName(  // 0x40118b78
                static_cast<int32_t>(obj), ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(name)))));
        }
    }
    *outNode = 0;  // 0x40118b88 sw s0(=0),0(s2)
    return obj;
}
