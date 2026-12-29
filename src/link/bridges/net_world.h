#pragma once
// Online co-op (setting online; no PS2 equivalent): everyone plays in the host's game. A guest gets the host's progress
// as a save holds it, and enters by the game's own ways: at the title as Load Game does, in play as a checkpoint is
// loaded. From then on each machine runs its own game, which the other net_*.h files keep alike.
//
// A guest first comes to a hub: the same game at the shrine, apart from the others, to choose mask, cloak and horse
// colour in. Its player leaves it for the place where the host is.
//
// A guest asks when it is ready to enter, and the host answers when it is in play, so what is sent is what the host has
// at that moment. A guest in the host's game does not save it. With online_keep_save it keeps a copy of each save the
// host makes, in a slot of its own.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "../../manager/save/mc_main_data_info_struct.h"
#include "coop_pickups.h"
#include "coop_session.h"
#include "net_look.h"
#include "net_scenes.h"

namespace gamecore {

inline std::int32_t& mcScriptBusy();  // boot/boot_scripts.h

namespace net_world {

namespace net = ::kernel::net;
namespace coop = ::kernel::platform::coop;
namespace fs = std::filesystem;
using ::kernel::ps2mem::ps2ptr;

inline constexpr std::size_t kImageSize = sizeof(CheckpointSaveImage);
// The card's main file (mcSaveGameDataWorker): the header, the options, then ten slots of a record and an image.
inline constexpr std::size_t kFileSize = 0x37C00, kOptionsAt = 0x400, kOptionsSize = 136;
inline constexpr std::size_t kSlotsAt = 0x800, kSlotPitch = 0x5800, kImageInSlot = 0x400;
inline constexpr int kSlots = coop_session_detail::kSlots;
// HOST CHOICE: how long a line on screen stays.
inline constexpr std::uint32_t kNoteMs = 4000;
// The save point of the shrine, whose hall is the hub.
inline constexpr int kShrine = 23;
// CHOICE, measured there: from the save point to the hall before the altar, whose floor is level and open, and from there
// to the horse.
inline constexpr float kHubStep[3] = {0.0f, 6.0f, -37.0f}, kHubHorse[3] = {3.5f, 0.62f, 2.0f};
// HOST CHOICE: ticks of play in the hub before the player turns round; the camera is behind it by then.
inline constexpr int kTurnAfter = 2;

struct State {
    std::int32_t selectorWas = 0;  // the title's choice: 0 while it is open
    bool guestWas = false;
    bool inside = false;    // this machine's game is the host's
    bool entering = false;  // it is being loaded from the title
    bool wants = false, asked = false;
    bool called = false;  // the host was in play when it answered, and a page over the title's list was in the way
    std::uint32_t pressedAt = 0;  // the last Start that skips the opening
    bool hub = false;             // it is there in the hub
    int hubTicks = 0;             // of play there, up to kTurnAfter
    bool dressed = false;         // its player has left the hub since the connection was made
    bool powers = false;          // guest: the host lets masks and cloaks have their powers
    enum Owed : std::uint8_t { kNothing, kHub, kGame };
    Owed owed[net::kMaxPlayers] = {};  // host: what the guests asked for
    Owed sent[net::kMaxPlayers] = {};  // host: what they were sent last
    int powersTold = -1;               // host: what they were told last
    const char* note = nullptr;
    int noteOf[2] = {};           // what stands for {n} and {m} in it
    std::uint32_t noteSince = 0;  // 0: not drawn yet
};
inline State& state() {
    static State s;
    return s;
}

inline void note(const char* key, int n = 0, int m = 0) {
    state().note = key;
    state().noteOf[0] = n;
    state().noteOf[1] = m;
    state().noteSince = 0;
}

// ---- saves ----

inline fs::path cardFolder(std::int32_t page) {
    const char* const name = ps2ptr<const char>(cell::manager::mcSaveDirName);
    return (::kernel::platform::pcSaveUiEnabled() ? ::kernel::mcHostPageRoot(page) : ::kernel::mcHostCardBase()) / name;
}
inline fs::path mainFile(const fs::path& folder) {
    return folder / ps2ptr<const char>(cell::manager::mcSaveDirName);
}
// What co-op adds to the saves of a card, ten blocks of coop_pickups::writeBlock beside its main file.
inline fs::path pickupFile(const fs::path& folder) {
    return folder / "online.dat";
}

inline std::vector<std::uint8_t> readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline bool writeFile(const fs::path& path, const std::vector<std::uint8_t>& bytes) {
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out)
            return false;
    }
    std::error_code ec;
    fs::rename(tmp, path, ec);
    return !ec;
}

