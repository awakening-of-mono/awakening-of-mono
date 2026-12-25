#pragma once

#include <cstdint>
#include "../../kernel/math/ios_vector.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp (sub-64KB PS2 shadow)
#include "sprite_menu_class_struct.h"
#include "sprite_menu_layer_struct.h"

// Exact port of retailSpriteMenuInit (RETAIL MANAGER 0x40294498), unnamed FUN_4028b588
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028B588 -- the 0x44-byte layer; fade types pick +0xC/+0x1C/+0x20
// UPGRADED: mods -- retailSpriteMenuInit is hookable
// Starts a layer fade: state 1 (in) sets the target from the type, state 4 (out) the off-screen value.
extern "C" inline void retailSpriteMenuInit(void* param1, std::uint32_t fadeId) {
    AOM_MOD_HOOK(retailSpriteMenuInit, param1, fadeId);
    std::uint8_t* const p = static_cast<std::uint8_t*>(param1);
    ::manager::SpriteMenuLayer* const layer = static_cast<::manager::SpriteMenuLayer*>(param1);
    const std::uint32_t mode = layer->state & ::manager::kSpriteLayerStateMask;
    const std::int32_t id = static_cast<std::int32_t>(fadeId);

    if (mode == ::manager::kSpriteLayerFadeInRequest) {
        if (fadeId < 5u) {
            if (id == 0)
                layer->fadeTarget = 1.0f;
            else
                layer->fadeTarget = 0.0f;
        }
    } else if (mode == ::manager::kSpriteLayerFadeOutRequest) {
        if (fadeId < 5u) {
            switch (id) {
            case 0:
                layer->fadeTarget = 0.0f;
                break;
            case 1:
                layer->fadeTarget = static_cast<float>(-::kernel::getDrawScreenHeight());
                break;
            case 2:
                layer->fadeTarget = static_cast<float>(-::kernel::getDrawScreenWidth());
                break;
            case 3:
                layer->fadeTarget = static_cast<float>(::kernel::getDrawScreenWidth());
                break;
            default:
                layer->fadeTarget = static_cast<float>(::kernel::getDrawScreenHeight());
                break;
            }
        }
    }

    // The layer record; its +0x10 is the fade time, +0x14 the start delay.
    const ::manager::SpriteMenuLayerDef* const rec =
        ::kernel::ps2mem::ps2ptr<const ::manager::SpriteMenuLayerDef>(layer->layerDef);
    const float time = rec->fadeTime;

    std::int32_t off;
    if (id == 2 || id == 3)
        off = 0x1c;
    else if (id == 1 || id == 4)
        off = 0x20;
    else
        off = 0x0c;

    const float target = *reinterpret_cast<float*>(p + off);
    const float cur = layer->fadeTarget;
    if (time <= 0.0f)
        layer->fadeSpeed = ::vu0::ps2_fmul(::vu0::ps2_fsub(cur, target), 5.0f);
    else
        layer->fadeSpeed = ::vu0::ps2_div(::vu0::ps2_fsub(cur, target), time);
    layer->fadeDelay = rec->fadeDelay;
}

namespace manager {

// Exact port of SpriteMenuGetPartsParamByHash (RETAIL MANAGER 0x40297A70)
// UPGRADED: mods -- SpriteMenuGetPartsParamByHash is hookable
inline void* SpriteMenuGetPartsParamByHash(std::uint8_t* menu, std::uint32_t layerHash, std::uint32_t partsHash) {
    AOM_MOD_HOOK(SpriteMenuGetPartsParamByHash, menu, layerHash, partsHash);
    const ::manager::SpriteMenuClass* base =
        (reinterpret_cast<const ::kernel::IsysObj*>(menu)->type == ::kernel::kScriptSpriteMenuObj)
            ? &reinterpret_cast<const ::manager::ScriptSpriteMenuObj*>(menu)->spriteMenu90
            : ::kernel::ps2mem::ps2lowp<const ::manager::SpriteMenuClass>(0);

    const std::int32_t layerCount =  // 40297a90 lw a0,4(a3)
        base->layerCount;
    const std::uint8_t* rec =  // 40297a9c daddu t0,zero,zero
        ::kernel::ps2mem::ps2lowp<const std::uint8_t>(0);

    if (layerCount > 0) {  // 40297a98 blez a0,0x40297ae4
        const std::uint8_t* const arr =
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(  // 40297aa0 lw t0,0(a3)
                base->layers.addr));
        rec = arr;  // 40297ab0 daddu a3,t0,zero (t0 = arr)

        std::uint32_t key =
            reinterpret_cast<const ::manager::SpriteMenuLayerDef*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(arr)->layerDef))
                ->hash;

        if (key != layerHash) {
            std::int32_t i = 0;  // t1
            for (;;) {
                ++i;  // 40297ac0 addiu t1,t1,1
                      // 40297ac4 addiu a3,a3,68
                if (i >= layerCount)
                    break;                                   // 40297ac8/acc slt + beq -> 0x40297ae4
                const std::uint8_t* const p = arr + 68 * i;  // 40297ad0 addiu a0,a0,68
                key = reinterpret_cast<const ::manager::SpriteMenuLayerDef*>(
                          static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(p)->layerDef))
                          ->hash;  // 40297ad4/ad8
                rec = p;           // 40297ae0 daddu t0,a0,zero (delay slot,
                                   //   runs whether or not the bne is taken)
                if (key == layerHash)
                    break;  // 40297adc bne v0,a1,0x40297ac0
            }
        }
    }

    const std::int32_t partsCount = static_cast<std::int32_t>(
        (reinterpret_cast<const ::manager::SpriteMenuLayer*>(rec)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask);
    if (partsCount == 0)
        return nullptr;  // 40297af0 beq v0,zero,0x40297b2c

    std::uint8_t* elem = reinterpret_cast<std::uint8_t*>(  // 40297af8 lw a1,4(t0)
        static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(rec)->parts.addr));

    std::int32_t j = 0;  // 40297af4 daddu a3,zero,zero
    for (;;) {
        const std::uint32_t key =
            reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(elem)->partsDef))
                ->hash;
        if (key == partsHash)
            return elem;  // 40297b10 beq v0,a2,0x40297a88
                          // 40297a8c daddu v0,a1,zero
        ++j;              // 40297b18 addiu a3,a3,1
        if (j >= partsCount)
            break;   // 40297b1c/b24 slt + bne
        elem += 28;  // 40297b28 addiu a1,a1,28 (delay slot)
    }
    return nullptr;  // 40297b2c/b30 jr ra; daddu v0,zero,zero
}

