#pragma once
// Mods: the sky and the storm's lightning, the game side of an ambient
// look's `sky` and `lightning` and of the Lua `weather` table; in main.cpp's unity build,
// after mod_placed_backend.h (whose live list and rows it uses). No ported body changes.
//
// The game has no sky or weather system: the world's dome is one layout row (WORLD_COMMON_LAYOUT's SKY over the
// SKY_X model), and Malus's storm is three script animations his square's common layout places: EVIS_SKY_START (the
// SKY_DARK dome fading in, play mode 4 from his event script), SANCTUARY_ENV (the fog flashes) and SANCTUARY_ENV2 (the
// bolt model, play mode 5). A mod's sky and storm are the same animations, made from their ScriptAnimationObjDef rows
// with his square's sheets loaded, through a one-row StageLayout as his layout makes them and _SCRStartLWS as his
// script starts them; or his own switched off (play mode 1, his script's starts of them kept from them while off) and
// on again. A hidden dome is a placed row taken out.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_ambient_lua_backend.h"
#include "stage_layout_struct.h"

namespace gamecore {
namespace mod_sky {

using ::kernel::platform::AmbientCall;
using ::kernel::platform::AmbientLook;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;
namespace ma = ::gamecore::mod_arena;
namespace mp = ::gamecore::mod_placed;

// RETAIL stage numbers, measured (`[initstage] stage=` beside the placed watch): the world's common layout (the
// dome's row) and F8's, which holds Malus's storm.
constexpr int kWorldStage = 220;
constexpr int kStormStage = 351;
constexpr const char* kWorldLayout = "WORLD_COMMON_LAYOUT";
constexpr const char* kStormLayout = "F8_COMMON_LAYOUT";
constexpr const char* kDarkSky = "EVIS_SKY";           // the dark dome's animation
constexpr const char* kDarkSkyRow = "EVIS_SKY_START";  // its GameObject in his square's layout
constexpr const char* kFlash = "SANCTUARY_ENV";        // the fog flashes
constexpr const char* kBolt = "SANCTUARY_ENV2";        // the bolt model (EVIS_LIGHTNING)
// _SCRStartLWS play modes as his event script passes them; 1 switches an animation's parts off.
constexpr int kModeOff = 1, kModeDarkSky = 4, kModeLoop = 5;
constexpr float kStormFollow = 30.0f;  // the loop is made again beside the player once they stray this far

struct Lws {
    std::uint32_t obj = 0, animDef = 0, mem = 0;  // mem: its host StageLayout row
    float at[3] = {0, 0, 0};
    int frames = 0;
};

// The storm's lightning: its fog flashes and its bolt, made together.
struct Storm {
    Lws flash, bolt;
    float at[3] = {0, 0, 0};
    float lastFrame = -1;
    int frames = 0, passes = 0, maxFrames = 0;
    std::string owner;
};

// One of the game's own storm animations a look switched off, and the play mode it had.
struct GameAnim {
    bool off = false;
    std::uint32_t obj = 0;
    int mode = -1;
};
// One of the rain's sheet quads (OP1_RAIN_MODEL): its node of cut 10's animation, that node's frame-0 keys, and the
// object placed from them.
struct Streak {
    int node = -1;
    float key[3] = {0, 0, 0}, quat[4] = {0, 0, 0, 1}, scale[3] = {1, 1, 1};
    mp::Added a;
};

struct Sky {
    bool fiber = false;
    // the look in force (mod_ambient): "" leaves the game's sky; lightning -1 the game's, 0 off, 1 on
    std::string wantSky;
    int wantLightning = -1;
    // what stands now
    Lws dark;
    Storm loop;
    std::vector<Storm> once;
    std::vector<AmbientCall> requests;
    bool stageRef = false, worldHidden = false;
    int worldRow = -1;
    GameAnim gameDark, gameFlash, gameBolt;
    bool ownStart = false;  // the host's own _SCRStartLWS of a game animation (gameSwitch), let through the hook
    bool hooked = false;
    int keptStarts = 0;                // the game's starts of an animation a look holds off, kept from it
    std::vector<std::uint32_t> spare;  // host rows of finished weather.lightning calls
    int passes = 0;
    // a mod's model in place of the world's dome (sky = {object =, group =}), placed as placed.add places one
    AmbientLook modelSpec;
    std::string modelKey;
    mp::Added model;
    bool modelOwnRef = false;
    // where the world's dome stands, and how often the game laid it out elsewhere
    bool domeKnown = false;
    float domeSeen[3] = {0, 0, 0};
    std::uint32_t domeObj = 0;
    int domeMoves = 0;
    // the storm's thunder: animeTableKickRandomSE of Malus's EVIS_THUNDER_se rows (_RandomSEBUDDHA_BOSS_ANIM)
    int thunder = 0;
    int wantRain = -1;
    bool rainStands = false;
    // the opening's cut-10 rain: its stage's sheets held, and one emitter list node per emitter of the cut's set
    bool rainRef = false, rainFailed = false;
    std::vector<std::int32_t> rainLinks;
    std::vector<std::uint32_t> rainNodes;
    float rainRoot[3] = {0, 0, 0};
    std::vector<Streak> streaks;
    bool streaksRead = false;
};
inline Sky& sky() {
    static Sky s;
    return s;
}

inline ::manager::ScriptAnimationClass* animOf(std::uint32_t obj) {
    if (obj == 0 || !::kernel::ps2mem::isMapped(obj, sizeof(::manager::ScriptAnimationObj)) ||
        ps2ptr<::kernel::IsysObj>(obj)->type != ::kernel::kScriptAnimationObj)
        return nullptr;
    return &ps2ptr<::manager::ScriptAnimationObj>(obj)->scriptAnimation20;
}
// Still the animation this host made (not deleted, its memory not reused).
inline bool alive(const Lws& l) {
    const ::manager::ScriptAnimationClass* const a = animOf(l.obj);
    return a != nullptr && static_cast<std::uint32_t>(a->animDefClass) != 0 &&
           (ps2ptr<::kernel::IsysObj>(l.obj)->deleteState & 1u) == 0;
}
inline float frameOf(std::uint32_t obj) {
    const ::manager::ScriptAnimationClass* const a = animOf(obj);
    return a != nullptr ? a->animation2E0.animationFrame : -1.0f;
}
inline int frameCountOf(std::uint32_t obj) {
    const ::manager::ScriptAnimationClass* const a = animOf(obj);
    if (a == nullptr || a->resource == 0)
        return 0;
    return ps2ptr<::manager::AnimObjResource>(static_cast<std::uint32_t>(a->resource))->frameCount;
}

// The SheetHeader of ScriptAnimationObjDef `name` while its stage's sheets are loaded, else 0.
inline std::uint32_t animSheetOf(const char* name) {
    const std::uint32_t cls = ma::symbolValue("_ScriptAnimationObjDef");
    const std::uint32_t sh = ma::symbolValue(std::string("SH_ScriptAnimationObjDef") + name);
    if (cls == 0 || sh == 0 || !::kernel::ps2mem::isMapped(sh, sizeof(::kernel::SheetHeader)) ||
        ps2ptr<::kernel::SheetHeader>(sh)->type.addr != cls || ps2ptr<::kernel::SheetHeader>(sh)->count == 0)
        return 0;
    return sh;
}

// The animation made as its square's layout makes it: a host StageLayout of one row whose GameObject names the
// ScriptAnimationObjDef, laid out by initlayout with no area (world = (-x, y, -z)), then started with the play mode
// the storm's event script gives it (SCRFuncStartGameObjectLWS -> _SCRStartLWS).
inline bool make(Lws& l, const char* name, int mode, const float at[3]) {
    using ma::backRef;
    const std::uint32_t def = animSheetOf(name);
    if (def == 0)
        return false;
    const std::uint32_t size = 0x100u + 8u + ma::kElem + 0x40u + 0x40u;
    if (l.mem == 0 && !sky().spare.empty()) {
        l.mem = sky().spare.back();
        sky().spare.pop_back();
    }
    if (l.mem == 0)
        l.mem = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(size, 0x40));
    const std::uint32_t b = l.mem, layoutSlot = b, confWord = b + 0x10u, sheet = b + 0x40u, gslot = b + 0x100u,
                        dslot = gslot + 4u, elem = gslot + 8u, gsh = elem + ma::kElem, grow = gsh + 0x28u;
    std::memset(ps2ptr<std::uint8_t>(b), 0, size);
    ::kernel::SheetHeader* const lay = ps2ptr<::kernel::SheetHeader>(sheet);
    lay->type.addr = ma::symbolValue("_StageLayout");
    lay->count = 1;
    lay->dataAdrs = elem;
    mc::wr(layoutSlot, sheet);
    mc::wr(confWord, backRef(confWord, layoutSlot, 0));
    ::kernel::SheetHeader* const go = ps2ptr<::kernel::SheetHeader>(gsh);
    go->type.addr = ma::symbolValue("_GameObject");
    go->count = 1;
    go->dataAdrs = grow;
    mc::wr(gslot, gsh);
    mc::wr(dslot, def);
    mc::wr(grow, backRef(grow, dslot, 0));
    ps2ptr<GameObject>(grow)->treeId = -1;
    StageLayout* const el = ps2ptr<StageLayout>(elem);
    el->loadEnable = 1;
    el->gameObjectRef.word = backRef(elem + offsetof(StageLayout, gameObjectRef), gslot, 0);
    el->posX = -at[0];
    el->posY = at[1];
    el->posZ = -at[2];
    el->scaleX = el->scaleY = el->scaleZ = 1.0f;
    el->cameraEyeDistance = 10.0f;
    el->unused_44 = 1;
    ++mp::placed().inLayout;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::initlayout] = 1;
    initlayout(static_cast<int>(::kernel::rootPtn), static_cast<int>(confWord), -1, ~0ull, 1, 0);
    --mp::placed().inLayout;
    l.obj = mc::rd(grow + 8u);
    if (l.obj == 0) {
        std::fprintf(stderr, "[sky] %s: the layout made no object\n", name);
        return false;
    }
    ::_SCRStartLWS(l.obj, -1, mode, 0);
    const ::manager::ScriptAnimationClass* const a = animOf(l.obj);
    l.animDef = a != nullptr ? static_cast<std::uint32_t>(a->animDefClass) : 0;
    std::copy(at, at + 3, l.at);
    l.frames = 0;
    const ::manager::LayoutClass* const lc = mc::lcOf(l.obj);
    std::fprintf(stderr, "[sky] %s made: obj 0x%08x mode %d at (%.1f, %.1f, %.1f), %d frames, geometry pointer %d\n",
                 name, l.obj, mode, at[0], at[1], at[2], frameCountOf(l.obj),
                 lc != nullptr ? static_cast<int>(lc->hasGeometryPointer) : -1);
    return true;
}
// Taken away as initlayout's teardown takes a row's object.
inline void drop(Lws& l, const char* name) {
    if (l.obj != 0 && alive(l)) {
        if (::manager::LayoutClass* const lc = mc::lcOf(l.obj))
            lc->saveGeoFunc = 0;
        mc::wr(l.mem + 0x100u + 8u + ma::kElem + 0x28u + 8u, 0);
        ::gamecore::unloadObj(static_cast<int>(l.obj));
        std::fprintf(stderr, "[sky] %s taken away: obj 0x%08x after %d frames\n", name, l.obj, l.frames);
    }
    const std::uint32_t mem = l.mem;
    l = Lws{};
    l.mem = mem;
}

