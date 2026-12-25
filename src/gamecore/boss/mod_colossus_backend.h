#pragma once
// Mods step 5: the game side of the Lua `colossus` table,
// in main.cpp's unity build. A mod colossus is a stage's character object created with a
// host start function and a host-filled boss work, fought through a host-owned BossStatus row that a host hook on
// bossStatGetActiveBoss returns. The recipes are measured ones. Nothing here
// changes a ported body: game behaviour is reached through calls and the host hooks of mod_hook_lua_backend.h.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/memory/heap_link.h"
#include "../../kernel/platform/mod_colossus_lua_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/platform/mod_hook_lua_backend.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "coop_sigils_backend.h"
#include "mod_fight_ui_backend.h"
#include "../stage/mod_stage_hold_backend.h"
#include "boss_chara_work_struct.h"
#include "../../manager/collision/damage_def_struct.h"
#include "../stage/stage_data_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../debug/debug_hooks_backend.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);
void* get_game_camera(void* cameraman);        // camera/cam.h
inline void reset_game_camera(char* gameCam);  // camera/game_camera.h

namespace gamecore {
inline void* get_main_cameraman();     // camera/cameraman_manager.h
inline void forceLoadSeamlessStage();  // stage/stage_chip_area_query.h
namespace mod_sound {
// stage/mod_sound_backend.h, later in the unity build: colossus.music is music.play / music.stop.
inline bool play(const std::string& owner, const std::string& name, float vol, float fade, std::string& err);
inline void stop(float fade);
}  // namespace mod_sound
namespace mod_colossus {

using ::kernel::ps2mem::ps2ptr;
using ::kernel::platform::ColossusCall;
using ::kernel::platform::modhook::Frame;
namespace cs = ::gamecore::coop_sigils;

constexpr int kMaxPoints = 12;
constexpr int kMaxOpen = 3;  // weak classes are two attribute bits: three can be lit at once
constexpr int kGridN = 61;
constexpr std::uint32_t kMotionStride = 0xDCu;
constexpr float kDefaultWeights[4] = {0.34f, 0.034f, 0.51f, 0.34f};  // Valus's sigil row
// Unstreamed terrain answers a ray at the -300 floor plane.
constexpr float kFloorPlaneReject = -250.0f;
// Seconds of game time over which the host eases the body's height onto the ground under its feet.
constexpr float kGroundTau = 0.35f;
// With the player on the body: an idle cycle's knees and feet bob the followed height by about a unit a cycle, which
// the gripped surface carries as the acceleration that drops a grip.
constexpr float kHeldGroundTau = 3.0f;

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}
inline void wr(std::uint32_t a, std::uint32_t v) {
    *ps2ptr<std::uint32_t>(a) = v;
}
inline float rdf(std::uint32_t a) {
    return *ps2ptr<float>(a);
}
inline void wrf(std::uint32_t a, float v) {
    *ps2ptr<float>(a) = v;
}
inline std::uint32_t addrOf(const void* p) {
    return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));
}

struct TriRef {
    std::uint32_t packed;
    std::uint32_t original;
};
// A colossus's own side of a weak point: its light class while open (0 closed) and its strike weights.
struct Point {
    std::uint64_t cls = 0;
    float weights[4] = {kDefaultWeights[0], kDefaultWeights[1], kDefaultWeights[2], kDefaultWeights[3]};
};
// The weak points of one collision resource. Every object made from a def shares its collision data
// (initLayoutCharObj takes the def's entry +8), so twins share the triangles' attribute indices and the header's
// attribute table: one host table per resource, its points open while any of its colossi has them open.
struct WeakSurface {
    std::uint32_t coll = 0, table = 0, nAttr = 0, origTable = 0;
    std::int32_t origCount = 0;
    std::uint64_t base0 = 0, base1 = 0;
    std::vector<TriRef> tris[kMaxPoints];
    int group[kMaxPoints];               // the node of the first triangle: the glow rides it
    float local[kMaxPoints][3] = {};     // the centre in that node's frame
    std::uint64_t cls[kMaxPoints] = {};  // the class on the shared record: lit by any of its colossi
    int users = 0;
    WeakSurface() {
        for (int& g : group)
            g = -1;
    }
};

enum class State { Free, Loading, Ready, Unloading, Gone, Failed };

// A motion played once by measure_motion: the root's own travel (the game moves the root under a one-shot) and the
// slide of the lowest skeleton node while it stays lowest (a stance foot under a cycle the host frames), per motion
// frame, body-local and unscaled; turn in degrees a frame.
struct MotionInfo {
    float frames = 0, rootFwd = 0, rootSide = 0, rootTurn = 0, footFwd = 0, footSide = 0;
    int stanceTicks = 0;
    bool done = false;
};
struct Measure {
    std::string name;
    std::uint32_t rec = 0;
    bool loop = true, started = false;
    float frame = 0, frames = 0, lastFrame = -1, frameSum = 0;
    float root0[3] = {0, 0, 0}, yaw0 = 0;
    int node = -1, ticks = 0;
    float prev[3] = {0, 0, 0}, sumF = 0, sumS = 0;
    float drift[2] = {0, 0};  // the root's travel the hold took back, under a cycle the host frames
    std::uint32_t backRec = 0;
    float backRate = 0.225f;
};

struct TableBrain;  // mod_colossus_brain_backend.h
struct PathRun;     // mod_colossus_path_backend.h
struct Gaze;        // mod_colossus_gaze_backend.h
struct Looks;       // mod_colossus_looks_backend.h

struct Slot {
    int handle = 0;
    State state = State::Free;
    std::string reason, object, startName;
    int stage = 0;
    bool ownRef = false;
    // spawn's texture_stages: loaded before the colossus's own stage, so the game textures its model imports by name
    // (an import's aom_game_texture) resolve when its sheets are relocated; held until it is gone
    std::vector<int> texStages, texHeld;
    float x = 0, y = 0, z = 0, scale = 1, yaw = 0, sole = 5.3f, clearance = 0.4f, life = 100, gridHalf = 60;
    bool hasY = false;
    int points = 6;
    std::uint32_t gameObj = 0, def = 0, defClassWord = 0, obj = 0;
    // terrain sampled before the spawn
    float gcx = 0, gcz = 0, gstep = 2;
    int gn = 0;
    std::vector<float> gy;
    std::vector<std::uint8_t> gh;
    // boss work and brain
    std::uint32_t work = 0;
    bool brainUp = false;
    int brainTicks = 0;
    bool brainPaused = false;  // the workbench holds a table brain where it is (mod_workbench_backend.h)
    // motion
    std::map<std::string, std::uint32_t> motions;
    std::uint32_t motRec = 0, loopRec = 0, thenRec = 0;
    float motRate = 0.225f, motFrame = 0, loopRate = 0.225f, thenRate = 0.225f, lastFrame = -1;
    bool motLoop = true, motStarted = false, ctrlZeroed = false;
    float motBlend = 0, thenBlend = 0;  // frames ForceAcceptMotion interpolates from the pose before
    float outBlend = 0;                 // a one-shot's blend back into the loop (its blend_out, else its blend)
    bool measuring = false;
    Measure meas;
    std::map<std::string, MotionInfo> infos;
    // movement
    bool follow = true, moved = false, yawSet = false;
    // Under a cycle the host frames, the root goes back here each tick: such a cycle re-applies its own root travel
    // at every wrap and the body drifts off. A one-shot keeps its travel; `move` sets the place.
    bool holdOn = false;
    float hold[2] = {0, 0};
    std::vector<int> feet;      // the nodes that stand on the ground: spawn's `feet`, else the lowest once posed
    std::vector<int> specFeet;  // spawn's own `feet`, for the workbench's respawn after a reload
    // pose: a Lua on_pose callback and the host's foot IK, run between the
    // final local rotations and the world matrices the palettes are built from
    bool onPose = false;
    bool chains = false;  // cloth.chain's chains on this body (mod_cloth_backend.h), stepped in the pose window
    struct Leg {
        int n[3] = {-1, -1, -1};   // upper, lower, foot
        float off = 0;             // the smoothed height the foot is moved by
        float pre[3] = {0, 0, 0};  // the foot before the IK: x, y above the root, z
        bool posed = false;
        double sumBefore = 0, sumAfter = 0, sumGround = 0;
        float minBefore = 1e9f, minAfter = 1e9f;  // the planted part of a step
        int count = 0, unreached = 0;
        // The knee: a pole (body-local direction the knee turns toward), else the bend axis kept from the last well
        // bent pose (body-local), which a near-straight or reversed motion knee is solved about instead.
        bool hasPole = false, axisSet = false;
        float pole[3] = {0, 0, 0}, axis[3] = {0, 0, 0};
        int guarded = 0, flipped = 0;
        // Planting: the foot holds its world place while the body moves. With `stride` it is released when the
        // motion lifts its foot and lands where the motion's foot comes down (the gap it was left with closed over the
        // swing); a foot the motion keeps down steps once it is `reach` away, along an arc over `time` seconds.
        bool planted = false, swinging = false, follow = false, down = true;
        float at[3] = {0, 0, 0}, from[3] = {0, 0, 0}, to[3] = {0, 0, 0}, carry[2] = {0, 0};
        float t = 0, stance = 1e9f, length = 0, drift = 0, swingTicks = 0;
        float low = 1e9f, high = -1e9f;  // the motion's foot's recent lowest and highest above the pose's lowest foot
        int steps = 0, lastTick = -1, liftTick = 0, strideSteps = 0;
    };
    std::vector<Leg> legs;
    // The game's own leg IK on the motion playing (its record names a chain): it puts each foot on its ground
    // wherever the body is, so the ground follow reads the feet as the motion placed them, caught in the pose
    // CalcNodeQuaternionWithIK builds before its IK records run.
    bool gameIk = false;
    std::vector<std::array<float, 3>> ikPre;  // per `feet` node: x, y above the root, z
    int ikPreTick = -100;
    float ikStand = 0;  // the motion's lowest foot below the root, from the first capture (before any IK pass)
    bool ikStandSet = false;
    bool footIk = false, ikSolve = true, ikLowest = true, ikPlant = false;
    float ikLift = 0.4f, ikWeight = 1.0f, ikSmooth = 0.5f, ikMaxUp = 0.0f, ikMaxDown = 0.0f;
    float ikReach = 0.0f, ikStepTime = 0.35f, ikStepHeight = 0.0f, ikLead = 0.5f;  // reach, height 0: from the leg
    int ikMaxSwing = 0;                                                            // 0: half the legs
    bool ikStride = true;  // step with the motion's own stance and swing
    float ikBand = 0.15f;  // a foot stands while within this share of its swing height above its lowest
    int ikLogEvery = 0, ikPoses = 0;
    // shake
    bool shake = false;
    float gripDamage = 0;
    int shakeEvery = 40, shakeTick = 0;
    std::uint32_t shakeRec = 0;
    // fight
    bool fight = false, defeated = false, pendingDespawn = false;
    int hitsLogged = 0;
    // weak points; attrTable and nAttr mirror the surface's, for the developer views
    std::uint32_t mem = 0;  // this colossus's boss-work tables (slotMem)
    WeakSurface* surf = nullptr;
    std::uint32_t attrTable = 0, nAttr = 0;
    Point pt[kMaxPoints];
    std::vector<int> openList;  // the points open, in the order weak_open named them
    // brain and gaze record arenas, and the boss motion-speed work while this colossus's fiber runs
    std::uint32_t brainArena = 0, gazeArena = 0;
    alignas(16) std::uint8_t motSpd[0x20] = {};
    alignas(16) std::uint8_t blood[0x30] = {};  // this colossus's blood cells (kBloodCells)
    bool glow = false;
    float glowStrength = 1.0f;
    // a brain written as data (mod_colossus_brain_backend.h)
    std::shared_ptr<TableBrain> brain;
    // colossus.follow_path under a Lua brain (mod_colossus_path_backend.h)
    std::shared_ptr<PathRun> path;
    // colossus.look_at (mod_colossus_gaze_backend.h)
    std::shared_ptr<Gaze> gaze;
    // colossus.eye and colossus.weak_texture (mod_colossus_looks_backend.h)
    std::shared_ptr<Looks> looks;
    std::uint32_t looksArena = 0;
    // the player as the fight began
    bool captured = false;
    float pp[4] = {0, 0, 0, 1}, pq[4] = {0, 0, 0, 1}, php = 0, pgrip = 0;
};

// One block of host memory in the low 4 GB shared by every colossus: the boss row, the spawn's geometry and the ray
// scratch. Each colossus's boss-work tables are its own (slotMem).
struct HostBlock {
    std::uint32_t base = 0;
    std::uint32_t row = 0, gobj = 0, geo = 0, status = 0, clip = 0, ray = 0, objAry = 0, sheets = 0, replays = 0;
};
// hurt_player's damage sheets: a letter names its sheet by address and is read when the receiver takes it, later in
// the frame, so each blow of a frame has its own (a ring); a held letter is replayed from a copy (a ring of its own).
constexpr std::uint32_t kSheetBytes = 0x40, kSheets = 16, kReplaySheets = 4;
constexpr std::uint32_t kSaveBytes = 0x240;  // 0x24 + 8 per row; 60 rows fit below the next cell
constexpr std::uint32_t kAttrEntries = 64;
constexpr int kMaxColossi = 4;
// A colossus's boss-work tables, at these offsets in its block. The sheet slots of the parts' texture references
// (colossus.weak_texture) sit between the save area and the parts: a reference reaches back to its slot.
constexpr std::uint32_t kMemDamage = 0x000, kMemWeak = 0x040, kMemSave = 0x080, kMemTexSlots = 0x2C0, kMemParts = 0x300,
                        kMemGlow = 0x740, kMemBytes = 0xD40;
constexpr int kTexSlots = 16;
constexpr std::uint32_t kBossMotSpdBytes = 0x18;  // MotSpdCtrl's work: through the config word at +0x14
// The blood effect's cells, one block: the emitter's parameters, the pool's particle count and the ring's next entry.
constexpr std::uint32_t kBloodCells = cell::gamecore::bloodEmitParamF15;
constexpr std::uint32_t kBloodCellBytes = cell::gamecore::matrixInterpRingIndex + 4u - kBloodCells;
static_assert(kBloodCellBytes == 0x24);

struct Host {
    std::list<Slot> slots;  // a list: a spawn yields on the service fiber holding its Slot&
    std::list<WeakSurface> surfaces;
    // Freed blocks, reused by the next spawn: boss-work tables, attribute tables, brain and gaze arenas.
    std::vector<std::uint32_t> freeMem, freeTables, freeBrains, freeGazes, freeLooks;
    std::uint32_t focus = 0;     // the colossus the game's one-boss state follows while several are up
    std::uint32_t lightObj = 0;  // the colossus whose surface the sword light is testing
    bool focusWalk = false;      // a boss-group walk is running with the focus first (focusFirstWalk)
    std::int32_t focusWalks = 0;
    std::uint32_t interestLogged = 0;  // the focus the camera's interest was last logged for
    std::uint32_t lastHeld = 0;        // the colossus the player last held, and the focus ticks since they let go
    int offTicks = 1000000;
    int nextHandle = 1;
    std::vector<std::pair<int, int>> events;
    std::vector<std::pair<int, bool>> queue;  // handle, spawn (else despawn)
    bool serviceRunning = false;
    bool hooksOn = false;
    Slot* claim = nullptr;  // the slot whose loadObj is running: its start function is ours
    int bossDeadGuards = 0;
    // The sword light's weak-point walk (bossWeakPointHitDetection), its proximity walk (checkBossWeakPointHit) and
    // the light's hit effect (boot_weakpoint_hit_effect), counted while a fight is on.
    std::int32_t lightEntries = 0, proxEntries = 0, lightHits = 0;
    // Host work that may yield (fades, the Reminiscence entry), run on the service fiber after its spawn queue.
    std::vector<std::function<void()>> jobs;
    HostBlock mem;
    std::uint32_t excludeObj = 0;
    // hurt_player letters the player's post held, each with a copy of its sheet, replayed one a pass as the post's
    // last letter (hookBlowLetter), in the order they were sent.
    struct HeldBlow {
        std::uint32_t obj = 0;
        alignas(16) std::uint8_t body[0x60] = {};
        alignas(16) std::uint8_t sheet[kSheetBytes] = {};
    };
    std::deque<HeldBlow> held;
    std::uint32_t nextSheet = 0, nextReplay = 0;
    bool replaying = false;
    int blowWaits = 0;
    std::int32_t blowsDeferred = 0, blowsReplayed = 0;
    // The pose window: the slot being posed and the GetMotionMatrix call that builds its world matrices.
    Slot* posing = nullptr;
    int inIk = 0;              // inside CalcNodeQuaternionWithIK, whose own GetMotionMatrix call is not the final one
    bool ikFirstPose = false;  // that CalcNodeQuaternionWithIK has built no pose yet
    bool poseHooks = false;
    int poseConv = -1;  // which side of the local rotation the parent's frame multiplies, measured on first use
    std::int32_t pm[4] = {0, 0, 0, 0};
    std::uint8_t* pmRoot = nullptr;
    std::uint8_t* pmScale = nullptr;
};
inline Host& host() {
    static Host h;
    return h;
}

inline const HostBlock& block() {
    HostBlock& b = host().mem;
    if (b.base != 0)
        return b;
    constexpr std::uint32_t bytes = 0x240 + (kSheets + kReplaySheets) * kSheetBytes;
    b.base = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(bytes, 0x40));
    std::memset(ps2ptr<std::uint8_t>(b.base), 0, bytes);
    b.row = b.base;             // 0xF0, a BossStatus row
    b.gobj = b.base + 0x100;    // 0x20, the row's object cell
    b.status = b.base + 0x120;  // 0x10, the sheet request's status
    b.clip = b.base + 0x140;    // 0x60, a ray result
    b.ray = b.base + 0x1A0;     // 0x20, a ray's ends
    b.objAry = b.base + 0x1C0;  // 0x10, a one-object list
    b.geo = b.base + 0x1E0;     // 0x30, the spawn's pos, quat and scale
    b.sheets = b.base + 0x240;  // kSheets damage sheets (hurt_player), then kReplaySheets for held letters
    b.replays = b.sheets + kSheets * kSheetBytes;
    return b;
}
inline std::uint32_t takeBlock(std::vector<std::uint32_t>& freeList, std::uint32_t bytes) {
    std::uint32_t a = 0;
    if (!freeList.empty()) {
        a = freeList.back();
        freeList.pop_back();
    } else {
        a = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(bytes, 0x40));
    }
    if (a != 0)
        std::memset(ps2ptr<std::uint8_t>(a), 0, bytes);
    return a;
}
// damage 0x30, weakness 0x10, save kSaveBytes, parts kMaxPoints * 0x58, glow records kMaxPoints * 0x80
inline std::uint32_t slotMem(Slot& s) {
    if (s.mem == 0)
        s.mem = takeBlock(host().freeMem, kMemBytes);
    return s.mem;
}

inline Slot* slotOf(int handle) {
    for (Slot& s : host().slots)
        if (s.handle == handle)
            return &s;
    return nullptr;
}
inline Slot* slotOfObj(std::uint32_t obj) {
    for (Slot& s : host().slots)
        if (obj != 0 && s.obj == obj)
            return &s;
    return nullptr;
}
inline bool anyAlive() {
    for (const Slot& s : host().slots)
        if (s.state == State::Loading || s.state == State::Ready || s.state == State::Unloading)
            return true;
    return false;
}
inline Slot* fightSlot() {
    for (Slot& s : host().slots)
        if (s.fight && s.state == State::Ready && s.obj != 0)
            return &s;
    return nullptr;
}
// Colossi with an object: two or more turn on the host's stand-ins for the game's one boss (the focus).
inline int liveObjects() {
    int n = 0;
    for (const Slot& s : host().slots)
        n += (s.state == State::Ready || s.state == State::Unloading) && s.obj != 0 ? 1 : 0;
    return n;
}
inline Slot* focusSlot() {
    Slot* const s = slotOfObj(host().focus);
    return s != nullptr && s->state == State::Ready ? s : nullptr;
}

inline std::uint32_t playerObj() {
    return static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(addrOf(&gcGlobal()->playerGroup)));
}
inline std::uint32_t bossGroupFirst() {
    return static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(addrOf(&gcGlobal()->bossGroup)));
}
inline ::manager::LayoutClass* lcOf(std::uint32_t obj) {
    return obj != 0 ? ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj)) : nullptr;
}
inline bool posOf(std::uint32_t obj, float out[3]) {
    ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || lc->posPtr.addr == 0)
        return false;
    const float* p = ps2ptr<const float>(lc->posPtr.addr);
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    return true;
}
// Yaw (radians) is the host's and the mods' heading: 0 faces +Z, a quarter turn faces +X (localToWorld). The layout
// quaternion (0, s, 0, c) turns a character the other way (+Z toward -X for s > 0, measured on Dormin's head), so the
// sine's sign is flipped at this boundary.
inline void quatOfYaw(float yaw, float q[4]) {
    q[0] = 0.0f;
    q[1] = -std::sin(yaw * 0.5f);
    q[2] = 0.0f;
    q[3] = std::cos(yaw * 0.5f);
}
inline float yawOfQuat(const float* q) {
    return -2.0f * std::atan2(q[1], q[3]);
}
inline bool playerOnBody(std::uint32_t obj) {
    ::manager::LayoutClass* const lc = lcOf(playerObj());
    return lc != nullptr && obj != 0 && lc->hasGeometryPointer != 0 &&
           static_cast<std::uint32_t>(lc->geometryPointer.object) == obj;
}

// ------------------------------------------------ records by name

inline std::uint32_t recordOf(const char* name) {
    std::uint32_t c = 0;
    if (!::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name), c) || c == 0)
        return 0;
    return rd(c);
}
inline std::uint32_t refEntry(std::uint32_t ref) {
    using ::kernel::ps2mem::isMapped;
    if (!isMapped(ref, 4))
        return 0;
    const std::uint32_t tag = rd(ref);
    if ((tag & ::kernel::ps2mem::kBackRefOffsetMask) == 0 ||
        !isMapped(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask), 4))
        return 0;
    const std::uint32_t base = rd(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask));
    if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol) || !isMapped(base, 0x14) ||
        !isMapped(rd(base + 8u), 0x10))
        return 0;
    return rd(base + 16u) + ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                rd(rd(base + 8u) + 12u);
}
// The registry name of a code word (a def's start function).
inline const char* functionName(std::uint32_t word) {
    namespace nr = ::kernel::name_registry;
    const std::int32_t fn = nr::functionOf(word);
    if (fn < 0)
        return nullptr;
    for (std::uint32_t i = 0; i < nr::kRetailNameCount; ++i)
        if (nr::kRetailNames[i].function == fn)
            return nr::kRetailNames[i].name;
    return nullptr;
}

