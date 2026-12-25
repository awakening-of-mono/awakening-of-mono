#pragma once
#include "sprite_class_struct.h"

#include <cstdint>
#include <cstring>
#include <cstddef>
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp — sub-64KB host boundary

#include "../../kernel/platform/platform_backend.h"
#include "sprite_menu_class_struct.h"
#include "sprite_struct.h"

namespace manager {

// --- Mouse functions ---

struct MouseState {
    float cursorX;  // global 0x67f8
    float cursorY;  // global 0x67fc

    void setCursorPosition(float x, float y) {
        cursorX = x;
        cursorY = y;
    }
    void moveCursorPosition(float dx, float dy) {
        cursorX += dx;
        cursorY += dy;
    }
};

// --- Window functions ---

constexpr int WINDOW_CLOSE_FLAG_OFFSET = 0x1cc;

// ============================================================================
// RETAIL-ONLY SPRITE MENU FUNCTIONS
// ============================================================================

// Exact port of SpriteMenuSetSelectMenuMode (RETAIL MANAGER 0x40298AB0)
// UPGRADED: mods -- SpriteMenuSetSelectMenuMode is hookable
// Sets the select menu mode for a sprite menu object
// mode is masked to 2 bits (0-3) and stored in bits 9-10 of flags at +0x38
inline void SpriteMenuSetSelectMenuMode(void* obj, int mode) {
    AOM_MOD_HOOK(SpriteMenuSetSelectMenuMode, obj, mode);
    namespace pm = ::kernel::ps2mem;
    const uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;
    ::manager::SpriteMenuClass* const menuClass =
        (objType == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);

    const int32_t index = menuClass->selectLayer;
    if (index == -1) {
        return;
    }

    const uint32_t modeBits = static_cast<uint32_t>(mode & 0x03) << 9;
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        menuClass->layers.addr + static_cast<uint32_t>(index) * 68u);
    // 40298adc addiu a1,zero,-1537 sign-extends: the mask is 0xfffff9ff, not 0xf9ff.
    const uint32_t flags = (lay->selectFlags & ~kSpriteSelectModeMask) | modeBits;
    lay->selectFlags = flags;
}

// Exact port of SpriteMenuGetLayerNoByHashWithoutErrorCheck (RETAIL MANAGER 0x40297970)
// UPGRADED: mods -- SpriteMenuGetLayerNoByHashWithoutErrorCheck is hookable
inline int SpriteMenuGetLayerNoByHashWithoutErrorCheck(void* obj, uint32_t hash) {
    AOM_MOD_HOOK(SpriteMenuGetLayerNoByHashWithoutErrorCheck, obj, hash);
    uint8_t objType =
        reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;  // 40297970 lbu v0,8(a0)

    ::manager::SpriteMenuClass* menuClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);  // 40297978 daddu v1,zero,zero
    if (objType == ::kernel::kScriptSpriteMenuObj) {               // 40297980/84 xori + movz
        menuClassObj = &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                            ->spriteMenu90;
    }

    int count = menuClassObj->layerCount;  // 40297988 lw a3,4(v1)

    if (count <= 0) {  // 4029798c blez a3
        return -1;
    }

    uint32_t listPtr = menuClassObj->layers.addr;  // 40297994 lw v0,0(v1)

    for (int i = 0; i < count; i++) {
        uint32_t slot = listPtr + static_cast<uint32_t>((i * 16 + i) * 4);  // 402979b8..cc  i*68
        uint32_t layerDef =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(slot)->layerDef;  // 402979d0 lw v1,0(v0)

        if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(layerDef)->hash == hash) {  // 402979d4 lw v0,4(v1)
            return i;
        }
    }

    return -1;  // 4029797c addiu t0,zero,-1
}

