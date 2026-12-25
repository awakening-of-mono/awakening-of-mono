#pragma once
// Mods: agro.mount's control = "colossus". The mount moves as the
// character moves in its own fight, on its own motions only: the next motion, the frame it starts at and the blend
// into it are the rows of the character's own motion orient table (from motion, key, to motion, shift frame, blend
// frames), and the pad asks for the keys its fight's AI sends. Agro's GameObject still carries it (her riding tables,
// the rider, the whistle): her own motions run underneath on her skeleton, held standing while the player rides, and
// after the game's animation pass on the mount (processAnimationIK) the host poses the body from the playing motion,
// moves it by that motion's root travel and turns it by that motion's root turn. Included by mod_mount_backend.h; no ported body changes.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace gamecore {
namespace mod_colossus {

// What the pad (or Agro's controller, while nobody rides) asks of the character: each one of the motion orient keys
// its fight's AI sends (the mod names them, `keys`).
enum DriveKey : int {
    kKeyGo,
    kKeyFaster,
    kKeyRun,
    kKeySlower,
    kKeyStop,
    kKeyTurnL,
    kKeyTurnR,
    kKeySpotL,
    kKeySpotR,
    kKeyBack,
    kKeyHit,
    kDriveKeys
};
inline const char* driveKeyName(int k) {
    static const char* const n[kDriveKeys] = {"go",     "faster", "run",    "slower", "stop", "turn_l",
                                              "turn_r", "spot_l", "spot_r", "back",   "hit"};
    return k >= 0 && k < kDriveKeys ? n[k] : "-";
}
inline int driveKeyOf(const std::string& s) {
    for (int k = 0; k < kDriveKeys; ++k)
        if (s == driveKeyName(k))
            return k;
    return -1;
}

// One row of the character's motion table, as its fight plays it.
struct DriveMotion {
    std::uint32_t row = 0;  // the MotionKind row; row + 0x50 is its animation
    std::string name;       // its animation's file stem without the character's "<model>_A_" prefix
    int frames = 0;
    float rate = 0.0f;            // the row's frame rate
    float stretch = 1.0f;         // GetMotionStretchRatio of its animation
    float speed = 1.0f;           // its play speed (cc+0x1DC) in the fight: the mod's `speeds`, else 1
    bool turns = false;           // changeRootTurnDeg 1000: the root's turn becomes the object's when it is left
    float travel[3] = {0, 0, 0};  // root track, last pose minus first, model units
    float stride = 0.0f;          // ground over the motion, model units
    float rotLimit = 0.0f;        // MotionKind rotationLimit: the turn rate the motion allows (degrees a second)
    float rotInterp = 0.0f;       // MotionKind rotationInterpTime: the time it is reached over (seconds)
    bool ok() const { return row != 0 && frames > 1; }
    float last() const { return static_cast<float>(frames - 1); }
};
// One row of the character's motion orient table.
struct DriveRow {
    int from = -1;  // a motion index, or -2: any motion (a row "from" a motion outside its table: the ALWAYS rows)
    int to = -1;
    std::uint32_t key = 0;   // the orient key (a MotOriKind row), or an else row's own kind
    float at = 0.0f;         // < 0: at the motion's end; 0: at once; else from that pose on
    float interp = 0.0f;     // the blend into the next motion, in its poses
    bool otherwise = false;  // an else row (_ElseOriKind, MotOriKind_ELSE): taken when the asked key has no row
};

struct MountDrive {
    bool on = false;
    bool sampleOn = false;  // Agro's motions on the mount's skeleton are sampled on hers
    std::uint32_t horseSkel = 0, skel = 0, playerSkel = 0;
    std::uint32_t animLo = 0, animHi = 0;  // Agro's animation sheet records, [lo, hi)
    int nodes = 0;
    std::vector<int> roots;  // the mount's root nodes (parent -1): KOSI and MUNE on Cenobia
    int axis = 2;            // the root node's local axis kept most level in its stand, for its heading
    std::uint32_t buf = 0;   // PS2 scratch: kDrivePoses poses of 64 nodes, then root vectors
    std::vector<DriveMotion> motions;
    std::map<std::uint32_t, int> byRow;
    std::vector<DriveRow> rows;
    std::uint32_t keys[kDriveKeys] = {};
    int idle = -1, walk = -1, run = -1, back = -1, charge = -1;
    float chargeSpeed = 1.0f, chargeTime = 0.0f;
    std::uint32_t agroStand = 0, agroWalk = 0, agroRun = 0, agroBack = 0;  // Agro's rows for the rider's sync
    float neutralSlowDown = 0.0f;  // Agro's own padNeutralSlowDownTime (HorseEditWorkInitData)
    float dt = 1.0f / 60.0f;
    // the motion playing, and the pose it blends from
    int cur = -1;
    float frame = 0.0f;
    float blend = 1.0f, blendPoses = 0.0f;  // blend weight; the poses of `cur` the blend takes
    bool snapOn = false;                    // snap holds the pose the blend comes from
    float snapRoot[3] = {0, 0, 0}, lastRoot[3] = {0, 0, 0};
    float speedNow = 1.0f;  // the play speed, eased into the motion's own over the blend
    float yaw = 0.0f;       // the object's heading the drive keeps (radians)
    float wroteQuat[4] = {0, 0, 0, 1};
    bool yawSet = false;
    float turnDone = 0.0f;  // the current motion's root turn moved into the object so far (radians)
    float steer = 0.0f;     // the turn rate the stick asks of a moving motion (degrees a second)
    // what is asked
    int want = 0;  // the speed asked: 0 stand, 1 walk, 2 run
    bool backing = false;
    int turnAsk = 0;  // -1 left, +1 right
    float neutralTime = 0.0f, backTime = 0.0f;
    bool lastBack = false;
    float chargeLeft = 0.0f;
    bool charging = false, hit = false;
    std::vector<int> blowNodes;  // the nodes the charge's blow is sent from (her head, her chest)
    float blowRadius = 2.0f;     // their reach, model units
    int blows = 0, blocked = 0;
    float lastPos[3] = {0, 0, 0}, lastCmd = 0.0f;  // the object's place and the travel asked, last tick
    bool afterCharge = false;                      // the charge's end runs out before the stick asks for a walk again
    // AOM_MOUNT_SEAT_TRACE: the object's heading where the frame's passes leave it (degrees): at the drive's start,
    // before and after the root dynamics, and after the geometry pass
    float headIn = 0.0f, headDyn0 = 0.0f, headDyn1 = 0.0f, headSeat = 0.0f;
    float gaitPhase = 0.0f;  // the rider's riding motion's place in its cycle, by her ground covered
    // the pad, from the rider's control input (charaAIActionDecision) and the action button
    float padX = 0.0f, padY = 0.0f;
    bool padKick = false, padCharge = false, ridden = false;
    std::uint32_t padTick = 0;
    // the last tick's figures, for the trace
    int key = -1, rowTaken = -1, tier = 0;
    float step = 0.0f, travelTick = 0.0f, turnTick = 0.0f, ground = 0.0f;
    int ticks = 0;
};
constexpr int kDrivePoses = 3;
constexpr int kDrivePoseNodes = 64;

inline MountDrive& mountDrive() {
    static MountDrive d;
    return d;
}

inline void bodyQuatMul(const float a[4], const float b[4], float o[4]) {  // Hamilton product a * b
    const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    o[0] = x, o[1] = y, o[2] = z, o[3] = w;
}
// Where a node's local axis points in its parent's frame, as the game applies a quaternion (the rows of
// quat_matrix_rows combined by the vector's lanes: rootToWorld).
inline void bodyAxis(const float q[4], int axis, float o[3]) {
    float r[3][3];
    rootRows(q, r);
    o[0] = r[axis][0], o[1] = r[axis][1], o[2] = r[axis][2];
}
inline float bodyHeading(const float q[4], int axis) {
    float d[3];
    bodyAxis(q, axis, d);
    return std::atan2(d[0], d[2]);
}
inline float bodyWrap(float a) {
    while (a > 3.14159265f)
        a -= 6.28318531f;
    while (a < -3.14159265f)
        a += 6.28318531f;
    return a;
}
// q turned about its parent's up axis by `delta` of heading (bodyHeading grows by delta). In the game's convention a
// * b applies a, then b, and (0, s, 0, c) turns the heading by -2 asin(s).
inline void bodyTurnHeading(const float q[4], float delta, float o[4]) {
    const float c[4] = {0.0f, std::sin(-delta * 0.5f), 0.0f, std::cos(-delta * 0.5f)};
    bodyQuatMul(q, c, o);
}
inline std::string bodyHorseTail(std::uint32_t row) {
    const std::uint32_t res = row != 0 ? refEntry(row + 0x50u) : 0u;
    return res != 0 ? animTail(cstrAt(rd(res))) : std::string();
}
inline bool startsWith(const std::string& s, const char* p) {
    return s.compare(0, std::strlen(p), p) == 0;
}

// The motion's pose at `frame` into `out` (PS2 memory) and its root position (model units).
inline void driveSample(const MountDrive& D, const DriveMotion& m, float frame, std::uint32_t out, float root[3]) {
    ::manager::GetMotionFloatFrame(out, m.row + 0x50u, D.skel, frame);
    alignas(16) float r[4] = {0, 0, 0, 0};
    ::manager::GetMotionRootFloatFrame(frame, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(r)),
                                       static_cast<std::uint64_t>(m.row + 0x50u));
    root[0] = r[0], root[1] = r[1], root[2] = r[2];
}
// The root's travel of motion m from `from` to `to` poses (model units).
inline void driveTravel(const MountDrive& D, const DriveMotion& m, float from, float to, float out[3]) {
    const std::uint32_t scratch = D.buf + static_cast<std::uint32_t>(kDrivePoses * kDrivePoseNodes * 16);
    ::manager::GetMotionRootInfo(scratch, scratch + 16u, m.row + 0x50u, to, from, 1.0f);
    const float* d = ps2ptr<const float>(scratch + 16u);
    out[0] = d[0], out[1] = d[1], out[2] = d[2];
}
// The object's heading as the game sets one (SetLayoutClassRootQuaternion: a parented object keeps it in its
// parent-local quaternion too, so a write of the quaternion alone is undone by the next geometry pass).
inline void driveSetHeading(MountDrive& D, ::manager::LayoutClass* lc) {
    alignas(16) float q[4];
    quatOfYaw(D.yaw, q);
    ::manager::SetLayoutClassRootQuaternion(reinterpret_cast<std::uint8_t*>(lc), q);
    std::memcpy(D.wroteQuat, q, sizeof D.wroteQuat);
}
// The heading of the motion's first root node at `frame`, on the drive's level axis.
inline float driveRootHeading(const MountDrive& D, const DriveMotion& m, float frame) {
    const std::uint32_t scratch = D.buf + static_cast<std::uint32_t>((kDrivePoses - 1) * kDrivePoseNodes * 16);
    ::manager::GetMotionFloatFrame(scratch, m.row + 0x50u, D.skel, frame);
    return D.roots.empty()
               ? 0.0f
               : bodyHeading(ps2ptr<const float>(scratch + static_cast<std::uint32_t>(D.roots[0]) * 16u), D.axis);
}
// Poses a tick: the row's frame rate times its play speed and stretch, over the pass's time step (the game's own
// advance: her fight's stand steps 0.1796 a tick at rate 30, speed 1, stretch 0.4).
inline float drivePace(const MountDrive& D, const DriveMotion& m, float speedMul) {
    return m.rate * D.speedNow * m.stretch * D.dt * speedMul;
}
// Ground a tick of a motion at its own speed (model units).
inline float driveGround(const MountDrive& D, const DriveMotion& m) {
    return m.ok() ? m.stride / m.last() * m.rate * m.speed * m.stretch * D.dt : 0.0f;
}
// The speed a motion stands for: 0 stand, 1 walk, 2 run, -1 backing up, by its ground a tick against the walk's and
// the run's.
inline int driveTier(const MountDrive& D, int i) {
    if (i < 0 || i >= static_cast<int>(D.motions.size()))
        return 0;
    const DriveMotion& m = D.motions[static_cast<std::size_t>(i)];
    if (i == D.back || (m.travel[2] < -0.2f && m.stride > 0.2f))
        return -1;
    const float v = driveGround(D, m);
    const float w = D.walk >= 0 ? driveGround(D, D.motions[static_cast<std::size_t>(D.walk)]) : 0.0f;
    const float r = D.run >= 0 ? driveGround(D, D.motions[static_cast<std::size_t>(D.run)]) : 2.0f * w;
    if (v < 0.35f * w)
        return 0;
    return v < 0.5f * (w + r) ? 1 : 2;
}

