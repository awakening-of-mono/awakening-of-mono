#pragma once
// Mods: cutscenes, the game side of the Lua `cutscene` table. Included at the
// end of mod_colossus_backend.h, whose helpers it uses; the Lua side is
// kernel/platform/mod_cutscene_lua_backend.cpp. No ported body changes: the mode is the game's own demo state as an
// LWS camera cut sets it up (setCameraWarpBaseData), the skip is scrDemoManagerFiber's, the death scene is the generic
// half of st_boss_dead, and the scripted camera is a host hook on update_camera_context that rebuilds the frame's
// camera object from a pose with the game's update_camera_obj, as the debug free camera does.
#include <cmath>
#include "boss_status_struct.h"
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace gamecore {
namespace mod_colossus {

// A place the camera stands or looks at, resolved every frame so it follows what it names.
struct CamPoint {
    enum Kind { World = 0, Node = 1, Local = 2, Player = 3, GameCamera = 4 };
    int kind = World;
    int handle = 0;
    int node = -1;
    float v[3] = {0, 0, 0};
    float last[3] = {0, 0, 0};  // the last place it resolved to: kept when what it names is gone
    bool hasLast = false;
};
struct CamKey {
    float t = 0;
    CamPoint at, look;
    float fov = -1.0f;  // degrees; below 0 the game's
    int ease = -1;      // the move from this key to the next (easeOf's kinds); below 0 none
};

struct CutDeath {
    bool running = false, done = false;
    int handle = 0;
    std::string stage = "idle";
    std::int32_t frames = 0;
    int endMotStage = -1;  // the stage index of StageData_PLAYER_BATTLE_END_MOT while this scene holds a ref on it
    bool tentaclesReached = false;
    std::uint32_t breakdown = 0;
};

struct Cutscene {
    // The mode, as cs_enter set it up.
    bool on = false, bars = false, hold = false, hudOff = false;
    std::int32_t modeFrames = 0;
    // The camera: 0 the game's, 1 a scripted path, 2 blending back to the game's.
    int cam = 0;
    std::vector<CamKey> keys;
    int ease = 3;
    std::int32_t camFrame = 0;
    int keysHit = 0;
    float blendSecs = 0;
    float fromEye[3] = {0, 0, 0}, fromDir[3] = {0, 0, 1};
    float lastEye[3] = {0, 0, 0}, lastDir[3] = {0, 0, 1};
    float fromFov = -1.0f, lastFov = -1.0f;  // the scripted field of view, -1 none
    bool lastValid = false;
    bool gameValid = false;
    float gameEye[3] = {0, 0, 0}, gameDir[3] = {0, 0, 1};
    bool inHook = false, hookOn = false;
    std::int32_t camFrames = 0;
    // An LWS camera animation a step booted.
    int lwsSlot = -1;
    std::uint32_t lwsRec = 0;
    bool skipping = false;
    CutDeath death;
};
inline Cutscene& cut() {
    static Cutscene k;
    return k;
}

inline float easeOf(int kind, float u) {
    u = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
    switch (kind) {
    case 0:
        return u;
    case 1:
        return u * u;
    case 2:
        return 1.0f - (1.0f - u) * (1.0f - u);
    default:
        return u * u * (3.0f - 2.0f * u);
    }
}
inline void normalize3(float v[3]) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-6f)
        for (int i = 0; i < 3; ++i)
            v[i] /= l;
}

inline bool resolvePoint(CamPoint& p, float out[3]) {
    Cutscene& k = cut();
    bool ok = false;
    switch (p.kind) {
    case CamPoint::World:
        for (int i = 0; i < 3; ++i)
            out[i] = p.v[i];
        ok = true;
        break;
    case CamPoint::Node:
    case CamPoint::Local: {
        const Slot* const s = slotOf(p.handle);
        if (s == nullptr || s->state != State::Ready || s->obj == 0)
            break;
        if (p.kind == CamPoint::Node) {
            float w[3];
            if (!nodeWorld(*s, p.node, w))
                break;
            for (int i = 0; i < 3; ++i)
                out[i] = w[i] + p.v[i];
        } else {
            localToWorld(*s, p.v, out);
        }
        ok = true;
        break;
    }
    case CamPoint::Player: {
        float w[3];
        if (!posOf(playerObj(), w))
            break;
        for (int i = 0; i < 3; ++i)
            out[i] = w[i] + p.v[i];
        ok = true;
        break;
    }
    case CamPoint::GameCamera:
        // Captured when the path started: an `at` takes the game camera's eye, a `look` a point 10 ahead of it.
        for (int i = 0; i < 3; ++i)
            out[i] = p.v[i];
        ok = true;
        break;
    default:
        break;
    }
    if (ok) {
        for (int i = 0; i < 3; ++i)
            p.last[i] = out[i];
        p.hasLast = true;
        return true;
    }
    if (p.hasLast) {
        for (int i = 0; i < 3; ++i)
            out[i] = p.last[i];
        return true;
    }
    (void)k;
    return false;
}

// Uniform Catmull-Rom through four points.
inline void catmull(const float p0[3], const float p1[3], const float p2[3], const float p3[3], float s, float out[3]) {
    const float s2 = s * s, s3 = s2 * s;
    for (int i = 0; i < 3; ++i)
        out[i] =
            0.5f * ((2.0f * p1[i]) + (-p0[i] + p2[i]) * s + (2.0f * p0[i] - 5.0f * p1[i] + 4.0f * p2[i] - p3[i]) * s2 +
                    (-p0[i] + 3.0f * p1[i] - 3.0f * p2[i] + p3[i]) * s3);
}

