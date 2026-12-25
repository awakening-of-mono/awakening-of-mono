#pragma once
// The game side of the Lua `ambient` table,
// in main.cpp's unity build, after mod_colossus_backend.h (whose helpers it uses). An area's look is its world-layout
// chip record: the fog st_stageboundary eases to on a chip change (SeemlessInitFogTargetParamWorldLayout, 120
// frames) and the three distant lights and ambient it sets at once (setLightParam). A mod's look goes through the
// same two places: its fog fields are written into the fog target block each frame before foginterp eases the
// current block to it (the game's own ease, its timer set to the blend), and its light is a chip record of the
// host's own handed to setLightParam, stepped over the blend. A chip change while a mod's light holds is taken as
// the new base under it. No ported body changes.
#include <algorithm>
#include "../../manager/lighting/world_layout_struct.h"
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_ambient_lua_backend.h"
#include "../../kernel/platform/mod_water_lua_backend.h"

namespace gamecore {
namespace mod_water {
// mod_water_backend.h, later in the unity build: the highest mod body over (x, z) whose surface is above y.
inline const ::kernel::platform::WaterBody* bodyOver(float x, float z, float y);
}  // namespace mod_water
namespace mod_sky {
// mod_sky_backend.h, later in the unity build: the look's sky and lightning, and the weather table's calls.
inline void lookChanged(const ::kernel::platform::AmbientLook& k);
inline bool dispatch(::kernel::platform::AmbientCall& c);
inline void forget(const std::string& owner);
}  // namespace mod_sky
namespace mod_sound {
// mod_sound_backend.h, later in the unity build: the look's music, fight music and ambient sound, and the music table.
inline void lookChanged(const ::kernel::platform::AmbientLook& k, float blend);
inline bool check(const ::kernel::platform::AmbientLook& k, std::string& err);
inline bool dispatch(::kernel::platform::AmbientCall& c);
inline void forget(const std::string& owner);
}  // namespace mod_sound
namespace mod_ambient {

using ::kernel::platform::AmbientCall;
using ::kernel::platform::AmbientLook;
using ::kernel::platform::AmbientZone;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;

constexpr std::uint32_t kChipStride = 0x9C;
constexpr std::uint32_t kChipFog = 0x20;  // near, far, near rate, far rate (floats), offset, r, g, b (bytes)

// One look a mod asked for: a game area's set to start from, then its own fields on top.
struct Layer {
    bool on = false;
    std::string owner, name, use;
    AmbientLook look;
    AmbientZone zone;
    float blend = 1;
    int version = 0;
};

// The light as setLightParam takes it: the world-layout record's light half.
struct Light {
    float spec = 0;
    std::int32_t on[3] = {0, 0, 0};
    float col[3][3] = {};
    float hpb[3][3] = {};
    std::int32_t ambOn = 0;
    float amb[3] = {0, 0, 0};
};

struct Ambient {
    Layer set;
    std::vector<Layer> zones;
    std::vector<Layer> waters;  // a water body's look under its surface, by the body's owner and name
    int versions = 0;
    std::string activeKey;  // "" the game's own, "set#v", "zone:<owner>/<name>#v"
    std::string zoneName;   // the zone the player stands in
    float resetBlend = 1;
    AmbientLook applied;  // the look in force, `use` resolved
    bool fogOwned = false;
    int pendingTimer = -1;
    // the light
    bool lightOwned = false, lightReleasing = false;
    Light base;  // the game's: read when the mod's light takes over, then each chip change's
    Light from, target;
    int lightStep = 0, lightSteps = 0;
    std::uint32_t rec = 0;  // the host's chip record, in game memory
    bool hooked = false;
    int frame = 0;
};
inline Ambient& amb() {
    static Ambient a;
    return a;
}
inline bool diag() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_AMBIENT");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}

inline int framesOf(double seconds) {
    return static_cast<int>(std::floor(seconds * 60.0 + 0.5));
}

// ------------------------------------------------ the game's sets

inline std::uint32_t chipSheet() {
    const std::uint32_t h = static_cast<std::uint32_t>(::gamecore::GetWorldLayoutSheetSegHeader());
    return h != 0 && ::kernel::ps2mem::isMapped(h, sizeof(::kernel::SheetHeader)) ? h : 0;
}
inline int chipCount() {
    const std::uint32_t h = chipSheet();
    return h != 0 ? static_cast<int>(ps2ptr<::kernel::SheetHeader>(h)->count) : 0;
}
inline std::uint32_t chipRecord(int area) {
    const std::uint32_t h = chipSheet();
    if (h == 0 || area < 0 || area >= chipCount())
        return 0;
    const std::uint32_t r = ps2ptr<::kernel::SheetHeader>(h)->dataAdrs + static_cast<std::uint32_t>(area) * kChipStride;
    return ::kernel::ps2mem::isMapped(r, kChipStride) ? r : 0;
}
// The chip st_stageboundary last took for the camera (the game's own area).
inline int currentArea() {
    return ps2ptr<::gamecore::StageContext>(cell::gamecore::stageBoundaryPlayerCtx)->chipIndex;
}

inline Light lightOfRecord(const ::manager::WorldLayout* w) {
    Light l;
    l.spec = w->specularity;
    const std::int32_t on[3] = {w->lightSrc0Enable, w->lightSrc1Enable, w->lightSrc2Enable};
    const float* col[3] = {w->lightSrc0Col, w->lightSrc1Col, w->lightSrc2Col};
    const float* hpb[3] = {w->lightSrc0Hpb, w->lightSrc1Hpb, w->lightSrc2Hpb};
    for (int i = 0; i < 3; ++i) {
        l.on[i] = on[i];
        for (int k = 0; k < 3; ++k) {
            l.col[i][k] = col[i][k];
            l.hpb[i][k] = hpb[i][k];
        }
    }
    l.ambOn = w->ambientEnable;
    l.amb[0] = w->ambientColorR;
    l.amb[1] = w->ambientColorG;
    l.amb[2] = w->ambientColorB;
    return l;
}
inline void lightToRecord(const Light& l, ::manager::WorldLayout* w) {
    w->specularity = l.spec;
    std::int32_t* on[3] = {&w->lightSrc0Enable, &w->lightSrc1Enable, &w->lightSrc2Enable};
    float* col[3] = {w->lightSrc0Col, w->lightSrc1Col, w->lightSrc2Col};
    float* hpb[3] = {w->lightSrc0Hpb, w->lightSrc1Hpb, w->lightSrc2Hpb};
    for (int i = 0; i < 3; ++i) {
        *on[i] = l.on[i];
        for (int k = 0; k < 3; ++k) {
            col[i][k] = l.col[i][k];
            hpb[i][k] = l.hpb[i][k];
        }
    }
    w->ambientEnable = l.ambOn;
    w->ambientColorR = l.amb[0];
    w->ambientColorG = l.amb[1];
    w->ambientColorB = l.amb[2];
}
// The light setLightParam last wrote: its source cells.
inline Light lightNow() {
    Light l;
    l.spec = *ps2ptr<float>(cell::manager::specularity);
    const std::int32_t* en = ps2ptr<std::int32_t>(cell::manager::lightSrcEnable);
    const std::uint32_t col[3] = {cell::manager::lightSrcCol0, cell::manager::lightSrcCol1,
                                  cell::manager::lightSrcCol2};
    const std::uint32_t hpb[3] = {cell::manager::lightSrcHpb0, cell::manager::lightSrcHpb1,
                                  cell::manager::lightSrcHpb2};
    for (int i = 0; i < 3; ++i) {
        l.on[i] = en[i];
        for (int k = 0; k < 3; ++k) {
            l.col[i][k] = ps2ptr<float>(col[i])[k];
            l.hpb[i][k] = ps2ptr<float>(hpb[i])[k];
        }
    }
    l.ambOn = en[3];
    l.amb[0] = *ps2ptr<float>(cell::manager::ambientColorR);
    l.amb[1] = *ps2ptr<float>(cell::manager::ambientColorG);
    l.amb[2] = *ps2ptr<float>(cell::manager::ambientColorB);
    return l;
}

// A set's look, every field: the chip record of `area`.
inline bool lookOfArea(int area, AmbientLook& k) {
    const std::uint32_t r = chipRecord(area);
    if (r == 0)
        return false;
    const float* f = &ps2ptr<const ::manager::WorldLayout>(r)->fogNearDist;
    const std::uint8_t* b = &ps2ptr<const ::manager::WorldLayout>(r)->fogOffset;
    k.fogNear = f[0];
    k.fogFar = f[1];
    k.fogNearRate = f[2];
    k.fogFarRate = f[3];
    k.fogOffset = b[0];
    k.fogColor[0] = b[1];
    k.fogColor[1] = b[2];
    k.fogColor[2] = b[3];
    k.fogMask = AmbientLook::kFogColor | AmbientLook::kFogNear | AmbientLook::kFogFar | AmbientLook::kFogNearRate |
                AmbientLook::kFogFarRate | AmbientLook::kFogOffset;
    const Light l = lightOfRecord(ps2ptr<const ::manager::WorldLayout>(r));
    for (int i = 0; i < 3; ++i) {
        k.on[i] = l.on[i];
        for (int c = 0; c < 3; ++c) {
            k.color[i][c] = l.col[i][c];
            k.dir[i][c] = l.hpb[i][c];
        }
        k.lightMask |= AmbientLook::lightColor(i) | AmbientLook::lightDir(i) | AmbientLook::lightOn(i);
    }
    for (int c = 0; c < 3; ++c)
        k.ambient[c] = l.amb[c];
    k.ambientOn = l.ambOn;
    k.specularity = l.spec;
    k.lightMask |= AmbientLook::kAmbient | AmbientLook::kAmbientOn | AmbientLook::kSpecularity;
    return true;
}

// -1 with err set when `use` names no area; -2 for "here".
inline int areaOfName(const std::string& use, std::string& err) {
    std::string s;
    for (char ch : use)
        s += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (s == "here")
        return -2;
    if (!s.empty() && std::all_of(s.begin(), s.end(), [](char ch) { return ch >= '0' && ch <= '9'; }) &&
        s.size() <= 3) {
        const int a = std::atoi(s.c_str());
        if (a < 100)
            return a;
    }
    if (s.size() == 2 && s[0] >= 'a' && s[0] <= 'j' && s[1] >= '0' && s[1] <= '9')
        return (s[1] - '0') * 10 + (s[0] - 'a');
    for (const ::kernel::platform::AmbientNamedSet& n : ::kernel::platform::kAmbientNamedSets)
        if (s == n.name)
            return n.area;
    err =
        "no game area's set is named \"" + use +
        "\": a square A0 to J9, an area number 0 to 99, a colossus's name (such as \"avion\"), \"underwater\", \"shrine\" or "
        "\"here\"";
    return -1;
}

// A colossus's name: the look the game draws at its fight (kAmbientColossusLooks), every field.
inline bool lookOfColossus(const std::string& use, AmbientLook& k) {
    std::string s;
    for (char ch : use)
        s += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (const ::kernel::platform::AmbientColossusLook& c : ::kernel::platform::kAmbientColossusLooks) {
        if (s != c.name)
            continue;
        std::copy(c.fogColor, c.fogColor + 3, k.fogColor);
        k.fogNear = c.fogNear;
        k.fogFar = c.fogFar;
        k.fogNearRate = c.fogNearRate;
        k.fogFarRate = c.fogFarRate;
        k.fogOffset = c.fogOffset;
        k.fogMask = AmbientLook::kFogColor | AmbientLook::kFogNear | AmbientLook::kFogFar | AmbientLook::kFogNearRate |
                    AmbientLook::kFogFarRate | AmbientLook::kFogOffset;
        namespace kp = ::kernel::platform;
        std::copy(kp::kAmbientColossusAmbient, kp::kAmbientColossusAmbient + 3, k.ambient);
        k.ambientOn = 1;
        k.lightMask = AmbientLook::kAmbient | AmbientLook::kAmbientOn;
        for (int i = 0; i < 3; ++i) {
            std::copy(kp::kAmbientColossusLightColor[i], kp::kAmbientColossusLightColor[i] + 3, k.color[i]);
            std::copy(kp::kAmbientColossusLightDir[i], kp::kAmbientColossusLightDir[i] + 3, k.dir[i]);
            k.on[i] = 1;
            k.lightMask |= AmbientLook::lightColor(i) | AmbientLook::lightDir(i) | AmbientLook::lightOn(i);
        }
        return true;
    }
    return false;
}

// The look in force for a layer: its `use` set, then its own fields on top.
inline AmbientLook resolve(const Layer& l) {
    AmbientLook k;
    if (!l.use.empty() && !lookOfColossus(l.use, k)) {
        std::string err;
        int area = areaOfName(l.use, err);
        if (area == -2)
            area = currentArea();
        if (area >= 0 && !lookOfArea(area, k))
            std::fprintf(stderr, "[ambient] the set of area %d is not loaded; %s goes without it\n", area,
                         l.name.empty() ? "the look" : l.name.c_str());
    }
    const AmbientLook& o = l.look;
    if (o.fogMask & AmbientLook::kFogColor)
        std::copy(o.fogColor, o.fogColor + 3, k.fogColor);
    if (o.fogMask & AmbientLook::kFogNear)
        k.fogNear = o.fogNear;
    if (o.fogMask & AmbientLook::kFogFar)
        k.fogFar = o.fogFar;
    if (o.fogMask & AmbientLook::kFogNearRate)
        k.fogNearRate = o.fogNearRate;
    if (o.fogMask & AmbientLook::kFogFarRate)
        k.fogFarRate = o.fogFarRate;
    if (o.fogMask & AmbientLook::kFogOffset)
        k.fogOffset = o.fogOffset;
    k.fogMask |= o.fogMask;
    if (o.lightMask & AmbientLook::kAmbient)
        std::copy(o.ambient, o.ambient + 3, k.ambient);
    if (o.lightMask & AmbientLook::kAmbientOn)
        k.ambientOn = o.ambientOn;
    if (o.lightMask & AmbientLook::kSpecularity)
        k.specularity = o.specularity;
    for (int i = 0; i < 3; ++i) {
        if (o.lightMask & AmbientLook::lightColor(i))
            std::copy(o.color[i], o.color[i] + 3, k.color[i]);
        if (o.lightMask & AmbientLook::lightDir(i))
            std::copy(o.dir[i], o.dir[i] + 3, k.dir[i]);
        if (o.lightMask & AmbientLook::lightOn(i))
            k.on[i] = o.on[i];
    }
    k.lightMask |= o.lightMask;
    if (o.skyMask & AmbientLook::kSky) {
        k.sky = o.sky;
        k.skyObject = o.skyObject;
        k.skyPart = o.skyPart;
        k.skyMod = o.skyMod;
        k.skyGroup = o.skyGroup;
        k.skyIndex = o.skyIndex;
        k.skyScale = o.skyScale;
    }
    if (o.skyMask & AmbientLook::kRain)
        k.rain = o.rain;
    if (o.skyMask & AmbientLook::kLightning)
        k.lightning = o.lightning;
    k.skyMask |= o.skyMask;
    k.music = o.music;
    k.fightMusic = o.fightMusic;
    k.sound = o.sound;
    k.musicVolume = o.musicVolume;
    k.soundVolume = o.soundVolume;
    k.soundMask = o.soundMask;
    return k;
}

// The base light with the look's light fields on top.
inline Light compose(const Light& base, const AmbientLook& k) {
    Light l = base;
    if (k.lightMask & AmbientLook::kAmbient)
        std::copy(k.ambient, k.ambient + 3, l.amb);
    if (k.lightMask & AmbientLook::kAmbientOn)
        l.ambOn = k.ambientOn;
    if (k.lightMask & AmbientLook::kSpecularity)
        l.spec = k.specularity;
    for (int i = 0; i < 3; ++i) {
        if (k.lightMask & AmbientLook::lightColor(i))
            std::copy(k.color[i], k.color[i] + 3, l.col[i]);
        if (k.lightMask & AmbientLook::lightDir(i))
            std::copy(k.dir[i], k.dir[i] + 3, l.hpb[i]);
        if (k.lightMask & AmbientLook::lightOn(i))
            l.on[i] = k.on[i];
    }
    return l;
}

inline float lerpAngle(float a, float b, float t) {
    float d = std::fmod(b - a, 360.0f);
    if (d > 180.0f)
        d -= 360.0f;
    else if (d < -180.0f)
        d += 360.0f;
    return a + d * t;
}
inline Light lerp(const Light& a, const Light& b, float t) {
    Light l = b;
    l.spec = a.spec + (b.spec - a.spec) * t;
    for (int k = 0; k < 3; ++k)
        l.amb[k] = a.amb[k] + (b.amb[k] - a.amb[k]) * t;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) {
            l.col[i][k] = a.col[i][k] + (b.col[i][k] - a.col[i][k]) * t;
            l.hpb[i][k] = lerpAngle(a.hpb[i][k], b.hpb[i][k], t);
        }
    return l;
}

inline std::uint32_t record() {
    Ambient& a = amb();
    if (a.rec == 0) {
        a.rec = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(kChipStride + 4, 0x40));
        std::memset(ps2ptr<std::uint8_t>(a.rec), 0, kChipStride);
    }
    return a.rec;
}
// The game's own setLightParam, given the host's record.
inline void applyLight(const Light& l) {
    ::manager::WorldLayout* const w = ps2ptr<::manager::WorldLayout>(record());
    lightToRecord(l, w);
    ::manager::setLightParam(w);
}