// The row the game would take from the playing motion for key `k` (its first in table order), or -1.
inline int driveRowFor(const MountDrive& D, int k) {
    if (k < 0 || D.keys[k] == 0)
        return -1;
    for (std::size_t i = 0; i < D.rows.size(); ++i) {
        const DriveRow& r = D.rows[i];
        if (!r.otherwise && r.key == D.keys[k] && (r.from == D.cur || r.from == -2) && r.to >= 0)
            return static_cast<int>(i);
    }
    return -1;
}
inline int driveElseRow(const MountDrive& D) {
    for (std::size_t i = 0; i < D.rows.size(); ++i) {
        const DriveRow& r = D.rows[i];
        if (r.otherwise && r.from == D.cur && r.to >= 0)
            return static_cast<int>(i);
    }
    return -1;
}

// What is asked this tick, from the pad (ridden) or from Agro's controller's row (nobody riding: the whistle, her
// walk to the player): the speed, a turn, backing up, the charge.
inline void driveAsk(MountDrive& D, const std::string& agroTail) {
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    if (D.ridden) {
        const float x = D.padX, y = D.padY;  // y > 0 is the stick pushed forward
        if (D.padKick)
            D.want = D.want < 2 ? D.want + 1 : 2;
        if (D.afterCharge && driveTier(D, D.cur) == 0)
            D.afterCharge = false;
        if (y > 0.4f && D.want == 0 && !D.backing && !D.afterCharge)
            D.want = 1;
        const bool back = y < -0.5f;
        if (back && !D.lastBack && D.want > 0)
            D.want -= 1, D.backTime = 0.0f;
        D.backTime = back ? D.backTime + D.dt : 0.0f;
        if (back && D.want > 0 && D.backTime > 1.0f)
            D.want -= 1, D.backTime = 0.0f;
        D.backing = back && D.want == 0 && D.backTime > 0.5f;
        D.lastBack = back;
        const bool neutral = std::fabs(y) < 0.3f && std::fabs(x) < 0.3f;
        D.neutralTime = neutral ? D.neutralTime + D.dt : 0.0f;
        if (D.neutralSlowDown > 0.0f && D.neutralTime > D.neutralSlowDown && D.want > 0)
            D.want -= 1, D.neutralTime = 0.0f;
        D.turnAsk = x < -0.5f ? -1 : x > 0.5f ? 1 : 0;
        if (D.padCharge && !D.charging && D.charge >= 0 && D.chargeTime > 0.0f) {
            D.charging = true;
            D.hit = false;
            D.chargeLeft = D.chargeTime;
            std::fprintf(stderr, "[mod-mount] drive %u: charge\n", tick);
        }
        D.padKick = D.padCharge = false;
        return;
    }
    // Nobody rides: Agro's controller (her whistle answer, her walk to the player) asks through her row.
    D.backing = startsWith(agroTail, "uma_back");
    D.turnAsk = startsWith(agroTail, "uma_turn_l") ? -1 : startsWith(agroTail, "uma_turn_r") ? 1 : 0;
    if (startsWith(agroTail, "uma_run_n") || startsWith(agroTail, "uma_run"))
        D.want = 2;
    else if (startsWith(agroTail, "uma_walk") || startsWith(agroTail, "uma_turn_l_walk") ||
             startsWith(agroTail, "uma_turn_r_walk"))
        D.want = agroTail == "uma_walk_stop" ? 0 : 1;
    else if (!D.backing && D.turnAsk == 0)
        D.want = 0;
}

