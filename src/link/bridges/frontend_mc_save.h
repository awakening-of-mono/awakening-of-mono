namespace gamecore {
inline int32_t gStatMcSave(int32_t mcWork);              // 0x40116B08
inline int32_t gStatMcLoad(int32_t mcWork);              // 0x40116B90 save/save_data.h
inline int32_t gOptionMcSave(int32_t mcWork);            // 0x40113A60
inline int32_t gOptionMcLoad(int32_t mcWork);            // 0x40113A80 ui/option.h
inline void aom_coopSaveRecordWrite(std::int32_t slot);  // link/bridges/coop_session.h
inline void aom_coopSaveRecordRead(std::int32_t slot);
inline void saveCharacterWrite(std::int32_t slot);   // ui/save_character_backend.h
inline void saveCharacterLoaded(std::int32_t slot);  // same
inline void aom_recordsSaveLoaded();                 // ui/colossus_records_backend.h
inline void aom_achievementsSaved();                 // ui/achievements_triggers_backend.h
inline void aom_achievementsLoaded();                // same
inline void aom_statsNewPlay();                      // ui/stats_triggers_backend.h
namespace stats {
inline void flush();  // ui/stats_backend.h
}
namespace achievements {
inline void clearTaint();  // ui/achievements_backend.h
}
}

// Host diagnostic for the save/load round trip: FNV-1a over the game-data image the game
// handlers write and read (0x402106B0, 0x3C90 bytes), and the slot the work block addresses
// (offset slot*0x5800 + 0xC00).
static std::uint32_t aom_mcHostImageHash() {
    const std::uint8_t* p = reinterpret_cast<const std::uint8_t*>(checkpointSaveImage());
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < 0x3C90; ++i)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static std::int32_t aom_mcHostWorkSlot(std::int32_t work) {
    return (*reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work)) +
                                                   0x2Cu) -
            0xC00) /
           0x5800;
}

// The records are bound to the save by its image in the card file, so they follow it.
inline void kernel::mcHostSlotSaved(std::int32_t slot) {
    ::gamecore::aom_coopSaveRecordWrite(slot);
    ::gamecore::saveCharacterWrite(slot);
    ::gamecore::aom_achievementsSaved();
    ::gamecore::stats::flush();
}

// The handler words initgc hands initMcManager (GAMECORE 0x402093B8 / 0x402093C8).
inline int32_t kernel::mcHostCallHandler(std::uint32_t handler, int32_t work) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(handler)) {
    case fn::gamecore::gStatMcSave: {
        const std::int32_t slot = aom_mcHostWorkSlot(work);
        const std::int32_t r = ::gamecore::gStatMcSave(work);
        SDL_Log("[mc-host] save slot=%d result=%d image=0x%08x", slot, r, aom_mcHostImageHash());
        if (r == 0) {
            if (::kernel::mcHostStage().on)
                ::kernel::mcHostStage().savedSlot = slot;
            else
                ::kernel::mcHostSlotSaved(slot);
        }
        return r;
    }
    case fn::gamecore::gStatMcLoad: {
        const std::int32_t slot = aom_mcHostWorkSlot(work);
        const std::uint32_t before = aom_mcHostImageHash();
        const std::int32_t r = ::gamecore::gStatMcLoad(work);
        SDL_Log("[mc-host] load slot=%d result=%d image=0x%08x (before 0x%08x)", slot, r, aom_mcHostImageHash(),
                before);
        if (r == 0) {
            ::aom::dbg::cutsceneTurboEndAtLoad();
            ::gamecore::aom_coopSaveRecordRead(slot);
            ::gamecore::aom_recordsSaveLoaded();
            ::gamecore::saveCharacterLoaded(slot);
            ::gamecore::aom_statsNewPlay();
            ::gamecore::achievements::clearTaint();
            ::gamecore::aom_achievementsLoaded();
        }
        return r;
    }
    case fn::gamecore::gOptionMcSave:
        return ::gamecore::gOptionMcSave(work);
    case fn::gamecore::gOptionMcLoad:
        return ::gamecore::gOptionMcLoad(work);
    default:
        ::kernel::name_registry::missingFunction("memory-card handler", handler);
        return 8;  // the KERNEL table's catch-all status: the worker stops as on a card error
    }
}

// The word callers store with mcReqSetWaitFunc: GAMECORE passes scrRun (reloc-named), so each
// spin of a wrapper yields its script fiber for a frame while mcManager serves the command.
inline void kernel::mcHostCallWaitFunc(std::uint32_t waitFunc) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(waitFunc)) {
    case fn::gamecore::scrRun:
        ::gamecore::scrRun();
        return;
    default:
        ::kernel::name_registry::missingFunction("memory-card wait function", waitFunc);
        return;
    }
}

#include "../../debug/harness/mc_save_harness.h"  // AOM_MC_SAVE_AT (runtime.h gamecoreTick calls it)

namespace gamecore {
std::int32_t g_stageLoadInProgress = 0;
}  // retail 0x4023ccac

// Agro's two custom sims and their three constraint callbacks, which the cases below name.
#include "../../gamecore/horse/horse.h"        // nico_execHorseBriddle
#include "../../gamecore/horse/horse_cloth.h"  // nico_execHorseCloth + 0x40155B00/0x40155D30/0x401556B8