inline std::uint32_t hashOf(const std::uint8_t* image) {
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < kImageSize; ++i)
        h = (h ^ image[i]) * 16777619u;
    return h;
}

inline bool holdsRecord(const std::vector<std::uint8_t>& file, std::size_t at) {
    ::manager::McGameData rec;
    std::memcpy(&rec, file.data() + at, sizeof rec);
    const char* const magic = ps2ptr<const char>(cell::manager::mcStatMagic);
    return std::strncmp(rec.magic, magic, sizeof rec.magic) == 0 &&
           std::strncmp(rec.magicTail, magic, sizeof rec.magicTail) == 0 && rec.valid == 1;
}

inline std::size_t imageAt(int slot) {
    return kSlotsAt + kSlotPitch * static_cast<std::size_t>(slot) + kImageInSlot;
}
// The hash of the save in a slot of a main file; 0: none.
inline std::uint32_t slotHash(const std::vector<std::uint8_t>& file, int slot) {
    return holdsRecord(file, imageAt(slot) - kImageInSlot) ? hashOf(file.data() + imageAt(slot)) : 0u;
}

inline void writePickups(const fs::path& folder, int slot, const std::vector<std::uint8_t>& block) {
    std::vector<std::uint8_t> file = readFile(pickupFile(folder));
    file.resize(kSlots * coop_pickups::kBlockSize, 0);
    std::copy(block.begin(), block.end(), file.begin() + slot * static_cast<std::ptrdiff_t>(coop_pickups::kBlockSize));
    if (!writeFile(pickupFile(folder), file))
        SDL_Log("[net-world] the record of fruit and lizards could not be written");
}

inline void putRecord(std::vector<std::uint8_t>& file, std::size_t at, int slot, const OmakeStat& stat,
                      std::uint64_t flags) {
    const char* const magic = ps2ptr<const char>(cell::manager::mcStatMagic);
    ::manager::McGameData rec;
    std::memset(&rec, 0, sizeof rec);
    std::memcpy(rec.magic, magic, sizeof rec.magic);
    std::memcpy(rec.magicTail, magic, sizeof rec.magicTail);
    rec.valid = 1;
    rec.lastSlot = slot;
    std::memcpy(rec.omakeData, &stat, sizeof rec.omakeData);
    rec.omakeFlags |= flags;
    std::memcpy(file.data() + at, &rec, sizeof rec);
}

// The host's save, in the slot that holds the one it replaces, else in the first free one. A copy its player went on
// from has another hash, so it stays.
inline bool keepCopy(const net::WorldMsg& m) {
    const std::int32_t pages = ::kernel::platform::pcSaveUiEnabled() ? ::kernel::mcHostPageCount() : 1;
    std::int32_t page = 0;
    int slot = -1;
    bool found = false;
    for (std::int32_t p = 1; p <= pages && !found; ++p) {
        const std::vector<std::uint8_t> file = readFile(mainFile(cardFolder(p)));
        if (!file.empty() && file.size() != kFileSize)
            continue;
        for (int i = 0; i < kSlots && !found; ++i) {
            const std::uint32_t h = file.empty() ? 0u : slotHash(file, i);
            found = h != 0 && h == m.replaces;
            if (found || (h == 0 && slot < 0)) {
                page = p;
                slot = i;
            }
        }
    }
    if (slot < 0) {
        SDL_Log("[net-world] no free slot for a copy of the host's save");
        return false;
    }
    const fs::path folder = cardFolder(page);
    std::error_code ec;
    fs::create_directories(folder, ec);
    std::vector<std::uint8_t> file = readFile(mainFile(folder));
    CheckpointSaveImage image;
    std::memcpy(&image, m.image.data(), kImageSize);
    const std::uint64_t cleared = image.omakeStat.gameClearCnt > 0 ? ::manager::kMcOmakeGameClear : 0u;
    if (file.empty() || !holdsRecord(file, 0)) {
        file.resize(kFileSize, 0);
        std::memcpy(file.data() + kOptionsAt, optionFlags(), kOptionsSize);
        const std::uint64_t display = ::kernel::platform::displaymode() == 1 ? 1u : 0u;
        const std::uint64_t language =
            static_cast<std::uint32_t>(sheetFsLanguageCode) & ::manager::kMcOmakeLanguageMask;
        OmakeStat stat = image.omakeStat;
        putRecord(file, 0, slot, stat,
                  cleared | (display << ::manager::kMcOmakeDisplayModeShift) |
                      (language << ::manager::kMcOmakeLanguageShift));
    } else {
        ::manager::McGameData head;
        std::memcpy(&head, file.data(), sizeof head);
        head.lastSlot = slot;
        head.omakeFlags |= cleared;
        std::memcpy(file.data(), &head, sizeof head);
    }
    putRecord(file, imageAt(slot) - kImageInSlot, 0, image.omakeStat, 0);
    std::memcpy(file.data() + imageAt(slot), m.image.data(), kImageSize);
    if (!writeFile(mainFile(folder), file)) {
        SDL_Log("[net-world] a copy of the host's save could not be written");
        return false;
    }
    writePickups(folder, slot, m.pickups);
    SDL_Log("[net-world] a copy of the host's save: page %d slot %d image=0x%08x%s", page, slot, hashOf(m.image.data()),
            found ? ", over the one before" : "");
    return true;
}