// The pose of a camera path at path time t (seconds): the eye, the look-at point and the field of view (the path's,
// a key without one taking gameFov, or -1 when no key has one); false when a key's point does not resolve. `ease` is
// the whole path's; a key's own ease shapes the move from it to the next. pathTime: t after the whole path's ease.
inline bool evalKeys(std::vector<CamKey>& keys, int ease, float t, float gameFov, float eye[3], float look[3],
                     float& fov, float* pathTime = nullptr) {
    const int n = static_cast<int>(keys.size());
    if (n == 0)
        return false;
    std::vector<std::array<float, 3>> at(static_cast<std::size_t>(n)), lk(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        CamKey& key = keys[static_cast<std::size_t>(i)];
        if (!resolvePoint(key.at, at[static_cast<std::size_t>(i)].data()) ||
            !resolvePoint(key.look, lk[static_cast<std::size_t>(i)].data()))
            return false;
    }
    bool anyFov = false;
    for (const CamKey& key : keys)
        anyFov = anyFov || key.fov > 0.0f;
    auto fovAt = [&](std::size_t i) { return keys[i].fov > 0.0f ? keys[i].fov : gameFov; };
    fov = -1.0f;
    const float total = keys.back().t;
    if (n == 1 || total <= 0.0f) {
        const std::size_t last = static_cast<std::size_t>(t >= total ? n - 1 : 0);
        for (int i = 0; i < 3; ++i) {
            eye[i] = at[last][static_cast<std::size_t>(i)];
            look[i] = lk[last][static_cast<std::size_t>(i)];
        }
        if (anyFov)
            fov = fovAt(last);
        if (pathTime != nullptr)
            *pathTime = t;
        return true;
    }
    const float tt = easeOf(ease, t / total) * total;
    if (pathTime != nullptr)
        *pathTime = tt;
    int seg = 0;
    while (seg < n - 2 && tt > keys[static_cast<std::size_t>(seg + 1)].t)
        ++seg;
    const float t0 = keys[static_cast<std::size_t>(seg)].t, t1 = keys[static_cast<std::size_t>(seg + 1)].t;
    float s = t1 > t0 ? std::min(1.0f, std::max(0.0f, (tt - t0) / (t1 - t0))) : 1.0f;
    if (keys[static_cast<std::size_t>(seg)].ease >= 0)
        s = easeOf(keys[static_cast<std::size_t>(seg)].ease, s);
    const std::size_t i0 = static_cast<std::size_t>(seg > 0 ? seg - 1 : seg), i1 = static_cast<std::size_t>(seg),
                      i2 = static_cast<std::size_t>(seg + 1),
                      i3 = static_cast<std::size_t>(seg + 2 < n ? seg + 2 : seg + 1);
    catmull(at[i0].data(), at[i1].data(), at[i2].data(), at[i3].data(), s, eye);
    catmull(lk[i0].data(), lk[i1].data(), lk[i2].data(), lk[i3].data(), s, look);
    if (anyFov) {
        const float f0[3] = {fovAt(i0), 0, 0}, f1[3] = {fovAt(i1), 0, 0}, f2[3] = {fovAt(i2), 0, 0},
                    f3[3] = {fovAt(i3), 0, 0};
        float fo[3];
        catmull(f0, f1, f2, f3, s, fo);
        fov = std::min(170.0f, std::max(1.0f, fo[0]));
    }
    return true;
}

// The scripted pose at the current camera frame; each key reached is logged with the eye there.
inline bool evalPath(float eye[3], float look[3], float gameFov, float& fov) {
    Cutscene& k = cut();
    const int n = static_cast<int>(k.keys.size());
    float tt = 0.0f;
    if (!evalKeys(k.keys, k.ease, static_cast<float>(k.camFrame) / 60.0f, gameFov, eye, look, fov, &tt))
        return false;
    // Keys reached, in path time (a frame early: the step after a path starts on its last frame).
    while (k.keysHit < n && tt + 1.0f / 60.0f >= k.keys[static_cast<std::size_t>(k.keysHit)].t) {
        const CamKey& key = k.keys[static_cast<std::size_t>(k.keysHit)];
        const float d[3] = {eye[0] - key.at.last[0], eye[1] - key.at.last[1], eye[2] - key.at.last[2]};
        std::fprintf(stderr,
                     "[cutscene] camera key %d of %d reached at path time %.2f s (frame %d), field of view %.1f, eye "
                     "(%.2f, %.2f, %.2f), %.2f from the key's place\n",
                     k.keysHit + 1, n, tt, k.camFrame, key.fov > 0.0f ? key.fov : gameFov, eye[0], eye[1], eye[2],
                     std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
        ++k.keysHit;
    }
    return true;
}

// The update_camera_context host hook: while a scripted camera is up, the frame's camera object takes its pose and is
// rebuilt by the game's update_camera_obj before the context is composed from it; the game's own pose goes back after,
// so the cameraman carries on from where it was. A scripted field of view goes through the game's projection setting:
// the clip screen's view angle (set_view_angle) and update_clip_screen, which the game loop runs again from the
// cameraman's angle at the start of the next frame; the angle word goes back to the cameraman's after the compose.
inline bool hookCameraContext(Frame& f) {
    using ::kernel::platform::modhook::load;
    Cutscene& k = cut();
    if (k.cam == 0 || k.inHook)
        return false;
    std::uint8_t* const ctx = load<std::uint8_t*>(f.args[0]);
    std::uint8_t* const camObjRaw = load<std::uint8_t*>(f.args[1]);
    if (ctx == nullptr || camObjRaw == nullptr)
        return false;
    auto* const camObj = reinterpret_cast<::manager::CameraObj*>(camObjRaw);
    for (int i = 0; i < 3; ++i) {
        k.gameEye[i] = camObj->position[i];
        k.gameDir[i] = camObj->direction[i];
    }
    normalize3(k.gameDir);
    k.gameValid = true;
    std::uint8_t* const clip = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::manager::get_clip_screen(camObjRaw)));
    const float gameFov = clip != nullptr ? ::manager::get_view_angle(clip) : -1.0f;

    float eye[3], dir[3], fov = -1.0f;
    if (k.cam == 1) {
        float look[3];
        if (!evalPath(eye, look, gameFov, fov))
            return false;
        for (int i = 0; i < 3; ++i)
            dir[i] = look[i] - eye[i];
        normalize3(dir);
        ++k.camFrame;
    } else {
        const float u = k.blendSecs > 0.0f ? static_cast<float>(k.camFrame) / (k.blendSecs * 60.0f) : 1.0f;
        const float e = easeOf(3, u);
        for (int i = 0; i < 3; ++i) {
            eye[i] = k.fromEye[i] + (k.gameEye[i] - k.fromEye[i]) * e;
            dir[i] = k.fromDir[i] + (k.gameDir[i] - k.fromDir[i]) * e;
        }
        if (k.fromFov > 0.0f && gameFov > 0.0f)
            fov = k.fromFov + (gameFov - k.fromFov) * e;
        normalize3(dir);
        ++k.camFrame;
        if (u >= 1.0f) {
            std::fprintf(stderr, "[cutscene] camera back to the game's after a %.2f s blend, field of view %.1f\n",
                         k.blendSecs, gameFov);
            k.cam = 0;
            k.lastValid = false;
            k.lastFov = -1.0f;
            return false;
        }
    }
    for (int i = 0; i < 3; ++i) {
        k.lastEye[i] = eye[i];
        k.lastDir[i] = dir[i];
    }
    k.lastValid = true;
    if ((fov > 0.0f) != (k.lastFov > 0.0f))
        std::fprintf(stderr, "[cutscene] field of view %s: %.1f (the game's %.1f)\n",
                     fov > 0.0f ? "scripted" : "the game's", fov > 0.0f ? fov : gameFov, gameFov);
    k.lastFov = fov;
    ++k.camFrames;

    float saved[12];
    std::memcpy(saved, camObj->position, sizeof saved);
    const float pose[12] = {eye[0], eye[1], eye[2], camObj->position[3],   dir[0], dir[1], dir[2], camObj->direction[3],
                            0.0f,   1.0f,   0.0f,   camObj->upDirection[3]};
    std::memcpy(camObj->position, pose, sizeof pose);
    ::manager::update_camera_obj(camObjRaw);
    const bool ownFov = fov > 0.0f && clip != nullptr;
    if (ownFov) {
        ::manager::set_view_angle(clip, fov);
        ::manager::update_clip_screen(clip);
    }
    k.inHook = true;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::update_camera_context] = 1;
    ::manager::update_camera_context(ctx, camObjRaw);
    k.inHook = false;
    if (ownFov)
        ::manager::set_view_angle(clip, gameFov);
    std::memcpy(camObj->position, saved, sizeof saved);
    return true;
}
inline void setCameraHook(bool on) {
    Cutscene& k = cut();
    if (k.hookOn == on)
        return;
    k.hookOn = on;
    ::kernel::platform::modHooksSetHost("update_camera_context", on ? &hookCameraContext : nullptr);
}

