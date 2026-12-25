#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/kernel_decls.h"          // ::kernel::MakeStrHashValue (0x4001E1C8)
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "memory_card_work_struct.h"
#include "../save/omake_stat_struct.h"

namespace manager {
inline void SpriteMenuSetNumPartsFormatByPartsParam(int, int partsParam, int format);  // sprite/sprite_menu_ops.h
}

// Exact port of updateUIListEntries (RETAIL GAMECORE 0x40163CA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015CBE8 -- the selected layer of the class in a1 (0x44 stride), the
// menu object in a0 for the number formats, SP_FILE_NAME_child5 as a 128/0 alpha, child4 clamped to 0..99
// UPGRADED: mods -- updateUIListEntries is hookable
// Fills the alert's SP_FILE_NAME parts from file `file`'s record at work+0x110.
inline void updateUIListEntries(std::uint32_t obj, std::uint32_t cls, std::uint32_t work, std::int32_t file) {
    AOM_MOD_HOOK(updateUIListEntries, obj, cls, work, file);
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::SpriteMenuClass* const menu = ps2ptr<const ::manager::SpriteMenuClass>(cls);
    const ::manager::SpriteMenuLayer* const layer = menu->layers.get() + menu->selectLayer;
    const ::manager::McGameData* const f =
        &ps2ptr<const ::gamecore::MemoryCardWork>(work)->mainDataInfo.mcGameDataD8[file];
    const ::gamecore::OmakeStat* const stat = reinterpret_cast<const ::gamecore::OmakeStat*>(f->omakeData);
    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(ps2ptr<const char>(str)); };
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((layer->state >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t entry = layer->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        ::manager::SpriteMenuPartsParam* const param = ps2ptr<::manager::SpriteMenuPartsParam>(entry);
        ::manager::SpriteMenuPartsDef* const rec = ps2ptr<::manager::SpriteMenuPartsDef>(param->partsDef);
        const std::uint32_t id = rec->hash;
        if ((rec->flags & ::manager::kMenuPartNumeric) == 0) {
            if (id == hash(cell::gamecore::strSpFileNameChild5))  // "SP_FILE_NAME_child5"
                param->alpha = stat->gameHardMode != 0 ? 128.0f : 0.0f;
            continue;
        }
        if (id == hash(cell::gamecore::strSpFileNameChild3)) {  // "SP_FILE_NAME_child3"
            rec->value = static_cast<std::uint32_t>(f->valid == 1 ? stat->savedGameTime : -1);
            ::manager::SpriteMenuSetNumPartsFormatByPartsParam(static_cast<int>(obj), static_cast<int>(entry), 0);
        }
        if (rec->hash == hash(cell::gamecore::strSpFileNameChild1)) {  // "SP_FILE_NAME_child1"
            rec->value = static_cast<std::uint32_t>(stat->bossClearCnt);
            ::manager::SpriteMenuSetNumPartsFormatByPartsParam(static_cast<int>(obj), static_cast<int>(entry), 2);
        }
        if (rec->hash == hash(cell::gamecore::strSpFileNameChild4)) {  // "SP_FILE_NAME_child4"
            std::int32_t v = static_cast<std::int32_t>(stat->gameClearCnt) + 1;
            if (v < 0)
                v = 0;
            rec->value = static_cast<std::uint32_t>(v);
            if (!(v < 100)) {
                rec->value = 99;
                v = 99;
            }
            ::manager::SpriteMenuSetNumPartsFormatByPartsParam(static_cast<int>(obj), static_cast<int>(entry),
                                                               v < 2 ? 0 : 2);
        }
    }
}