// ---- the host's progress ----

inline bool inPlay() {
    if (opflowSelector() == 0 || ::gameflowState() != kGameflowPlay || !coopDown::played() || coop::isDown(0) ||
        coop::groupFirst(coop::kPlayerGroup) == 0 || ::gstatTimeAttackMode() != 0 || aom_bossRushRunning() ||
        stageReloadRequest() != -1 || SeamlessStageLoadComplete() == 0 || getFadeValue() != 0.0f ||
        mcScriptBusy() != 0 || net_scenes::state().now.kind != net_scenes::kNone)
        return false;
    // A colossus that has just died: its scene, and the way to the shrine, come first.
    if (const std::uint32_t obj = coop::groupFirst(coop::kBossGroup); obj != 0)
        if (const std::intptr_t work = SCRGetBossWork(ps2ptr<const char>(obj)); work != 0)
            return reinterpret_cast<const BossWork*>(work)->life > 0.0f;
    return true;
}

// Whoever enters starts where the host is, so the host stands, rides or swims there.
inline bool hostStands() {
    static constexpr std::uint8_t kModes[] = {0, 14, 15, 22, 23};  // net_puppet::controlModeIndex
    const ::manager::CharacterClass* const cc = net_puppet::ccOf(coop::groupFirst(coop::kPlayerGroup));
    return cc != nullptr && std::find(std::begin(kModes), std::end(kModes),
                                      net_puppet::controlModeIndex(cc->controlMode)) != std::end(kModes);
}

inline net::WorldMsg messageOf(const CheckpointSaveImage& image) {
    const std::uint8_t* const bytes = reinterpret_cast<const std::uint8_t*>(&image);
    net::WorldMsg m;
    m.kind = net::WorldKind::Enter;
    m.image.assign(bytes, bytes + kImageSize);
    m.pickups.resize(coop_pickups::kBlockSize);
    coop_pickups::writeBlock(m.pickups.data(), hashOf(bytes));
    return m;
}