// ------------------------------------------------ each frame, before foginterp

inline bool inside(const AmbientZone& z, float x, float zz) {
    if (z.r > 0) {
        const float dx = x - z.x, dz = zz - z.z;
        return dx * dx + dz * dz <= z.r * z.r;
    }
    return std::fabs(x - z.x) <= z.w * 0.5f && std::fabs(zz - z.z) <= z.d * 0.5f;
}
inline float areaOf(const AmbientZone& z) {
    return z.r > 0 ? 3.14159265f * z.r * z.r : z.w * z.d;
}

// The eye the frame is drawn from: a mod cutscene's scripted camera while one is up (the game's camera object goes
// back to the cameraman's pose after the frame's compose), else the game camera's.
inline bool cameraEye(float out[3]) {
    const mc::Cutscene& k = mc::cut();
    if (k.cam != 0 && k.lastValid) {
        std::copy(k.lastEye, k.lastEye + 3, out);
        return true;
    }
    const auto* cam = reinterpret_cast<const ::manager::CameraObj*>(::gamecore::get_main_cameraman_camera_obj());
    if (cam == nullptr)
        return false;
    std::copy(cam->position, cam->position + 3, out);
    return true;
}

// The layer in force: the look of the water body the camera is under, else the smallest zone the player stands in,
// else the mod's set, else none.
inline const Layer* chooseLayer(std::string& key) {
    Ambient& a = amb();
    float e[3];
    if (!a.waters.empty() && cameraEye(e))
        if (const ::kernel::platform::WaterBody* b = ::gamecore::mod_water::bodyOver(e[0], e[2], e[1]))
            for (const Layer& w : a.waters)
                if (w.owner == b->owner && w.name == b->name) {
                    key = "water:" + w.owner + "/" + w.name + "#" + std::to_string(w.version);
                    return &w;
                }
    const Layer* best = nullptr;
    float p[3];
    if (!a.zones.empty() && mc::posOf(mc::playerObj(), p)) {
        for (const Layer& z : a.zones)
            if (inside(z.zone, p[0], p[2]) && (best == nullptr || areaOf(z.zone) < areaOf(best->zone)))
                best = &z;
    }
    if (best != nullptr) {
        key = "zone:" + best->owner + "/" + best->name + "#" + std::to_string(best->version);
        return best;
    }
    if (a.set.on) {
        key = "set#" + std::to_string(a.set.version);
        return &a.set;
    }
    key.clear();
    return nullptr;
}