// Whether a motion record names a mot2_ikctrl_def chain with records: CalcNodeQuaternionWithIK's own test.
inline bool motionIkChained(std::uint32_t rec) {
    using ::kernel::ps2mem::isMapped;
    const std::uint32_t ref = rec + static_cast<std::uint32_t>(offsetof(::manager::MotionKind, ikChain));
    if (rec < 0x10000u || !isMapped(ref, 4))
        return false;
    const std::uint32_t back = rd(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
    if (back == 0 || !isMapped(ref - back, 4))
        return false;
    const std::uint32_t base = rd(ref - back);
    if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol) || !isMapped(base, 0x14))
        return false;
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(base);
    return h->dataAdrs != 0 && h->count > 0;
}
// A motion record's own name: the string at +0x00, which retail strips to "0" and an import's motion table
// (tools/import_gltf.py write_motion_table) sets to the motion's name. "" when it carries none.
inline const char* motionRecordName(std::uint32_t rec) {
    using ::kernel::ps2mem::isMapped;
    if (rec < 0x10000u || !isMapped(rec, 4))
        return "";
    const std::uint32_t name = rd(rec);
    if (name < 0x10000u || !isMapped(name, 2))
        return "";
    const char* const s = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name));
    return (s[0] == '0' && s[1] == 0) ? "" : s;
}
// A motion record by its name: its own (+0x00), else its animation's: the resource behind record +0x50 is
// "<dir>/<asset>_<name>.anb".
inline const char* motionName(std::uint32_t rec) {
    using ::kernel::ps2mem::isMapped;
    if (rec < 0x10000u)
        return "";
    if (const char* own = motionRecordName(rec); own[0] != 0)
        return own;
    const std::uint32_t res = refEntry(rec + 0x50u);
    if (res == 0 || !isMapped(res, 4))
        return "";
    const std::uint32_t name = rd(res);
    return isMapped(name, 1) ? reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name)) : "";
}
inline bool motionNamed(const char* resName, const std::string& want) {
    const std::string full(resName);
    const std::string tail = "_" + want + ".anb";
    return full == want ||
           (full.size() >= tail.size() && full.compare(full.size() - tail.size(), tail.size(), tail) == 0);
}
inline std::uint32_t findMotion(Slot& s, const std::string& name) {
    auto it = s.motions.find(name);
    if (it != s.motions.end())
        return it->second;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj));
    const std::uint32_t base = static_cast<std::uint32_t>(cc->defaultMotion);
    std::uint32_t found = 0;
    for (std::int32_t k = 0; k < 1024 && found == 0 && base >= 0x10000u; ++k)
        for (const std::int32_t sign : {1, -1}) {
            const std::uint32_t rec = base + static_cast<std::uint32_t>(sign * k) * kMotionStride;
            if (::kernel::ps2mem::isMapped(rec, kMotionStride) && motionNamed(motionName(rec), name)) {
                found = rec;
                break;
            }
        }
    s.motions[name] = found;
    return found;
}

// ------------------------------------------------ the game's particle effects by name

// Every row of every loaded _SParticleSheetData sheet ("DORMIN_PARTICLE"), as "<sheet>/<row>" and its record: the
// type's descriptor lists the loaded sheets (descriptor +0x40, node +0x38 the header, +0x54 the next); a row's name is
// at +0x24 (its npe resource path at +0).
inline void particleRows(std::vector<std::pair<std::string, std::uint32_t>>& out) {
    using ::kernel::ps2mem::isMapped;
    const std::uint32_t type = ::kernel::xff_import::resolveImport("_SParticleSheetData");
    if (type == 0 || !isMapped(type, sizeof(::kernel::SheetType)))
        return;
    const std::uint32_t desc = ps2ptr<::kernel::SheetType>(type)->typeDescriptor;
    if (desc == 0 || !isMapped(desc + 0x40u, 4))
        return;
    std::uint32_t node = rd(desc + 0x40u);
    for (int n = 0; node != 0 && n < 4096 && isMapped(node, 0x58); ++n, node = rd(node + 0x54u)) {
        const std::uint32_t hdr = rd(node + 0x38u);
        if (hdr == 0 || !isMapped(hdr, sizeof(::kernel::SheetHeader)))
            continue;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(hdr);
        if (h->type.addr != type || h->dataAdrs == 0 || h->count > 4096)
            continue;
        const std::string sheet =
            isMapped(h->name, 1) ? reinterpret_cast<const char*>(static_cast<std::uintptr_t>(h->name)) : "";
        const std::uint32_t stride = ps2ptr<::kernel::SheetType>(type)->recordSize;
        for (std::uint32_t k = 0; k < h->count; ++k) {
            const std::uint32_t rec = h->dataAdrs + k * stride;
            if (!isMapped(rec, 0x28))
                break;
            const std::uint32_t name = rd(rec + 0x24u);
            if (name != 0 && isMapped(name, 1))
                out.emplace_back(sheet + "/" + reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name)), rec);
        }
    }
}
// A row by its name alone (the first loaded sheet holding it) or by "<sheet>/<row>".
inline std::uint32_t particleRow(const std::string& want) {
    std::vector<std::pair<std::string, std::uint32_t>> rows;
    particleRows(rows);
    const bool qualified = want.find('/') != std::string::npos;
    for (const auto& r : rows)
        if (qualified ? r.first == want : r.first.compare(r.first.find('/') + 1, std::string::npos, want) == 0)
            return r.second;
    return 0;
}
// Kicks a particle row at a world place, as a motion's anime table does (animeTableKickEffKind ->
// SequenceKickParticle): a geometry pointer on the object's root node (-2) with the place as its local offset, so
// the emitter follows the object; its turn about the node's up is `yawRad`. The place the game reads back from
// that pointer goes to `got`.
inline bool kickParticleAt(std::uint32_t obj, std::uint32_t rec, const float w[3], float yawRad, float got[3]) {
    static thread_local const std::uintptr_t s_gp = ::kernel::ps2mem::createPartition(0x40, 0x10);
    ::manager::GeometryPointer* const gp = reinterpret_cast<::manager::GeometryPointer*>(s_gp);
    alignas(16) float qp[8];
    ::manager::GetMotionNodeQuaternionPosToolCoord(qp, qp + 4, static_cast<int>(obj), -2, 1);
    alignas(16) float M[16];
    ::manager::GetMatrixFromQuatPos(M, qp);
    // M's first three rows are the node's axes and the fourth its place (GetGeometryPointerPosition multiplies the
    // offset through them), so the offset is the place's projection onto each axis.
    const float d[3] = {w[0] - M[12], w[1] - M[13], w[2] - M[14]};
    alignas(16) float local[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (int a = 0; a < 3; ++a) {
        const float n2 = M[4 * a] * M[4 * a] + M[4 * a + 1] * M[4 * a + 1] + M[4 * a + 2] * M[4 * a + 2];
        local[a] = n2 > 1e-12f ? (d[0] * M[4 * a] + d[1] * M[4 * a + 1] + d[2] * M[4 * a + 2]) / n2 : 0.0f;
    }
    const float half = yawRad * 0.5f;
    alignas(16) float quat[4] = {0.0f, std::sin(half), 0.0f, std::cos(half)};
    std::memset(gp, 0, 0x40);
    ::manager::SetGeometryPointerNodePosState(gp, static_cast<std::int32_t>(obj), -2, quat, local);
    alignas(16) float back[4];
    ::manager::GetGeometryPointerPosition(back, gp);
    for (int a = 0; a < 3; ++a)
        got[a] = back[a];
    return ::manager::SequenceKickParticle(static_cast<std::int32_t>(rec),
                                           static_cast<std::int32_t>(static_cast<std::uint32_t>(s_gp))) != 0;
}

// ------------------------------------------------ terrain and rays

inline std::int32_t notColossus(void* obj, void*) {
    return addrOf(obj) != host().excludeObj && slotOfObj(addrOf(obj)) == nullptr ? 1 : 0;
}
// The ground query groundDropTick makes (list word230, playerPlaneJudgeFunc). It answers a colossus's body too,
// which is why the spawn samples the terrain before the object exists; the colossi already up are filtered out.
inline bool groundRay(float x, float z, float& y) {
    alignas(16) float from[4] = {x, 4000.0f, z, 1.0f};
    alignas(16) float to[4] = {x, -4000.0f, z, 1.0f};
    std::int32_t* const clip = ps2ptr<std::int32_t>(block().clip);
    std::memset(clip, 0, 0x60);
    const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(
        clip, from, to, static_cast<std::int32_t>(addrOf(&gcGlobal()->worldColiGroup)),
        liveObjects() > 0 ? &notColossus : nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPlaneJudgeFunc)),
        nullptr);
    if (hit == 0)
        return false;
    y = reinterpret_cast<const float*>(clip + 0x40 / 4)[1];
    return y > kFloorPlaneReject;
}
// The same list with every mod colossus filtered out, for ground beyond the pre-spawn grid.
inline bool liveTerrain(float x, float z, float& y) {
    alignas(16) float from[4] = {x, 4000.0f, z, 1.0f};
    alignas(16) float to[4] = {x, -4000.0f, z, 1.0f};
    std::int32_t* const clip = ps2ptr<std::int32_t>(block().clip);
    std::memset(clip, 0, 0x60);
    if (::manager::ClipCollisionDirectCallBack(clip, from, to,
                                               static_cast<std::int32_t>(addrOf(&gcGlobal()->worldColiGroup)),
                                               &notColossus, nullptr, nullptr, nullptr, nullptr) == 0)
        return false;
    y = reinterpret_cast<const float*>(clip + 0x40 / 4)[1];
    return y > kFloorPlaneReject;
}
inline int sampleGrid(Slot& s) {
    s.gn = kGridN;
    s.gstep = (2.0f * s.gridHalf) / static_cast<float>(kGridN - 1);
    s.gcx = s.x;
    s.gcz = s.z;
    s.gy.assign(static_cast<std::size_t>(kGridN * kGridN), 0.0f);
    s.gh.assign(static_cast<std::size_t>(kGridN * kGridN), 0);
    int hits = 0;
    for (int j = 0; j < kGridN; ++j)
        for (int i = 0; i < kGridN; ++i) {
            float y = 0;
            const float gx = s.gcx + static_cast<float>(i - kGridN / 2) * s.gstep;
            const float gz = s.gcz + static_cast<float>(j - kGridN / 2) * s.gstep;
            if (groundRay(gx, gz, y)) {
                s.gy[static_cast<std::size_t>(j * kGridN + i)] = y;
                s.gh[static_cast<std::size_t>(j * kGridN + i)] = 1;
                ++hits;
            }
        }
    return hits;
}
inline bool gridTerrain(const Slot& s, float x, float z, float& y) {
    if (s.gn == 0)
        return false;
    const int i = static_cast<int>(std::floor((x - s.gcx) / s.gstep + 0.5f)) + s.gn / 2;
    const int j = static_cast<int>(std::floor((z - s.gcz) / s.gstep + 0.5f)) + s.gn / 2;
    if (i < 0 || i >= s.gn || j < 0 || j >= s.gn || s.gh[static_cast<std::size_t>(j * s.gn + i)] == 0)
        return false;
    y = s.gy[static_cast<std::size_t>(j * s.gn + i)];
    return true;
}
inline bool terrainAt(const Slot* s, float x, float z, float& y) {
    return (s != nullptr && gridTerrain(*s, x, z, y)) || liveTerrain(x, z, y);
}

// A ray against one object only (the query findHangableWallByRaySweep makes).
inline bool bodyRay(std::uint32_t obj, const float a[3], const float b[3], float hit[3], int* group) {
    const HostBlock& m = block();
    ps2ptr<std::int32_t>(m.objAry)[0] = static_cast<std::int32_t>(obj);
    float* const ends = ps2ptr<float>(m.ray);
    for (int i = 0; i < 3; ++i) {
        ends[i] = a[i];
        ends[4 + i] = b[i];
    }
    ends[3] = ends[7] = 1.0f;
    std::int32_t* const clip = ps2ptr<std::int32_t>(m.clip);
    std::memset(clip, 0, 0x60);
    if (::manager::ClipCollisionDirectCallBackObjAry(clip, ends, ends + 4, ps2ptr<std::int32_t>(m.objAry), 1, nullptr,
                                                     nullptr, nullptr, nullptr, nullptr) == 0)
        return false;
    std::memcpy(hit, reinterpret_cast<const float*>(clip + 0x40 / 4), 12);
    if (group != nullptr)
        *group = (clip[1] >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    return true;
}

// ------------------------------------------------ heap and the save-backed region

inline void heapWalk(std::uint32_t ptn, std::uint32_t& freeTotal, std::uint32_t& largest) {
    freeTotal = largest = 0;
    if (ptn == 0)
        return;
    std::uint32_t block = ::kernel::heaplink::lnkAddr(ps2ptr<const ::kernel::MallocPtn>(ptn)->firstBlock), prev = 0;
    for (int guard = 0; block != 0 && block > prev && guard < 400000; ++guard) {
        const ::kernel::MallocAlloc* const a = ps2ptr<const ::kernel::MallocAlloc>(block);
        const std::uint32_t size = ::kernel::heaplink::lnkAddr(a->size);
        if (((a->prevAllocAndFlags >> 24) & 1u) == 0) {
            freeTotal += size;
            largest = size > largest ? size : largest;
        }
        prev = block;
        block = ::kernel::heaplink::lnkAddr(a->nextAlloc);
    }
}
// FNV-1a of the regions gameFlagCheckPointSave copies: flags, game work and the boss state. withoutReward leaves out
// the float work's max HP and max grip (words 11 and 12), which a death scene's reward raises.
inline std::uint32_t storyHash(bool withoutReward = false) {
    const std::uint32_t base = cell::gamecore::gamecoreBssBase + 0x3D0u;
    const std::uint8_t* const b = ps2ptr<const std::uint8_t>(base);
    const std::uint32_t reward = rd(cell::gamecore::gameFWorkTable) + 0x0Bu * 4u;
    std::uint32_t h = 2166136261u;
    for (std::uint32_t i = 0; i < 0x8F8u; ++i) {
        if (withoutReward && base + i >= reward && base + i < reward + 8u)
            continue;
        // gameFlagCheckPointSave clears game flags 626..632 in the save image, and the game clears 626 itself a few
        // hundred ticks into play: they are left out.
        std::uint8_t v = b[i];
        if (i == 0x4Eu)
            v = static_cast<std::uint8_t>(v & ~0xFCu);
        else if (i == 0x4Fu)
            v = static_cast<std::uint8_t>(v & ~0x01u);
        h = (h ^ v) * 16777619u;
    }
    return h;
}

// ------------------------------------------------ weak points

inline std::uint32_t partAt(const Slot& s, int i) {
    return s.mem + kMemParts + static_cast<std::uint32_t>(i) * 0x58u;
}
inline std::uint32_t saveAt(const Slot& s, int i) {
    return s.mem + kMemSave + 0x20u + static_cast<std::uint32_t>(i) * 8u;
}
inline std::uint32_t collOf(const Slot& s) {
    return s.obj != 0 ? cs::collInfoOf(s.obj) : 0u;
}
inline void writeAttr(const WeakSurface& f, int i) {
    const std::uint32_t at = f.table + (f.nAttr + static_cast<std::uint32_t>(i)) * 16u;
    const std::uint64_t keep = f.base0 & ~(cs::kPartIdMask | cs::kWeakMask | cs::kHardBit | cs::kTrigMask);
    *ps2ptr<std::uint64_t>(at) = keep | (static_cast<std::uint64_t>(i + 1) << 4) | cs::kDamageBit | (f.cls[i] << 54);
    *ps2ptr<std::uint64_t>(at + 8u) = f.base1;
}
inline WeakSurface* surfaceOf(std::uint32_t coll) {
    for (WeakSurface& f : host().surfaces)
        if (f.coll == coll && f.users > 0)
            return &f;
    return nullptr;
}
// Each move of the collision block puts the header's own attribute table back, so the host table is re-pointed
// every tick; the retagged triangles are checked too, in case the block was reloaded.
inline void ensureWeakTable(Slot& s) {
    const std::uint32_t coll = collOf(s);
    if (coll == 0)
        return;
    ::manager::CollisionDbHeader* const h = ps2ptr<::manager::CollisionDbHeader>(coll);
    if (s.surf == nullptr) {
        WeakSurface* f = surfaceOf(coll);
        if (f == nullptr) {
            const std::uint32_t n = cs::attrCount(coll);
            if (n == 0 || n + kMaxPoints > kAttrEntries)
                return;
            Host& hs = host();
            hs.surfaces.remove_if([](const WeakSurface& x) { return x.users == 0; });
            hs.surfaces.emplace_back();
            f = &hs.surfaces.back();
            f->coll = coll;
            f->nAttr = n;
            f->origTable = h->attributes.addr;
            f->origCount = h->attributeCount;
            f->table = takeBlock(hs.freeTables, kAttrEntries * 16u);
            std::memcpy(ps2ptr<std::uint8_t>(f->table), ps2ptr<std::uint8_t>(f->origTable), n * 16u);
            f->base0 = *ps2ptr<std::uint64_t>(f->origTable);
            f->base1 = *ps2ptr<std::uint64_t>(f->origTable + 8u);
            for (int i = 0; i < kMaxPoints; ++i)
                writeAttr(*f, i);
        }
        ++f->users;
        s.surf = f;
        s.attrTable = f->table;
        s.nAttr = f->nAttr;
    }
    const WeakSurface& f = *s.surf;
    if (h->attributes.addr != f.table) {
        h->attributes.addr = f.table;
        h->attributeCount = static_cast<std::int32_t>(f.nAttr + kMaxPoints);
    }
    for (int i = 0; i < kMaxPoints; ++i) {
        if (f.tris[i].empty())
            continue;
        const cs::Tri t = cs::triOf(coll, f.tris[i].front().packed);
        if (t.cell == 0 || t.attrIndex() == f.nAttr + static_cast<std::uint32_t>(i))
            continue;
        for (const TriRef& r : f.tris[i]) {
            const cs::Tri u = cs::triOf(coll, r.packed);
            if (u.cell != 0)
                u.setAttrIndex(f.nAttr + static_cast<std::uint32_t>(i));
        }
    }
}
// The last colossus of a resource gone: its triangles and the header's own table back, the host table freed.
inline void dropSurface(Slot& s) {
    WeakSurface* const f = s.surf;
    s.surf = nullptr;
    s.attrTable = 0;
    if (f == nullptr || --f->users > 0)
        return;
    const std::uint32_t coll = collOf(s);
    if (coll == f->coll) {
        for (const auto& list : f->tris)
            for (const TriRef& r : list) {
                const cs::Tri t = cs::triOf(coll, r.packed);
                if (t.cell != 0)
                    t.setAttrIndex(r.original);
            }
        ::manager::CollisionDbHeader* const h = ps2ptr<::manager::CollisionDbHeader>(coll);
        h->attributes.addr = f->origTable;
        h->attributeCount = f->origCount;
    }
    host().freeTables.push_back(f->table);
    f->table = 0;
}
inline void localToWorld(const Slot& s, const float l[3], float w[3]) {
    float root[3] = {0, 0, 0};
    posOf(s.obj, root);
    const float c = std::cos(s.yaw), sn = std::sin(s.yaw);
    const float lx = l[0] * s.scale, ly = l[1] * s.scale, lz = l[2] * s.scale;
    w[0] = root[0] + c * lx + sn * lz;
    w[1] = root[1] + ly;
    w[2] = root[2] - sn * lx + c * lz;
}
inline void worldToLocal(const Slot& s, const float w[3], float l[3]) {
    float root[3] = {0, 0, 0};
    posOf(s.obj, root);
    const float c = std::cos(s.yaw), sn = std::sin(s.yaw);
    const float dx = w[0] - root[0], dy = w[1] - root[1], dz = w[2] - root[2];
    l[0] = (c * dx - sn * dz) / s.scale;
    l[1] = dy / s.scale;
    l[2] = (sn * dx + c * dz) / s.scale;
}
// Retags point i's triangles: by collision group (one per skeleton node), by the PARTS field (attribute bits 4-9)
// of the record a triangle had before any point took it (`part` > 0: an imported model names its weak points so),
// or every triangle whose centre lies within `radius` of a body-local point. On a shared resource this defines the
// point for every colossus made from it.
inline int defineWeak(Slot& s, int i, bool byGroup, const std::vector<int>& groups, const float local[3], float radius,
                      int part = 0) {
    ensureWeakTable(s);
    const std::uint32_t coll = collOf(s);
    if (coll == 0 || s.surf == nullptr)
        return -1;
    WeakSurface& f = *s.surf;
    std::vector<TriRef>& mineTris = f.tris[i];
    for (const TriRef& r : mineTris) {
        const cs::Tri t = cs::triOf(coll, r.packed);
        if (t.cell != 0)
            t.setAttrIndex(r.original);
    }
    mineTris.clear();
    f.group[i] = -1;
    float target[3] = {0, 0, 0};
    if (!byGroup)
        localToWorld(s, local, target);
    const float r2 = radius * s.scale * radius * s.scale;
    float sum[3] = {0, 0, 0};
    const std::uint32_t mine = f.nAttr + static_cast<std::uint32_t>(i);
    cs::forEachTri(coll, [&](const cs::Tri& t) {
        bool take = false;
        float c[3] = {0, 0, 0};
        cs::worldCentre(s.obj, t, c);
        if (part > 0) {
            std::uint32_t was = t.attrIndex();
            if (was >= f.nAttr) {
                const int owner = static_cast<int>(was - f.nAttr);
                if (owner >= 0 && owner < kMaxPoints)
                    for (const TriRef& r : f.tris[owner])
                        if (r.packed == t.packed())
                            was = r.original;
            }
            take = was < f.nAttr && ((*ps2ptr<std::uint64_t>(f.table + was * 16u) & cs::kPartIdMask) >> 4) ==
                                        static_cast<std::uint64_t>(part);
        } else if (byGroup) {
            for (int g : groups)
                take = take || g == t.gi;
        } else {
            const float dx = c[0] - target[0], dy = c[1] - target[1], dz = c[2] - target[2];
            take = dx * dx + dy * dy + dz * dz <= r2;
        }
        const std::uint32_t idx = t.attrIndex();
        if (!take || idx == mine)
            return;
        std::uint32_t original = idx;
        if (idx >= f.nAttr) {
            // Another point's triangle: it moves here, keeping the record it had before any point took it.
            const int owner = static_cast<int>(idx - f.nAttr);
            if (owner < 0 || owner >= kMaxPoints)
                return;
            auto& theirs = f.tris[owner];
            for (auto it = theirs.begin(); it != theirs.end(); ++it)
                if (it->packed == t.packed()) {
                    original = it->original;
                    theirs.erase(it);
                    break;
                }
            if (original >= f.nAttr)
                return;
        }
        mineTris.push_back({t.packed(), original});
        if (f.group[i] < 0)
            f.group[i] = t.gi;
        for (int k = 0; k < 3; ++k)
            sum[k] += c[k];
    });
    for (const TriRef& r : mineTris) {
        const cs::Tri t = cs::triOf(coll, r.packed);
        if (t.cell != 0)
            t.setAttrIndex(mine);
    }
    const float n = static_cast<float>(mineTris.size());
    float centre[3];
    for (int k = 0; k < 3; ++k)
        centre[k] = n > 0 ? sum[k] / n : 0.0f;
    alignas(16) float pos[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (f.group[i] >= 0)
        cs::toNode(addrOf(lcOf(s.obj)), f.group[i], centre, pos);
    std::memcpy(f.local[i], pos, 12);
    return static_cast<int>(mineTris.size());
}
inline bool sharesSurface(const Slot& a, const Slot& b) {
    return a.surf != nullptr && a.surf == b.surf && (b.state == State::Ready || b.state == State::Loading);
}
// The classes of a resource's shared records: its points open on any of its colossi, numbered 1.. in the order
// they were opened, this colossus's own first. Returns how many.
inline int unionClasses(const Slot& s, const std::vector<int>& open, std::uint64_t out[kMaxPoints]) {
    for (int i = 0; i < kMaxPoints; ++i)
        out[i] = 0;
    std::uint64_t next = 1;
    const auto add = [&](int i) {
        if (i >= 0 && i < kMaxPoints && out[i] == 0)
            out[i] = next++;
    };
    for (int i : open)
        add(i);
    for (const Slot& x : host().slots)
        if (&x != &s && sharesSurface(s, x))
            for (int i : x.openList)
                add(i);
    return static_cast<int>(next - 1);
}
// One colossus's part rows: a point open on it takes strikes and carries the shared class, any other neither.
inline void writeParts(Slot& s) {
    for (int i = 0; i < s.points; ++i) {
        const std::uint32_t p = partAt(s, i);
        ps2ptr<::gamecore::BossPartsDamage>(p)->weakAttr = s.pt[i].cls << 54;
        for (int k = 0; k < 4; ++k)
            wrf(p + 4u + static_cast<std::uint32_t>(k) * 4u, s.pt[i].cls != 0 ? s.pt[i].weights[k] : 0.0f);
    }
}
// One stage: the listed points open with light classes 1.., every other one closed. A closed point keeps its life
// but takes no strike (weights 0) and is not lit (class 0 on its row and on its surfaces). Colossi sharing a
// resource share the lit records, so the classes count across them.
inline bool openWeak(Slot& s, const std::vector<int>& open, std::string* err = nullptr) {
    std::uint64_t cls[kMaxPoints];
    if (unionClasses(s, open, cls) > kMaxOpen) {
        if (err != nullptr)
            *err = "colossi made from the same object share their weak surfaces, and at most 3 can be lit across "
                   "them; close points on the other first";
        return false;
    }
    s.openList = open;
    for (int i = 0; i < kMaxPoints; ++i)
        s.pt[i].cls = 0;
    for (int i : open)
        s.pt[i].cls = cls[i];
    if (s.mem != 0)
        writeParts(s);
    if (s.surf == nullptr)
        return true;
    WeakSurface& f = *s.surf;
    for (int i = 0; i < kMaxPoints; ++i) {
        f.cls[i] = cls[i];
        writeAttr(f, i);
    }
    // The other colossi's rows follow the classes, which may have been renumbered.
    for (Slot& x : host().slots)
        if (&x != &s && sharesSurface(s, x) && x.mem != 0) {
            for (int i = 0; i < kMaxPoints; ++i)
                x.pt[i].cls = 0;
            for (int i : x.openList)
                x.pt[i].cls = cls[i];
            writeParts(x);
        }
    return true;
}
// A co-op style glow hold on each open point with life left: no skin paint exists on a mod colossus. A light
// class is one glow slot of the game's, so while several colossi are up a class the focus has lit is the focus's.
inline void holdGlow(Slot& s) {
    if (!s.glow || weakpointEffectEnable() == 0 || s.surf == nullptr)
        return;
    const WeakSurface& f = *s.surf;
    const Slot* const focus = liveObjects() > 1 ? focusSlot() : nullptr;
    for (int i = 0; i < s.points; ++i) {
        const Point& p = s.pt[i];
        const std::uint32_t part = partAt(s, i);
        if (p.cls == 0 || f.group[i] < 0 || !(rdf(part + 0x1Cu) - rdf(saveAt(s, i) + 4u) > 0.0f))
            continue;
        if (focus != nullptr && focus != &s && focus->surf != s.surf) {
            bool taken = false;
            for (int k = 0; k < focus->points; ++k)
                taken = taken || focus->pt[k].cls == p.cls;
            if (taken)
                continue;
        }
        ::gamecore::GlowSlot* const slot = glowSlots() + static_cast<std::uint32_t>(p.cls - 1);
        if (slot->active != 0 && slot->strength > s.glowStrength)
            continue;  // the sword's light or proximity glow is stronger
        ::gamecore::WeakPointEffectParams* const rec = ps2ptr<::gamecore::WeakPointEffectParams>(
            s.mem + kMemGlow + static_cast<std::uint32_t>(i) * cs::kGlowRecordStride);
        if (slot->active == 0) {
            std::memset(rec, 0, cs::kGlowRecordStride);
            rec->kind = static_cast<std::int32_t>(p.cls - 1);
            std::memcpy(&rec->lightRangeScale, ps2ptr<const std::uint8_t>(part + 0x34u), 4);
            std::memcpy(&rec->lightIntensityScale, ps2ptr<const std::uint8_t>(part + 0x38u), 4);
            alignas(16) float quat[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            alignas(16) float pos[4] = {f.local[i][0], f.local[i][1], f.local[i][2], 1.0f};
            ::manager::SetGeometryPointerNodePosState(&rec->hitGeom, static_cast<std::int32_t>(s.obj), f.group[i], quat,
                                                      pos);
        }
        const float f2 = rec->lightRangeScale, f3 = rec->lightIntensityScale;
        boot_weakpoint_effect(s.glowStrength, f2, f3, reinterpret_cast<std::uint32_t*>(rec));
    }
}

// ------------------------------------------------ the boss work, filled by the host

// SCRCharaInitBossWork's set-up from host tables, without what it writes to save-backed state: the back-stage save
// area (a host one instead) and game work 14 (calculateEntryWeights is asked for the continue path, which skips
// both). Boss work +0xEC starts at 1: the kill then skips checkDeadMotionLoadByScriptDataSystem, which reads the
// script data system a mod colossus does not have.
inline std::uint32_t initBossWork(Slot& s, void* partition, void* ctx) {
    const std::uint32_t base = slotMem(s);
    struct {
        std::uint32_t save, damage, weak, parts;
    } const m = {base + kMemSave, base + kMemDamage, base + kMemWeak, base + kMemParts};
    std::memset(ps2ptr<std::uint8_t>(base), 0, kMemBytes);
    wrf(m.damage + 0x00u, s.life);
    wrf(m.damage + 0x04u, s.life);
    wr(m.damage + 0x20u, 1u);
    const std::uint64_t cycle[3] = {1, 2, 3};
    for (int i = 0; i < s.points; ++i) {
        const std::uint32_t p = partAt(s, i);
        wr(p + 0x00u, static_cast<std::uint32_t>(i + 1) << 4);
        for (int k = 0; k < 4; ++k)
            wrf(p + 4u + static_cast<std::uint32_t>(k) * 4u, s.pt[i].weights[k]);
        wrf(p + 0x14u, 1.0f);
        wrf(p + 0x18u, s.life / static_cast<float>(s.points));
        ps2ptr<::gamecore::BossPartsDamage>(p)->weakAttr = cycle[i % 3]
                                                           << 54;  // every row weak, so the life sums all of them
        wrf(p + 0x30u, 360.0f);
        wrf(p + 0x34u, 2.0f);
        wrf(p + 0x38u, 10.0f);
        wrf(p + 0x3Cu, 1.0f);
        wrf(p + 0x40u, -1.0f);
    }

    const int pool = static_cast<int>(reinterpret_cast<std::intptr_t>(partition));
    int* const w = reinterpret_cast<int*>(::kernel::iosMallocAlign(pool, 0xF0, 0x10));
    std::memcpy(w, ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::bossWorkTemplate)), 0xF0);
    {
        // The boss motion-speed work is one cell; each colossus keeps its own and swaps it in for its tick.
        std::uint8_t* const g = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::bossMotSpdCtrl));
        std::uint8_t keep[kBossMotSpdBytes];
        std::memcpy(keep, g, kBossMotSpdBytes);
        MotSpdCtrl_Init(reinterpret_cast<char*>(g), 0);
        std::memcpy(s.motSpd, g, kBossMotSpdBytes);
        std::memcpy(g, keep, kBossMotSpdBytes);
    }
    w[0x3a] = static_cast<int>(m.save);
    w[0] = 0;
    w[1] = static_cast<int>(m.damage);
    w[2] = 1;
    w[3] = static_cast<int>(m.weak);
    w[4] = static_cast<int>(m.parts);
    w[0x15] = s.points;
    float* const f = reinterpret_cast<float*>(w);
    w[0x17] = static_cast<int>(reinterpret_cast<std::intptr_t>(::kernel::iosMallocAlign(pool, 4, 4)));
    *ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(w[0x17])) = 0;
    f[0x19] = 0.0f;
    f[0x1a] = 0.0f;
    f[0x10] = s.life;
    f[0x11] = s.life;
    initFadeParam(reinterpret_cast<::gamecore::BossWork*>(w)->fade, 1.0f);
    {
        // The cells describe the last boss's pool: left at this one's, a game boss alive would bleed one particle.
        std::uint8_t* const g = ps2ptr<std::uint8_t>(kBloodCells);
        std::uint8_t keep[kBloodCellBytes];
        std::memcpy(keep, g, kBloodCellBytes);
        w[0x14] = effect_blood_init(pool, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        matrixInterpRingIndex() = 0;
        std::memcpy(s.blood, g, kBloodCellBytes);
        std::memcpy(g, keep, kBloodCellBytes);
    }
    effectClearDamageWork();
    init_weakpoint_effect();
    BossSprStatusBegin();
    ::calculateEntryWeights(reinterpret_cast<::gamecore::BossWork*>(w), 1);
    bosslifebar_resethp(f[0x10], f[0x11]);
    w[0x12] = 0;
    w[0x3b] = 1;
    const std::uint32_t work = addrOf(w);
    wr(::manager::GetScriptCharacterClass(reinterpret_cast<std::uint8_t*>(ctx))->aiWork.addr, work);
    ::gamecore::SetScriptCharacterObjReleaseCallBackFunc(
        ctx,
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
        reinterpret_cast<void*>(w));
    for (int i = 0; i < s.points; ++i)
        s.pt[i].cls = 0;
    openWeak(s, {});
    return work;
}

