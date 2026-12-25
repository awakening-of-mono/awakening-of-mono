uint8_t* SpriteMenuGetPartsParamByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName);
int SpriteMenuSetSliderValueByHash(int menuObjPtr, int layerHash, int partsHash, int value);

inline void spriteInitObject(uint8_t* spriteObj, int32_t texRef, int texWidthBits, int texHeightBits);
inline void spriteSetFade(void* spriteObj, float fade);
inline void spriteSetPosition(void* spriteObj, float x, float y);
inline void spriteSetTextureCoordinateUV(void* spriteObj, float u0, float v0, float width, float height);
inline void spriteSetColor(void* spriteObj, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
inline void spriteSetScale(void* spriteObj, float scaleX, float scaleY);
inline void spriteSetRotation(void* spriteObj, float rotation);
inline void spriteSetPriority(void* spriteObj, int32_t priority);
inline void spriteSetBlendMode(void* spriteObj, int32_t mode, int32_t srcFactor, int32_t dstFactor);

// Exact port of SpriteMenuSetSpriteObjectParam (RETAIL MANAGER 0x40295718).
// UPGRADED: mods -- SpriteMenuSetSpriteObjectParam is hookable
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct) {
    AOM_MOD_HOOK(SpriteMenuSetSpriteObjectParam, spriteObj, paramsStruct);
    ::manager::SpriteMenuPartsParam* const params =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(static_cast<uint32_t>(paramsStruct));
    int32_t spriteData = static_cast<int32_t>(params->partsDef);  // s0
    int32_t texData = static_cast<int32_t>(params->texture);      // a1

    if (texData == 0) {
        using ::kernel::ps2mem::ps2ptr;
        const uint32_t ref = static_cast<uint32_t>(spriteData);
        const uint32_t offset = *ps2ptr<uint32_t>(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t parentObj = offset != 0 ? *ps2ptr<uint32_t>(ref - offset) : 0u;
        uint32_t texObj = 0;
        if (parentObj != 0 && parentObj != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            texObj = ps2ptr<::kernel::SheetHeader>(parentObj)->dataAdrs;
        texData = static_cast<int32_t>(
            ps2ptr<::manager::NtoSheetData>(texObj)->texObj);  // 4029578c lw a1,12(v0): page 0 when unresolved
    }

    const ::manager::SpriteMenuPartsDef* const def =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(static_cast<uint32_t>(spriteData));

    const ::manager::NtoHeader* texHdr =
        (texData != 0) ? reinterpret_cast<const ::manager::NtoHeader*>(static_cast<uintptr_t>(
                             reinterpret_cast<const ::manager::TexObject*>(static_cast<uintptr_t>(texData))->ntoHeader))
                       : nullptr;
    int texWidthBits = 0, texHeightBits = 0;
    if (texHdr != nullptr) {  // host guard, see above
        texWidthBits = texHdr->log2WidthBits & ::manager::kNtoFormatLog2SizeMask;
        texHeightBits = (texHdr->format >> ::manager::kNtoFormatLog2HeightShift) & ::manager::kNtoFormatLog2SizeMask;
    }
    spriteInitObject(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(spriteObj)), texData, texWidthBits,
                     texHeightBits);

    // [2/9] spriteSetFade(a0, f12=*(params+0x10)).  This value is the FADE, not a Z position.
    spriteSetFade(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), params->fade);

    spriteSetPosition(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), def->posX, def->posY);

    spriteSetTextureCoordinateUV(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), def->uv[0],
                                 def->uv[1], def->uv[2], def->uv[3]);

    // Folds the four identical c.ole.s/cvt.w.s/andi copies (retail 0x402957cc..0x4029589c).
    auto float_to_u8 = [](float f) -> uint8_t {
        if (f >= 2147483648.0f) {  // 0x4f000000
            f = ::vu0::ps2_fsub(f, 2147483648.0f);
            int32_t i = static_cast<int32_t>(f);
            return static_cast<uint8_t>((i | 0x80000000) & 0xFF);
        } else {
            return static_cast<uint8_t>(static_cast<int32_t>(f) & 0xFF);
        }
    };

    spriteSetColor(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), float_to_u8(def->colorR),
                   float_to_u8(def->colorG), float_to_u8(def->colorB), float_to_u8(params->alpha));

    spriteSetScale(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), def->scaleX, def->scaleY);

    // [7/9] jal 0x402958bc -> spriteSetRotation(a0, f12=*(s0+0x4C)). Callee is two words:
    // `jr ra` / `swc1 f12,0x48(a0)`.
    spriteSetRotation(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), def->rotation);

    // [8/9] spriteSetPriority(a0, a1=1).
    spriteSetPriority(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), 1);

    int32_t blendSel = def->blendMode;
    int32_t blendIndex = (static_cast<uint32_t>(blendSel) < 7u) ? blendSel : 0;

    spriteSetBlendMode(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(spriteObj)), blendIndex, def->blendSrc,
                       def->blendDst);
}