// Exact port of SpriteMenuSetSliderValue (RETAIL MANAGER 0x40298B50)
// UPGRADED: mods -- SpriteMenuSetSliderValue is hookable
inline void SpriteMenuSetSliderValue(void* obj, int value) {
    AOM_MOD_HOOK(SpriteMenuSetSliderValue, obj, value);
    namespace pm = ::kernel::ps2mem;
    const uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;
    ::manager::SpriteMenuClass* const menuClass =
        (objType == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                   ->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);

    const int32_t index = menuClass->selectLayer;
    if (index == -1) {
        return;
    }

    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(
        menuClass->layers.addr + static_cast<uint32_t>(index) * 68u);
    const uint32_t count = (lay->state >> ::manager::kSpriteLayerPartCountShift) & ::manager::kSpriteLayerPartCountMask;

    uint32_t sliderPart = 0;
    uint32_t part = lay->parts.addr;
    for (uint32_t i = 0; i < count; i++, part += 0x1c) {
        const uint32_t partDef = *pm::ps2ptr<uint32_t>(part);
        if ((pm::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->flags & ::manager::kMenuPartSelectable) == 0) {
            continue;
        }
        const int32_t selectId = static_cast<int32_t>(lay->selectFlags << 11) >> 22;
        if (reinterpret_cast<int32_t&>(pm::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->selectId) == selectId) {
            sliderPart = part;
            break;
        }
    }
    if (sliderPart == 0) {
        return;
    }

    const uint32_t partDef = *pm::ps2ptr<uint32_t>(sliderPart);
    if ((pm::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->flags & ::manager::kMenuPartValue) != 0) {
        reinterpret_cast<int32_t&>(pm::ps2ptr<::manager::SpriteMenuPartsParam>(sliderPart)->sliderValue) = value;
        return;
    }

    const uint32_t flags =
        (lay->selectFlags & ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift)) |
        ((static_cast<uint32_t>(value) & ::manager::kSpriteSelectSubIdMask) << ::manager::kSpriteSelectSubIdShift);
    lay->selectFlags = flags;
}

// Exact port of SpriteMenuGetPartsDefValueByHash (RETAIL MANAGER 0x40297E40)
// UPGRADED: mods -- SpriteMenuGetPartsDefValueByHash is hookable
inline int SpriteMenuGetPartsDefValueByHash(void* obj, uint32_t menuHash, uint32_t partsHash) {
    AOM_MOD_HOOK(SpriteMenuGetPartsDefValueByHash, obj, menuHash, partsHash);
    uint8_t objType =
        reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;  // 40297e40 lbu v0,8(a0)

    ::manager::SpriteMenuClass* menuClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);  // 40297e4c daddu a3,zero,zero
    if (objType == ::kernel::kScriptSpriteMenuObj) {               // 40297e48 bne v0,v1
        menuClassObj = &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                            ->spriteMenu90;  // 40297e54 addiu a3,a0,144
    }

    int menuCount = menuClassObj->layerCount;  // 40297e60 lw a0,4(a3)

    uint32_t record = 0;                               // 40297e6c daddu t0,zero,zero
    if (menuCount > 0) {                               // 40297e68 blez a0
        uint32_t listPtr = menuClassObj->layers.addr;  // 40297e70 lw t0,0(a3)
        for (int i = 0; i < menuCount; i++) {
            record = listPtr + static_cast<uint32_t>(i * 68);  // 40297e94 addiu a3,a3,68
            uint32_t layerDef =
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(record)->layerDef;  // 40297ea4 lw v1,0(a3)
            if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(layerDef)->hash ==
                menuHash) {  // 40297ea8 lw v0,4(v1)
                break;
            }
        }
    }

    uint32_t packed = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(record)->state;  // 40297eb4 lw v0,8(t0)
    uint32_t partsCount =
        (packed >> ::manager::kSpriteLayerPartCountShift) & ::manager::kSpriteLayerPartCountMask;  // 40297eb8/bc

    uint32_t partSlot = 0;  // 40297efc daddu v0,zero,zero
    if (partsCount != 0) {  // 40297ec0 beq v0,zero
        uint32_t partsArray =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(record)->parts.addr;  // 40297ec8 lw a1,4(t0)
        for (uint32_t i = 0; i < partsCount; i++) {
            uint32_t slot = partsArray + i * 28;  // 40297ef8 addiu a1,a1,28
            uint32_t partDef =
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(slot)->partsDef;  // 40297ed8 lw v1,0(a0)
            if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->hash ==
                partsHash) {      // 40297edc lw v0,4(v1)
                partSlot = slot;  // 40297e5c daddu v0,a1,zero
                break;
            }
        }
    }

    uint32_t partDef = 0;                                         // 40297f04 daddu v1,zero,zero
    if (partSlot != 0) {                                          // 40297f00 beq v0,zero
        partDef = *::kernel::ps2mem::ps2ptr<uint32_t>(partSlot);  // 40297f08 lw v1,0(v0)
    }

    return reinterpret_cast<int&>(
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->value);  // 40297f10 lw v0,12(v1)
}

