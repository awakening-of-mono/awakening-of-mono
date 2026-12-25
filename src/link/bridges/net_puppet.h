#pragma once
// Online co-op, step 3 (dev settings AOM_NET_HOST / AOM_NET_JOIN with AOM_COOP=1; no PS2 equivalent): this machine's
// player goes out as snapshots, and the co-op second pair's player is the remote player's puppet, its control step
// skipped and its pose written from the interpolated snapshots.
#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/platform/net_online_backend.h"

namespace gamecore {
namespace net_puppet {

using ::kernel::ps2mem::ps2ptr;
namespace net = ::kernel::net;

struct State {
    bool checked = false;
    bool on = false;
    // The motion table: the player's _MotionKind sheets sorted by name, each with its first MotionId.
    std::int32_t tableStage = -1;
    std::uint32_t tableCc = 0;
    struct Sheet {
        std::uint32_t header, first, count, stride;
    };
    std::vector<Sheet> sheets;
    std::uint32_t controlModes[25] = {};
    bool modesResolved = false;
    std::uint32_t lastLogMs = 0, lastTraceMs = 0;
    int motionMisses = 0, motionHits = 0;
    int poses = 0, unparents = 0, frames = 0;
    float yMin = 1e30f, yMax = -1e30f;
    std::uint32_t freeMin = 0xFFFFFFFFu;
    bool worldLogged = false;
};

inline State& state() {
    static State s;
    return s;
}

inline bool on() {
    return state().on;
}

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}

inline std::uint64_t wallMs() {
    using namespace std::chrono;
    return static_cast<std::uint64_t>(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
}

inline std::uint32_t symbolValue(const char* name) {
    std::int32_t v = 0;
    return ::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(name)) == 1 ? static_cast<std::uint32_t>(v) : 0u;
}

// The A-row word a reference field reads its sheet through, or 0 (the BackRef decode).
inline std::uint32_t sheetOfRef(std::uint32_t ref) {
    using ::kernel::ps2mem::isMapped;
    if (!isMapped(ref, 4))
        return 0;
    const std::uint32_t back = rd(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
    if (back == 0 || !isMapped(ref - back, 4))
        return 0;
    const std::uint32_t sh = rd(ref - back);
    return sh != 0 && sh != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) && isMapped(sh, 0x14) ? sh : 0u;
}

inline const char* sheetName(std::uint32_t sh) {
    const std::uint32_t n = ps2ptr<::kernel::SheetHeader>(sh)->name;
    return ::kernel::ps2mem::isMapped(n, 1) ? ps2ptr<const char>(n) : "";
}

// The player's motion sheets: those the transition list's rows (from, kind, to) and the control-mode list's rows
// reference, kept when their type is _MotionKind or _PHMotionKind.
inline void buildMotionTable(const ::manager::CharacterClass* cc, std::int32_t stage) {
    State& s = state();
    s.sheets.clear();
    s.tableStage = stage;
    s.tableCc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc));
    const std::uint32_t kinds[2] = {symbolValue("_MotionKind"), symbolValue("_PHMotionKind")};
    std::vector<std::uint32_t> found;
    auto addRow = [&](std::uint32_t row, std::uint32_t words) {
        for (std::uint32_t w = 0; w < words; ++w) {
            const std::uint32_t sh = sheetOfRef(row + 4u * w);
            if (sh == 0 || std::find(found.begin(), found.end(), sh) != found.end())
                continue;
            const std::uint32_t type = ps2ptr<::kernel::SheetHeader>(sh)->type.addr;
            if (type != 0 && (type == kinds[0] || type == kinds[1]))
                found.push_back(sh);
        }
    };
    auto walk = [&](std::uint32_t listRef, std::uint32_t stride, std::uint32_t words, std::uint32_t cap) {
        const std::uint32_t list = sheetOfRef(listRef);
        if (list == 0)
            return;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(list);
        for (std::uint32_t i = 0; i < h->count && i < cap; ++i)
            addRow(h->dataAdrs + i * stride, words);
    };
    walk(static_cast<std::uint32_t>(cc->crossfadeMotionListRef), sizeof(::manager::MotionOrient), 3, 8192);
    walk(cc->controlMode, 16u, 4, 1024);
    std::sort(found.begin(), found.end(),
              [](std::uint32_t a, std::uint32_t b) { return std::strcmp(sheetName(a), sheetName(b)) < 0; });
    std::uint32_t first = 0;
    for (const std::uint32_t sh : found) {
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sh);
        s.sheets.push_back({sh, first, h->count, h->type->recordSize});
        first += h->count;
    }
    SDL_Log("[net] motion table: stage %d, %zu sheet(s), %u motion(s)", stage, s.sheets.size(), first);
}

