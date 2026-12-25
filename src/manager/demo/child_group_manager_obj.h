#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// ScanAllTwoWayLink (0x402C13C8): walks two-way list, calls callback(node, param3) per node.
int32_t ScanAllTwoWayLink(int32_t listHeader, void (*callback)(int32_t, int32_t), int32_t param3);

// Exact port of InitChildGroupManagerObj (RETAIL MANAGER 0x40270E90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269A58 -- LWS class tail +0xE0
// UPGRADED: mods -- InitChildGroupManagerObj is hookable
inline void InitChildGroupManagerObj(char* obj) {
    AOM_MOD_HOOK(InitChildGroupManagerObj, obj);
    // HOST EQUIVALENT: the binary has no null check — 400b9a64 `lbu v1,8(a0)` is unconditional and
    // on the PS2 a0==0 merely reads zeroed low RAM. Address 8 is in the host's reserved page.
    if (!obj)
        return;

    const int32_t objInt = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    const uint8_t objType =
        static_cast<uint8_t>(reinterpret_cast<const ::kernel::IsysObj*>(obj)->type);  // 400b9a64 lbu v1,8(a0)

    int32_t res;          // v0
    if (objType == ::kernel::kScriptAnimationObj) {  // 400b9a68 beq v1,13
        res = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objInt)))
                ->childGroupManager320));  // 400b9a80 jal + 400b9a8c addiu v0,v0,800
    } else if (objType == ::kernel::kScriptLwsOrientObj) {  // 400b9a70 beq v1,22
        res = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(GetScrLwsOriClass(reinterpret_cast<uint8_t*>(obj))->childGroupManager11F0));
    } else {
        res = 0;  // 400b9a74 daddu v0,zero,zero
    }

    // 400b9aa4 `sb zero,0(v0)` and the 400b9aa8 tail call are UNCONDITIONAL in the binary; on the
    // res==0 fall-through the PS2 writes low RAM address 0.  HOST EQUIVALENT: that page is
    // reserved here, so the pair is gated on res != 0.
    if (res != 0) {
        *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(res)) = 0;  // 400b9aa4 sb zero,0(v0)
        ::kernel::isysInitGroup(res + static_cast<int32_t>(offsetof(ChildGroupManager, group)));  // 400b9aa0 a0 = v0+2
    }
}

// Exact port of EntryChildGroupManagerObj (RETAIL MANAGER 0x40270EE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269AB0 -- LWS class tail +0xE0
// UPGRADED: mods -- EntryChildGroupManagerObj is hookable
inline void EntryChildGroupManagerObj(int32_t obj, int64_t param2, int64_t param3) {
    AOM_MOD_HOOK(EntryChildGroupManagerObj, obj, param2, param3);
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    uint8_t* target = nullptr;

    if (type == ::kernel::kScriptAnimationObj) {
        // Binary: jal 0x40287E50 (GetScriptAnimationClass) with a0=obj; result+800
        target = GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                     ->childGroupManager320;
    } else if (type == ::kernel::kScriptLwsOrientObj) {
        // Binary: jal GetScrLwsOriClass with a0=obj; result+p_1110
        target =
            GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->childGroupManager11F0;
    }

    if (target) {
        *target = 1;  // Binary: sb v0,0(v1)
        // Binary: tail-call j 0x402C13C8 (ScanAllTwoWayLink) with
        //   a0=param2, a1=param3 (callback), a2=target+2
        ScanAllTwoWayLink(
            static_cast<int32_t>(param2), reinterpret_cast<void (*)(int32_t, int32_t)>(static_cast<uintptr_t>(param3)),
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(target + offsetof(ChildGroupManager, group))));
    }
}

// Exact port of GetChildGroupManagerClass (RETAIL MANAGER 0x40270E40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269A08 -- LWS class tail +0xE0
// UPGRADED: mods -- GetChildGroupManagerClass is hookable
inline int GetChildGroupManagerClass(int objPtr) {
    AOM_MOD_HOOK(GetChildGroupManagerClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj) {
        return static_cast<int>(reinterpret_cast<uintptr_t>(
            &::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20.childGroupManager320));
    }
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(o)->type == ::kernel::kScriptLwsOrientObj) {
        return static_cast<int>(reinterpret_cast<uintptr_t>(
            &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(o)->scriptLwsOri20.childGroupManager11F0));
    }
    return 0;
}

// Exact port of FlushChildGroupManagerObj (RETAIL MANAGER 0x40270F68)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269B30 -- LWS class tail +0xE0
// UPGRADED: mods -- FlushChildGroupManagerObj is hookable
inline void FlushChildGroupManagerObj(int32_t obj) {
    AOM_MOD_HOOK(FlushChildGroupManagerObj, obj);
    const uint8_t type =
        ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;  // lbu v1,8(a0)

    int32_t target;  // s0
    if (type == ::kernel::kScriptAnimationObj) {
        target = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                ->childGroupManager320));  // addiu s0,v0,800
    } else if (type == ::kernel::kScriptLwsOrientObj) {
        target = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->childGroupManager11F0));
    } else {
        target = 0;  // daddu s0,zero,zero
    }

    if (target != 0) {
        ::kernel::isysDeleteGroupAllObj(target +
                                        static_cast<int32_t>(offsetof(ChildGroupManager, group)));  // jal, a0 = s0+2
        *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)) = 0;                   // sb zero,0(s0)
    }
}

}  // namespace manager

#include "../motion/motion_includes.h"
