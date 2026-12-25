#pragma once
#if AOM_DEBUG_TOOLS
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../warp_boss_backend.h"
#include "pad_script.h"
#include "../../gamecore/boss/boss_status_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
extern std::uint32_t* g_gameObjectStatusBase;
extern std::uint32_t* g_stageDataBase;
}

// AOM_POST_KILL_PROBE=1: [post-kill] samples of the state a colossus kill leaves behind -- the
// boss sheet's flag cells (+0x14 alive, +0x18 boot, +0x1C after-shrine, the +0x20 stage flag), the
// horse and player positions, stage rows 192..199's load flags, and the SH_GameObjectStatusDEFAULT
// entries keyed on those flags (AOM_PK_ALL=1: every entry). Sampled at each st_gameflow state
// change and every AOM_POST_KILL_PROBE_EVERY frames (default 600); every game-flag change is logged.
// Experiments: AOM_PK_FORCE_FLAGS=a,b at AOM_PK_FORCE_AT; AOM_PK_WARP_AT=<frame> (AOM_PK_WARP name,
// default valus); AOM_PK_PROMPT=1 answers the shrine save prompt from its opening frame (FPS-capped
// runs); AOM_PK_HORSEDUMP=1 dumps the horse object and layout class words.
namespace manager {
namespace post_kill_probe_detail {

inline std::uint32_t rd(std::uint32_t a) {
    return ::kernel::xff_import::rd32(a);
}
inline bool ok(std::uint32_t a) {
    return a >= 0x10000u && a < ::kernel::ps2mem::HOST_REGIONS_END;
}
inline int flagChk(std::uint32_t id) {
    const std::uint8_t* f =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::gameFlags));
    return (f[id >> 3] >> (id & 7)) & 1;
}
// Packed sheet reference (low 18 bits back-offset, bits 18..29 index), as bossStatGetIconGObj reads it.
inline std::uint32_t unpack(std::uint32_t at) {
    const std::uint32_t op = rd(at);
    const std::uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
    if (!back)
        return 0;
    const std::uint32_t obj = rd(at - back);
    if (!ok(obj) || obj == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
        return 0;
    return rd(obj + 0x10u) + ((op >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                 rd(rd(obj + 8u) + 0x0cu);
}
inline bool objPos(std::uint32_t obj, float out[3]) {
    const std::int32_t lc = obj ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                      ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))))
                                : 0;
    ::manager::LayoutClass* const lcObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
    const std::uint32_t pp = lc ? lcObj->posPtr.addr : 0u;
    if (!ok(pp))
        return false;
    const float* p = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(pp));
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    return true;
}

