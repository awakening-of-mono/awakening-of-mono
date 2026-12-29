// Co-op (PC upgrade, setting coop; no PS2 equivalent): P2 speaks with its own character's voice bank, and the
// reverb bit follows P1's camera.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <SDL.h>
#include "../../kernel/io/character_voice_backend.h"
#include "../../manager/audio/se_node_struct.h"
#include "../../kernel/sound/iop/sg2iop_state.h"
#include "../../kernel/sound/others_voices_backend.h"
#include "../../kernel/sound/spu2_backend.h"
#include "coop_character.h"

namespace gamecore {

namespace coop_voice_detail {

inline bool diag() {
    static int s = -1;
    if (s < 0) {
        const char* v = std::getenv("AOM_DIAG_COOPVOICE");
        s = (v != nullptr && *v != 0 && *v != '0') ? 1 : 0;
    }
    return s != 0;
}

inline std::uint32_t rd(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a);
}

// The second bank: P2's character's com_v.bd in SPU2 RAM behind its own SndVabSlot and vab record, over the HD
// of com_v's slot.
struct Bank {
    std::string key;  // P1's character, P2's, language: the bank is rebuilt when it changes
    bool tried = false;
    std::uint32_t slot1 = 0, slot2 = 0, spu = 0;
    std::vector<std::uint8_t> bytes;
};
inline Bank& bank() {
    static Bank b;
    return b;
}

// Records whose request was P2's, until their first tick binds them (sndSepReq's 32 records), with the node
// each was requested for: a later sePlay on a record whose P2 request never bound is not P2's.
inline std::uint32_t& p2Records() {
    static std::uint32_t m = 0;
    return m;
}
inline std::uint32_t* p2Nodes() {
    static std::uint32_t n[32] = {};
    return n;
}

// Records player 1 has asked for on an object, until their first tick.
inline std::uint32_t& ownRecords() {
    static std::uint32_t m = 0;
    return m;
}

inline int recordIndex(std::uint32_t rec) {
    const std::uint32_t i = (rec - cell::kernel::sndSepRecBase) / 112u;
    return (rec >= cell::kernel::sndSepRecBase && i < 32u) ? static_cast<int>(i) : -1;
}

// com_v.bd as `name` speaks it in the language in force: the bank in force for P1's character, a converted
// character's own tex 0 copy, else the disc's (Wander's, also a character without a voice patch).
inline std::vector<std::uint8_t> bankOf(const std::string& name) {
    namespace ch = ::kernel::character;
    if (name == coop_character_detail::inForce())
        return titleChar::voiceBank();
    const std::uint32_t lang = static_cast<std::uint32_t>(std::clamp<std::int32_t>(sheetFsLanguageCode, 1, 5));
    std::vector<std::uint8_t> blob;
    if (name != "wander") {
        char fn[32];
        std::snprintf(fn, sizeof fn, "t%04d_%u.bin", ch::kVoiceTex, lang);  // the converter's convertVoice names
        std::ifstream f(::kernel::NicoOverlay::characterFolder(name) / fn, std::ios::binary);
        blob.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    if (blob.empty()) {
        ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
        std::lock_guard<std::recursive_mutex> lock(o.mu);
        if (::kernel::nicoDisc().path.empty())
            return {};
        if (!o.haveHeader) {
            o.haveHeader = o.readHeader();
            o.nicoSize = ::kernel::nicoDisc().size();
        }
        if (!o.haveHeader || static_cast<std::uint32_t>(ch::kVoiceTex) >= o.texGrpCnt)
            return {};
        std::uint32_t pair[2] = {};
        if (::kernel::nicoDisc().read(o.discPairsOffset() + 8u * o.rawGrpCnt + 40u * ch::kVoiceTex + 8u * (lang - 1u),
                                      pair, 8) != 8)
            return {};
        blob.resize(pair[1]);
        if (::kernel::nicoDisc().read(static_cast<std::uint64_t>(pair[0]) * 2048u, blob.data(), blob.size()) !=
            blob.size())
            return {};
    }
    size_t at = 0, n = 0;
    if (!ch::groupSubFileRange(blob.data(), blob.size(), ch::kVoiceFile, at, n))
        return {};
    return std::vector<std::uint8_t>(blob.begin() + static_cast<std::ptrdiff_t>(at),
                                     blob.begin() + static_cast<std::ptrdiff_t>(at + n));
}

// The SndVabSlot whose BD in SPU2 RAM is `bd` (com_v's), or 0.
inline std::uint32_t slotHolding(const std::vector<std::uint8_t>& bd, std::uint32_t except) {
    namespace spu = ::kernel::spu2;
    for (std::uint32_t i = 0; i < 20u; ++i) {
        const std::uint32_t slot = cell::kernel::sndVabSlots + i * 28u;
        const std::uint32_t base = rd(slot + 0x10u);
        if (slot == except || (rd(slot) & 1u) == 0 || static_cast<std::int32_t>(rd(slot + 4u)) < 0 || base == 0 ||
            rd(slot + 0x14u) != bd.size() || base + bd.size() > spu::kRamBytes)
            continue;
        if (std::memcmp(spu::state().ram + base, bd.data(), bd.size()) == 0)
            return slot;
    }
    return 0;
}

// The SPU2 map the game uses (every SH_SpuLayout region, * claimed; the open ADPCM stream buffers; both cores'
// reverb work areas), for the log: it fills the console's 2 MB, so P2's bank goes in the host's RAM above it
// (spu2::kPs2RamBytes); 0 when that cannot hold `need` bytes.
inline std::uint32_t freeSpu(std::uint32_t need, std::string& map) {
    namespace spu = ::kernel::spu2;
    char b[96];
    const std::int32_t count = static_cast<std::int32_t>(rd(cell::manager::seRegionCount));
    const std::uint32_t table = rd(cell::manager::seRegionTable);
    for (std::int32_t i = 0; table != 0 && i < count; ++i) {
        const std::uint32_t desc = rd(table + static_cast<std::uint32_t>(i) * 8u + 4u);
        const std::uint32_t base = rd(desc), size = rd(desc + 4u) << 10;
        std::snprintf(b, sizeof b, " region%d 0x%06x+0x%05x%s", i, base, size,
                      rd(table + static_cast<std::uint32_t>(i) * 8u) != 0 ? "*" : "");
        map += b;
    }
    for (std::uint32_t c = 0; c < 2u; ++c)
        for (std::uint32_t v = 0; v < 24u; ++v) {
            const auto* sv = ::kernel::iop::iopPtr<::kernel::sg2iopm1::StreamVoice>(
                ::kernel::sg2iopm1::at(0x7218u + v * 36u + c * 864u));
            if (sv->spuSize <= 0)
                continue;
            std::snprintf(b, sizeof b, " stream%u.%u 0x%06x+0x%05x", c, v, static_cast<unsigned>(sv->spuStart),
                          static_cast<unsigned>(sv->spuSize));
            map += b;
        }
    for (int c = 0; c < spu::kCores; ++c) {
        std::snprintf(b, sizeof b, " reverb%d 0x%06x..0x%06x", c, spu::state().core[c].esa, spu::state().core[c].eea);
        map += b;
    }
    return spu::kPs2RamBytes + need <= spu::kRamBytes ? spu::kPs2RamBytes : 0u;
}

// Player 2's character, online that of the first other player who does not play this machine's.
inline std::string secondCharacter() {
    namespace C = ::kernel::platform::coop;
    for (int slot = 1; slot < C::kMaxPlayers; ++slot)
        if (C::isRemote(slot) && C::playerObject(slot) != 0 && coopCharacter(slot) != coop_character_detail::inForce())
            return coopCharacter(slot);
    return coopCharacter(1);
}

// The second bank for this session, built on first need; 0 when P2 speaks as P1 or there is no room.
inline std::uint32_t ensure() {
    namespace spu = ::kernel::spu2;
    Bank& k = bank();
    const std::string p1 = coop_character_detail::inForce(), p2 = secondCharacter();
    const std::string key = p1 + "|" + p2 + "|" + std::to_string(sheetFsLanguageCode);
    if (key != k.key) {
        if (k.slot2 != 0) {
            auto* slot = ::kernel::ps2mem::ps2ptr<::kernel::SndVabSlot>(k.slot2);
            ::kernel::sndVabHDClose(slot);
            ::kernel::sndVabDelete(slot);
        }
        k = Bank{};
        k.key = key;
    }
    if (k.slot2 != 0) {
        // A character switch rewrites every SPU2 copy of the old bank (titleChar::swapVoiceBank): put it back.
        if (std::memcmp(spu::state().ram + k.spu, k.bytes.data(), k.bytes.size()) != 0)
            spu::ramWrite(k.spu, k.bytes.data(), static_cast<std::uint32_t>(k.bytes.size()));
        return k.slot2;
    }
    if (k.tried || p1 == p2)
        return 0;
    k.tried = true;
    const std::vector<std::uint8_t> mine = titleChar::voiceBank();
    std::vector<std::uint8_t> theirs = bankOf(p2);
    if (mine.empty() || theirs.size() != mine.size() || theirs == mine) {
        SDL_Log("[coop-voice] P2 (%s) speaks with P1's bank (%s): %s", p2.c_str(), p1.c_str(),
                theirs == mine ? "the same com_v.bd" : "no second com_v.bd");
        return 0;
    }
    k.slot1 = slotHolding(mine, 0);
    std::string map;
    const std::uint32_t at = freeSpu(static_cast<std::uint32_t>(theirs.size()), map);
    if (k.slot1 == 0 || at == 0) {
        SDL_Log("[coop-voice] no second bank: com_v slot 0x%08x, SPU2 room 0x%06x;%s", k.slot1, at, map.c_str());
        return 0;
    }
    auto* const srcSlot = ::kernel::ps2mem::ps2ptr<::kernel::SndVabSlot>(k.slot1);
    ::kernel::SndVabSlot* const newSlot = ::kernel::sndVabCreate();
    if (newSlot == nullptr)
        return 0;
    if (::kernel::sndVabHDOpen(newSlot,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(srcSlot->hdData)),
                               srcSlot->hdSize) < 0) {
        ::kernel::sndVabDelete(newSlot);
        SDL_Log("[coop-voice] no second bank: no free SG2 vab record");
        return 0;
    }
    spu::ramWrite(at, theirs.data(), static_cast<std::uint32_t>(theirs.size()));
    newSlot->bdCallback = static_cast<std::int32_t>(at);
    newSlot->bdSize = static_cast<std::int32_t>(theirs.size());
    ::kernel::Sg2VabBdOpen(newSlot->sg2VabId, reinterpret_cast<const std::uint8_t*>(
                                                  static_cast<std::uintptr_t>(static_cast<std::uint32_t>(at))));
    k.slot2 = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(newSlot));
    k.spu = at;
    k.bytes = std::move(theirs);
    SDL_Log("[coop-voice] P2 bank: %s's com_v.bd (%zu bytes, crc %08x) at SPU2 0x%06x, vab %d slot 0x%08x; P1 %s's "
            "(crc %08x) at 0x%06x, vab %d slot 0x%08x;%s",
            p2.c_str(), k.bytes.size(), ::kernel::character::voiceCrc32(k.bytes.data(), k.bytes.size()), at,
            newSlot->sg2VabId, k.slot2, p1.c_str(), ::kernel::character::voiceCrc32(mine.data(), mine.size()),
            static_cast<unsigned>(srcSlot->bdCallback), srcSlot->sg2VabId, k.slot1, map.c_str());
    return k.slot2;
}