inline void stateMachineDispatcher(int32_t* layerPtr);  // sprite/script_sprite_obj.h

// Exact port of SpriteMenuSetDispFlagNoFade (RETAIL MANAGER 0x40297428) -- retail-only, no PREVIEW counterpart
// UPGRADED: mods -- SpriteMenuSetDispFlagNoFade is hookable
inline void SpriteMenuSetDispFlagNoFade(uint8_t* menuObjPtr, int layerIndex, int enable) {
    AOM_MOD_HOOK(SpriteMenuSetDispFlagNoFade, menuObjPtr, layerIndex, enable);
    namespace pm = ::kernel::ps2mem;
    const int layerOffset = ((layerIndex << 4) + layerIndex) << 2;

    // 0x400e7448 `movn a0,zero,v1`: a non-menu object reads its parts list through page 0.
    ::manager::SpriteMenuClass* const partsList =
        (reinterpret_cast<const ::kernel::IsysObj*>(menuObjPtr)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(menuObjPtr))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const layerPtr = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        static_cast<uint32_t>(partsList->layers.addr + layerOffset));  // lw v0,0(a0)
    uint32_t state = layerPtr->state;
    uint32_t stateBits = state & ::manager::kSpriteLayerStateMask;

    if (enable != 0) {
        // Show layer (no fade)
        if (stateBits == ::manager::kSpriteLayerHidden ||
            (stateBits >= ::manager::kSpriteLayerFadeOutRequest && stateBits < 6)) {
            // State 0, 4, or 5 → set to state 3 (visible, no fade) and call fade helper
            layerPtr->state = (state & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerShown;
            stateMachineDispatcher(reinterpret_cast<int32_t*>(layerPtr));
        }
    } else {
        // Hide layer (no fade)
        if (stateBits > ::manager::kSpriteLayerHidden && stateBits < ::manager::kSpriteLayerFadeOutRequest) {
            // State 1, 2, or 3 → set to state 0 (hidden) and call fade helper
            layerPtr->state = state & ~::manager::kSpriteLayerStateMask;
            stateMachineDispatcher(reinterpret_cast<int32_t*>(layerPtr));
        }
    }
}

// Exact port of SpriteMenuGetPartsDefValueByHashStr (RETAIL MANAGER 0x40297F18)
// UPGRADED: mods -- SpriteMenuGetPartsDefValueByHashStr is hookable
inline int SpriteMenuGetPartsDefValueByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName) {
    AOM_MOD_HOOK(SpriteMenuGetPartsDefValueByHashStr, menuObjPtr, layerName, partsName);
    ::manager::SpriteMenuPartsParam* const parts = reinterpret_cast<::manager::SpriteMenuPartsParam*>(
        SpriteMenuGetPartsParamByHashStr(menuObjPtr, layerName, partsName));
    // 40298010..1c: the part's 4-byte record word, no null test on it (a miss reads page 0).
    const uint32_t def = parts ? parts->partsDef : 0u;
    return static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(def)->value);
}

// Exact port of SpriteMenuSetPartsDefValueByHashStr (RETAIL MANAGER 0x40298110)
// UPGRADED: mods -- SpriteMenuSetPartsDefValueByHashStr is hookable
inline void SpriteMenuSetPartsDefValueByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName,
                                                int value) {
    AOM_MOD_HOOK(SpriteMenuSetPartsDefValueByHashStr, menuObjPtr, layerName, partsName, value);
    ::manager::SpriteMenuPartsParam* const parts = reinterpret_cast<::manager::SpriteMenuPartsParam*>(
        SpriteMenuGetPartsParamByHashStr(menuObjPtr, layerName, partsName));
    // 40298210..1c: the part's 4-byte record word, no null test on it (a miss writes page 0).
    const uint32_t def = parts ? parts->partsDef : 0u;
    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(def)->value = static_cast<uint32_t>(value);
}