// The keys for this tick, in the order the drive tries them: the first with a row from the playing motion is asked.
inline int driveChooseKey(MountDrive& D, int prefs[4]) {
    int n = 0;
    const int tier = driveTier(D, D.cur);
    D.tier = tier;
    if (D.charging) {
        if (D.hit)
            prefs[n++] = kKeyHit;
        else if (D.chargeLeft <= 0.0f)
            prefs[n++] = kKeyStop;
        else {
            if (D.turnAsk != 0)
                prefs[n++] = D.turnAsk < 0 ? kKeyTurnL : kKeyTurnR;
            prefs[n++] = kKeyRun;
            prefs[n++] = kKeyGo;
        }
        return n;
    }
    if (D.backing) {
        prefs[n++] = tier == -1 ? -1 : kKeyBack;
        return n;
    }
    if (tier == -1) {
        prefs[n++] = kKeyStop;
        return n;
    }
    if (D.turnAsk != 0) {
        if (tier == 0 && D.want == 0) {
            prefs[n++] = D.turnAsk < 0 ? kKeySpotL : kKeySpotR;
            return n;
        }
        prefs[n++] = D.turnAsk < 0 ? kKeyTurnL : kKeyTurnR;
    }
    if (tier > D.want)
        prefs[n++] = kKeySlower;
    else if (tier < D.want)
        prefs[n++] = tier <= 0 ? kKeyGo : kKeyFaster;
    if (D.want > 0)
        prefs[n++] = kKeyGo;
    return n;
}