inline std::uint32_t lwsRecord(const std::string& name) {
    const std::uint32_t imp = ::kernel::xff_import::resolveImport(("SCameraLwsAnimationParam_" + name).c_str());
    return imp != 0 ? rd(imp) : 0u;
}

// ------------------------------------------------ the mode

// What an LWS camera cut with the demo bar and game-mode flags does on entry (setCameraWarpBaseData, 0x401EA240): the
// bars in over 2 s, game mode bit 0 (st_controltarget then gives the player to AI control with no pad) and the
// player's playable control reset; scrDemoManagerFiber's pause-enable bracket; st_boss_dead's HUD switch.
inline void modeEnter(bool bars, bool hold, bool hudOff, float barSecs) {
    Cutscene& k = cut();
    k.on = true;
    k.bars = bars;
    k.hold = hold;
    k.hudOff = hudOff;
    k.modeFrames = 0;
    k.skipping = false;
    if (bars)
        ::gamecore::setDemoBar(1.0f, barSecs);
    if (hold) {
        ::gamecore::gameModeSet(1);
        ::manager::CharaCtrlResetPlayableCtrlStatus(static_cast<std::int32_t>(playerObj()));
    }
    if (hudOff)
        ::gamecore::SetPlayerStatusDispSw(0);
    ::gamecore::gameflowSetPauseEnable(0);
    std::fprintf(stderr, "[cutscene] mode entered: bars %d, player held %d, HUD hidden %d, pause off\n", bars ? 1 : 0,
                 hold ? 1 : 0, hudOff ? 1 : 0);
}
// The hold and the bars off, as the game's camera exit does (transitionCameraDemoMode2).
inline void releaseHold(float barSecs) {
    Cutscene& k = cut();
    if (k.bars)
        ::gamecore::setDemoBar(0.0f, barSecs);
    if (k.hold)
        ::gamecore::gameModeCls(1);
    k.bars = false;
    k.hold = false;
}
inline void modeLeave(float barSecs) {
    Cutscene& k = cut();
    if (!k.on)
        return;
    releaseHold(barSecs);
    ::gamecore::gameflowSetPauseEnable(1);
    k.on = false;
    std::fprintf(stderr, "[cutscene] mode left after %d frames (game mode %u, pause bracket %d)\n", k.modeFrames,
                 rd(cell::gamecore::__gameMode), ::pauseDisableCount());
}

inline void cameraToGame(float blend) {
    Cutscene& k = cut();
    if (k.cam == 0)
        return;
    if (blend > 0.0f && k.lastValid) {
        for (int i = 0; i < 3; ++i) {
            k.fromEye[i] = k.lastEye[i];
            k.fromDir[i] = k.lastDir[i];
        }
        k.fromFov = k.lastFov;
        k.blendSecs = blend;
        k.camFrame = 0;
        k.cam = 2;
        std::fprintf(stderr, "[cutscene] camera blending back to the game's over %.2f s\n", blend);
        return;
    }
    k.cam = 0;
    k.lastValid = false;
    k.lastFov = -1.0f;
    std::fprintf(stderr, "[cutscene] camera cut back to the game's\n");
}

// ------------------------------------------------ the death scene: the half of st_boss_dead a mod colossus can run

inline std::uint32_t stageIndexOfData(std::uint32_t rec) {
    const std::uint32_t sd = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_stageDataBase));
    const std::uint32_t root = sd == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ? 0u : sd;
    if (root == 0 || rec == 0)
        return 0xFFFFFFFFu;
    return (rec - rd(root + 16u)) / 20u;
}

struct DeathOpts {
    bool tentacles = true, breakdown = true, music = true;
    int tentacleFrames = 1800, breakdownFrames = 2400;
    bool blood = false, reward = false, shrine = false;
    float rewardHp = -1.0f, rewardGrip = -1.0f;  // negative: the bonuses of the row the story is up to
    int shrineRow = -1;  // the sheet row whose shrine scene plays; -1: the row the story is up to
    int sceneRow = -1;   // the sheet row whose scene (stage +0x94 and stream +0x9C) plays there; -1: shrineRow's
    int shrineFrames = 18000;
};

// The SH_BossStatusDEFAULT rows: their address and count.
inline std::uint32_t bossRows(int& count) {
    const std::uint32_t imp =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::g_bossStatusBase));
    const std::uint32_t base = imp != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ? imp : 0u;
    count = base != 0 ? static_cast<int>(rd(base + 0x0Cu)) : 0;
    return base != 0 ? rd(base + 0x10u) : 0u;
}
// The row the story is up to: the next living colossus's (bossStatSrhSheetAliveBoss), else the sheet's last.
inline std::uint32_t storyRow() {
    const std::uint32_t alive = static_cast<std::uint32_t>(::gamecore::bossStatSrhSheetAliveBoss());
    if (alive != 0)
        return alive;
    int n = 0;
    const std::uint32_t rows = bossRows(n);
    return rows != 0 && n > 0 ? rows + static_cast<std::uint32_t>(n - 1) * sizeof(::gamecore::BossStatus) : 0u;
}
inline int rowIndexOf(std::uint32_t row) {
    int n = 0;
    const std::uint32_t rows = bossRows(n);
    return rows != 0 && row >= rows ? static_cast<int>((row - rows) / sizeof(::gamecore::BossStatus)) : -1;
}

// The bytes storyHash covers, for the shrine's snapshot.
constexpr std::uint32_t kStoryBase = cell::gamecore::gamecoreBssBase + 0x3D0u, kStoryBytes = 0x8F8u;

struct ShrineReturn {
    std::uint32_t mem = 0;  // 0x20 of back-ref slots, then the row
    std::uint32_t row = 0;
    std::uint8_t story[kStoryBytes] = {};
    std::uint32_t deadBossWas = 0;
};
inline ShrineReturn& shrineReturn() {
    static ShrineReturn r;
    return r;
}