inline void startLight(const Light& to, int steps, bool releasing) {
    Ambient& a = amb();
    a.from = lightNow();
    a.target = to;
    a.lightStep = 0;
    a.lightSteps = std::max(1, steps);
    a.lightReleasing = releasing;
}

inline void transition(const Layer* l, const std::string& key) {
    Ambient& a = amb();
    const std::string was = a.activeKey;
    float blend = a.resetBlend;
    if (l != nullptr) {
        blend = l->blend;
    } else if (was.rfind("zone:", 0) == 0) {
        // leaving a zone: its blend back
        for (const Layer& z : a.zones)
            if (was.rfind("zone:" + z.owner + "/" + z.name + "#", 0) == 0)
                blend = z.blend;
    }
    // returning to the mod's set from a zone takes the zone's blend too
    if (l != nullptr && l == &a.set && was.rfind("zone:", 0) == 0)
        for (const Layer& z : a.zones)
            if (was.rfind("zone:" + z.owner + "/" + z.name + "#", 0) == 0)
                blend = z.blend;
    // coming up out of a body's water, to whatever holds above it, takes the water's blend
    if (was.rfind("water:", 0) == 0)
        for (const Layer& w : a.waters)
            if (was == "water:" + w.owner + "/" + w.name + "#" + std::to_string(w.version))
                blend = w.blend;
    const int steps = framesOf(blend);
    a.activeKey = key;
    a.zoneName = l != nullptr && l != &a.set ? l->name : "";
    a.applied = l != nullptr ? resolve(*l) : AmbientLook{};

    if (a.applied.fogMask != 0) {
        a.fogOwned = true;
        a.pendingTimer = steps;
    } else if (a.fogOwned) {
        // back to the game's: the fog-col manager writes the chip default again (its latch cleared), eased
        a.fogOwned = false;
        ::manager::fogColMan()->flags &= ~::manager::kFogColManDefaultApplied;
        ::fogInterpTimer() = steps + 1;
    }

    if (a.applied.lightMask != 0) {
        if (!a.lightOwned)
            a.base = lightNow();
        a.lightOwned = true;
        startLight(compose(a.base, a.applied), steps, false);
    } else if (a.lightOwned) {
        startLight(a.base, steps, true);
    }
    ::gamecore::mod_sky::lookChanged(a.applied);
    ::gamecore::mod_sound::lookChanged(a.applied, blend);
    const AmbientLook& k = a.applied;
    std::fprintf(stderr,
                 "[ambient] %s -> %s over %.2f s (%d frames): fog %s, light %s, sky %s, lightning %s, rain %s, "
                 "music %s, sound %s\n",
                 was.empty() ? "game" : was.c_str(), key.empty() ? "game" : key.c_str(), blend, steps,
                 k.fogMask != 0 ? "mod" : "game", k.lightMask != 0 ? "mod" : "game",
                 (k.skyMask & AmbientLook::kSky) ? k.sky.c_str() : "game",
                 (k.skyMask & AmbientLook::kLightning) ? (k.lightning ? "on" : "off") : "game",
                 (k.skyMask & AmbientLook::kRain) ? (k.rain ? "on" : "off") : "game",
                 (k.soundMask & AmbientLook::kMusic) ? (k.music.empty() ? "none" : k.music.c_str()) : "game",
                 (k.soundMask & AmbientLook::kSound) ? (k.sound.empty() ? "none" : k.sound.c_str()) : "game");
}

