#pragma once

#include "../character/script_class_struct.h"
#include "../geometry/script_obj_def_struct.h"

inline int32_t InitLwsOrientObj(intptr_t, uint64_t);
// Exact port of CreateScriptLwsOri (RETAIL MANAGER 0x40292E90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A908 -- base size 0x1250, setup block offsets, LWS class tail +0xE0
// UPGRADED: mods -- CreateScriptLwsOri is hookable
inline intptr_t CreateScriptLwsOri(uint64_t partition, int extraDataSize, uint64_t orientDef) {
    AOM_MOD_HOOK(CreateScriptLwsOri, partition, extraDataSize, orientDef);
    ::manager::LwsOrientDef* const orientDefObj = reinterpret_cast<::manager::LwsOrientDef*>(orientDef);
    extern void isysAddGroupWithLinkParam(int32_t, int32_t, int, int);

    uint32_t scriptDefAddr = static_cast<uint32_t>(orientDef) + 0x134;
    int orientWorkSize = GetLwsOrientWorkSize(orientDef);
    // 0x400da93c `daddu a0,s4,zero` (s4 = orientDef + 320) is the delay-slot-adjacent setup for
    // `jal 0x40280158` at 0x400da940 — this call takes the same operand initScriptObj gets.
    int scriptWorkSize = GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(scriptDefAddr));
    intptr_t newObj = ::kernel::_isysCreateObj(
        partition, ::kernel::kScriptLwsOrientObj, 0x1250, extraDataSize + orientWorkSize + scriptWorkSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptLwsOriDestructor), 0x10);

    if (newObj != 0) {
        ::kernel::isysSetObjImmediateDeleteFunc(
            static_cast<int32_t>(newObj),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptLwsOriImmediateDelete))));
        ::kernel::isysInitISYSLetterObj(static_cast<int32_t>(newObj));
        InitLwsOrientObj(newObj, orientDef);

        initScriptObj(reinterpret_cast<uint8_t*>(newObj),
                      ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(scriptDefAddr)),
                      ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(newObj))->partition);
        InitChildGroupManagerObj(reinterpret_cast<char*>(newObj));

        const uint32_t o = static_cast<uint32_t>(newObj);
        // movn: any type but 0x16 leaves the base 0, so the stores land in page 0.
        ::manager::ScriptLwsOriClass* const cls =
            (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptLwsOrientObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(o)->scriptLwsOri20
                : ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(0u);
        cls->ownedMemory = 0;
        cls->unused_1208 = 0;
        cls->motionPassCount = 0;
        cls->releaseCallbackArg = 0;
        cls->releaseCallback = 0;

        isysAddGroupWithLinkParam(static_cast<int32_t>(newObj),
                                  static_cast<int32_t>(static_cast<uint32_t>(orientDefObj->objGroup)), 0, 0);
    }
    return newObj;
}