// A BossStatus row for st_jumphokoraflow (RETAIL 0x4011AA40) made from a sheet row: its shrine stage (+0x94), the
// player's and horse's places (+0x74..+0x90) and its two shrine sequences (+0x98, +0x9C) are kept; its flags (the
// next story flag +0x20 among them), its other references and the second shrine stage (+0xA0..+0xA7) are not.
// A packed back-ref finds its segment record `off` bytes before itself, so each kept reference gets a slot of its
// own below the copy, holding the same record.
inline std::uint32_t shrineRowFrom(std::uint32_t src) {
    ShrineReturn& r = shrineReturn();
    if (r.mem == 0)
        r.mem = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x20u + 0xF0u, 0x40));
    if (r.mem == 0 || src == 0)
        return 0;
    r.row = r.mem + 0x20u;
    std::memset(ps2ptr<std::uint8_t>(r.mem), 0, 0x20u + 0xF0u);
    std::memcpy(ps2ptr<std::uint8_t>(r.row), ps2ptr<const std::uint8_t>(src), sizeof(::gamecore::BossStatus));
    ::gamecore::BossStatus* const row = ps2ptr<::gamecore::BossStatus>(r.row);
    row->deadFlag = row->bootFlag = row->clearOnActivateFlag = 0;
    row->deadStage = 0;
    row->gameObjRef = 0;
    for (std::uint32_t off : {0x10u, 0x24u, 0x28u, 0x2Cu, 0x30u, 0x34u, 0x3Cu, 0x40u, 0xA4u, 0xD4u, 0xE0u, 0xE4u})
        wr(r.row + off, 0u);
    std::memset(&row->hokoraProgressLimit, 0, 4);
    std::uint32_t slot = r.mem;
    for (std::uint32_t off :
         {offsetof(::gamecore::BossStatus, hokoraMusic), offsetof(::gamecore::BossStatus, hokoraStageBgm)}) {
        const std::uint32_t w = rd(src + off);
        const std::uint32_t back = w & ::kernel::ps2mem::kBackRefOffsetMask;
        if (back == 0) {
            wr(r.row + off, 0u);
            continue;
        }
        wr(slot, rd(src + off - back));
        wr(r.row + off, (w & ~::kernel::ps2mem::kBackRefOffsetMask) | (r.row + off - slot));
        slot += 4u;
    }
    return r.row;
}

// Another sheet row's scene on the copied row: its shrine stage (+0x94: st_jumphokoraflow loads it and plays its demo,
// the cuts, their LWS cameras and caption tables) and the stream timed to it (+0x9C), through the copy's fourth slot.
// False when that row names no stage.
inline bool shrineSceneFrom(std::uint32_t row, std::uint32_t src) {
    ShrineReturn& r = shrineReturn();
    const std::uint32_t stage = rd(src + offsetof(::gamecore::BossStatus, hokoraStage));
    if (row == 0 || src == 0 || stage == 0 || stage == 0xFFFFFFFFu)
        return false;
    wr(row + offsetof(::gamecore::BossStatus, hokoraStage), stage);
    const std::uint32_t off = offsetof(::gamecore::BossStatus, hokoraStageBgm);
    const std::uint32_t w = rd(src + off);
    const std::uint32_t back = w & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t slot = r.mem + 0x0Cu;
    if (back == 0) {
        wr(row + off, 0u);
        return true;
    }
    wr(slot, rd(src + off - back));
    wr(row + off, (w & ~::kernel::ps2mem::kBackRefOffsetMask) | (row + off - slot));
    return true;
}

inline void storyRead(std::uint8_t* out) {
    std::memcpy(out, ps2ptr<const std::uint8_t>(kStoryBase), kStoryBytes);
}

inline void shrineApplyVoice(std::uint32_t row, std::uint32_t slotAt);  // mod_shrine_backend.h
inline void shrineSceneBegin();
inline void shrineSceneEnd();
inline void shrineCameraBegin();

// st_boss_dead's way to the shrine (0x40195694..0x401956E0) for a mod colossus: every colossus despawned (the shrine
// reloads the world around the player), the dead-boss cell pointed at a row made by shrineRowFrom (bossStatSetDeadBoss
// itself would clear that row's dead flag, a story flag), and ScrIntrDef_JUMP_HOKORA signalled; st_gameflow then runs
// its state 5, st_jumphokoraflow. The story bytes are kept to be put back after.
template <class Stage> inline bool shrineSignal(const DeathOpts& o, Stage& stage) {
    namespace xi = ::kernel::xff_import;
    for (Slot& x : host().slots)
        if (x.state == State::Ready)
            doDespawn(x);
    int n = 0;
    const std::uint32_t rows = bossRows(n);
    const std::uint32_t src =
        o.shrineRow >= 0 ? (rows != 0 && o.shrineRow < n
                                ? rows + static_cast<std::uint32_t>(o.shrineRow) * sizeof(::gamecore::BossStatus)
                                : 0u)
                         : storyRow();
    const std::uint32_t row = shrineRowFrom(src);
    if (row == 0) {
        stage("no shrine: no row " + std::to_string(o.shrineRow) + " in the sheet");
        return false;
    }
    if (o.sceneRow >= 0) {
        const std::uint32_t scene = rows != 0 && o.sceneRow < n
                                        ? rows + static_cast<std::uint32_t>(o.sceneRow) * sizeof(::gamecore::BossStatus)
                                        : 0u;
        if (!shrineSceneFrom(row, scene))
            stage("no scene of row " + std::to_string(o.sceneRow) + " (it names no shrine stage): row " +
                  std::to_string(rowIndexOf(src)) + "'s own plays");
        else
            stage("the scene of row " + std::to_string(o.sceneRow) + " (stage " +
                  std::to_string(rd(row + offsetof(::gamecore::BossStatus, hokoraStage))) + ") in place of row " +
                  std::to_string(rowIndexOf(src)) + "'s");
    }
    ShrineReturn& r = shrineReturn();
    storyRead(r.story);
    r.deadBossWas = rd(cell::gamecore::deadBoss);
    shrineApplyVoice(row, r.mem + 8u);
    wr(cell::gamecore::deadBoss, row);
    const ::gamecore::BossStatus* const b = ps2ptr<const ::gamecore::BossStatus>(row);
    char t[240];
    std::snprintf(
        t, sizeof t,
        "shrine: colossi despawned; row %d's shrine scene (stage %u), its places for Wander (%.1f, %.1f, %.1f) "
        "and the horse (%.1f, %.1f, %.1f); ScrIntrDef_JUMP_HOKORA signalled",
        rowIndexOf(src), b->hokoraStage, *ps2ptr<const float>(row + 0x74u), *ps2ptr<const float>(row + 0x78u),
        *ps2ptr<const float>(row + 0x7Cu), *ps2ptr<const float>(row + 0x84u), *ps2ptr<const float>(row + 0x88u),
        *ps2ptr<const float>(row + 0x8Cu));
    shrineSceneBegin();
    ::manager::scriptIntrSignal(xi::rd32(xi::resolveImport("ScrIntrDef_JUMP_HOKORA")));
    stage(t);
    return true;
}

