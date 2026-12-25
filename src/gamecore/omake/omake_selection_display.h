#pragma once

#include "../gamestat/game_flags.h"
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/sprite/sprite.h"        // manager::Sprite
#include "../../manager/sprite/sprite_class_struct.h"
#include "../player/weapon_sprite_status_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../player/weapon_list_struct.h"
#include "../../manager/sprite/sprite_struct.h"
#include "../../manager/sprite/script_sprite_rec_struct.h"

namespace gamecore {

extern "C" uint32_t SH_WeaponListDEFAULT[8];        // GAMECORE runtime-linked weapon-list import
extern uint32_t (&gWeaponSpriteStatus)[0x120 / 4];  // .bss+0x1B590, link_globals.cpp
inline void updateWeaponSpriteEffect(void* entity, int32_t index, uint32_t field5c);  // 0x401A9978, below

// Forward declaration for omake save function

void playerWeaponChangeIconMax();  // GAMECORE 0x401711D0

// Exact port of updateWeaponSpriteEffect (RETAIL GAMECORE 0x401BE3C0), unnamed FUN_401a9978
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A9978 -- the scale is clamped to [0.5, 1.0] while it grows or shrinks and set to the bound when the fade ends
// UPGRADED: mods -- updateWeaponSpriteEffect is hookable
inline void updateWeaponSpriteEffect(void* entityRaw, int32_t index, uint32_t field5c) {
    AOM_MOD_HOOK(updateWeaponSpriteEffect, entityRaw, index, field5c);
    ::manager::Sprite* const entity =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entityRaw)));
    ::manager::Sprite& spr = *entity;
    ::gamecore::WeaponSpriteStatus* const rec =
        reinterpret_cast<::gamecore::WeaponSpriteStatus*>(gWeaponSpriteStatus) + index;
    int32_t& state = rec->state;
    float& scale = rec->scale;
    float& colour = rec->colour;
    float& fade = rec->fade;
    const float floor = omakeSelectionFadeFloor();
    const float step = gcGlobal()->gameDelta * 3.0f;
    const float px = rec->posX;
    const float py = rec->posY;

    if (state == 1) {
        scale = scale + step * 0.5f;
        if (1.0f < scale)
            scale = 1.0f;
        colour = colour + step * 128.0f;
        const int32_t c = static_cast<int32_t>(colour);
        fade = fade + step;
        if (1.0f <= fade) {
            scale = 1.0f;
            state = 2;  // jal delay slot
            playerWeaponChangeIconMax();
        } else {
            // 401a9af8
            spr.scaleY = scale;
            spr.blue = static_cast<uint8_t>(c);
            spr.alpha = 128;
            spr.fade = fade;
            spr.posX = px;
            spr.posY = py;
            spr.scaleX = scale;
            spr.red = static_cast<uint8_t>(c);
            spr.green = static_cast<uint8_t>(c);
            spr.priority = static_cast<uint8_t>(field5c);
        }
    } else if (state == 3) {
        scale = scale - step * 0.5f;
        if (scale < 0.5f)
            scale = 0.5f;
        colour = colour - step * 128.0f;
        const int32_t c = static_cast<int32_t>(colour);
        fade = fade - step;
        if (fade <= floor) {
            scale = 0.5f;
            state = 0;
        } else {
            // 401a9af8
            spr.scaleY = scale;
            spr.blue = static_cast<uint8_t>(c);
            spr.alpha = 128;
            spr.fade = fade;
            spr.posX = px;
            spr.posY = py;
            spr.scaleX = scale;
            spr.red = static_cast<uint8_t>(c);
            spr.green = static_cast<uint8_t>(c);
            spr.priority = static_cast<uint8_t>(field5c);
        }
    }

    if (state == 2) {  // 401a9b34
        spr.priority = static_cast<uint8_t>(field5c);
        spr.posX = px;
        spr.posY = py;
        spr.alpha = 128;
        spr.fade = 1.0f;
        spr.scaleX = 1.0f;
        spr.scaleY = 1.0f;
        spr.red = 128;
        spr.green = 128;
        spr.blue = 128;
    } else if (state == 0) {  // 401a9b70
        spr.priority = static_cast<uint8_t>(field5c);
        spr.posX = px;
        spr.posY = py;
        spr.scaleY = 0.5f;
        spr.alpha = 128;
        spr.fade = floor;
        spr.scaleX = 0.5f;
        spr.red = 0;
        spr.green = 0;
        spr.blue = 0;
    }
}

