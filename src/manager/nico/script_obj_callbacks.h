#include "../character/character_class_struct.h"
#include "../character/script_class_header_struct.h"
// Exact port of SetScriptObjDeleteCallBackFunc (PREVIEW MANAGER 0x40280198)
// UPGRADED: mods -- SetScriptObjDeleteCallBackFunc is hookable
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data) {
    AOM_MOD_HOOK(SetScriptObjDeleteCallBackFunc, scriptObj, func, data);
    uint8_t* classObj =
        reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptObj)));
    reinterpret_cast<::manager::ScriptClassHeader*>(classObj)->deleteCallback = func;
    reinterpret_cast<::manager::ScriptClassHeader*>(classObj)->deleteCallbackArg = static_cast<int32_t>(data);
}

// Exact port of SetScriptObjDeleteCallBackFunc2 (PREVIEW MANAGER 0x402801d0)
// UPGRADED: mods -- SetScriptObjDeleteCallBackFunc2 is hookable
//   Sets script object secondary delete callback function and data.
inline void SetScriptObjDeleteCallBackFunc2(uint8_t* scriptObj, uint32_t func, uint32_t data) {
    AOM_MOD_HOOK(SetScriptObjDeleteCallBackFunc2, scriptObj, func, data);
    uint8_t* classObj =
        reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptObj)));
    reinterpret_cast<::manager::ScriptClassHeader*>(classObj)->deleteCallback2 = func;
    reinterpret_cast<::manager::ScriptClassHeader*>(classObj)->deleteCallback2Arg = static_cast<int32_t>(data);
}

// Exact port of SetScriptObjFinishCallBackFunc (PREVIEW MANAGER 0x40280208)
// UPGRADED: mods -- SetScriptObjFinishCallBackFunc is hookable
inline void SetScriptObjFinishCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data) {
    AOM_MOD_HOOK(SetScriptObjFinishCallBackFunc, scriptObj, func, data);
    uint8_t* classObj =
        reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptObj)));
    reinterpret_cast<::manager::ScriptClassHeader*>(classObj)->finishCallback = func;
    reinterpret_cast<::manager::ScriptClassHeader*>(classObj)->finishCallbackArg = data;
}

// Exact port of SetCharacterObjMotionShiftCallBackEntry (RETAIL MANAGER 0x40247CD0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402437C8 -- character class offsets
// UPGRADED: mods -- SetCharacterObjMotionShiftCallBackEntry is hookable
//   a0 is the OBJECT: 0x402437F4 `jal GetCharacterClass` resolves the class first.
inline int SetCharacterObjMotionShiftCallBackEntry(uint8_t* obj, int index, uint32_t func, uint32_t param1,
                                                   uint32_t param2, uint32_t param3) {
    AOM_MOD_HOOK(SetCharacterObjMotionShiftCallBackEntry, obj, index, func, param1, param2, param3);
    ::manager::CharacterClass* const charClass = GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    if (charClass == 0)
        return -1;
    uint32_t* entry =
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(charClass->motShiftCallBackEntries + index * 0x10));
    entry[3] = param3;
    entry[0] = func;
    entry[1] = param1;
    entry[2] = param2;
    return 0;
}