inline net::MotionId motionIdOf(std::uint32_t rec) {
    for (const State::Sheet& sh : state().sheets) {
        const std::uint32_t data = ps2ptr<::kernel::SheetHeader>(sh.header)->dataAdrs;
        if (rec >= data && rec < data + sh.count * sh.stride && (rec - data) % sh.stride == 0) {
            const std::uint32_t id = sh.first + (rec - data) / sh.stride;
            return id < net::kNoMotion ? static_cast<net::MotionId>(id) : net::kNoMotion;
        }
    }
    return net::kNoMotion;
}

inline std::uint32_t motionRecordOf(net::MotionId id) {
    for (const State::Sheet& sh : state().sheets)
        if (id >= sh.first && id < sh.first + sh.count)
            return ps2ptr<::kernel::SheetHeader>(sh.header)->dataAdrs + (id - sh.first) * sh.stride;
    return 0;
}

// The table follows this machine's player (both machines load the same player stages).
inline void refreshMotionTable(const ::manager::CharacterClass* cc) {
    const std::int32_t stage = static_cast<std::int32_t>(rd(cell::gamecore::playerCharaStage));
    State& s = state();
    if (stage != s.tableStage || static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc)) != s.tableCc)
        buildMotionTable(cc, stage);
}

inline std::uint8_t controlModeIndex(std::uint32_t mode) {
    State& s = state();
    if (!s.modesResolved) {
        static const char* const kNames[25] = {"ControlMode_PLAYER_DEFAULT",
                                               "ControlMode_PLAYER_FALL",
                                               "ControlMode_PLAYER_GRIP1",
                                               "ControlMode_PLAYER_GRIP2",
                                               "ControlMode_PLAYER_GRIP2_Y_REVISE",
                                               "ControlMode_PLAYER_GRIP2_Y_REVISE_START",
                                               "ControlMode_PLAYER_HANG_AFTER_FALL",
                                               "ControlMode_PLAYER_JUMP",
                                               "ControlMode_PLAYER_JUMP_ATTACK",
                                               "ControlMode_PLAYER_JUMP_WATER",
                                               "ControlMode_PLAYER_RUN_FALL",
                                               "ControlMode_PLAYER_TUMBLE_FALL",
                                               "ControlMode_PLAYER_FAINT",
                                               "ControlMode_PLAYER_DUMMY",
                                               "ControlMode_PLAYER_SWIM",
                                               "ControlMode_PLAYER_RIDING",
                                               "ControlMode_PLAYER_GRIP1_ATTACK",
                                               "ControlMode_PLAYER_GRIP1_ATTACK2",
                                               "ControlMode_PLAYER_GRIP2_ATTACK",
                                               "ControlMode_PLAYER_GRIP2_ATTACK2",
                                               "ControlMode_PLAYER_DEATH",
                                               "ControlMode_PLAYER_PRAY",
                                               "ControlMode_PLAYER_SWIM_DASH",
                                               "ControlMode_PLAYER_SWIM_MOVE",
                                               "ControlMode_PLAYER_RIDING_HANG"};
        for (int i = 0; i < 25; ++i) {
            const std::uint32_t e = ::kernel::xff_import::resolveImport(kNames[i]);
            s.controlModes[i] = e != 0 ? ::kernel::xff_import::rd32(e) : 0u;
        }
        s.modesResolved = true;
    }
    for (int i = 0; i < 25; ++i)
        if (s.controlModes[i] != 0 && s.controlModes[i] == mode)
            return static_cast<std::uint8_t>(i);
    return 63;
}

