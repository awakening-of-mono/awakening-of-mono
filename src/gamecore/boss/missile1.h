#pragma once

#include "../nico/nico_script_funcs_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/kernel.h"                   // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../player/player_start.h"
#include "../../manager/geometry/script_layout_obj_init.h"
#include "missile_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/memory/ps2_memory.h"

inline void extractProjectileDirection(uint8_t* missileWork);  // script/projectile_direction.h

namespace gamecore {
// Exact port of SCRSetupMissile1 (RETAIL GAMECORE 0x4016B610)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401629D0 -- init info offsets
// UPGRADED: mods -- SCRSetupMissile1 is hookable
inline void SCRSetupMissile1(uint64_t obj, float* pos, float* dir, int32_t type) {
    AOM_MOD_HOOK(SCRSetupMissile1, obj, pos, dir, type);
    namespace re = ::gamecore::player_start_re;

    uint32_t params[15] = {};
    params[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pos));
    params[2] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dir));
    params[7] = 1;
    params[11] = 1;

    const uint32_t scriptDef = re::rd32(re::resolveImport("ScriptLayoutObjDef_MISSILE_TYPE1"));

    const std::int32_t missile =
        ::manager::initScriptLayoutObj(::kernel::ps2mem::ps2ptr<uint8_t>(::kernel::rootPtn),
                                       reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(scriptDef)), params,
                                       static_cast<uint32_t>(type), 4u, static_cast<uint32_t>(obj), 0u);

    if (missile != 0) {  // 0x40162a68 beq v0,zero
        ::kernel::isysAddGroupWithLinkParam(
            static_cast<int32_t>(missile),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 0,
            0);  // a2/a3 @0x40162a64/0x40162a6c
    }
}

// Exact port of nico_missile1start (RETAIL GAMECORE 0x4016B878)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40162C08 -- the same body, through to its tail jump at 0x4016B904
// UPGRADED: mods -- nico_missile1start is hookable
inline void nico_missile1start(uint32_t missileType) {
    AOM_MOD_HOOK(nico_missile1start, missileType);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* memory = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x53))));

    ::manager::ScriptLayoutClass* demoMgr = ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(scriptContext));
    demoMgr->workPartition = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(memory));

    SetScriptLayoutObjLetterProcMode(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(scriptContext)), 1);

    ::manager::ScriptLayoutClass* demoMgr2 = ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(scriptContext));
    void* alignedWork = _SCRMallocAlign(memory, 0x20, 0x10);
    // 40162c70 `sw` -- 4 bytes.
    demoMgr2->work = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(alignedWork));

    static_cast<::gamecore::MissileWork*>(alignedWork)->missileType = static_cast<std::int32_t>(missileType);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::extractProjectileDirection), alignedWork);  // 0x4016B480
}
}  // namespace gamecore
