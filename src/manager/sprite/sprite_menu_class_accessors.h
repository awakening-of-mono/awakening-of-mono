// Exact port of GetScriptSpriteMenuClass (RETAIL MANAGER 0x40297318)
// UPGRADED: mods -- GetScriptSpriteMenuClass is hookable
inline uint8_t* GetScriptSpriteMenuClass(uint8_t* objPtr) {
    AOM_MOD_HOOK(GetScriptSpriteMenuClass, objPtr);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(objPtr));
    if (reinterpret_cast<const ::kernel::IsysObj*>(o)->type != ::kernel::kScriptSpriteMenuObj)
        return nullptr;
    return reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::ScriptSpriteMenuObj*>(o)->scriptClassHeader20);
}

// Exact port of SpriteMenuSetDispFlagByHash (RETAIL MANAGER 0x402974D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E270 -- 0x44-byte layers, state in layer+8 bits 0..3
// UPGRADED: mods -- SpriteMenuSetDispFlagByHash is hookable
inline void SpriteMenuSetDispFlagByHash(uint8_t* obj, uint32_t hash, int enable) {
    AOM_MOD_HOOK(SpriteMenuSetDispFlagByHash, obj, hash, enable);
    namespace pm = ::kernel::ps2mem;
    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(o)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    int32_t found = -1;
    const int32_t count = cls->layerCount;
    for (int32_t i = 0; i < count; ++i)
        if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(i) * 68u)
                    ->layerDef)
                ->hash == hash) {
            found = i;
            break;
        }
    // found may stay -1: the binary then edits the word 0x44 bytes before the layer array.
    const uint32_t slot = cls->layers.addr + static_cast<uint32_t>(found * 68);
    const uint32_t v = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(slot)->state;
    const int32_t st = static_cast<int32_t>(v & ::manager::kSpriteLayerStateMask);
    if (enable != 0) {
        if (st == ::manager::kSpriteLayerHidden || st == ::manager::kSpriteLayerFadeOutRequest ||
            st == ::manager::kSpriteLayerFadingOut)
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(slot)->state =
                (v & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadeInRequest;
    } else if (st < ::manager::kSpriteLayerFadeOutRequest && st != ::manager::kSpriteLayerHidden) {
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(slot)->state =
            (v & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadeOutRequest;
    }
}

// Exact port of SpriteMenuSetLayerPriorityAllLayer (RETAIL MANAGER 0x40297848)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E770 -- the priority is bits 14..17 of layer+8
// UPGRADED: mods -- SpriteMenuSetLayerPriorityAllLayer is hookable
inline void SpriteMenuSetLayerPriorityAllLayer(int32_t menu, int32_t priority) {
    AOM_MOD_HOOK(SpriteMenuSetLayerPriorityAllLayer, menu, priority);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(menu);
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    for (int32_t i = 0; i < cls->layerCount; ++i) {
        ::manager::SpriteMenuLayer* const lay =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(i) * 68u);
        lay->state = (lay->state & ~(::manager::kSpriteLayerPriorityMask << ::manager::kSpriteLayerPriorityShift)) |
                     ((static_cast<uint32_t>(priority) & ::manager::kSpriteLayerPriorityMask)
                      << ::manager::kSpriteLayerPriorityShift);
    }
}

void flushScriptObj(std::uint8_t* scriptObj);  // 0x4027FFE0

// Exact port of DeleteScriptSpriteMenuObj (RETAIL MANAGER 0x40299398)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F1A8 -- the delete word (def+0x24) is script class+0x9C
// the destructor CreateScriptSpriteMenuObj hands _isysCreateObj; isysDeleteObjManager runs it.
// UPGRADED: mods -- DeleteScriptSpriteMenuObj is hookable
inline void DeleteScriptSpriteMenuObj(int32_t spriteMenuObj) {
    AOM_MOD_HOOK(DeleteScriptSpriteMenuObj, spriteMenuObj);
    const uint32_t obj = static_cast<uint32_t>(spriteMenuObj);
    const uint32_t cls =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj) ? obj + 0x20u : 0u;
    ::manager::flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const uint32_t fn = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
                            cls + static_cast<uint32_t>(offsetof(::manager::ScriptSpriteMenuObj, spriteMenu90) -
                                                        offsetof(::manager::ScriptSpriteMenuObj, scriptClassHeader20)))
                            ->deleteFunc;
    if (fn != 0)
        ::kernel::isysCallObjCodeAddr(fn, spriteMenuObj);
}

// Exact port of GetScriptSpriteClass (PREVIEW MANAGER 0x4028f938):
// UPGRADED: mods -- GetScriptSpriteClass is hookable
inline uint8_t* GetScriptSpriteClass(uint8_t* objPtr) {
    AOM_MOD_HOOK(GetScriptSpriteClass, objPtr);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(objPtr));
    if (reinterpret_cast<const ::kernel::IsysObj*>(o)->type != ::kernel::kScriptSpriteObj)
        return nullptr;
    return reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::ScriptSpriteObj*>(o)->scriptClassHeader20);
}

// Exact port of GetScriptSpriteObjWorkSize (RETAIL MANAGER 0x40299C50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F970 -- 135 bytes per part (0x50 sprite objects)
// UPGRADED: mods -- GetScriptSpriteObjWorkSize is hookable
inline int32_t GetScriptSpriteObjWorkSize(int32_t p) {
    AOM_MOD_HOOK(GetScriptSpriteObjWorkSize, p);
    int32_t spriteCount =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteObjCreateParam>(static_cast<std::uint32_t>(p))->partCount;
    int32_t scriptSize = GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(p) + offsetof(::manager::ScriptSpriteObjCreateParam, scriptThreadEntry)));
    return spriteCount * 135 + 0x43 + scriptSize;
}