// Exact port of omakeUpdateSelectionDisplay (RETAIL GAMECORE 0x401BE640), unnamed FUN_401a9bd8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A9BD8 -- clears each part's fade (+0x08, preview +0x64) and sets the first part's fade to 1.0
// UPGRADED: mods -- omakeUpdateSelectionDisplay is hookable
// selectionObj is the weapon-select sprite class {parts, count}.  The weapon table is
// SH_WeaponListDEFAULT[4] (stride 0x1C: +4 the omake flag id, +0x24 a packed ref to the icon).
inline void omakeUpdateSelectionDisplay(int* selectionObj) {
    AOM_MOD_HOOK(omakeUpdateSelectionDisplay, selectionObj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t cls = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(selectionObj));
    // The import is host storage (link_globals.cpp), so &sym is a host address; the sentinel
    // test is kept, and the unresolved arm reads PS2 address 16 as the binary does.
    const bool unlinked = static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol)) ==
                          reinterpret_cast<uintptr_t>(&SH_WeaponListDEFAULT[0]);
    const int32_t sel1 = weaponSpritePrevSel() + 1;
    const uint32_t table = unlinked ? *ps2ptr<uint32_t>(16u) : SH_WeaponListDEFAULT[4];

    for (int32_t i = 0; i < ps2ptr<const ::manager::SpriteClass>(cls)->partCount; ++i) {
        const uint32_t part = *ps2ptr<uint32_t>(*ps2ptr<uint32_t>(cls) + static_cast<uint32_t>(i) * 4u);
        reinterpret_cast<uint32_t&>(ps2ptr<::manager::Sprite>(part)->fade) = 0;
    }
    ps2ptr<::manager::Sprite>(*ps2ptr<uint32_t>(*ps2ptr<uint32_t>(cls)))->fade = 1.0f;  // even with no parts
    if (static_cast<uint32_t>(sel1 - 1) >= 9u)
        return;

    int32_t next = sel1;
    for (;;) {
        ++next;
        if (!(next < 10))
            next = 1;
        if (next == sel1)
            break;
        if (_omakeSelectFlagChk(
                static_cast<int32_t>(ps2ptr<WeaponList>(table + static_cast<uint32_t>(next) * 28u)->ownedFlagId)) != 0)
            break;
    }
    if (next == sel1)
        next = -1;  // movz

    int32_t prev = sel1;
    for (;;) {
        --prev;
        if (!(0 < prev))
            prev = 9;
        if (prev == sel1 || prev == next) {
            prev = -1;
            break;
        }
        if (_omakeSelectFlagChk(
                static_cast<int32_t>(ps2ptr<WeaponList>(table + static_cast<uint32_t>(prev) * 28u)->ownedFlagId)) != 0)
            break;
    }

    uint32_t ref = table + static_cast<uint32_t>(sizeof(WeaponList) + offsetof(WeaponList, iconRef));
    for (int32_t slot = 1; slot < 10; ++slot, ref += 28u) {
        const uint32_t word = *ps2ptr<uint32_t>(ref);
        const uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t target = (back != 0) ? *ps2ptr<uint32_t>(ref - back) : 0u;
        uint32_t element = 0;
        if (target != 0 && target != static_cast<uint32_t>(DldSysUndefSymbol)) {
            element = ps2ptr<::kernel::SheetHeader>(target)->dataAdrs +
                      ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                          ps2ptr<::kernel::SheetHeader>(target)->type->recordSize;
        }
        void* const icon = ::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(ps2ptr<::manager::SpriteTexDef>(element)->sprite));
        // a2 and f12 (min(1.0, gcGlobalVar+0x178 - status+0x1C)) are set at every call site and never
        // read by updateWeaponSpriteEffect.
        uint32_t layer;
        if (slot == sel1) {
            layer = 3;
        } else if (slot == prev || slot == next) {
            layer = (slot != weaponSpriteCurSel()) ? 1u : 2u;  // movn
        } else {
            layer = 1;
        }
        updateWeaponSpriteEffect(icon, slot - 1, layer);
    }
}

}  // namespace gamecore

#include "omake_menu.h"
// === end transitional wrapper ===