// Exact port of SpriteMenuSetSpriteMenuSoundSwitchByHash (RETAIL MANAGER 0x40298380)
// UPGRADED: mods -- SpriteMenuSetSpriteMenuSoundSwitchByHash is hookable
inline void SpriteMenuSetSpriteMenuSoundSwitchByHash(uint8_t* menuObjPtr, uint32_t layerHash, uint32_t partsHash,
                                                     int value) {
    AOM_MOD_HOOK(SpriteMenuSetSpriteMenuSoundSwitchByHash, menuObjPtr, layerHash, partsHash, value);
    using ::kernel::ps2mem::ps2ptr;
    // 40298380..94: a non-0x21 object searches from page 0; there is no early exit.
    ::manager::SpriteMenuClass* const root =
        (reinterpret_cast<const ::kernel::IsysObj*>(menuObjPtr)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(
                   static_cast<uint32_t>(reinterpret_cast<uintptr_t>(menuObjPtr)))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layerCount = root->layerCount;  // 402983a0
    uint32_t layer = 0;                           // t2
    if (layerCount > 0) {
        layer = root->layers.addr;  // 402983b0, records 0x44 apart
        // A miss leaves the last record examined (the 402983f0 delay slot); no not-found exit.
        for (int32_t i = 0; ps2ptr<::manager::SpriteMenuLayerDef>(
                                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->layerDef)
                                ->hash != layerHash;) {
            if (++i >= layerCount)
                break;
            layer += 0x44;
        }
    }

    uint32_t parts = 0;  // a1; a miss or an empty layer writes page 0 (4029843c)
    const uint32_t childCount =
        (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask;  // 402983f4..fc
    if (childCount != 0) {
        uint32_t elem =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.addr;  // 40298408, elements 28 apart
        for (uint32_t j = 0; j < childCount; ++j, elem += 28) {
            if (ps2ptr<::manager::SpriteMenuPartsDef>(
                    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(elem)->partsDef)
                    ->hash == partsHash) {
                parts = elem;
                break;
            }
        }
    }

    uint32_t& word = ps2ptr<::manager::SpriteMenuPartsParam>(parts)->menuFlags;               // 40298440
    word = (word & ~::manager::kMenuPartSoundSwitch) | (static_cast<uint32_t>(value) << 30);  // 40298444..5c
}

// Exact port of SpriteMenuSetSpriteMenuSoundSwitchByHashStr (RETAIL MANAGER 0x40298460)
// UPGRADED: mods -- SpriteMenuSetSpriteMenuSoundSwitchByHashStr is hookable
inline void SpriteMenuSetSpriteMenuSoundSwitchByHashStr(uint8_t* menuObjPtr, const char* layerName,
                                                        const char* partsName, int value) {
    AOM_MOD_HOOK(SpriteMenuSetSpriteMenuSoundSwitchByHashStr, menuObjPtr, layerName, partsName, value);
    ::manager::SpriteMenuPartsParam* const parts = reinterpret_cast<::manager::SpriteMenuPartsParam*>(
        SpriteMenuGetPartsParamByHashStr(menuObjPtr, layerName, partsName));
    if (parts) {
        uint32_t current = parts->menuFlags;
        uint32_t masked = current & ~::manager::kMenuPartSoundSwitch;     // Clear top 2 bits
        uint32_t newVal = masked | (static_cast<uint32_t>(value) << 30);  // Set top 2 bits
        parts->menuFlags = newVal;
    }
}

// Exact port of SpriteMenuGetMenuIdByHashStr (RETAIL MANAGER 0x40298740)
// UPGRADED: mods -- SpriteMenuGetMenuIdByHashStr is hookable
inline int SpriteMenuGetMenuIdByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName) {
    AOM_MOD_HOOK(SpriteMenuGetMenuIdByHashStr, menuObjPtr, layerName, partsName);
    ::manager::SpriteMenuPartsParam* const parts = reinterpret_cast<::manager::SpriteMenuPartsParam*>(
        SpriteMenuGetPartsParamByHashStr(menuObjPtr, layerName, partsName));
    if (parts) {
        const ::manager::SpriteMenuPartsDef* const defPtr =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(parts->partsDef);
        if (defPtr) {
            return static_cast<int>(defPtr->selectId);
        }
    }
    return -1;
}

// Exact port of SpriteMenuSetSliderValueByHashStr (RETAIL MANAGER 0x40298D00)
// UPGRADED: mods -- SpriteMenuSetSliderValueByHashStr is hookable
inline int SpriteMenuSetSliderValueByHashStr(int menuObjPtr, const char* layerName, const char* partsName, int value) {
    AOM_MOD_HOOK(SpriteMenuSetSliderValueByHashStr, menuObjPtr, layerName, partsName, value);
    uint32_t layerHash = kernel::MakeStrHashValue(layerName);
    uint32_t partsHash = kernel::MakeStrHashValue(partsName);
    return SpriteMenuSetSliderValueByHash(menuObjPtr, layerHash, partsHash, value);
}

// Exact port of SpriteMenuSetNumPartsFormatByHash (RETAIL MANAGER 0x40298F78)
// UPGRADED: mods -- SpriteMenuSetNumPartsFormatByHash is hookable
inline int SpriteMenuSetNumPartsFormatByHash(int menuObjPtr, int layerHash, int partsHash, int format) {
    AOM_MOD_HOOK(SpriteMenuSetNumPartsFormatByHash, menuObjPtr, layerHash, partsHash, format);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t obj = static_cast<uint32_t>(menuObjPtr);
    // 40298f78..8c: a non-0x21 object searches from page 0; there is no early exit.
    ::manager::SpriteMenuClass* const root = (ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
                                                 ? &ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
                                                 : ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layerCount = root->layerCount;  // 40298f98
    uint32_t layer = 0;                           // t2
    if (layerCount > 0) {
        layer = root->layers.addr;  // 40298fa8, records 0x44 apart
        // A miss leaves the last record examined (the 40298fe8 delay slot); no not-found exit.
        for (int32_t i = 0;
             static_cast<int32_t>(ps2ptr<::manager::SpriteMenuLayerDef>(
                                      ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->layerDef)
                                      ->hash) != layerHash;) {
            if (++i >= layerCount)
                break;
            layer += 0x44u;
        }
    }

    uint32_t parts = 0;  // a1; a miss or an empty layer writes page 0 (40299034)
    const uint32_t childCount =
        (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask;  // 40298fec..f4
    if (childCount != 0) {
        uint32_t elem =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.addr;  // 40299000, elements 28 apart
        for (uint32_t j = 0; j < childCount; ++j, elem += 28u) {
            if (static_cast<int32_t>(ps2ptr<::manager::SpriteMenuPartsDef>(
                                         ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(elem)->partsDef)
                                         ->hash) == partsHash) {
                parts = elem;
                break;
            }
        }
    }

    uint32_t& word = ps2ptr<::manager::SpriteMenuPartsParam>(parts)->menuFlags;  // 40299038
    word = (word & ~(::manager::kMenuPartNumFormatMask << ::manager::kMenuPartNumFormatShift)) |
           ((static_cast<uint32_t>(format) & ::manager::kMenuPartNumFormatMask)
            << ::manager::kMenuPartNumFormatShift);  // 4029903c..58
    return static_cast<int>(word);
}

// Exact port of SpriteMenuSetNumPartsFormatByHashStr (RETAIL MANAGER 0x40299060)
// UPGRADED: mods -- SpriteMenuSetNumPartsFormatByHashStr is hookable
inline int SpriteMenuSetNumPartsFormatByHashStr(int menuObjPtr, const char* layerName, const char* partsName,
                                                int format) {
    AOM_MOD_HOOK(SpriteMenuSetNumPartsFormatByHashStr, menuObjPtr, layerName, partsName, format);
    uint32_t layerHash = kernel::MakeStrHashValue(layerName);
    uint32_t partsHash = kernel::MakeStrHashValue(partsName);
    return SpriteMenuSetNumPartsFormatByHash(menuObjPtr, layerHash, partsHash, format);
}

// Exact port of SpriteMenuSetNumPartsFormatByPartsParam (RETAIL MANAGER 0x40299190)
// UPGRADED: mods -- SpriteMenuSetNumPartsFormatByPartsParam is hookable
// RETAIL-ANCHORED: no preview symbol. The body reads a1/a2 only; a0 is unread.
inline void SpriteMenuSetNumPartsFormatByPartsParam(int a0, int partsParam, int format) {
    AOM_MOD_HOOK(SpriteMenuSetNumPartsFormatByPartsParam, a0, partsParam, format);
    ::manager::SpriteMenuPartsParam* const parts =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(static_cast<uint32_t>(partsParam));
    int value = static_cast<int>(parts->menuFlags);
    value = (value & ~(::manager::kMenuPartNumFormatMask << ::manager::kMenuPartNumFormatShift)) |
            ((format & ::manager::kMenuPartNumFormatMask) << ::manager::kMenuPartNumFormatShift);
    parts->menuFlags = static_cast<uint32_t>(value);
}

// Exact port of SpriteMenuSetAnimParam (RETAIL MANAGER 0x402991B8)
// UPGRADED: mods -- SpriteMenuSetAnimParam is hookable
// UNRECOVERABLE: a0..a3 and f12 come from independent EABI pools, so where the float sits among the
// four ints is undecidable from the binary. CHOICE: the four GPRs first, then f12 (pool order).
inline void SpriteMenuSetAnimParam(int objPtr, int animType, int loopFlag, int force, float animSpeed) {
    AOM_MOD_HOOK(SpriteMenuSetAnimParam, objPtr, animType, loopFlag, force, animSpeed);
    if (!objPtr)
        return;

    ::manager::SpriteMenuPartAnim* const node =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(static_cast<uint32_t>(objPtr));
    int flags = static_cast<int>(node->state);
    const int currentType = (flags >> ::manager::kPartAnimStepShift) & ::manager::kPartAnimStepValueMask;
    if (currentType != 0 && force == 0)
        return;
    if (currentType != animType) {
        node->time = animSpeed;
    }

    // Type in bits 27-30, loop flag in bit 31.
    flags = (flags & ~::manager::kPartAnimStepMask) |
            ((animType & ::manager::kPartAnimStepValueMask) << ::manager::kPartAnimStepShift);
    flags = (flags & ~::manager::kPartAnimLoop) | ((loopFlag & 1) << ::manager::kPartAnimLoopShift);
    node->state = static_cast<uint32_t>(flags);
}

// Exact port of SpriteMenuGetFadeByLayer (RETAIL MANAGER 0x40299328)
// UPGRADED: mods -- SpriteMenuGetFadeByLayer is hookable
inline float SpriteMenuGetFadeByLayer(int menuObjPtr, int layerIndex) {
    AOM_MOD_HOOK(SpriteMenuGetFadeByLayer, menuObjPtr, layerIndex);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const basePtr =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(menuObjPtr))->type ==
         ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(
                   static_cast<std::uintptr_t>(static_cast<uint32_t>(menuObjPtr)))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        basePtr->layers.addr + static_cast<uint32_t>(layerIndex) * 68u);
    const int32_t animType = static_cast<int32_t>(pm::ps2ptr<::manager::SpriteMenuLayerDef>(lay->layerDef)->animType);

    // 40299384 beq a0,v0 carries `addiu v1,a2,32` in its delay slot, so type 1 reads +0x20 like type 4.
    const float* fade;
    if (animType == 2 || animType == 3) {
        fade = &lay->posX;
    } else if (animType == 1 || animType == 4) {
        fade = &lay->posY;
    } else {
        fade = &lay->fade;
    }
    return *fade;
}

// Exact port of spriteMenuCheckSelectPushPad (RETAIL MANAGER 0x402994D8)
// UPGRADED: mods -- spriteMenuCheckSelectPushPad is hookable
inline int spriteMenuCheckSelectPushPad() {
    AOM_MOD_HOOK(spriteMenuCheckSelectPushPad);
    // RETAIL sect 6 + 0x70A8 = 0x40320328; the flags word is padManagerData+8 (reloc-named).
    const MenuControlButtonContext* const buttons =
        ::kernel::ps2mem::ps2ptr<const MenuControlButtonContext>(menuControlButtonMap());
    int padFlags = static_cast<int>(::manager::padManagerData()->state.pressed);

    // Check first select button (offset 0)
    int selectBtn0 = buttons->decide;
    if ((padFlags & (1 << selectBtn0)) != 0) {
        return 1;
    }

    // Check second select button (offset 1); movz at retail 0x40299510 returns 0 when it is up.
    int selectBtn1 = buttons->cancel;
    if ((padFlags & (1 << selectBtn1)) != 0) {
        return -1;
    }

    return 0;
}
