// Online co-op (PC upgrade, setting online): the players hear each other call, shout and gasp. A player's voice is a
// sound its own machine asks for, which a puppet never does: that machine sends the sound's name, and the others play it
// on the puppet, with the voice of that player's character (coop_voice.h).
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <SDL.h>
#include "../../kernel/sound/others_voices_backend.h"
#include "../../kernel/sound/snd_sep_player_struct.h"
#include "coop_voice.h"
#include "net_colossus.h"

namespace gamecore {
namespace net_voice {

namespace coop = ::kernel::platform::coop;
namespace net = ::kernel::net;
using ::kernel::ps2mem::ps2ptr;

inline constexpr const char* kSoundTypes[] = {"_SeList"};
inline constexpr std::uint32_t kLongestMs = 6000;

struct Playing {
    int slot = 0;           // the co-op slot of who speaks
    std::uint32_t obj = 0;  // its body
    std::uint32_t record = 0;
    std::int32_t node = 0;
    std::uint32_t since = 0;
};
inline std::vector<Playing>& playing() {
    static std::vector<Playing> p;
    return p;
}

inline ::kernel::SndSepPlayer* recordOf(const Playing& p) {
    auto* const r = ps2ptr<::kernel::SndSepPlayer>(p.record);
    const int i = coop_voice_detail::recordIndex(p.record);
    return i >= 0 && r->state != ::kernel::kSndSepFree && r->node == p.node &&
                   ::kernel::isOthersVoice(static_cast<std::uint32_t>(i), p.node)
               ? r
               : nullptr;
}

inline void play(const net::VoiceMsg& m, std::uint32_t now) {
    const int slot = net_puppet::coopSlotOf(m.slot);
    const std::uint32_t obj = slot > 0 ? coop::playerObject(slot) : 0u;
    if (obj == 0 || (::__gameMode() & 1) != 0 || gcGlobal()->pauseGame != 0)
        return;
    const std::uint32_t node = net_colossus::recordOf(kSoundTypes, {m.sheet, m.row});
    if (node == 0)
        return;
    const std::uint32_t group = ps2ptr<const ::manager::SeNodeRec>(node)->flags & ::manager::kSeNodeSeqIdxMask;
    for (const Playing& p : playing())
        if (::kernel::SndSepPlayer* const r = p.slot == slot ? recordOf(p) : nullptr;
            r != nullptr && (ps2ptr<const ::manager::SeNodeRec>(static_cast<std::uint32_t>(p.node))->flags &
                             ::manager::kSeNodeSeqIdxMask) == group)
            ::kernel::sndSepStopReq(r);
    static const std::uintptr_t mem = ::kernel::ps2mem::createPartition(sizeof(::manager::GeometryPointer), 0x10);
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(mem), static_cast<std::int32_t>(obj), 0,
        const_cast<float*>(&::IdentityQuaternion[0]), const_cast<float*>(&::ZeroPoint[0]));
    std::int32_t record = 0;
    {
        const coop::Scope scope(slot);
        ::kernel::othersVoices().asking = true;
        record = ::manager::sePlay3D(static_cast<std::int32_t>(node), static_cast<std::uint32_t>(mem), 0u, 0u);
        ::kernel::othersVoices().asking = false;
    }
    if (record != 0)
        playing().push_back({slot, obj, static_cast<std::uint32_t>(record), static_cast<std::int32_t>(node), now});
    if (net_puppet::state().measure)
        SDL_Log("[net-voice] player %d speaks: row %u%s", m.slot + 1, m.row, record != 0 ? "" : ", not played");
}

}  // namespace net_voice
// aom_netFrame, once the others' bodies are settled: plays what they said, and lets go of a body that is gone.
// Name invented: not in the binary
inline void aom_netVoiceFrame(std::uint32_t now) {
    namespace nv = net_voice;
    std::vector<nv::Playing>& all = nv::playing();
    for (nv::Playing& p : all) {
        ::kernel::SndSepPlayer* const r = nv::recordOf(p);
        if (r == nullptr)
            p.record = 0;
        else if (nv::coop::playerObject(p.slot) != p.obj)
            r->control &= ~::kernel::kSndSepControlFollowGeometry;
        else if (net_puppet::elapsed(now, p.since) > nv::kLongestMs)
            ::kernel::sndSepStopReq(r);
    }
    all.erase(std::remove_if(all.begin(), all.end(), [](const nv::Playing& p) { return p.record == 0; }), all.end());
    for (net::VoiceMsg m; net::onlineNextVoice(m);)
        nv::play(m, now);
}

}  // namespace gamecore

// aom_coopVoiceLink: this machine's player speaks with sound `node`. The gasps of a weak grip go on until the game stops
// them, and only that player's machine would know when.
// Name invented: not in the binary
inline void aom_netVoiceSpoken(std::int32_t node) {
    namespace nv = ::gamecore::net_voice;
    namespace np = ::gamecore::net_puppet;
    namespace net = ::kernel::net;
    if (!np::on() || (::__gameMode() & 1) != 0 || net::onlineLocalSlot() >= net::kMaxPlayers)
        return;
    const std::uint32_t tired = ::kernel::xff_import::resolveImport("SeList_grip_alert_vo");
    if (tired != 0 && static_cast<std::int32_t>(::kernel::xff_import::rd32(tired)) == node)
        return;
    const net::RecordKey k = ::gamecore::net_colossus::keyOf(nv::kSoundTypes, static_cast<std::uint32_t>(node));
    if (k.sheet == 0)
        return;
    net::onlineSendVoice({net::onlineLocalSlot(), k.sheet, k.row});
    if (np::state().measure)
        SDL_Log("[net-voice] spoke: row %u", k.row);
}
