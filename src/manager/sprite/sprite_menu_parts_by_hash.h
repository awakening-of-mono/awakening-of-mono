#include "../video/mpeg_id.h"

#include "sprite_menu_ops.h"

// Exact port of SpriteMenuGetPartsParamByHashStr (RETAIL MANAGER 0x40297B38)
// UPGRADED: mods -- SpriteMenuGetPartsParamByHashStr is hookable
// RETAIL MANAGER
// 0x40297B38..0x40297C44, 68 instructions.
inline uint8_t* SpriteMenuGetPartsParamByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName) {
    AOM_MOD_HOOK(SpriteMenuGetPartsParamByHashStr, menuObjPtr, layerName, partsName);
    uint32_t layerHash = kernel::MakeStrHashValue(layerName);  // s1
    uint32_t partsHash = kernel::MakeStrHashValue(partsName);  // t1

    const ::manager::SpriteMenuClass* base =
        (reinterpret_cast<const ::kernel::IsysObj*>(menuObjPtr)->type == ::kernel::kScriptSpriteMenuObj)
            ? &reinterpret_cast<const ::manager::ScriptSpriteMenuObj*>(menuObjPtr)->spriteMenu90
            : ::kernel::ps2mem::ps2lowp<const ::manager::SpriteMenuClass>(0);

    const int32_t layerCount =  // 40297b90 lw a1,4(a0)
        base->layerCount;
    const uint8_t* rec =  // 40297b9c daddu a2,zero,zero
        ::kernel::ps2mem::ps2lowp<const uint8_t>(0);

    if (layerCount > 0) {                                             // 40297b98 blez a1,0x40297be4
        const uint8_t* const arr = reinterpret_cast<const uint8_t*>(  // 40297ba0 lw a2,0(a0)
            static_cast<uintptr_t>(base->layers.addr));
        rec = arr;  // a2 = arr = layer[0]

        uint32_t key = reinterpret_cast<const ::manager::SpriteMenuLayerDef*>(
                           static_cast<uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(arr)->layerDef))
                           ->hash;

        if (key != layerHash) {
            // 40297bb4/b8/bc: t0 = layerCount, a1 = a0 = arr.
            int32_t i = 0;  // a3
            for (;;) {
                ++i;  // 40297bc0 addiu a3,a3,1
                      // 40297bc4 addiu a1,a1,68
                if (i >= layerCount)
                    break;                                                     // 40297bc8/bcc slt + beq -> 0x40297be4
                const uint8_t* const p = arr + 68 * i;                         // 40297bd0 addiu a0,a0,68 (delay)
                key = reinterpret_cast<const ::manager::SpriteMenuLayerDef*>(  // 40297bd4 lw v1,0(a1)
                          static_cast<uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(p)->layerDef))
                          ->hash;  // 40297bd8 lw v0,4(v1)
                rec = p;           // 40297be0 daddu a2,a0,zero -- the
                                   //   `bne` delay slot, so it runs on
                                   //   the matching iteration too
                if (key == layerHash)
                    break;  // 40297bdc bne v0,s1,0x40297bc0
            }
            // Falling out of this loop leaves rec on the LAST layer examined. There is no
            // not-found exit in the binary, and none is invented here.
        }
    }

    const int32_t partsCount = static_cast<int32_t>(
        (reinterpret_cast<const ::manager::SpriteMenuLayer*>(rec)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask);
    if (partsCount == 0) {  // 40297bf0 beq v0,zero,0x40297c2c
        return nullptr;
    }

    uint8_t* elem = reinterpret_cast<uint8_t*>(  // 40297bf8 lw a1,4(a2)
        static_cast<uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(rec)->parts.addr));

    // a0 (40297c00) and a1 track the same element: a0 advances in the 40297c10 delay slot and
    // a1 in the 40297c24 delay slot, so they coincide at every 40297c08 load. One `elem` here.
    int32_t j = 0;  // 40297bf4 daddu a3,zero,zero
    for (;;) {
        const uint32_t key =
            reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(
                static_cast<uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(elem)->partsDef))
                ->hash;
        if (key == partsHash) {  // 40297c10 beq v0,t1,0x40297b88
            return elem;         // 40297b8c daddu v0,a1,zero
        }
        ++j;  // 40297c18 addiu a3,a3,1
        if (j >= partsCount)
            break;   // 40297c1c/c24 slt + bne
        elem += 28;  // 40297c28 addiu a1,a1,28 (delay)
    }
    return nullptr;  // 40297c2c daddu v0,zero,zero
}

