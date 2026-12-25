#include "../../debug/debug_hooks_backend.h"
// Concept fragment of character_collision.h (root_dynamics reorg). Pure function
// bodies included via the character_collision.h umbrella inside collision_and_character_includes.h's
// namespace+prelude; not standalone. Verbatim bodies, no logic changes.

// Exact port of ExecChildGroupManagerObj (RETAIL MANAGER 0x40270FD0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269B98 -- LWS class tail +0xE0
// UPGRADED: mods -- ExecChildGroupManagerObj is hookable
inline void ExecChildGroupManagerObj(int32_t obj, void (*callback)(int32_t)) {
    AOM_MOD_HOOK(ExecChildGroupManagerObj, obj, callback);
    if (!obj)
        return;
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    uint8_t* target = nullptr;

    if (type == ::kernel::kScriptAnimationObj) {
        target = GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                     ->childGroupManager320;  // GetScriptAnimationManager
    } else if (type == ::kernel::kScriptLwsOrientObj) {
        target =
            GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->childGroupManager11F0;
    }

    if (!target || target[0] == 0)
        return;

    void (*cb)(int32_t) = callback;
    {
        const uintptr_t cbAddr = reinterpret_cast<uintptr_t>(callback);
        if (cbAddr >= 0x40000000u && cbAddr < 0x40400000u) {
            if (::kernel::name_registry::functionOf(static_cast<uint32_t>(cbAddr)) ==
                ::kernel::name_registry::fn::manager::ReparentChildObjects) {
                cb = &ReparentChildObjects;
            } else {
                ::kernel::name_registry::missingFunction("ExecChildGroupManagerObj callback",
                                                         static_cast<uint32_t>(cbAddr));
                cb = nullptr;
            }
        }
    }

    int32_t currentObj = 0;
    int32_t listNode = ::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(target + offsetof(ChildGroupManager, group))));

    if (listNode != 0) {
        currentObj = listNode;  // 400b9c1c lw s1,0(s0): folded into the host iterator
        while (true) {
            if (cb)
                cb(currentObj);
            listNode = ::kernel::isysGroupForNext(listNode);  // isysNext
            if (listNode == 0)
                break;
            currentObj = listNode;  // 400b9c3c
        }
    }

    if (currentObj != 0) {
        ::kernel::isysGroupForExit(currentObj);  // isysGroupForExit
    }

    ::kernel::isysDeleteGroupAllObj(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(target + offsetof(ChildGroupManager, group))));
    target[0] = 0;  // Clear active flag
}
