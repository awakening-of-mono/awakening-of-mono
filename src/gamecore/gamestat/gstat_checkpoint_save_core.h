#pragma once

namespace gamecore {
inline int32_t getHorseStandByMode();  // horse/horse.h
}  // namespace gamecore

// Exact port of gStatCheckPointSaveCore (RETAIL GAMECORE 0x401191B8), unnamed FUN_401191b8.
// Name invented: not in the binary
// UPGRADED: mods -- gStatCheckPointSaveCore is hookable
// Retail-anchored: preview 0x401191B8 is mid-body of an unrelated function. Cells are retail: sect5
// 0x4022C290 + 0x950 and sect11 (.bss) 0x40233F80 + 0xD90.
extern "C" void gStatCheckPointSaveCore(void* context, int32_t param2) {
    AOM_MOD_HOOK(gStatCheckPointSaveCore, context, param2);
    if (::gstatTimeAttackMode() != 0) {  // 401191c0
        return;
    }

    if (param2 == 0) {
        ::gamecore::_gameFlagSet(28);  // 401191ec
    } else {
        ::gamecore::_gameFlagCls(28);  // 40119200
    }
    if (::gamecore::getHorseStandByMode() != 0) {  // 40119208
        ::gamecore::_gameFlagSet(30);              // 40119218
    } else {
        ::gamecore::_gameFlagCls(30);  // 40119228
    }

    ::gamecore::CheckpointSaveImage* const image = ::checkpointSaveImage();  // 4011921c
    ::gamecore::gameFlagCheckPointSave(image->gameFlags, image->gameWork, image->fruitsFlags, image->tailsFlags,
                                       image->gexsFlags, &image->omakeStat);  // 4011924c
    ::gamecore::backStageCheckPointSave(image->backStage);                    // 40119254
    const std::uint32_t workAddr = ::gamecore::getSprLogWorkAddress();
    std::memcpy(image->sprLogWork, reinterpret_cast<const void*>(static_cast<uintptr_t>(workAddr)),
                ::gamecore::getSprLogWorkSize());  // 40119274
    void* const statusAddr = ::gamecore::getSprLogStatusAddress();
    std::memcpy(image->sprLogStatus, statusAddr, ::gamecore::getSprLogStatusSize());   // 40119294
    image->context = static_cast<std::uint8_t>(reinterpret_cast<uintptr_t>(context));  // 4011929c sb s4,15388(s0)
}