inline void sample(long frame, const char* why) {
    const std::uint32_t rows = ::aom::dbg::bossSheetRows();
    const std::int32_t cnt = ::aom::dbg::bossSheetCount();
    SDL_Log("[post-kill] frame %ld (%s) gameflow=%d", frame, why, static_cast<int>(rd(cell::gamecore::gameflowState)));
    for (std::int32_t i = 0; rows && i < cnt && i < 4; ++i) {
        const std::uint32_t r = rows + static_cast<std::uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)};
        ::gamecore::BossStatus* const rObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(r);
        const ::gamecore::BossStatus* const row = rObj;
        const std::uint32_t a = row->deadFlag, b = row->bootFlag, c = row->clearOnActivateFlag;
        const std::uint32_t lay = unpack(r + offsetof(::gamecore::BossStatus, stageRef));
        const std::uint32_t lf = lay ? rd(lay + 0x0cu) : 0u;
        SDL_Log("[post-kill] row %d +18 flag %u=%d +1C flag %u=%d +20 flag %u=%d layout@0x%08x flag %u=%d", i, a,
                flagChk(a), b, flagChk(b), c, c ? flagChk(c) : -1, lay, lf, lf ? flagChk(lf) : -1);
    }
    {
        const std::uint32_t sd =
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_stageDataBase));
        if (ok(sd) && sd != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol)) {
            const std::uint32_t srows = rd(sd + 0x10u);
            for (std::uint32_t st = 192; st <= 199; ++st) {
                const std::uint32_t f = rd(srows + st * 0x14u + 0x0cu);
                SDL_Log("[post-kill] stage %u row flag %u=%d", st, f, f ? flagChk(f) : -1);
            }
        }
    }
    float p[3];
    const std::uint32_t horse = static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
    if (horse && std::getenv("AOM_PK_HORSEDUMP")) {
        const std::uint32_t lc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse))))));
        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        const std::uint32_t gd = ok(lc) ? lcObj->sortObj : 0u;
        const std::uint32_t mb = ok(lc) ? lcObj->dispBlock.addr : 0u;
        for (std::uint32_t base : {horse, lc, gd, mb}) {
            char hex[1500];
            int n = 0;
            for (std::uint32_t k = 0; ok(base) && k < 0x2c0u; k += 4)
                n += std::snprintf(hex + n, sizeof hex - n, "%08x", rd(base + k));
            SDL_Log("[post-kill] horse %s @0x%08x %s",
                    base == horse ? "obj"
                    : base == lc  ? "lc"
                    : base == gd  ? "gd"
                                  : "mb",
                    base, hex);
        }
    }
    if (horse && objPos(horse, p)) {
        const std::uint32_t hlc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse))))));
        ::manager::LayoutClass* const hlcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(hlc);
        const std::uint32_t hgd = ok(hlc) ? hlcObj->sortObj : 0u;
        float clip = 0.0f;
        if (ok(hgd))
            std::memcpy(&clip, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(hgd + 0x30u)), 4);
        SDL_Log("[post-kill] horse obj=0x%08x pos=(%.2f, %.2f, %.2f) clip=%.1f lock=%u", horse, p[0], p[1], p[2], clip,
                rd(horse + 8u) >> 17);
    } else
        SDL_Log("[post-kill] horse obj=0x%08x (no position)", horse);
    if (::aom::dbg::playerPos(p))
        SDL_Log("[post-kill] player pos=(%.2f, %.2f, %.2f)", p[0], p[1], p[2]);

    std::uint32_t gs = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_gameObjectStatusBase));
    if (gs == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) || !ok(gs))
        return;
    const std::int32_t n = static_cast<std::int32_t>(rd(gs + 0x0cu));
    const std::uint32_t ent = rd(gs + 0x10u);
    for (std::int32_t k = 0; ok(ent) && k < n && k < 4096; ++k) {
        const std::uint32_t e = ent + static_cast<std::uint32_t>(k) * 0x14u;
        const std::uint32_t flag = rd(e + 8u);
        const std::uint32_t ref = unpack(e);
        std::int32_t row = -1;
        if (rows && ref >= rows &&
            ref < rows + static_cast<std::uint32_t>(cnt) * std::uint32_t{sizeof(::gamecore::BossStatus)})
            row = static_cast<std::int32_t>((ref - rows) / std::uint32_t{sizeof(::gamecore::BossStatus)});
        bool bossFlag = false;
        for (std::int32_t i = 0; rows && i < cnt; ++i) {
            ::gamecore::BossStatus* const r =
                ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(
                    rows + static_cast<std::uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)}));
            const ::gamecore::BossStatus* const row = r;
            if (flag && (flag == row->deadFlag || flag == row->bootFlag || flag == row->clearOnActivateFlag))
                bossFlag = true;
        }
        static const bool all = std::getenv("AOM_PK_ALL") != nullptr;
        if (!all && !bossFlag && row < 0)
            continue;
        const std::uint32_t gobj = rd(e + 0x0cu);
        const std::uint32_t obj = ok(gobj) ? rd(gobj + 8u) : 0u;
        char pos[64] = "";
        if (obj && objPos(obj, p))
            std::snprintf(pos, sizeof pos, " pos=(%.1f, %.1f, %.1f)", p[0], p[1], p[2]);
        SDL_Log("[post-kill] gobj[%d] @0x%08x type=0x%x row=%d flag=%u=%d bits=0x%x entry=0x%08x obj=0x%08x%s", k, e,
                rd(e + 4u), row, flag, flag ? flagChk(flag) : -1, rd(e + 0x10u), gobj, obj, pos);
    }
}