// The game's own live object of a row (the placed watch's list), or null.
inline mp::Live* gameRow(const char* stage, const char* object) {
    for (mp::Live& l : mp::placed().live)
        if (l.stage == stage && l.object == object)
            return &l;
    return nullptr;
}
inline int playModeOf(std::uint32_t obj) {
    const ::manager::ScriptAnimationClass* const a = animOf(obj);
    return a != nullptr ? a->playMode : -1;
}
// The fog volumes an animation's tracks made (AddCollMan's classes in its child slots).
inline std::vector<std::uint32_t> fogVolumesOf(std::uint32_t obj) {
    std::vector<std::uint32_t> out;
    const ::manager::ScriptAnimationClass* const a = animOf(obj);
    if (a == nullptr || a->entryObjs == 0 || a->animDefClass == 0)
        return out;
    const std::uint32_t n =
        ps2ptr<::manager::AnimationDefClass>(static_cast<std::uint32_t>(a->animDefClass))->elementCount;
    for (std::uint32_t k = 0; k < n && k < 256; ++k) {
        const std::uint32_t part = mc::rd(static_cast<std::uint32_t>(a->entryObjs) + k * 8u + 4u);
        if (part >= 0x20u && ::kernel::ps2mem::isMapped(part - 0x20u, sizeof(::manager::FogColObj)) &&
            ps2ptr<::kernel::IsysObj>(part - 0x20u)->type == ::kernel::kFogColObj)
            out.push_back(part);
    }
    return out;
}

// The game's starts of an animation a look holds off (his square's event script starts EVIS_SKY_START with play mode 4
// and SANCTUARY_ENV2 with 5 again the frame after they are switched off) are kept from it; the mode it asked for is the
// one the animation gets back on release.
inline bool hookStartLws(::kernel::platform::modhook::Frame& f) {
    Sky& s = sky();
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[0].i);
    if (s.ownStart || obj == 0)
        return false;
    for (GameAnim* g : {&s.gameDark, &s.gameFlash, &s.gameBolt})
        if (g->off && g->obj == obj) {
            const int mode = static_cast<int>(f.args[2].i);
            if (mode > 1)
                g->mode = mode;
            if (s.keptStarts++ < 16)
                std::fprintf(
                    stderr, "[sky] the game's start of obj 0x%08x (play mode %d) kept from it: the look holds it off\n",
                    obj, mode);
            return true;
        }
    return false;
}

// The game's own animation switched off (play mode 1, which also makes its fog volumes unavailable) or on again as it
// was; while it is off, the game's own starts of it are kept from it (hookStartLws).
inline void gameSwitch(GameAnim& g, const char* row, bool off) {
    mp::Live* const l = gameRow(kStormLayout, row);
    if (l == nullptr) {
        g = GameAnim{};
        return;
    }
    Sky& s = sky();
    if (off && !g.off) {
        g.obj = l->obj;
        g.mode = playModeOf(l->obj);
        s.ownStart = true;
        ::_SCRStartLWS(l->obj, -1, kModeOff, 0);
        s.ownStart = false;
        g.off = true;
        std::fprintf(stderr, "[sky] the game's %s (obj 0x%08x, play mode %d) switched off\n", row, l->obj, g.mode);
    } else if (!off && g.off) {
        if (l->obj == g.obj && g.mode > 1) {
            s.ownStart = true;
            ::_SCRStartLWS(l->obj, -1, g.mode, 0);
            s.ownStart = false;
        }
        std::fprintf(stderr, "[sky] the game's %s (obj 0x%08x) on again, play mode %d\n", row, l->obj, g.mode);
        g = GameAnim{};
    }
}

