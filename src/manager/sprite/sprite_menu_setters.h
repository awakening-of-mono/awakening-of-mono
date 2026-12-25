// Exact port of SpriteMenuGetMenuIdByPartsId (RETAIL MANAGER 0x402985F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E9C8 -- 0x44-byte layers, part count in layer+8 bits 4..13
// UPGRADED: mods -- SpriteMenuGetMenuIdByPartsId is hookable
inline int SpriteMenuGetMenuIdByPartsId(uint8_t* obj, int layerIdx, int partsId) {
    AOM_MOD_HOOK(SpriteMenuGetMenuIdByPartsId, obj, layerIdx, partsId);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        menuClass->layers.addr + static_cast<uint32_t>(layerIdx) * 68u);
    if (partsId <= 0 || !(partsId < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                         ::manager::kSpriteLayerPartCountMask)))
        return -1;
    const uint32_t rec = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(lay->parts.addr +
                                                                                   static_cast<uint32_t>(partsId) * 28u)
                             ->partsDef;
    const int32_t menuId = static_cast<int32_t>(pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->selectId);
    return menuId != -1 ? menuId : -1;
}

extern "C" inline int SpriteMenuIsFadeCheckLayer(void* mgr, uintptr_t layer);

// Exact port of SpriteMenuIsFadeCheckAllLayer (RETAIL MANAGER 0x40299220)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EF88 -- the layer count is class+4
// UPGRADED: mods -- SpriteMenuIsFadeCheckAllLayer is hookable
inline uint32_t SpriteMenuIsFadeCheckAllLayer(uint8_t* obj) {
    AOM_MOD_HOOK(SpriteMenuIsFadeCheckAllLayer, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    for (int i = 0; i < menuClass->layerCount; i++)
        if (SpriteMenuIsFadeCheckLayer(static_cast<void*>(obj), static_cast<uintptr_t>(i)) != 0)
            return 1;
    return 0;
}

// ============================================================================
// SpriteMenu Set functions
// ============================================================================

// Exact port of SpriteMenuSetSelectMenuId (RETAIL MANAGER 0x402988D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EC20 -- the id is bits 11..20 of layer+0x38
// UPGRADED: mods -- SpriteMenuSetSelectMenuId is hookable
inline void SpriteMenuSetSelectMenuId(uint8_t* obj, uint32_t menuId) {
    AOM_MOD_HOOK(SpriteMenuSetSelectMenuId, obj, menuId);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layer = menuClass->selectLayer;
    if (layer != -1) {
        ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
            menuClass->layers.addr + static_cast<uint32_t>(layer) * 68u);
        lay->selectFlags = (lay->selectFlags & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                           ((menuId & ::manager::kSpriteSelectIdMask) << ::manager::kSpriteSelectIdShift);
    }
}

// Exact port of SpriteMenuSetPadEventCallback (RETAIL MANAGER 0x40297338)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F138 -- the callback lives at layer+0x3C
// UPGRADED: mods -- SpriteMenuSetPadEventCallback is hookable
inline void SpriteMenuSetPadEventCallback(uint8_t* obj, int layerIdx, uint32_t callback) {
    AOM_MOD_HOOK(SpriteMenuSetPadEventCallback, obj, layerIdx, callback);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(menuClass->layers.addr + static_cast<uint32_t>(layerIdx) * 68u)
        ->padEventCallback = callback;
}

// Exact port of SpriteSubMenuSetPadEventCallback (RETAIL MANAGER 0x40297368)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F170 -- the callback lives at layer+0x40
// UPGRADED: mods -- SpriteSubMenuSetPadEventCallback is hookable
inline void SpriteSubMenuSetPadEventCallback(uint8_t* obj, int layerIdx, uint32_t callback) {
    AOM_MOD_HOOK(SpriteSubMenuSetPadEventCallback, obj, layerIdx, callback);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(menuClass->layers.addr + static_cast<uint32_t>(layerIdx) * 68u)
        ->subMenuPadEventCallback = callback;
}

// Exact port of SpriteMenuSetDefaultSelectMenu (RETAIL MANAGER 0x40298B08)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EC68 -- the id is bits 11..20 of layer+0x38
// UPGRADED: mods -- SpriteMenuSetDefaultSelectMenu is hookable
inline void SpriteMenuSetDefaultSelectMenu(uint8_t* obj, int layerIdx, uint32_t menuId) {
    AOM_MOD_HOOK(SpriteMenuSetDefaultSelectMenu, obj, layerIdx, menuId);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        menuClass->layers.addr + static_cast<uint32_t>(layerIdx) * 68u);
    lay->selectFlags = (lay->selectFlags & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                       ((menuId & ::manager::kSpriteSelectIdMask) << ::manager::kSpriteSelectIdShift);
}

// Exact port of SpriteMenuSetLayerPriority (RETAIL MANAGER 0x40297800)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E738 -- the priority is bits 14..17 of layer+8
// UPGRADED: mods -- SpriteMenuSetLayerPriority is hookable
inline void SpriteMenuSetLayerPriority(uint8_t* obj, int layerIdx, uint32_t priority) {
    AOM_MOD_HOOK(SpriteMenuSetLayerPriority, obj, layerIdx, priority);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        menuClass->layers.addr + static_cast<uint32_t>(layerIdx) * 68u);
    lay->state = (lay->state & ~(::manager::kSpriteLayerPriorityMask << ::manager::kSpriteLayerPriorityShift)) |
                 ((priority & ::manager::kSpriteLayerPriorityMask) << ::manager::kSpriteLayerPriorityShift);
}

