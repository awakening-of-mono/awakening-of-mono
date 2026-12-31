// Co-op game type (PC upgrade, setting coop; no PS2 equivalent): the co-op session the title's Co-op list
// starts, and the record of P2's growth kept beside each co-op save.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>
#include <vector>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"
#include "coop_pickups.h"
#include "../../kernel/platform/coop_devices_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/save/mc_backend.h"
#include "coop_character.h"

namespace gamecore {

std::int32_t getGameHardMode();  // save/save_data.h

namespace coop_session_detail {

inline constexpr std::uint32_t kMagic = 0x434D4F41u;  // "AOMC"
inline constexpr std::uint32_t kVersion = 3;  // 2: the loadout blocks after the pickup blocks; 3: the difficulty byte
inline constexpr int kSlots = 10;             // the main data file's slots (slot * 0x5800 + 0xC00)
inline constexpr std::size_t kRecordSize = 32;
inline constexpr std::uintptr_t kImage = cell::gamecore::checkpointSaveImage;  // the checkpoint / card image
inline constexpr std::size_t kImageSize = 0x3C90u;

struct Record {
    std::uint32_t magic, version, imageHash;
    float maxHp, maxGrip;
    std::uint32_t character[2];  // each player's pick, aom_coopCharacterHashes (0: none, a record written before)
    std::uint8_t p2Look;  // skins: P2's rider look in a mixed pair (0 story, 1 clean, 2 corrupted; 0 in older records)
    // Version 3: the co-op difficulty, 1 Co-op Hard, 0 Co-op Normal (the game's Hard Mode flag is in the save image).
    // Older records were played with the Co-op Hard rules and read as 1.
    std::uint8_t coopHard;
    std::uint8_t zero[2];
};

inline std::uint8_t lookCode(const std::string& look) {
    return look == "clean" ? 1u : look == "corrupted" ? 2u : 0u;
}
inline std::string lookName(std::uint8_t code) {
    return code == 1u ? "clean" : code == 2u ? "corrupted" : "";
}
static_assert(sizeof(Record) == kRecordSize, "co-op save record is 32 bytes");

// Version 2: per slot, P2's omake SELECT bits (its loadout), after the ten pickup blocks.
inline constexpr std::size_t kLoadoutSize = 16;
static_assert(kCoopSelectSize <= kLoadoutSize, "the SELECT bits fit the loadout block");
inline std::size_t loadoutOffset(std::int32_t slot) {
    return kSlots * (kRecordSize + coop_pickups::kBlockSize) + static_cast<std::size_t>(slot) * kLoadoutSize;
}

inline std::uint32_t imageHash() {
    const std::uint8_t* p = reinterpret_cast<const std::uint8_t*>(kImage);
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < kImageSize; ++i)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

// <card>/<save directory>/coop.dat, the save directory named as the binary names it (MANAGER .data 0x403293C8).
inline std::filesystem::path recordPath() {
    const char* const dir = ::kernel::ps2mem::ps2ptr<const char>(cell::manager::mcSaveDirName);
    return ::kernel::mcHostRoot() / dir / "coop.dat";
}

}  // namespace coop_session_detail

// The title's Co-op list chose New Game (loading false) or Load Game: co-op is on from here and the card is
// the co-op one. P2's growth starts empty (P2 starts as a copy of P1); a load sets it from the record.
inline void aom_coopSessionBegin(bool loading) {
    ::kernel::platform::coopSession() = true;
    ::kernel::platform::coop_join::reset("session begin");  // the players claim their devices again
    coopGrowth()[1] = CoopGrowth{};
    coopLoadout()[1] = CoopLoadout{};
    ::kernel::platform::coopHardDifficulty() = true;  // until the New Game popup or the loaded record sets it
    aom_coopCharacterBegin();
    coop_pickups::reset(loading ? "session load" : "session new game");
    SDL_Log("[coop] session on (%s), card %s", loading ? "load" : "new game",
            ::kernel::platform::dataPathToUtf8(::kernel::mcHostRoot()).c_str());
}

// The title menu started again, or its Load Game was left: the session ends. P2 and horse 2 go, unless the
// coop setting keeps co-op on.
inline void aom_coopSessionEnd(const char* why) {
    if (!::kernel::platform::coopSession())
        return;
    ::kernel::platform::coopSession() = false;
    ::kernel::platform::coop_join::reset(why);  // the pads' default lights back
    aom_coopCharacterEnd();
    if (!::kernel::platform::coopOn()) {
        coop_detail::despawn(why);  // link/bridges/coop_second_pair.h
        coopUnregisterPlayer(1);
        ::kernel::platform::coop::ViewState& v = ::kernel::platform::coop::view();
        v.split = false;
        v.player = 0;
        v.settled = 0;
        v.picture = v.pictureShow = false;
    }
    coopGrowth()[1] = CoopGrowth{};
    coopLoadout()[1] = CoopLoadout{};
    ::kernel::platform::coopHardDifficulty() = true;
    SDL_Log("[coop] session off (%s)", why);
}

inline void aom_coopShrineSaved(std::int32_t slot);  // link/bridges/coop_shrine.h

// After gStatMcSave wrote `slot` (result 0) in the session: P2's max HP and grip, bound to that image.
inline void aom_coopSaveRecordWrite(std::int32_t slot) {
    namespace D = coop_session_detail;
    if (!::kernel::platform::coopSession() || slot < 0 || slot >= D::kSlots)
        return;
    aom_coopShrineSaved(slot);
    float maxHp = 0.0f, maxGrip = 0.0f;
    if (!coopMaxHpGrip(1, maxHp, maxGrip)) {
        const float* fw = coopFWork();  // P2 not spawned yet: what its registration would copy
        if (fw == nullptr)
            return;
        maxHp = fw[0x0B];
        maxGrip = fw[0x0C];
    }
    const std::filesystem::path path = D::recordPath();
    std::vector<std::uint8_t> file(D::loadoutOffset(D::kSlots), 0);
    if (!::kernel::mcHostReadRecords(path, file.data(), file.size())) {
        SDL_Log("[coop] save record: cannot read %s", ::kernel::platform::dataPathToUtf8(path).c_str());
        return;
    }
    D::Record rec{D::kMagic, D::kVersion, D::imageHash(), maxHp, maxGrip, {}, 0, 0, {}};
    aom_coopCharacterHashes(rec.character);
    rec.p2Look = D::lookCode(::kernel::riderLookChoiceP2());
    rec.coopHard = ::kernel::platform::coopHardDifficulty() ? 1u : 0u;
    std::memcpy(file.data() + static_cast<std::size_t>(slot) * D::kRecordSize, &rec, D::kRecordSize);
    coop_pickups::writeBlock(file.data() + D::kSlots * D::kRecordSize +
                                 static_cast<std::size_t>(slot) * coop_pickups::kBlockSize,
                             rec.imageHash);
    std::uint8_t select[kCoopSelectSize];
    coopSelectBits(1, select);
    std::memset(file.data() + D::loadoutOffset(slot), 0, D::kLoadoutSize);
    std::memcpy(file.data() + D::loadoutOffset(slot), select, kCoopSelectSize);
    coopLogLoadout(1, "saved");
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
        if (!out) {
            SDL_Log("[coop] save record: cannot write %s", ::kernel::platform::dataPathToUtf8(tmp).c_str());
            return;
        }
    }
    ::kernel::mcHostSaveStep("co-op record made");
    std::error_code ec;
    ::kernel::mcHostRetry([&] {
        std::filesystem::rename(tmp, path, ec);
        return !ec;
    });
    ::kernel::mcHostSaveStep("co-op record in place");
    SDL_Log("[coop] save record slot=%d: P2 max HP %.1f grip %.1f, co-op %s, image=0x%08x -> %s%s",
            static_cast<int>(slot), maxHp, maxGrip, rec.coopHard != 0 ? "hard" : "normal", rec.imageHash,
            ::kernel::platform::dataPathToUtf8(path).c_str(), ec ? " (rename failed)" : "");
}