// ------------------------------------------------ the brain's tick, on the colossus's own fiber

// The layout's position and orientation cells directly: DebugSetObjectGeometry re-initialises the character
// (initLayoutCharObj), which drops the motion every tick.
inline void writeRoot(const Slot& s, const float pos[3]) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0)
        return;
    float* const p = ps2ptr<float>(lc->posPtr.addr);
    float* const q = ps2ptr<float>(lc->quatPtr.addr);
    p[0] = pos[0];
    p[1] = pos[1];
    p[2] = pos[2];
    quatOfYaw(s.yaw, q);
}
// The lowest skeleton nodes once posed: the feet whose columns of the pre-spawn grid set the height.
inline void findFeet(Slot& s) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    float root[3] = {0, 0, 0};
    if (lc == nullptr || lc->nodeMatrices4.addr == 0 || !posOf(s.obj, root))
        return;
    const int n = lc->nbNodes;
    float lowest = 1e9f;
    for (int i = 0; i < n; ++i)
        lowest = std::fmin(lowest, lc->nodeMatrices4.get()[i].m[3][1]);
    s.feet.clear();
    for (int i = 0; i < n && s.feet.size() < 8; ++i)
        if (lc->nodeMatrices4.get()[i].m[3][1] < lowest + 0.15f * s.sole * s.scale)
            s.feet.push_back(i);
}
// The share of a host correction applied this tick, so it spreads over `tau` seconds of game time.
inline float settle(float tau) {
    const float k = gcGlobal()->gameDelta / tau;
    return k > 0.0f ? std::fmin(k, 1.0f) : 0.0f;
}
inline void followGround(Slot& s) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    float root[3] = {0, 0, 0};
    if (lc == nullptr || lc->nodeMatrices4.addr == 0 || !posOf(s.obj, root))
        return;
    if (s.feet.empty())
        findFeet(s);
    // Under foot IK the body sits on its lowest foot's ground and the IK bends the other legs up to theirs;
    // otherwise on the highest, every foot clear of its ground.
    const bool lowest = s.footIk && s.ikLowest;
    float need = lowest ? 1e9f : -1e9f;
    const auto take = [&](float x, float y, float z) {
        float ty = 0;
        if (terrainAt(&s, x, z, ty))
            need = lowest ? std::fmin(need, ty - (y - root[1])) : std::fmax(need, ty - (y - root[1]));
    };
    if (s.footIk && !s.legs.empty() && s.legs[0].posed) {
        // The feet as the motion placed them, before the IK moved them. Lowest: the pose's lowest foot marks the
        // motion's ground plane, and the plane goes onto the lowest ground under any foot, so every leg's IK lifts.
        float relMin = 1e9f, gMin = 1e9f;
        for (const Slot::Leg& l : s.legs) {
            float ty = 0;
            relMin = std::fmin(relMin, l.pre[1]);
            if (terrainAt(&s, l.pre[0], l.pre[2], ty))
                gMin = std::fmin(gMin, ty);
            else if (lowest)
                return;
        }
        if (lowest)
            need = gMin - relMin;
        else
            for (const Slot::Leg& l : s.legs)
                take(l.pre[0], l.pre[1] + root[1], l.pre[2]);
    } else if (s.gameIk && s.brainTicks - s.ikPreTick <= 3 && !s.ikPre.empty()) {
        // Under the game's IK the posed feet stand on their ground wherever the root is, so following them sinks
        // the body without end. The body stands its first capture's lowest foot (the motion's own, before the IK
        // records) on the lowest ground under a foot, and the IK lifts the others onto theirs. A foot whose ground
        // lies more than half that height from the ground under the root is reaching out (a paw's strike over a dip
        // took the body 47 units down) and is left out.
        float relMin = 1e9f, gMin = 1e9f, g0 = 0;
        for (const auto& f : s.ikPre)
            relMin = std::fmin(relMin, f[1]);
        if (!s.ikStandSet) {
            s.ikStand = relMin;
            s.ikStandSet = true;
        }
        if (!terrainAt(&s, root[0], root[2], g0))
            return;
        for (const auto& f : s.ikPre) {
            float ty = 0;
            if (terrainAt(&s, f[0], f[2], ty) && std::fabs(ty - g0) < -0.5f * s.ikStand)
                gMin = std::fmin(gMin, ty);
        }
        need = (gMin < 1e8f ? gMin : g0) - s.ikStand;
    } else {
        for (int i : s.feet) {
            if (i < 0 || i >= lc->nbNodes)
                continue;
            const float* m = &lc->nodeMatrices4.get()[i].m[0][0];
            take(m[12], m[13], m[14]);
        }
    }
    if (need < -1e8f || need > 1e8f)
        return;
    // A player on the body is thrown into a hang by the ground's acceleration under them (the player's
    // groundVelocityDeltaLen, against the control conditions), so the height eases toward the feet's ground over
    // kGroundTau of game time (kHeldGroundTau with the player on the body) instead of stepping; a move places it at
    // once.
    const float target = need + s.clearance;
    const float tau = playerOnBody(s.obj) ? kHeldGroundTau : kGroundTau;
    root[1] += s.moved ? target - root[1] : (target - root[1]) * settle(tau);
    writeRoot(s, root);
}
inline void tickMotion(Slot& s, ::manager::CharacterClass* cc, ::manager::AnimationClass* an) {
    if (s.motRec == 0 || an == nullptr)
        return;
    if (!s.ctrlZeroed) {
        ::manager::forceAcceptMotionControlChange(cc, 0);
        s.ctrlZeroed = true;
    }
    const float frames =
        static_cast<float>(::manager::GetMotionResourceFrames(static_cast<std::int32_t>(s.motRec) + 0x50));
    if (s.motLoop) {
        // The host owns a cyclic motion's frame (its shift rows are skipped: hookMotionShift). The game steps the
        // frame written here before posing and clamps a step past the end, so the host wraps a step early. The wrap
        // starts the cycle again blended from the pose before, as a shift row's interpolation does: a cycle's last
        // and first keys differ (stand's by enough to throw a gripping player into a hang at every wrap).
        s.motFrame += s.motRate;
        if (frames > 0.0f && s.motFrame + s.motRate > frames) {
            s.motFrame = std::fmax(0.0f, s.motFrame - frames);
            if (an->curAnimation.addr == s.motRec) {
                ::manager::ForceAcceptMotion(s.motBlend, reinterpret_cast<std::uint8_t*>(cc),
                                             static_cast<std::int32_t>(s.motRec));
                an->animationFrame = s.motFrame;
                return;
            }
        }
        if (an->curAnimation.addr != s.motRec)
            ::manager::ForceAcceptMotion(s.motBlend, reinterpret_cast<std::uint8_t*>(cc),
                                         static_cast<std::int32_t>(s.motRec));
        an->animationFrame = s.motFrame;
        return;
    }
    if (!s.motStarted) {
        ::manager::ForceAcceptMotion(s.motBlend, reinterpret_cast<std::uint8_t*>(cc),
                                     static_cast<std::int32_t>(s.motRec));
        an->animationFrame = 0.0f;  // ForceAcceptMotion keeps the last motion's frame
        s.motStarted = true;
        s.lastFrame = -1;
        return;
    }
    const float now = an->animationFrame;
    const bool ended =
        an->curAnimation.addr != s.motRec || now < s.lastFrame || (frames > 0.0f && now >= frames - 1.0f);
    s.lastFrame = now;
    if (!ended)
        return;
    const std::uint32_t next = s.thenRec != 0 ? s.thenRec : s.loopRec;
    s.motRec = next;
    s.motBlend = s.thenRec != 0 ? s.thenBlend : s.outBlend;
    s.motLoop = true;
    s.motRate = s.thenRec != 0 ? s.thenRate : s.loopRate;
    s.motFrame = 0;
    if (s.thenRec != 0)
        s.loopRec = s.thenRec, s.loopRate = s.thenRate;
    s.thenRec = 0;
}
inline bool nodeWorld(const Slot& s, int i, float out[3]) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    if (lc == nullptr || lc->nodeMatrices4.addr == 0 || i < 0 || i >= lc->nbNodes)
        return false;
    const float* m = &lc->nodeMatrices4.get()[i].m[0][0];
    out[0] = m[12];
    out[1] = m[13];
    out[2] = m[14];
    return true;
}
// A volume damage letter carrying a damage sheet, as a colossus's attack sends it; the player's damage class takes it
// if its body is inside the sphere. Returns the player's distance from its centre.
inline float sendBlow(const float at[3], float radius, float damage, int type, float power, float frames,
                      int reaction) {
    Host& h = host();
    const std::uint32_t sheet = block().sheets + (h.nextSheet++ % kSheets) * kSheetBytes;
    std::memset(ps2ptr<std::uint8_t>(sheet), 0, kSheetBytes);
    ps2ptr<::manager::DamageDef>(sheet)->lockPower =
        static_cast<std::int16_t>(std::clamp(power, -32768.0f, 32767.0f));  // a mod passes any number
    wrf(sheet + 0xCu, frames);
    for (std::uint32_t t = 0; t < 2; ++t) {
        wr(sheet + 0x10u + t * 8u, static_cast<std::uint32_t>(type));
        wrf(sheet + 0x14u + t * 8u, damage);
    }
    wr(sheet + 0x20u, static_cast<std::uint32_t>(reaction));
    alignas(16) float sphere[4] = {at[0], at[1], at[2], radius};
    // The receiver group a script's damage send names (SCRFuncDamageSendFunc): the global base info's +8.
    const std::uint32_t info = static_cast<std::uint32_t>(::manager::GetScriptAnimationGlobalBaseInfo());
    ::manager::SendDamageLetter(0, ps2ptr<const ::manager::ScriptAnimationGlobalBaseInfo>(info)->damageRecvGroup,
                                static_cast<std::int32_t>(sheet), sphere);
    float p[3] = {0, 0, 0};
    posOf(playerObj(), p);
    const float dx = p[0] - at[0], dy = p[1] - at[1], dz = p[2] - at[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
inline float rootYaw(const Slot& s) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    return lc != nullptr && lc->quatPtr.addr != 0 ? yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr)) : s.yaw;
}
inline float wrapPi(float a) {
    while (a > 3.14159265f)
        a -= 6.2831853f;
    while (a < -3.14159265f)
        a += 6.2831853f;
    return a;
}
// One tick of measure_motion, in place of tickMotion. The node read now was posed by the frame written last tick.
inline void tickMeasure(Slot& s, ::manager::CharacterClass* cc, ::manager::AnimationClass* an) {
    Measure& m = s.meas;
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    if (an == nullptr || lc == nullptr || lc->nodeMatrices4.addr == 0)
        return;
    if (!s.ctrlZeroed) {
        ::manager::forceAcceptMotionControlChange(cc, 0);
        s.ctrlZeroed = true;
    }
    float root[3] = {0, 0, 0};
    posOf(s.obj, root);
    if (!m.started) {
        m.started = true;
        m.frames = static_cast<float>(::manager::GetMotionResourceFrames(static_cast<std::int32_t>(m.rec) + 0x50));
        std::memcpy(m.root0, root, sizeof root);
        m.yaw0 = rootYaw(s);
        ::manager::ForceAcceptMotion(0.0f, reinterpret_cast<std::uint8_t*>(cc), static_cast<std::int32_t>(m.rec));
        an->animationFrame = 0.0f;  // ForceAcceptMotion keeps the last motion's frame
        m.lastFrame = -1.0f;
        return;
    }
    ++m.ticks;
    float step = 0.0f;
    bool ended = false;
    if (m.loop) {
        m.frame += 1.0f;
        step = 1.0f;
        ended = m.frame > m.frames;
        if (!ended) {
            if (an->curAnimation.addr != m.rec)
                ::manager::ForceAcceptMotion(0.0f, reinterpret_cast<std::uint8_t*>(cc),
                                             static_cast<std::int32_t>(m.rec));
            an->animationFrame = m.frame;
        }
    } else {
        const float now = an->animationFrame;
        ended = an->curAnimation.addr != m.rec || now < m.lastFrame || now >= m.frames - 1.0f || m.ticks > 4000;
        step = m.lastFrame < 0.0f ? 0.0f : now - m.lastFrame;
        m.lastFrame = now;
    }
    // The lowest node and its body-local place. A leg IK stands every foot on its own ground, so on a slope the lowest
    // posed foot can be one in its swing: under one, the feet as the motion placed them.
    int low = -1;
    float lowY = 1e9f, w[3], l[3];
    const auto take = [&](int i, const float* at) {
        if (at[1] < lowY)
            lowY = at[1], low = i, std::memcpy(w, at, sizeof w);
    };
    if (s.footIk && !s.legs.empty() && s.legs[0].posed)
        for (std::size_t i = 0; i < s.legs.size(); ++i)
            take(lc->nbNodes + static_cast<int>(i), s.legs[i].pre);
    else if (s.gameIk && s.brainTicks - s.ikPreTick <= 3 && !s.ikPre.empty())
        for (std::size_t i = 0; i < s.ikPre.size(); ++i)
            take(lc->nbNodes + static_cast<int>(i), s.ikPre[i].data());
    else
        for (int i = 0; i < lc->nbNodes; ++i)
            take(i, lc->nodeMatrices4.get()[i].m[3]);
    if (low >= 0) {
        worldToLocal(s, w, l);
        if (low == m.node && step > 0.0f) {
            m.sumF += l[2] - m.prev[2];
            m.sumS += l[0] - m.prev[0];
            m.frameSum += step;
            ++s.infos[m.name].stanceTicks;
        }
        m.node = low;
        std::memcpy(m.prev, l, sizeof l);
    }
    if (!ended)
        return;
    MotionInfo& info = s.infos[m.name];
    const float c = std::cos(m.yaw0), sn = std::sin(m.yaw0);
    const float dx = root[0] - m.root0[0] + m.drift[0], dz = root[2] - m.root0[2] + m.drift[1];
    const float frames = m.frames > 0.0f ? m.frames : 1.0f;
    info.frames = m.frames;
    info.rootSide = (c * dx - sn * dz) / s.scale / frames;
    info.rootFwd = (sn * dx + c * dz) / s.scale / frames;
    info.rootTurn = wrapPi(rootYaw(s) - m.yaw0) * 57.29578f / frames;
    info.footFwd = m.frameSum > 0.0f ? -m.sumF / m.frameSum : 0.0f;
    info.footSide = m.frameSum > 0.0f ? -m.sumS / m.frameSum : 0.0f;
    info.done = true;
    std::fprintf(stderr,
                 "[colossus] %d: measured %s (%s): %.0f frames over %d ticks, root %.4f fwd %.4f side %.3f deg a "
                 "frame, stance slide %.4f fwd %.4f side over %.0f frames\n",
                 s.handle, m.name.c_str(), m.loop ? "host frames" : "once", m.frames, m.ticks, info.rootFwd,
                 info.rootSide, info.rootTurn, info.footFwd, info.footSide, m.frameSum);
    s.measuring = false;
    s.motRec = m.backRec;
    s.motLoop = true;
    s.motRate = m.backRate;
    s.motFrame = 0;
    s.motStarted = false;
    s.yaw = rootYaw(s);
}
inline void tableBrainTick(Slot& s, void* ctx, ::manager::CharacterClass* cc, ::manager::AnimationClass* an);
inline void setPoseHooks();
inline void tableBrainInit(Slot& s, void* ctx);
inline bool tableBrainInited(const Slot& s);
inline bool tableBrainSet(Slot& s, const std::string& text, std::string& err, int& modes);
inline void tableBrainState(const Slot& s, ColossusCall& c);
inline void gazeTick(Slot& s, ::manager::CharacterClass* cc);
inline void gazeDrop(Slot& s);
inline bool gazeSet(Slot& s, const ColossusCall& c, std::string& err);
inline void gazeState(const Slot& s, ColossusCall& c);
inline void looksTick(Slot& s);
inline void looksDrop(Slot& s);
inline void chainsDrop(Slot& s);       // mod_cloth_backend.h
inline void chainsFromGroup(Slot& s);  // mod_cloth_backend.h
inline void weakTexturesFromGroup(Slot& s);
inline bool looksOp(Slot& s, ColossusCall& c);
inline void eyeAfterBrainInit(Slot& s);
inline void eyeOnAttack(Slot& s);
inline bool looksSigilFading(const Slot& s);
inline void pathLuaTick(Slot& s);
inline bool pathFollowOp(Slot& s, ColossusCall& c);
inline void pathState(const Slot& s, ColossusCall& c);