// Exact port of SpriteMenuGetPartsDefByHashStr (RETAIL MANAGER 0x40297D20)
// UPGRADED: mods -- SpriteMenuGetPartsDefByHashStr is hookable
inline uint8_t* SpriteMenuGetPartsDefByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName) {
    AOM_MOD_HOOK(SpriteMenuGetPartsDefByHashStr, menuObjPtr, layerName, partsName);
    uint8_t* partsPtr = SpriteMenuGetPartsParamByHashStr(menuObjPtr, layerName, partsName);
    if (partsPtr) {
        // 40297e20 lw v0,0(v1): the raw word is the return value, so a zero def stays null.
        return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(partsPtr)));
    }
    return nullptr;
}

// Exact port of SpriteMenuSetSliderValueByHash (RETAIL MANAGER 0x40298C38)
// UPGRADED: mods -- SpriteMenuSetSliderValueByHash is hookable
inline int SpriteMenuSetSliderValueByHash(int menuObjPtr, int layerHash, int partsHash, int value) {
    AOM_MOD_HOOK(SpriteMenuSetSliderValueByHash, menuObjPtr, layerHash, partsHash, value);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t obj = static_cast<uint32_t>(menuObjPtr);
    // 40298c38..4c: a non-0x21 object searches from page 0; there is no early exit.
    ::manager::SpriteMenuClass* const root = (ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
                                                 ? &ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
                                                 : ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t layerCount = root->layerCount;  // 40298c58
    uint32_t layer = 0;                           // t1
    if (layerCount > 0) {
        layer = root->layers.addr;  // 40298c68, records 0x44 apart
        // A miss leaves the last record examined (the 40298ca8 delay slot); no not-found exit.
        for (int32_t i = 0;
             static_cast<int32_t>(ps2ptr<::manager::SpriteMenuLayerDef>(
                                      ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->layerDef)
                                      ->hash) != layerHash;) {
            if (++i >= layerCount)
                break;
            layer += 0x44u;
        }
    }

    uint32_t parts = 0;  // v0; a miss or an empty layer writes page 0 (40298cf4)
    const uint32_t childCount =
        (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask;  // 40298cac..b4
    if (childCount != 0) {
        uint32_t elem =
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.addr;  // 40298cc0, elements 28 apart
        for (uint32_t j = 0; j < childCount; ++j, elem += 28u) {
            if (static_cast<int32_t>(ps2ptr<::manager::SpriteMenuPartsDef>(
                                         ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(elem)->partsDef)
                                         ->hash) == partsHash) {
                parts = elem;
                break;
            }
        }
    }

    ps2ptr<::manager::SpriteMenuPartsParam>(parts)->sliderValue = static_cast<uint32_t>(value);  // 40298cfc
    return static_cast<int>(parts);
}

// Exact port of free_all_emitter_and_particle_particle_manager (RETAIL MANAGER 0x402C6520)
// UPGRADED: mods -- free_all_emitter_and_particle_particle_manager is hookable
inline void free_all_emitter_and_particle_particle_manager() {
    AOM_MOD_HOOK(free_all_emitter_and_particle_particle_manager);
    // Empty function: jr ra; nop
    // No operations
}

// Exact port of mpegPlayStrNumber (RETAIL MANAGER 0x403231F0):
inline const uint32_t mpegPlayStrNumber[2] = {
    0x00000000,
    0x00000000,
};

#include "../particle/particle_render_loop.h"
