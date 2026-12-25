#pragma once
#include "scr_functions_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../ui/scr_sprite_param_struct.h"

// GLOBAL scope so this is ::manager:: and not gamecore::manager::. GetCharacterClass is MANAGER
// 0x402419e0 (reached as `jal 0x400419e0`) and it READS a0 -- there is no no-arg form.

namespace manager {
// MANAGER initScriptSpriteObj (preview 0x4027EAA8).
inline void* initScriptSpriteObj(void* param1, uint8_t* param2, uint32_t param3, uint32_t param4, uint32_t param5,
                                 uint32_t param6);
}

namespace gamecore {

// Forward declaration for player bound damage
extern "C" {
float player_GetBoundDamageLevel(uint32_t obj);
}

// Exact port of nico_SendPlayerFallDownDamageMail (RETAIL GAMECORE 0x40112488)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401114C8 -- character class offsets
// UPGRADED: mods -- nico_SendPlayerFallDownDamageMail is hookable
inline void nico_SendPlayerFallDownDamageMail(uint32_t playerObj) {
    AOM_MOD_HOOK(nico_SendPlayerFallDownDamageMail, playerObj);
    ::manager::CharacterClass* const playerClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    const float fallDamageParam = playerClass->fallDownDamage;

    ::manager::SendCharaAttackMsg(fallDamageParam,                                       // f12
                                  static_cast<int32_t>(playerObj),                       // a0
                                  static_cast<int32_t>(playerObj),                       // a1
                                  ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(  // a2
                                      static_cast<std::uint32_t>(cell::manager::InitialGeometryPointer)),
                                  ::manager::kDamageWeaponFall);  // a3
}

// Exact port of nico_SendSuicideMail (PREVIEW GAMECORE 0x40111498)
// tail call
// UPGRADED: mods -- nico_SendSuicideMail is hookable
inline void nico_SendSuicideMail(uint32_t charaObj) {
    AOM_MOD_HOOK(nico_SendSuicideMail, charaObj);
    ::manager::SendCharaAttackMsg(65535.0f,                                              // f12, 0x477FFF00
                                  static_cast<int32_t>(charaObj),                        // a0
                                  static_cast<int32_t>(charaObj),                        // a1, 401114b4
                                  ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(  // a2 = InitialGeometryPointer
                                      static_cast<std::uint32_t>(cell::manager::InitialGeometryPointer)),
                                  ::manager::kDamageWeaponFall);  // a3, 401114bc
}

// Exact port of _SCRStartSpriteAnim (RETAIL GAMECORE 0x401BB2C0)
// UPGRADED: mods -- _SCRStartSpriteAnim is hookable
inline void _SCRStartSpriteAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6) {
    AOM_MOD_HOOK(_SCRStartSpriteAnim, p1, p2, p3, p4, p5, p6);
    void* data = ::kernel::iosMallocAlign(::kernel::rootPtn, 16, 16);
    ::gamecore::ScrSpriteParam* const rec = static_cast<::gamecore::ScrSpriteParam*>(data);
    rec->doneCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p4));
    rec->runCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p5));
    rec->argCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p6));
    rec->endCallback = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p3));
    ::manager::initScriptSpriteObj(::kernel::ps2mem::ps2ptr<void>(::kernel::rootPtn),  // 0x401BB35C
                                   ::kernel::ps2mem::ps2ptr<uint8_t>(p1),
                                   static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data)), static_cast<uint32_t>(p2),
                                   9u, 0u);
}

// Exact port of ScrSpriteParamEnd (RETAIL GAMECORE 0x401BB448)
inline void _SCRStartSpriteAnim_callback(void* animStruct, int32_t callbackParam) {
    int32_t** structPtr = static_cast<int32_t**>(animStruct);

    if (structPtr[0] != nullptr) {
        *structPtr[0] = 1;
    }

    typedef void (*CallbackFunc)(int32_t);
    CallbackFunc cb = reinterpret_cast<CallbackFunc>(structPtr[3]);
    if (cb != nullptr) {
        cb(callbackParam);
    }
}
}  // namespace gamecore