// The object a geometry pointer hangs on (type 1: an object's node), else 0.
inline std::uint32_t geoObject(std::uint32_t geo) {
    if (geo == 0 || rd(geo + 0x30u) != 1u)
        return 0;
    return rd(geo);
}

// com_v's size in the language in force: what tells its bank from the others.
inline std::uint32_t voiceBankSize() {
    static std::int32_t lang = -1;
    static std::uint32_t size = 0;
    if (lang != sheetFsLanguageCode || size == 0) {
        lang = sheetFsLanguageCode;
        size = static_cast<std::uint32_t>(titleChar::voiceBank().size());
    }
    return size;
}

inline bool isP2Object(std::uint32_t obj) {
    namespace C = ::kernel::platform::coop;
    if (obj == 0)
        return false;
    if (C::playerOfObject(obj) == 1)
        return true;
    const std::vector<std::int32_t>& o = coop_detail::pair().objects;
    return std::find(o.begin(), o.end(), static_cast<std::int32_t>(obj)) != o.end();
}

}  // namespace coop_voice_detail
}  // namespace gamecore

inline void aom_netVoiceSpoken(std::int32_t node);  // net_voice.h

// sePlay3D, after its record is claimed: a request made in P2's context, or on one of P2's objects, is P2's.
inline void aom_coopVoiceRequest(std::int32_t rec, std::uint32_t geo) {
    namespace D = ::gamecore::coop_voice_detail;
    if (rec == 0 || !::kernel::platform::coopOn())
        return;
    const int i = D::recordIndex(static_cast<std::uint32_t>(rec));
    if (i < 0)
        return;
    namespace C = ::kernel::platform::coop;
    const int by = C::activePlayer();
    const bool p2 = C::isRemote(by) ? ::gamecore::coopCharacter(by) != ::gamecore::coop_character_detail::inForce()
                                    : by == 1 || (!C::isRemote(1) && D::isP2Object(D::geoObject(geo)));
    D::p2Nodes()[i] = static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<const ::kernel::SndSepPlayer>(static_cast<std::uint32_t>(rec))->node);
    ::kernel::othersVoices().node[i] = ::kernel::othersVoices().asking ? static_cast<std::int32_t>(D::p2Nodes()[i]) : 0;
    D::ownRecords() = by == 0 && D::geoObject(geo) != 0 ? D::ownRecords() | 1u << i : D::ownRecords() & ~(1u << i);
    if (p2)
        D::p2Records() |= 1u << i;
    else
        D::p2Records() &= ~(1u << i);
}