inline void step() {
    Ambient& a = amb();
    ++a.frame;
    std::string key;
    const Layer* l = chooseLayer(key);
    if (key != a.activeKey)
        transition(l, key);
    // Under a body's look the game's underwater flag is up, as an underwater fog volume raises it in ExecFogColMan
    // (which cleared it this frame and calls foginterp last): the in-water SE and reverb, the 3D SEs' muffle, the
    // underwater particle layers and the refraction's in-water draw follow it.
    if (key.rfind("water:", 0) == 0)
        *::manager::getFogUnderWater() = 1;
    if (a.fogOwned) {
        ::manager::FogCellParams* const t = ::fogTargetParams();
        const AmbientLook& k = a.applied;
        if (k.fogMask & AmbientLook::kFogColor) {
            t->colorR = k.fogColor[0];
            t->colorG = k.fogColor[1];
            t->colorB = k.fogColor[2];
        }
        if (k.fogMask & AmbientLook::kFogNear)
            t->nearDist = k.fogNear;
        if (k.fogMask & AmbientLook::kFogFar)
            t->farDist = k.fogFar;
        if (k.fogMask & AmbientLook::kFogNearRate)
            t->nearRate = k.fogNearRate;
        if (k.fogMask & AmbientLook::kFogFarRate)
            t->farRate = k.fogFarRate;
        if (k.fogMask & AmbientLook::kFogOffset)
            t->offset = k.fogOffset;
        if (a.pendingTimer >= 0) {
            ::fogInterpTimer() = a.pendingTimer;
            a.pendingTimer = -1;
        }
    }
    if ((a.lightOwned || a.lightReleasing) && a.lightStep < a.lightSteps) {
        ++a.lightStep;
        const float t = static_cast<float>(a.lightStep) / static_cast<float>(a.lightSteps);
        applyLight(lerp(a.from, a.target, t));
        if (a.lightStep >= a.lightSteps && a.lightReleasing) {
            a.lightOwned = a.lightReleasing = false;
            std::fprintf(stderr, "[ambient] light back to the game's\n");
        }
    }
    if (diag() && (a.frame % 30) == 0 && (a.fogOwned || a.lightOwned || a.lightStep < a.lightSteps)) {
        const ::manager::FogCellParams* c = ::fogCurrentParams();
        const Light n = lightNow();
        std::fprintf(
            stderr,
            "[ambient] f%d fog %d,%d,%d near %.1f far %.1f timer %d; ambient %.3f,%.3f,%.3f sun %.3f,%.3f,%.3f "
            "dir %.1f,%.1f\n",
            a.frame, c->colorR, c->colorG, c->colorB, c->nearDist, c->farDist, ::fogInterpTimer(), n.amb[0], n.amb[1],
            n.amb[2], n.col[0][0], n.col[0][1], n.col[0][2], n.hpb[0][0], n.hpb[0][1]);
    }
}

