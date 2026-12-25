#pragma once

#include <cstdint>
#include "../../kernel/kernel_decls.h"         // MakeStrHashValue
#include "../../manager/sprite/sprite_menu.h"  // SpriteMenuGetLayerNoByHash
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "memory_card_work_struct.h"
#include "../save/omake_stat_struct.h"

namespace manager {
inline void SpriteMenuSetNumPartsFormatByPartsParam(int, int partsParam, int format);  // sprite/sprite_menu_ops.h
}

namespace gamecore {

// Exact port of setSpriteMenuLayerAlphaWithFormatting (RETAIL GAMECORE 0x40163678)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015C4A0 -- 0x44-byte layers, the class in a1, a part-reset flag in t0
// UPGRADED: mods -- setSpriteMenuLayerAlphaWithFormatting is hookable
// Fills a file-list layer from the ten 0x98-byte file records at work+0x110: parts flagged 0x10 take the
// record's place, 0x40 the SP_POSn_child1/3/4 numbers, others the child5/child2 alphas; a part with no file
// draws at half alpha and, unless `keep`, loses its two top flag bits. The list's cursor goes to work+0x2C.
inline void setSpriteMenuLayerAlphaWithFormatting(std::uint32_t obj, ::manager::SpriteMenuClass* cls,
                                                  std::uint32_t work, std::uint32_t layerName, std::int32_t keep,
                                                  float alpha) {
    AOM_MOD_HOOK(setSpriteMenuLayerAlphaWithFormatting, obj, cls, work, layerName, keep, alpha);
    using ::kernel::ps2mem::ps2ptr;
    using ::manager::SpriteMenuPartsDef;
    using ::manager::SpriteMenuPartsParam;
    auto layerNo = [&]() {
        return layerName != 0 ? static_cast<std::int32_t>(::SpriteMenuGetLayerNoByHash(
                                    obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(layerName))))
                              : -1;
    };
    ::manager::SpriteMenuLayer* const layer = cls->layers.get() + layerNo();
    auto parts = [&]() {
        return static_cast<std::int32_t>((layer->state >> ::manager::kSpriteLayerPartCountShift) &
                                         ::manager::kSpriteLayerPartCountMask);
    };
    auto file = [&](const SpriteMenuPartsDef* rec) {
        return work +
               static_cast<std::uint32_t>(offsetof(MemoryCardWork, mainDataInfo) +
                                          offsetof(::manager::McMainDataInfo, mcGameDataD8)) +
               rec->selectId * static_cast<std::uint32_t>(sizeof(::manager::McGameData));
    };
    auto shown = [&](std::uint32_t f) { return ps2ptr<::manager::McGameData>(f)->valid == 1; };
    auto stat = [&](std::uint32_t f) {
        return reinterpret_cast<const OmakeStat*>(ps2ptr<::manager::McGameData>(f)->omakeData);
    };
    auto sel = [&](std::uint32_t f) { return shown(f) ? stat(f)->savedGameTime : -1; };
    auto nameIs = [&](std::uint32_t table, std::uint32_t i, const SpriteMenuPartsDef* rec) {
        return rec->hash == ::kernel::MakeStrHashValue(ps2ptr<const char>(*ps2ptr<std::uint32_t>(table + i * 4u)));
    };
    auto setAlpha = [&](SpriteMenuPartsParam* entry, float a, std::int32_t s) {
        entry->alpha = a;
        if (s == -1)
            entry->alpha = ::vu0::ps2_fmul(a, 0.5f);
    };
    for (std::int32_t i = 0; i < parts(); ++i) {
        const std::uint32_t entryAddr =
            layer->parts.addr +
            static_cast<std::uint32_t>(i) * static_cast<std::uint32_t>(sizeof(SpriteMenuPartsParam));
        SpriteMenuPartsParam* const entry = ps2ptr<SpriteMenuPartsParam>(entryAddr);
        SpriteMenuPartsDef* const rec = ps2ptr<SpriteMenuPartsDef>(entry->partsDef);
        const std::uint32_t flags = rec->flags;
        std::int32_t place;
        if ((flags & ::manager::kMenuPartLinked) != 0) {
            const std::uint32_t f = file(rec);
            place = shown(f) ? stat(f)->savedPlaceId : 0;
            rec->value = static_cast<std::uint32_t>(place);
            entry->alpha = alpha;
            if (place != 0)
                continue;
            entry->alpha = ::vu0::ps2_fmul(alpha, 0.5f);
        } else if ((flags & ::manager::kMenuPartNumeric) != 0) {
            const std::uint32_t partFile = file(rec);
            place = shown(partFile) ? stat(partFile)->savedPlaceId : 0;
            for (std::uint32_t n = 0; n < 10u; ++n) {
                if (!nameIs(cell::gamecore::spritePosChild1Names, n, rec))  // SP_POSn_child1
                    continue;
                const std::uint32_t f = file(rec);
                const std::int32_t s = sel(f);
                std::int32_t v = stat(f)->bossClearCnt;
                if (v < 0)
                    v = 0;
                rec->value = static_cast<std::uint32_t>(v);
                if (!(v < 17))
                    rec->value = 16;
                setAlpha(entry, alpha, s);
                ::manager::SpriteMenuSetNumPartsFormatByPartsParam(static_cast<int>(obj), static_cast<int>(entryAddr),
                                                                   2);
            }
            for (std::uint32_t n = 0; n < 10u; ++n) {
                if (!nameIs(cell::gamecore::spritePosChild3Names, n, rec))  // SP_POSn_child3
                    continue;
                const std::int32_t s = sel(file(rec));
                rec->value = static_cast<std::uint32_t>(s);
                setAlpha(entry, alpha, s);
                ::manager::SpriteMenuSetNumPartsFormatByPartsParam(static_cast<int>(obj), static_cast<int>(entryAddr),
                                                                   0);
            }
            for (std::uint32_t n = 0; n < 10u; ++n) {
                if (!nameIs(cell::gamecore::spritePosChild4Names, n, rec))  // SP_POSn_child4
                    continue;
                const std::uint32_t f = file(rec);
                const std::int32_t s = sel(f);
                std::int32_t v = stat(f)->gameClearCnt + 1;
                if (v < 0)
                    v = 0;
                rec->value = static_cast<std::uint32_t>(v);
                if (!(v < 100))
                    rec->value = 99;
                setAlpha(entry, alpha, s);
                ::manager::SpriteMenuSetNumPartsFormatByPartsParam(static_cast<int>(obj), static_cast<int>(entryAddr),
                                                                   static_cast<std::int32_t>(rec->value) < 2 ? 0 : 2);
            }
            if (place != 0)
                continue;
        } else {
            const std::uint32_t partFile = file(rec);
            place = shown(partFile) ? stat(partFile)->savedPlaceId : 0;
            for (std::uint32_t n = 0; n < 10u; ++n) {
                if (!nameIs(cell::gamecore::spritePosChild5Names, n, rec))  // SP_POSn_child5
                    continue;
                const std::uint32_t f = file(rec);
                const std::int32_t s = sel(f);
                setAlpha(entry, ::vu0::ps2_fmul(static_cast<float>(stat(f)->gameHardMode), alpha), s);
            }
            for (std::uint32_t n = 0; n < 10u; ++n) {
                if (!nameIs(cell::gamecore::spritePosChild2Names, n, rec))  // SP_POSn_child2
                    continue;
                setAlpha(entry, alpha, sel(file(rec)));
            }
            if (place != 0)
                continue;
        }
        if (keep != 0)
            continue;
        entry->menuFlags &= ~::manager::kMenuPartSoundSwitch;
    }
    ::manager::SpriteMenuLayer* const list = cls->layers.get() + layerNo();
    list->selectFlags = (list->selectFlags & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                        ((static_cast<std::uint32_t>(ps2ptr<MemoryCardWork>(work)->selectedFile) & 0x3ffu) << 11);
}

}  // namespace gamecore