// Exact port of SpriteMenuSetMenuDispFlag (RETAIL MANAGER 0x402976C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EB00 -- 0x44-byte layers
// UPGRADED: mods -- SpriteMenuSetMenuDispFlag is hookable
inline void SpriteMenuSetMenuDispFlag(uint8_t* obj, int layerIdx, int menuId, int show) {
    AOM_MOD_HOOK(SpriteMenuSetMenuDispFlag, obj, layerIdx, menuId, show);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        menuClass->layers.addr + static_cast<uint32_t>(layerIdx) * 68u);
    for (int i = 0; i < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                             ::manager::kSpriteLayerPartCountMask);
         i++) {
        const uint32_t partsDef =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(lay->parts.addr + static_cast<uint32_t>(i) * 28u)
                ->partsDef;
        ::manager::SpriteMenuPartsDef* const def = pm::ps2ptr<::manager::SpriteMenuPartsDef>(partsDef);
        const uint32_t flags = def->flags;
        if ((flags & ::manager::kMenuPartSelectable) != 0 && static_cast<int32_t>(def->selectId) == menuId)
            def->flags = show != 0 ? (flags & ~::manager::kMenuPartHidden) : (flags | ::manager::kMenuPartHidden);
    }
}

// Exact port of SpriteMenuGetMenuIdByHash (RETAIL MANAGER 0x40298670)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EA40 -- 0x44-byte layers
// UPGRADED: mods -- SpriteMenuGetMenuIdByHash is hookable
inline uint32_t SpriteMenuGetMenuIdByHash(uint8_t* obj, int layerHash, int partsHash) {
    AOM_MOD_HOOK(SpriteMenuGetMenuIdByHash, obj, layerHash, partsHash);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    uint32_t layerPtr = 0;
    const int32_t layerCount = menuClass->layerCount;
    if (layerCount > 0) {
        const uint32_t layers = menuClass->layers.addr;
        layerPtr = layers;
        if (static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                                     ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layers)->layerDef)
                                     ->hash) != layerHash) {
            for (int32_t i = 1; i < layerCount; i++) {
                const uint32_t cur = layers + static_cast<uint32_t>(i) * 68u;
                layerPtr = cur;  // the bne delay slot: an exhausted scan leaves the last layer examined
                if (static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                                             ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cur)->layerDef)
                                             ->hash) == layerHash)
                    break;
            }
        }
    }
    const int32_t partsCount =
        static_cast<int32_t>((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layerPtr)->state >>
                              ::manager::kSpriteLayerPartCountShift) &
                             ::manager::kSpriteLayerPartCountMask);
    for (int32_t i = 0; i < partsCount; i++) {
        const uint32_t partsDef = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(
                                      ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layerPtr)->parts.addr +
                                      static_cast<uint32_t>(i) * 28u)
                                      ->partsDef;
        if (static_cast<int32_t>(pm::ps2ptr<::manager::SpriteMenuPartsDef>(partsDef)->hash) == partsHash)
            return pm::ps2ptr<::manager::SpriteMenuPartsDef>(partsDef)->selectId;
    }
    return 0xffffffff;
}

// Exact port of SpriteMenuGetPartsDefByHash (RETAIL MANAGER 0x40297C48)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E8F0 -- 0x44-byte layers
// UPGRADED: mods -- SpriteMenuGetPartsDefByHash is hookable
inline intptr_t SpriteMenuGetPartsDefByHash(uint8_t* obj, int layerHash, int partsHash) {
    AOM_MOD_HOOK(SpriteMenuGetPartsDefByHash, obj, layerHash, partsHash);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const menuClass =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    uint32_t layerPtr = 0;
    const int32_t layerCount = menuClass->layerCount;
    if (layerCount > 0) {
        const uint32_t layers = menuClass->layers.addr;
        layerPtr = layers;
        if (static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                                     ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layers)->layerDef)
                                     ->hash) != layerHash) {
            for (int32_t i = 1; i < layerCount; i++) {
                const uint32_t cur = layers + static_cast<uint32_t>(i) * 68u;
                layerPtr = cur;  // the bne delay slot: an exhausted scan leaves the last layer examined
                if (static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                                             ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cur)->layerDef)
                                             ->hash) == layerHash)
                    break;
            }
        }
    }
    const int32_t partsCount =
        static_cast<int32_t>((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layerPtr)->state >>
                              ::manager::kSpriteLayerPartCountShift) &
                             ::manager::kSpriteLayerPartCountMask);
    for (int32_t i = 0; i < partsCount; i++) {
        const uint32_t entry =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layerPtr)->parts.addr + static_cast<uint32_t>(i) * 28u;
        if (static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(
                                     ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->partsDef)
                                     ->hash) == partsHash)
            return (entry != 0) ? static_cast<intptr_t>(static_cast<int32_t>(
                                      ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->partsDef))
                                : 0;
    }
    return 0;
}