inline bool hookFogInterp(::kernel::platform::modhook::Frame&) {
    step();
    return false;
}
// A chip change while the mod's light holds: the game's record becomes the base, the mod's record goes in its place.
inline bool hookSetLightParam(::kernel::platform::modhook::Frame& f) {
    Ambient& a = amb();
    if (!(a.lightOwned || a.lightReleasing) || a.rec == 0)
        return false;
    const std::uint64_t arg = static_cast<std::uint64_t>(f.args[0].i);
    if (arg == static_cast<std::uint64_t>(a.rec) || arg == 0)
        return false;
    const auto* w = static_cast<const ::manager::WorldLayout*>(::kernel::platform::modhook::addrToHost(arg));
    a.base = lightOfRecord(w);
    a.target = a.lightReleasing ? a.base : compose(a.base, a.applied);
    const Light now = a.lightStep >= a.lightSteps
                          ? a.target
                          : lerp(a.from, a.target, static_cast<float>(a.lightStep) / static_cast<float>(a.lightSteps));
    lightToRecord(now, ps2ptr<::manager::WorldLayout>(record()));
    f.args[0].i = static_cast<long long>(a.rec);
    f.argsChanged = true;
    std::fprintf(stderr, "[ambient] the game's light changed (a chip change): taken as the base under the mod's\n");
    return false;
}