inline void brainTickBody(Slot& s, void* ctx) {
    ::manager::CharaCtrlResetAllScriptCtrlStatus(ctx);
    ++s.brainTicks;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj));
    ::manager::AnimationClass* const an = ::manager::GetAnimationClass(ps2ptr<std::uint8_t>(s.obj));
    if (s.measuring)
        tickMeasure(s, cc, an);
    else
        tickMotion(s, cc, an);
    // After the host re-asserts its motion: the character's own tables put Dormin's stand back each frame, and the
    // script step waits for a mode's motion to be the one playing.
    if (s.brain && !s.defeated && !s.measuring && !s.brainPaused)
        tableBrainTick(s, ctx, cc, an);
    if (s.path && !s.defeated && !s.measuring && !s.brainPaused)
        pathLuaTick(s);
    gazeTick(s, cc);
    looksTick(s);
    // A one-shot turns the root itself: the brain's yaw follows it unless a move set one this tick.
    if (!s.yawSet)
        s.yaw = rootYaw(s);
    s.yawSet = false;
    float now[3];
    const bool cycling = s.measuring ? s.meas.loop : s.motLoop;
    if (posOf(s.obj, now)) {
        if (!s.holdOn || !cycling) {
            s.hold[0] = now[0];
            s.hold[1] = now[2];
            s.holdOn = true;
        } else if (now[0] != s.hold[0] || now[2] != s.hold[1]) {
            if (s.measuring) {
                s.meas.drift[0] += now[0] - s.hold[0];
                s.meas.drift[1] += now[2] - s.hold[1];
            }
            now[0] = s.hold[0];
            now[2] = s.hold[1];
            writeRoot(s, now);
        }
    }
    const bool gameIk =
        !s.footIk && cc != nullptr && cc->ikEnable != 0 && an != nullptr && motionIkChained(an->curAnimation.addr);
    if (gameIk != s.gameIk) {
        s.gameIk = gameIk;
        setPoseHooks();
    }
    if (s.brainTicks > 2 && s.follow) {
        float root[3];
        if (posOf(s.obj, root))
            followGround(s);
    } else if (s.moved) {
        float root[3];
        if (posOf(s.obj, root))
            writeRoot(s, root);
    }
    s.moved = false;
    if (s.shake) {
        const std::uint32_t p = playerObj();
        if (p != 0 && playerOnBody(s.obj))
            ::gamecore::player_SetGripDamage(s.gripDamage, p);
        if (s.shakeRec != 0 && s.shakeTick++ % (s.shakeEvery > 0 ? s.shakeEvery : 40) == 0)
            ::manager::RequestCharacterClassAdditionMotionChange(reinterpret_cast<std::uint8_t*>(cc),
                                                                 static_cast<std::int32_t>(s.shakeRec));
    }
    ensureWeakTable(s);
    if (s.work != 0 && !s.defeated) {
        ::manager::DamageClass* const d = ::manager::GetDamageClass(ps2ptr<std::uint8_t>(s.obj));
        if (d->damageType == 3 && s.hitsLogged < 64) {
            ++s.hitsLogged;
            alignas(16) std::uint64_t attr[2] = {};
            ::manager::GetGeometryPointerSurfaceAttribute(attr, &d->hitGeometryPointer);
            std::fprintf(stderr, "[colossus] %d: hit, node %d, surface attribute 0x%016llx, kind %d, life %.3f\n",
                         s.handle, d->hitGeometryPointer.parentNodeId, static_cast<unsigned long long>(attr[0]),
                         d->weaponType, rdf(s.work + 0x44u));
        }
        holdGlow(s);
        ::gamecore::SCRExecBossPreProcess(s.work);
        if (!(rdf(s.work + 0x44u) > 0.0f)) {
            s.defeated = true;
            host().events.push_back({s.handle, ::kernel::platform::kColossusDefeated});
        }
    } else if (s.work != 0 && looksSigilFading(s)) {
        // The game's boss loop (runBossScriptLoop) runs the pre-process past the death, so the last point's sigil
        // flares and fades as the others did.
        ::gamecore::SCRExecBossPreProcess(s.work);
    }
}
// The boss motion-speed work (bossMotSpdCtrl) is one cell, which SCRExecBossPreProcess starts on a hit and steps
// every tick: each colossus has its own, in the cell only while its own fiber ticks. So are the blood cells, whose
// particle count bounds the walk over the pool of the boss being processed: a game boss's 256 ran past the pool of one.
inline void shrineHintConditions(const Slot& s);  // mod_shrine_backend.h
inline void brainTick(Slot& s, void* ctx) {
    std::uint8_t* const g = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::bossMotSpdCtrl));
    std::uint8_t* const blood = ps2ptr<std::uint8_t>(kBloodCells);
    std::uint8_t motSpdKeep[kBossMotSpdBytes];
    std::uint8_t bloodKeep[kBloodCellBytes];
    std::memcpy(motSpdKeep, g, kBossMotSpdBytes);
    std::memcpy(bloodKeep, blood, kBloodCellBytes);
    std::memcpy(g, s.motSpd, kBossMotSpdBytes);
    std::memcpy(blood, s.blood, kBloodCellBytes);
    brainTickBody(s, ctx);
    shrineHintConditions(s);
    std::memcpy(s.motSpd, g, kBossMotSpdBytes);
    std::memcpy(g, motSpdKeep, kBossMotSpdBytes);
    std::memcpy(s.blood, blood, kBloodCellBytes);
    std::memcpy(blood, bloodKeep, kBloodCellBytes);
}

// nico_dorminStart's set-up without its player HP and grip writes and its arrow work, then the host-filled boss
// work and the host's loop.
inline void brainEntry(void*) {
    void* const ctx = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    const std::uint32_t obj = addrOf(ctx);
    Slot* s = slotOfObj(obj);
    if (s == nullptr)
        s = host().claim;
    const int handle = s != nullptr ? s->handle : 0;
    // A colossus's AI work (MinotaurAWork): the boss work's cell, then the script data system's work at +0x10, which
    // a brain written as data runs on.
    constexpr int kAiWork = static_cast<int>(sizeof(::gamecore::MinotaurAWork));
    const int partitionSize = kAiWork + 0x156 + 4 + getEffectBloodWorkSize(1) + 0x33;
    void* const mem = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        static_cast<std::uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, partitionSize))));
    ::manager::GetScriptCharacterClass(reinterpret_cast<std::uint8_t*>(ctx))->ownedMemory = addrOf(mem);
    ::manager::CharaCtrlResetCtrlStatus(ctx);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(ctx);
    void* const work = _SCRMallocAlign(mem, kAiWork, 0x10);
    std::memset(work, 0, kAiWork);
    ::manager::GetScriptCharacterClass(reinterpret_cast<std::uint8_t*>(ctx))->aiWork.addr = addrOf(work);
    ::manager::CharaCtrlResetCtrlStatus(ctx);
    if (s != nullptr) {
        s->obj = obj;
        s->work = initBossWork(*s, mem, ctx);
        s->brainUp = true;
        std::fprintf(stderr, "[colossus] %d: brain up, obj 0x%08x, boss work 0x%08x, life %.2f/%.2f\n", handle, obj,
                     s->work, rdf(s->work + 0x44u), rdf(s->work + 0x40u));
    }
    ::gamecore::scrRunM(1);
    for (;;) {
        Slot* const cur = slotOf(handle);
        if (cur != nullptr && cur->obj == obj && cur->state == State::Ready && cur->brain && !tableBrainInited(*cur))
            tableBrainInit(*cur, ctx);
        else if (cur != nullptr && cur->obj == obj && cur->state == State::Ready)
            brainTick(*cur, ctx);
        else
            ::manager::CharaCtrlResetAllScriptCtrlStatus(ctx);
        ::gamecore::scrRunM(1);
    }
}

// ------------------------------------------------ the pose window
//
// ExecCharaGeometry runs CalcNodeQuaternionWithIK on the motion's local rotations, then the root dynamics and the gaze,
// then GetMotionMatrix builds the world matrices the skin palettes come from. A host hook on that GetMotionMatrix call
// runs the body, lets the host's foot IK and the mod's on_pose callback turn nodes, and rebuilds the matrices after
// each turn. The call inside CalcNodeQuaternionWithIK takes the same arguments, so a second host hook counts that
// depth and the window ignores it.

inline void poseBuild() {
    Host& h = host();
    ::kernel::platform::modhook::g_consume[::aom_mod_id::GetMotionMatrix] = 1;
    ::manager::GetMotionMatrix(h.pm[0], h.pm[1], h.pm[2], h.pm[3], h.pmRoot, h.pmScale);
}
inline const float* poseMatrix(int i) {
    return ps2ptr<const float>(static_cast<std::uint32_t>(host().pm[0]) + static_cast<std::uint32_t>(i) * 64u);
}
inline float* poseQuat(int i) {
    return ps2ptr<float>(static_cast<std::uint32_t>(host().pm[3]) + static_cast<std::uint32_t>(i) * 16u);
}
inline int poseNodes(const Slot& s) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    return lc != nullptr ? lc->nbNodes : 0;
}
inline void posePos(int i, float out[3]) {
    const float* m = poseMatrix(i);
    out[0] = m[12];
    out[1] = m[13];
    out[2] = m[14];
}

// 3x3 helpers, row-major rows as the game stores them (a point is a row times the matrix).
using M3 = std::array<float, 9>;
inline M3 m3mul(const M3& a, const M3& b) {
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
    return r;
}
inline M3 m3t(const M3& a) {
    return {a[0], a[3], a[6], a[1], a[4], a[7], a[2], a[5], a[8]};
}
inline M3 rowsOfQuat(const float* q) {
    alignas(16) float in[4] = {q[0], q[1], q[2], q[3]};
    ::vu0::vec4f r0, r1, r2;
    ::vu0::quat_matrix_rows(::vu0::load(in), r0, r1, r2);
    return {r0.x, r0.y, r0.z, r1.x, r1.y, r1.z, r2.x, r2.y, r2.z};
}
inline M3 rowsOfMatrix(const float* m) {
    M3 r{};
    for (int i = 0; i < 3; ++i) {
        const float l = std::sqrt(m[i * 4] * m[i * 4] + m[i * 4 + 1] * m[i * 4 + 1] + m[i * 4 + 2] * m[i * 4 + 2]);
        const float k = l > 1e-6f ? 1.0f / l : 1.0f;
        for (int j = 0; j < 3; ++j)
            r[i * 3 + j] = m[i * 4 + j] * k;
    }
    return r;
}
inline float m3diff(const M3& a, const M3& b) {
    float d = 0;
    for (int i = 0; i < 9; ++i)
        d = std::fmax(d, std::fabs(a[i] - b[i]));
    return d;
}
// A quaternion whose game rows are r: the textbook conversion, or its conjugate, whichever reproduces r.
inline void quatOfRows(const M3& r, float q[4]) {
    float x, y, z, w;
    const float t = r[0] + r[4] + r[8];
    if (t > 0.0f) {
        const float k = 0.5f / std::sqrt(t + 1.0f);
        w = 0.25f / k;
        x = (r[7] - r[5]) * k;
        y = (r[2] - r[6]) * k;
        z = (r[3] - r[1]) * k;
    } else if (r[0] > r[4] && r[0] > r[8]) {
        const float k = 2.0f * std::sqrt(1.0f + r[0] - r[4] - r[8]);
        w = (r[7] - r[5]) / k;
        x = 0.25f * k;
        y = (r[1] + r[3]) / k;
        z = (r[2] + r[6]) / k;
    } else if (r[4] > r[8]) {
        const float k = 2.0f * std::sqrt(1.0f + r[4] - r[0] - r[8]);
        w = (r[2] - r[6]) / k;
        x = (r[1] + r[3]) / k;
        y = 0.25f * k;
        z = (r[5] + r[7]) / k;
    } else {
        const float k = 2.0f * std::sqrt(1.0f + r[8] - r[0] - r[4]);
        w = (r[3] - r[1]) / k;
        x = (r[2] + r[6]) / k;
        y = (r[5] + r[7]) / k;
        z = 0.25f * k;
    }
    const float a[4] = {x, y, z, w}, b[4] = {-x, -y, -z, w};
    const bool conj = m3diff(rowsOfQuat(b), r) < m3diff(rowsOfQuat(a), r);
    std::memcpy(q, conj ? b : a, sizeof a);
}
// Turns node i about a world axis through its own origin by `rad` (right-handed); its children follow. False when
// the axis is degenerate or the rebuilt matrices miss the asked-for frame.
inline bool poseRotate(int i, const float axis[3], float rad) {
    const float l = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    if (!(l > 1e-6f) || !std::isfinite(rad))
        return false;
    if (std::fabs(rad) < 1e-7f)
        return true;
    const float x = axis[0] / l, y = axis[1] / l, z = axis[2] / l, c = std::cos(rad), sn = std::sin(rad), t = 1 - c;
    // Rodrigues for column vectors, transposed for the game's rows.
    const M3 col = {t * x * x + c,      t * x * y - sn * z, t * x * z + sn * y, t * x * y + sn * z, t * y * y + c,
                    t * y * z - sn * x, t * x * z - sn * y, t * y * z + sn * x, t * z * z + c};
    const M3 W = m3t(col);
    const M3 M = rowsOfMatrix(poseMatrix(i));
    float* const qp = poseQuat(i);
    const float q0[4] = {qp[0], qp[1], qp[2], qp[3]};
    const M3 R = rowsOfQuat(q0);
    const M3 want = m3mul(M, W);
    const auto apply = [&](int conv) {
        // conv 0: world = local x parent, so parent = R^T M; conv 1: world = parent x local, parent = M R^T.
        const M3 R2 = conv == 0 ? m3mul(m3mul(want, m3t(M)), R) : m3mul(m3mul(R, m3t(M)), want);
        float q[4];
        quatOfRows(R2, q);
        std::memcpy(qp, q, sizeof q);
        poseBuild();
        return m3diff(rowsOfMatrix(poseMatrix(i)), want);
    };
    Host& h = host();
    if (h.poseConv < 0) {
        float err[2];
        for (int conv = 0; conv < 2; ++conv) {
            err[conv] = apply(conv);
            std::memcpy(qp, q0, sizeof q0);
            poseBuild();
        }
        h.poseConv = err[0] <= err[1] ? 0 : 1;
        std::fprintf(stderr, "[pose] world frame = %s (miss %.5f, other %.5f)\n",
                     h.poseConv == 0 ? "local x parent" : "parent x local", err[h.poseConv], err[1 - h.poseConv]);
    }
    const float miss = apply(h.poseConv);
    if (miss > 1e-2f) {
        std::memcpy(qp, q0, sizeof q0);
        poseBuild();
        return false;
    }
    return true;
}

inline float vlen(const float a[3]) {
    return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
}
inline void vsub3(const float a[3], const float b[3], float o[3]) {
    o[0] = a[0] - b[0];
    o[1] = a[1] - b[1];
    o[2] = a[2] - b[2];
}
inline void vcross(const float a[3], const float b[3], float o[3]) {
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}
inline float vangle(const float a[3], const float b[3]) {
    const float la = vlen(a), lb = vlen(b);
    if (!(la > 1e-6f) || !(lb > 1e-6f))
        return 0.0f;
    const float d = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / (la * lb);
    return std::acos(std::clamp(d, -1.0f, 1.0f));
}

