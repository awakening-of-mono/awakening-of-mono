#pragma once
#include "../animation/anim_control_entities_decls.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/lighting/world_layout_struct.h"
#include "stage_context_struct.h"

// Exact port of processWorldLayoutSegment (RETAIL GAMECORE 0x4012DCE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A108 -- the chip record is 0x9C bytes, its fog fields 4 later
// UPGRADED: mods -- processWorldLayoutSegment is hookable
inline uint64_t processWorldLayoutSegment(uintptr_t stageContext) {
    AOM_MOD_HOOK(processWorldLayoutSegment, stageContext);
    uint64_t header = ::gamecore::GetWorldLayoutSheetSegHeader();
    if (header != 0) {
        uintptr_t base = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<uintptr_t>(header))->dataAdrs;
        int32_t index = reinterpret_cast<const ::gamecore::StageContext*>(stageContext)->chipIndex;
        uintptr_t segPtr = base + static_cast<uintptr_t>(index) * sizeof(::manager::WorldLayout);
        const ::manager::WorldLayout* const seg = reinterpret_cast<const ::manager::WorldLayout*>(segPtr);

        struct {
            uint32_t pad_00;
            float pos_x;
            float pos_y;
            float pos_z;
            float scale;
            float always_one;
            uint32_t r;  // `lbu` then `sw`: each channel is a word (0x4012A188..0x4012A1A4)
            uint32_t g;
            uint32_t b;
            uint32_t a;
        } data;
        static_assert(sizeof(data) == 0x28, "memset/copy length 40");

        std::memset(&data, 0, 0x28);

        data.pos_x = seg->fogNearDist;
        data.pos_y = seg->fogFarDist;
        data.pos_z = seg->fogNearRate;
        data.scale = seg->fogFarRate;
        data.always_one = 1.0f;
        data.r = seg->fogOffset;
        data.g = seg->fogColorR;
        data.b = seg->fogColorG;
        data.a = seg->fogColorB;

        ::manager::SetInitFogColClassFromStageData(reinterpret_cast<const uint8_t*>(&data));
        // 0x4012A1FC `jal 0x4000de68`, sect=0 -> MANAGER 0x4020DE68.
        ::manager::SeemlessInitFogTargetParamWorldLayout(static_cast<int32_t>(segPtr));
    }
    return 0;
}

// Exact port of dispatchWorldLayoutEntry (RETAIL GAMECORE 0x4012DDF8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A220 -- the chip record is 0x9C bytes
// UPGRADED: mods -- dispatchWorldLayoutEntry is hookable
inline uint64_t dispatchWorldLayoutEntry(uintptr_t stageContext) {
    AOM_MOD_HOOK(dispatchWorldLayoutEntry, stageContext);
    uint64_t header = ::gamecore::GetWorldLayoutSheetSegHeader();
    if (header != 0) {
        uintptr_t base = reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<uintptr_t>(header))->dataAdrs;
        int32_t index = reinterpret_cast<const ::gamecore::StageContext*>(stageContext)->chipIndex;
        ::manager::setLightParam(reinterpret_cast<const ::manager::WorldLayout*>(
            base + static_cast<uintptr_t>(index) * sizeof(::manager::WorldLayout)));
    }
    return 0;
}

// Declared in an explicit `namespace gamecore` block because this file opens no namespace and is
// included at brace depth 0, exactly as the bgmChangeVol note below records for the same file.
namespace gamecore {
extern uint32_t g_adpcmSeqPinch14;  // = *(&AdpcmSeq_pinch_14) (link_globals.cpp)
}

// 0x4012AD80: gamecore::bgmPackageTickProc.

// moved: resetPlayerHorseRiding -> see TU restructure pass

// Exact port of resetHorseRiderAndSpawnUnload (PREVIEW GAMECORE 0x4012DA50).  WHOLE FUNCTION, 20 instructions, unnamed FUN_4012da50:
// Name invented: not in the binary
// UPGRADED: mods -- resetHorseRiderAndSpawnUnload is hookable
inline uint64_t resetHorseRiderAndSpawnUnload() {
    AOM_MOD_HOOK(resetHorseRiderAndSpawnUnload);
    // 0x4020926C = gcGlobalVar+0x26C, the HORSE group -- reloc-named, see above.
    uint64_t horseObj =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    ::gamecore::nico_ResetPlayerHorseRidingControl(horseObj);  // 4012da64
    // 4012da98: st_unload_horse_char, a1=0, rootPtn, 0x1000 stack, 0, 1, 0, 1.
    return ::gamecore::createScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_unload_horse_char), 0,
        ::kernel::rootPtn, 0x1000, 0, 1, 0, 1);
}

// Exact port of setGameflowFixedPos (PREVIEW GAMECORE 0x4012DAA0), unnamed FUN_4012daa0:
// Name invented: not in the binary
// UPGRADED: mods -- setGameflowFixedPos is hookable
inline void setGameflowFixedPos() {
    AOM_MOD_HOOK(setGameflowFixedPos);
    uint64_t obj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // reloc @0x4012dab0 -> 0x40209268 (player group)
    ::gamecore::gameflowSetPos(reinterpret_cast<void*>(static_cast<uintptr_t>(obj)), 348.0f, -59.0f, -2047.0f, 0.0f,
                               0.0f, 0.0f);
}
