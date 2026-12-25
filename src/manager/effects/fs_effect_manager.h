#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../lighting/fog_backend.h"               // FogBackend global; also the int32_t initFogEffect
                                                   // overload this file's uint8_t* one sits beside
#include "../../kernel/memory/ps2_memory.h"        // ps2low() — sub-64KB main-RAM shadow
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 (FsEffect_DEFAULT)
#include "fs_effect_default.h"                     // ::fsEffectDefault, ::fsEffectListInsert
#include "fs_effect_rec_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

inline int getFogNearDist();
inline int getFogFarDist();
inline int getFogNearRate();
inline int getFogFarRate();

// Exact port of effectReset (RETAIL MANAGER 0x4020D978)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D130 -- frees the effect list; the fog record is .bss+0x70
// UPGRADED: mods -- effectReset is hookable
inline void effectReset() {
    AOM_MOD_HOOK(effectReset);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t* const head = &::fsEffectListHead();
    uint32_t node = *head;
    if (node != 0) {
        int32_t* const count = &fsEffectListCount();
        do {
            const uint32_t next = ps2ptr<uint32_t>(node)[1];
            --*count;
            ::kernel::iosFree(ps2ptr<uint8_t>(node));
            node = next;
        } while (node != 0);
    }
    *head = 0;
    ::fsEffectFogRecord() = 0;
    ::fsEffectDefault();
}

inline void cameraBlurClearIntensityArray();

inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);                                        // 0x4027FEE8
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);  // 0x40280198

// Exact port of fsEffectCreateSetScript (RETAIL MANAGER 0x4020D9E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D158 -- script work 0x1800 (preview 0x2000), the retail fiber and callback
// UPGRADED: mods -- fsEffectCreateSetScript is hookable
inline int32_t fsEffectCreateSetScript(int32_t a0 /*a0: unread*/, int32_t p2, int32_t p3) {
    AOM_MOD_HOOK(fsEffectCreateSetScript, a0, p2, p3);
    const int32_t obj =
        createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::fsEffectScriptFiber),
                        p3, static_cast<int32_t>(::kernel::rootPtn), 0x1800, 0, 8, p2, 0);
    if (obj != 0)
        SetScriptObjDeleteCallBackFunc(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::fsEffectInstallReset),
            static_cast<uint32_t>(p3));
    return obj;
}

// Exact port of fsEffectManagerSetDemoParam (RETAIL MANAGER 0x4020DBF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D1D0 -- the effect is inserted into the list; the fog record is .bss+0x70
// UPGRADED: mods -- fsEffectManagerSetDemoParam is hookable
inline void fsEffectManagerSetDemoParam(int32_t sd) {
    AOM_MOD_HOOK(fsEffectManagerSetDemoParam, sd);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(::manager::DldSysUndefSymbol);
    int32_t effect = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(sd) + 4u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            effect = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs);
    }
    int32_t fog = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(sd) + 8u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            fog = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs);
    }
    if (effect != 0)
        ::fsEffectListInsert(effect);
    ::fsEffectFogRecord() = fog;
}

// Exact port of deleteFsEffect (PREVIEW MANAGER 0x4020D5D8): `jr ra` + `nop` — two instructions, empty by design.
// UPGRADED: mods -- deleteFsEffect is hookable
inline void deleteFsEffect() {
    AOM_MOD_HOOK(deleteFsEffect);
}

// Exact port of deleteFogEffect (PREVIEW MANAGER 0x4020D730):
// UPGRADED: mods -- deleteFogEffect is hookable
inline void deleteFogEffect() {
    AOM_MOD_HOOK(deleteFogEffect);
}

// Exact port of getCurrentFsEffect (RETAIL MANAGER 0x4020E0F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D738 -- the last list node's record; an empty list returns the
// UPGRADED: mods -- getCurrentFsEffect is hookable
// ADDRESS of the .bss+0x10 default copy
inline int32_t getCurrentFsEffect() {
    AOM_MOD_HOOK(getCurrentFsEffect);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t node = ::fsEffectListHead();
    if (node == 0)
        return static_cast<int32_t>(cell::manager::fsEffectCurrent);
    for (uint32_t next = ps2ptr<uint32_t>(node)[1]; next != 0; next = ps2ptr<uint32_t>(node)[1])
        node = next;
    return *ps2ptr<int32_t>(node);
}

// Exact port of fsEffectSetParam (RETAIL MANAGER 0x4020D8C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D058 -- inserts into the effect list (FUN_4020cf08)
// UPGRADED: mods -- fsEffectSetParam is hookable
inline void fsEffectSetParam(int32_t newParam) {
    AOM_MOD_HOOK(fsEffectSetParam, newParam);
    if (newParam == 0)
        return;
    ::fsEffectListInsert(newParam);
}

// Exact port of fogEffectSetParam (RETAIL MANAGER 0x4020D968)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D120 -- the fog record cell is .bss+0x70 (preview .data+0x474)
// UPGRADED: mods -- fogEffectSetParam is hookable
inline void fogEffectSetParam(int32_t param) {
    AOM_MOD_HOOK(fogEffectSetParam, param);
    ::fsEffectFogRecord() = param;
}

// Exact port of fsEffectManagerInit (RETAIL MANAGER 0x4020DD30)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D318 -- the record is 0x60 bytes (preview 0xB4)
// UPGRADED: mods -- fsEffectManagerInit is hookable
inline void fsEffectManagerInit() {
    AOM_MOD_HOOK(fsEffectManagerInit);
    const uint32_t srcAddr =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("FsEffect_DEFAULT"));  // lw v0,0(v0)
    if (srcAddr == 0)
        return;
    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(cell::manager::fsEffectCurrent),
                ::kernel::ps2mem::ps2ptr<const uint8_t>(srcAddr), 0x60);
}

// Exact port of initFsEffect (RETAIL MANAGER 0x4020DDF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D408 -- enable is the record's +0x04 top nibble; 0x60-byte copies
// UPGRADED: mods -- initFsEffect is hookable
inline void initFsEffect(uint8_t* effectDescriptor) {
    AOM_MOD_HOOK(initFsEffect, effectDescriptor);
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* const node = ps2ptr<uint8_t>(cell::manager::fsEffectCurrent);
    const uint32_t srcAddr =
        reinterpret_cast<const ::kernel::SheetHeader*>(effectDescriptor)->dataAdrs;  // lw a0,16(a0)
    // 0x4020DE00 reads +0x04 before the null test of the record at 0x4020DE10.
    if ((ps2ptr<const ::manager::FsEffect>(srcAddr)->enableFlags & ::manager::kFsEffectEnableMask) != 0 && srcAddr != 0)
        std::memcpy(node, ps2ptr<const uint8_t>(srcAddr), 0x60);
    const uint32_t defAddr = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("FsEffect_DEFAULT"));
    if (defAddr != 0)
        std::memcpy(node, ps2ptr<const uint8_t>(defAddr), 0x60);
}

}  // namespace manager

#include "../asset/sheet_backend.h"

#include "../asset/sheet_fs_init.h"
// === end transitional wrapper ===