// Exact port of SpriteMenuSetPartsDefValueByHash (RETAIL MANAGER 0x40298038)
// UPGRADED: mods -- SpriteMenuSetPartsDefValueByHash is hookable
inline void SpriteMenuSetPartsDefValueByHash(void* obj, uint32_t menuHash, uint32_t partsHash, int value) {
    AOM_MOD_HOOK(SpriteMenuSetPartsDefValueByHash, obj, menuHash, partsHash, value);
    uint8_t objType =
        reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;  // 40298038 lbu v0,8(a0)

    ::manager::SpriteMenuClass* menuClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);  // 40298044 daddu t0,zero,zero
    if (objType == ::kernel::kScriptSpriteMenuObj) {               // 40298040 bne v0,v1
        menuClassObj = &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(reinterpret_cast<std::uintptr_t>(obj))
                            ->spriteMenu90;  // 4029804c addiu t0,a0,144
    }

    int menuCount = menuClassObj->layerCount;  // 40298058 lw a0,4(t0)

    uint32_t record = 0;                               // 40298064 daddu t1,zero,zero
    if (menuCount > 0) {                               // 40298060 blez a0
        uint32_t listPtr = menuClassObj->layers.addr;  // 40298068 lw t1,0(t0)
        for (int i = 0; i < menuCount; i++) {
            record = listPtr + static_cast<uint32_t>(i * 68);  // 4029808c addiu t0,t0,68
            uint32_t layerDef =
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(record)->layerDef;  // 4029809c lw v1,0(t0)
            if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(layerDef)->hash ==
                menuHash) {  // 402980a0 lw v0,4(v1)
                break;
            }
        }
    }

    uint32_t packed = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(record)->state;  // 402980ac lw v0,8(t1)
    uint32_t partsCount =
        (packed >> ::manager::kSpriteLayerPartCountShift) & ::manager::kSpriteLayerPartCountMask;  // 402980b0/b4

    uint32_t partSlot = 0;  // 402980f4 daddu v0,zero,zero
    if (partsCount != 0) {  // 402980b8 beq v0,zero
        uint32_t partsArray =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(record)->parts.addr;  // 402980c0 lw a1,4(t1)
        for (uint32_t i = 0; i < partsCount; i++) {
            uint32_t slot = partsArray + i * 28;  // 402980f0 addiu a1,a1,28
            uint32_t partDef =
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(slot)->partsDef;  // 402980d0 lw v1,0(a0)
            if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->hash ==
                partsHash) {      // 402980d4 lw v0,4(v1)
                partSlot = slot;  // 40298054 daddu v0,a1,zero
                break;
            }
        }
    }

    uint32_t partDef = 0;                                         // 402980fc daddu v1,zero,zero
    if (partSlot != 0) {                                          // 402980f8 beq v0,zero
        partDef = *::kernel::ps2mem::ps2ptr<uint32_t>(partSlot);  // 40298100 lw v1,0(v0)
    }

    reinterpret_cast<int&>(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(partDef)->value) =
        value;  // 40298108 sw a3,12(v1)
}

// Exact port of SpriteMenuSetCheckBoxByHash (RETAIL MANAGER 0x40298E88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EE28 -- 0x44-byte layers, part count in layer+8 bits 4..13
// UPGRADED: mods -- SpriteMenuSetCheckBoxByHash is hookable
inline int32_t SpriteMenuSetCheckBoxByHash(uint8_t* obj, uint32_t outerHash, uint32_t innerHash, int32_t value) {
    AOM_MOD_HOOK(SpriteMenuSetCheckBoxByHash, obj, outerHash, innerHash, value);
    namespace pm = ::kernel::ps2mem;
    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(o)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    uint32_t layer = 0;
    const int32_t layerCount = cls->layerCount;
    if (layerCount > 0) {
        const uint32_t layers = cls->layers.addr;
        layer = layers;
        if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layers)->layerDef)
                ->hash != outerHash) {
            for (int32_t i = 1; i < layerCount; ++i) {
                layer = layers + static_cast<uint32_t>(i) * 68u;  // an exhausted scan leaves the last layer
                if (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayerDef>(
                        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->layerDef)
                        ->hash == outerHash)
                    break;
            }
        }
    }
    const int32_t parts = static_cast<int32_t>(
        (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask);
    for (int32_t i = 0; i < parts; ++i) {
        const uint32_t rec = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(
                                 ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.addr +
                                 static_cast<uint32_t>(i) * 28u)
                                 ->partsDef;
        ::manager::SpriteMenuPartsDef* const def = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
        if (def->hash == innerHash) {
            if (static_cast<uint32_t>(value) < 2u)
                def->value = static_cast<uint32_t>(value);
            return i;
        }
    }
    return -1;
}