// The checkpoint of the hub: the player and its horse placed as memoryCardSaveScript places them for a save made at the
// shrine, but in the hall before the altar, and the colossus asleep.
inline void checkpointAtShrine(CheckpointSaveImage& image) {
    const SavePoint* const point =
        ps2ptr<const SavePoint>(static_cast<std::uint32_t>(gStatPlaceIdToSavePoint(kShrine)));
    alignas(16) float centre[4];
    YattsukeGetSeamlessAreaCenter(centre, point->areaId);
    // Both look to the altar, the horse a quarter turn aside.
    alignas(16) float at[4] = {centre[0] - point->playerPos[0], centre[1] + point->playerPos[1],
                               centre[2] - point->playerPos[2], 1.0f};
    alignas(16) float horseAt[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    alignas(16) float turn[4] = {}, horseTurn[4] = {0.0f, 90.0f, 0.0f, 0.0f};
    for (int i = 0; i < 3; ++i) {
        at[i] += kHubStep[i];
        horseAt[i] = at[i] + kHubHorse[i];
    }
    gStatChekcPointSaveHookPlayerHorsePos(at, turn, horseAt, horseTurn, reinterpret_cast<const std::int8_t*>(point)[2]);
    if (const BossStatus* const row = ps2ptr<BossStatus>(static_cast<std::uint32_t>(bossStatGetActiveBoss()));
        row != nullptr && row->bootFlag < sizeof image.gameFlags * 8)
        image.gameFlags[row->bootFlag >> 3] &= static_cast<std::uint8_t>(~(1u << (row->bootFlag & 7u)));
}

// In a fight, the checkpoint the game made at its start, which Retry goes back to: one made later would hold the
// colossus as awake, and the game would wait for ever for it to wake. Else the host's progress as the game's own
// checkpoint takes it; the host's checkpoint, and what taking one changes, stay as they were.
inline net::WorldMsg progress(bool fight, bool hub) {
    CheckpointSaveImage* const image = ::checkpointSaveImage();
    const CheckpointSaveImage kept = *image;
    if (fight && !hub) {
        CheckpointSaveImage start = kept;
        start.omakeStat.savedGameTime = vschedGameTime();
        return messageOf(start);
    }
    static constexpr int kFlags[] = {28, 30};
    bool flags[2];
    for (int i = 0; i < 2; ++i)
        flags[i] = _gameFlagChk(static_cast<std::uint32_t>(kFlags[i])) != 0;
    std::uint8_t backStage[sizeof image->backStage];
    backStageCheckPointSave(backStage);
    if (hub)
        checkpointAtShrine(*image);
    else
        gStatCheckPointSave();
    image->omakeStat.savedGameTime = vschedGameTime();
    const net::WorldMsg m = messageOf(*image);
    backStageCheckPointLoad(backStage);
    for (int i = 0; i < 2; ++i) {
        if (flags[i])
            _gameFlagSet(kFlags[i]);
        else
            _gameFlagCls(static_cast<std::uint32_t>(kFlags[i]));
    }
    *image = kept;
    return m;
}

inline std::uint8_t ruleFlags() {
    return ::kernel::platform::onlineItemPowers() ? net::kWorldPowers : std::uint8_t{0};
}

inline void hostFrame(State& s) {
    net::WorldMsg m;
    for (std::uint8_t from = 0; net::onlineNextWorld(m, from);)
        if (from < net::kMaxPlayers)
            s.owed[from] = (m.flags & net::kWorldHub) != 0 ? State::kHub : State::kGame;
    if (const int powers = ruleFlags(); powers != s.powersTold) {
        s.powersTold = powers;
        net::WorldMsg rules;
        rules.kind = net::WorldKind::Rules;
        rules.flags = ruleFlags();
        net::onlineSendWorld(rules, net::kNoSlot);
    }
    bool any = false;
    for (int slot = 1; slot < net::kMaxPlayers; ++slot) {
        const bool there = net::onlineSlotPresent(slot);
        if (!there)
            s.owed[slot] = s.sent[slot] = State::kNothing;
        any = any || s.owed[slot] != State::kNothing;
        using Guest = net::OnlineGuest;
        net::onlineSetGuest(static_cast<std::uint8_t>(slot), !there                            ? Guest::None
                                                             : s.owed[slot] != State::kNothing ? Guest::WaitsForHost
                                                             : s.sent[slot] == State::kHub     ? Guest::Hub
                                                             : s.sent[slot] == State::kGame    ? Guest::Enters
                                                                                               : Guest::NotReady);
    }
    if (aom_netRush())  // a guest starts the run itself (net_rush.h)
        for (int slot = 1; slot < net::kMaxPlayers; ++slot)
            if (s.owed[slot] != State::kNothing) {
                s.owed[slot] = State::kNothing;
                s.sent[slot] = State::kGame;
                any = false;
            }
    if (!any || !inPlay())
        return;
    const bool fight = bossStatBootChk() > 0;
    const bool placed = fight ? gStatSaveDataGameFlagChk(29) != 0 : hostStands();
    for (const State::Owed what : {State::kHub, State::kGame}) {
        const bool hub = what == State::kHub;
        if (std::find(std::begin(s.owed), std::end(s.owed), what) == std::end(s.owed) || (!hub && !placed))
            continue;
        m = progress(fight, hub);
        m.flags = static_cast<std::uint8_t>(ruleFlags() | (hub ? net::kWorldHub : 0u));
        for (std::uint8_t slot = 1; slot < net::kMaxPlayers; ++slot)
            if (s.owed[slot] == what) {
                net::onlineSendWorld(m, slot);
                s.owed[slot] = State::kNothing;
                s.sent[slot] = what;
                SDL_Log("[net-world] sent to player %d%s", slot + 1,
                        hub     ? ", for the hub"
                        : fight ? ", in the fight"
                                : "");
            }
    }
}

// ---- a guest ----

// st_opflow's opening before the title runs. The title's cells say already then that its list is open.
inline bool inOpening() {
    return opflowSelector() == 0 && (opFlag() & 1u) == 0;
}

// The title's own list, at rest.
inline bool atTitleList() {
    return opflowSelector() == 0 && !inOpening() && titleMenuOpen() != 0 && titlePadOn() == 1 &&
           titleBonusState() == 0 && titleDemoFinishFlag() == 0 && titleLoadBusy() == 0 &&
           titleLoadFileDoneFlag() == 0 && getFadeValue() == 0.0f && gcGlobal()->pauseGame == 0 &&
           !titleCharacterOpen() && !titleBossRushResultOpen() && !recordsIsOpen() && !achievementsIsOpen() &&
           !modsPageIsOpen();
}

// A page over the title's list, which Back closes: Load Game, Options, Bonus Material and the host's own.
inline bool titlePageUp() {
    return opflowSelector() == 0 && !inOpening() && ::opflowAdvertiseDemoStat() == 0 && titleMenuOpen() != 0 &&
           titleDemoFinishFlag() == 0 && titleLoadFileDoneFlag() == 0 &&
           (titleBonusState() != 0 || titleLoadBusy() != 0 || gcGlobal()->pauseGame != 0 || titleCharacterOpen() ||
            titleBossRushResultOpen() || titleExtraPageOpen());
}

// What stands between the title and its list goes away by itself for a guest: the opening and the ride shown to an idle
// title at once, a page its player has open only when the host is in play.
inline void clearTitle(State& s, bool page) {
    const bool scene = opflowSelector() == 0 && (inOpening() || ::opflowAdvertiseDemoStat() != 0);
    const std::uint32_t now = SDL_GetTicks();
    if ((!scene && !(page && s.called)) || net_puppet::elapsed(now, s.pressedAt) < net_scenes::kPressEveryMs)
        return;
    s.pressedAt = now;
    ::kernel::hostPadPress().bits = scene                                ? ::kernel::PadButton::START
                                    : ::kernel::platform::backIsCircle() ? ::kernel::PadButton::CIRCLE
                                                                         : ::kernel::PadButton::TRIANGLE;
    ::kernel::hostPadPress().ticks = net_scenes::kPressReads;
}

inline void enter(State& s, const net::WorldMsg& m) {
    const bool title = opflowSelector() == 0;
    CheckpointSaveImage* const image = ::checkpointSaveImage();
    std::memcpy(image, m.image.data(), kImageSize);
    // The player keeps its own mask and cloak: the image's are the host's.
    static_assert(kCoopSelect - cell::gamecore::omakeStat < sizeof image->omakeStat);
    std::uint8_t& worn = reinterpret_cast<std::uint8_t*>(&image->omakeStat)[kCoopSelect - cell::gamecore::omakeStat];
    worn = static_cast<std::uint8_t>((worn & 1u) | (net_look::wearOf(net::onlineLook()) << 1));
    vschedGameTime() = image->omakeStat.savedGameTime;
    coop_pickups::readBlock(m.pickups.data(), hashOf(m.image.data()));
    aom_achievementsLoaded();
    net_scenes::state().called = -1;
    net_scenes::state().over = {};
    s.inside = true;
    s.hub = (m.flags & net::kWorldHub) != 0;
    s.powers = (m.flags & net::kWorldPowers) != 0;
    s.hubTicks = 0;
    s.wants = s.asked = s.called = false;
    SDL_Log("[net-world] entering %s from %s, image=0x%08x", s.hub ? "the hub" : "the host's game",
            title ? "the title" : "play", hashOf(m.image.data()));
    if (title) {  // title_loadfile's end with a loaded file
        s.entering = true;
        saveCharacterPending() = net_wear::kCharacters[net::onlineLook().character];
        ::checkPointChangeHorse() = 0;
        titleLoadFileDone(1);
        LoadWaitCancel(1);
        return;
    }
    setNowLoadingMessageDisplayFlag(1);
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_DEBUG_CHECKPOINT_LOAD")));
}

// The camera starts behind the player: once in the hub, the player turns round to face it, so its mask shows.
inline void hubFrame(State& s) {
    if (!s.hub || s.hubTicks >= kTurnAfter || !net_look::playSteady() || net_wear::changing() ||
        ++s.hubTicks < kTurnAfter)
        return;
    const std::int32_t player = GAMEUTIL_get_player_obj();
    const ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player)));
    const auto* const camera = reinterpret_cast<const ::manager::CameraObj*>(get_main_cameraman_camera_obj());
    if (lc == nullptr || camera == nullptr)
        return;
    alignas(16) float at[4];
    std::memcpy(at, ps2ptr<const void>(static_cast<std::uint32_t>(lc->posPtr.addr)), sizeof at);
    const float half = 0.5f * std::atan2(camera->position[0] - at[0], camera->position[2] - at[2]);
    alignas(16) float turn[4] = {0.0f, std::sin(half), 0.0f, std::cos(half)};
    DebugSetObjectGeometry(static_cast<std::uint32_t>(player), turn, at);
    SDL_Log("[net-world] turned to the camera, %.2f degrees", half * 2.0f * 57.2957795f);
}