inline float vdot(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline bool vnorm(float a[3]) {
    const float l = vlen(a);
    if (!(l > 1e-6f))
        return false;
    a[0] /= l, a[1] /= l, a[2] /= l;
    return true;
}
// A direction between the body's frame and the world's (yaw only, as localToWorld turns a point).
inline void dirToWorld(const Slot& s, const float l[3], float w[3]) {
    const float c = std::cos(s.yaw), sn = std::sin(s.yaw);
    w[0] = c * l[0] + sn * l[2];
    w[1] = l[1];
    w[2] = -sn * l[0] + c * l[2];
}
inline void dirToLocal(const Slot& s, const float w[3], float l[3]) {
    const float c = std::cos(s.yaw), sn = std::sin(s.yaw);
    l[0] = c * w[0] - sn * w[2];
    l[1] = w[1];
    l[2] = sn * w[0] + c * w[2];
}

// Two-bone solve of one leg: the knee bends to the hip-target distance about `bend` (the motion's own axis when the
// leg is well bent and agrees with the kept one, else the kept one), the hip swings the foot onto the target, and with
// a pole the leg turns about the hip-target line until the knee points toward it. False when the target is out of
// reach (the leg then points at it as far as it goes).
inline bool solveLeg(const Slot& s, Slot::Leg& l, const float T[3]) {
    const int* n = l.n;
    float A[3], B[3], C[3], u[3], v[3], ax[3];
    posePos(n[0], A);
    posePos(n[1], B);
    posePos(n[2], C);
    vsub3(B, A, u);
    vsub3(C, B, v);
    const float a = vlen(u), b = vlen(v);
    float AT[3];
    vsub3(T, A, AT);
    const float d0 = vlen(AT);
    const float lo = std::fabs(a - b) * 1.001f + 1e-4f, hi = (a + b) * 0.999f;
    const bool reach = d0 >= lo && d0 <= hi;
    const float d = std::clamp(d0, lo, hi);
    vcross(u, v, ax);
    const float bent = vlen(ax) / (a * b);  // the sine of the knee's bend
    float kept[3] = {0, 0, 0};
    if (l.axisSet)
        dirToWorld(s, l.axis, kept);
    float k[3] = {ax[0], ax[1], ax[2]};
    if (bent > 0.1f && vnorm(k) && (!l.axisSet || vdot(k, kept) > 0.0f)) {
        float kl[3];
        dirToLocal(s, k, kl);
        std::memcpy(l.axis, kl, sizeof kl);
        l.axisSet = true;
    } else if (l.axisSet) {
        std::memcpy(k, kept, sizeof k);
        ++l.guarded;
    } else if (!vnorm(k)) {
        k[0] = k[1] = k[2] = 0.0f;
    }
    if (vlen(k) > 0.5f && a > 0.0f && b > 0.0f) {
        // The lower bone's new direction: the upper's turned about k by the bend the distance needs; the lower turns
        // there by the shortest arc, so it keeps its twist.
        const float want = std::acos(std::clamp((a * a + b * b - d * d) / (2 * a * b), -1.0f, 1.0f));
        float ud[3] = {u[0] / a, u[1] / a, u[2] / a}, vd[3];
        const float th = 3.14159265f - want, ct = std::cos(th), st = std::sin(th), kd = vdot(k, ud);
        float kxu[3];
        vcross(k, ud, kxu);
        for (int i = 0; i < 3; ++i)
            vd[i] = ud[i] * ct + kxu[i] * st + k[i] * kd * (1.0f - ct);
        float vn[3] = {v[0] / b, v[1] / b, v[2] / b}, r[3];
        vcross(vn, vd, r);
        const float ang = vangle(vn, vd);
        if (vlen(r) > 1e-6f)
            poseRotate(n[1], r, ang);
        else if (ang > 1.0f)
            poseRotate(n[1], k, ang);
    }
    posePos(n[2], C);
    float AC[3];
    vsub3(C, A, AC);
    vcross(AC, AT, ax);
    if (vlen(ax) > 1e-6f)
        poseRotate(n[0], ax, vangle(AC, AT));
    if (l.hasPole && d0 > 1e-4f) {
        float pw[3], at[3] = {AT[0] / d0, AT[1] / d0, AT[2] / d0};
        dirToWorld(s, l.pole, pw);
        posePos(n[1], B);
        float AB[3];
        vsub3(B, A, AB);
        const float pb = vdot(AB, at), pp = vdot(pw, at);
        float bp[3] = {AB[0] - at[0] * pb, AB[1] - at[1] * pb, AB[2] - at[2] * pb};
        float qp[3] = {pw[0] - at[0] * pp, pw[1] - at[1] * pp, pw[2] - at[2] * pp};
        if (vnorm(bp) && vnorm(qp)) {
            float c[3];
            vcross(bp, qp, c);
            const float ang = std::atan2(vdot(c, at), vdot(bp, qp));
            poseRotate(n[0], at, ang);
        }
    }
    // The knee as solved, against the kept axis: a reversed knee is a flip.
    posePos(n[0], A);
    posePos(n[1], B);
    posePos(n[2], C);
    vsub3(B, A, u);
    vsub3(C, B, v);
    vcross(u, v, ax);
    if (l.axisSet && vlen(ax) > 0.05f * a * b) {
        dirToWorld(s, l.axis, kept);
        if (vdot(ax, kept) < 0.0f)
            ++l.flipped;
    }
    return reach;
}

// Where a planted foot stands this pose: its place, or along its step. The motion's foot at (cx, cz), `h` above the
// pose's lowest foot. With `stride` the motion's own phases step it: the foot is let go when the motion lifts it and
// follows the motion's foot, the gap it was planted with closing over the swing (as long as the last swing took), and
// is planted again where it is when the motion sets it down. Otherwise, and for a foot the motion keeps down, the step
// starts once the motion's foot is `reach` from the place, toward a landing `lead` of the reach beyond it.
inline void plantFoot(Slot& s, Slot::Leg& l, const float C[3], float h, int swinging, int maxSwing, float out[3],
                      float& arc) {
    const int tick = s.brainTicks;
    const int dt = l.lastTick < 0 ? 0 : std::clamp(tick - l.lastTick, 0, 4);
    l.lastTick = tick;
    arc = 0.0f;
    if (!l.planted) {
        l.at[0] = C[0], l.at[2] = C[2];
        l.planted = true;
    }
    const float reach = s.ikReach > 0.0f ? s.ikReach : 0.4f * l.length;
    // The foot's range over the last cycle or so: both ends forget 1% of the range a pose, so a pose held long ago (a
    // stand, a turn) does not decide the walk's stance.
    if (l.low > l.high)
        l.low = l.high = h;
    const float range = l.high - l.low;
    l.low = std::fmin(l.low + 0.01f * range, h);
    l.high = std::fmax(l.high - 0.01f * range, h);
    const bool wasDown = l.down;
    l.down = h <= l.low + std::fmax(0.02f * l.length, s.ikBand * (l.high - l.low));
    if (s.ikStride && l.swinging && l.follow) {
        const float took = static_cast<float>(tick - l.liftTick);
        const float span = l.swingTicks > 0.0f ? l.swingTicks : 60.0f * std::fmax(s.ikStepTime, 0.05f);
        const float p = std::clamp(took / span, 0.0f, 1.0f), e = p * p * (3.0f - 2.0f * p);
        out[0] = C[0] + l.carry[0] * (1.0f - e);
        out[2] = C[2] + l.carry[1] * (1.0f - e);
        if (l.down || took > 3.0f * span) {
            l.swinging = l.follow = false;
            l.at[0] = out[0], l.at[2] = out[2];
            l.swingTicks = l.swingTicks > 0.0f ? 0.5f * (l.swingTicks + took) : took;
            ++l.steps;
            ++l.strideSteps;
        }
        return;
    }
    if (s.ikStride && wasDown && !l.down) {
        // The motion lifts the foot: let go from where it is, a reach step under way included.
        float cur[2] = {l.at[0], l.at[2]};
        if (l.swinging) {
            const float e = l.t * l.t * (3.0f - 2.0f * l.t);
            cur[0] = l.from[0] + (l.to[0] - l.from[0]) * e;
            cur[1] = l.from[2] + (l.to[2] - l.from[2]) * e;
        }
        l.swinging = l.follow = true;
        l.liftTick = tick;
        l.carry[0] = cur[0] - C[0];
        l.carry[1] = cur[1] - C[2];
        out[0] = cur[0];
        out[2] = cur[1];
        return;
    }
    if (l.swinging) {
        l.t += static_cast<float>(dt) / (60.0f * std::fmax(s.ikStepTime, 0.05f));
        if (l.t >= 1.0f) {
            l.swinging = false;
            l.at[0] = l.to[0], l.at[2] = l.to[2];
            ++l.steps;
        }
    } else {
        const float dx = C[0] - l.at[0], dz = C[2] - l.at[2], dd = std::sqrt(dx * dx + dz * dz);
        if (dd > reach && swinging < maxSwing) {
            l.swinging = true;
            l.t = 0.0f;
            l.from[0] = l.at[0], l.from[2] = l.at[2];
            l.to[0] = C[0] + dx / dd * reach * s.ikLead;
            l.to[2] = C[2] + dz / dd * reach * s.ikLead;
        }
    }
    if (l.swinging) {
        const float e = l.t * l.t * (3.0f - 2.0f * l.t);
        out[0] = l.from[0] + (l.to[0] - l.from[0]) * e;
        out[2] = l.from[2] + (l.to[2] - l.from[2]) * e;
        arc = (s.ikStepHeight > 0.0f ? s.ikStepHeight : 0.15f * l.length) * std::sin(3.14159265f * l.t);
    } else {
        out[0] = l.at[0];
        out[2] = l.at[2];
    }
}

inline void footIkPose(Slot& s) {
    if (s.legs.empty())
        return;
    float root[3] = {0, 0, 0};
    if (!posOf(s.obj, root))
        return;
    const int nodes = poseNodes(s);
    for (const Slot::Leg& l : s.legs)
        for (int k : l.n)
            if (k < 0 || k >= nodes)
                return;
    // The feet as the motion placed them, and the ground under each.
    const std::size_t nl = s.legs.size();
    std::vector<float> ground(nl, 0.0f);
    std::vector<std::uint8_t> has(nl, 0);
    float relMin = 1e9f;
    for (std::size_t k = 0; k < nl; ++k) {
        Slot::Leg& l = s.legs[k];
        float C[3];
        posePos(l.n[2], C);
        l.pre[0] = C[0];
        l.pre[1] = C[1] - root[1];
        l.pre[2] = C[2];
        l.posed = true;
        relMin = std::fmin(relMin, l.pre[1]);
        float g = 0;
        if (terrainAt(&s, C[0], C[2], g)) {
            ground[k] = g;
            has[k] = 1;
        }
    }
    ++s.ikPoses;
    int swinging = 0;  // reach steps under way; a stride step is the motion's
    for (const Slot::Leg& l : s.legs)
        swinging += l.swinging && !l.follow ? 1 : 0;
    const int maxSwing = s.ikMaxSwing > 0 ? s.ikMaxSwing : std::max(1, static_cast<int>(nl) / 2);
    for (std::size_t k = 0; k < nl; ++k) {
        Slot::Leg& l = s.legs[k];
        if (!has[k])
            continue;
        float A[3], B[3], C[3];
        posePos(l.n[0], A);
        posePos(l.n[1], B);
        posePos(l.n[2], C);
        if (l.length <= 0.0f) {
            float ab[3], bc[3];
            vsub3(B, A, ab);
            vsub3(C, B, bc);
            l.length = vlen(ab) + vlen(bc);
        }
        // The foot's height above the pose's lowest foot when it stands: the least it has been.
        l.stance = std::fmin(l.stance, l.pre[1] - relMin);
        float T[3] = {C[0], C[1], C[2]}, groundAt = ground[k];
        if (s.ikPlant) {
            const bool was = l.swinging && !l.follow;
            float arc = 0.0f, g = 0.0f;
            const float h = l.pre[1] - relMin;
            plantFoot(s, l, C, h, swinging, maxSwing, T, arc);
            swinging += (l.swinging && !l.follow ? 1 : 0) - (was ? 1 : 0);
            if (terrainAt(&s, T[0], T[2], g))
                groundAt = g;
            // With `stride` the foot keeps the motion's own height over the ground where it is put (its swing).
            T[1] = groundAt + (s.ikStride ? h : l.stance) + s.ikLift + arc;
        } else {
            // The foot keeps its height above the lowest foot of the pose (its swing) over its own ground.
            float goal = ground[k] + (l.pre[1] - relMin) + s.ikLift - C[1];
            if (s.ikMaxUp > 0.0f)
                goal = std::fmin(goal, s.ikMaxUp);
            if (s.ikMaxDown > 0.0f)
                goal = std::fmax(goal, -s.ikMaxDown);
            l.off += (goal - l.off) * std::clamp(s.ikSmooth, 0.0f, 1.0f);
            T[1] = C[1] + l.off * s.ikWeight;
        }
        const float before = C[1];
        if (s.ikSolve) {
            if (s.ikPlant && s.ikWeight < 1.0f)
                for (int i = 0; i < 3; ++i)
                    T[i] = C[i] + (T[i] - C[i]) * s.ikWeight;
            if (!solveLeg(s, l, T))
                ++l.unreached;
        }
        float C2[3];
        posePos(l.n[2], C2);
        if (s.ikPlant && s.ikSolve && !l.swinging) {
            const float dx = C2[0] - l.at[0], dz = C2[2] - l.at[2];
            l.drift = std::fmax(l.drift, std::sqrt(dx * dx + dz * dz));
        }
        l.sumBefore += before - ground[k];
        l.sumAfter += C2[1] - ground[k];
        l.sumGround += ground[k];
        l.minBefore = std::fmin(l.minBefore, before - ground[k]);
        l.minAfter = std::fmin(l.minAfter, C2[1] - ground[k]);
        ++l.count;
    }
    if (s.ikLogEvery > 0 && s.ikPoses % s.ikLogEvery == 0) {
        for (std::size_t k = 0; k < nl; ++k) {
            Slot::Leg& l = s.legs[k];
            if (l.count == 0)
                continue;
            std::fprintf(stderr,
                         "[footik] %d pose %d leg %d (nodes %d %d %d, %s): ground %.3f, foot above ground: mean %.3f "
                         "-> %.3f, lowest %.3f -> %.3f (before -> after, %d poses), %d out of reach; knee: %d solved "
                         "about the kept axis, %d reversed; planted: %d steps (%d with the motion), drift %.3f\n",
                         s.handle, s.ikPoses, static_cast<int>(k), l.n[0], l.n[1], l.n[2],
                         s.ikSolve ? "solving" : "measuring", l.sumGround / l.count, l.sumBefore / l.count,
                         l.sumAfter / l.count, l.minBefore, l.minAfter, l.count, l.unreached, l.guarded, l.flipped,
                         l.steps, l.strideSteps, l.drift);
            l.strideSteps = 0;
            l.sumBefore = l.sumAfter = l.sumGround = 0;
            l.minBefore = l.minAfter = 1e9f;
            l.count = l.unreached = 0;
            l.guarded = l.flipped = l.steps = 0;
            l.drift = 0.0f;
        }
    }
}

inline void chainsPose(Slot& s);  // mod_cloth_backend.h
struct Gaze;
inline Gaze* gazeIkArgs(Frame& f);  // mod_colossus_gaze_backend.h
inline void gazeIkAfter(Gaze* g, std::int32_t charObj);
inline bool hookGazeIk(Frame& f);
inline bool gazeAny();
inline bool hookIkDepth(Frame& f) {
    using ::kernel::platform::modhook::load;
    Host& h = host();
    Gaze* const gaze = gazeIkArgs(f);
    ++h.inIk;
    h.ikFirstPose = true;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::CalcNodeQuaternionWithIK] = 1;
    ::manager::CalcNodeQuaternionWithIK(load<std::int32_t>(f.args[0]), load<std::uint32_t>(f.args[1]),
                                        load<std::uint8_t*>(f.args[2]), load<std::int32_t>(f.args[3]),
                                        load<float>(f.args[4]));
    gazeIkAfter(gaze, load<std::int32_t>(f.args[0]));
    --h.inIk;
    return true;
}

inline bool hookPose(Frame& f) {
    using ::kernel::platform::modhook::load;
    Host& h = host();
    if (h.posing != nullptr)
        return false;
    const std::int32_t out = load<std::int32_t>(f.args[0]), lq = load<std::int32_t>(f.args[3]);
    if (h.inIk > 0) {
        // CalcNodeQuaternionWithIK's own call, before its IK records: the feet as the motion placed them. The
        // records build the same pose again with the legs solved (nico_IK_recomputeAll).
        if (!h.ikFirstPose)
            return false;
        for (Slot& x : h.slots) {
            if (x.state != State::Ready || x.obj == 0 || !x.gameIk || x.feet.empty())
                continue;
            ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(x.obj));
            float root[3];
            if (cc == nullptr || static_cast<std::int32_t>(cc->layout.nodeMatrices2.addr) != out ||
                cc->fkNodeQuaternions != lq || !posOf(x.obj, root))
                continue;
            h.pm[0] = out;
            h.pm[1] = load<std::int32_t>(f.args[1]);
            h.pm[2] = load<std::int32_t>(f.args[2]);
            h.pm[3] = lq;
            h.pmRoot = load<std::uint8_t*>(f.args[4]);
            h.pmScale = load<std::uint8_t*>(f.args[5]);
            poseBuild();
            const int nodes = poseNodes(x);
            x.ikPre.clear();
            for (int i : x.feet) {
                if (i < 0 || i >= nodes)
                    continue;
                float p[3];
                posePos(i, p);
                x.ikPre.push_back({p[0], p[1] - root[1], p[2]});
            }
            x.ikPreTick = x.brainTicks;
            h.ikFirstPose = false;
            return true;
        }
        return false;
    }
    Slot* s = nullptr;
    for (Slot& x : h.slots) {
        if (x.state != State::Ready || x.obj == 0 || !(x.onPose || x.footIk || x.chains))
            continue;
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(x.obj));
        if (cc != nullptr && static_cast<std::int32_t>(cc->layout.nodeMatrices2.addr) == out &&
            cc->fkNodeQuaternions == lq)
            s = &x;
    }
    if (s == nullptr)
        return false;
    AOM_HOST_PROF(ModPose);
    h.pm[0] = out;
    h.pm[1] = load<std::int32_t>(f.args[1]);
    h.pm[2] = load<std::int32_t>(f.args[2]);
    h.pm[3] = lq;
    h.pmRoot = load<std::uint8_t*>(f.args[4]);
    h.pmScale = load<std::uint8_t*>(f.args[5]);
    h.posing = s;
    poseBuild();
    if (s->chains)
        chainsPose(*s);
    if (s->footIk)
        footIkPose(*s);
    if (s->onPose)
        ::kernel::platform::modColossusRunPose(s->handle);
    h.posing = nullptr;
    return true;
}

// One host hook on CalcNodeQuaternionWithIK serves both: the pose window's depth count and look_at's chain.
inline void setIkHook() {
    ::kernel::platform::modHooksSetHost("CalcNodeQuaternionWithIK", host().poseHooks ? &hookIkDepth
                                                                    : gazeAny()      ? &hookGazeIk
                                                                                     : nullptr);
}

inline void setPoseHooks() {
    bool want = false;
    for (const Slot& x : host().slots)
        want = want ||
               ((x.onPose || x.footIk || x.gameIk || x.chains) && x.state != State::Gone && x.state != State::Free);
    if (want == host().poseHooks)
        return;
    ::kernel::platform::modHooksSetHost("GetMotionMatrix", want ? &hookPose : nullptr);
    host().poseHooks = want;
    setIkHook();
}

// ------------------------------------------------ host hooks