inline void hook() {
    Ambient& a = amb();
    if (a.hooked)
        return;
    a.hooked = ::kernel::platform::modHooksSetHost("foginterp", &hookFogInterp) &&
               ::kernel::platform::modHooksSetHost("setLightParam", &hookSetLightParam);
    if (!a.hooked)
        std::fprintf(stderr, "[ambient] foginterp or setLightParam is not hookable in this exe\n");
}

// ------------------------------------------------ the dispatch from Lua

inline void outFog(std::vector<double>& o, const ::manager::FogCellParams& f) {
    for (double v : {static_cast<double>(f.colorR), static_cast<double>(f.colorG), static_cast<double>(f.colorB),
                     static_cast<double>(f.nearDist), static_cast<double>(f.farDist), static_cast<double>(f.nearRate),
                     static_cast<double>(f.farRate), static_cast<double>(f.offset)})
        o.push_back(v);
}
inline void outLight(std::vector<double>& o, const Light& l) {
    for (int k = 0; k < 3; ++k)
        o.push_back(l.amb[k]);
    o.push_back(l.ambOn);
    o.push_back(l.spec);
    for (int i = 0; i < 3; ++i) {
        o.push_back(l.on[i]);
        for (int k = 0; k < 3; ++k)
            o.push_back(l.col[i][k]);
        for (int k = 0; k < 3; ++k)
            o.push_back(l.hpb[i][k]);
    }
}