inline bool worldStageResident() {
    std::uint32_t* const sd = gcGetStageData(kWorldStage);
    return sd != nullptr && reinterpret_cast<::gamecore::StageData*>(sd)->refCount != 0;
}

// Where the world's dome stands: its row's object; with the row hidden, where its row was last laid out (the base
// initlayout took plus the row's place, world = base + (-x, y, -z)); else the centre of the camera's area. False for
// the last.
inline bool domeAt(float out[3]) {
    if (mp::Live* const l = gameRow(kWorldLayout, "SKY"))
        if (mc::posOf(l->obj, out))
            return true;
    const mp::Stage* const st = mp::stageNamed(kWorldLayout);
    const int row = sky().worldRow >= 0 ? sky().worldRow : 0;
    if (st != nullptr && worldStageResident() && st->dataAdrs != 0 && static_cast<std::uint32_t>(row) < st->count) {
        const StageLayout* const el = ps2ptr<StageLayout>(st->dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem);
        out[0] = st->base[0] - el->posX;
        out[1] = st->base[1] + el->posY;
        out[2] = st->base[2] - el->posZ;
        return true;
    }
    mp::baseOf(::gamecore::mod_ambient::currentArea(), out);
    return false;
}

// The game laying the world's dome out somewhere else (each world load lays it out round the camera's area).
inline void watchDome() {
    Sky& s = sky();
    float at[3];
    if (!domeAt(at))
        return;
    const mp::Live* const l = gameRow(kWorldLayout, "SKY");
    const std::uint32_t obj = l != nullptr ? l->obj : 0u;
    const bool moved =
        !s.domeKnown || std::fabs(at[0] - s.domeSeen[0]) > 1.0f || std::fabs(at[2] - s.domeSeen[2]) > 1.0f;
    if (!moved && obj == s.domeObj)
        return;
    if (s.domeKnown && moved)
        ++s.domeMoves;
    float p[3] = {0, 0, 0};
    mc::posOf(mc::playerObj(), p);
    std::fprintf(stderr,
                 "[sky] the world's dome %s at (%.1f, %.1f, %.1f), obj 0x%08x, the player at (%.1f, %.1f, %.1f)\n",
                 !s.domeKnown ? "stands" : (moved ? "laid out again" : "made again"), at[0], at[1], at[2], obj, p[0],
                 p[1], p[2]);
    s.domeKnown = true;
    std::copy(at, at + 3, s.domeSeen);
    s.domeObj = obj;
}

inline std::string modelKeyOf(const AmbientLook& k) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "|%d|%.4f", k.skyIndex, k.skyScale);
    return k.skyMod + "/" + k.skyGroup + "|" + k.skyObject + "|" + k.skyPart + buf;
}
inline void dropModel() {
    Sky& s = sky();
    mp::Added& a = s.model;
    if (a.obj != 0) {
        a.gone = true;
        mp::unplaceAdded(a);
    }
    if (s.modelOwnRef)
        ::gamecore::mod_stage::release(a.stage);
    s.modelOwnRef = false;
    const std::uint32_t mem = a.mem;
    a = mp::Added{};
    a.mem = mem;
    s.modelKey.clear();
}
// A mod's sky model: its asset group's stage loaded and its def found as placed.add finds one, placed where the
// world's dome stands while the world's common layout is resident, and placed again when the dome is laid out
// elsewhere.
inline void reconcileModel(bool want) {
    Sky& s = sky();
    const std::string key = want ? modelKeyOf(s.modelSpec) : std::string();
    if (key != s.modelKey) {
        dropModel();
        if (!want)
            return;
        s.modelKey = key;
        mp::Added& a = s.model;
        const AmbientLook& k = s.modelSpec;
        a.owner = "sky";
        a.id = "sky";
        a.object = k.skyObject;
        a.part = k.skyPart;
        a.index = k.skyIndex;
        a.mod = k.skyMod;
        a.group = k.skyGroup;
        a.scale = a.scaleX = a.scaleZ = k.skyScale;
        a.anchor = kWorldLayout;
        a.stage = ::kernel::nicoOverlay().modGroupSegment(a.mod, a.group);
        if (a.stage < 0)
            a.failed = "no asset group '" + a.mod + "/" + a.group + "' is loaded";
    }
    if (!want)
        return;
    mp::Added& a = s.model;
    if (!a.failed.empty()) {
        if (!a.ready) {
            std::fprintf(stderr, "[sky] the sky model %s not placed: %s\n", a.object.c_str(), a.failed.c_str());
            a.ready = true;  // said once
        }
        return;
    }
    if (!a.ready) {
        if (!ma::loadStage(a.stage)) {
            a.failed = "its group's stage did not load";
            return;
        }
        s.modelOwnRef = true;
        std::string err;
        if (!mp::resolveAdded(a, err)) {
            a.failed = err;
            return;
        }
        a.ready = true;
    }
    if (a.obj != 0 && mc::lcOf(a.obj) == nullptr)
        a.obj = 0;
    float at[3];
    domeAt(at);
    const bool resident = worldStageResident();
    if (a.obj != 0 && (!resident || std::fabs(at[0] - a.pos[0]) > 1.0f || std::fabs(at[2] - a.pos[2]) > 1.0f)) {
        mp::unplaceAdded(a);
        if (resident)
            std::fprintf(stderr, "[sky] the sky model follows the world's dome to (%.1f, %.1f, %.1f)\n", at[0], at[1],
                         at[2]);
    }
    if (resident && a.obj == 0) {
        std::copy(at, at + 3, a.pos);
        std::string err;
        if (mp::resolveAdded(a, err))
            mp::placeAdded(a);
    }
}

// The thunder: a kick of one of Malus's EVIS_THUNDER_se rows (its effect segment names _RandomSEBUDDHA_BOSS_ANIM),
// counted whoever kicks it.
inline bool hookKickRandomSE(::kernel::platform::modhook::Frame& f) {
    const std::uint32_t ref = static_cast<std::uint32_t>(f.args[0].i);
    const std::uint32_t rows = ma::symbolValue("_RandomSEBUDDHA_BOSS_ANIM");
    if (ref == 0 || rows == 0 || !::kernel::ps2mem::isMapped(ref, 4))
        return false;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? mc::rd(ref - tag.back()) : 0u;
    if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol) ||
        !::kernel::ps2mem::isMapped(base, sizeof(::kernel::SheetHeader)))
        return false;
    const std::uint32_t row = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    if (row >= rows && row < rows + 0x50u) {
        Sky& s = sky();
        if (s.thunder++ < 24)
            std::fprintf(stderr, "[sky] thunder: EVIS_THUNDER_se row %u kicked (mode %d), %d so far\n",
                         (row - rows) / 8u, static_cast<int>(f.args[1].i), s.thunder);
    }
    return false;
}

