#pragma once
#include <cstdint>
#include <vector>
#include "map_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../boss/boss_status_struct.h"
#include "tree_layout_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"
#include "../../manager/lighting/world_layout_struct.h"

namespace kernel {
extern void* iosMallocAlign(int32_t partition, std::size_t size, std::size_t alignment);
extern void iosFree(void* ptr);
}

namespace manager {
// The three calls at the tail of updateMinimapCollectionUI are R_MIPS_26 imports on
// 'texAnimationOne' (sect=0): an offset in MANAGER's space, not a KERNEL address.
float texAnimationOne(int32_t, float, float);  // manager/tex/tex_animation_one.h
// spriteSetColor: the four stores are `sb`, so the colour components are BYTES.
void spriteSetColor(void* spriteObj, std::uint8_t r, std::uint8_t g, std::uint8_t b,
                    std::uint8_t a);           // manager/sprite/sprite_object.h
inline void spriteDeleteObject(void* sprite);  // sprite/sprite.h
inline void spriteSetTextureCoordinateST(void* spriteObj, float s0, float t0, float width, float height);
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct);  // sprite/sprite_menu_ops.h
}

extern void renderSavePointMarkers(const ::gamecore::MapWork* work);

namespace gamecore {
struct MapWork;
}
inline void animateSplinePath(::gamecore::MapWork* obj, int32_t flag, float param_x, float param_y, float scale_z,
                              float param_w);

namespace gamecore {

extern int bossStatGetActiveBoss();

extern int DldSysUndefSymbol;
extern uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT

// Exact port of drawWorldFruitMarkers (RETAIL GAMECORE 0x401CE900)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40169C68 -- 0x9C-byte layout records, 16-byte fruit records offset by +0xC/+0xE, retail map work fields, spriteDeleteObject
// UPGRADED: mods -- drawWorldFruitMarkers is hookable
inline void drawWorldFruitMarkers(MapWork* work) {
    AOM_MOD_HOOK(drawWorldFruitMarkers, work);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    uint32_t layout = static_cast<uint32_t>(getWorldLayoutHead());
    if (layout == 0)
        return;
    const int32_t nLayouts = static_cast<int32_t>(stagemanager_getNbWorldLayoutDatas());
    int32_t areaId = 0;
    for (int32_t left = nLayouts - 1; left != -1;
         --left, layout += static_cast<uint32_t>(sizeof(::manager::WorldLayout)), ++areaId) {
        const uint32_t cell = layout + static_cast<uint32_t>(offsetof(::manager::WorldLayout, treeLayoutRef));
        const ::kernel::ps2mem::BackRef<void> link = *ps2ptr<::kernel::ps2mem::BackRef<void>>(cell);
        const uint32_t owner = link.back() != 0 ? *ps2ptr<uint32_t>(cell - link.back()) : 0u;
        uint32_t fruit = 0;
        if (owner != 0 && owner != undef)
            fruit = ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs +
                    link.index() * ps2ptr<::kernel::SheetHeader>(owner)->type->recordSize;
        if (fruit == 0)
            continue;
        const int32_t nFruits =
            (owner == 0 || owner == undef) ? 0 : static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(owner)->count);

        const uint32_t cell2 = fruit + static_cast<uint32_t>(offsetof(TreeLayout, markerTex));
        const ::kernel::ps2mem::BackRef<void> link2 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(cell2);
        const uint32_t owner2 = link2.back() != 0 ? *ps2ptr<uint32_t>(cell2 - link2.back()) : 0u;
        uint32_t texRec = 0;
        if (owner2 != 0 && owner2 != undef)
            texRec = ps2ptr<::kernel::SheetHeader>(owner2)->dataAdrs +
                     link2.index() * ps2ptr<::kernel::SheetHeader>(owner2)->type->recordSize;
        const uint32_t tex = ps2ptr<::manager::TexListDef>(texRec)->texture;

        alignas(16) float center[4];
        stagemanager_getCenterFromAreaId(center, areaId);

        for (int32_t i = nFruits - 1; i != -1; --i, fruit += static_cast<uint32_t>(sizeof(TreeLayout))) {
            const uint8_t* const rec = ps2ptr<uint8_t>(fruit);
            if (nico_checkTreeAllFruitsAlreadyTaken(reinterpret_cast<const TreeLayout*>(rec)->treeId))
                continue;
            const float px = -(center[0] - static_cast<float>(reinterpret_cast<const TreeLayout*>(rec)->posX) -
                               static_cast<float>(reinterpret_cast<const TreeLayout*>(rec)->offsetX));
            const float pz = -(center[2] - static_cast<float>(reinterpret_cast<const TreeLayout*>(rec)->posZ) -
                               static_cast<float>(reinterpret_cast<const TreeLayout*>(rec)->offsetZ));
            const float scale = work->scaleX;
            const float size = work->zoom;
            const float yTerm = 0.0f * -0x1.126e96p-4f;
            const float x = ::vu0::ps2_div(px, 600.0f) * scale * 0x1.999998p-4f * size;
            const float y = -(::vu0::ps2_div(pz, 600.0f) * scale * 0x1.999998p-4f + yTerm) * size * 0x1.b6db6cp-1f;
            const int32_t layer = work->drawLayer - 24;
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
            ::manager::spriteDrawSprite(spr, work->originScreenX + work->panX, work->originScreenY + work->panY,
                                        work->fade, 0xFFFFFFu, 1.0f, 1.0f, 0.0f, static_cast<uint32_t>(layer),
                                        0xFFFFFFFFu);
            ::manager::spriteDeleteObject(spr);
        }
    }
}