// Start motion `to` from the pose of this tick: the drive blends from it over the row's blend poses.
inline void driveEnter(MountDrive& D, int to, float interp) {
    const std::uint32_t snap = D.buf + static_cast<std::uint32_t>(kDrivePoseNodes * 16);
    std::memcpy(ps2ptr<void>(snap), ps2ptr<const void>(D.buf), static_cast<std::size_t>(D.nodes) * 16u);
    std::memcpy(D.snapRoot, D.lastRoot, sizeof D.snapRoot);
    D.snapOn = interp > 0.0f;
    D.blend = interp > 0.0f ? 0.0f : 1.0f;
    D.blendPoses = interp;
    D.cur = to;
    D.frame = 0.0f;
    D.turnDone = 0.0f;
}

// The charge's blow: the sheet Cenobia's charge breaks the ruins with (CERBERUS_BREAKS_STRUCTURE: table type 21, no
// damage, reaction 32), sent from the nodes she leads with; what stands in their reach breaks as in her fight.
inline void driveBlow(MountDrive& D, std::uint32_t obj, float scale) {
    ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || lc->nodeMatrices4.addr == 0)
        return;
    for (int n : D.blowNodes) {
        if (n < 0 || n >= lc->nbNodes)
            continue;
        const float* mx = &lc->nodeMatrices4.get()[n].m[0][0];
        const float at[3] = {mx[12], mx[13], mx[14]};
        sendBlow(at, D.blowRadius * scale, 0.0f, 21, 1.0f, 0.0f, 32);
        // and one reach ahead of it, where her fight's probes look (the way she runs)
        const float ahead[3] = {mx[12] + std::sin(D.yaw) * D.blowRadius * scale, mx[13],
                                mx[14] + std::cos(D.yaw) * D.blowRadius * scale};
        sendBlow(ahead, D.blowRadius * scale, 0.0f, 21, 1.0f, 0.0f, 32);
    }
    ++D.blows;
}

