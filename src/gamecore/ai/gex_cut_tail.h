#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/script_class_struct.h"
#include "ai_util/animal_work_struct.h"

namespace gamecore {
// Exact port of GexCutTail (RETAIL GAMECORE 0x401B1710)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019FC68 -- container tail offsets
// UPGRADED: mods -- GexCutTail is hookable
inline void GexCutTail(std::uintptr_t obj) {
    AOM_MOD_HOOK(GexCutTail, obj);
    auto work = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 4019fc70
    std::uintptr_t tailOwner = reinterpret_cast<::manager::ScriptCharacterClass*>(work)->aiWork.addr;
    if (tailOwner != 0) {
        std::uintptr_t tailFlag = static_cast<uint32_t>(reinterpret_cast<AnimalWork*>(tailOwner)->param);
        if (tailFlag != 0) {
            reinterpret_cast<GexCommonWork*>(tailFlag)->tailCut = 1;
        }
    }
}

}  // namespace gamecore
