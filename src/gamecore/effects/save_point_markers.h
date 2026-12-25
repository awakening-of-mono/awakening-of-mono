#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ui/map_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../save/save_point_struct.h"

namespace kernel {
inline void iosFree(void* ptr);
}
namespace manager {
inline void* spriteCreateObject(void* allocator, void* texData);
inline void spriteSetColor(void* spriteObj, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
inline void spriteSetScale(void* spriteObj, float scaleX, float scaleY);
inline void spriteSetBlendMode(void* spriteObj, int32_t mode, int32_t srcFactor, int32_t dstFactor);
inline void spriteSetPosition(void* spriteObj, float x, float y);
inline void spriteSetRotation(void* spriteObj, float rotation);
inline void spriteDeleteObject(void* sprite);  // sprite/sprite.h
inline void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                             float angle, uint32_t layerIndex, uint32_t cornerSelector);  // sprite/sprite_draw_sprite.h
}
namespace gamecore {
inline std::int32_t _gameFlagChk(uint32_t id);
inline void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex);
// The DldSysUndefSymbol sentinel word (0x40032F94); storage is the named cell in
// link/link_globals.cpp, reached as gamecore:: because that is where the definition lives.
extern int DldSysUndefSymbol;
}
inline void getPosOnMap(float* pos, float* outX, float* outY);

// Exact port of renderSavePointMarkers (RETAIL GAMECORE 0x401CEEC8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016A210 -- map work at the retail offsets; the sprite is drawn, then freed by spriteDeleteObject
// UPGRADED: mods -- renderSavePointMarkers is hookable
inline void renderSavePointMarkers(const ::gamecore::MapWork* work) {
    AOM_MOD_HOOK(renderSavePointMarkers, work);
    using namespace vu0;

    const uint32_t savePointImport = ::kernel::xff_import::resolveImport("SH_SavePointDEFAULT");
    const uint32_t table =
        (static_cast<uint32_t>(::gamecore::DldSysUndefSymbol) == savePointImport) ? 0u : savePointImport;
    const int32_t count = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(table)->count);
    if (count <= 0)
        return;
    const ::gamecore::SavePoint* entry = ::kernel::ps2mem::ps2ptr<const ::gamecore::SavePoint>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(table)->dataAdrs);

    for (int32_t i = count; i != 0; --i, ++entry) {
        if (entry->showMarker == 0)
            continue;
        if (::gamecore::_gameFlagChk(entry->gameFlag) == 0)
            continue;

        vec4f pos;
        pos.x = -entry->markerPos[0];
        pos.y = entry->markerPos[1];
        pos.z = -entry->markerPos[2];
        pos.w = 1.0f;
        vec4f center = {};
        ::gamecore::YattsukeGetSeamlessAreaCenter(&center.x, static_cast<int32_t>(entry->areaId));
        pos = vadd_xyz(pos, center);

        float mapX = 0.0f;
        float mapY = 0.0f;
        ::getPosOnMap(&pos.x, &mapX, &mapY);

        const float size = work->zoom;
        const float yTerm = pos.y * -0x1.126e96p-4f;
        const float x = mapX * work->scaleX * 0x1.999998p-4f * size;
        const float y = (-mapY * work->scaleZ * 0x1.999998p-4f + yTerm) * size;
        const int32_t layer = work->drawLayer - 24;
        const uint32_t tex = work->mops[1];
        if (tex == 0)
            continue;

        void* const spr =
            ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
        ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, 0x80);
        ::manager::spriteSetScale(spr, size, size);
        ::manager::spriteSetBlendMode(spr, 1, 0, 1);
        ::manager::spriteSetPosition(spr, x, y);
        ::manager::spriteSetRotation(spr, 0.0f);
        ::manager::spriteDrawSprite(spr, work->originScreenX + work->panX, work->originScreenY + work->panY, work->fade,
                                    0xFFFFFFu, 1.0f, 1.0f, 0.0f, static_cast<uint32_t>(layer), 0xFFFFFFFFu);
        ::manager::spriteDeleteObject(spr);
    }
}