inline bool fillLayer(Layer& l, const AmbientCall& c) {
    l.on = true;
    l.owner = c.owner;
    l.name = c.name;
    l.use = c.use;
    l.look = c.look;
    l.zone = c.zone;
    l.blend = static_cast<float>(c.blend);
    l.version = ++amb().versions;
    return true;
}

inline bool dispatch(AmbientCall& c) {
    Ambient& a = amb();
    const std::string& op = c.op;
    if (op.rfind("weather_", 0) == 0)
        return ::gamecore::mod_sky::dispatch(c);
    if (op.rfind("music_", 0) == 0)
        return ::gamecore::mod_sound::dispatch(c);
    if ((op == "set" || op == "zone" || op == "water_look") && !::gamecore::mod_sound::check(c.look, c.err))
        return false;
    if (!c.use.empty()) {
        std::string err;
        if (areaOfName(c.use, err) == -1) {
            c.err = err;
            return false;
        }
    }
    if (op == "set" || op == "use") {
        hook();
        fillLayer(a.set, c);
        return true;
    }
    if (op == "reset") {
        a.set = Layer{};
        a.resetBlend = static_cast<float>(c.blend);
        return true;
    }
    if (op == "zone") {
        hook();
        for (Layer& z : a.zones)
            if (z.owner == c.owner && z.name == c.name)
                return fillLayer(z, c);
        Layer z;
        fillLayer(z, c);
        a.zones.push_back(z);
        return true;
    }
    if (op == "water_look") {
        hook();
        for (Layer& w : a.waters)
            if (w.owner == c.owner && w.name == c.name)
                return fillLayer(w, c);
        Layer w;
        fillLayer(w, c);
        a.waters.push_back(w);
        return true;
    }
    if (op == "water_look_off" || op == "water_looks_clear") {
        a.waters.erase(std::remove_if(a.waters.begin(), a.waters.end(),
                                      [&](const Layer& w) {
                                          return w.owner == c.owner && (op == "water_looks_clear" || w.name == c.name);
                                      }),
                       a.waters.end());
        return true;
    }
    if (op == "zone_off") {
        a.zones.erase(std::remove_if(a.zones.begin(), a.zones.end(),
                                     [&](const Layer& z) { return z.owner == c.owner && z.name == c.name; }),
                      a.zones.end());
        return true;
    }
    if (op == "forget") {
        ::gamecore::mod_sky::forget(c.owner);
        ::gamecore::mod_sound::forget(c.owner);
        if (a.set.on && a.set.owner == c.owner) {
            a.set = Layer{};
            a.resetBlend = 0;
        }
        a.zones.erase(
            std::remove_if(a.zones.begin(), a.zones.end(), [&](const Layer& z) { return z.owner == c.owner; }),
            a.zones.end());
        a.waters.erase(
            std::remove_if(a.waters.begin(), a.waters.end(), [&](const Layer& w) { return w.owner == c.owner; }),
            a.waters.end());
        return true;
    }
    if (op == "get") {
        c.out.push_back(currentArea());
        outFog(c.out, *::fogCurrentParams());
        outFog(c.out, *::fogTargetParams());
        c.out.push_back(::fogInterpTimer());
        outLight(c.out, lightNow());
        const int area = currentArea();
        char sq[8] = "--";
        if (area >= 0 && area < 100)
            std::snprintf(sq, sizeof sq, "%c%d", 'A' + area % 10, area / 10);
        const std::string layer = a.activeKey.empty()                   ? "game"
                                  : a.activeKey.rfind("zone:", 0) == 0  ? "zone"
                                  : a.activeKey.rfind("water:", 0) == 0 ? "water"
                                                                        : "set";
        c.out.push_back(::manager::fogColMan()->activeCount);
        float e[3] = {0, 0, 0};
        cameraEye(e);
        c.out.insert(c.out.end(), {e[0], e[1], e[2], static_cast<double>(*::manager::getFogUnderWater())});
        c.outStr = std::string(sq) + "|" + layer + "|" + a.zoneName;
        return true;
    }
    if (op == "sets") {
        const int n = chipCount();
        if (n == 0) {
            c.err = "the world's area sets are not loaded (the world-layout sheet loads with the seamless world)";
            return false;
        }
        for (int i = 0; i < n; ++i) {
            const std::uint32_t r = chipRecord(i);
            if (r == 0)
                continue;
            c.out.push_back(i);
            const float* f = ps2ptr<const float>(r + kChipFog);
            const std::uint8_t* b = ps2ptr<const std::uint8_t>(r + kChipFog + 0x10);
            for (double v : {static_cast<double>(b[1]), static_cast<double>(b[2]), static_cast<double>(b[3]),
                             static_cast<double>(f[0]), static_cast<double>(f[1]), static_cast<double>(f[2]),
                             static_cast<double>(f[3]), static_cast<double>(b[0])})
                c.out.push_back(v);
            outLight(c.out, lightOfRecord(ps2ptr<const ::manager::WorldLayout>(r)));
            if (diag() && (i == 45 || i == 47)) {
                const std::uint8_t* h = ps2ptr<const std::uint8_t>(r);
                std::fprintf(stderr, "[ambient] area %d record head:", i);
                for (int k = 0; k < 0x20; ++k)
                    std::fprintf(stderr, " %02x", h[k]);
                std::fprintf(stderr, "\n");
            }
        }
        return true;
    }
    c.err = "unknown operation " + op;
    return false;
}

}  // namespace mod_ambient
}  // namespace gamecore