inline bool hookStart(Frame&) {
    const std::uint32_t ctx = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    if (slotOfObj(ctx) == nullptr && host().claim == nullptr)
        return false;
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&brainEntry),
                                reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)));
    return true;
}
inline bool hookActiveBoss(Frame& f) {
    if (fightSlot() == nullptr)
        return false;
    f.ret.i = static_cast<long long>(block().row);
    return true;
}
// The st_boss_dead guard: back to st_boss_status at once, with playerEnableDeath restored (the kill cleared it).
// The host's jump takes effect when this call returns, so the body must not run.
inline bool hookBossDead(Frame& f) {
    if (!anyAlive())
        return false;
    ++host().bossDeadGuards;
    *ps2ptr<std::int32_t>(cell::gamecore::playerEnableDeath) = 1;
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::st_boss_status))),
                                ::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    return true;
}
// A death during a mod fight is the mod's to handle: the story's game over would restart at a checkpoint with the
// colossus still loaded and work 13 counted.
inline bool hookGameOver(Frame&) {
    if (fightSlot() == nullptr)
        return false;
    for (const Slot& s : host().slots)
        if (s.fight && s.state == State::Ready && s.obj != 0)
            host().events.push_back({s.handle, ::kernel::platform::kColossusPlayerDied});
    return true;
}
// A hurt_player blow is processed last among the player's letters of its frame. The damage class keeps only the
// last letter of a pass (CheckDamageLetter overwrites its kind), and a blow that sweeps through the player arrives
// with the player's own landing message (SendCharaAttackMsg to itself, -3), which then took its place: the blow did
// nothing but the fall's 1 to 2 life. The letter is held here and replayed right before the control callback, a
// frame later when that frame's pass already holds a landing (hookBlowReplay). Blows held together (two colossi, or
// two of one brain's in a frame) are replayed one a pass, as one pass would keep only the last.
inline bool hookBlowLetter(Frame& f) {
    Host& h = host();
    if (h.replaying || fightSlot() == nullptr)
        return false;
    const auto* const letter = static_cast<const std::uint32_t*>(
        ::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    const std::uint32_t sheets = block().sheets;
    if (letter == nullptr || letter[0] != 0 || letter[5] < sheets || letter[5] >= sheets + kSheets * kSheetBytes ||
        static_cast<std::uint32_t>(f.args[0].i) != playerObj())
        return false;
    Host::HeldBlow& b = h.held.emplace_back();
    std::memcpy(b.body, letter, sizeof b.body);
    std::memcpy(b.sheet, ps2ptr<const std::uint8_t>(letter[5]), sizeof b.sheet);
    b.obj = static_cast<std::uint32_t>(f.args[0].i);
    ++h.blowsDeferred;
    f.ret.i = 0;
    return true;
}
// CheckDamageLetter carries two host hooks: a breakable whose fall cannot play (mod_placed_backend.h, set from its
// setHooks) is checked first, then the deferred player blows while a fight's hooks are on.
inline bool (*g_breakGuard)(Frame&) = nullptr;
inline bool g_blowHookOn = false;
inline bool hookDamageLetter(Frame& f) {
    if (g_breakGuard != nullptr && g_breakGuard(f))
        return true;
    return g_blowHookOn && hookBlowLetter(f);
}
inline bool hookBlowReplay(Frame& f) {
    Host& h = host();
    if (h.held.empty() || static_cast<std::uint32_t>(f.args[0].i) != h.held.front().obj)
        return false;
    Host::HeldBlow b = h.held.front();
    const ::manager::DamageClass* const dc = ::manager::GetDamageClass(ps2ptr<std::uint8_t>(b.obj));
    const std::uint32_t kindBefore = dc->damageType;
    // A landing or impact message this frame (kind 2 or 3) makes setDamageSheetFromObj refuse any sheet: the blow
    // waits for the next frame, up to 10.
    if (kindBefore >= 2 && kindBefore <= 3 && ++h.blowWaits <= 10)
        return false;
    h.held.pop_front();
    h.blowWaits = 0;
    const std::uint32_t sheet = block().replays + (h.nextReplay++ % kReplaySheets) * kSheetBytes;
    std::memcpy(ps2ptr<std::uint8_t>(sheet), b.sheet, sizeof b.sheet);
    reinterpret_cast<std::uint32_t*>(b.body)[5] = sheet;
    h.replaying = true;
    ::manager::CheckDamageLetter(static_cast<std::int32_t>(b.obj), reinterpret_cast<std::int32_t*>(b.body));
    h.replaying = false;
    std::fprintf(stderr, "[colossus] blow replayed: damage class kind %u -> %u, lock %d, damage %.2f, %zu held\n",
                 kindBefore, dc->damageType, dc->damageLock, dc->damageAmount, h.held.size());
    ++h.blowsReplayed;
    return false;
}
inline bool countLightHit(Frame&) {
    if (fightSlot() != nullptr)
        ++host().lightHits;
    return false;
}
// The colossus whose weak surface a sword-light test is on, while several are up: twins share a table, so the one
// with that point open.
inline std::uint32_t lightOwner(std::uint32_t surface) {
    const std::uint32_t at = static_cast<std::uint32_t>(
        ::manager::GetCollisionDBAttributeAdr(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(surface))));
    std::uint32_t any = 0;
    for (const Slot& s : host().slots) {
        if (s.state != State::Ready || s.obj == 0 || s.work == 0 || s.surf == nullptr)
            continue;
        const WeakSurface& f = *s.surf;
        if (at < f.table || at >= f.table + (f.nAttr + kMaxPoints) * 16u)
            continue;
        const int i = static_cast<int>((at - f.table) / 16u) - static_cast<int>(f.nAttr);
        if (i >= 0 && i < s.points && s.pt[i].cls != 0)
            return s.obj;
        any = any != 0 ? any : s.obj;
    }
    return any;
}
// bossWeakPointHitDetection and checkBossWeakPointHit read the part table of the boss group's first object for any
// surface they test. With several colossi up, the call runs with the surface's own colossus as that first object.
template <int Id, void (*Body)(std::uintptr_t, std::uint8_t (*)[16])>
inline bool lightWalk(Frame& f, std::int32_t& counter) {
    using ::kernel::platform::modhook::load;
    Host& h = host();
    if (fightSlot() != nullptr)
        ++counter;
    if (liveObjects() < 2 || h.lightObj != 0)
        return false;
    const std::uint32_t owner = lightOwner(static_cast<std::uint32_t>(f.args[0].i));
    if (owner == 0)
        return false;
    h.lightObj = owner;
    ::kernel::platform::modhook::g_consume[Id] = 1;
    Body(static_cast<std::uintptr_t>(f.args[0].i), load<std::uint8_t (*)[16]>(f.args[1]));
    h.lightObj = 0;
    return true;
}
inline bool hookLightEntry(Frame& f) {
    return lightWalk<::aom_mod_id::bossWeakPointHitDetection, &::gamecore::bossWeakPointHitDetection>(
        f, host().lightEntries);
}
inline bool hookProxEntry(Frame& f) {
    return lightWalk<::aom_mod_id::checkBossWeakPointHit, &::gamecore::checkBossWeakPointHit>(f, host().proxEntries);
}
// The boss group's first object, which the game's one-boss code reads (camera interest, the light, the death
// flow): while several colossi are up, the focus, or the light's own colossus inside a light test.
inline bool hookFirstObj(Frame& f) {
    Host& h = host();
    if (static_cast<std::uint32_t>(f.args[0].i) != addrOf(&gcGlobal()->bossGroup))
        return false;
    std::uint32_t obj = h.lightObj;
    if (obj == 0 && liveObjects() > 1)
        if (const Slot* const s = focusSlot())
            obj = s->obj;
    if (obj == 0)
        return false;
    f.ret.i = static_cast<long long>(obj);
    return true;
}
// The camera's boss interest (GAMEUTIL_get_boss_interest_position, and getBossOrDefaultPosition under a sight-on)
// walks the boss group with isysGroupForFirst itself, so it read the first colossus spawned. While several are up,
// the call runs with the focus first: the group's first live node and the focus's node trade objects for the call.
template <int Id, class Call> inline bool focusFirstWalk(Call&& call) {
    Host& h = host();
    if (h.focusWalk || liveObjects() < 2)
        return false;
    const Slot* const focus = focusSlot();
    if (focus == nullptr)
        return false;
    auto& mgr = ::kernel::getIsysManager();
    const int g = mgr.resolveGroupIndex(static_cast<std::int32_t>(addrOf(&gcGlobal()->bossGroup)));
    int first = 0, mine = 0;
    for (std::uint16_t i = mgr.groups[g].firstLink, n = 0; i != 0 && i < ::kernel::ISYS_MAX_NODES && n < 256;
         i = mgr.nodes[i].nextLink, ++n) {
        const ::kernel::IsysLinkNode& node = mgr.nodes[i];
        if (node.objDataPtr == 0 || node.deleteFlag != 0 || (::kernel::isysObjFlags(node.objDataPtr) & 1) != 0)
            continue;
        if (first == 0)
            first = i;
        if (static_cast<std::uint32_t>(node.objDataPtr) == focus->obj)
            mine = i;
    }
    if (first == 0 || mine == 0 || first == mine)
        return false;
    std::swap(mgr.nodes[first].objDataPtr, mgr.nodes[mine].objDataPtr);
    h.focusWalk = true;
    ++h.focusWalks;
    ::kernel::platform::modhook::g_consume[Id] = 1;
    call();
    h.focusWalk = false;
    std::swap(mgr.nodes[first].objDataPtr, mgr.nodes[mine].objDataPtr);
    return true;
}
inline bool hookBossInterest(Frame& f) {
    using ::kernel::platform::modhook::load;
    std::uint8_t* const out = load<std::uint8_t*>(f.args[0]);
    const bool ran = focusFirstWalk<::aom_mod_id::GAMEUTIL_get_boss_interest_position>([&] {
        f.ret.i = ::gamecore::GAMEUTIL_get_boss_interest_position(out, static_cast<std::int32_t>(f.args[1].i));
    });
    Host& h = host();
    const Slot* const focus = focusSlot();
    if (focus != nullptr && liveObjects() > 1 && focus->obj != h.interestLogged && f.ret.i == 1 && out != nullptr) {
        h.interestLogged = focus->obj;
        float p[3] = {0, 0, 0};
        posOf(focus->obj, p);
        const float* const q = reinterpret_cast<const float*>(out);
        std::fprintf(stderr, "[colossus] %d: camera boss interest (%.2f, %.2f, %.2f), %.1f from its root in XZ%s\n",
                     focus->handle, q[0], q[1], q[2],
                     std::sqrt((q[0] - p[0]) * (q[0] - p[0]) + (q[2] - p[2]) * (q[2] - p[2])),
                     ran ? ", the focus put first" : "");
    }
    return ran;
}
inline bool hookBossOrDefault(Frame& f) {
    using ::kernel::platform::modhook::load;
    return focusFirstWalk<::aom_mod_id::getBossOrDefaultPosition>(
        [&] { f.ret.i = static_cast<long long>(::gamecore::getBossOrDefaultPosition(load<void*>(f.args[0]))); });
}
// The life bar is one: every boss work's pre-process sets it each tick. While several colossi are up, only the
// focus's does.
inline bool hookLifeBar(Frame&) {
    if (liveObjects() < 2)
        return false;
    const Slot* const me = slotOfObj(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const Slot* const focus = focusSlot();
    return me != nullptr && focus != nullptr && me != focus;
}
// A brain's "held on to" condition times the player's hold on any boss. While several colossi are up, one holds
// only for the colossus the player is on.
inline bool hookHeldCondition(Frame& f) {
    if (liveObjects() < 2)
        return false;
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[0].i);
    if (slotOfObj(obj) == nullptr || playerOnBody(obj))
        return false;
    f.ret.i = 0;
    return true;
}
// No shift-row search while a character plays the host's motion or measures one (tickMotion and tickMeasure own
// their frame and their end). A cyclic motion's row shifts at once, so the pose was rebuilt every tick from the shift's
// target at frame 0.1, blended 0.011 of the way from the last pose (motInterpRatio = frame / 10): the legs crept and
// never strode.
inline bool hookMotionShift(Frame& f) {
    using ::kernel::platform::modhook::load;
    auto* const cc = load<::manager::CharacterClass*>(f.args[1]);
    const std::uint32_t anim = static_cast<std::uint32_t>(f.args[3].i);
    if (cc == nullptr || anim == 0)
        return false;
    for (const Slot& s : host().slots) {
        const bool mine = (s.motRec != 0 && anim == s.motRec) || (s.measuring && s.meas.rec != 0 && anim == s.meas.rec);
        if (s.state != State::Ready || s.obj == 0 || !mine)
            continue;
        if (::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj)) != cc)
            continue;
        f.ret.i = 0;
        return true;
    }
    return false;
}
inline void worldSetHooks();  // mod_world_backend.h: also owns bossStatGetActiveBoss's host hook
// _CalcLightLayoutObj scales a model's light matrix by the object's scale, and the skinned normals carry the scale
// again, so a colossus at scale 3 took 9 times the sun. An imported one keeps the scale out of the matrix, which what
// is stuck in its body shares, and its own draws divide by it (GsMeshBackend::importedLightScale).
inline bool hookLightScale(Frame& f) {
    using ::kernel::platform::modhook::addrToHost, ::kernel::platform::modhook::load;
    const float* const scale = load<const float*>(f.args[2]);
    for (const auto& kv : ::manager::getGsMeshBackend().importedLightScale)
        if (scale == &ps2ptr<::manager::LayoutClass>(kv.first)->scale[0]) {
            *static_cast<::kernel::Mat4*>(addrToHost(static_cast<std::uint64_t>(f.args[0].i))) =
                *static_cast<const ::kernel::Mat4*>(addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
            return true;
        }
    return false;
}
inline void setLightScale(std::uint32_t obj, float scale) {
    auto& m = ::manager::getGsMeshBackend().importedLightScale;
    const std::uint32_t layout = addrOf(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj)));
    if (scale > 0.0f)
        m[layout] = scale;
    else
        m.erase(layout);
    ::kernel::platform::modHooksSetHost("iosScaleNormalLightMatrix", m.empty() ? nullptr : &hookLightScale);
}
inline void setHooks(bool on, const std::string& startName) {
    using ::kernel::platform::modHooksSetHost;
    modHooksSetHost("setupSingleAnimSlot", on ? &hookMotionShift : nullptr);
    modHooksSetHost("bossWeakPointHitDetection", on ? &hookLightEntry : nullptr);
    modHooksSetHost("checkBossWeakPointHit", on ? &hookProxEntry : nullptr);
    modHooksSetHost("boot_weakpoint_hit_effect", on ? &countLightHit : nullptr);
    modHooksSetHost("st_boss_dead", on ? &hookBossDead : nullptr);
    modHooksSetHost("gameflowGameOver", on ? &hookGameOver : nullptr);
    g_blowHookOn = on;
    modHooksSetHost("CheckDamageLetter", on || g_breakGuard != nullptr ? &hookDamageLetter : nullptr);
    modHooksSetHost("processCharacterActionDamage", on ? &hookBlowReplay : nullptr);
    modHooksSetHost("GAMEUTIL_get_first_obj", on ? &hookFirstObj : nullptr);
    modHooksSetHost("GAMEUTIL_get_boss_interest_position", on ? &hookBossInterest : nullptr);
    modHooksSetHost("getBossOrDefaultPosition", on ? &hookBossOrDefault : nullptr);
    modHooksSetHost("bosslifebar_sethp", on ? &hookLifeBar : nullptr);
    modHooksSetHost("SCRConditionPlayerBossParentOverTime", on ? &hookHeldCondition : nullptr);
    if (!startName.empty())
        modHooksSetHost(startName.c_str(), on ? &hookStart : nullptr);
    host().hooksOn = on;
    worldSetHooks();
}

// ------------------------------------------------ the fight

inline void capturePlayer(Slot& s) {
    const std::uint32_t p = playerObj();
    ::manager::LayoutClass* const lc = lcOf(p);
    if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0)
        return;
    std::memcpy(s.pp, ps2ptr<const float>(lc->posPtr.addr), 16);
    std::memcpy(s.pq, ps2ptr<const float>(lc->quatPtr.addr), 16);
    s.php = getPlayerHp();
    s.pgrip = player_initstate_grip_cur;
    s.captured = true;
}
inline bool restorePlayer(Slot& s, std::string& err) {
    const std::uint32_t p = playerObj();
    ::manager::LayoutClass* const lc = lcOf(p);
    if (!s.captured || lc == nullptr) {
        err = "no player position was captured";
        return false;
    }
    if (lc->hasGeometryPointer != 0)
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p));
    alignas(16) float pos[4] = {s.pp[0], s.pp[1], s.pp[2], 1.0f};
    alignas(16) float quat[4] = {s.pq[0], s.pq[1], s.pq[2], s.pq[3]};
    DebugSetObjectGeometry(p, quat, pos);
    setPlayerHp(s.php);
    setPlayerGrip(s.pgrip);
    *ps2ptr<std::int32_t>(cell::gamecore::playerEnableDeath) = 1;
    if (void* const pw = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(p)))
        static_cast<::gamecore::PlayerWork*>(pw)->deathLatched = 0;
    return true;
}
// The colossus the game's one-boss state follows while several are up: the living one the player holds (and for 3
// seconds after they let go: a raise or a hang lets go for a few frames), else the nearest living one in a fight,
// else the nearest living one. A nearer one takes over only when a fifth nearer, so the life bar does not flicker
// between two at the same distance.
inline int focusRank(const Slot& s) {
    const Host& h = host();
    if (!s.defeated && (playerOnBody(s.obj) || (s.obj == h.lastHeld && h.offTicks < 180)))
        return 3;
    return !s.defeated ? (s.fight ? 2 : 1) : 0;
}
inline void updateFocus() {
    Host& h = host();
    std::uint32_t held = 0;
    for (const Slot& s : h.slots)
        if (s.state == State::Ready && s.obj != 0 && playerOnBody(s.obj))
            held = s.obj;
    if (held != 0) {
        h.lastHeld = held;
        h.offTicks = 0;
    } else if (h.offTicks < 1000000) {
        ++h.offTicks;
    }
    float p[3] = {0, 0, 0};
    const bool havePlayer = posOf(playerObj(), p);
    Slot* best = nullptr;
    float bestD = 0;
    int bestRank = -1;
    float curD = -1;
    for (Slot& s : h.slots) {
        if (s.state != State::Ready || s.obj == 0 || s.work == 0)
            continue;
        float r[3] = {0, 0, 0};
        const float d =
            havePlayer && posOf(s.obj, r) ? (r[0] - p[0]) * (r[0] - p[0]) + (r[2] - p[2]) * (r[2] - p[2]) : 1e30f;
        const int rank = focusRank(s);
        if (s.obj == h.focus)
            curD = d;
        if (best == nullptr || rank > bestRank || (rank == bestRank && d < bestD)) {
            best = &s;
            bestD = d;
            bestRank = rank;
        }
    }
    Slot* const cur = focusSlot();
    if (best != nullptr && cur != nullptr && cur != best && cur->work != 0) {
        const int curRank = focusRank(*cur);
        if (curRank == bestRank && !(bestD < 0.64f * curD))
            best = cur;
    }
    const std::uint32_t obj = best != nullptr ? best->obj : 0u;
    if (fightSlot() != nullptr && obj != 0)
        wr(block().gobj + 0xCu, obj);
    if (obj == h.focus)
        return;
    h.focus = obj;
    if (best == nullptr || liveObjects() < 2)
        return;
    bosslifebar_resethp(rdf(best->work + 0x40u), rdf(best->work + 0x44u));
    std::fprintf(stderr, "[colossus] %d: focus (life %.2f/%.2f)\n", best->handle, rdf(best->work + 0x44u),
                 rdf(best->work + 0x40u));
}
// A host BossStatus row: its object cell names the colossus and its boot flag is a flag already set, so
// bossStatBootChk passes without a flag of the story's being written. Several colossi in a fight share it, and its
// object cell follows the focus.
inline bool fightBegin(Slot& s, std::string& err) {
    if (s.state != State::Ready || s.obj == 0 || s.work == 0) {
        err = "the colossus is not ready";
        return false;
    }
    int flag = -1;
    for (int i = 0; i < 4096 && flag < 0; ++i)
        if (_gameFlagChk(static_cast<std::uint32_t>(i)) != 0)
            flag = i;
    if (flag < 0) {
        err = "no game flag is set, so no boot flag can be borrowed";
        return false;
    }
    const HostBlock& m = block();
    const Slot* const already = fightSlot();
    if (already == nullptr) {
        std::memset(ps2ptr<std::uint8_t>(m.row), 0, 0xF0);
        std::memset(ps2ptr<std::uint8_t>(m.gobj), 0, 0x20);
        wr(m.gobj + 0xCu, s.obj);
        ::gamecore::BossStatus* const row = ps2ptr<::gamecore::BossStatus>(m.row);
        row->gameObjRef = m.gobj;
        row->bootFlag = static_cast<std::uint32_t>(flag);
        row->deadFlag = static_cast<std::uint32_t>(flag);
        row->playerNearDist = 80.0f;
    }
    std::int32_t objs[64];
    const std::int32_t grp = static_cast<std::int32_t>(cs::kWeakSearchGroup);
    const int n = ::kernel::isysGroupCollect(grp, objs, 64);
    bool member = false;
    for (int k = 0; k < n && k < 64; ++k)
        member = member || static_cast<std::uint32_t>(objs[k]) == s.obj;
    if (!member)
        ::kernel::isysAddGroupWithLinkParam(static_cast<std::int32_t>(s.obj), grp, 0, 0);
    // A fight of several returns the player to where its first colossus's fight began.
    if (!s.captured && already != nullptr && already->captured) {
        std::memcpy(s.pp, already->pp, sizeof s.pp);
        std::memcpy(s.pq, already->pq, sizeof s.pq);
        s.php = already->php;
        s.pgrip = already->pgrip;
        s.captured = true;
    }
    if (!s.captured)
        capturePlayer(s);
    s.fight = true;
    updateFocus();
    return true;
}
inline void fightEnd(Slot& s) {
    s.fight = false;
    *ps2ptr<std::int32_t>(cell::gamecore::playerEnableDeath) = 1;
}

// ------------------------------------------------ spawn and despawn, on a host service fiber

inline bool waitFrames(int n) {
    for (int i = 0; i < n; ++i)
        ::gamecore::scrRun();
    return true;
}
// Another colossus made from the same def, still holding an object.
inline const Slot* twinOf(const Slot& s) {
    for (const Slot& x : host().slots)
        if (&x != &s && x.def == s.def && x.obj != 0)
            return &x;
    return nullptr;
}
// A spawn's blocks back to their free lists, and the hooks off once no colossus is left.
inline void releaseSlot(Slot& s) {
    Host& h = host();
    for (std::uint32_t* a : {&s.mem, &s.brainArena, &s.gazeArena, &s.looksArena}) {
        if (*a == 0)
            continue;
        (a == &s.mem          ? h.freeMem
         : a == &s.brainArena ? h.freeBrains
         : a == &s.gazeArena  ? h.freeGazes
                              : h.freeLooks)
            .push_back(*a);
        *a = 0;
    }
    if (anyAlive())
        return;
    h.held.clear();
    setHooks(false, s.startName);
    for (const Slot& x : h.slots)
        if (!x.startName.empty() && x.startName != s.startName)
            ::kernel::platform::modHooksSetHost(x.startName.c_str(), nullptr);
}
inline void dropTextureStages(Slot& s) {
    for (int st : s.texHeld)
        ::gamecore::mod_stage::release(st);
    s.texHeld.clear();
}
inline void failSpawn(Slot& s, const std::string& why) {
    std::fprintf(stderr, "[colossus] %d: spawn failed: %s\n", s.handle, why.c_str());
    if (s.ownRef) {
        ::gamecore::mod_stage::release(s.stage);
        s.ownRef = false;
    }
    dropTextureStages(s);
    // Only once no stage release can yield again: a mod's next spawn frees every failed slot.
    s.state = State::Failed;
    s.reason = why;
    releaseSlot(s);
}
// One reference on a stage, loading its sheets when it is the first; false when they did not load (the reference is
// then dropped again).
inline bool holdStage(int stage) {
    if (gcGetStageData(stage) == nullptr)
        return false;
    if (!::gamecore::mod_stage::take(stage, ps2ptr<int>(block().status))) {
        ::gamecore::mod_stage::release(stage);
        return false;
    }
    return true;
}
inline void doSpawn(Slot& s) {
    std::uint32_t* const sd = gcGetStageData(s.stage);
    if (sd == nullptr)
        return failSpawn(s, "stage " + std::to_string(s.stage) + " has no stage data");
    for (int st : s.texStages) {
        if (!holdStage(st))
            return failSpawn(s, "texture stage " + std::to_string(st) + "'s sheets did not load");
        s.texHeld.push_back(st);
        std::fprintf(
            stderr, "[colossus] %d: texture stage %d held, refcount %u\n", s.handle, st,
            static_cast<unsigned>(reinterpret_cast<const ::gamecore::StageData*>(gcGetStageData(st))->refCount));
    }
    std::uint32_t rootFree0 = 0, rootLargest = 0;
    heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rootFree0, rootLargest);
    if (!::gamecore::mod_stage::take(s.stage, ps2ptr<int>(block().status))) {
        s.ownRef = true;
        return failSpawn(s, "the stage's sheets did not load");
    }
    s.ownRef = true;
    waitFrames(30);
    s.gameObj = recordOf(("GameObject_" + s.object).c_str());
    s.def = s.gameObj != 0 ? refEntry(s.gameObj) : 0u;
    if (s.def == 0)
        return failSpawn(s, "GameObject_" + s.object + " is not in stage " + std::to_string(s.stage));
    const char* start = functionName(rd(s.def + 0xFCu));
    if (start == nullptr)
        return failSpawn(s, "the object's start function is not a known function");
    s.startName = start;
    if (!::kernel::platform::modHooksSetHost(start, &hookStart))
        return failSpawn(s, std::string("the object's start function ") + start + " is not hookable in this exe");
    setHooks(true, s.startName);

    // A spot off the streamed terrain, or in a stage with little ground around it, answers fewer of the grid's
    // rays: the ground beyond the answered points is read live. Only the spot itself must answer, or a y be given.
    const int hits = sampleGrid(s);
    float ty = 0;
    const bool under = gridTerrain(s, s.x, s.z, ty);
    if (!s.hasY && !under)
        return failSpawn(s, "no ground answered under the spot (" + std::to_string(hits) + " of " +
                                std::to_string(kGridN * kGridN) + " grid points did); stand nearer, or give y");
    if (hits < kGridN * kGridN / 4)
        std::fprintf(stderr, "[colossus] %d: %d of %d grid points answered; the ground beyond them is read live\n",
                     s.handle, hits, kGridN * kGridN);
    if (!s.hasY)
        s.y = ty + s.sole * s.scale + s.clearance;
    // The boss group takes character class 4; DORMIN_P's own def says 11. Colossi from one def share it, and its
    // own word goes back when the last of them is unloaded.
    s.defClassWord = rd(s.def + 8u);
    for (const Slot& x : host().slots)
        if (&x != &s && x.def == s.def && x.obj != 0)
            s.defClassWord = x.defClassWord;
    wr(s.def + 8u, 0x00040004u);
    const HostBlock& m = block();
    float* const g = ps2ptr<float>(m.geo);
    const float pos[4] = {s.x, s.y, s.z, 1.0f};
    float quat[4];
    quatOfYaw(s.yaw, quat);
    const float scale[4] = {s.scale, s.scale, s.scale, 1.0f};
    std::memcpy(g, pos, 16);
    std::memcpy(g + 4, quat, 16);
    std::memcpy(g + 8, scale, 16);
    std::uint32_t info[15] = {};
    info[0] = cell::kernel::ZeroPoint;
    info[1] = m.geo;
    info[2] = m.geo + 16u;
    info[3] = m.geo + 32u;
    info[7] = 1;
    info[11] = 1;
    host().claim = &s;
    const std::int32_t obj = loadObj_linkimpl(s.gameObj, info, static_cast<std::uint32_t>(::kernel::rootPtn), 0, 0, 4);
    host().claim = nullptr;
    if (obj == 0) {
        if (twinOf(s) == nullptr)
            wr(s.def + 8u, s.defClassWord);
        return failSpawn(s, "loadObj made no object");
    }
    s.obj = static_cast<std::uint32_t>(obj);
    wr(s.gameObj + 8u, s.obj);
    s.state = State::Ready;
    if (::kernel::platform::modGroupImported(s.stage))
        setLightScale(s.obj, s.scale);
    chainsFromGroup(s);
    weakTexturesFromGroup(s);
    std::uint32_t rootFree1 = 0;
    heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rootFree1, rootLargest);
    std::fprintf(stderr,
                 "[colossus] %d: spawned %s from stage %d at (%.2f, %.2f, %.2f) scale %.2f, obj 0x%08x, start %s, "
                 "grid %d/%d, boss group first 0x%08x, root free %.2f -> %.2f MB\n",
                 s.handle, s.object.c_str(), s.stage, s.x, s.y, s.z, s.scale, s.obj, start, hits, kGridN * kGridN,
                 bossGroupFirst(), rootFree0 / 1048576.0, rootFree1 / 1048576.0);
}
inline void doDespawn(Slot& s) {
    if (s.fight)
        fightEnd(s);
    if (playerOnBody(s.obj))
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(playerObj()));
    s.state = State::Unloading;
    gazeDrop(s);
    looksDrop(s);
    chainsDrop(s);
    dropSurface(s);
    const std::uint32_t obj = s.obj;
    s.obj = 0;
    if (obj != 0) {
        setLightScale(obj, 0.0f);
        ::gamecore::unloadObj(static_cast<int>(obj));
        const Slot* const twin = twinOf(s);
        wr(s.gameObj + 8u, twin != nullptr ? twin->obj : 0u);
        if (twin == nullptr)
            wr(s.def + 8u, s.defClassWord);
    }
    waitFrames(5);
    if (s.ownRef)
        ::gamecore::mod_stage::release(s.stage);
    s.ownRef = false;
    dropTextureStages(s);
    waitFrames(30);
    s.state = State::Gone;
    s.work = 0;
    releaseSlot(s);
    if (anyAlive()) {
        // The release callback (SCRReleaseBossWork) ended the weak-point effects and emptied the life bar for all.
        init_weakpoint_effect();
        host().focus = 0;
        updateFocus();
    }
    std::uint32_t rf = 0, rl = 0;
    heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rf, rl);
    std::fprintf(
        stderr,
        "[colossus] %d: despawned, boss group first 0x%08x, stage %d refcount %u, root free %.2f MB, "
        "st_boss_dead guarded %d times\n",
        s.handle, bossGroupFirst(), s.stage,
        static_cast<unsigned>(reinterpret_cast<const ::gamecore::StageData*>(gcGetStageData(s.stage))->refCount),
        rf / 1048576.0, host().bossDeadGuards);
}
inline void serviceEntry(void*) {
    Host& h = host();
    while (!h.queue.empty() || !h.jobs.empty()) {
        if (!h.queue.empty()) {
            const std::pair<int, bool> job = h.queue.front();
            h.queue.erase(h.queue.begin());
            if (Slot* s = slotOf(job.first)) {
                if (job.second)
                    doSpawn(*s);
                else
                    doDespawn(*s);
            }
            continue;
        }
        const std::function<void()> job = h.jobs.front();
        h.jobs.erase(h.jobs.begin());
        job();
    }
    h.serviceRunning = false;
}
inline void startService() {
    Host& h = host();
    if (h.serviceRunning || (h.queue.empty() && h.jobs.empty()))
        return;
    h.serviceRunning = true;
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&serviceEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                  0x10000, 0, 8, nullptr);
}

