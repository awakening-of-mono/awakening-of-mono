#pragma once
// Mods: a game stage a mod holds (included first by mod_colossus_backend.h). Every mod backend
// that needs a stage's sheets (an added object's def, a colossus, a mount, the swim motions, a terrain group, an
// arena) takes a reference on it here (take) and lets it go here (release). No ported body changes.
//
// The game lays a stage out (initstage) only when its own reference is the stage's first and the sheet manager
// really loaded it (status 0xDEAF; 0xDEB0 means the load was skipped, the segment and its objects still resident).
// A mod's reference loads the sheets without a layout, so the game's next reference is not the first and finds
// nothing laid out: Cenobia's arena came up empty after a mod had added one of her ruins. A stage a mod loaded is
// therefore kept as "not laid out" until an initstage of it runs, and when one of the game's reference paths
// returns with the stage still in that state, the initstage that path would have made is made after it.
//
// The order: a game reference path that is not a stage's first takes the stage as resident and returns at once,
// which a mod's load still on its way would make untrue, so the game's path waits for it first.
//
// The far side: the map's stream lets go of an area's stage when the player leaves it, and its last release deletes
// the stage's objects with its sheets. A mod's reference kept that release from being the last, so an area laid out
// while a mod held its stage stayed in the world wherever the player went.
// When the stream lets go and only mods hold the stage, its layout is taken down and its sheets stay (afterAreaRelease).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "../../kernel/platform/mod_hook_lua_backend.h"