// A network slot's co-op slot on this machine: its own is 0, the others follow in order.
inline int coopSlotOf(int netSlot) {
    const int me = net::onlineLocalSlot();
    if (me >= net::kMaxPlayers || netSlot < 0 || netSlot >= net::kMaxPlayers)
        return -1;
    if (netSlot == me)
        return 0;
    return netSlot < me ? netSlot + 1 : netSlot;
}

inline int netSlotOf(int coopSlot) {
    const int me = net::onlineLocalSlot();
    if (me >= net::kMaxPlayers || coopSlot <= 0 || coopSlot >= net::kMaxPlayers)
        return -1;
    return coopSlot - 1 < me ? coopSlot - 1 : coopSlot;
}

inline ::manager::CharacterClass* ccOf(std::uint32_t obj) {
    return obj != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj)) : nullptr;
}

inline bool capture(net::PlayerState& out) {
    const std::uint32_t obj = static_cast<std::uint32_t>(GAMEUTIL_get_player_obj());
    ::manager::CharacterClass* const cc = ccOf(obj);
    if (cc == nullptr)
        return false;
    refreshMotionTable(cc);
    const float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    const float* const quat = ps2ptr<float>(cc->layout.quatPtr.addr);
    for (int i = 0; i < 3; ++i)
        out.pos[i] = pos[i];
    for (int i = 0; i < 4; ++i)
        out.quat[i] = quat[i];
    const std::uint32_t rec = cc->animation.curAnimation.addr;
    out.motion = rec != 0 ? motionIdOf(rec) : net::kNoMotion;
    if (rec != 0)
        ++(out.motion == net::kNoMotion ? state().motionMisses : state().motionHits);
    out.frame = cc->animation.animationFrame;
    out.speed = cc->animation.motionSpeed;
    out.controlMode = controlModeIndex(cc->controlMode);
    out.hp = player_initstate_hp_cur;
    out.grip = player_initstate_grip_cur;
    out.flags = cc->visible != 0 ? 1u : 0u;
    return true;
}

}  // namespace net_puppet

// st_controltarget, in the remote player's context: its pose from the snapshots drawn 100 ms behind. Before the
// first snapshot the puppet stays where the spawn placed it.
// Name invented: not in the binary
inline void aom_netPuppetPose(std::uint32_t obj, int coopSlot) {
    namespace np = net_puppet;
    net::PlayerState st;
    if (!net::onlineRemoteState(np::netSlotOf(coopSlot), SDL_GetTicks(), st))
        return;
    ::manager::CharacterClass* const cc = np::ccOf(obj);
    if (cc == nullptr)
        return;
    ::manager::LayoutClass& l = cc->layout;
    // A player standing on a collision object is parented to it and its position is rebuilt from the parent each
    // frame; the puppet's world position is the snapshot's, so it stands unparented.
    np::State& s = np::state();
    if (l.hasGeometryPointer != 0) {
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(obj));
        ++s.unparents;
    }
    float* const pos = ::kernel::ps2mem::ps2ptr<float>(l.posPtr.addr);
    float* const quat = ::kernel::ps2mem::ps2ptr<float>(l.quatPtr.addr);
    for (int i = 0; i < 3; ++i) {
        l.prevPos[i] = pos[i];
        pos[i] = st.pos[i];
    }
    for (int i = 0; i < 4; ++i)
        quat[i] = st.quat[i];
    ++s.poses;
    if (st.motion != net::kNoMotion) {
        if (const std::uint32_t rec = np::motionRecordOf(st.motion); rec != 0) {
            ::manager::AnimationClass& a = cc->animation;
            if (a.curAnimation.addr != rec) {
                a.curAnimation.addr = rec;
                a.pastAnimationFrame = st.frame;
            } else {
                a.pastAnimationFrame = a.animationFrame;
            }
            a.animationFrame = st.frame;
            a.motionSpeed = st.speed;
            a.motionEnd = 0;
            cc->motInterpRatio = 1.0f;
        }
    }
}