inline bool diagOn() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_SKY");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}
inline std::string particleRowName(std::uint32_t row) {
    if (row == 0 || !::kernel::ps2mem::isMapped(row, sizeof(::manager::SParticleSheetData)))
        return "";
    return mc::fx::cstr(ps2ptr<::manager::SParticleSheetData>(row)->name.addr);
}
inline bool isRainRow(const std::string& n) {
    return n.compare(0, 7, "OP1_C10") == 0;
}
// AOM_DIAG_SKY: how the opening's cut 10 keeps its rain round the camera. Each particle track of a rain row as the
// cut's animation updates it: its owner and child objects, node, keyed place, parent and follow mode, against the
// camera.
inline bool hookParticleGeoDiag(::kernel::platform::modhook::Frame& f) {
    static int lines = 0;
    const std::uint32_t effect = static_cast<std::uint32_t>(f.args[8].i);
    const std::string name = particleRowName(effect);
    if (!isRainRow(name) || lines >= 400)
        return false;
    static std::vector<std::pair<std::uint32_t, int>> seen;
    const std::uint32_t child = static_cast<std::uint32_t>(f.args[1].i);
    auto it = std::find_if(seen.begin(), seen.end(), [&](const auto& p) { return p.first == child; });
    if (it == seen.end()) {
        seen.emplace_back(child, 0);
        it = seen.end() - 1;
    }
    if (it->second++ % 30 != 0)
        return false;
    ++lines;
    const std::uint32_t owner = static_cast<std::uint32_t>(f.args[3].i),
                        state = static_cast<std::uint32_t>(f.args[5].i);
    const std::uint32_t parent = static_cast<std::uint32_t>(f.args[6].i);
    const ::manager::ParticleGeoStateRec* const st =
        ::kernel::ps2mem::isMapped(state, sizeof(::manager::ParticleGeoStateRec))
            ? ps2ptr<::manager::ParticleGeoStateRec>(state)
            : nullptr;
    float op[3] = {0, 0, 0}, cp[3] = {0, 0, 0}, pp[3] = {0, 0, 0};
    mc::posOf(owner, op);
    mc::posOf(child, cp);
    const bool hasParent = parent != 0 && mc::posOf(parent, pp);
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    std::fprintf(stderr,
                 "[sky] rain trace %s #%d: owner 0x%08x at (%.1f, %.1f, %.1f) node %d child 0x%08x at (%.1f, %.1f, "
                 "%.1f) key (%.2f, %.2f, %.2f) follow mode %u parent 0x%08x%s at (%.1f, %.1f, %.1f) camera attr %d; "
                 "camera at (%.1f, %.1f, %.1f)\n",
                 name.c_str(), it->second - 1, owner, op[0], op[1], op[2], static_cast<int>(f.args[4].i), child, cp[0],
                 cp[1], cp[2], st ? st->localPos[0] : 0.0f, st ? st->localPos[1] : 0.0f, st ? st->localPos[2] : 0.0f,
                 st ? st->parentFollowMode : 0u, parent, hasParent ? "" : " (none)", pp[0], pp[1], pp[2],
                 ::manager::get_particle_camera_follow_attr_from_effect_id(static_cast<std::int32_t>(effect)),
                 ctx->position[0], ctx->position[1], ctx->position[2]);
    return false;
}
// AOM_DIAG_SKY: the stage a cutscene's sequence loads (demo segments load by stage number), with its name.
inline bool hookStageNumberDiag(::kernel::platform::modhook::Frame& f) {
    const int sn = static_cast<int>(f.ret.i);
    static int last = -2;
    if (sn == last)
        return false;
    last = sn;
    std::string name;
    if (std::uint32_t* const sd = sn > 0 ? gcGetStageData(sn) : nullptr)
        name = mc::fx::cstr(reinterpret_cast<::gamecore::StageData*>(sd)->name);
    std::fprintf(stderr, "[sky] a sequence's stage: %d %s\n", sn, name.c_str());
    return false;
}
// AOM_DIAG_SKY: the rain's emitters, where they are against the camera, every 30 frames.
inline void diagRain() {
    static int n = 0, lines = 0;
    if (!diagOn() || n++ % 30 != 0 || lines >= 300)
        return;
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    mc::fx::forEachNode([&](std::uint32_t node) {
        const ::manager::ParticleEmitterList* const e = ps2ptr<::manager::ParticleEmitterList>(node);
        const std::string name = particleRowName(e->effectSheet.addr);
        if (!isRainRow(name) || lines >= 300)
            return;
        ++lines;
        const std::uint32_t* const gp = reinterpret_cast<const std::uint32_t*>(&e->emitter.geometryPointer);
        std::fprintf(stderr,
                     "[sky] rain emitter %s node 0x%08x at (%.1f, %.1f, %.1f) live %d spawned %d geometry pointer %08x "
                     "%08x %08x %08x; camera at (%.1f, %.1f, %.1f)\n",
                     name.c_str(), node, e->emitter.position[0], e->emitter.position[1], e->emitter.position[2],
                     e->emitter.particles.count, e->emitter.spawnedCount, gp[0], gp[1], gp[2], gp[3], ctx->position[0],
                     ctx->position[1], ctx->position[2]);
    });
}
// AOM_DIAG_SKY: a sound track of one of the storm's animations.
inline bool hookSeGeoDiag(::kernel::platform::modhook::Frame& f) {
    static int lines = 0;
    const std::uint32_t lo = static_cast<std::uint32_t>(f.args[1].i), owner = static_cast<std::uint32_t>(f.args[3].i);
    for (const char* row : {kDarkSkyRow, kFlash, kBolt})
        if (const mp::Live* const l = gameRow(kStormLayout, row))
            if ((l->obj == lo || l->obj == owner) && lines++ < 40)
                std::fprintf(stderr, "[sky] sound track of %s: effect 0x%08x mode %d\n", row,
                             static_cast<std::uint32_t>(f.args[6].i), static_cast<int>(f.args[7].i));
    return false;
}

inline void hideWorld(bool hide) {
    Sky& s = sky();
    mp::Placed& p = mp::placed();
    if (hide && !s.worldHidden) {
        mp::Live* const l = gameRow(kWorldLayout, "SKY");
        if (l == nullptr)
            return;  // not laid out yet: tried again next frame
        s.worldRow = l->row;
        mp::Rule r;
        r.owner = "sky";
        r.stage = kWorldLayout;
        r.row = s.worldRow;
        r.hide = true;
        p.rules.push_back(r);
        mp::unloadLive(*l);
        s.worldHidden = true;
        std::fprintf(stderr, "[sky] the world's dome hidden (%s row %d)\n", kWorldLayout, s.worldRow);
    } else if (!hide && s.worldHidden) {
        p.rules.erase(
            std::remove_if(p.rules.begin(), p.rules.end(), [](const mp::Rule& r) { return r.owner == "sky"; }),
            p.rules.end());
        s.worldHidden = false;
        mp::Stage* const st = mp::stageNamed(kWorldLayout);
        if (st != nullptr && s.worldRow >= 0 && worldStageResident() && gameRow(kWorldLayout, "SKY") == nullptr)
            mp::recreate(*st, s.worldRow);
        std::fprintf(stderr, "[sky] the world's dome back\n");
    }
}

inline bool stormStands(const Storm& t) {
    return t.flash.obj != 0 || t.bolt.obj != 0;
}
inline bool needStage() {
    const Sky& s = sky();
    return s.wantSky == "malus" || s.wantLightning == 1 || !s.requests.empty() || !s.once.empty() || s.dark.obj != 0 ||
           stormStands(s.loop);
}

