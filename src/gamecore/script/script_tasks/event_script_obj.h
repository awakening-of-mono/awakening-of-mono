#pragma once
#include "script_tasks_boss_decls.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../event_script_class_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../../kernel/isys/isys_obj_struct.h"

namespace manager {
void flushScriptObj(std::uint8_t* scriptObj);           // MANAGER 0x4027FFE0
void flushScriptObjImmediate(std::uint8_t* scriptObj);  // MANAGER 0x40280090
}

namespace gamecore {

// Two host names for this cell (::, gamecore::); which one a site binds depends on lookup scope.
inline uint32_t& g_nowExecEventScriptObj =
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::nowExecEventScriptObj));

// The event-script enable cell, GAMECORE .data 0x4022D9C0 (read by execCallbackLoop).
inline uint32_t& g_eventScriptEnable =
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::eventScriptEnable));

// Exact port of flushEventScriptObjImmediate (PREVIEW GAMECORE 0x402085F8):
// UPGRADED: mods -- flushEventScriptObjImmediate is hookable
// Tail-call wrapper. Preserves the event script object argument in a0 and
// jumps to MANAGER 0x40280090 (was written "KERNEL"; reloc 0x40208604 names
// flushScriptObjImmediate at sym.addr 0x00080090, sect=0 -- a MANAGER module offset).
inline void flushEventScriptObjImmediate(uint64_t eventScriptObj) {
    AOM_MOD_HOOK(flushEventScriptObjImmediate, eventScriptObj);
    ::manager::flushScriptObjImmediate(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(eventScriptObj)));
}

// Exact port of flushEventScriptObj (PREVIEW GAMECORE 0x40208610):
// UPGRADED: mods -- flushEventScriptObj is hookable
// Tail-call wrapper. Preserves the event script object argument in a0 and
// jumps to MANAGER 0x4027FFE0 (was written "KERNEL"; reloc 0x4020861C names flushScriptObj
// at sym.addr 0x0007FFE0, sect=0 -- a MANAGER module offset).
inline void flushEventScriptObj(uint64_t eventScriptObj) {
    AOM_MOD_HOOK(flushEventScriptObj, eventScriptObj);
    ::manager::flushScriptObj(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(eventScriptObj)));
}

// Exact port of eventScriptObjImmediateDelete (RETAIL GAMECORE 0x4022BAC0), unnamed FUN_4022bac0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208790 -- the same stub at the retail address
// UPGRADED: mods -- eventScriptObjImmediateDelete is hookable
// createEventScriptObj's +0x18 immediate-delete word: tail call to flushScriptObjImmediate (MANAGER 0x40280090).
inline void eventScriptObjImmediateDelete(uint64_t scriptObj) {
    AOM_MOD_HOOK(eventScriptObjImmediateDelete, scriptObj);
    ::manager::flushScriptObjImmediate(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(scriptObj)));
}

// Exact port of eventScriptObjDestructor (RETAIL GAMECORE 0x4022BAD8), unnamed FUN_4022bad8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402087A8 -- the same stub at the retail address
// UPGRADED: mods -- eventScriptObjDestructor is hookable
// Tail-call wrapper. Preserves a0 and jumps to MANAGER 0x4027FFE0.
inline void eventScriptObjDestructor(uint64_t scriptObj) {
    AOM_MOD_HOOK(eventScriptObjDestructor, scriptObj);
    ::manager::flushScriptObj(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(scriptObj)));
}

// Exact port of createEventScriptObj (RETAIL GAMECORE 0x4022B9F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402086C0 -- the same body; t0 and the immediate-delete word are the retail stubs
// UPGRADED: mods -- createEventScriptObj is hookable
inline int64_t createEventScriptObj(uint64_t partition, int extraSize, uint32_t* eventDef) {
    AOM_MOD_HOOK(createEventScriptObj, partition, extraSize, eventDef);
    eventScriptObjDefMain() = *eventDef;

    int scriptWorkSize = ::manager::GetScriptObjWorkSize(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::eventScriptObjDef)));
    int64_t obj = static_cast<int64_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(partition), 0x20, 0xa0, extraSize + scriptWorkSize + 0x33,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::eventScriptObjDestructor),
        4)));  // 4022ba34
    ::kernel::isysSetObjImmediateDeleteFunc(
        static_cast<int32_t>(obj),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::eventScriptObjImmediateDelete))));  // 4022ba58

    uint32_t* objWords = reinterpret_cast<uint32_t*>(obj);
    eventScriptObjDefMain() = *eventDef;
    // The third argument is the object's own +0 word, loaded before
    // the store above; it is not an omitted parameter.
    ::manager::initScriptObj(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
        ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::gamecore::eventScriptObjDef)),
        static_cast<uint32_t>(objWords[0]));

    uint32_t* eventClass = objWords + 8;
    char flag = static_cast<char>(reinterpret_cast<const ::kernel::IsysObj*>(objWords)->type);
    if (flag != ' ') {
        eventClass = nullptr;
    }

    reinterpret_cast<EventScriptClass*>(eventClass)->scriptFunc = eventDef[1];
    reinterpret_cast<EventScriptClass*>(eventClass)->stageArea = static_cast<std::int32_t>(eventDef[2]);
    return obj;
}

// Forward declaration for event line accessor

// Exact port of createAngryWork (RETAIL GAMECORE 0x40213DC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F32B8 -- script control work offsets
// UPGRADED: mods -- createAngryWork is hookable
//   Initializes angry work structure in scrDataCtrlWork+0x40c4
//   Resolves pointer from the angryDefRef handle and stores at +0x40c4, clears +0x40c8
inline void createAngryWork(uint64_t charaObj, uint32_t* angryDefRef) {
    AOM_MOD_HOOK(createAngryWork, charaObj, angryDefRef);
    ::gamecore::SCRDataCtrlWork* scrWork =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)));

    // Resolve handle to actual pointer
    uint32_t offset = (*angryDefRef) & ::kernel::ps2mem::kBackRefOffsetMask;
    int basePtr = 0;
    if (offset != 0) {
        basePtr = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(angryDefRef) - offset);
    }

    uint32_t resolvedData = 0;
    if (basePtr != 0) {
        extern int DldSysUndefSymbol;
        if (basePtr == DldSysUndefSymbol) {
            resolvedData = 0;
        } else {
            resolvedData =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(basePtr))->dataAdrs;
        }
    }

    // Initialize angry work structure
    scrWork->angryDef.addr = resolvedData;
    reinterpret_cast<uint32_t&>(scrWork->angryValue) = 0;
}
}  // namespace gamecore