inline void guestFrame(State& s) {
    const bool title = atTitleList(), ready = title || inPlay(), page = titlePageUp();
    if (s.wants && (title || page))
        titleWaitTime() = 30.0f;  // the demo behind the title does not come between
    if (s.wants)
        clearTitle(s, page);
    net::WorldMsg m;
    for (std::uint8_t from = 0; net::onlineNextWorld(m, from);) {
        if (m.kind == net::WorldKind::Rules) {
            s.powers = (m.flags & net::kWorldPowers) != 0;
            continue;
        }
        if (m.kind == net::WorldKind::Changed) {
            s.wants = s.wants || !s.hub;
            s.called = false;
            continue;
        }
        if (m.image.size() != kImageSize || m.pickups.size() != coop_pickups::kBlockSize)
            continue;
        if (m.kind == net::WorldKind::Saved) {
            if (::kernel::platform::onlineKeepSave() && keepCopy(m))
                note("online_save_kept");
            continue;
        }
        // Not a moment to enter: it asks again at the next, as the host will have gone on by then.
        s.asked = false;
        if (s.wants && ready && ((m.flags & net::kWorldHub) != 0) != s.dressed) {
            enter(s, m);
            return;
        }
        s.called = s.wants && !ready;
    }
    if (s.wants && !s.asked && (ready || (page && !s.called))) {
        s.asked = true;
        net::WorldMsg ask;
        ask.flags = s.dressed ? std::uint8_t{0} : net::kWorldHub;
        SDL_Log("[net-world] asked for %s", s.dressed ? "the host's game" : "the hub");
        net::onlineSendWorld(ask, 0);
    }
}