// Exact port of SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck (RETAIL MANAGER 0x40298240)
// UPGRADED: mods -- SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck is hookable
// RETAIL MANAGER
// 0x40298240..0x40298378, 79 instructions.  RETAIL ANCHOR, same image and base as above.
inline void SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(std::uint8_t* menu, const char* layerName,
                                                                 const char* partsName, std::int32_t value) {
    AOM_MOD_HOOK(SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck, menu, layerName, partsName, value);
    const ::manager::SpriteMenuClass* header =
        (reinterpret_cast<const ::kernel::IsysObj*>(menu)->type == ::kernel::kScriptSpriteMenuObj)
            ? &reinterpret_cast<const ::manager::ScriptSpriteMenuObj*>(menu)->spriteMenu90
            : ::kernel::ps2mem::ps2lowp<const ::manager::SpriteMenuClass>(0);

    const std::uint32_t layerHash = ::kernel::MakeStrHashValue(layerName);  // 40298280 jal
    const std::uint32_t partsHash = ::kernel::MakeStrHashValue(partsName);  // 4029828c jal

    const std::int32_t layerCount =  // 40298298 lw a0,4(s3)
        header->layerCount;

    const std::uint8_t* layer =  // 40298254 daddu s1,zero,zero
        ::kernel::ps2mem::ps2lowp<const std::uint8_t>(0);

    if (layerCount > 0) {  // 402982a4 blez a0,0x402982f4
        const std::uint8_t* const arr =
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(  // 402982ac lw s1,0(s3)
                header->layers.addr));
        layer = arr;

        std::uint32_t key =
            reinterpret_cast<const ::manager::SpriteMenuLayerDef*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(arr)->layerDef))
                ->hash;

        if (key != layerHash) {
            std::int32_t i = 0;  // a2
            for (;;) {
                ++i;  // 402982d0 addiu a2,a2,1
                      // 402982d4 addiu a1,a1,68
                if (i >= layerCount)
                    break;                                   // 402982d8/dc slt + beq -> 0x402982f4
                const std::uint8_t* const p = arr + 68 * i;  // 402982e0 addiu a0,a0,68
                key = reinterpret_cast<const ::manager::SpriteMenuLayerDef*>(
                          static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuLayer*>(p)->layerDef))
                          ->hash;  // 402982e4/e8
                layer = p;         // 402982f0 daddu s1,a0,zero (delay slot)
                if (key == layerHash)
                    break;  // 402982ec bne v0,s2,0x402982d0
            }
        }
    }

    // 402982f4/f8 lw v0,8(s1); srl 4; 402982fc andi 0x3ff
    const std::int32_t partsCount = static_cast<std::int32_t>(
        (reinterpret_cast<const ::manager::SpriteMenuLayer*>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
        ::manager::kSpriteLayerPartCountMask);

    const std::uint8_t* parts = nullptr;

    if (partsCount != 0) {  // 40298300 beq a0,zero,0x4029834c
        const std::uint8_t* const arr =
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(  // 40298308 lw a3,4(s1)
                reinterpret_cast<const ::manager::SpriteMenuLayer*>(layer)->parts.addr));
        parts = arr;

        std::uint32_t key =
            reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(arr)->partsDef))
                ->hash;

        if (key != partsHash) {
            std::int32_t j = 0;  // a2
            for (;;) {
                ++j;  // 40298328 addiu a2,a2,1
                      // 4029832c addiu a1,a1,28
                if (j >= partsCount)
                    break;                                   // 40298330/34 slt + beq -> 0x4029834c
                const std::uint8_t* const p = arr + 28 * j;  // 40298338 addiu a0,a0,28
                key = reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(
                          static_cast<std::uintptr_t>(
                              reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(p)->partsDef))
                          ->hash;  // 4029833c/40
                parts = p;         // 40298348 daddu a3,a0,zero (delay slot)
                if (key == partsHash)
                    break;  // 40298344 bne v0,t1,0x40298328
            }
        }
    }

    // Both branches are likely and their delay slots are nullified when not taken, so a null
    // record and a null definition each stop the chain.
    std::uint32_t def = 0;  // 402982a8 daddu t2,zero,zero
    if (parts != nullptr) {
        def = reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(parts)->partsDef;
    }
    if (def != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(
            static_cast<std::uint32_t>(static_cast<std::uintptr_t>(def)))
            ->value = static_cast<std::uint32_t>(value);
    }
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
