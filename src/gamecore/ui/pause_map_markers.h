#pragma once
#include "../script/walk_table_dispatch_state.h"
#include "map_work_struct.h"
#include "../stage/seamless_stage_env_struct.h"

namespace manager {
inline void spriteDeleteObject(void* sprite);  // sprite/sprite.h
}

namespace gamecore {

// Exact port of drawSingleMapMarker (RETAIL GAMECORE 0x401CECD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016A018 -- map work at the retail offsets; the sprite is drawn, then freed by spriteDeleteObject
// UPGRADED: mods -- drawSingleMapMarker is hookable
inline void drawSingleMapMarker(float* pos, uint8_t* work) {
    AOM_MOD_HOOK(drawSingleMapMarker, pos, work);
    const MapWork* const w = reinterpret_cast<const MapWork*>(work);
    const float scale = w->scaleX;
    const float size = w->zoom;
    const float yTerm = pos[1] * -0x1.126e96p-4f;
    const float x = ::vu0::ps2_div(-pos[0], 600.0f) * scale * 0x1.999998p-4f * size;
    const float y = -(::vu0::ps2_div(-pos[2], 600.0f) * scale * 0x1.999998p-4f + yTerm) * size * 0x1.b6db6cp-1f;
    const int32_t layer = w->drawLayer - 24;
    const uint32_t tex = w->mops[5];
    if (tex == 0)
        return;

    void* const spr = ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                                    reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
    ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, 0x80);
    ::manager::spriteSetScale(spr, size, size);
    ::manager::spriteSetBlendMode(spr, 1, 0, 1);
    ::manager::spriteSetPosition(spr, x, y);
    ::manager::spriteSetRotation(spr, 0.0f);
    ::manager::spriteDrawSprite(spr, w->originScreenX + w->panX, w->originScreenY + w->panY, w->fade, 0xFFFFFFu, 1.0f,
                                1.0f, 0.0f, static_cast<uint32_t>(layer), 0xFFFFFFFFu);
    ::manager::spriteDeleteObject(spr);
}

// Exact port of drawMapMarkers (RETAIL GAMECORE 0x401CF120)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016A468 -- map work at the retail offsets; sprites freed by spriteDeleteObject
// UPGRADED: mods -- drawMapMarkers is hookable
inline void drawMapMarkers(MapWork* work) {
    AOM_MOD_HOOK(drawMapMarkers, work);
    const uintptr_t env = reinterpret_cast<uintptr_t>(getSeamlessStageEnv());
    if (env == 0 || work->drawLayer == -1)
        return;
    const uint32_t player = reinterpret_cast<const SeamlessStageEnv*>(env)->controlObject;
    if (player == 0)
        return;
    const ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(player));
    if (cc == nullptr)
        return;

    float dir[4];
    ::manager::GetCharacterClassControlFrontDirection(dir, cc);
    const float rot = static_cast<float>(::kernel::iosGetATan2fExact(-dir[0], dir[2])) + 0x1.921fb4p+1f;
    const float yTerm = work->originY * -0x1.126e96p-4f;
    const float x = work->originX * work->zoom;
    const float y = (work->originZ + yTerm) * work->zoom;

    for (const uint32_t mop : {3u, 2u}) {
        const int32_t layer = work->drawLayer - 24;
        const uint32_t tex = work->mops[mop];
        if (tex == 0)
            continue;
        void* const spr =
            ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
        ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, 0x80);
        ::manager::spriteSetScale(spr, 1.0f, 1.0f);
        ::manager::spriteSetBlendMode(spr, 1, 0, 1);
        ::manager::spriteSetPosition(spr, x, y);
        ::manager::spriteSetRotation(spr, rot);
        ::manager::spriteDrawSprite(spr, work->originScreenX + work->panX, work->originScreenY + work->panY, work->fade,
                                    0xFFFFFFu, 1.0f, 1.0f, 0.0f, static_cast<uint32_t>(layer), 0xFFFFFFFFu);
        ::manager::spriteDeleteObject(spr);
    }
}

}  // namespace gamecore
