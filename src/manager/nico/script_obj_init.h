#include "../geometry/layout_class_struct.h"
// Exact port of SaveLayoutObjGeo (RETAIL MANAGER 0x40278808)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402709F0 -- the same body at the retail address
// UPGRADED: mods -- SaveLayoutObjGeo is hookable
inline int SaveLayoutObjGeo(uint8_t* obj) {
    AOM_MOD_HOOK(SaveLayoutObjGeo, obj);
    uint8_t* lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(obj));
    ::manager::LayoutClass* const lcObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
    if (lc == 0)
        return -2;
    // lc+0x190 is a PS2 code word (the same slot FlushLayoutObjImmediate calls), so the jalr goes
    // through the object code-word map.
    const uint32_t saveFn = lcObj->saveGeoFunc;
    if (saveFn == 0)
        return -1;
    ::kernel::isysCallObjCodeAddr(saveFn, static_cast<int32_t>(lcObj->ownerObj.addr));
    return 0;
}

uint8_t* GetWindowClass(uint8_t* objPtr);  // 0x402CF590

// Exact port of GetScriptClass (PREVIEW MANAGER 0x4027FB00)
// UPGRADED: mods -- GetScriptClass is hookable
//   Jump table 0x403189E0 on obj[8]-6, 28 entries; the getter cases are tail calls.
inline uint8_t* GetScriptClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetScriptClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    switch (static_cast<uint32_t>(reinterpret_cast<const ::kernel::IsysObj*>(o)->type) - 6u) {
    case ::kernel::kScriptObj - 6u:
    case ::kernel::kScriptLwsOrientObj - 6u:
    case ::kernel::kLwsDemoOrientManagerObj - 6u:
        return o + 0x20;
    case ::kernel::kEventScriptObj - 6u:
        return o + 0x1c;
    case ::kernel::kScriptCharObj - 6u:
        return reinterpret_cast<uint8_t*>(GetScriptCharacterClass(o));
    case ::kernel::kScriptLayoutObj - 6u:
        return reinterpret_cast<uint8_t*>(GetScriptLayoutClass(o));
    case ::kernel::kWindowObj - 6u:
        return GetWindowClass(o);
    case ::kernel::kScriptAnimationObj - 6u:
        return reinterpret_cast<uint8_t*>(GetScriptAnimationClass(o));
    case ::kernel::kScriptSpriteObj - 6u:
        return GetScriptSpriteClass(o);
    case ::kernel::kScriptSpriteMenuObj - 6u:
        return GetScriptSpriteMenuClass(o);
    default:
        return nullptr;
    }
}

// Exact port of initScriptObj (RETAIL MANAGER 0x40287DC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027FBB8 -- the edit-work definition is stored as given at +0x40, not copied into a new allocation
// UPGRADED: mods -- initScriptObj is hookable
inline void initScriptObj(uint8_t* obj, int* scriptDef, uint32_t partition) {
    AOM_MOD_HOOK(initScriptObj, obj, scriptDef, partition);
    const ScriptObjDef* const def = reinterpret_cast<const ScriptObjDef*>(scriptDef);
    constexpr std::uintptr_t kScriptPriorityGroups = cell::manager::execScriptGroup;  // MANAGER sect6 + 0x6D80

    int threadArg;
    uint32_t* scriptClass;
    uint8_t* scriptClassBytes;
    int priorityGroup;

    priorityGroup = def->priority;
    scriptClass = reinterpret_cast<uint32_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)));

    if (def->threadEntry == 0) {
        *scriptClass = 0;
        scriptClass[0xd] = 0;
    } else {
        ::kernel::isysInitSubThreadObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), def->threadEntry,
                                       static_cast<int32_t>(partition), def->stackSize);
        threadArg = def->argument;
        scriptClassBytes = ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj));
        reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->argument = threadArg;
        scriptClass[8] = priorityGroup;
        reinterpret_cast<::manager::ScriptClassHeader*>(scriptClass)->threadState = 0;
        reinterpret_cast<::manager::ScriptClassHeader*>(scriptClass)->keepAfterThreadEnd =
            static_cast<uint8_t>(static_cast<char>(def->keepAfterThreadEnd));
        isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                                  static_cast<int32_t>(kScriptPriorityGroups + priorityGroup * 4), 0, 0);
        scriptClass[0xd] = 0;
    }
    scriptClass[0xe] = 0;
    scriptClass[0xf] = 0;
    int parentScript = 0;
    if (def->parentObj != 0) {
        isysAddGroupWithLinkParam(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(def->parentObj))) +
                offsetof(::manager::ScriptClassHeader, childGroup))),
            0, 0);
        parentScript = def->parentObj;
    }
    scriptClass[0xb] = parentScript;
    isysInitGroup(&scriptClass[0xc]);
    scriptClass[0x10] = def->editWorkDef;
    scriptClass[0x11] = def->moveCtrlParamRef;
    scriptClass[0x12] = def->scriptDataRef;
    scriptClassBytes = ::manager::GetScriptClass(obj);
    reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->deleteCallbackArg = 0;
    reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->deleteCallback = 0;
    scriptClassBytes = ::manager::GetScriptClass(obj);
    reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->deleteCallback2Arg = 0;
    reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->deleteCallback2 = 0;
    scriptClassBytes = ::manager::GetScriptClass(obj);
    reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->finishCallbackArg = 0;
    reinterpret_cast<::manager::ScriptClassHeader*>(scriptClassBytes)->finishCallback = 0;
}

// Exact port of flushScriptObj (PREVIEW MANAGER 0x4027ffe0):
// UPGRADED: mods -- flushScriptObj is hookable
inline void flushScriptObj(uint8_t* scriptObj) {
    AOM_MOD_HOOK(flushScriptObj, scriptObj);
    uint8_t* obj = reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptObj)));

    // 400d0000 `beq v0,zero` tests the raw word; ps2ptr(0) is the page-0 shadow, never null.
    const uint32_t allocatedMem = reinterpret_cast<const ::manager::ScriptClassHeader*>(obj)->allocatedMem;  // 400cfffc
    if (allocatedMem != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(  // 400d0008 jal reloc name='iosFree'
            static_cast<std::uint32_t>(allocatedMem)));
    }

    // Delete subthread if present at +0x0
    uint8_t* threadPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(  // 400d0010 lw v0,0(s0)
        reinterpret_cast<const ::manager::ScriptClassHeader*>(obj)->subThread));
    if ((reinterpret_cast<const ::manager::ScriptClassHeader*>(obj)->subThread) != 0) {
        ::kernel::isysDeleteSubThread(static_cast<int32_t>(reinterpret_cast<uintptr_t>(scriptObj)));
    }
}