inline void tick(long frame) {
    static const bool on = std::getenv("AOM_POST_KILL_PROBE") != nullptr;
    if (!on)
        return;
    static const long every =
        std::getenv("AOM_POST_KILL_PROBE_EVERY") ? std::atol(std::getenv("AOM_POST_KILL_PROBE_EVERY")) : 600;
    static const char* force = std::getenv("AOM_PK_FORCE_FLAGS");
    static const long forceAt = std::getenv("AOM_PK_FORCE_AT") ? std::atol(std::getenv("AOM_PK_FORCE_AT")) : 1;
    if (force && frame == forceAt) {
        for (const char* p = force; *p;) {
            char* end = nullptr;
            const long id = std::strtol(p, &end, 10);
            if (end == p)
                break;
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::gameFlags))[id >> 3] |=
                static_cast<std::uint8_t>(1u << (id & 7));
            SDL_Log("[post-kill] frame %ld FORCED game flag %ld on", frame, id);
            p = (*end == ',') ? end + 1 : end;
        }
    }
    // AOM_PK_PROMPT=1: answer the shrine save prompt (game flag 1 rises when it opens) the way
    // the uncapped pad script does (up, cross, three confirmations), timed from the prompt.
    static const bool prompt = std::getenv("AOM_PK_PROMPT") != nullptr;
    static long promptAt = -1;
    if (prompt) {
        const std::uint8_t f0 =
            *reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::gameFlags));
        if (promptAt < 0 && (f0 & 2u))
            promptAt = frame;
        static const long kOff[5] = {34, 84, 234, 384, 534};
        for (int i = 0; promptAt >= 0 && i < 5; ++i)
            if (frame == promptAt + kOff[i]) {
                ::aom::dbg::padInjectBits() = i == 0 ? 0x0010u : 0x4000u;
                ::aom::dbg::padInjectTicks() = 4;
                SDL_Log("[post-kill] frame %ld prompt press %s", frame, i == 0 ? "up" : "cross");
            }
    }
    static std::uint8_t lastFlags[0x28] = {};
    static bool haveFlags = false;
    const std::uint8_t* flags =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::gameFlags));
    if (haveFlags) {
        for (std::uint32_t b = 0; b < 0x28u; ++b) {
            const std::uint8_t d = static_cast<std::uint8_t>(flags[b] ^ lastFlags[b]);
            for (std::uint32_t i = 0; i < 8; ++i)
                if (d & (1u << i))
                    SDL_Log("[post-kill] frame %ld game flag %u -> %d", frame, b * 8 + i, (flags[b] >> i) & 1);
        }
    }
    std::memcpy(lastFlags, flags, sizeof lastFlags);
    haveFlags = true;
    static const long warpAt = std::getenv("AOM_PK_WARP_AT") ? std::atol(std::getenv("AOM_PK_WARP_AT")) : -1;
    if (frame == warpAt) {
        ::aom::dbg::WarpTarget t;
        const char* w = std::getenv("AOM_PK_WARP") ? std::getenv("AOM_PK_WARP") : "valus";
        float xyz[3];
        if (std::sscanf(w, "%f,%f,%f", &xyz[0], &xyz[1], &xyz[2]) == 3)
            ::aom::dbg::requestWarpWorld(xyz[0], xyz[1], xyz[2]);
        else if (::aom::dbg::resolveWarp(w, t))
            ::aom::dbg::requestWarpArea(t);
    }
    if (std::getenv("AOM_PK_HORSEWATCH")) {
        static std::uint32_t lastObj = 0, lastW = 0;
        const std::uint32_t h = static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
        const std::uint32_t w = h ? rd(h + 8u) : 0u;
        if (h != lastObj || w != lastW || (frame % 300) == 0) {
            char groups[512];
            int n = 0;
            groups[0] = 0;
            auto& mgr = ::kernel::getIsysManager();
            for (const auto& kv : mgr.groupKeyMap) {
                int guard = ::kernel::ISYS_MAX_NODES;
                for (std::uint16_t idx = mgr.groups[kv.second].firstLink;
                     idx != 0 && idx < ::kernel::ISYS_MAX_NODES && guard-- > 0; idx = mgr.nodes[idx].nextLink)
                    if (h && static_cast<std::uint32_t>(mgr.nodes[idx].objDataPtr) == h && n < 480)
                        n += std::snprintf(groups + n, sizeof groups - n, " 0x%08x%s", static_cast<unsigned>(kv.first),
                                           mgr.nodes[idx].deleteFlag ? "(del)" : "");
            }
            SDL_Log("[post-kill] frame %ld horse watch obj=0x%08x +8=0x%08x groups:%s", frame, h, w, groups);
        }
        lastObj = h;
        lastW = w;
    }
    static std::int32_t lastState = -99;
    const std::int32_t st = static_cast<std::int32_t>(rd(cell::gamecore::gameflowState));
    if (st != lastState) {
        lastState = st;
        sample(frame, "state change");
    } else if (every > 0 && frame % every == 0) {
        sample(frame, "periodic");
    }
}

}  // namespace post_kill_probe_detail
}  // namespace manager
#endif
