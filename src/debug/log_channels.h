#pragma once

#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>

//  X(Id,               environment switch,          what it logs)
#define AOM_DBG_CHANNELS(X)                                                                                            \
    X(Headless, "AOM_HEADLESS", "headless-run markers (camera-orient task, LWS tick)")                                 \
    X(DiagAmbptr, "AOM_DIAG_AMBPTR", "ExecGlobalLightMan ambient pointer")                                             \
    X(DiagAnb, "AOM_DIAG_ANB", "per-cut LWS anb binding")                                                              \
    X(DiagAnbneed, "AOM_DIAG_ANBNEED", "chara-geometry subtree anb demand")                                            \
    X(DiagAnimfill, "AOM_DIAG_ANIMFILL", "GetMotionRootFloatFrame fill")                                               \
    X(DiagAnimseg, "AOM_DIAG_ANIMSEG", "anim segment residency")                                                       \
    X(DiagBind, "AOM_DIAG_BIND", "anim object resource bind")                                                          \
    X(DiagCensus, "AOM_DIAG_CENSUS", "GS mesh draw census")                                                            \
    X(DiagChipstream, "AOM_DIAG_CHIPSTREAM", "map chips the stream asks for; the grid's area groups once")             \
    X(DiagBoss, "AOM_DIAG_BOSS", "colossus fight trace: AI loop, boot demo, damage, death")                            \
    X(DiagCape, "AOM_DIAG_CAPE", "cape collision: cape nodes inside the body per step (cape_collision)")               \
    X(DiagCloth, "AOM_DIAG_CLOTH", "cloth create / dispatch / dynamics")                                               \
    X(DiagCoopstream, "AOM_DIAG_COOPSTREAM", "co-op streaming: both centres, chip entries, area lists")                \
    X(DiagCooparea, "AOM_DIAG_COOPAREA", "co-op area set per frame: chip, fog, stage light, glare")                    \
    X(DiagClothcfg, "AOM_DIAG_CLOTHCFG", "InitClothWork config")                                                       \
    X(DiagCutdir, "AOM_DIAG_CUTDIR", "cutscene director seek / snapshot")                                              \
    X(DiagCutcam, "AOM_DIAG_CUTCAM", "main cameraman mode and cut camera pose")                                        \
    X(DiagDcbase, "AOM_DIAG_DCBASE", "GS display-context base")                                                        \
    X(DiagDemoop1, "AOM_DIAG_DEMOOP1", "OP1 demo trace")                                                               \
    X(DiagDemoscene, "AOM_DIAG_DEMOSCENE", "demo scene / LWS camera trace")                                            \
    X(DiagDlbuf, "AOM_DIAG_DLBUF", "display-list buffer")                                                              \
    X(DiagDlcursor, "AOM_DIAG_DLCURSOR", "display-list cursor")                                                        \
    X(DiagDllayer, "AOM_DIAG_DLLAYER", "display-list layers")                                                          \
    X(DiagDlscell, "AOM_DIAG_DLSCELL", "display-list screen cell")                                                     \
    X(DiagFade, "AOM_DIAG_FADE", "screen fade state against the demo cut clock")                                       \
    X(DiagFringe, "AOM_DIAG_FRINGE", "hair fringe draw chain")                                                         \
    X(DiagGsfam, "AOM_DIAG_GSFAM", "GS primitive families")                                                            \
    X(DiagGsvram, "AOM_DIAG_GSVRAM", "GS frame-buffer regions (host VRAM targets)")                                    \
    X(DiagGsPath1, "AOM_DIAG_GSPATH1", "display-list GS packet interpreter census")                                    \
    X(DiagHeap, "AOM_DIAG_HEAP", "root heap remaining: minimum per 300 frames and over the run")                       \
    X(DiagHeadcen, "AOM_DIAG_HEADCEN", "head centroid")                                                                \
    X(DiagHeadfk, "AOM_DIAG_HEADFK", "head FK")                                                                        \
    X(DiagHeadsurf, "AOM_DIAG_HEADSURF", "head surfaces")                                                              \
    X(DiagIkexec, "AOM_DIAG_IKEXEC", "IK execution")                                                                   \
    X(DiagIsyswalk, "AOM_DIAG_ISYSWALK", "isys group walks")                                                           \
    X(DiagKprintf, "AOM_DIAG_KPRINTF", "kprintf backend")                                                              \
    X(DiagKubi, "AOM_DIAG_KUBI", "KUBI bone vs PS2 capture")                                                           \
    X(DiagLoadelem, "AOM_DIAG_LOADELEM", "layout element loads")                                                       \
    X(DiagLowramPoison, "AOM_DIAG_LOWRAM_POISON", "fill the low-RAM shadow with 0xCD (crashes on purpose)")            \
    X(DiagSprOccupied, "AOM_DIAG_SPR_OCCUPIED", "POSIX: hold PS2 0x70000000 PROT_NONE before the reserve")             \
    X(DiagMantle, "AOM_DIAG_MANTLE", "mantle cloth constraint")                                                        \
    X(DiagMeshid, "AOM_DIAG_MESHID", "submitted player mesh identity")                                                 \
    X(DiagMeshvis, "AOM_DIAG_MESHVIS", "per-frame model draw / skip / game cull transitions")                          \
    X(DiagModdata, "AOM_DIAG_MODDATA", "module data placement (module_data_backend.h)")                                \
    X(DiagMode1trace, "AOM_DIAG_MODE1TRACE", "handleMainAnimationMode1")                                               \
    X(DiagMorph, "AOM_DIAG_MORPH", "morph weight a two-position mesh skins with")                                      \
    X(DiagMotdef, "AOM_DIAG_MOTDEF", "motion definition binds")                                                        \
    X(DiagNonfinite, "AOM_DIAG_NONFINITE", "first non-finite player root / camera cell")                               \
    X(DiagPalette, "AOM_DIAG_PALETTE", "skin palettes")                                                                \
    X(DiagPlayerpose, "AOM_DIAG_PLAYERPOSE", "OP1 demo player pose")                                                   \
    X(DiagPonchodisp, "AOM_DIAG_PONCHODISP", "poncho display")                                                         \
    X(DiagPostaa, "AOM_DIAG_POSTAA", "antialiasing passes: GPU ms per pass (bgfx profiler)")                           \
    X(DiagReglist, "AOM_DIAG_REGLIST", "sheet registry lists")                                                         \
    X(DiagRodata, "AOM_DIAG_RODATA", "KERNEL .data constant read-back")                                                \
    X(DiagSanim, "AOM_DIAG_SANIM", "script animation create")                                                          \
    X(DiagSchar, "AOM_DIAG_SCHAR", "script character pipeline")                                                        \
    X(DiagScrframe, "AOM_DIAG_SCRFRAME", "script task frame")                                                          \
    X(DiagSkincensus, "AOM_DIAG_SKINCENSUS", "skinned mesh census")                                                    \
    X(DiagSurflook, "AOM_DIAG_SURFLOOK", "model surfaces queued: record, flags, layer, VU1 entry, textures, TEST")     \
    X(DiagTerrclip, "AOM_DIAG_TERRCLIP", "layout-object model clip / LOD per object")                                  \
    X(DiagSwordcase, "AOM_DIAG_SWORDCASE", "sword / case attach and draw")                                             \
    X(DiagTexfastColor, "AOM_DIAG_TEXFAST_COLOR", "sprite texfast colour")                                             \
    X(DiagText, "AOM_DIAG_TEXT", "font text swap: caption and menu cell keys drawn, Japanese menu groups found")       \
    X(DiagWalk, "AOM_DIAG_WALK", "walk control / root dynamics")                                                       \
    X(DiagWindPool, "AOM_DIAG_WIND_POOL", "wind emitter pool")                                                         \
    X(LightDiag, "AOM_LIGHT_DIAG", "per-model lighting")                                                               \
    X(TraceEe, "AOM_TRACE_EE", "EE thread seam")                                                                       \
    X(TraceFiber, "AOM_TRACE_FIBER", "every fiber switch (very large)")                                                \
    X(TraceGameflow, "AOM_TRACE_GAMEFLOW", "st_gameflow marks")                                                        \
    X(TraceReloadtask, "AOM_TRACE_RELOADTASK", "st_reloadtask")                                                        \
    X(TraceScrrun, "AOM_TRACE_SCRRUN", "scrRun")                                                                       \
    X(TraceScrrunAll, "AOM_TRACE_SCRRUN_ALL", "scrRun, every call")                                                    \
    X(NmoAlphadump, "AOM_NMO_ALPHADUMP", "NMO surface alpha / blend at load")                                          \
    X(NmoTexdiag, "AOM_NMO_TEXDIAG", "NMO texture binding at load")                                                    \
    X(NmoVertdump, "AOM_NMO_VERTDUMP", "NMO vertices at load (with NmoAlphadump)")                                     \
    X(NmoPosdump, "AOM_NMO_POSDUMP", "NMO strip position bytes")                                                       \
    X(Frontend, "AOM_FRONTEND", "front-end scene flow")                                                                \
    X(FeTiming, "AOM_FE_TIMING", "front-end timing")                                                                   \
    X(MeshPrefetchVerify, "AOM_MESH_PREFETCH_VERIFY", "mesh build started at modelInitialize vs one at the draw")      \
    X(Op1Build, "AOM_OP1_BUILD", "OP1 camera-orient cut build")                                                        \
    X(Op1LwsParent, "AOM_OP1_LWS_PARENT", "OP1 LWS parent attach")                                                     \
    X(Op1Probe95, "AOM_OP1_PROBE95", "OP1 cut type-95 placement record dump")                                          \
    X(FaithfulLoad, "AOM_FAITHFUL_LOAD", "faithful segment-load result")                                               \
    X(FrameTiming, "AOM_FRAME_TIMING", "per-phase host frame times to a CSV (frame_timing.h)")                         \
    X(FrameMark, "AOM_FRAME_MARK", "[frame] N to stderr every N frames")                                               \
    X(Bloom, "AOM_BLOOM", "switch: bloom post pass (captured intensities)")                                            \
    X(CollViz, "AOM_COLL_VIZ", "switch: collision wireframe on at boot")                                               \
    X(Hide2d, "AOM_HIDE_2D", "switch: no 2D is drawn, the 3D scene only")