// Waits out st_gameflow's shrine jump: state 5, st_jumphokoraflow's stage loaded (jumphokoraFlag bit 0) and its
// scene over (bit 1), then the play loop's head (0x401173E4), which releases the small creatures' manager. Then the
// dead-boss cell and every story byte the jump changed go back, game flags 626..632 excepted (the game moves those
// itself, and a save leaves them out).
template <class Stage, class Wait> inline void shrineWait(const DeathOpts& o, Stage& stage, Wait& wait1) {
    ShrineReturn& r = shrineReturn();
    int phase = 0, t = 0;
    for (; phase < 5 && t < o.shrineFrames; ++t) {
        const std::uint32_t jf = rd(cell::gamecore::jumphokoraFlag);
        const std::uint32_t lock = rd(cell::gamecore::smallManagerSystemLock);
        if (phase == 0 && ::gameflowState() == 5) {
            stage("shrine: st_gameflow took the jump (state 5), lock " + std::to_string(lock));
            phase = 1;
        } else if (phase == 1 && (jf & 1u) != 0) {
            stage("shrine: stage " + std::to_string(rd(cell::gamecore::jumpHokoraDemoInfo)) +
                  " loaded, fading in (jumphokoraFlag bit 0)");
            shrineCameraBegin();
            phase = 2;
        } else if (phase == 2 && (jf & 2u) != 0) {
            stage("shrine: its scene ended (jumphokoraFlag bit 1)");
            shrineSceneEnd();
            phase = 3;
        } else if (phase >= 1 && phase <= 3 && lock == 0) {
            stage("shrine: back at st_gameflow's play loop, small creatures' manager released (lock 0)");
            phase = 4;
        } else if (phase == 4 && (rd(cell::gamecore::__gameMode) & 1u) == 0) {
            float p[3] = {0, 0, 0};
            posOf(playerObj(), p);
            char b[160];
            std::snprintf(b, sizeof b, "shrine: in control, game mode %u, Wander at (%.1f, %.1f, %.1f)",
                          rd(cell::gamecore::__gameMode), p[0], p[1], p[2]);
            stage(b);
            phase = 5;
        }
        wait1();
    }
    shrineSceneEnd();
    if (phase < 5) {
        // The jump is still running: what it has changed is left to it.
        stage("shrine: timed out at phase " + std::to_string(phase) + "; the story bytes are left as they are");
        return;
    }
    for (int i = 0; i < 60; ++i)
        wait1();
    wr(cell::gamecore::deadBoss, r.deadBossWas);
    std::uint8_t* const now = ps2ptr<std::uint8_t>(kStoryBase);
    int changed = 0;
    for (std::uint32_t i = 0; i < kStoryBytes; ++i) {
        std::uint8_t keep = 0;
        if (i == 0x4Eu)
            keep = 0xFCu;
        else if (i == 0x4Fu)
            keep = 0x01u;
        const std::uint8_t was = static_cast<std::uint8_t>((r.story[i] & ~keep) | (now[i] & keep));
        if (now[i] == was)
            continue;
        if (changed < 24)
            std::fprintf(stderr, "[cutscene] death: shrine: story byte +0x%03x (0x%08x) 0x%02x put back to 0x%02x\n", i,
                         kStoryBase + i, now[i], was);
        now[i] = was;
        ++changed;
    }
    stage("shrine: dead-boss cell back, " + std::to_string(changed) + " story byte(s) put back");
}