// seHandlerNodeLink, the record's bank link: a P2 request on com_v's slot plays through P2's bank.
inline std::uint32_t aom_coopVoiceLink(std::uint8_t* rec, std::uint32_t link) {
    namespace D = ::gamecore::coop_voice_detail;
    const int i = D::recordIndex(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(rec)));
    if (i < 0 || link == 0 || !::kernel::platform::coopOn())
        return link;
    const std::uint32_t node = static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::SndSepPlayer*>(rec)->node);
    const bool p2 = (D::p2Records() & (1u << i)) != 0 && D::p2Nodes()[i] == node;
    D::p2Records() &= ~(1u << i);
    if ((D::ownRecords() & (1u << i)) != 0 && D::p2Nodes()[i] == node && D::rd(link + 0x14u) == D::voiceBankSize())
        aom_netVoiceSpoken(static_cast<std::int32_t>(node));
    D::ownRecords() &= ~(1u << i);
    const std::uint32_t slot2 = p2 ? D::ensure() : 0u;
    const bool swap = slot2 != 0 && link == D::bank().slot1;
    if (D::diag() && (p2 || (D::bank().slot1 != 0 && link == D::bank().slot1))) {
        const std::uint32_t flags = D::rd(node + 8u);
        const std::uint32_t played = swap ? slot2 : link;
        SDL_Log("[coop-voice] f=%u P%d request rec=0x%08x node=0x%08x seq=%u sub=%u: slot 0x%08x vab %d bd 0x%06x%s",
                ::kernel::platform::coop::view().frame, p2 ? 2 : 1,
                static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(rec)), node,
                flags & ::manager::kSeNodeSeqIdxMask,
                (flags >> ::manager::kSeNodeSeqSubIdxShift) & ::manager::kSeNodeSeqSubIdxMask, played,
                static_cast<int>(D::rd(played + 4u)), D::rd(played + 0x10u),
                swap ? " (P2's bank)" : (link == D::bank().slot1 ? " (P1's bank)" : ""));
    }
    return swap ? slot2 : link;
}

// SetCameraReverbFlag: false on a frame that draws P2's half, so the reverb bit stays as P1's camera set it.
inline bool aom_coopReverbFromThisView() {
    namespace C = ::kernel::platform::coop;
    return !(::kernel::platform::coopOn() && C::view().split && C::view().player != 0);
}

// AOM_DIAG_COOPREVERB=1: the reverb bit after each SetCameraReverbFlag, with the half drawn.
inline void aom_coopReverbDiag() {
    static int s = -1;
    if (s < 0) {
        const char* v = std::getenv("AOM_DIAG_COOPREVERB");
        s = (v != nullptr && *v != 0 && *v != '0') ? 1 : 0;
    }
    if (s == 0)
        return;
    namespace C = ::kernel::platform::coop;
    SDL_Log("[coop-reverb] f=%u split=%d half=P%d reverb=%d", C::view().frame, C::view().split ? 1 : 0,
            C::view().player + 1, sg2NicoReverbMode() & 1);
}