namespace aom::dbg {

enum class Ch : int {
#define AOM_DBG_X(id, env, doc) id,
    AOM_DBG_CHANNELS(AOM_DBG_X)
#undef AOM_DBG_X
        Count
};

struct ChannelInfo {
    const char* id;
    const char* env;
    const char* doc;
};

inline const ChannelInfo* channelTable() {
    static const ChannelInfo table[] = {
#define AOM_DBG_X(id, env, doc) {#id, env, doc},
        AOM_DBG_CHANNELS(AOM_DBG_X)
#undef AOM_DBG_X
    };
    return table;
}

constexpr int kChannelCount = static_cast<int>(Ch::Count);

// True when AOM_DIAG lists `id` (case-insensitive, comma or space separated), or says "all" and
// `inAll` (the crash tripwire, the per-fiber-switch trace and the display switches are left out
// of "all").
inline bool diagListNames(const char* id, bool inAll) {
    const char* list = std::getenv("AOM_DIAG");
    if (!list)
        return false;
    auto eqNoCase = [](const char* a, std::size_t na, const char* b) {
        if (std::strlen(b) != na)
            return false;
        for (std::size_t i = 0; i < na; ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
                return false;
        return true;
    };
    const char* p = list;
    while (*p) {
        while (*p == ',' || *p == ' ')
            ++p;
        const char* s = p;
        while (*p && *p != ',' && *p != ' ')
            ++p;
        const std::size_t n = static_cast<std::size_t>(p - s);
        if (n && ((inAll && eqNoCase(s, n, "all")) || eqNoCase(s, n, id)))
            return true;
    }
    return false;
}

inline bool on(Ch c) {
    static std::array<signed char, kChannelCount> cache = [] {
        std::array<signed char, kChannelCount> a{};
        a.fill(-1);
        return a;
    }();
    const int i = static_cast<int>(c);
    if (cache[i] < 0) {
        const ChannelInfo& ci = channelTable()[i];
        const bool inAll =
            (c != Ch::DiagLowramPoison && c != Ch::DiagSprOccupied && c != Ch::TraceFiber && c != Ch::Bloom &&
             c != Ch::CollViz && c != Ch::Hide2d && c != Ch::FrameTiming && c != Ch::FrameMark);
        cache[i] = (std::getenv(ci.env) != nullptr || diagListNames(ci.id, inAll)) ? 1 : 0;
    }
    return cache[i] != 0;
}

// A channel parameter: the value of `name`, or nullptr when unset.
inline const char* envParam(const char* name) {
    return std::getenv(name);
}

}  // namespace aom::dbg