// ------------------------------------------------ the dispatch from Lua

inline bool needReady(Slot* s, ColossusCall& c) {
    if (s == nullptr) {
        c.err = "no colossus " + std::to_string(c.handle);
        return false;
    }
    if (s->state != State::Ready || s->obj == 0 || !s->brainUp) {
        c.err = "colossus " + std::to_string(c.handle) + " is not ready";
        return false;
    }
    return true;
}
inline float num(const ColossusCall& c, std::size_t i, float def = 0.0f) {
    return i < c.num.size() ? static_cast<float>(c.num[i]) : def;
}
inline float deg2rad(float d) {
    return d * 0.017453292f;
}
inline float rad2deg(float r) {
    return r * 57.29578f;
}
inline const char* stateName(State st) {
    switch (st) {
    case State::Loading:
        return "loading";
    case State::Ready:
        return "ready";
    case State::Unloading:
        return "unloading";
    case State::Gone:
        return "gone";
    case State::Failed:
        return "failed";
    default:
        return "free";
    }
}
inline std::uint16_t buttonBits(const std::string& names, std::string& bad) {
    static const std::pair<const char*, std::uint16_t> kNames[] = {
        {"cross", ::kernel::PadButton::CROSS},   {"circle", ::kernel::PadButton::CIRCLE},
        {"square", ::kernel::PadButton::SQUARE}, {"triangle", ::kernel::PadButton::TRIANGLE},
        {"r1", ::kernel::PadButton::R1},         {"r2", ::kernel::PadButton::R2},
        {"l1", ::kernel::PadButton::L1},         {"l2", ::kernel::PadButton::L2},
        {"start", ::kernel::PadButton::START},   {"select", ::kernel::PadButton::SELECT},
        {"l3", ::kernel::PadButton::L3},         {"r3", ::kernel::PadButton::R3},
        {"up", ::kernel::PadButton::UP},         {"down", ::kernel::PadButton::DOWN},
        {"left", ::kernel::PadButton::LEFT},     {"right", ::kernel::PadButton::RIGHT}};
    std::uint16_t bits = 0;
    std::size_t at = 0;
    while (at <= names.size()) {
        const std::size_t plus = names.find('+', at);
        const std::string one = names.substr(at, plus == std::string::npos ? std::string::npos : plus - at);
        bool found = one.empty();
        for (const auto& n : kNames)
            if (one == n.first) {
                bits = static_cast<std::uint16_t>(bits | n.second);
                found = true;
            }
        if (!found)
            bad = one;
        if (plus == std::string::npos)
            break;
        at = plus + 1;
    }
    return bits;
}
inline const char* playerModeName(std::uint32_t mode) {
    static const char* const kNames[] = {"DEFAULT",
                                         "RUN",
                                         "FALL",
                                         "RUN_FALL",
                                         "JUMP",
                                         "GRIP1",
                                         "GRIP2",
                                         "GRIP1_ATTACK",
                                         "GRIP2_ATTACK",
                                         "GRIP1_ATTACK2",
                                         "GRIP2_ATTACK2",
                                         "GRIP2_Y_REVISE",
                                         "DAMAGE_FLY",
                                         "DEATH",
                                         "FAINT",
                                         "ATTACK",
                                         "TUMBLE_FALL",
                                         "HANG_AFTER_FALL",
                                         "GRIP2_Y_REVISE_START",
                                         "SWIM",
                                         "JUMP_ATTACK",
                                         "DAMAGE",
                                         "HANG2_EDGE",
                                         "HANG2_EDGE_START",
                                         "HEAD_DEFAULT",
                                         "JUMP_HORSE",
                                         "JUMP_WATER",
                                         "PARACHUTE",
                                         "PRAY",
                                         "RIDING",
                                         "RIDING_HANG",
                                         "RIDING_STAND",
                                         "SWIM_DASH",
                                         "SWIM_MOVE",
                                         "WIND_LOW",
                                         "ABSOLUTE_FALL",
                                         "ATTACK_FINISH",
                                         "BACK_JUMP",
                                         "BATTLE_END",
                                         "BOW",
                                         "BOW_AFTER",
                                         "CROUCH",
                                         "CROUCH_ATTACK",
                                         "CROUCH_ATTACK2",
                                         "DAMAGE_FLY_NO_HANG",
                                         "DANGER",
                                         "DANGER_FALL",
                                         "DANGER_HANG",
                                         "DIVE_ATTACK",
                                         "DIVE_ATTACK_AFTER",
                                         "DIVE_LAND",
                                         "DOUBLE_HANG",
                                         "EDGE_JUMP_BEFORE",
                                         "FLOAT",
                                         "FLY",
                                         "GRIP_JUMP",
                                         "GRIP_JUMP_BEFORE",
                                         "HANG",
                                         "HANG2_GRIP2",
                                         "HANG2_GRIP2_START",
                                         "HANGUP",
                                         "HANG_ATTACK",
                                         "HANG_ATTACK2",
                                         "HANG_FLOAT",
                                         "HARPOON",
                                         "HARPOON_AFTER",
                                         "HOIST_SWORD",
                                         "HORSE_CALL",
                                         "HORSE_GETOFF",
                                         "LAND_DAMAGE",
                                         "RUN_CALL",
                                         "SLEEP",
                                         "SLOPE",
                                         "TUMBLE_DOWN",
                                         "WEAPON",
                                         "WEAPON_EDGE",
                                         "WEAPON_GRIP1",
                                         "WEAPON_GRIP2",
                                         "WEAPON_RUN",
                                         "WIND_LOW_GRIP",
                                         "WIND_LOW_MOVE",
                                         "DUMMY"};
    static std::uint32_t recs[sizeof kNames / sizeof kNames[0]] = {};
    for (std::size_t i = 0; i < sizeof kNames / sizeof kNames[0]; ++i) {
        if (recs[i] == 0)
            recs[i] = recordOf((std::string("ControlMode_PLAYER_") + kNames[i]).c_str());
        if (recs[i] != 0 && recs[i] == mode)
            return kNames[i];
    }
    return "?";
}

inline bool cutsceneOp(ColossusCall& c);   // mod_cutscene_backend.h
inline bool workbenchOp(ColossusCall& c);  // mod_workbench_backend.h
inline bool worldOp(ColossusCall& c);      // mod_world_backend.h
inline bool wildlifeOp(ColossusCall& c);   // mod_wildlife_backend.h
inline bool effectOp(ColossusCall& c);     // mod_effect_backend.h
inline bool clothOp(ColossusCall& c);      // mod_cloth_backend.h
inline void clothWatch();                  // mod_cloth_backend.h
namespace fx {
inline std::uint32_t recordFor(const std::string& name, std::string& why);
inline void sweep();
}  // namespace fx
inline bool terrainOp(ColossusCall& c);  // stage/mod_terrain_backend.h
inline bool placedOp(ColossusCall& c);   // stage/mod_placed_backend.h
inline void placedStart();               // stage/mod_placed_backend.h
inline bool ballOp(ColossusCall& c);     // stage/mod_ball_backend.h
inline void ballStep();                  // stage/mod_ball_backend.h
inline void waterStep();                 // stage/mod_water_horse_backend.h
inline void cutsceneEvents();
inline bool shrineOp(ColossusCall& c);  // mod_shrine_backend.h
inline void shrineEvents();