// This machine's player where it stands, loaded again as a checkpoint is.
inline void loadHere() {
    const net::WorldMsg m = progress(false, false);
    std::memcpy(::checkpointSaveImage(), m.image.data(), kImageSize);
    setNowLoadingMessageDisplayFlag(1);
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_DEBUG_CHECKPOINT_LOAD")));
}

}  // namespace net_world

// For another character: false while it is not a moment for it, as in a fight, a jump or a Boss Rush.
// Name invented: not in the binary
inline bool aom_netRestartHere() {
    namespace nw = net_world;
    static std::uint32_t askedAt = 0;
    if (!nw::inPlay() || aom_netRush() || bossStatBootChk() > 0 || !nw::hostStands() || gcGlobal()->pauseGame != 0 ||
        (askedAt != 0 && net_puppet::elapsed(SDL_GetTicks(), askedAt) < nw::kNoteMs))
        return false;
    askedAt = SDL_GetTicks() | 1u;
    nw::state().hubTicks = 0;
    SDL_Log("[net-world] loaded again here, for another character");
    nw::loadHere();
    return true;
}

// memoryCardSaveScript: this machine's game is the host's, so only the host saves it.
// Name invented: not in the binary
inline bool aom_netHostSaves() {
    if (!net_world::state().inside)
        return false;
    net_world::note("online_host_saves");
    return true;
}