inline void deathScene(int handle, DeathOpts o) {
    namespace xi = ::kernel::xff_import;
    Cutscene& k = cut();
    CutDeath& d = k.death;
    const std::int32_t start = d.frames;
    auto stage = [&](const std::string& st) {
        d.stage = st;
        std::fprintf(stderr, "[cutscene] death: %s (frame %d)\n", st.c_str(), d.frames - start);
    };
    auto wait1 = [&]() {
        ::gamecore::scrRun();
        ++d.frames;
    };
    const Slot* const s = slotOf(handle);
    const std::uint32_t obj = s != nullptr && s->state == State::Ready ? s->obj : 0u;

    // st_boss_dead's bracket (0x401951E0): alerts and the boss-eye camera off, the small creatures' manager locked
    // (0x40195244), pause off; the kill cleared playerEnableDeath and the end sets it.
    xi::wr32(cell::gamecore::gameflowAlertDisable, 1u);
    ::gamecore::gameflowBossEyeCameraDisable(1);
    ::gamecore::setSmallManagerSystemLock(1);
    ::gamecore::gameflowSetPauseEnable(0);
    *ps2ptr<std::int32_t>(cell::gamecore::playerEnableDeath) = 0;
    stage("small creatures' manager locked (" + std::to_string(rd(cell::gamecore::smallManagerSystemLock)) + ")");

    // The black blood: st_boss_dead's effect_death (0x40195438) on this colossus. It takes the wound from the blood
    // effect's geometry pointer, marks the nearest skinned vertex within 50 for the death mask the model's bit-17
    // surfaces draw (setBossDeathEffect), and starts the active row's FS effect when that sheet is loaded.
    bool blood = false;
    if (o.blood && obj != 0) {
        alignas(16) float w[4] = {0, 0, 0, 0};
        ::manager::GetGeometryPointerPosition(w,
                                              ps2ptr<::manager::GeometryPointer>(cell::gamecore::bloodGeometryPointer));
        const int before = ::manager::getNowBossEffect();
        ::gamecore::effect_death(obj);
        const int after = ::manager::getNowBossEffect();
        blood = (after & 1) != 0;
        // What effect_death could use: the model's layouts that carry the death-mask bit (17) its vertex search
        // walks, and whether the FS effect's sheet reference (the active row's +0x40) resolves.
        int layouts = 0, masked = 0;
        ::manager::LayoutClass* const lc = lcOf(obj);
        const std::uint32_t disp = lc != nullptr ? lc->dispBlock.addr : 0u;
        const std::uint32_t model = disp != 0 ? ps2ptr<const ::manager::DispModelClass>(disp)->model.addr : 0u;
        const std::uint32_t vtx = model != 0 ? rd(model + 0x20u) : 0u;
        if (vtx != 0)
            for (std::uint32_t ent = rd(vtx + 0x60u); ent != 0 && rd(ent) != 0 && layouts < 4096; ent += 0x20u) {
                const std::uint32_t layout = rd(vtx + 0x50u) + ((rd(ent + 8u) * 9u) << 5);
                ++layouts;
                masked += ((*ps2ptr<const std::uint64_t>(layout + 0x18u) >> 17) & 1u) != 0 ? 1 : 0;
            }
        const std::uint32_t active = static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss());
        const std::uint32_t ref = active != 0 ? rd(active + offsetof(::gamecore::BossStatus, deathEffectSheet)) : 0u;
        // fsEffectCreateSetScriptSheetSeg's resolution (0x4020DA60) of the story row's sheet, for comparison.
        const std::uint32_t srow = storyRow();
        const std::uint32_t sref = srow != 0 ? srow + offsetof(::gamecore::BossStatus, deathEffectSheet) : 0u;
        const std::uint32_t sw = sref != 0 ? rd(sref) : 0u;
        const std::uint32_t seg = (sw & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                      ? rd(sref - (sw & ::kernel::ps2mem::kBackRefOffsetMask))
                                      : 0u;
        const std::uint32_t group =
            seg != 0 && seg != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol)
                ? rd(seg + 16u) + ((sw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                      rd(rd(seg + 8u) + 12u)
                : 0u;
        char b[400];
        std::snprintf(b, sizeof b,
                      "black blood: wound (%.2f, %.2f, %.2f), death effect flags %d -> %d, %s; the model's skinned "
                      "layouts %d, with the death-mask bit %d; the active row's FS sheet reference %08x; row %d's "
                      "resolves to segment %08x group %08x",
                      w[0], w[1], w[2], before, after, blood ? "a vertex taken" : "no vertex within 50 of the wound",
                      layouts, masked, ref, rowIndexOf(srow), seg, group);
        stage(b);
    }
    // The game reaches what follows once its death camera has let game mode bit 0 go (0x40195464): the player moves
    // again, as one can run from the tendrils.
    releaseHold(2.0f);
    void* const cameraman = ::gamecore::get_main_cameraman();
    ::set_post_boss_dead_playable_flag_camera_etc_condition(cameraman, 1);
    stage("begun: player released, the camera's post-death condition on");

    int bgm = 0;
    if (o.music) {
        const std::uint32_t imp = xi::resolveImport("AdpcmSeq_P_DOWN");
        const std::uint32_t seq = imp != 0 ? xi::rd32(imp) : 0u;
        for (int t = 0; seq != 0 && t < 300 && (bgm = ::gamecore::bgmStandby(seq, 0, 0, 0)) == 0; ++t)
            wait1();
        stage(bgm != 0 ? "P_DOWN standing by" : "P_DOWN did not stand by");
    }
    if (o.tentacles && obj != 0) {
        ::gamecore::CreateDeathTentacle(obj);
        stage("tendrils created from the colossus");
        int t = 0;
        while (::gamecore::CheckDeathTentacle() != 0 && t++ < o.tentacleFrames)
            wait1();
        d.tentaclesReached = t <= o.tentacleFrames;
        stage(d.tentaclesReached ? "tendrils reached the player" : "tendrils timed out");
    }
    if (bgm != 0 && ::gamecore::bgmChkStandbyComplete(ps2ptr<int>(static_cast<std::uint32_t>(bgm))) != 0) {
        ::gamecore::bgmPlay(100.0f, ps2ptr<char>(static_cast<std::uint32_t>(bgm)));
        stage("P_DOWN playing");
    }
    xi::wr32(cell::gamecore::bossDemoPlayerBreakDownState, 0u);
    ::gamecore::SetPlayerStatusDispSw(1);

    // The reward, as st_boss_dead grants it (0x40195518..0x4019552C): never in a Time Attack, to every player.
    if (o.reward) {
        if (::gstatTimeAttackMode() != 0) {
            stage("no reward in a Time Attack or Reminiscence");
        } else {
            const std::uint32_t from = storyRow();
            const ::gamecore::BossStatus* const row = from != 0 ? ps2ptr<const ::gamecore::BossStatus>(from) : nullptr;
            const float hp = o.rewardHp >= 0.0f ? o.rewardHp : (row != nullptr ? row->playerMaxHpBonus : 0.0f);
            const float grip = o.rewardGrip >= 0.0f ? o.rewardGrip : (row != nullptr ? row->playerMaxGripBonus : 0.0f);
            const float hp0 = ::gamecore::_gameFWorkChk(0x0b), grip0 = ::gamecore::_gameFWorkChk(0x0c);
            ::gamecore::coopForEachPlayer([hp, grip](int) {
                ::gamecore::addPlayerMaxHp(hp);
                ::gamecore::addPlayerMaxGrip(grip);
            });
            char b[200];
            std::snprintf(b, sizeof b, "reward: max HP %.1f -> %.1f, max grip %.1f -> %.1f (+%.1f / +%.1f, %s)", hp0,
                          ::gamecore::_gameFWorkChk(0x0b), grip0, ::gamecore::_gameFWorkChk(0x0c), hp, grip,
                          o.rewardHp >= 0.0f || o.rewardGrip >= 0.0f
                              ? "the mod's"
                              : ("row " + std::to_string(rowIndexOf(from)) + "'s").c_str());
            stage(b);
        }
    }

    if (o.breakdown) {
        const std::uint32_t imp = xi::resolveImport("StageData_PLAYER_BATTLE_END_MOT");
        const std::uint32_t rec = imp != 0 ? xi::rd32(imp) : 0u;
        const std::uint32_t index = stageIndexOfData(rec);
        if (rec != 0 && ::gamecore::stagemanager_checkstageAlreadyLoadedByStageData(static_cast<int>(rec)) == 0 &&
            index != 0xFFFFFFFFu) {
            if (gcGetStageData(static_cast<int>(index)) != nullptr) {
                ::gamecore::mod_stage::take(static_cast<int>(index), ps2ptr<int>(block().status), wait1);
                d.endMotStage = static_cast<int>(index);
            }
            stage("PLAYER_BATTLE_END_MOT (stage " + std::to_string(index) + ") loaded by the scene");
        } else {
            stage(rec == 0 ? "no StageData_PLAYER_BATTLE_END_MOT" : "PLAYER_BATTLE_END_MOT already loaded");
        }
        const std::uint32_t ctrlImp = xi::resolveImport("ScriptCtrlDef_SCRPlayerBreakDown");
        const std::uint32_t ctrl = ctrlImp != 0 ? xi::rd32(ctrlImp) : 0u;
        int t = 0;
        while (ctrl != 0 && xi::rd32(cell::gamecore::bossDemoPlayerBreakDownState) == 0 && t++ < o.breakdownFrames) {
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(ps2ptr<std::uint8_t>(playerObj()),
                                                           static_cast<int>(xi::rd32(ctrl + 4u)));
            wait1();
        }
        d.breakdown = xi::rd32(cell::gamecore::bossDemoPlayerBreakDownState);
        stage(d.breakdown != 0 ? "Wander's collapse accepted (state 1)" : "Wander's collapse never accepted");
        ::set_post_boss_dead_playable_flag_camera_etc_condition(cameraman, 0);
        t = 0;
        while (d.breakdown != 0 && xi::rd32(cell::gamecore::bossDemoPlayerBreakDownState) != 2 &&
               t++ < o.breakdownFrames)
            wait1();
        d.breakdown = xi::rd32(cell::gamecore::bossDemoPlayerBreakDownState);
        stage(d.breakdown == 2 ? "Wander's collapse ended (state 2)" : "Wander's collapse did not end");
    } else {
        ::set_post_boss_dead_playable_flag_camera_etc_condition(cameraman, 0);
    }
    if (bgm != 0)
        ::gamecore::bgmStop(ps2ptr<void>(static_cast<std::uint32_t>(bgm)), nullptr, 2.0f);
    if (blood) {
        ::manager::endBossDeathEffect();
        stage("black blood ended (death effect flags " + std::to_string(::manager::getNowBossEffect()) + ")");
    }
    ::gamecore::SetPlayerStatusDispSw(0);
    *ps2ptr<std::int32_t>(cell::gamecore::playerEnableDeath) = 1;

    bool shrine = false;
    if (o.shrine) {
        if (::gstatTimeAttackMode() != 0)
            stage("no shrine in a Time Attack or Reminiscence");
        else
            shrine = shrineSignal(o, stage);
    }
    if (!shrine) {
        // The mod's own way back: the lock st_boss_dead set goes as st_gameflow's play loop would let it go
        // (0x401173E4).
        ::gamecore::setSmallManagerSystemLock(0);
        stage("small creatures' manager released (" + std::to_string(rd(cell::gamecore::smallManagerSystemLock)) + ")");
    }
    // st_boss_dead closes its bracket after the signal (0x401956F0..0x40195700); st_gameflow takes the jump later.
    xi::wr32(cell::gamecore::gameflowAlertDisable, 0u);
    ::gamecore::gameflowBossEyeCameraDisable(0);
    ::gamecore::gameflowSetPauseEnable(1);
    if (shrine)
        shrineWait(o, stage, wait1);
    d.running = false;
    d.done = true;
    stage("done");
}

// Each tick (the colossus module's events): the mode's frame count, and the end-motion stage released once the scene
// is over and its colossus is gone (the player's restore has re-made the player by then).
inline void cutsceneEvents() {
    Cutscene& k = cut();
    if (k.on)
        ++k.modeFrames;
    CutDeath& d = k.death;
    if (d.done && d.endMotStage >= 0 && !k.on) {
        const Slot* const s = slotOf(d.handle);
        if (s == nullptr || s->state == State::Gone || s->state == State::Failed) {
            const int index = d.endMotStage;
            d.endMotStage = -1;
            host().jobs.push_back([index]() {
                ::gamecore::mod_stage::release(index);
                std::fprintf(stderr, "[cutscene] death: PLAYER_BATTLE_END_MOT (stage %d) released\n", index);
            });
            startService();
        }
    }
    setCameraHook(k.cam != 0);
}

// A camera path's keys as cs_cam and sh_camera send them, read into `keys`; false with c.err set.
inline bool camKeysOf(ColossusCall& c, std::size_t first, std::vector<CamKey>& keys) {
    Cutscene& k = cut();
    // From num `first`: the ease, then per key: t, at and look as kind, handle, node, x, y, z, the field of view (-1 the game's), the
    // key's own ease (-1 none).
    const std::size_t per = 15;
    const std::size_t n = c.num.size() > first + 1 ? (c.num.size() - first - 1) / per : 0;
    if (n == 0) {
        c.err = "a camera path needs at least one key";
        return false;
    }
    keys.assign(n, CamKey{});
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t b = first + 1 + i * per;
        CamKey& key = keys[i];
        key.t = num(c, b);
        for (int w = 0; w < 2; ++w) {
            CamPoint& p = w == 0 ? key.at : key.look;
            const std::size_t q = b + 1 + static_cast<std::size_t>(w) * 6;
            p.kind = static_cast<int>(num(c, q));
            p.handle = static_cast<int>(num(c, q + 1));
            p.node = static_cast<int>(num(c, q + 2));
            for (int j = 0; j < 3; ++j)
                p.v[j] = num(c, q + 3 + static_cast<std::size_t>(j));
            if (p.kind == CamPoint::GameCamera) {
                // The game camera now: the last frame's game pose (or the scripted one being left).
                const float* eye = k.cam != 0 && k.lastValid ? k.lastEye : k.gameEye;
                const float* dir = k.cam != 0 && k.lastValid ? k.lastDir : k.gameDir;
                if (!k.gameValid && !(k.cam != 0 && k.lastValid)) {
                    const auto* cam =
                        reinterpret_cast<const ::manager::CameraObj*>(::gamecore::get_main_cameraman_camera_obj());
                    if (cam != nullptr) {
                        for (int j = 0; j < 3; ++j) {
                            k.gameEye[j] = cam->position[j];
                            k.gameDir[j] = cam->direction[j];
                        }
                        normalize3(k.gameDir);
                    }
                }
                for (int j = 0; j < 3; ++j)
                    p.v[j] = w == 0 ? eye[j] : eye[j] + dir[j] * 10.0f;
            }
            if (p.kind == CamPoint::Node || p.kind == CamPoint::Local) {
                const Slot* const s = slotOf(p.handle);
                if (s == nullptr || s->state != State::Ready) {
                    c.err = "no ready colossus " + std::to_string(p.handle);
                    return false;
                }
            }
        }
        key.fov = num(c, b + 13, -1.0f);
        key.ease = static_cast<int>(num(c, b + 14, -1.0f));
        if (i > 0 && key.t < keys[i - 1].t) {
            c.err = "camera keys must be in time order";
            return false;
        }
    }
    return true;
}