// The storm's rows stand at their area's base (F8's (-300, 0, 2100)): here, the camera's area's.
// Where a storm goes: as his square's base stands to the player at his restart point. There the player is at
// (-350, -11.3, 2057) and the base at (-300, 0, 2100); the flashes are two fog balls 50 west of the base that hold the
// camera, so the storm is put that far from the player.
constexpr float kStormFromPlayer[3] = {50.0f, 11.3f, 43.0f};
inline bool besidePlayer(float out[3]) {
    float p[3];
    if (!mc::posOf(mc::playerObj(), p))
        return false;
    for (int i = 0; i < 3; ++i)
        out[i] = p[i] + kStormFromPlayer[i];
    return true;
}

inline bool makeStorm(Storm& t, const float at[3]) {
    const bool a = make(t.flash, kFlash, kModeLoop, at);
    const bool b = make(t.bolt, kBolt, kModeLoop, at);
    std::copy(at, at + 3, t.at);
    t.frames = 0;
    for (std::uint32_t obj : {t.flash.obj, t.bolt.obj})
        for (std::uint32_t fc : fogVolumesOf(obj))
            std::fprintf(stderr, "[sky]   fog volume 0x%08x of obj 0x%08x: flags 0x%x\n", fc, obj,
                         ps2ptr<::manager::FogColClass>(fc)->flags);
    return a && b;
}
inline void dropStorm(Storm& t) {
    drop(t.flash, kFlash);
    drop(t.bolt, kBolt);
}
inline void spareStorm(Storm& t) {
    Sky& s = sky();
    for (Lws* l : {&t.flash, &t.bolt})
        if (l->mem != 0) {
            s.spare.push_back(l->mem);
            l->mem = 0;
        }
}

// AOM_DIAG_SKY: each active fog volume whose colour changes, with the live script animation holding it.
inline void diagFog() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_SKY");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    if (!on)
        return;
    static std::vector<std::pair<std::uint32_t, std::uint32_t>> last;
    const ::manager::FogColMan* const m = ::manager::fogColMan();
    for (int i = 0; i < m->activeCount && i < 128; ++i) {
        const std::uint32_t fc = static_cast<std::uint32_t>(m->activeClasses[i]);
        if (fc == 0 || !::kernel::ps2mem::isMapped(fc, sizeof(::manager::FogColClass)))
            continue;
        const ::manager::FogColClass* const f = ps2ptr<::manager::FogColClass>(fc);
        const std::uint32_t key =
            (static_cast<std::uint32_t>(f->colorR) << 16) | (static_cast<std::uint32_t>(f->colorG) << 8) | f->colorB;
        auto it = std::find_if(last.begin(), last.end(), [&](const auto& p) { return p.first == fc; });
        if (it != last.end() && it->second == key)
            continue;
        if (it == last.end())
            last.emplace_back(fc, key);
        else
            it->second = key;
        std::string owner = "-";
        for (const mp::Live& l : mp::placed().live) {
            const ::manager::ScriptAnimationClass* const a = animOf(l.obj);
            if (a == nullptr || a->entryObjs == 0 || a->animDefClass == 0)
                continue;
            const std::uint32_t n =
                ps2ptr<::manager::AnimationDefClass>(static_cast<std::uint32_t>(a->animDefClass))->elementCount;
            for (std::uint32_t k = 0; k < n && k < 256; ++k)
                if (const std::uint32_t part = mc::rd(static_cast<std::uint32_t>(a->entryObjs) + k * 8u + 4u);
                    part != 0 && (part == fc || part + 0x20u == fc))
                    owner = l.stage + "#" + std::to_string(l.row) + " " + l.object;
        }
        std::fprintf(stderr,
                     "[sky] fog volume 0x%08x flags 0x%x colour %d,%d,%d near %.2f rate %.3f weight %.3f avail %d "
                     "at (%.0f, %.0f, %.0f) of %s\n",
                     fc, f->flags, f->colorR, f->colorG, f->colorB, f->nearDist, f->rate, f->blendWeight, f->available,
                     f->position[0], f->position[1], f->position[2], owner.c_str());
    }
}

inline void reconcileRain();