// Exact port of drawBossStatusMarkers (RETAIL GAMECORE 0x401CF388)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016A6D0 -- 0xEC-byte boss rows, 0x44-byte layers at cls+0, each part set into a frame sprite by SpriteMenuSetSpriteObjectParam before the draw
// UPGRADED: mods -- drawBossStatusMarkers is hookable
inline void drawBossStatusMarkers(const uint8_t* spriteClass, MapWork* work) {
    AOM_MOD_HOOK(drawBossStatusMarkers, spriteClass, work);
    using ::kernel::ps2mem::ps2ptr;
    // The sprite is the binary's frame (sp+0..0x4F); SpriteMenuSetSpriteObjectParam takes it as a
    // 4-byte word, so it is a low-4GB arena block.
    static uint8_t* const sprite = static_cast<uint8_t*>(::kernel::ps2mem::mallocAlign(0, 0x50, 16));

    const uint32_t importBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));
    const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) == importBase) ? 0u : importBase;
    const uint32_t rows = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
    const uint32_t active = static_cast<uint32_t>(bossStatGetActiveBoss());
    const int32_t count = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(table)->count);
    bool booted = false;
    if (active != 0)
        booted = bossStatBootChk() > 0;

    std::vector<int32_t> shown(count > 0 ? static_cast<std::size_t>(count) : 0u);
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t row = rows + static_cast<uint32_t>(i) * sizeof(BossStatus);
        shown[i] = (booted && active == row) ? 0 : (_gameFlagChk(ps2ptr<BossStatus>(row)->deadFlag) != 0 ? 1 : 0);
    }

    for (int32_t i = 0; i < count; ++i) {
        if (shown[i] == 0)
            continue;
        const uint32_t layerIdx = static_cast<uint32_t>(ps2ptr<BossStatus>(rows)[i].iconSetNumber);
        const ::manager::SpriteMenuLayer* const layer =
            ps2ptr<::manager::SpriteMenuLayer>(*reinterpret_cast<const uint32_t*>(spriteClass) +
                                               layerIdx * static_cast<uint32_t>(sizeof(::manager::SpriteMenuLayer)));
        for (int32_t j = 0; j < static_cast<int32_t>((layer->state >> ::manager::kSpriteLayerPartCountShift) &
                                                     ::manager::kSpriteLayerPartCountMask);
             ++j) {
            const uint32_t entry =
                layer->parts.addr +
                static_cast<uint32_t>(j) * static_cast<uint32_t>(sizeof(::manager::SpriteMenuPartsParam));
            const uint32_t partsDef = *ps2ptr<uint32_t>(entry);
            ::manager::SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sprite)),
                                                      static_cast<int32_t>(entry));
            const float zoom = work->zoom;
            const float yTerm = work->originY * -0x1.126e96p-4f;
            ::manager::spriteDrawSprite(sprite, ::vu0::ps2_div(work->panX, zoom) - work->originX,
                                        ::vu0::ps2_div(work->panY, zoom) - (work->originZ + yTerm), work->fade,
                                        layer->depth, zoom, zoom, layer->angle,
                                        static_cast<uint32_t>(work->drawLayer - 24),
                                        ps2ptr<::manager::SpriteMenuPartsDef>(partsDef)->cornerSelector);
        }
    }
}

extern void drawMapMarkers(MapWork* work);  // ui/pause_map_markers.h