// runtime::frameBegin: starts online once (when its dev settings are set), sends this machine's player and logs the
// measurement lines.
// Name invented: not in the binary
inline void aom_netFrame() {
    namespace np = net_puppet;
    np::State& s = np::state();
    if (!s.checked) {
        s.checked = true;
        net::OnlineConfig cfg;
        if (!net::onlineConfigFromEnv(cfg))
            return;
        if (!::kernel::platform::coopOn()) {
            SDL_Log("[net] online needs AOM_COOP=1; staying off");
            return;
        }
        cfg.buildHash = net::buildHashOf(AOM_VERSION_STRING);
        net::onlineStart(cfg);
        for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
            ::kernel::platform::coop::state().owner[p] = ::kernel::platform::coop::Owner::Remote;
        s.on = true;
    }
    if (!s.on)
        return;
    const std::uint32_t now = SDL_GetTicks();
    ++s.frames;
    net::PlayerState own;
    const bool have = np::capture(own);
    net::onlineTick(now, have ? &own : nullptr);

    if (!s.worldLogged && g_stageManagerState != 0u) {
        const StageLayoutInfo* const w = reinterpret_cast<const StageLayoutInfo*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(g_stageManagerState)));
        if (w->areasPerRow > 0 && w->totalRows > 0) {
            s.worldLogged = true;
            SDL_Log("[net] world: %d x %d areas of %.1f x %.1f units: x +-%.1f, z +-%.1f", w->areasPerRow, w->totalRows,
                    w->cellW, w->cellH, w->areasPerRow * w->cellW * 0.5f, w->totalRows * w->cellH * 0.5f);
        }
    }
    if (!have)
        return;
    s.yMin = std::min(s.yMin, own.pos[1]);
    s.yMax = std::max(s.yMax, own.pos[1]);
    s.freeMin = std::min(s.freeMin, coop_detail::rootFree());
    const std::uint32_t puppetObj = ::kernel::platform::coop::playerObject(1);
    const ::manager::CharacterClass* const pcc = np::ccOf(puppetObj);
    float pp[3] = {0, 0, 0};
    if (pcc != nullptr)
        for (int i = 0; i < 3; ++i)
            pp[i] = ::kernel::ps2mem::ps2ptr<float>(pcc->layout.posPtr.addr)[i];
    if (now - s.lastTraceMs >= 100) {
        s.lastTraceMs = now;
        SDL_Log("[net-trace] wall=%llu slot=%d own=%.3f,%.3f,%.3f puppet=%.3f,%.3f,%.3f motion=%u",
                static_cast<unsigned long long>(np::wallMs()), static_cast<int>(net::onlineLocalSlot()), own.pos[0],
                own.pos[1], own.pos[2], pp[0], pp[1], pp[2], static_cast<unsigned>(own.motion));
    }
    if (now - s.lastLogMs >= 1000) {
        s.lastLogMs = now;
        const int frames = s.frames;
        s.frames = 0;
        const net::OnlineStats st = net::onlineStats();
        SDL_Log("[net-sec] slot=%d fps=%d rate=%d sent=%d rtt=%.1f in=%d out=%d motions hit=%d miss=%d y=%.1f..%.1f "
                "rootFree min=%u now=%u poses=%d unparents=%d",
                static_cast<int>(net::onlineLocalSlot()), frames, st.snapshotsPerSecond, st.sentPerSecond, st.rttMs,
                st.bytesInPerSecond, st.bytesOutPerSecond, s.motionHits, s.motionMisses, s.yMin, s.yMax, s.freeMin,
                coop_detail::rootFree(), s.poses, s.unparents);
    }
}

}  // namespace gamecore
