#pragma once
#include "sprite_class_struct.h"

// Exact port of DeleteScriptSpriteObj (RETAIL MANAGER 0x40299B98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F8C0 -- render block +0x4C / +0x50, delete hook at cls+0xCC
// the destructor CreateScriptSpriteObj hands _isysCreateObj; isysDeleteObjManager runs it.
// UPGRADED: mods -- DeleteScriptSpriteObj is hookable
inline void DeleteScriptSpriteObj(int32_t scriptSpriteObj) {
    AOM_MOD_HOOK(DeleteScriptSpriteObj, scriptSpriteObj);
    const uint32_t obj = static_cast<uint32_t>(scriptSpriteObj);
    const bool isSprite = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteObj;
    ::manager::SpriteClass* const stateObj = isSprite
                                                 ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteObj>(obj)->sprite90
                                                 : ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(0u);  // movz
    const uint32_t cls = isSprite ? obj + 0x20u : 0u;                                                     // movz
    stateObj->visible = 0;
    if (stateObj->flushed == 0)
        stateObj->flushed = 1;
    flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const uint32_t fn =
        *::kernel::ps2mem::ps2ptr<uint32_t>(cls + (offsetof(::manager::ScriptSpriteObj, sprite90.deleteFunc) -
                                                   offsetof(::manager::ScriptSpriteObj, scriptClassHeader20)));
    if (fn != 0)
        ::kernel::isysCallObjCodeAddr(fn, scriptSpriteObj);
}