// Exact port of setVertexPos (RETAIL MANAGER 0x40229370)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40226530 -- scale at +0x40/+0x44
// UPGRADED: mods -- setVertexPos is hookable
inline uint32_t setVertexPos(float scaleX, float scaleY, float* vertices, const float* rectData, int32_t alignMode) {
    AOM_MOD_HOOK(setVertexPos, scaleX, scaleY, vertices, rectData, alignMode);
    float centerX = rectData[12];  // +0x30
    float centerY = rectData[13];  // +0x34
    float width = rectData[16];    // +0x40
    float height = rectData[17];   // +0x44

    // Calculate rectangle bounds based on alignment mode
    switch (alignMode) {
    case kSpriteAlignLeft:  // 0x40076580
        vertices[0] = centerX;
        vertices[1] = centerY - scaleY * height * 0.5f;
        vertices[2] = centerX + scaleX * width;
        vertices[3] = centerY + scaleY * height * 0.5f;
        break;

    case kSpriteAlignCenter:  // 0x400765d0
        vertices[0] = centerX - scaleX * width * 0.5f;
        vertices[1] = centerY - scaleY * height * 0.5f;
        vertices[2] = centerX + scaleX * width * 0.5f;
        vertices[3] = centerY + scaleY * height * 0.5f;
        break;

    case kSpriteAlignRight:  // 0x40076638
        vertices[0] = centerX - scaleX * width;
        vertices[1] = centerY - scaleY * height * 0.5f;
        vertices[2] = centerX;
        vertices[3] = centerY + scaleY * height * 0.5f;
        break;
        // no default: 40076564 / 40076578 jump straight to the cull tail with out[] untouched.
    }

    // Screen bounds culling — 0x40076688
    int32_t halfWi = ::kernel::getDrawScreenWidth() >> 1;   // s1  (402294d4 sra s1,v0,1)
    int32_t halfHi = ::kernel::getDrawScreenHeight() >> 1;  // v1
    float negHalfW = static_cast<float>(-halfWi);
    float halfW = static_cast<float>(halfWi);
    float negHalfH = static_cast<float>(-halfHi);
    float halfH = static_cast<float>(halfHi);

    // Both corners must be outside the same edge (c.olt.s = ordered, so NaN never culls).
    if (vertices[0] < negHalfW && vertices[2] < negHalfW) {
        return 1;  // 400766a8..400766bc — entirely left of the screen
    }
    if (halfW < vertices[0] && halfW < vertices[2]) {
        return 1;  // 400766cc..400766e0 — entirely right of the screen
    }
    if (vertices[1] < negHalfH && vertices[3] < negHalfH) {
        return 1;  // 400766f8..4007670c — entirely above the screen
    }
    if (halfH < vertices[1] && halfH < vertices[3]) {
        return 1;  // 4007671c..40076738 — entirely below the screen
    }

    return 0;  // 40076740 / 40076724 v0 = 0 — keep
}

// Exact port of spriteDeleteObject (PREVIEW MANAGER 0x40227320)
// UPGRADED: mods -- spriteDeleteObject is hookable
inline void spriteDeleteObject(void* sprite) {
    AOM_MOD_HOOK(spriteDeleteObject, sprite);
    ::kernel::iosFree(sprite);  // 4007732C j 0x40003b38
}

// Exact port of GetSpriteClass (PREVIEW MANAGER 0x4028F870)
// UPGRADED: mods -- GetSpriteClass is hookable
inline ::manager::SpriteClass* GetSpriteClass(void* obj) {
    AOM_MOD_HOOK(GetSpriteClass, obj);
    uintptr_t self = reinterpret_cast<uintptr_t>(obj);
    uintptr_t typeAddr = self + 8;
    uint8_t type = *::kernel::ps2mem::ps2ptr<uint8_t>(typeAddr);
    if (type == 14) {
        return &reinterpret_cast<::manager::ScriptSpriteObj*>(self)->sprite90;
    }
    return nullptr;
}

// Exact port of FlushSpriteObj (RETAIL MANAGER 0x40299B68)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F890 -- render block +0x4C / +0x50 (preview +0x44 / +0x48)
// UPGRADED: mods -- FlushSpriteObj is hookable
// The render block is obj+0x90 for type 14, else 0: a non-sprite writes through PS2 low RAM.
inline int32_t FlushSpriteObj(void* obj) {
    AOM_MOD_HOOK(FlushSpriteObj, obj);
    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::SpriteClass* const rbObj =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteObj>(o)->sprite90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(0u);
    rbObj->visible = 0;
    if (rbObj->flushed == 0)
        rbObj->flushed = 1;
    return 0;
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
#include "sprite_draw_uv_st.h"
#include "../tex/tex_object.h"
#include "../tex/tex_trans.h"
#include "../tex/tex_scale_clut.h"

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
