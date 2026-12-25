// Exact port of SpriteMenuGetProgressiveOffset (RETAIL MANAGER 0x402985B8)
// UPGRADED: mods -- SpriteMenuGetProgressiveOffset is hookable
inline int32_t SpriteMenuGetProgressiveOffset(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetProgressiveOffset, obj);
    int32_t offset = 0;
    if (::kernel::getDrawScreenHeight() < 448) {
        uint32_t inner = reinterpret_cast<const ::manager::SpriteMenuLayer*>(obj)->layerDef;
        offset = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(inner)->yOffset);
    }
    return offset;
}

// Exact port of SpriteMenuGetPadEvent (RETAIL MANAGER 0x402985A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EF70 -- the pad mask is class+0xC
// UPGRADED: mods -- SpriteMenuGetPadEvent is hookable
inline uint32_t SpriteMenuGetPadEvent(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetPadEvent, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    return menuClass->padEvent;
}

// Exact port of SpriteMenuGetSelectLayer (RETAIL MANAGER 0x40298588)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EF58 -- the selected layer is class+8
// UPGRADED: mods -- SpriteMenuGetSelectLayer is hookable
inline uint32_t SpriteMenuGetSelectLayer(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetSelectLayer, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    return static_cast<uint32_t>(menuClass->selectLayer);
}

// Exact port of SpriteMenuGetLayerStatus (RETAIL MANAGER 0x402978C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E4B0 -- the state is layer+8 bits 0..3
// UPGRADED: mods -- SpriteMenuGetLayerStatus is hookable
inline uint32_t SpriteMenuGetLayerStatus(uint8_t* obj, int layerIdx) {
    AOM_MOD_HOOK(SpriteMenuGetLayerStatus, obj, layerIdx);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    return ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(menuClass->layers.addr +
                                                                static_cast<uint32_t>(layerIdx) * 68u)
               ->state &
           ::manager::kSpriteLayerStateMask;
}

// Exact port of SpriteMenuGetSelectMenuId (RETAIL MANAGER 0x40298888)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EBD0 -- the id is bits 11..20 of layer+0x38
// UPGRADED: mods -- SpriteMenuGetSelectMenuId is hookable
inline uint32_t SpriteMenuGetSelectMenuId(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetSelectMenuId, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layer = menuClass->selectLayer;
    if (layer == -1)
        return 0xffffffff;
    const uint32_t sw = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(menuClass->layers.addr +
                                                                             static_cast<uint32_t>(layer) * 68u)
                            ->selectFlags;
    return static_cast<uint32_t>(static_cast<int32_t>(sw << 11) >> 22);
}

// Exact port of SpriteMenuGetSelectMenuMode (RETAIL MANAGER 0x40298A60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EF08 -- the mode is bits 9..10 of layer+0x38
// UPGRADED: mods -- SpriteMenuGetSelectMenuMode is hookable
inline uint32_t SpriteMenuGetSelectMenuMode(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetSelectMenuMode, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layer = menuClass->selectLayer;
    if (layer == -1)
        return 0xffffffff;
    const uint32_t sw = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(menuClass->layers.addr +
                                                                             static_cast<uint32_t>(layer) * 68u)
                            ->selectFlags;
    return static_cast<uint32_t>(static_cast<int32_t>(sw << 21) >> 30);
}

// Exact port of SpriteMenuGetSelectSubMenuId (RETAIL MANAGER 0x40298928)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028ECA0 -- the sub id is bits 21..30 of layer+0x38
// UPGRADED: mods -- SpriteMenuGetSelectSubMenuId is hookable
inline uint32_t SpriteMenuGetSelectSubMenuId(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetSelectSubMenuId, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layer = menuClass->selectLayer;
    if (layer == -1)
        return 0xffffffff;
    const uint32_t sw = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(menuClass->layers.addr +
                                                                             static_cast<uint32_t>(layer) * 68u)
                            ->selectFlags;
    return static_cast<uint32_t>(static_cast<int32_t>(sw << 1) >> 22);
}

// Exact port of SpriteMenuGetSpriteMenuClassParam (RETAIL MANAGER 0x40297768)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E7E8 -- the work word is class+0x1C
// UPGRADED: mods -- SpriteMenuGetSpriteMenuClassParam is hookable
inline uint32_t SpriteMenuGetSpriteMenuClassParam(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuGetSpriteMenuClassParam, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    return menuClass->param;
}

// Exact port of SpriteMenuGetLayerByHash (RETAIL MANAGER 0x402978F8)
// UPGRADED: mods -- SpriteMenuGetLayerByHash is hookable
inline uint32_t SpriteMenuGetLayerByHash(uint8_t* obj, uint32_t hash) {
    AOM_MOD_HOOK(SpriteMenuGetLayerByHash, obj, hash);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);  // 402978f8..40297908

    uint32_t found = 0;                       // 40297918 delay slot
    const int32_t count = menuClass->layerCount;  // 40297910
    if (count <= 0)
        return found;  // 40297914

    const uint32_t base = menuClass->layers.addr;  // 4029791c
    found = base;                                  // a3 = base

    if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(base)->layerDef)
            ->hash == hash)
        return found;  // 40297920..40297928

    int32_t i = 0;         // t0
    uint32_t cur = base;   // a0
    uint32_t scan = base;  // a2
    for (;;) {
        ++i;         // 40297940
        scan += 68;  // 40297944
        cur += 68;   // 40297950 (delay slot)
        if (!(i < count))
            break;  // 40297948/4029794c
        uint32_t h = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                         ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(scan)->layerDef)
                         ->hash;                // 40297954/58
        found = cur;                            // 40297960 (delay slot)
        if (h == hash)
            break;  // 4029795c
    }
    return found;  // 40297964/40297968
}