// After gStatMcLoad read `slot` (result 0) in the session: P2's growth from the record when it was written
// for this image; otherwise P2 starts as a copy of P1.
inline void aom_coopSaveRecordRead(std::int32_t slot) {
    namespace D = coop_session_detail;
    if (!::kernel::platform::coopSession() || slot < 0 || slot >= D::kSlots)
        return;
    const bool joinPicks = std::exchange(coop_character_detail::state().joinPicks, false);
    coopGrowth()[1] = CoopGrowth{};
    coopLoadout()[1] = CoopLoadout{};
    const std::filesystem::path path = D::recordPath();
    {
        std::uint8_t block[coop_pickups::kBlockSize] = {};
        std::ifstream pin(path, std::ios::binary);
        if (pin)
            pin.seekg(static_cast<std::streamoff>(D::kSlots * D::kRecordSize +
                                                  static_cast<std::size_t>(slot) * coop_pickups::kBlockSize));
        const bool got = pin && pin.read(reinterpret_cast<char*>(block), sizeof block) &&
                         coop_pickups::readBlock(block, D::imageHash());
        SDL_Log("[coop-pickup] load slot=%d: %s", static_cast<int>(slot),
                got ? "pickup state from the record" : "no pickup record for this image");
    }
    D::Record rec{};
    std::ifstream in(path, std::ios::binary);
    if (in)
        in.seekg(static_cast<std::streamoff>(slot) * static_cast<std::streamoff>(D::kRecordSize));
    if (!in || !in.read(reinterpret_cast<char*>(&rec), D::kRecordSize) || rec.magic != D::kMagic || rec.version < 1 ||
        rec.version > D::kVersion) {
        SDL_Log("[coop] load record slot=%d: none, P2 starts as P1", static_cast<int>(slot));
        return;
    }
    const std::uint32_t h = D::imageHash();
    if (rec.imageHash != h) {
        SDL_Log("[coop] load record slot=%d: written for image 0x%08x, loaded 0x%08x; P2 starts as P1",
                static_cast<int>(slot), rec.imageHash, h);
        return;
    }
    coopGrowth()[1] = {true, rec.maxHp, rec.maxGrip};
    ::kernel::platform::coopHardDifficulty() = rec.version < 3 || rec.coopHard != 0;
    if (!joinPicks)
        aom_coopCharacterFromRecord(rec.character);
    ::kernel::riderLookChoiceP2() = D::lookName(rec.p2Look);
    if (::kernel::skinsOn() && coopMixedCharacters())
        SDL_Log("[skins] co-op load slot=%d: P2 plays the %s look (its parts at P2's spawn)", static_cast<int>(slot),
                rec.p2Look != 0 ? D::lookName(rec.p2Look).c_str() : "story");
    if (rec.version >= 2) {
        std::uint8_t block[D::kLoadoutSize] = {};
        in.clear();
        in.seekg(static_cast<std::streamoff>(D::loadoutOffset(slot)));
        if (in.read(reinterpret_cast<char*>(block), sizeof block)) {
            CoopLoadout& l = coopLoadout()[1];
            l.set = true;
            std::memcpy(l.select, block, kCoopSelectSize);
            coopLogLoadout(1, "loaded");
        }
    }
    SDL_Log("[coop] load record slot=%d: P2 max HP %.1f grip %.1f, co-op %s (record v%u, hard mode %d)",
            static_cast<int>(slot), rec.maxHp, rec.maxGrip,
            ::kernel::platform::coopHardDifficulty() ? "hard" : "normal", rec.version,
            static_cast<int>(getGameHardMode()));
}

}  // namespace gamecore

#include "coop_join.h"  // the join screen, before play