// gStatMcSave, before it writes: the hash of the save this one takes the place of; 0: none. The card manager has cleared
// that save's record by then, so what tells it from a deleted one is the block co-op keeps beside it.
// Name invented: not in the binary
inline std::uint32_t aom_netSaveHash(std::int32_t slot) {
    namespace nw = net_world;
    if (!::kernel::platform::onlineOn() || slot < 0 || slot >= nw::kSlots)
        return 0;
    const net_world::fs::path folder = nw::cardFolder(::kernel::mcHostPage());
    const std::vector<std::uint8_t> file = nw::readFile(nw::mainFile(folder)),
                                    blocks = nw::readFile(nw::pickupFile(folder));
    if (file.size() != nw::kFileSize || blocks.size() != nw::kSlots * coop_pickups::kBlockSize)
        return 0;
    std::uint32_t head[3];
    std::memcpy(head, blocks.data() + static_cast<std::size_t>(slot) * coop_pickups::kBlockSize, sizeof head);
    const std::uint32_t hash = nw::hashOf(file.data() + nw::imageAt(slot));
    return head[0] == coop_pickups::kBlockMagic && head[2] == hash ? hash : 0u;
}

// saveDeleteStep: a save was deleted from the current card.
// Name invented: not in the binary
inline void aom_netSaveDeleted(std::int32_t slot) {
    namespace nw = net_world;
    const net_world::fs::path folder = nw::cardFolder(::kernel::mcHostPage());
    std::error_code ec;
    if (slot >= 0 && slot < nw::kSlots && ::kernel::platform::onlineOn() &&
        net_world::fs::exists(nw::pickupFile(folder), ec))
        nw::writePickups(folder, slot, std::vector<std::uint8_t>(coop_pickups::kBlockSize, 0));
}

// After gStatMcSave wrote a slot: what co-op adds, and for the guests who keep copies the save itself.
// Name invented: not in the binary
inline void aom_netSaved(std::int32_t slot, std::uint32_t replaces) {
    namespace nw = net_world;
    if (!::kernel::platform::onlineOn() || ::kernel::platform::coopSession() || slot < 0 || slot >= nw::kSlots)
        return;
    const std::uint8_t* const image = reinterpret_cast<const std::uint8_t*>(::checkpointSaveImage());
    net::WorldMsg m;
    m.kind = net::WorldKind::Saved;
    m.replaces = replaces;
    m.image.assign(image, image + nw::kImageSize);
    m.pickups.resize(coop_pickups::kBlockSize);
    coop_pickups::writeBlock(m.pickups.data(), nw::hashOf(image));
    nw::writePickups(nw::cardFolder(::kernel::mcHostPage()), slot, m.pickups);
    if (net::onlineLocalSlot() == 0)
        net::onlineSendWorld(m, net::kNoSlot);
}

// After gStatMcLoad read a slot: what co-op adds to it.
// Name invented: not in the binary
inline void aom_netSaveLoaded(std::int32_t slot) {
    namespace nw = net_world;
    if (!::kernel::platform::onlineOn() || ::kernel::platform::coopSession() || slot < 0 || slot >= nw::kSlots)
        return;
    std::vector<std::uint8_t> file = nw::readFile(nw::pickupFile(nw::cardFolder(::kernel::mcHostPage())));
    file.resize(nw::kSlots * coop_pickups::kBlockSize, 0);
    const bool got =
        coop_pickups::readBlock(file.data() + static_cast<std::size_t>(slot) * coop_pickups::kBlockSize,
                                nw::hashOf(reinterpret_cast<const std::uint8_t*>(::checkpointSaveImage())));
    SDL_Log("[net-world] load slot=%d: %s", slot, got ? "fruit and lizards from the record" : "no record");
}

// While true, nothing of this machine's game goes to the others, and nothing of theirs comes in.
// Name invented: not in the binary
inline bool aom_netApart() {
    const net_world::State& s = net_world::state();
    const std::uint8_t me = net::onlineSessionSlot();
    return me > 0 && me < net::kMaxPlayers && (!s.inside || s.hub);
}

