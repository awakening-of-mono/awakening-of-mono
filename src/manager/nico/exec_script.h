#pragma once

#include <cstdint>

// rule 4(b) seam for the script-class delete-callback words; defined in link/link_bridges.h.
extern "C" inline void aomcc_scriptObj_execDeleteCallback(uint32_t ps2CodeWord, int32_t obj, int32_t data);

namespace manager {

inline void execScriptGroupThreads(uint32_t group);

// Exact port of execScript (PREVIEW MANAGER 0x40280048)
// UPGRADED: mods -- execScript is hookable
// The group base is the sect-6 LO16 pair 0x400d004c/58 (addend 0x6D80, symBase 0x40309A80).
inline void execScript() {
    AOM_MOD_HOOK(execScript);
    uint32_t group = cell::manager::execScriptGroup;  // 400d004c / 400d0058
    for (int32_t left = 15; left >= 0; --left) {      // 400d0060 / 400d0070 / 400d0074
        execScriptGroupThreads(group);                // 400d006c, a0 in 400d0064 / 400d0078
        group += 4u;                                  // 400d0068
    }
}

// Exact port of setScriptObjArgument (PREVIEW MANAGER 0x40280258):
// UPGRADED: mods -- setScriptObjArgument is hookable
inline void setScriptObjArgument(uint8_t* scriptObj, int32_t arg) {
    AOM_MOD_HOOK(setScriptObjArgument, scriptObj, arg);
    reinterpret_cast<::manager::ScriptClassHeader*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptObj)))
        ->argument = arg;
}

// Exact port of flushScriptObjImmediate (PREVIEW MANAGER 0x40280090)
// UPGRADED: mods -- flushScriptObjImmediate is hookable
inline void flushScriptObjImmediate(uint8_t* scriptObj) {
    AOM_MOD_HOOK(flushScriptObjImmediate, scriptObj);
    uint8_t* const cls =
        reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptObj)));  // 400d00a4
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(scriptObj));

    const uint32_t cb1 = reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallback;  // 400d00b0
    if (cb1 != 0) {
        aomcc_scriptObj_execDeleteCallback(
            cb1, obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallbackArg);  // 400d00bc/c0
    }
    const uint32_t cb2 = reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallback2;  // 400d00c8
    if (cb2 != 0) {
        aomcc_scriptObj_execDeleteCallback(
            cb2, obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallback2Arg);  // 400d00d4/d8
    }

    const int32_t group =
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(cls + offsetof(::manager::ScriptClassHeader, childGroup)));
    int32_t last = 0;                                                     // s1 (400d00f0)
    for (int32_t child = ::kernel::isysGroupForFirst(group); child != 0;  // 400d00ec
         child = ::kernel::isysGroupForNext(child)) {                     // 400d0114
        last = child;
        ::kernel::isysRequestDeleteObj(child);  // 400d0108
    }
    if (last != 0) {
        ::kernel::isysGroupForExit(last);  // 400d0130
    }

    // 4028014c `j isysDeleteGroupAllObj` (tail); a0 = s2 at 400d0138 and nothing sets a1.
    ::kernel::isysDeleteGroupAllObj(group);
}

// Exact port of scriptObjImmediateDelete (PREVIEW MANAGER 0x402802F8)
// Name invented: not in the binary
// The immediate-delete function createScriptObj installs (0x400CFF68). Its 49 instructions match
// flushScriptObjImmediate's word for word apart from the addresses, so it is spelled the same way.
inline void scriptObjImmediateDelete(int32_t obj) {
    uint8_t* const cls = reinterpret_cast<std::uint8_t*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 400d030c
    const uint32_t cb1 = reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallback;  // 400d0318
    if (cb1 != 0) {
        aomcc_scriptObj_execDeleteCallback(
            cb1, obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallbackArg);  // 400d0324/28
    }
    const uint32_t cb2 = reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallback2;  // 400d0330
    if (cb2 != 0) {
        aomcc_scriptObj_execDeleteCallback(
            cb2, obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(cls)->deleteCallback2Arg);  // 400d033c/40
    }
    const int32_t group =
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(cls + offsetof(::manager::ScriptClassHeader, childGroup)));
    int32_t last = 0;                                                     // s1 (400d0358)
    for (int32_t child = ::kernel::isysGroupForFirst(group); child != 0;  // 400d0354
         child = ::kernel::isysGroupForNext(child)) {                     // 400d037c
        last = child;
        ::kernel::isysRequestDeleteObj(child);  // 400d0370
    }
    if (last != 0) {
        ::kernel::isysGroupForExit(last);  // 400d0398
    }
    ::kernel::isysDeleteGroupAllObj(group);  // 400d03b4 j
}

// Exact port of scriptSpriteMenuObjImmediateDelete (PREVIEW MANAGER 0x4028F3D0)
// Name invented: not in the binary
// The immediate-delete function CreateScriptSpriteMenuObj installs; isysRequestDeleteObj runs it.
inline void scriptSpriteMenuObjImmediateDelete(int32_t obj) {
    flushScriptObjImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400df3dc j
}

// Exact port of scriptSpriteObjImmediateDelete (PREVIEW MANAGER 0x4028FB80)
// Name invented: not in the binary
// UPGRADED: mods -- scriptSpriteObjImmediateDelete is hookable
// the immediate-delete function CreateScriptSpriteObj installs; isysRequestDeleteObj runs it.
inline void scriptSpriteObjImmediateDelete(int32_t obj) {
    AOM_MOD_HOOK(scriptSpriteObjImmediateDelete, obj);
    flushScriptObjImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400dfb8c j
}

// Exact port of GetScriptObjWorkSize (RETAIL MANAGER 0x40288318)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40280158 -- a tail call to isysGetSubThreadWorkSize; no edit-work term
// UPGRADED: mods -- GetScriptObjWorkSize is hookable
inline int GetScriptObjWorkSize(void* obj) {
    AOM_MOD_HOOK(GetScriptObjWorkSize, obj);
    return ::kernel::isysGetSubThreadWorkSize(reinterpret_cast<const ScriptObjDef*>(obj)->stackSize);
}

// Exact port of GetScriptPriorityGroup (PREVIEW MANAGER 0x40280240)
// UPGRADED: mods -- GetScriptPriorityGroup is hookable
inline int GetScriptPriorityGroup(int index) {
    AOM_MOD_HOOK(GetScriptPriorityGroup, index);
    return index * 4 + static_cast<std::int32_t>(cell::manager::execScriptGroup);
}

}  // namespace manager

#include "../animation/animation.h"
// === end transitional wrapper ===