inline bool dispatch(ColossusCall& c) {
    Host& h = host();
    const std::string& op = c.op;
    if (op.compare(0, 3, "cs_") == 0)
        return cutsceneOp(c);
    if (op.compare(0, 3, "sh_") == 0)
        return shrineOp(c);
    if (op.compare(0, 3, "wb_") == 0)
        return workbenchOp(c);
    if (op.compare(0, 3, "tr_") == 0)
        return terrainOp(c);
    if (op.compare(0, 3, "po_") == 0)
        return placedOp(c);
    if (op.compare(0, 3, "wd_") == 0)
        return worldOp(c);
    if (op.compare(0, 3, "wl_") == 0 || op.compare(0, 3, "ag_") == 0)
        return wildlifeOp(c);
    if (op.compare(0, 3, "fx_") == 0)
        return effectOp(c);
    if (op.compare(0, 3, "cl_") == 0)
        return clothOp(c);
    if (op.compare(0, 3, "bl_") == 0)
        return ballOp(c);
    Slot* const s = slotOf(c.handle);
    if (op == "events") {
        clothWatch();
        placedStart();
        cutsceneEvents();
        shrineEvents();
        fx::sweep();
        ballStep();
        waterStep();
        for (Slot& x : h.slots)
            if (x.pendingDespawn && x.state == State::Ready) {
                x.pendingDespawn = false;
                h.queue.push_back({x.handle, false});
            }
        startService();
        setPoseHooks();
        if (h.hooksOn)
            updateFocus();
        for (const auto& e : h.events) {
            c.out.push_back(e.first);
            c.out.push_back(e.second);
        }
        h.events.clear();
        return true;
    }
    if (op == "spawn") {
        if (!::kernel::platform::modHooksBuilt()) {
            c.err = "this exe has no hook lines";
            return false;
        }
        int alive = 0;
        for (const Slot& x : h.slots)
            alive += x.state == State::Loading || x.state == State::Ready || x.state == State::Unloading ? 1 : 0;
        if (alive >= kMaxColossi) {
            c.err = "at most " + std::to_string(kMaxColossi) + " colossi at once; despawn one first";
            return false;
        }
        Slot n;
        n.handle = h.nextHandle++;
        n.object = c.str;
        n.stage = static_cast<int>(num(c, 0));
        n.x = num(c, 1);
        n.z = num(c, 2);
        n.hasY = num(c, 3) != 0.0f;
        n.y = num(c, 4);
        n.scale = num(c, 5, 1.0f);
        n.yaw = deg2rad(num(c, 6));
        n.sole = num(c, 7, 5.3f);
        n.clearance = num(c, 8, 0.4f);
        n.life = num(c, 9, 100.0f);
        n.points = static_cast<int>(num(c, 10, 6.0f));
        n.gridHalf = num(c, 11, 60.0f);
        n.follow = num(c, 12, 1.0f) != 0.0f;
        const int feet = static_cast<int>(num(c, 13));
        for (int k = 0; k < feet && k < 8; ++k)
            n.feet.push_back(static_cast<int>(num(c, static_cast<std::size_t>(14 + k), -1.0f)));
        n.specFeet = n.feet;
        const std::size_t ts = static_cast<std::size_t>(14 + feet);
        for (int k = 0, nt = static_cast<int>(num(c, ts)); k < nt && k < 8; ++k)
            n.texStages.push_back(static_cast<int>(num(c, ts + 1 + static_cast<std::size_t>(k))));
        for (int st : n.texStages)
            if (st <= 0 || st == n.stage) {
                c.err = "texture_stages: stage " + std::to_string(st) + " is not a stage other than the colossus's";
                return false;
            }
        if (n.stage <= 0 || !(n.scale > 0.0f) || n.points < 1 || n.points > kMaxPoints || !(n.life > 0.0f) ||
            !(n.gridHalf > 0.0f)) {
            c.err = "stage, scale, life, grid and points (1.." + std::to_string(kMaxPoints) + ") must be positive";
            return false;
        }
        n.state = State::Loading;
        h.slots.remove_if([](const Slot& x) { return x.state == State::Gone || x.state == State::Failed; });
        h.slots.push_back(n);
        h.queue.push_back({n.handle, true});
        startService();
        c.out.push_back(n.handle);
        return true;
    }
    if (op == "focus") {
        if (const Slot* const f = focusSlot())
            c.out.push_back(f->handle);
        return true;
    }
    if (op == "story_hash") {
        c.out.push_back(storyHash(num(c, 0) != 0.0f));
        return true;
    }
    if (op == "memory") {
        std::uint32_t rf = 0, rl = 0, gf = 0, gl = 0;
        heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rf, rl);
        heapWalk(rd(static_cast<std::uint32_t>(::kernel::gbPtn)), gf, gl);
        for (std::uint32_t v : {rf, rl, gf, gl})
            c.out.push_back(v / 1048576.0);
        return true;
    }
    if (op == "press") {
        std::string bad;
        const std::uint16_t bits = buttonBits(c.str, bad);
        if (!bad.empty()) {
            c.err = "no button named '" + bad + "'";
            return false;
        }
        ::kernel::hostPadPress().bits = bits;
        ::kernel::hostPadPress().ticks = static_cast<std::uint32_t>(num(c, 0) < 0 ? 0 : num(c, 0));
        return true;
    }
    if (op == "player" || op == "place_player" || op == "release_player") {
        const std::uint32_t p = playerObj();
        ::manager::LayoutClass* const lc = lcOf(p);
        if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0) {
            c.err = "no player object";
            return false;
        }
        if (op == "release_player") {
            if (lc->hasGeometryPointer != 0)
                ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p));
            return true;
        }
        if (op == "place_player") {
            const float yaw = deg2rad(num(c, 3));
            alignas(16) float pos[4] = {num(c, 0), num(c, 1), num(c, 2), 1.0f};
            alignas(16) float q[4];
            quatOfYaw(yaw, q);
            // A move past a map chip is a warp, made as st_reloadtask's seamless arm makes one: unparented, placed,
            // the game camera reset and the chip stream re-scanned. Without the reset the camera's eye, the area
            // stream's centre, crosses the map for a few frames and the stream lays out the areas under it.
            const float* const at = ps2ptr<const float>(lc->posPtr.addr);
            const bool warp =
                std::hypot(pos[0] - at[0], pos[2] - at[2]) > *ps2ptr<const float>(cell::gamecore::stageChipSizeX);
            // While a game demo drives the player (OP1, OP2, the title's, an ending), its stage layouts must stay
            // streamed in: demo_op2's end reads the shrine's StageLayout_HOME_STOP_LWS through its import cell, and a
            // warp to the field during OP2 had streamed that layout out (a crash in cleanupDemo2AndReleaseGame).
            if (warp && ::manager::GetScriptCharacterClass(ps2ptr<std::uint8_t>(p))->externalControl != 0) {
                c.err = "the game's cutscene holds the player; a move past a map chip waits for play";
                return false;
            }
            if (warp && lc->hasGeometryPointer != 0)
                ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p));
            DebugSetObjectGeometry(p, q, pos);
            if (warp) {
                if (void* const cm = ::gamecore::get_main_cameraman())
                    ::reset_game_camera(static_cast<char*>(::get_game_camera(cm)));
                ::gamecore::forceLoadSeamlessStage();
            }
            return true;
        }
        const float* pos = ps2ptr<const float>(lc->posPtr.addr);
        const float* q = ps2ptr<const float>(lc->quatPtr.addr);
        for (float v : {pos[0], pos[1], pos[2], rad2deg(yawOfQuat(q)), getPlayerHp(), player_initstate_grip_cur})
            c.out.push_back(v);
        c.outStr = playerModeName(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p))->controlMode);
        return true;
    }
    if (op == "effects") {
        // one row a call: the name of row num(0) of every loaded particle sheet, and the row count
        std::vector<std::pair<std::string, std::uint32_t>> rows;
        particleRows(rows);
        const std::size_t i = static_cast<std::size_t>(std::max(0.0f, num(c, 0)));
        c.outStr = i < rows.size() ? rows[i].first : "";
        c.out.push_back(static_cast<double>(rows.size()));
        return true;
    }
    if (op == "camera_shake") {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport(("SCameraLwsAnimationParam_" + c.str).c_str());
        const std::uint32_t rec = imp != 0 ? rd(imp) : 0u;
        if (rec != 0)
            ::manager::boot_camera_lws_animation_by_script(static_cast<std::int32_t>(rec));
        c.out.push_back(rec != 0 ? 1 : 0);
        return true;
    }
    if (op == "terrain") {
        float y = 0;
        const bool ok = terrainAt(s, num(c, 0), num(c, 1), y);
        c.out.push_back(ok ? 1 : 0);
        c.out.push_back(y);
        return true;
    }
    if (op == "sticks") {
        ::kernel::HostPadPress& p = ::kernel::hostPadPress();
        // Lua gives left x, left y, right x, right y in -1..1; the pad record holds right x, right y, left x, left y.
        const float v[4] = {num(c, 2), num(c, 3), num(c, 0), num(c, 1)};
        for (int k = 0; k < 4; ++k)
            p.sticks[k] = static_cast<std::uint8_t>(std::clamp(128.0f + v[k] * 127.0f, 0.0f, 255.0f));
        p.stickTicks = static_cast<std::uint32_t>(std::max(0.0f, num(c, 4)));
        return true;
    }
    if (op == "list") {
        for (const Slot& x : h.slots)
            if (x.state == State::Ready && x.brainUp)
                c.out.push_back(x.handle);
        return true;
    }
    if (op == "music") {
        // music.play / music.stop's track (mod_sound_backend.h): started at once, faded out over the seconds given
        if (c.str.empty()) {
            ::gamecore::mod_sound::stop(num(c, 0, 1.0f));
            return true;
        }
        if (!::gamecore::mod_sound::play("", c.str, 1.0f, 0.0f, c.err))
            return false;
        c.out.push_back(1);
        return true;
    }
    if (op == "sword_light") {
        for (double v :
             {static_cast<double>(h.lightEntries), static_cast<double>(h.proxEntries), static_cast<double>(h.lightHits),
              static_cast<double>(*ps2ptr<std::uint32_t>(cell::gamecore::swordHoisting))})
            c.out.push_back(v);
        return true;
    }
    if (op == "fade") {
        const bool toBlack = num(c, 0) != 0.0f;
        const float seconds = num(c, 1, 1.0f);
        h.jobs.push_back([toBlack, seconds]() {
            if (toBlack)
                fadeOut(seconds, 0, 0);
            else
                fadeIn(seconds, 0, 0);
        });
        startService();
        return true;
    }
    if (op == "results") {
        std::vector<std::string> parts;
        std::size_t at = 0;
        for (;;) {
            const std::size_t bar = c.str.find('\x1f', at);
            parts.push_back(c.str.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
            if (bar == std::string::npos)
                break;
            at = bar + 1;
        }
        const std::string title = parts.front();
        parts.erase(parts.begin());
        return mod_fight::openResults(title, parts, num(c, 0, 20.0f), c.err);
    }
    if (op == "results_state") {
        c.outStr = mod_fight::ui().res.open ? "open" : "closed";
        c.out.push_back(mod_fight::ui().res.shown);
        c.out.push_back(mod_fight::ui().titleFrames);
        c.out.push_back(mod_fight::ui().open ? 1 : 0);
        return true;
    }
    if (op == "register") {
        mod_fight::Fight f;
        const std::size_t a = c.str.find('\x1f'), b = a == std::string::npos ? a : c.str.find('\x1f', a + 1);
        if (b == std::string::npos) {
            c.err = "a fight needs an id and a name";
            return false;
        }
        f.id = c.str.substr(0, a);
        f.name = c.str.substr(a + 1, b - a - 1);
        f.info = c.str.substr(b + 1);
        f.entry = num(c, 0) != 0.0f ? mod_fight::Entry::Save : mod_fight::Entry::Title;
        f.hp = num(c, 1, 100.0f);
        f.grip = num(c, 2, 100.0f);
        mod_fight::registerFight(f);
        return true;
    }
    if (op == "entry" || op == "entry_done") {
        mod_fight::Ui& u = mod_fight::ui();
        if (u.armed < 0 || u.armed >= static_cast<int>(u.fights.size()))
            return true;
        const mod_fight::Fight& f = u.fights[static_cast<std::size_t>(u.armed)];
        if (op == "entry_done") {
            if (f.id == c.str)
                u.armed = -1;
            return true;
        }
        c.outStr = f.id;
        for (float v : {f.entry == mod_fight::Entry::Save ? 1.0f : 0.0f, f.hp, f.grip})
            c.out.push_back(v);
        return true;
    }
    if (op == "remin_begin") {
        if (::gstatTimeAttackMode() != 0) {
            c.err = "a Time Attack or Reminiscence is already on";
            return false;
        }
        h.jobs.push_back([]() { mod_fight::reminiscenceBegin(); });
        startService();
        return true;
    }
    if (op == "remin_end" || op == "to_title") {
        if (anyAlive() || fightSlot() != nullptr) {
            c.err = "despawn every colossus first";
            return false;
        }
        if (op == "to_title") {
            bossRush::signal("ScrIntrDef_GAME_CANCEL");
            return true;
        }
        if (::gstatKaisouMode() == 0) {
            c.err = "no Reminiscence is on";
            return false;
        }
        // Time Attack's Reminiscence end: time_attack_end, then the checkpoint restart with no reward.
        ::gameflowState() = 5;
        return true;
    }
    if (s == nullptr) {
        c.err = "no colossus " + std::to_string(c.handle);
        return false;
    }
    if (op == "state") {
        c.outStr = stateName(s->state);
        if (s->state == State::Ready && !s->brainUp)
            c.outStr = "loading";
        if (s->state == State::Ready && s->defeated)
            c.outStr = "defeated";
        if (!s->reason.empty())
            c.outStr += "|" + s->reason;
        return true;
    }
    if (op == "forget") {
        if (s->state == State::Ready)
            s->pendingDespawn = true;
        return true;
    }
    if (op == "despawn") {
        if (s->state != State::Ready) {
            c.err = std::string("colossus is ") + stateName(s->state);
            return false;
        }
        h.queue.push_back({s->handle, false});
        startService();
        return true;
    }
    if (!needReady(s, c))
        return false;
    if (op == "position") {
        float p[3] = {0, 0, 0};
        posOf(s->obj, p);
        for (float v : {p[0], p[1], p[2], rad2deg(s->yaw)})
            c.out.push_back(v);
        return true;
    }
    if (op == "move") {
        float p[3] = {0, 0, 0};
        posOf(s->obj, p);
        p[0] = num(c, 0);
        p[2] = num(c, 1);
        if (num(c, 2) != 0.0f) {
            s->yaw = deg2rad(num(c, 3));
            s->yawSet = true;
        }
        writeRoot(*s, p);
        s->hold[0] = p[0];
        s->hold[1] = p[2];
        s->holdOn = true;
        // The height eases onto the ground as on any tick (set at once, a walk step dropped a grip); `place` sets it.
        s->moved = !s->follow;
        return true;
    }
    if (op == "place") {
        // x, z, then y (has, value), yaw (has, value): the root there now; without a y, on the ground there.
        float p[3] = {num(c, 0), 0.0f, num(c, 1)};
        if (num(c, 4) != 0.0f) {
            s->yaw = deg2rad(num(c, 5));
            s->yawSet = true;
        }
        if (num(c, 2) != 0.0f) {
            p[1] = num(c, 3);
            s->follow = false;
        } else {
            float ty = 0;
            if (!terrainAt(s, p[0], p[2], ty)) {
                c.err = "no ground answered at that spot; give y";
                return false;
            }
            p[1] = ty + s->sole * s->scale + s->clearance;
            s->follow = true;
        }
        writeRoot(*s, p);
        s->hold[0] = p[0];
        s->hold[1] = p[2];
        s->holdOn = true;
        s->moved = true;
        return true;
    }
    if (op == "follow") {
        s->follow = num(c, 0) != 0.0f;
        if (num(c, 1) >= 0.0f)
            s->clearance = num(c, 1);
        return true;
    }
    if (op == "motion" || op == "collapse") {
        const std::string name = op == "collapse" ? "squat_start" : c.str;
        const std::uint32_t rec = findMotion(*s, name);
        if (rec == 0) {
            c.err = "no motion named " + name;
            return false;
        }
        // An option the caller left out (NaN, loop -1) is the motion's group default (group.json "motion_options").
        ::kernel::platform::ModMotionDefaults d;
        const bool hasD = op == "motion" && ::kernel::platform::modMotionDefaults(s->object, name, d);
        const float rateArg = num(c, 0, NAN), loopArg = num(c, 1, -1.0f), blendArg = num(c, 2, NAN);
        const bool loop = op == "motion" && (loopArg >= 0.0f ? loopArg != 0.0f : !(hasD && d.hasLoop) || d.loop);
        const float rate = op != "motion"         ? 0.225f
                           : !std::isnan(rateArg) ? rateArg
                           : hasD && d.hasRate    ? 0.225f * d.rate
                                                  : 0.225f;
        const float blendIn = !std::isnan(blendArg) ? blendArg : hasD && d.hasBlendIn ? d.blendIn : 0.0f;
        if (s->measuring) {
            c.err = "a motion is being measured";
            return false;
        }
        // The cycle already playing keeps its frame (a new rate only): a restart would move the root by the motion's
        // root track in one frame, under a gripping player.
        const bool same = loop && s->motLoop && rec == s->motRec && s->thenRec == 0;
        s->motBlend = blendIn;
        s->thenBlend = s->motBlend;
        s->outBlend = hasD && d.hasBlendOut ? d.blendOut : blendIn;
        s->motRec = rec;
        s->motLoop = loop;
        s->motRate = rate;
        if (!same)
            s->motFrame = 0;
        s->motStarted = false;
        s->thenRec = 0;
        if (loop) {
            s->loopRec = rec;
            s->loopRate = rate;
        }
        if (op == "collapse") {
            s->thenRec = findMotion(*s, "squat_loop");
            s->thenRate = 0.225f;
            s->shake = false;
        }
        return true;
    }
    if (op == "measure") {
        const std::uint32_t rec = findMotion(*s, c.str);
        if (rec == 0) {
            c.err = "no motion named " + c.str;
            return false;
        }
        if (s->measuring) {
            c.err = "a motion is being measured";
            return false;
        }
        s->meas = Measure{};
        s->meas.name = c.str;
        s->meas.rec = rec;
        s->meas.loop = num(c, 0, 1.0f) != 0.0f;
        s->meas.backRec = s->loopRec != 0 ? s->loopRec : findMotion(*s, "stand");
        s->meas.backRate = s->loopRate;
        s->infos[c.str] = MotionInfo{};
        s->measuring = true;
        return true;
    }
    if (op == "motion_info") {
        auto it = s->infos.find(c.str);
        if (it == s->infos.end()) {
            c.err = "motion " + c.str + " was not measured";
            return false;
        }
        const MotionInfo& m = it->second;
        for (float v : {m.done ? 1.0f : 0.0f, m.frames, m.rootFwd, m.rootSide, m.rootTurn, m.footFwd, m.footSide,
                        static_cast<float>(m.stanceTicks)})
            c.out.push_back(v);
        return true;
    }
    if (op == "node") {
        float w[3];
        if (!nodeWorld(*s, static_cast<int>(num(c, 0, -1.0f)), w)) {
            c.err = "no skeleton node " + std::to_string(static_cast<int>(num(c, 0, -1.0f)));
            return false;
        }
        for (float v : w)
            c.out.push_back(v);
        return true;
    }
    if (op == "on_pose") {
        s->onPose = num(c, 0) != 0.0f;
        setPoseHooks();
        return true;
    }
    if (op == "pose_node" || op == "pose_rotate") {
        if (h.posing != s) {
            c.err = "only inside this colossus's on_pose callback";
            return false;
        }
        const int i = static_cast<int>(num(c, 0, -1.0f));
        if (i < 0 || i >= poseNodes(*s)) {
            c.err = "no skeleton node " + std::to_string(i);
            return false;
        }
        if (op == "pose_rotate") {
            const float axis[3] = {num(c, 1), num(c, 2), num(c, 3)};
            c.out.push_back(poseRotate(i, axis, deg2rad(num(c, 4))) ? 1 : 0);
            return true;
        }
        float w[3];
        posePos(i, w);
        for (float v : w)
            c.out.push_back(v);
        return true;
    }
    if (op == "game_ik") {
        // The game's own leg IK runs for a motion whose record names a mot2_ikctrl_def chain while
        // CharacterClass::ikEnable is set (CalcNodeQuaternionWithIK); initCharacterObj sets it once.
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s->obj));
        if (num(c, 0) >= 0.0f)
            cc->ikEnable = num(c, 0) != 0.0f ? 1 : 0;
        c.out.push_back(cc->ikEnable != 0 ? 1.0f : 0.0f);
        return true;
    }
    if (op == "foot_ik") {
        // on, solve, lowest, lift, weight, smooth, max_up, max_down, log, leg count, then upper, lower, foot per leg;
        // then plant, reach, time, height, lead, max_swing, stride, band, and per leg has-pole and the pole's x, y, z
        s->footIk = num(c, 0) != 0.0f;
        if (s->footIk) {
            s->ikSolve = num(c, 1) != 0.0f;
            s->ikLowest = num(c, 2) > 0.0f || (num(c, 2) < 0.0f && s->ikSolve);
            s->ikLift = num(c, 3) < 0.0f ? s->clearance : num(c, 3);
            s->ikWeight = std::clamp(num(c, 4, 1.0f), 0.0f, 1.0f);
            s->ikSmooth = std::clamp(num(c, 5, 0.5f), 0.0f, 1.0f);
            s->ikMaxUp = num(c, 6);
            s->ikMaxDown = num(c, 7);
            s->ikLogEvery = static_cast<int>(num(c, 8));
            const int n = static_cast<int>(num(c, 9));
            const std::size_t opt = 10u + 3u * static_cast<std::size_t>(std::max(n, 0));
            s->ikPlant = num(c, opt) != 0.0f;
            s->ikReach = num(c, opt + 1);
            s->ikStepTime = num(c, opt + 2, 0.35f);
            s->ikStepHeight = num(c, opt + 3);
            s->ikLead = num(c, opt + 4, 0.5f);
            s->ikMaxSwing = static_cast<int>(num(c, opt + 5));
            s->ikStride = num(c, opt + 6, 1.0f) != 0.0f;
            s->ikBand = std::clamp(num(c, opt + 7, 0.15f), 0.0f, 1.0f);
            const int nodes = poseNodes(*s);
            std::vector<Slot::Leg> legs;
            for (int k = 0; k < n; ++k) {
                Slot::Leg l;
                for (int j = 0; j < 3; ++j) {
                    l.n[j] = static_cast<int>(num(c, static_cast<std::size_t>(10 + 3 * k + j), -1.0f));
                    if (l.n[j] < 0 || l.n[j] >= nodes) {
                        c.err = "leg " + std::to_string(k + 1) + ": no skeleton node " + std::to_string(l.n[j]);
                        return false;
                    }
                }
                const std::size_t pi = opt + 8u + 4u * static_cast<std::size_t>(k);
                l.hasPole = num(c, pi) != 0.0f;
                for (int j = 0; j < 3; ++j)
                    l.pole[j] = num(c, pi + 1u + static_cast<std::size_t>(j));
                if (l.hasPole && !vnorm(l.pole)) {
                    c.err = "leg " + std::to_string(k + 1) + ": the pole is a direction";
                    return false;
                }
                // keep a leg's smoothing, kept knee axis and planted place when the same leg is given again
                for (const Slot::Leg& old : s->legs)
                    if (old.n[0] == l.n[0] && old.n[1] == l.n[1] && old.n[2] == l.n[2]) {
                        l.off = old.off;
                        l.axisSet = old.axisSet;
                        std::memcpy(l.axis, old.axis, sizeof l.axis);
                        l.stance = old.stance;
                        if (s->ikPlant) {
                            l.planted = old.planted, l.swinging = old.swinging, l.t = old.t;
                            l.follow = old.follow, l.down = old.down, l.low = old.low, l.high = old.high;
                            l.liftTick = old.liftTick, l.swingTicks = old.swingTicks;
                            std::memcpy(l.carry, old.carry, sizeof l.carry);
                            std::memcpy(l.at, old.at, sizeof l.at);
                            std::memcpy(l.from, old.from, sizeof l.from);
                            std::memcpy(l.to, old.to, sizeof l.to);
                        }
                    }
                legs.push_back(l);
            }
            s->legs = legs;
            s->feet.clear();
            for (const Slot::Leg& l : s->legs)
                s->feet.push_back(l.n[2]);
        }
        setPoseHooks();
        return true;
    }
    if (op == "player_local") {
        float w[3], l[3];
        if (!posOf(playerObj(), w)) {
            c.err = "no player object";
            return false;
        }
        worldToLocal(*s, w, l);
        for (float v : l)
            c.out.push_back(v);
        return true;
    }
    if (op == "hurt_player") {
        float at[3];
        const float radius = num(c, 4, 4.0f) * s->scale;
        if (num(c, 0) == 0.0f) {
            if (!nodeWorld(*s, static_cast<int>(num(c, 1)), at)) {
                c.err = "no skeleton node " + std::to_string(static_cast<int>(num(c, 1)));
                return false;
            }
        } else {
            const float l[3] = {num(c, 1), num(c, 2), num(c, 3)};
            localToWorld(*s, l, at);
        }
        c.out.push_back(sendBlow(at, radius, num(c, 5, 10.0f), static_cast<int>(num(c, 6, 1.0f)), num(c, 7, 1.0f),
                                 num(c, 8, 30.0f), static_cast<int>(num(c, 9, 33.0f))));
        return true;
    }
    if (op == "effect") {
        // num: where (0 a node, 1 body-local, 2 world), three values, yaw in degrees
        float at[3];
        const int where = static_cast<int>(num(c, 0));
        if (where == 0) {
            if (!nodeWorld(*s, static_cast<int>(num(c, 1)), at)) {
                c.err = "no skeleton node " + std::to_string(static_cast<int>(num(c, 1)));
                return false;
            }
        } else if (where == 1) {
            const float l[3] = {num(c, 1), num(c, 2), num(c, 3)};
            localToWorld(*s, l, at);
        } else {
            at[0] = num(c, 1), at[1] = num(c, 2), at[2] = num(c, 3);
        }
        std::string why;
        const std::uint32_t rec = fx::recordFor(c.str, why);
        float got[3] = {at[0], at[1], at[2]};
        if (rec == 0) {
            c.outStr = why;
        } else if (!kickParticleAt(s->obj, rec, at, deg2rad(num(c, 4)), got)) {
            c.outStr = "the game kicked no emitter for " + c.str;
        }
        c.out.push_back(c.outStr.empty() ? 1 : 0);
        for (float v : got)
            c.out.push_back(v);
        return true;
    }
    if (op == "motion_state") {
        ::manager::AnimationClass* const an = ::manager::GetAnimationClass(ps2ptr<std::uint8_t>(s->obj));
        const std::uint32_t cur = an != nullptr ? an->curAnimation.addr : 0u;
        c.outStr = motionName(cur);
        c.out.push_back(an != nullptr ? an->animationFrame : 0.0f);
        c.out.push_back(cur != 0 ? ::manager::GetMotionResourceFrames(static_cast<std::int32_t>(cur) + 0x50) : 0);
        c.out.push_back(motionIkChained(cur) ? 1.0 : 0.0);
        return true;
    }
    if (op == "add_motion" || op == "shake") {
        const std::string name = c.str;
        const std::uint32_t rec = findMotion(*s, name);
        if (op == "add_motion") {
            if (rec == 0) {
                c.err = "no motion named " + name;
                return false;
            }
            ::manager::RequestCharacterClassAdditionMotionChange(
                reinterpret_cast<std::uint8_t*>(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s->obj))),
                static_cast<std::int32_t>(rec));
            return true;
        }
        s->shake = num(c, 0) != 0.0f;
        s->gripDamage = num(c, 1);
        s->shakeEvery = static_cast<int>(num(c, 2, 40.0f));
        s->shakeRec = rec;
        s->shakeTick = 0;
        return true;
    }
    if (op == "brain") {
        int modes = 0;
        if (!tableBrainSet(*s, c.str, c.err, modes))
            return false;
        c.out.push_back(modes);
        return true;
    }
    if (op == "look_at")
        return gazeSet(*s, c, c.err);
    if (op == "look_state") {
        gazeState(*s, c);
        return true;
    }
    if (op == "eye" || op == "eye_state" || op == "weak_texture" || op == "sees_player")
        return looksOp(*s, c);
    if (op == "brain_state") {
        tableBrainState(*s, c);
        return true;
    }
    if (op == "follow_path")
        return pathFollowOp(*s, c);
    if (op == "stop_path") {
        s->path.reset();
        return true;
    }
    if (op == "path_state") {
        pathState(*s, c);
        return true;
    }
    if (op == "fight_begin")
        return fightBegin(*s, c.err);
    if (op == "fight_end") {
        fightEnd(*s);
        return true;
    }
    if (op == "life") {
        c.out.push_back(rdf(s->work + 0x44u));
        c.out.push_back(rdf(s->work + 0x40u));
        return true;
    }
    const int i = static_cast<int>(num(c, 0, -1.0f)) - 1;  // Lua counts points from 1
    const bool pointOp = op == "weak_define" || op == "weak_damage" || op == "weak_state";
    if (pointOp && (i < 0 || i >= s->points)) {
        c.err = "point " + std::to_string(i + 1) + " is outside 1.." + std::to_string(s->points);
        return false;
    }
    if (op == "weak_define") {
        std::vector<int> groups;
        float local[3] = {0, 0, 0}, radius = 1.0f;
        const bool byGroup = num(c, 1) == 0.0f;
        const int part = num(c, 1) == 2.0f ? static_cast<int>(num(c, 2)) : 0;
        if (byGroup) {
            for (std::size_t k = 2; k < c.num.size(); ++k)
                groups.push_back(static_cast<int>(c.num[k]));
        } else if (part == 0) {
            local[0] = num(c, 2);
            local[1] = num(c, 3);
            local[2] = num(c, 4);
            radius = num(c, 5, 1.0f);
        }
        const int n = defineWeak(*s, i, byGroup, groups, local, radius, part);
        if (n < 0) {
            c.err = "the colossus has no collision attribute table to extend";
            return false;
        }
        openWeak(*s, s->openList);
        c.out.push_back(n);
        return true;
    }
    if (op == "weak_open") {
        std::vector<int> open;
        for (double v : c.num) {
            const int k = static_cast<int>(v) - 1;
            if (k < 0 || k >= s->points) {
                c.err = "point " + std::to_string(k + 1) + " is outside 1.." + std::to_string(s->points);
                return false;
            }
            bool dup = false;
            for (int o : open)
                dup = dup || o == k;
            if (!dup)
                open.push_back(k);
        }
        if (static_cast<int>(open.size()) > kMaxOpen) {
            c.err = "at most 3 points can be open at once: a weak class is two attribute bits";
            return false;
        }
        return openWeak(*s, open, &c.err);
    }
    if (op == "weak_damage") {
        for (int k = 0; k < 4; ++k)
            s->pt[i].weights[k] = num(c, 1 + static_cast<std::size_t>(k));
        openWeak(*s, s->openList);
        return true;
    }
    if (op == "weak_state") {
        const float life = rdf(partAt(*s, i) + 0x1Cu), taken = rdf(saveAt(*s, i) + 4u);
        c.out.push_back(life - taken);
        c.out.push_back(life);
        c.out.push_back(s->pt[i].cls != 0 ? 1 : 0);
        // The centre of its triangles, world, under the current pose: the node matrix the glow rides.
        const WeakSurface* const f = s->surf;
        ::manager::LayoutClass* const lc = lcOf(s->obj);
        if (f != nullptr && f->group[i] >= 0 && lc != nullptr) {
            const float* m = &lc->nodeMatrices4.get()[f->group[i]].m[0][0];
            const float* l = f->local[i];
            for (int k = 0; k < 3; ++k)
                c.out.push_back(m[12 + k] + m[k] * l[0] + m[4 + k] * l[1] + m[8 + k] * l[2]);
        }
        return true;
    }
    if (op == "weak_glow") {
        s->glow = num(c, 0) != 0.0f;
        s->glowStrength = num(c, 1, 1.0f);
        return true;
    }
    if (op == "groups") {
        const std::uint32_t coll = collOf(*s);
        if (coll == 0) {
            c.err = "no collision";
            return false;
        }
        std::map<int, std::pair<int, std::vector<float>>> acc;
        cs::forEachTri(coll, [&](const cs::Tri& t) {
            float w[3] = {0, 0, 0};
            cs::worldCentre(s->obj, t, w);
            auto& a = acc[t.gi];
            if (a.second.empty())
                a.second.assign(3, 0.0f);
            ++a.first;
            for (int k = 0; k < 3; ++k)
                a.second[static_cast<std::size_t>(k)] += w[k];
        });
        for (const auto& kv : acc) {
            float w[3], l[3];
            for (int k = 0; k < 3; ++k)
                w[k] = kv.second.second[static_cast<std::size_t>(k)] / static_cast<float>(kv.second.first);
            worldToLocal(*s, w, l);
            for (float v : {static_cast<float>(kv.first), static_cast<float>(kv.second.first), l[0], l[1], l[2]})
                c.out.push_back(v);
        }
        return true;
    }
    if (op == "player_on") {
        const bool on = playerOnBody(s->obj);
        c.out.push_back(on ? 1 : 0);
        // The grip's geometry pointer names a packed triangle id: group in bits 24..30.
        const std::uint32_t packed = on ? lcOf(playerObj())->geometryPointer.parentNodeId : 0u;
        c.out.push_back(on ? static_cast<float>((packed >> 24) & 0x7F) : -1.0f);
        // The weak point whose triangles hold that id (1-based), 0 for none.
        int point = 0;
        if (on && s->surf != nullptr)
            for (int i = 0; i < kMaxPoints && point == 0; ++i)
                for (const TriRef& r : s->surf->tris[i])
                    if (r.packed == packed) {
                        point = i + 1;
                        break;
                    }
        c.out.push_back(static_cast<float>(point));
        return true;
    }
    if (op == "capture_player") {
        capturePlayer(*s);
        if (!s->captured)
            c.err = "no player object";
        return s->captured;
    }
    if (op == "restore_player") {
        if (s->fight) {
            c.err = "end the fight first (colossus.fight_end)";
            return false;
        }
        return restorePlayer(*s, c.err);
    }
    if (op == "surface") {
        float root[3] = {0, 0, 0};
        posOf(s->obj, root);
        const float y = num(c, 0), radius = 6.0f * s->scale + 8.0f;
        const int turn = static_cast<int>(num(c, 1));
        for (int k = 0; k < 32; ++k) {
            const float t = static_cast<float>(k + turn) / 32.0f * 6.2831853f;
            const float a[3] = {root[0] + radius * std::cos(t), y, root[2] + radius * std::sin(t)};
            const float b[3] = {root[0] - radius * std::cos(t), y, root[2] - radius * std::sin(t)};
            float hit[3];
            int group = -1;
            if (bodyRay(s->obj, a, b, hit, &group)) {
                for (float v : {1.0f, hit[0], hit[1], hit[2], -std::cos(t), -std::sin(t), static_cast<float>(group)})
                    c.out.push_back(v);
                return true;
            }
        }
        c.out.push_back(0);
        return true;
    }
    c.err = "no operation named " + op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore

#include "mod_colossus_brain_backend.h"
#include "mod_colossus_path_backend.h"
#include "mod_colossus_gaze_backend.h"
#include "mod_colossus_looks_backend.h"
#include "mod_cutscene_backend.h"
#include "mod_world_backend.h"
#include "mod_wildlife_backend.h"
#include "mod_effect_backend.h"
#include "mod_cloth_backend.h"