namespace gamecore {

namespace mod_stage {

using ::kernel::platform::modhook::Frame;

struct Holds {
    std::vector<int> unlaid;                   // stages whose loaded sheets a mod loaded and no initstage has laid out
    std::vector<int> loading;                  // stages a mod's load has asked the sheet manager for and not yet got
    std::vector<std::pair<int, int>> modRefs;  // stage, the references mods hold on it
    bool unlaying = false;                     // a layout is being taken down: its load sweep left out
    bool hooks = false;
};
inline Holds& holds() {
    static Holds h;
    return h;
}

inline bool listed(const std::vector<int>& v, int stage) {
    return std::find(v.begin(), v.end(), stage) != v.end();
}
inline void unlist(std::vector<int>& v, int stage) {
    const auto it = std::find(v.begin(), v.end(), stage);
    if (it != v.end())
        v.erase(it);
}
inline bool isUnlaid(int stage) {
    return listed(holds().unlaid, stage);
}
inline void laidOut(int stage) {
    std::vector<int>& u = holds().unlaid;
    u.erase(std::remove(u.begin(), u.end(), stage), u.end());
}
inline std::uint16_t refsOf(int stage) {
    std::uint32_t* const sd = gcGetStageData(stage);
    return sd != nullptr ? reinterpret_cast<::gamecore::StageData*>(sd)->refCount : 0;
}
// A mod's load of the stage still on its way.
inline bool settling(int stage) {
    return listed(holds().loading, stage);
}
inline int modRefsOf(int stage) {
    for (const auto& r : holds().modRefs)
        if (r.first == stage)
            return r.second;
    return 0;
}
inline void addModRef(int stage, int d) {
    auto& v = holds().modRefs;
    for (auto it = v.begin(); it != v.end(); ++it)
        if (it->first == stage) {
            it->second += d;
            if (it->second <= 0)
                v.erase(it);
            return;
        }
    if (d > 0)
        v.emplace_back(stage, d);
}

inline bool hookInitstage(Frame& f) {
    laidOut(static_cast<int>(f.args[1].i));
    return false;
}

// Before one of the game's reference paths: a mod's load of the stage finished first.
inline void beforeGameLoad(int stage, const char* path) {
    if (!settling(stage))
        return;
    int frames = 0;
    while (settling(stage) && frames < 3600) {
        ::gamecore::scrRun();
        ++frames;
    }
    std::fprintf(stderr, "[mod-stage] stage %d: the game's %s waited %d frames for a mod's load of it\n", stage, path,
                 frames);
}

inline int stageOfPacked(std::int32_t packed) {
    return static_cast<int>((packed >> ::gamecore::kStageSegStageShift) & ::gamecore::kStageSegStageMask);
}
inline bool beforeInitiateStageLoad(Frame& f) {
    beforeGameLoad(stageOfPacked(static_cast<std::int32_t>(f.args[0].i)), "area stream");
    return false;
}
inline bool beforeAddByIndex(Frame& f) {
    beforeGameLoad(static_cast<int>(f.args[0].i), "reference");
    return false;
}
inline bool beforeAddPacked(Frame& f) {
    beforeGameLoad(stageOfPacked(static_cast<std::int32_t>(f.args[0].i)), "reference");
    return false;
}
inline bool beforeAddSplit(Frame& f) {
    beforeGameLoad(static_cast<std::int32_t>(f.args[0].i) >> 16, "reference");
    return false;
}
inline bool beforeLoadStageCore(Frame& f) {
    beforeGameLoad(static_cast<int>(f.args[1].i), "load");
    return false;
}

// The layout's load sweep left out while afterAreaRelease takes a layout down.
inline bool hookLoadVisible(Frame& f) {
    if (!holds().unlaying)
        return false;
    f.ret.i = 0;
    return true;
}
// After the map's stream let go of a stage (an area's, or one of its segment slots'): when only mods' references keep
// it and it is laid out, the objects the stream's last release would have deleted with the sheets are taken out now.
// initstage with the teardown flag runs initlayout's own teardown pass (unloadObj on every row's objects, the rows'
// object words cleared), its load sweep left out, and the stage is kept as not laid out, so the stream's next
// reference lays it out again (layOutAfter). Left laid out, stage 347's path object was a fifth record in Agro's
// four-record row of pathAreaTable at Pelagia's lake.
inline void afterAreaRelease(int stage) {
    const int mods = modRefsOf(stage);
    const unsigned refs = refsOf(stage);
    if (mods <= 0 || refs == 0 || refs > static_cast<unsigned>(mods) || isUnlaid(stage))
        return;
    Holds& h = holds();
    h.unlaying = true;
    initstage(::kernel::rootPtn, static_cast<std::uint64_t>(static_cast<std::int64_t>(stage)), ~0ull, ~0ull, 1, 1);
    h.unlaying = false;
    if (!isUnlaid(stage))
        h.unlaid.push_back(stage);
    std::fprintf(stderr,
                 "[mod-stage] stage %d: the map's stream let go of it and only mods hold it (%u refs): its layout's "
                 "objects taken down, its sheets kept\n",
                 stage, refs);
}
inline bool afterHandleStageUnload(Frame& f) {
    afterAreaRelease(stageOfPacked(static_cast<std::int32_t>(f.args[0].i)));
    return false;
}
inline bool afterReleaseByIndex(Frame& f) {
    afterAreaRelease(static_cast<int>(f.args[0].i));
    return false;
}
inline bool afterReleasePacked(Frame& f) {
    afterAreaRelease(stageOfPacked(static_cast<std::int32_t>(f.args[0].i)));
    return false;
}

// After one of the game's reference paths: the layout its first reference makes, when a mod's load took it.
inline void layOutAfter(int stage, std::uint64_t pool, std::uint64_t a3, std::uint64_t a4, std::uint64_t a5,
                        const char* path) {
    if (!isUnlaid(stage) || refsOf(stage) == 0)
        return;
    std::fprintf(stderr, "[mod-stage] stage %d: loaded by a mod, laid out for the game's %s (%u refs)\n", stage, path,
                 static_cast<unsigned>(refsOf(stage)));
    initstage(pool, static_cast<std::uint64_t>(static_cast<std::int64_t>(stage)), a3, a4, a5, 0);
    laidOut(stage);
}

inline bool afterInitiateStageLoad(Frame& f) {
    const std::int32_t packed = static_cast<std::int32_t>(f.args[0].i);
    const int stage = stageOfPacked(packed);
    const std::int32_t area = (packed >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask,
                       slot = (packed << 27) >> 27;
    layOutAfter(stage, ::kernel::rootPtn, static_cast<std::uint64_t>(area), static_cast<std::uint64_t>(slot), 1,
                "area stream");
    return false;
}
inline bool afterAddByIndex(Frame& f) {
    const int stage = static_cast<int>(f.args[0].i);
    layOutAfter(stage, ::kernel::rootPtn, ~0ull, ~0ull, 1, "reference");
    return false;
}
inline bool afterAddPacked(Frame& f) {
    const std::int32_t packed = static_cast<std::int32_t>(f.args[0].i);
    const int stage = stageOfPacked(packed);
    const std::uint32_t areaHi =
        static_cast<std::uint32_t>((packed >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask);
    const std::int32_t areaLow = (packed << 27) >> 27;
    layOutAfter(stage, ::kernel::rootPtn, areaHi, static_cast<std::uint64_t>(areaLow), 1, "reference");
    return false;
}
inline bool afterAddSplit(Frame& f) {
    const std::int32_t packed = static_cast<std::int32_t>(f.args[0].i);
    layOutAfter(packed >> 16, ::kernel::rootPtn, static_cast<std::uint32_t>(packed) & 0xffffu, ~0ull, 1, "reference");
    return false;
}
inline bool afterLoadStageCore(Frame& f) {
    layOutAfter(static_cast<int>(f.args[1].i), static_cast<std::uint64_t>(f.args[0].i),
                static_cast<std::uint64_t>(f.args[2].i), ~0ull, static_cast<std::uint64_t>(f.args[3].i), "load");
    return false;
}

inline void setHooks() {
    Holds& h = holds();
    if (h.hooks)
        return;
    h.hooks = true;
    using ::kernel::platform::modHooksSetHost;
    using ::kernel::platform::modHooksSetHostAfter;
    bool ok = modHooksSetHost("initstage", &hookInitstage);
    ok = modHooksSetHost("loadStageObjectVisible", &hookLoadVisible) && ok;
    ok = modHooksSetHost("initiateStageLoad", &beforeInitiateStageLoad) && ok;
    ok = modHooksSetHost("addStageSlotRefByIndex", &beforeAddByIndex) && ok;
    ok = modHooksSetHost("addStageSlotRefPacked", &beforeAddPacked) && ok;
    ok = modHooksSetHost("addStageSlotRefSplit", &beforeAddSplit) && ok;
    ok = modHooksSetHost("stagemanager_loadstagecore", &beforeLoadStageCore) && ok;
    ok = modHooksSetHostAfter("initiateStageLoad", &afterInitiateStageLoad) && ok;
    ok = modHooksSetHostAfter("addStageSlotRefByIndex", &afterAddByIndex) && ok;
    ok = modHooksSetHostAfter("addStageSlotRefPacked", &afterAddPacked) && ok;
    ok = modHooksSetHostAfter("addStageSlotRefSplit", &afterAddSplit) && ok;
    ok = modHooksSetHostAfter("stagemanager_loadstagecore", &afterLoadStageCore) && ok;
    ok = modHooksSetHostAfter("handleStageUnload", &afterHandleStageUnload) && ok;
    ok = modHooksSetHostAfter("releaseStageSlotRefByIndex", &afterReleaseByIndex) && ok;
    ok = modHooksSetHostAfter("releaseStageSlotRefPacked", &afterReleasePacked) && ok;
    if (!ok)
        std::fprintf(stderr, "[mod-stage] a stage reference path is not hookable in this exe\n");
}

// One reference on a stage for a mod, loading its sheets when it is the first. `status` is a PS2 word the sheet
// request writes; `wait` runs one frame. True when the sheets are resident (the load done or skipped as resident);
// on false the reference is still taken, for the caller to let go with release. Another mod's load of the stage still
// on its way is waited for first (not for a reference only, status null, which the caller takes on a stage it has
// just seen resident).
template <class Wait> inline bool take(int stage, int* status, Wait wait) {
    std::uint32_t* const sd = gcGetStageData(stage);
    if (sd == nullptr)
        return false;
    setHooks();
    for (int t = 0; status != nullptr && settling(stage) && t < 3600; ++t)
        wait();
    std::uint16_t& ref = reinterpret_cast<::gamecore::StageData*>(sd)->refCount;
    addModRef(stage, 1);
    if (++ref != 1)
        return true;
    holds().loading.push_back(stage);
    status[0] = 0;
    sheetMgrLoadSegmentIndex(0, stage, status);
    ::manager::sheetMgrNopSegmentIndex(0);
    for (int t = 0; static_cast<std::uint32_t>(status[0] - 0xdeaf) > 1 && t < 3600; ++t)
        wait();
    unlist(holds().loading, stage);
    if (status[0] == 0xdeaf && !isUnlaid(stage))
        holds().unlaid.push_back(stage);
    return static_cast<std::uint32_t>(status[0] - 0xdeaf) <= 1;
}
inline bool take(int stage, int* status) {
    return take(stage, status, [] { ::gamecore::scrRun(); });
}
// A mod's reference let go (the unload, when it is the last, waits for the sheet manager: a fiber's call).
inline void release(int stage) {
    if (gcGetStageData(stage) == nullptr)
        return;
    addModRef(stage, -1);
    ::gamecore::stagemanager_unloadstagecore(static_cast<std::uint64_t>(stage));
}
// One more reference on a stage the game holds resident, nothing to load: false when it holds none or a mod's load of
// it is still on its way.
inline bool addRef(int stage) {
    std::uint32_t* const sd = gcGetStageData(stage);
    if (sd == nullptr || reinterpret_cast<::gamecore::StageData*>(sd)->refCount == 0 || settling(stage))
        return false;
    setHooks();
    ++reinterpret_cast<::gamecore::StageData*>(sd)->refCount;
    addModRef(stage, 1);
    return true;
}
// A mod's reference let go while another still holds the stage, so nothing unloads: false when it would be the last.
inline bool dropRef(int stage) {
    std::uint32_t* const sd = gcGetStageData(stage);
    if (sd == nullptr || reinterpret_cast<::gamecore::StageData*>(sd)->refCount <= 1 || modRefsOf(stage) <= 0)
        return false;
    --reinterpret_cast<::gamecore::StageData*>(sd)->refCount;
    addModRef(stage, -1);
    return true;
}

}  // namespace mod_stage
}  // namespace gamecore