// Online masks and cloaks only change how a player looks, unless the host lets them have their powers.
// Name invented: not in the binary
bool aom_netWearPowerless() {
    const net_world::State& s = net_world::state();
    return ::kernel::platform::onlineOn() && (::gstatTimeAttackMode() == 0 || aom_netRush()) &&
           !(s.inside ? s.powers : ::kernel::platform::onlineItemPowers());
}

// The Skins window: this machine's player is in the hub, and asks to be let into the host's game.
// Name invented: not in the binary
inline bool aom_netInHub() {
    return net_world::state().hub;
}

// aom_coopDownHud, each frame of play: a line for this machine's player, for as long as it shows, and one under it;
// else "".
// Name invented: not in the binary
inline std::string aom_netWorldNote(std::string& under) {
    net_world::State& s = net_world::state();
    if (s.note == nullptr) {
        if (!s.hub || s.wants)
            return "";
        under = pauseSaveText::text("online_hub_hint");
        return pauseSaveText::text("online_hub_title");
    }
    const std::uint32_t now = SDL_GetTicks();
    if (s.noteSince == 0)
        s.noteSince = now | 1u;
    if (net_puppet::elapsed(now, s.noteSince) > (s.noteOf[1] != 0 ? 1u : 2u) * net_world::kNoteMs) {
        s.note = nullptr;
        return "";
    }
    std::string line = pauseSaveText::text(s.note);
    const auto fill = [&line](const char* name, const std::string& with) {
        if (const std::size_t at = line.find(name); at != std::string::npos)
            line.replace(at, std::strlen(name), with);
    };
    fill("{n}", std::to_string(s.noteOf[0]));
    fill("{m}", std::to_string(s.noteOf[1]));
    if (std::uint32_t row = 0; std::strcmp(s.note, "online_glider") == 0) {
        constexpr int kGlider = 24;
        fill("{item}", itemMenu::rowName(itemMenu::tableRowOf(kGlider, row), ::manager::menuui::menuTextLanguage()));
        const itemMenu::ItemDef* const def = itemMenu::defOf(kGlider);
        under = itemMenu::effectLine({kGlider, itemMenu::kOther, def}, 0);
    }
    return line;
}

// aom_netFrame, once a tick.
// Name invented: not in the binary
inline void aom_netWorldFrame() {
    namespace nw = net_world;
    nw::State& s = nw::state();
    const std::uint8_t me = net::onlineSessionSlot();
    const bool guest = me > 0 && me < net::kMaxPlayers;
    const std::int32_t selector = opflowSelector();
    if ((selector == 0) != (s.selectorWas == 0)) {
        if (selector == 0) {
            if (s.inside)
                SDL_Log("[net-world] left the host's game");
            s.inside = s.hub = false;
        } else if (!s.entering) {
            if (selector == 1 && !::kernel::platform::coopSession())
                coop_pickups::reset("new game");
            if (me == 0)
                net::onlineSendWorld({net::WorldKind::Changed, 0, {}, {}}, net::kNoSlot);
            s.wants = guest;  // its own game: the host's takes its place
        }
        s.entering = false;
        s.selectorWas = selector;
    }
    if (guest != s.guestWas) {
        s.guestWas = guest;
        s.wants = guest;
        s.asked = s.dressed = s.called = false;
        s.hub = s.hub && guest;
        s.powersTold = -1;
    }
    if (me == 0)
        nw::hostFrame(s);
    else if (guest)
        nw::guestFrame(s);
    if (guest && net::onlineTakeEnterWorld()) {
        s.wants = true;
        s.dressed = s.dressed || s.hub;
    }
    nw::hubFrame(s);
    CameraOptionsBackend::inHub() = s.hub;
    net::onlineSetApart(aom_netApart());
    net::onlineSetMenu(s.hub && gcGlobal()->pauseGame != 0);
    using World = net::OnlineWorld;
    net::onlineSetWorld(!guest     ? World::None
                        : !s.wants ? (s.hub      ? World::Hub
                                      : s.inside ? World::Inside
                                                 : World::Left)
                                   : (selector == 0 ? World::WaitsHere : World::Waiting),
                        guest && s.wants && !nw::atTitleList() && !nw::inPlay() && (!nw::titlePageUp() || s.called));
}

}  // namespace gamecore
