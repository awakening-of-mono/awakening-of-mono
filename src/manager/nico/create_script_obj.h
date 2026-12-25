#pragma once

#include <cstdint>
#include <cstring>
#include "../character/script_class_header_struct.h"

namespace manager {

void initScriptObj(uint8_t* obj, int* setup, uint32_t objWord0);

// Exact port of createScriptObj (PREVIEW MANAGER 0x4027FEE8)
inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8) {
    int32_t paramSize = ::kernel::isysGetSubThreadWorkSize(paramData);  // 400cff30
    int32_t obj = ::kernel::_isysCreateObj(pool, ::kernel::kScriptObj, 0x90, extraSize + paramSize + 0x33,
                                           static_cast<int32_t>(::kernel::name_registry::handleOf(
                                               ::kernel::name_registry::fn::manager::scriptObjDestructor)),
                                           4);  // 400cff54
    ::kernel::isysSetObjImmediateDeleteFunc(
        obj,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::scriptObjImmediateDelete))));     // 400cff68
    ::kernel::isysInitISYSLetterObj(obj);                                           // 400cff70
    int32_t setupBuf[9];                                                            // sp+0..0x23
    std::memset(setupBuf, 0, 0x24);                                                 // 400cff80 memset
    setupBuf[0] = p1;                                                               // 400cff8c
    setupBuf[1] = p2;
    setupBuf[2] = paramData;
    setupBuf[3] = p6;
    setupBuf[4] = p7;
    setupBuf[5] = p8;
    uint8_t* o = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)));
    initScriptObj(o, setupBuf,
                  *reinterpret_cast<uint32_t*>(o));                                         // 400cffa8, a2 = *(obj)
    return obj;                                                                             // 400cffb0
}

// Exact port of scriptObjDestructor (RETAIL MANAGER 0x40288418)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40280280 -- the work at +0x60 is only cleared, not freed
// the script-object destructor createScriptObj hands _isysCreateObj; isysDeleteObjManager runs it.
// UPGRADED: mods -- scriptObjDestructor is hookable
inline void scriptObjDestructor(int32_t obj) {
    AOM_MOD_HOOK(scriptObjDestructor, obj);
    uint8_t* o = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    ScriptObj* const scriptObj = reinterpret_cast<ScriptObj*>(o);
    if (scriptObj->script20.editWorkDef != 0)
        scriptObj->script20.editWorkDef = 0;
    uint8_t* cls = reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(o)));
    const uint32_t clsWork = reinterpret_cast<::manager::ScriptClassHeader*>(cls)->allocatedMem;
    if (clsWork != 0)
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(clsWork)));
    if (*reinterpret_cast<uint32_t*>(cls) != 0)
        ::kernel::isysDeleteSubThread(obj);
    ::kernel::isysFlushISYSLetterObj(obj);  // tail
}


}  // namespace manager