// ------------------------------------------------ the dispatch (ops "cs_*")

inline bool cutsceneOp(ColossusCall& c) {
    Cutscene& k = cut();
    const std::string& op = c.op;
    if (op == "cs_enter") {
        if (k.on) {
            c.err = "a cutscene is already in its mode";
            return false;
        }
        modeEnter(num(c, 0) != 0.0f, num(c, 1) != 0.0f, num(c, 2) != 0.0f, num(c, 3, 2.0f));
        return true;
    }
    if (op == "cs_leave") {
        // A path still up is cut; a blend back carries on after the mode.
        if (k.cam == 1)
            cameraToGame(0.0f);
        modeLeave(num(c, 0, 2.0f));
        return true;
    }
    if (op == "cs_abort") {
        if (k.skipping) {
            ::gamecore::ReleaseGame(1);
            ::gamecore::fadeIn(1.0f, 0, 0);
            k.skipping = false;
        }
        cameraToGame(0.0f);
        modeLeave(2.0f);
        std::fprintf(stderr, "[cutscene] aborted\n");
        return true;
    }
    if (op == "cs_state") {
        // on, camera mode, keys reached, death running, death done, breakdown state, skipping, frames in the mode
        for (double v : {k.on ? 1.0 : 0.0, static_cast<double>(k.cam), static_cast<double>(k.keysHit),
                         k.death.running ? 1.0 : 0.0, k.death.done ? 1.0 : 0.0, static_cast<double>(k.death.breakdown),
                         k.skipping ? 1.0 : 0.0, static_cast<double>(k.modeFrames)})
            c.out.push_back(v);
        c.outStr = k.death.stage;
        return true;
    }
    if (op == "cs_skip_pressed") {
        // scrDemoManagerFiber's test (0x40221270): start newly pressed on the pad manager, the game not paused.
        const bool pressed = ::gamecore::demoscrCheckDemoFinish(0) && gcGlobal()->pauseGame == 0;
        c.out.push_back(pressed ? 1 : 0);
        return true;
    }
    if (op == "cs_skip_begin") {
        // The fiber's skip: pause, the demo-end music closed, a 0.4 s fade out (the caller counts its 20 frames).
        k.skipping = true;
        ::gamecore::PauseGame(1);
        ::gamecore::bgmPlayerDemoEndTypeAllClose();
        ::gamecore::fadeOut(0x1.999998p-2f, 0, 0);
        std::fprintf(stderr, "[cutscene] skip: paused, fading out\n");
        return true;
    }
    if (op == "cs_fade_busy") {
        c.out.push_back(::fadeState() != 0 ? 1 : 0);
        return true;
    }
    if (op == "cs_skip_end") {
        ::gamecore::ReleaseGame(1);
        if (k.lwsSlot >= 0) {
            ::compel_end_lws_movie_mode_game_camera(::gamecore::get_main_cameraman());
            k.lwsSlot = -1;
        }
        cameraToGame(0.0f);
        ::gamecore::fadeIn(1.0f, 0, 0);
        k.skipping = false;
        std::fprintf(stderr, "[cutscene] skip: released, camera on the game's, fading in\n");
        return true;
    }
    if (op == "cs_cam") {
        std::vector<CamKey> keys;
        if (!camKeysOf(c, 0, keys))
            return false;
        k.keys = std::move(keys);
        k.ease = static_cast<int>(num(c, 0, 3.0f));
        k.camFrame = 0;
        k.keysHit = 0;
        k.cam = 1;
        setCameraHook(true);
        std::fprintf(stderr, "[cutscene] camera path: %zu key(s) over %.2f s\n", k.keys.size(), k.keys.back().t);
        return true;
    }
    if (op == "cs_cam_game") {
        cameraToGame(num(c, 0));
        return true;
    }
    if (op == "cs_lws") {
        const std::uint32_t rec = lwsRecord(c.str);
        if (rec == 0) {
            c.err = "no SCameraLwsAnimationParam_" + c.str + " is loaded";
            return false;
        }
        std::uint32_t geo = static_cast<std::uint32_t>(cell::manager::InitialGeometryPointer);
        if (c.handle != 0) {
            const Slot* const s = slotOf(c.handle);
            ::manager::LayoutClass* const lc = s != nullptr && s->state == State::Ready ? lcOf(s->obj) : nullptr;
            if (lc == nullptr) {
                c.err = "no ready colossus " + std::to_string(c.handle);
                return false;
            }
            geo = addrOf(&lc->geometryPointer);
        }
        cameraToGame(0.0f);
        k.lwsRec = rec;
        k.lwsSlot = ::manager::boot_camera_lws_animation(0.0f, static_cast<std::int32_t>(rec),
                                                         static_cast<std::int32_t>(geo), 0, 0, 0);
        std::fprintf(stderr, "[cutscene] LWS camera %s booted in slot %d, relative to %s\n", c.str.c_str(), k.lwsSlot,
                     c.handle != 0 ? ("colossus " + std::to_string(c.handle)).c_str() : "the world");
        c.out.push_back(k.lwsSlot);
        return true;
    }
    if (op == "cs_lws_playing") {
        bool playing = false;
        if (k.lwsSlot >= 0 && k.lwsSlot < 10) {
            const ::manager::CameraLwsSlot& sl = ::cameraLwsSlots()[k.lwsSlot];
            playing = sl.paramID == static_cast<std::int32_t>(k.lwsRec) && sl.animationEnded == 0;
        }
        if (!playing)
            k.lwsSlot = -1;
        c.out.push_back(playing ? 1 : 0);
        return true;
    }
    if (op == "cs_player_ctrl") {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport(("ScriptCtrlDef_" + c.str).c_str());
        const std::uint32_t ctrl = imp != 0 ? rd(imp) : 0u;
        if (ctrl == 0) {
            c.err = "no ScriptCtrlDef_" + c.str + " is loaded";
            return false;
        }
        ::manager::CharaCtrlSetOutsideScriptCtrlStatus(ps2ptr<std::uint8_t>(playerObj()),
                                                       static_cast<int>(rd(ctrl + 4u)));
        return true;
    }
    if (op == "cs_death") {
        if (k.death.running) {
            c.err = "a death scene is already running";
            return false;
        }
        const Slot* const s = slotOf(c.handle);
        if (s == nullptr || s->state != State::Ready || s->obj == 0) {
            c.err = "no ready colossus " + std::to_string(c.handle);
            return false;
        }
        DeathOpts o;
        o.tentacles = num(c, 0, 1.0f) != 0.0f;
        o.breakdown = num(c, 1, 1.0f) != 0.0f;
        o.music = num(c, 2, 1.0f) != 0.0f;
        o.tentacleFrames = static_cast<int>(num(c, 3, 30.0f) * 60.0f);
        o.breakdownFrames = static_cast<int>(num(c, 4, 40.0f) * 60.0f);
        o.blood = num(c, 5) != 0.0f;
        o.reward = num(c, 6) != 0.0f;
        o.rewardHp = num(c, 7, -1.0f);
        o.rewardGrip = num(c, 8, -1.0f);
        o.shrine = num(c, 9) != 0.0f;
        o.shrineRow = static_cast<int>(num(c, 10, -1.0f));
        o.shrineFrames = static_cast<int>(num(c, 11, 300.0f) * 60.0f);
        o.sceneRow = static_cast<int>(num(c, 12, -1.0f));
        const int handle = c.handle;
        k.death = CutDeath{};
        k.death.running = true;
        k.death.handle = handle;
        k.death.stage = "queued";
        host().jobs.push_back([handle, o]() { deathScene(handle, o); });
        startService();
        return true;
    }
    c.err = "no operation named " + op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore

#include "mod_shrine_backend.h"