// After the game's animation pass on the mount (processAnimationIK returned 1, with Agro's own motion): the body's
// pose (motionFrameQuaternions), its root offset, its travel (rootDynamicsMove, motionBasicVelocity) and its heading,
// from the character's motion playing. dt and rootMotionScale are the pass's own (f12, f13).
inline void driveTick(MountDrive& D, ::manager::CharacterClass* cc, std::uint32_t obj, float dt, float rootMotionScale,
                      float speedMul) {
    if (!D.on || cc == nullptr || D.buf == 0 || cc->motionFrameQuaternions == 0 || D.cur < 0 || D.nodes <= 0)
        return;
    ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || lc->quatPtr.addr == 0 || lc->posPtr.addr == 0)
        return;
    if (dt > 0.0f)
        D.dt = dt;
    ++D.ticks;
    float* const oq = ps2ptr<float>(lc->quatPtr.addr);
    const float* const op = ps2ptr<const float>(lc->posPtr.addr);
    // The heading is the drive's own, unless something else put the object somewhere (agro.place, a remake: a jump
    // of its place or its heading).
    const float moved =
        std::sqrt((op[0] - D.lastPos[0]) * (op[0] - D.lastPos[0]) + (op[2] - D.lastPos[2]) * (op[2] - D.lastPos[2]));
    D.headIn = yawOfQuat(oq);
    if (!D.yawSet || !D.ridden || moved > 1.0f || std::fabs(bodyWrap(D.headIn - D.yaw)) > 0.35f) {
        D.yaw = D.headIn;
        D.yawSet = true;
    }
    // The charge meets what it cannot go through: the root dynamics' wall fit held her back three ticks running.
    D.blocked =
        (D.charging || D.afterCharge) && !D.hit && D.lastCmd > 0.02f && moved < 0.4f * D.lastCmd ? D.blocked + 1 : 0;
    std::memcpy(D.lastPos, op, sizeof D.lastPos);
    const std::uint32_t agroRow = static_cast<std::uint32_t>(cc->animation.curAnimation.addr);
    const std::string agroTail = bodyHorseTail(agroRow);
    driveAsk(D, agroTail);
    const float scale = cc->layout.scale[0] > 0.0f ? cc->layout.scale[0] : 1.0f;
    if (D.charging && !D.hit) {
        if (D.cur == D.charge)
            D.chargeLeft -= D.dt;
    }
    // The blow goes with her while she runs in the charge and through its end (her run_end still carries her).
    if ((D.charging || (D.afterCharge && driveTier(D, D.cur) >= 1)) && !D.hit) {
        if (D.blocked >= 3) {
            D.hit = true;
            driveBlow(D, obj, scale);
            std::fprintf(stderr, "[mod-mount] drive %u: the charge met an obstacle (moved %.4f of %.4f)\n",
                         ::kernel::pad_backend_detail::tickCount(), moved, D.lastCmd);
        } else if (D.ticks % 2 == 0) {
            driveBlow(D, obj, scale);
        }
    }

    int prefs[4] = {-1, -1, -1, -1};
    const int np = driveChooseKey(D, prefs);
    int take = -1;
    D.key = -1;
    for (int i = 0; i < np && take < 0; ++i) {
        take = driveRowFor(D, prefs[i]);
        if (take >= 0)
            D.key = prefs[i];
    }
    if (take < 0)
        take = driveElseRow(D);

    // Advance the playing motion; take the row when its shift frame comes (an else row's too).
    DriveMotion* m = &D.motions[static_cast<std::size_t>(D.cur)];
    const float target = D.charging && D.cur == D.charge && !D.hit ? D.chargeSpeed : m->speed;
    D.speedNow += (target - D.speedNow) * std::fmin(1.0f, D.dt * 6.0f);
    float step = drivePace(D, *m, speedMul);
    D.step = step;
    float from = D.frame, to = D.frame + step;
    float travel[3] = {0, 0, 0}, turn = 0.0f;
    float shiftAt = -1.0f;
    if (take >= 0) {
        const DriveRow& r = D.rows[static_cast<std::size_t>(take)];
        if (r.at < 0.0f)
            shiftAt = to >= m->last() ? m->last() : -1.0f;
        else if (r.at == 0.0f)
            shiftAt = from;
        else
            shiftAt = to >= r.at ? std::fmax(from, r.at) : -1.0f;
    }
    D.rowTaken = -1;
    if (shiftAt >= 0.0f) {
        if (shiftAt > from) {
            float d[3];
            driveTravel(D, *m, from, shiftAt, d);
            for (int c = 0; c < 3; ++c)
                travel[c] += d[c];
        }
        if (m->turns)
            turn += bodyWrap(driveRootHeading(D, *m, shiftAt) - driveRootHeading(D, *m, 0.0f)) - D.turnDone;
        const DriveRow& r = D.rows[static_cast<std::size_t>(take)];
        const float leftTime = step > 1e-6f ? (to - shiftAt) / step : 0.0f;
        D.rowTaken = take;
        if (D.charging && (D.key == kKeyStop || D.key == kKeyHit))
            D.charging = false, D.want = 0, D.afterCharge = true;
        driveEnter(D, r.to, r.interp);
        m = &D.motions[static_cast<std::size_t>(D.cur)];
        step = drivePace(D, *m, speedMul);
        from = 0.0f;
        to = leftTime * step;
    }
    if (to > from) {
        float d[3];
        driveTravel(D, *m, from, std::fmin(to, m->last()), d);
        for (int c = 0; c < 3; ++c)
            travel[c] += d[c];
    }
    D.frame = std::fmin(to, m->last());  // a motion with no row at its end holds its last pose
    if (D.snapOn) {
        D.blend = D.blendPoses > 0.0f ? std::fmin(1.0f, D.frame / D.blendPoses) : 1.0f;
        if (D.blend >= 1.0f)
            D.snapOn = false;
    }
    // The turn the playing motion's root has made since it began goes into the object as it happens (her turn
    // motions carry it in the root nodes, and their rows give it to the object when they are left), so the rider and
    // the camera turn with her.
    if (m->turns) {
        const float done = bodyWrap(driveRootHeading(D, *m, D.frame) - driveRootHeading(D, *m, 0.0f));
        turn += done - D.turnDone;
        D.turnDone = done;
    }
    // Steering while she moves, as her fight steers her (updateBlendIn's turn level): the playing motion's own turn
    // rate (rotationLimit, degrees a second, reached over its rotationInterpTime), times the stick.
    {
        const int tierNow = driveTier(D, D.cur);
        const float ask = D.turnAsk == 0 || tierNow == 0 ? 0.0f
                          : D.ridden ? std::fmin(1.0f, std::fabs(D.padX)) * static_cast<float>(D.turnAsk)
                                     : static_cast<float>(D.turnAsk);
        const float want = ask * m->rotLimit;
        const float k = m->rotInterp > D.dt ? D.dt / m->rotInterp : 1.0f;
        D.steer += (want - D.steer) * k;
        turn += D.steer * D.dt * 0.0174533f;
    }
    D.turnTick = turn;

    // The pose: the motion, its root nodes turned back by the turn the object took, blended from the snap.
    float root[3];
    driveSample(D, *m, D.frame, D.buf, root);
    float* const pose = ps2ptr<float>(D.buf);
    const float c0 = std::cos(-D.turnDone), s0 = std::sin(-D.turnDone);
    if (m->turns && D.turnDone != 0.0f) {
        for (int r : D.roots) {
            float o[4];
            bodyTurnHeading(pose + r * 4, -D.turnDone, o);
            std::memcpy(pose + r * 4, o, 16);
        }
        const float x = root[0], z = root[2];
        root[0] = x * c0 + z * s0;
        root[2] = -x * s0 + z * c0;
        const float tx = travel[0], tz = travel[2];
        travel[0] = tx * c0 + tz * s0;
        travel[2] = -tx * s0 + tz * c0;
    }
    if (D.snapOn) {
        const float* const snap = ps2ptr<const float>(D.buf + static_cast<std::uint32_t>(kDrivePoseNodes * 16));
        const float w = D.blend;
        for (int k = 0; k < D.nodes; ++k) {
            float* q = pose + k * 4;
            const float* p = snap + k * 4;
            const float d = q[0] * p[0] + q[1] * p[1] + q[2] * p[2] + q[3] * p[3];
            const float sgn = d < 0.0f ? -1.0f : 1.0f;
            float acc[4];
            for (int c = 0; c < 4; ++c)
                acc[c] = w * q[c] + (1.0f - w) * sgn * p[c];
            const float len = std::sqrt(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2] + acc[3] * acc[3]);
            for (int c = 0; c < 4; ++c)
                q[c] = len > 1e-8f ? acc[c] / len : (c == 3 ? 1.0f : 0.0f);
        }
        for (int c = 0; c < 3; ++c)
            root[c] = w * root[c] + (1.0f - w) * D.snapRoot[c];
    }
    std::memcpy(D.lastRoot, root, sizeof D.lastRoot);
    std::memcpy(ps2ptr<void>(static_cast<std::uint32_t>(cc->motionFrameQuaternions)), pose,
                static_cast<std::size_t>(D.nodes) * 16u);

    // Agro's root track at her frame, what the game's pass put in the root offset, swapped for the character's.
    alignas(16) float ar[4] = {0, 0, 0, 0};
    if (agroRow != 0)
        ::manager::GetMotionRootFloatFrame(cc->animation.animationFrame,
                                           static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ar)),
                                           static_cast<std::uint64_t>(agroRow + 0x50u));
    const float* sc = cc->layout.scale;
    for (int c = 0; c < 3; ++c)
        cc->rootOffset[c] += (root[c] - ar[c]) * sc[c];
    // The drawn root is the object's: the drive's heading holds her motions' turn.
    cc->rootQuatOffset[0] = cc->rootQuatOffset[1] = cc->rootQuatOffset[2] = 0.0f;
    cc->rootQuatOffset[3] = 1.0f;
    for (int c = 0; c < 3; ++c)
        cc->rootDynamicsMove[c] = travel[c] * rootMotionScale * sc[c] * cc->rootScaleRatio;
    D.travelTick = std::sqrt(cc->rootDynamicsMove[0] * cc->rootDynamicsMove[0] +
                             cc->rootDynamicsMove[2] * cc->rootDynamicsMove[2]) *
                   D.dt;
    D.lastCmd = std::sqrt(travel[0] * travel[0] + travel[2] * travel[2]) * sc[0];
    for (int c = 0; c < 3; ++c)
        cc->motionBasicVelocity[c] = cc->rootDynamicsMove[c] * D.dt;
    D.yaw = bodyWrap(D.yaw + turn);
    driveSetHeading(D, lc);
    // The rider's riding motion follows her stride.
    const int tier = driveTier(D, D.cur);
    const float cycle = tier == 2 && D.run >= 0    ? D.motions[static_cast<std::size_t>(D.run)].stride
                        : tier != 0 && D.walk >= 0 ? 2.0f * D.motions[static_cast<std::size_t>(D.walk)].stride
                                                   : 0.0f;
    const float ground = std::sqrt(travel[0] * travel[0] + travel[2] * travel[2]);
    if (cycle > 1e-3f) {
        D.gaitPhase += ground / cycle;
        D.gaitPhase -= std::floor(D.gaitPhase);
    }
    D.ground = ground * sc[0];
}

}  // namespace mod_colossus
}  // namespace gamecore
