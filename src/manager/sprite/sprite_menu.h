#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr (page-0 low-RAM shadow)
#include "sprite_menu_class_struct.h"

extern "C" {

// Exact port of GetSpriteMenuClass (RETAIL MANAGER 0x402972F8)
// UPGRADED: mods -- GetSpriteMenuClass is hookable
inline ::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx) {
    AOM_MOD_HOOK(GetSpriteMenuClass, ctx);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(ctx)->type == ::kernel::kScriptSpriteMenuObj
               ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(ctx)->spriteMenu90
               : nullptr;  // movn v0,zero,v1
}

// Exact port of SpriteMenuSetDispFlag (RETAIL MANAGER 0x40297398)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E1E8 -- 0x44-byte layers, state in layer+8 bits 0..3
// UPGRADED: mods -- SpriteMenuSetDispFlag is hookable
inline void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable) {
    AOM_MOD_HOOK(SpriteMenuSetDispFlag, mgr, layer, enable);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(mgr);
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(layer) * 68u);
    const uint32_t v = lay->state;
    const int32_t st = static_cast<int32_t>(v & ::manager::kSpriteLayerStateMask);
    if (enable != 0) {
        if (st == ::manager::kSpriteLayerHidden || st == ::manager::kSpriteLayerFadeOutRequest ||
            st == ::manager::kSpriteLayerFadingOut)
            lay->state = (v & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadeInRequest;
    } else if (st < ::manager::kSpriteLayerFadeOutRequest && st != ::manager::kSpriteLayerHidden) {
        lay->state = (v & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadeOutRequest;
    }
}

// Exact port of SpriteMenuSetLayer (RETAIL MANAGER 0x40297780)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E450 -- the selected layer carries bit 20 of layer+8
// UPGRADED: mods -- SpriteMenuSetLayer is hookable
inline void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer) {
    AOM_MOD_HOOK(SpriteMenuSetLayer, mgr, newLayer);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(mgr);
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t idx = static_cast<int32_t>(static_cast<uint32_t>(newLayer));
    const int32_t old = cls->selectLayer;
    if (old == idx)
        return;
    if (old != -1) {
        ::manager::SpriteMenuLayer* const lay =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(old) * 68u);
        lay->state = lay->state & ~::manager::kSpriteLayerSelectLayer;
    }
    cls->selectLayer = idx;
    ::manager::SpriteMenuLayer* const lay2 =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(idx) * 68u);
    lay2->state = lay2->state | ::manager::kSpriteLayerSelectLayer;
}

// Exact port of SpriteMenuGetLayerNoByHash (RETAIL MANAGER 0x402979F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E800 -- layer count at class+4, 0x44-byte layers
// UPGRADED: mods -- SpriteMenuGetLayerNoByHash is hookable
inline uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t mgr, uintptr_t hash) {
    AOM_MOD_HOOK(SpriteMenuGetLayerNoByHash, mgr, hash);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(mgr);
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t count = cls->layerCount;
    const uint32_t arr = cls->layers.addr;
    for (int32_t i = 0; i < count; ++i)
        if (pm::ps2ptr<::manager::SpriteMenuLayerDef>(
                pm::ps2ptr<::manager::SpriteMenuLayer>(arr + static_cast<uint32_t>(i) * 68u)->layerDef)
                ->hash == static_cast<uint32_t>(hash))
            return static_cast<uintptr_t>(static_cast<intptr_t>(i));
    return static_cast<uintptr_t>(static_cast<intptr_t>(-1));
}

// Exact port of SpriteMenuGetSelectMenuIdBySpriteMenuClass (RETAIL MANAGER 0x40298850)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EB98 -- the id is bits 11..20 of layer+0x38
// UPGRADED: mods -- SpriteMenuGetSelectMenuIdBySpriteMenuClass is hookable
inline int SpriteMenuGetSelectMenuIdBySpriteMenuClass(void* cls) {
    AOM_MOD_HOOK(SpriteMenuGetSelectMenuIdBySpriteMenuClass, cls);
    namespace pm = ::kernel::ps2mem;
    const uint32_t c = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cls));
    ::manager::SpriteMenuClass* const cObj = pm::ps2ptr<::manager::SpriteMenuClass>(c);
    const int32_t layer = cObj->selectLayer;
    if (layer == -1)
        return -1;
    ::manager::SpriteMenuLayer* const lay =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cObj->layers.addr + static_cast<uint32_t>(layer) * 68u);
    return static_cast<int32_t>(lay->selectFlags << 11) >> 22;
}

// Exact port of SpriteMenuIsFadeCheckLayer (RETAIL MANAGER 0x402992A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F0A8 -- 0x44-byte layers; the field by the record's fade type
// UPGRADED: mods -- SpriteMenuIsFadeCheckLayer is hookable
inline int SpriteMenuIsFadeCheckLayer(void* mgr, uintptr_t layer) {
    AOM_MOD_HOOK(SpriteMenuIsFadeCheckLayer, mgr, layer);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mgr));
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(layer) * 68u);
    const int32_t type = static_cast<int32_t>(pm::ps2ptr<::manager::SpriteMenuLayerDef>(lay->layerDef)->animType);
    const float* const field = (type == 2 || type == 3)   ? &lay->posX
                               : (type == 1 || type == 4) ? &lay->posY
                                                          : &lay->fade;
    return lay->fadeTarget != *field ? 1 : 0;
}

}  // extern "C"

extern "C" void aom_force_emit_sprite_menu_anchors() {
    static volatile int never = 0;
    if (never) {
        (void)GetSpriteMenuClass(0);     // 0x4028E148 (body is nullptr-guarded)
        SpriteMenuSetDispFlag(0, 0, 0);  // 0x4028E1E8
    }
}
namespace {
typedef void (*aom_sm_anchor_fn)();
static aom_sm_anchor_fn volatile s_force_emit_sprite_menu = &aom_force_emit_sprite_menu_anchors;
}