// One frame of the service fiber: what stands is brought to what the look and the calls ask.
inline void reconcile() {
    Sky& s = sky();
    diagFog();
    diagRain();
    // the stage's sheets: loaded while anything of the storm is wanted, let go after
    if (needStage() && !s.stageRef) {
        if (!ma::loadStage(kStormStage)) {
            std::fprintf(stderr, "[sky] stage %d's sheets did not load\n", kStormStage);
            s.requests.clear();
            return;
        }
        s.stageRef = true;
        std::fprintf(stderr, "[sky] stage %d's sheets loaded\n", kStormStage);
    }

    // the dome
    hideWorld(s.wantSky == "none" || s.wantSky == "model");
    watchDome();
    reconcileModel(s.wantSky == "model");
    const bool gameDark = gameRow(kStormLayout, kDarkSkyRow) != nullptr;
    gameSwitch(s.gameDark, kDarkSkyRow, !s.wantSky.empty() && s.wantSky != "malus");
    if (s.dark.obj != 0 && !alive(s.dark))
        s.dark = Lws{};
    if (s.wantSky == "malus" && !gameDark) {
        float at[3];
        domeAt(at);
        if (s.dark.obj != 0 && (std::fabs(at[0] - s.dark.at[0]) > 1.0f || std::fabs(at[2] - s.dark.at[2]) > 1.0f))
            drop(s.dark, kDarkSky);  // the world's dome was laid out elsewhere: the dark one follows it
        if (s.dark.obj == 0)
            make(s.dark, kDarkSky, kModeDarkSky, at);
        else
            ++s.dark.frames;
    } else if (s.dark.obj != 0) {
        drop(s.dark, kDarkSky);
    }

    reconcileRain();

    // the lightning loop
    const bool gameStorm = gameRow(kStormLayout, kFlash) != nullptr;
    gameSwitch(s.gameFlash, kFlash, s.wantLightning == 0);
    gameSwitch(s.gameBolt, kBolt, s.wantLightning == 0);
    if (stormStands(s.loop) && (!alive(s.loop.flash) || !alive(s.loop.bolt))) {
        dropStorm(s.loop);
    }
    if (s.wantLightning == 1 && !gameStorm) {
        float at[3];
        const bool placed = besidePlayer(at);
        if (stormStands(s.loop) && placed &&
            (std::fabs(at[0] - s.loop.at[0]) > kStormFollow || std::fabs(at[2] - s.loop.at[2]) > kStormFollow))
            dropStorm(s.loop);  // it follows the player
        if (!stormStands(s.loop)) {
            if (placed)
                makeStorm(s.loop, at);
        } else {
            ++s.loop.frames;
        }
    } else if (stormStands(s.loop)) {
        dropStorm(s.loop);
    }

    // weather.lightning: one pass of the flashes (or `seconds`) each
    for (const AmbientCall& c : s.requests) {
        Storm t;
        float at[3] = {0, 0, 0};
        besidePlayer(at);
        if (c.hasAt) {
            at[0] = static_cast<float>(c.x) + kStormFromPlayer[0];
            at[2] = static_cast<float>(c.z) + kStormFromPlayer[2];
        }
        t.owner = c.owner;
        t.maxFrames = c.seconds > 0 ? static_cast<int>(std::floor(c.seconds * 60.0 + 0.5)) : 0;
        if (makeStorm(t, at)) {
            s.once.push_back(t);
        } else {
            dropStorm(t);
            spareStorm(t);
        }
    }
    s.requests.clear();
    for (std::size_t i = 0; i < s.once.size();) {
        Storm& t = s.once[i];
        bool done = !alive(t.flash);
        if (!done) {
            ++t.frames;
            const float f = frameOf(t.flash.obj);
            if (t.lastFrame >= 0 && f + 1.0f < t.lastFrame)
                ++t.passes;  // the flashes' animation wrapped: one pass played
            t.lastFrame = f;
            done = t.maxFrames > 0 ? t.frames >= t.maxFrames : t.passes > 0;
        }
        if (done) {
            ++s.passes;
            std::fprintf(stderr, "[sky] weather.lightning over after %d frames\n", t.frames);
            dropStorm(t);
            spareStorm(t);
            s.once.erase(s.once.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }

    if (!needStage() && s.stageRef) {
        ::gamecore::mod_stage::release(kStormStage);
        s.stageRef = false;
        std::fprintf(stderr, "[sky] stage %d's sheets let go\n", kStormStage);
    }
}

inline void fiberEntry(void*) {
    for (;;) {
        reconcile();
        ::gamecore::scrRun();
    }
}
inline void startFiber() {
    Sky& s = sky();
    if (s.fiber)
        return;
    s.fiber = true;
    mc::placedStart();
    if (!s.hooked) {
        s.hooked = true;
        ::kernel::platform::modHooksSetHost("_SCRStartLWS", &hookStartLws);
        ::kernel::platform::modHooksSetHost("_SCRStartLWSIgnorePause", &hookStartLws);
        ::kernel::platform::modHooksSetHost("animeTableKickRandomSE", &hookKickRandomSE);
        if (diagOn()) {
            ::kernel::platform::modHooksSetHost("updateParticleGeo", &hookParticleGeoDiag);
            ::kernel::platform::modHooksSetHostAfter("stagemanager_getStageNumberWithStageDataStrptr",
                                                     &hookStageNumberDiag);
            ::kernel::platform::modHooksSetHost("updateSEGeo", &hookSeGeoDiag);
        }
    }
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&fiberEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                  0x10000, 0, 8, nullptr);
}

// The look in force changed (mod_ambient's transition).
inline void lookChanged(const AmbientLook& k) {
    Sky& s = sky();
    s.wantSky = (k.skyMask & AmbientLook::kSky) ? k.sky : std::string();
    s.wantLightning = (k.skyMask & AmbientLook::kLightning) ? k.lightning : -1;
    s.wantRain = (k.skyMask & AmbientLook::kRain) ? k.rain : -1;
    if (s.wantSky == "model")
        s.modelSpec = k;
    if (!s.wantSky.empty() || s.wantLightning >= 0 || s.wantRain >= 0)
        startFiber();
}

inline void forget(const std::string& owner) {
    Sky& s = sky();
    s.requests.erase(
        std::remove_if(s.requests.begin(), s.requests.end(), [&](const AmbientCall& c) { return c.owner == owner; }),
        s.requests.end());
    for (Storm& t : s.once)
        if (t.owner == owner)
            t.maxFrames = 1;  // the fiber takes it away next frame
}

// The opening's cut-10 rain. The cut's script animation (OP1_CUT10_ANIM, its owner at the shot's base) keys nine
// particle tracks of the sheet OP1_c10_PARTICLE on its node 0 with no parent and follow mode 0 (AOM_DIAG_SKY's trace):
// two OP1_C10_RAIN emitters 19.38 up, five OP1_C10_RAIN_SPLASH and two OP1_C10_RAIN_SPLASH_UP at the ground. The cut
// does not move them: its camera stands 18 to 200 from them. In play the same nine are kicked from their rows
// (SequenceKickParticle) at the cut's offsets and the set is re-centred each frame: its two rain emitters over the
// camera, the ground offsets at the player's feet, through each emitter's own geometry pointer, which the game reads
// every frame (emitterQuatToAxis).
// RETAIL: the opening loads its sequences as stages 55, 42, 43, 44, 45; the stage table maps 44 to group 40 (DEMO1_3,
// cuts 10-12, which holds OP1_c10_PARTICLE).
constexpr int kRainStage = 44;
constexpr const char* kRainSheet = "OP1_c10_PARTICLE";
struct RainKey {
    const char* row;
    float key[3];
};
constexpr RainKey kRainSet[] = {
    {"OP1_C10_RAIN", {3.99f, 19.38f, -1.58f}},          {"OP1_C10_RAIN", {11.15f, 19.38f, 9.49f}},
    {"OP1_C10_RAIN_SPLASH", {13.70f, -0.55f, 10.43f}},  {"OP1_C10_RAIN_SPLASH", {2.90f, 0.0f, 4.66f}},
    {"OP1_C10_RAIN_SPLASH", {1.84f, 0.0f, 2.27f}},      {"OP1_C10_RAIN_SPLASH", {0.80f, 0.0f, 0.68f}},
    {"OP1_C10_RAIN_SPLASH", {-4.34f, 0.0f, -3.75f}},    {"OP1_C10_RAIN_SPLASH_UP", {13.21f, 0.34f, 11.61f}},
    {"OP1_C10_RAIN_SPLASH_UP", {8.27f, -0.35f, 5.54f}},
};
constexpr int kRainCount = static_cast<int>(sizeof(kRainSet) / sizeof(kRainSet[0]));
// The middle of the two rain emitters' keys, put over the camera.
constexpr float kRainMid[2] = {(3.99f + 11.15f) * 0.5f, (-1.58f + 9.49f) * 0.5f};

// A loaded row of that name, as effect.play finds one (every loaded _SParticleSheetData sheet).
inline std::uint32_t rainRow(const char* name) {
    std::uint32_t found = 0;
    mc::fx::forEachRow("_SParticleSheetData", [&](std::uint32_t row) {
        if (found == 0 && particleRowName(row) == name)
            found = row;
    });
    return found;
}
// The root of the set this frame: the rain over the camera, the ground at the player's feet.
inline bool rainRootNow(float out[3]) {
    float p[3];
    if (!mc::posOf(mc::playerObj(), p))
        return false;
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    out[0] = ctx->position[0] - kRainMid[0];
    out[1] = p[1];
    out[2] = ctx->position[2] - kRainMid[1];
    return true;
}
inline std::uint32_t rainNodeOf(std::int32_t link, std::uint32_t row) {
    std::uint32_t found = 0;
    mc::fx::forEachNode([&](std::uint32_t node) {
        const ::manager::ParticleEmitterList* const n = ps2ptr<::manager::ParticleEmitterList>(node);
        if (found == 0 && n->emitter.subLink == link && n->effectSheet.addr == row)
            found = node;
    });
    return found;
}
inline void pointRain(std::uint32_t gp, const float root[3], const float key[3]) {
    static thread_local const std::uintptr_t s_v = ::kernel::ps2mem::createPartition(0x20, 0x10);
    float* const quat = reinterpret_cast<float*>(s_v);
    float* const pos = quat + 4;
    quat[0] = quat[1] = quat[2] = 0.0f;
    quat[3] = 1.0f;
    for (int i = 0; i < 3; ++i)
        pos[i] = root[i] + key[i];
    pos[3] = 1.0f;
    ::manager::SetGeometryPointerGlobalState(ps2ptr<::manager::GeometryPointer>(gp),
                                             reinterpret_cast<const std::uint32_t*>(quat),
                                             reinterpret_cast<const std::uint32_t*>(pos));
}
// The rain's sheet quads. Cut 10 makes four op1_rain layout objects (OP1_CUT10's part, model OP1_RAIN_MODEL) from the
// type-5 nodes of its animation OP1_CUT10_ANIM (InitScriptAnimationObjChildren), at their frame-0 keys about its owner,
// and never moves them while its camera moves. In play the keys are read from that animation's resource while stage 44
// is loaded (GetObjectAnimationFloatFrame, frame 0, as the cut reads them), and each quad stands at the rain's root
// plus its key with its keyed turn, set each frame as the root follows the camera.
constexpr const char* kStreakAnim = "OP1_CUT10_ANIM";
constexpr const char* kStreakLayout = "OP1_CUT10";
constexpr const char* kStreakPart = "op1_rain";
constexpr std::uint32_t kStreakTrack = 5;

// The animation's resource as InitScriptAnimationObjChildren takes it: its AnimObjDef's module, +0x20.
inline const ::manager::AnimObjResource* streakResource() {
    const std::uint32_t sh = ma::symbolValue(std::string("SH_ScriptAnimationObjDef") + kStreakAnim);
    if (sh == 0 || !::kernel::ps2mem::isMapped(sh, sizeof(::kernel::SheetHeader)) ||
        ps2ptr<::kernel::SheetHeader>(sh)->count == 0)
        return nullptr;
    std::uint32_t row = 0;
    const std::uint32_t ash =
        mp::refSheet(mp::rowAddr(sh, 0) + offsetof(::manager::ScriptAnimationObjDef, animObjDefRef), &row);
    if (ash == 0)
        return nullptr;
    const std::uint32_t module = ps2ptr<::manager::AnimObjDef>(mp::rowAddr(ash, row))->resourceObj;
    if (module == 0 || !::kernel::ps2mem::isMapped(module, sizeof(::manager::AnimObjModule)))
        return nullptr;
    const std::uint32_t res = ps2ptr<::manager::AnimObjModule>(module)->resource;
    return res != 0 && ::kernel::ps2mem::isMapped(res, sizeof(::manager::AnimObjResource))
               ? ps2ptr<::manager::AnimObjResource>(res)
               : nullptr;
}
inline void readStreaks() {
    Sky& s = sky();
    s.streaksRead = true;
    s.streaks.clear();
    const ::manager::AnimObjResource* const r = streakResource();
    if (r == nullptr) {
        std::fprintf(stderr, "[sky] the rain's sheet quads: no resource of %s loaded\n", kStreakAnim);
        return;
    }
    std::string types;
    for (std::int32_t i = 0; i < r->nodeCount && i < 64; ++i) {
        const ::manager::AnimObjResourceNode* const n = ps2ptr<::manager::AnimObjResourceNode>(
            r->nodeRecs + static_cast<std::uint32_t>(i) * sizeof(::manager::AnimObjResourceNode));
        types += (types.empty() ? "" : " ") + std::to_string(n->nodeType);
        if (n->nodeType != kStreakTrack)
            continue;
        alignas(16)::manager::ObjectAnimationFrame f{};
        ::manager::GetObjectAnimationFloatFrame(0.0f, 0.0f, &f, r, i);
        Streak k;
        k.node = i;
        std::copy(f.translate, f.translate + 3, k.key);
        std::copy(f.rotate, f.rotate + 4, k.quat);
        std::copy(f.scale, f.scale + 3, k.scale);
        s.streaks.push_back(k);
        std::fprintf(stderr,
                     "[sky] rain sheet quad: %s node %d key (%.2f, %.2f, %.2f) turn (%.4f, %.4f, %.4f, %.4f) scale "
                     "(%.3f, %.3f, %.3f)\n",
                     kStreakAnim, i, k.key[0], k.key[1], k.key[2], k.quat[0], k.quat[1], k.quat[2], k.quat[3],
                     k.scale[0], k.scale[1], k.scale[2]);
    }
    std::fprintf(stderr, "[sky] %s: %d nodes, types %s; %zu sheet quads\n", kStreakAnim, r->nodeCount, types.c_str(),
                 s.streaks.size());
}
inline void placeStreaks(const float root[3]) {
    Sky& s = sky();
    if (!s.streaksRead)
        readStreaks();
    for (Streak& k : s.streaks) {
        mp::Added& a = k.a;
        if (a.obj != 0 && mc::lcOf(a.obj) == nullptr)
            a.obj = 0;
        alignas(16) float pos[4] = {root[0] + k.key[0], root[1] + k.key[1], root[2] + k.key[2], 1.0f};
        const bool made = a.obj == 0;
        if (a.obj == 0) {
            if (!a.failed.empty())
                continue;
            a.owner = "sky";
            a.id = "rain sheet quad";
            a.object = kStreakLayout;
            a.part = kStreakPart;
            a.anchor = "the camera";
            a.stage = kRainStage;
            a.scaleX = k.scale[0];
            a.scale = k.scale[1];
            a.scaleZ = k.scale[2];
            std::copy(pos, pos + 3, a.pos);
            std::string err;
            if (!mp::resolveAdded(a, err)) {
                a.failed = err;
                std::fprintf(stderr, "[sky] the rain's sheet quad (node %d) not placed: %s\n", k.node, err.c_str());
                continue;
            }
            mp::placeAdded(a);
            if (a.obj == 0)
                continue;
        }
        alignas(16) float q[4] = {k.quat[0], k.quat[1], k.quat[2], k.quat[3]};
        DebugSetObjectGeometry(a.obj, q, pos);
        const ::manager::LayoutClass* const lc = mc::lcOf(a.obj);
        if (made && lc != nullptr && ::kernel::ps2mem::isMapped(lc->quatPtr.addr, 16)) {
            const float* const t = ps2ptr<const float>(lc->quatPtr.addr);
            float w[3] = {0, 0, 0};
            mc::posOf(a.obj, w);
            std::fprintf(stderr,
                         "[sky] rain sheet quad node %d (%s %s): obj 0x%08x at (%.2f, %.2f, %.2f) turn (%.4f, %.4f, "
                         "%.4f, %.4f) scale (%.3f, %.3f, %.3f)\n",
                         k.node, a.object.c_str(), a.part.c_str(), a.obj, w[0], w[1], w[2], t[0], t[1], t[2], t[3],
                         lc->scale[0], lc->scale[1], lc->scale[2]);
        }
    }
}
inline void dropStreaks() {
    Sky& s = sky();
    for (Streak& k : s.streaks) {
        if (k.a.obj != 0) {
            k.a.gone = true;
            mp::unplaceAdded(k.a);
        }
        const std::uint32_t mem = k.a.mem;
        k.a = mp::Added{};
        k.a.mem = mem;
    }
    s.streaksRead = !s.streaks.empty();
}
inline void stopRain() {
    Sky& s = sky();
    dropStreaks();
    for (std::size_t i = 0; i < s.rainNodes.size(); ++i)
        if (s.rainNodes[i] != 0 &&
            rainNodeOf(s.rainLinks[i], ps2ptr<::manager::ParticleEmitterList>(s.rainNodes[i])->effectSheet.addr) ==
                s.rainNodes[i])
            ::manager::end_particle_emitter(0, static_cast<std::int32_t>(s.rainNodes[i]), 1);
    if (!s.rainNodes.empty())
        std::fprintf(stderr, "[sky] the rain stopped\n");
    s.rainNodes.clear();
    s.rainLinks.clear();
    s.rainStands = false;
}
inline void reconcileRain() {
    Sky& s = sky();
    if (s.wantRain != 1) {
        stopRain();
        s.rainFailed = false;
        if (s.rainRef) {
            ::gamecore::mod_stage::release(kRainStage);
            s.rainRef = false;
            std::fprintf(stderr, "[sky] stage %d's sheets let go\n", kRainStage);
        }
        return;
    }
    if (s.rainFailed)
        return;
    if (!s.rainRef) {
        if (!ma::loadStage(kRainStage)) {
            std::fprintf(stderr, "[sky] the rain: stage %d's sheets did not load\n", kRainStage);
            s.rainFailed = true;
            return;
        }
        s.rainRef = true;
        std::fprintf(stderr, "[sky] stage %d's sheets loaded (the opening's cut-10 rain)\n", kRainStage);
    }
    float root[3];
    if (!rainRootNow(root))
        return;
    std::copy(root, root + 3, s.rainRoot);
    s.rainLinks.resize(kRainCount, 0);
    s.rainNodes.resize(kRainCount, 0);
    bool any = false;
    for (int i = 0; i < kRainCount; ++i) {
        const std::uint32_t row = rainRow(kRainSet[i].row);
        if (row == 0) {
            std::fprintf(stderr, "[sky] the rain: no row %s/%s loaded with stage %d\n", kRainSheet, kRainSet[i].row,
                         kRainStage);
            s.rainFailed = true;
            stopRain();
            return;
        }
        std::uint32_t node = s.rainLinks[i] != 0 ? rainNodeOf(s.rainLinks[i], row) : 0u;
        if (node == 0) {
            // kicked (again: the row's emitter ran out) as effect.play kicks one, at its place in the set
            static thread_local const std::uintptr_t s_gp = ::kernel::ps2mem::createPartition(0x40, 0x10);
            std::memset(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s_gp)), 0, 0x40);
            pointRain(static_cast<std::uint32_t>(s_gp), root, kRainSet[i].key);
            s.rainLinks[i] =
                ::manager::SequenceKickParticle(static_cast<std::int32_t>(row), static_cast<std::int32_t>(s_gp));
            node = s.rainLinks[i] != 0 ? rainNodeOf(s.rainLinks[i], row) : 0u;
            std::fprintf(stderr, "[sky] rain emitter %d (%s) kicked: link 0x%08x node 0x%08x at (%.1f, %.1f, %.1f)\n",
                         i, kRainSet[i].row, static_cast<std::uint32_t>(s.rainLinks[i]), node,
                         root[0] + kRainSet[i].key[0], root[1] + kRainSet[i].key[1], root[2] + kRainSet[i].key[2]);
        } else {
            pointRain(node + static_cast<std::uint32_t>(offsetof(::manager::ParticleEmitterList, emitter) +
                                                        offsetof(::manager::ParticleEmitter, geometryPointer)),
                      root, kRainSet[i].key);
        }
        s.rainNodes[i] = node;
        any = any || node != 0;
    }
    placeStreaks(root);
    s.rainStands = any;
}

