#pragma once
// Restored Items (PC extra, setting restored_items): finishing Boss Rush
// unlocks the Mask of the Titans (Normal) or the Eye of the Colossus (Hard, Co-op, Co-op Hard). The unlock lives in
// aom_unlocks.ini, never in a save: a run does not write the card. The game's own get flag carries it into play,
// outside Time Attack.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../gamestat/game_flags.h"

extern void _omakeGetFlagCls(int flagClass);

namespace gamecore {

void _omakeSelectFlagCls(int flagId);

namespace restoredItems {

constexpr int kTitansFlag = 4, kEyeFlag = 25;
// The set A rows hold 0x3F999999, one ULP below 1.2f.
constexpr float kOriginalMaskRatio = 0x1.333332p+0f, kPowerMaskRatio = 1.3f, kTitansMaskRatio = 1.5f;
// Set A rows (16 bytes: flag, stagecore, to player, to boss): row 2 Mask of Power, row 3 Mask of the Titans.
constexpr std::uint32_t kPowerToBoss = cell::gamecore::playerAccessorySetA + 2u * 16u + 0xCu;
constexpr std::uint32_t kTitansToBoss = cell::gamecore::playerAccessorySetA + 3u * 16u + 0xCu;

struct Store {
    bool loaded = false, titans = false, eye = false;
    std::string path;
};
inline Store& store() {
    static Store s;
    return s;
}

// AOM_UNLOCKS_FILE, else aom_unlocks.ini beside the settings file; none when the run uses no settings file.
inline std::string filePath() {
    if (const char* f = std::getenv("AOM_UNLOCKS_FILE"); f && *f)
        return ::kernel::platform::dataPathToUtf8(std::filesystem::path(f));
    const std::string& settings = ::kernel::platform::SettingsBackend::get().path;
    if (settings.empty())
        return {};
    return ::kernel::platform::dataPathToUtf8(::kernel::platform::dataPathFromUtf8(settings.c_str()).parent_path() /
                                              "aom_unlocks.ini");
}

inline void load() {
    Store& s = store();
    if (s.loaded)
        return;
    s.loaded = true;
    s.path = filePath();
    if (s.path.empty())
        return;
    std::ifstream in(::kernel::platform::dataPathFromUtf8(s.path.c_str()));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("mask_of_the_titans", 0) == 0)
            s.titans = line.find('1') != std::string::npos;
        else if (line.rfind("eye_of_the_colossus", 0) == 0)
            s.eye = line.find('1') != std::string::npos;
    }
}

inline void save() {
    const Store& s = store();
    if (s.path.empty())
        return;
    const std::string tmp = s.path + ".tmp";
    {
        std::ofstream out(::kernel::platform::dataPathFromUtf8(tmp.c_str()), std::ios::trunc);
        if (!out)
            return;
        out << "# Items restored by finishing Boss Rush (setting restored_items).\n";
        out << "mask_of_the_titans = " << (s.titans ? 1 : 0) << '\n';
        out << "eye_of_the_colossus = " << (s.eye ? 1 : 0) << '\n';
    }
    std::error_code ec;
    std::filesystem::rename(::kernel::platform::dataPathFromUtf8(tmp.c_str()),
                            ::kernel::platform::dataPathFromUtf8(s.path.c_str()), ec);
}

inline bool timeAttackRunning() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gstatTimeAttackMode) != 0;
}

}  // namespace restoredItems

// A row of SH_ItemMenuDEFAULT the original never lists: the restored mask and Eye, once owned, while the setting is on.
// Name invented: not in the binary
inline bool restoredItemListed(int flag) {
    return (flag == restoredItems::kTitansFlag || flag == restoredItems::kEyeFlag) &&
           ::kernel::platform::restoredItems();
}

// Dormin's lines about the items (once-only flags 217 to 232) are only in the shrine's segment variation 1. An item
// owned before its line was heard, a restored one or one a New Game+ took over, would start the line at the end of the
// opening or of the return from a colossus, in the frames before the shrine's script swaps variation 1 for 2: the swap
// unloads the line's camera records, and the next cut reads freed memory (#131). The line waits for a variation 1 that
// stays, where the player stands on its floor.
// Name invented: not in the binary
inline bool itemLineWaits(std::int32_t onceFlag) {
    constexpr std::int32_t kFirstLine = 217, kLastLine = 232;
    constexpr std::uint32_t kLineVariation = 1;
    if (onceFlag < kFirstLine || onceFlag > kLastLine)
        return false;
    if (!::kernel::platform::restoredItems() && !::kernel::platform::newGamePlus())
        return false;
    return ::segmentVariationSwapBusy() != 0 || static_cast<std::uint32_t>(::segmentVariation()) != kLineVariation ||
           static_cast<std::uint32_t>(::segmentVariationRequest()) != kLineVariation;
}

// A Boss Rush finished (every colossus defeated): mode 0 Normal, 1 Hard, 2 Co-op, 3 Co-op Hard; both co-op modes
// run on Hard Mode and earn its item.
// Name invented: not in the binary
inline void restoredItemsUnlock(int mode) {
    using namespace restoredItems;
    load();
    Store& s = store();
    (mode == 0 ? s.titans : s.eye) = true;
    save();
}

// Once per frame: the masks' climbing damage and the unlock's get flags. With the setting off the two rows are the
// binary's, and a flag left in a save by an earlier run with it on is cleared, since the original list cannot untick it.
// Name invented: not in the binary
inline void restoredItemsTick() {
    using namespace restoredItems;
    namespace coop = ::kernel::platform::coop;
    using ::kernel::ps2mem::ps2ptr;
    const bool on = ::kernel::platform::restoredItems();
    *ps2ptr<float>(kPowerToBoss) = on ? kPowerMaskRatio : kOriginalMaskRatio;
    *ps2ptr<float>(kTitansToBoss) = on ? kTitansMaskRatio : kOriginalMaskRatio;
    if (!on) {
        for (const int flag : {kTitansFlag, kEyeFlag}) {
            if (_omakeGetFlagChk(static_cast<std::uint32_t>(flag)) != 0)
                ::_omakeGetFlagCls(flag);
            for (int p = 0; p < (::kernel::platform::coopOn() ? 2 : 1); ++p) {
                const coop::Scope owner(p);
                if (_omakeSelectFlagChk(flag) != 0)
                    _omakeSelectFlagCls(flag);
            }
        }
        return;
    }
    // Time Attack zeroes the omake block on purpose and restores it from the checkpoint when it ends.
    if (timeAttackRunning())
        return;
    load();
    const Store& s = store();
    for (const auto& [unlocked, flag] : {std::pair{s.titans, kTitansFlag}, std::pair{s.eye, kEyeFlag}})
        if (unlocked && _omakeGetFlagChk(static_cast<std::uint32_t>(flag)) == 0) {
            _omakeGetFlagSet(flag);
            if (std::getenv("AOM_DIAG_ITEM_MENU") != nullptr)
                std::printf("[restored] get flag %d set (time attack mode 0)\n", flag);
        }
}

}  // namespace gamecore