// Exact port of renderCollectionItems (RETAIL GAMECORE 0x401CF5C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016A8F8 -- 0xEC-byte boss rows, retail map work fields, spriteDeleteObject
// UPGRADED: mods -- renderCollectionItems is hookable
inline void renderCollectionItems(const MapWork* work) {
    AOM_MOD_HOOK(renderCollectionItems, work);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t importBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));
    const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) == importBase) ? 0u : importBase;
    const int32_t count = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(table)->count);
    if (count <= 0)
        return;
    uint32_t row = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;

    for (int32_t left = count; left != 0; --left, row += sizeof(BossStatus)) {
        if (_gameFlagChk(ps2ptr<BossStatus>(row)->deadFlag) != 0)
            continue;
        const float px = ps2ptr<BossStatus>(row)->mapPos[0];
        const float py = ps2ptr<BossStatus>(row)->mapPos[1];
        const float pz = ps2ptr<BossStatus>(row)->mapPos[2];
        const float scale = work->scaleX;
        const float size = work->zoom;
        const int32_t layer = work->drawLayer - 24;
        const int32_t icon = ps2ptr<BossStatus>(row)->iconSetNumber - 1;
        const uint32_t tex = work->mops[4];
        const int32_t iconRow = icon / 4;
        const float rowF = static_cast<float>(iconRow);
        const float colF = static_cast<float>(icon - iconRow * 4);
        const float yTerm = py * -0x1.126e96p-4f;
        const float x = ::vu0::ps2_div(px, 600.0f) * scale * 0x1.999998p-4f * size;
        const float y = -(::vu0::ps2_div(pz, 600.0f) * scale * 0x1.999998p-4f + yTerm) * size * 0x1.b6db6cp-1f;
        if (tex == 0)
            continue;

        void* const spr =
            ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
        ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, 0x80);
        ::manager::spriteSetScale(spr, size * 0.25f, size * 0.25f);
        ::manager::spriteSetBlendMode(spr, 1, 0, 1);
        ::manager::spriteSetTextureCoordinateST(spr, colF * 0.25f + 0x1.47ae14p-7f, rowF * 0.25f + 0x1.47ae14p-7f,
                                                0x1.d70a3cp-3f, 0x1.d70a3cp-3f);
        ::manager::spriteSetPosition(spr, x, y);
        ::manager::spriteSetRotation(spr, 0.0f);
        ::manager::spriteDrawSprite(spr, work->originScreenX + work->panX, work->originScreenY + work->panY, work->fade,
                                    0xFFFFFFu, 1.0f, 1.0f, 0.0f, static_cast<uint32_t>(layer), 0xFFFFFFFFu);
        ::manager::spriteDeleteObject(spr);
    }
}

inline void aom_coopMapTrail(std::uint8_t* work, float alpha);  // link/bridges/coop_map.h
inline void aom_coopMapMarkers(std::uint8_t* work);             // link/bridges/coop_map.h
inline bool itemMenuEnabled();                                  // ui/item_menu_backend.h

// Exact port of updateMinimapCollectionUI (RETAIL GAMECORE 0x401CF8A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016ABB8 -- omake flags 26/27 (preview 27/28), the retail callees, map work fields at the retail offsets
// UPGRADED: coop -- player 2's trail and marker in its colour, and a marker over a downed player
// UPGRADED: item_menu -- a worn Fruit Tree Map or Lizard Detection Stone shows its markers on an uncleared save too
// UPGRADED: autofit -- the icons and marks reach a wide window's sides, as the map does
// UPGRADED: mods -- updateMinimapCollectionUI is hookable
inline void updateMinimapCollectionUI(void* thread /*unread*/, const uint8_t* spriteClass, MapWork* work) {
    AOM_MOD_HOOK(updateMinimapCollectionUI, thread, spriteClass, work);
    const ::manager::SpriteBackend::MapMarks marks(::manager::getSpriteBackend());
    drawBossStatusMarkers(spriteClass, work);
    ::renderSavePointMarkers(work);
    renderCollectionItems(work);

    if (getGameClearCnt() > 0 || itemMenuEnabled()) {
        if (_omakeSelectFlagChk(26) != 0)
            drawWorldFruitMarkers(work);
        if (_omakeSelectFlagChk(27) != 0)
            getSmallAnimalSaveTypePos(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::drawSingleMapMarker),
                reinterpret_cast<uint8_t*>(work));
    }

    const float* const color = &logLineColorR();
    const float alpha = work->fade * color[3] * 0x1.0p-7f;
    ::animateSplinePath(work, 1, ::vu0::ps2_div(color[0], 255.0f), ::vu0::ps2_div(color[1], 255.0f),
                        ::vu0::ps2_div(color[2], 255.0f), alpha);
    aom_coopMapTrail(reinterpret_cast<std::uint8_t*>(work), alpha);

    if (mapLogDispMode() == 0) {
        drawMapMarkers(work);
        aom_coopMapMarkers(reinterpret_cast<std::uint8_t*>(work));
    }

    const float dt = gcGlobal()->systemDelta;
    float* const clock = &work->texAnimTime;
    ::manager::texAnimationOne(static_cast<int32_t>(work->mops[1]), *clock, dt);
    ::manager::texAnimationOne(static_cast<int32_t>(work->mops[3]), *clock, dt);
    *clock = ::manager::texAnimationOne(static_cast<int32_t>(work->mops[2]), *clock, dt);
}

}  // namespace gamecore