inline bool rainOn() {
    return sky().rainStands;
}

inline const char* skyName() {
    const Sky& s = sky();
    if (!s.wantSky.empty())
        return s.wantSky.c_str();
    return gameRow(kStormLayout, kDarkSkyRow) != nullptr ? "malus" : "world";
}

inline bool dispatch(AmbientCall& c) {
    Sky& s = sky();
    if (c.op == "weather_lightning") {
        startFiber();
        s.requests.push_back(c);
        return true;
    }
    if (c.op == "weather_get") {
        startFiber();  // so AOM_DIAG_SKY watches from a mod's first call
        mp::Live* const gameFlash = gameRow(kStormLayout, kFlash);
        const bool lightning = stormStands(s.loop) || !s.once.empty() || (gameFlash != nullptr && !s.gameFlash.off);
        c.out.push_back(lightning ? 1 : 0);
        c.out.push_back(s.passes);
        c.out.push_back(rainOn() ? 1 : 0);
        c.out.push_back(s.thunder);
        c.out.push_back(s.domeMoves);
        const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
        for (int i = 0; i < 3; ++i)
            c.out.push_back(ctx->position[i]);
        c.outStr = std::string(skyName()) + "|" +
                   (s.wantSky.empty() && s.wantLightning < 0 && s.wantRain < 0 ? "game" : "mod");
        auto add = [&](const char* name, const char* by, const char* state, std::uint32_t obj, const float* fallback) {
            float w[3] = {0, 0, 0};
            if (!mc::posOf(obj, w) && fallback != nullptr)
                std::copy(fallback, fallback + 3, w);
            c.outStr += std::string("|") + name + "\x1f" + by + "\x1f" + state;
            for (float v : w)
                c.out.push_back(v);
        };
        float dome[3];
        domeAt(dome);
        if (mp::Live* const l = gameRow(kWorldLayout, "SKY"))
            add("SKY_X", "game", "on", l->obj, nullptr);
        else if (s.worldHidden)
            add("SKY_X", "game", "hidden", 0, dome);
        if (!s.modelKey.empty())
            add(s.model.object.c_str(), "mod",
                s.model.obj != 0 ? "on" : (s.model.failed.empty() ? "waiting" : "failed"), s.model.obj, s.model.pos);
        if (mp::Live* const l = gameRow(kStormLayout, kDarkSkyRow))
            add(kDarkSky, "game", s.gameDark.off ? "off" : "on", l->obj, nullptr);
        if (gameFlash != nullptr)
            add(kFlash, "game", s.gameFlash.off ? "off" : "on", gameFlash->obj, nullptr);
        if (mp::Live* const l = gameRow(kStormLayout, kBolt))
            add(kBolt, "game", s.gameBolt.off ? "off" : "on", l->obj, nullptr);
        if (s.dark.obj != 0)
            add(kDarkSky, "mod", "on", s.dark.obj, s.dark.at);
        if (s.loop.flash.obj != 0)
            add(kFlash, "mod", "on", s.loop.flash.obj, s.loop.at);
        if (s.loop.bolt.obj != 0)
            add(kBolt, "mod", "on", s.loop.bolt.obj, s.loop.at);
        for (std::size_t i = 0; i < s.rainNodes.size(); ++i)
            if (s.rainNodes[i] != 0) {
                const ::manager::ParticleEmitter& e = ps2ptr<::manager::ParticleEmitterList>(s.rainNodes[i])->emitter;
                add(kRainSet[i].row, "mod", e.particles.count > 0 ? "on" : "waiting", 0, e.position);
            }
        if (s.wantRain == 1)
            for (const Streak& k : s.streaks) {
                float w[3] = {0, 0, 0};
                const bool on = k.a.obj != 0 && mc::posOf(k.a.obj, w);
                add("OP1_RAIN_MODEL", "mod", on ? "on" : (k.a.failed.empty() ? "waiting" : "failed"), k.a.obj,
                    on ? w : nullptr);
            }
        for (const Storm& t : s.once) {
            if (t.flash.obj != 0)
                add(kFlash, "mod", "once", t.flash.obj, t.at);
            if (t.bolt.obj != 0)
                add(kBolt, "mod", "once", t.bolt.obj, t.at);
        }
        return true;
    }
    c.err = "unknown operation " + c.op;
    return false;
}

}  // namespace mod_sky
}  // namespace gamecore
