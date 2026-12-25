#pragma once
// The colossus workbench's scene tools: the placement editor (the colossus's spawn and facing, the player's
// start, the arena's bounds, the trigger zone, the ambient zone, a water body, the intro and death camera spots, paths,
// the world objects hidden, moved, broken or added; markers in the world; saved as the mod's data/placement.json) and the cutscene camera director (keys dropped from the free camera, scrubbed, saved as
// data/cutscenes/<name>.json and previewed through the mod's own cutscene.play). Included at the end of
// mod_workbench_backend.h, whose window and Lua ops call in here. Nothing here changes a ported body.
#if AOM_MOD_HOOKS && AOM_DEBUG_TOOLS
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../../kernel/platform/mod_ambient_lua_backend.h"
#include "../../kernel/platform/mod_water_lua_backend.h"
#include "../../kernel/platform/mod_cutscene_lua_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include <imgui.h>

namespace gamecore {
namespace mod_colossus {
namespace wb {

using ::kernel::platform::ModJsonLeaf;

// ------------------------------------------------ shared

inline std::string fnum(double v) {
    if (!std::isfinite(v))
        return "0";
    char b[48];
    std::snprintf(b, sizeof b, "%.3f", v);
    std::string s(b);
    while (!s.empty() && s.back() == '0')
        s.pop_back();
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    return s == "-0" ? "0" : s;
}
inline std::string strLit(const std::string& s) {
    std::string o = "\"";
    for (char ch : s) {
        if (ch == '"' || ch == '\\')
            o += '\\';
        if (static_cast<unsigned char>(ch) >= 0x20)
            o += ch;
    }
    return o + "\"";
}
inline std::string vec3Json(const float v[3]) {
    return "[" + fnum(v[0]) + ", " + fnum(v[1]) + ", " + fnum(v[2]) + "]";
}
inline std::string vec3Lua(const float v[3]) {
    return "{" + fnum(v[0]) + ", " + fnum(v[1]) + ", " + fnum(v[2]) + "}";
}
inline bool validName(const std::string& n) {
    if (n.empty() || n.size() > 40)
        return false;
    for (char ch : n)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' ||
              ch == '-'))
            return false;
    return true;
}

// The mods a scene tool can save into: the enabled ones, in load order.
inline std::vector<std::string> enabledMods() {
    std::vector<std::string> out;
    for (const ::kernel::platform::ModStatus& m : ::kernel::platform::modsStatus())
        if (m.enabled)
            out.push_back(m.id);
    return out;
}
inline void modCombo(const char* label, std::string& mod) {
    if (mod.empty()) {
        // The workbench's colossus's mod first.
        const std::vector<std::string> mods = enabledMods();
        std::string m, n;
        Slot* s = slotOf(bench().target);
        if (s != nullptr && groupOf(*s, m, n))
            mod = m;
        else if (!mods.empty())
            mod = mods.front();
    }
    if (ImGui::BeginCombo(label, mod.empty() ? "(no mod is enabled)" : mod.c_str())) {
        for (const std::string& m : enabledMods())
            if (ImGui::Selectable(m.c_str(), m == mod))
                mod = m;
        ImGui::EndCombo();
    }
}

inline void statusLine(const std::string& text, bool bad) {
    if (text.empty())
        return;
    ImGui::PushStyleColor(ImGuiCol_Text, bad ? ImVec4(1.0f, 0.55f, 0.45f, 1.0f) : ImVec4(0.5f, 0.9f, 0.5f, 1.0f));
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

// The ground under (x, z), the colossi filtered out; false where nothing has streamed in.
inline bool groundY(float x, float z, float& y) {
    return liveTerrain(x, z, y);
}

// Where the view aims: the free camera's centre ray onto the ground (stepped 2 units at a time, 800 out), else the
// player's feet. `how` names which.
inline bool aimPoint(float out[3], std::string& how) {
    const ::aom::FreeCam& fc = ::aom::freeCam();
    if (fc.enabled) {
        float f[3];
        ::aom::freeCamForward(f);
        for (float d = 2.0f; d <= 800.0f; d += 2.0f) {
            const float q[3] = {fc.x + f[0] * d, fc.y + f[1] * d, fc.z + f[2] * d};
            float ty = 0;
            if (groundY(q[0], q[2], ty) && q[1] <= ty) {
                out[0] = q[0];
                out[1] = ty;
                out[2] = q[2];
                how = "where the free camera's centre meets the ground";
                return true;
            }
        }
        how = "the free camera's centre meets no ground within 800";
        return false;
    }
    if (!posOf(playerObj(), out)) {
        how = "no player";
        return false;
    }
    how = "the player's feet (the free camera is off)";
    return true;
}

inline void yawPitchOf(const float dir[3], float& yaw, float& pitch) {
    yaw = std::atan2(dir[0], dir[2]);
    pitch = std::asin(std::max(-1.0f, std::min(1.0f, dir[1])));
}
inline void putFreeCam(const float eye[3], const float look[3]) {
    ::aom::FreeCam& fc = ::aom::freeCam();
    float d[3] = {look[0] - eye[0], look[1] - eye[1], look[2] - eye[2]};
    vnorm(d);
    fc.x = eye[0];
    fc.y = eye[1];
    fc.z = eye[2];
    yawPitchOf(d, fc.yaw, fc.pitch);
    fc.pitch = std::max(-1.553f, std::min(1.553f, fc.pitch));
    fc.inited = true;
    fc.enabled = true;
}

// A small camera drawn at eye, looking along dir, its opening the field of view.
inline void drawCamera(const float eye[3], const float look[3], float fov, std::uint32_t colour, float size) {
    float d[3] = {look[0] - eye[0], look[1] - eye[1], look[2] - eye[2]};
    if (!vnorm(d))
        return;
    const float upW[3] = {0, 1, 0};
    float r[3], u[3];
    vcross(d, upW, r);
    if (!vnorm(r)) {
        r[0] = 1;
        r[1] = r[2] = 0;
    }
    vcross(r, d, u);
    const float h = std::tan(deg2rad(std::max(5.0f, std::min(160.0f, fov)) * 0.5f)) * size, w = h * 16.0f / 9.0f;
    float c[4][3];
    for (int k = 0; k < 4; ++k) {
        const float sx = (k == 0 || k == 3) ? -1.0f : 1.0f, sy = k < 2 ? 1.0f : -1.0f;
        for (int i = 0; i < 3; ++i)
            c[k][i] = eye[i] + d[i] * size + r[i] * w * sx + u[i] * h * sy;
    }
    auto& dd = ::manager::debugDraw();
    for (int k = 0; k < 4; ++k) {
        dd.line(eye, c[k], colour);
        dd.line(c[k], c[(k + 1) % 4], colour);
    }
    dd.line(eye, look, (colour & 0x00FFFFFFu) | 0x80000000u);
}
inline void drawRing(const std::vector<std::array<float, 3>>& pts, std::uint32_t colour) {
    for (std::size_t i = 0; i + 1 < pts.size(); ++i)
        ::manager::debugDraw().line(pts[i].data(), pts[i + 1].data(), colour);
}

// ------------------------------------------------ the placement editor

enum PlaceItem { kPColossus, kPPlayer, kPArena, kPTrigger, kPAmbient, kPWater, kPIntroCam, kPDeathCam, kPCount };
constexpr const char* kPlaceKeys[kPCount] = {"colossus",     "player", "arena",        "trigger",
                                             "ambient_zone", "water",  "intro_camera", "death_camera"};
constexpr const char* kPlaceLabels[kPCount] = {"Colossus spawn", "Player start", "Arena bounds", "Trigger zone",
                                               "Ambient zone",   "Water body",   "Intro camera", "Death camera"};
inline int placeKind(int item) {  // 0 a spot with a facing, 1 a circle, 2 a camera
    return item <= kPPlayer ? 0 : item <= kPWater ? 1 : 2;
}
inline int placeIndex(const std::string& name) {
    for (int i = 0; i < kPCount; ++i)
        if (name == kPlaceKeys[i])
            return i;
    return -1;
}

struct PlaceSpot {
    bool set = false;
    float p[3] = {0, 0, 0};  // a spot or circle's centre (y on the ground when `ground`), a camera's eye
    float yaw = 0;           // degrees, colossus.spawn's: 0 faces +z
    float r = 0;
    bool ground = false;
    float look[3] = {0, 0, 0};
    float fov = 45;
    // the ambient zone's look: a game area's set (ambient.use's name) and its blend in seconds
    std::string use = "avion";
    float blend = 1.0f;
    // its sky ("" the game's, else one of kSkySets) and the storm's lightning (-1 the game's, 0 off, 1 on)
    std::string skySet;
    int lightning = -1;
    // its music and ambient sound ("" the game's, "none" none, else a track, or for sound a square or a stream)
    std::string music, sound;
    // a look taken where the player stood (ambient.get's numbers): fog r g b near far near_rate far_rate offset, then
    // ambient r g b, ambient on, specularity, and per light on, colour r g b, direction h p b
    bool taken = false;
    double lookFog[8] = {};
    double lookLight[26] = {};
    // the water body: its surface height (world) and its current (degrees as a yaw, units a second)
    float surface = NAN;
    float currentDir = 0, currentSpeed = 0;
    bool bedLake = false;  // bed = "lake": the covered ground answers with the game's lake-bed material
    // the circle drawn on the ground, sampled when the circle changes and again while parts of it have not streamed in
    std::vector<std::array<float, 3>> ring;
    float ringKey[4] = {NAN, NAN, NAN, NAN};
    int ringMisses = 0, ringAge = 0;
};

struct Travel {
    bool on = false;
    float x = 0, z = 0;
    int frames = 0;
};

// A named path a colossus walks (colossus.follow_path, a brain mode's path): its points on the ground, and its loop
// (0 round, 1 back and forth, 2 once).
struct PlacePath {
    std::string name;
    std::vector<std::array<float, 3>> pts;
    int loop = 0;
};

// A world object: one of the open world's placed objects (id "<stage>#<row>") hidden, moved or broken, or an object
// added (object, as placed.add takes it). The mod makes the list's changes with placed.apply.
struct PlaceObj {
    std::string id, object, part, group;
    std::string label;  // the game's object's name, for the list
    int index = 0;      // the added object's part number from 1; 0: not given
    int stage = -1;
    bool hasPos = false, hasRot = false;
    float p[3] = {0, 0, 0};
    float rot[3] = {0, 0, 0};
    float scale = 1.0f;
    bool hide = false, broken = false;
};

// A whole arena set in the world (terrain.place): a layout object of an asset group at a world place, replacing or
// added to the map chips it covers.
struct PlaceSet {
    std::string name, group, object, model;
    float p[3] = {0, 0, 0};
    float yaw = 0;
    bool add = false;  // added to the game's chips; else it replaces them
};

struct Placement {
    std::string mod, status;
    bool bad = false, dirty = false, show = true;
    int sel = 0;
    float previewScale = 3.0f;
    float camFov = 45.0f;
    PlaceSpot item[kPCount];
    Travel travel;
    std::vector<PlacePath> paths;
    int pathSel = -1, pointSel = -1;
    char pathName[32] = "patrol";
    std::vector<PlaceObj> objects;
    int objSel = -1;
    char objName[48] = "RUINS_WALL_C";
    char objGroup[48] = "";
    int objStage = 364;
    bool objPreview = false;
    std::vector<PlaceSet> sets;
    int setSel = -1;
    char setName[32] = "arena";
    char setGroup[48] = "";
    char setObject[48] = "";
    bool setPreview = false;
};
inline Placement& placement() {
    static Placement p;
    return p;
}
inline void placeSay(const std::string& text, bool bad) {
    Placement& pl = placement();
    pl.status = text;
    pl.bad = bad;
    say("placement: " + text);
}

// A spot or circle on the ground: false (the y left as it was) where no ground answers.
inline bool snapItem(PlaceSpot& s) {
    float y = 0;
    s.ground = groundY(s.p[0], s.p[2], y);
    if (s.ground)
        s.p[1] = y;
    return s.ground;
}

// The item set from the view: a spot or circle where the view aims, a camera from the free camera.
inline bool placeFromView(int item, std::string& err) {
    Placement& pl = placement();
    PlaceSpot& s = pl.item[item];
    const ::aom::FreeCam& fc = ::aom::freeCam();
    if (placeKind(item) == 2) {
        if (!fc.enabled) {
            err = "turn the free camera on and frame the shot; the camera spot is taken from it";
            return false;
        }
        float f[3];
        ::aom::freeCamForward(f);
        float hit[3];
        std::string how;
        const bool aimed = aimPoint(hit, how);
        float d = 30.0f;
        if (aimed) {
            const float v[3] = {hit[0] - fc.x, hit[1] - fc.y, hit[2] - fc.z};
            d = std::max(4.0f, std::min(400.0f, vlen(v)));
        }
        s.p[0] = fc.x;
        s.p[1] = fc.y;
        s.p[2] = fc.z;
        for (int i = 0; i < 3; ++i)
            s.look[i] = s.p[i] + f[i] * d;
        s.fov = pl.camFov;
        s.set = true;
        return true;
    }
    float at[3];
    std::string how;
    if (!aimPoint(at, how)) {
        err = how;
        return false;
    }
    const bool hadCentre = s.set;
    for (int i = 0; i < 3; ++i)
        s.p[i] = at[i];
    s.ground = true;
    if (placeKind(item) == 1 && (!hadCentre || s.r <= 0.0f))
        s.r = item == kPArena ? 45.0f : item == kPAmbient ? 30.0f : item == kPWater ? 20.0f : 12.0f;
    if (item == kPWater && std::isnan(s.surface))
        s.surface = s.p[1] + 2.0f;
    if (placeKind(item) == 0) {
        // The colossus faces the view (or the player start); the player faces the colossus.
        const PlaceSpot& other = pl.item[item == kPColossus ? kPPlayer : kPColossus];
        if (other.set) {
            s.yaw = rad2deg(std::atan2(other.p[0] - s.p[0], other.p[2] - s.p[2]));
        } else if (fc.enabled) {
            s.yaw = rad2deg(std::atan2(fc.x - s.p[0], fc.z - s.p[2]));
        }
    }
    s.set = true;
    err = how;
    return true;
}

// A taken look as ambient.zone's fog and light fields.
inline std::string lookJson(const PlaceSpot& s) {
    auto triple = [](const double* v) { return "[" + fnum(v[0]) + ", " + fnum(v[1]) + ", " + fnum(v[2]) + "]"; };
    const double* f = s.lookFog;
    std::string o = "\"fog\": {\"color\": " + triple(f) + ", \"near\": " + fnum(f[3]) + ", \"far\": " + fnum(f[4]) +
                    ", \"near_rate\": " + fnum(f[5]) + ", \"far_rate\": " + fnum(f[6]) + ", \"offset\": " + fnum(f[7]) +
                    "}";
    const double* l = s.lookLight;
    o += ", \"light\": {\"ambient\": " + triple(l) + ", \"ambient_on\": " + (l[3] != 0 ? "true" : "false") +
         ", \"lights\": [";
    for (int i = 0; i < 3; ++i) {
        const double* x = l + 5 + 7 * i;
        o += std::string(i ? ", " : "") + "{\"on\": " + (x[0] != 0 ? "true" : "false") +
             ", \"color\": " + triple(x + 1) + ", \"dir\": " + triple(x + 4) + "}";
    }
    return o + "]}";
}

// A world object as placed.apply takes it: JSON (json = true) or a Lua table constructor. Only the fields it has.
inline std::string placeObjText(const PlaceObj& o, bool json) {
    auto key = [&](const char* k) { return json ? "\"" + std::string(k) + "\": " : std::string(k) + " = "; };
    std::vector<std::string> f;
    if (!o.id.empty())
        f.push_back(key("id") + strLit(o.id));
    if (!o.object.empty())
        f.push_back(key("object") + strLit(o.object));
    if (!o.part.empty())
        f.push_back(key("part") + strLit(o.part));
    if (o.index > 0)
        f.push_back(key("index") + std::to_string(o.index));
    if (o.stage >= 0)
        f.push_back(key("stage") + std::to_string(o.stage));
    if (!o.group.empty())
        f.push_back(key("group") + strLit(o.group));
    if (o.hasPos)
        for (int i = 0; i < 3; ++i)
            f.push_back(key(i == 0 ? "x" : i == 1 ? "y" : "z") + fnum(o.p[i]));
    if (o.hasRot)
        f.push_back(key("rot") + (json ? vec3Json(o.rot) : vec3Lua(o.rot)));
    if (!o.object.empty() && o.scale != 1.0f)
        f.push_back(key("scale") + fnum(o.scale));
    if (o.hide)
        f.push_back(key("hide") + "true");
    if (o.broken)
        f.push_back(key("broken") + "true");
    std::string s = "{";
    for (std::size_t i = 0; i < f.size(); ++i)
        s += (i == 0 ? "" : ", ") + f[i];
    return s + "}";
}

// A set as terrain.place takes it: JSON (json = true) or a Lua table constructor.
inline std::string placeSetText(const PlaceSet& t, bool json) {
    auto key = [&](const char* k) { return json ? "\"" + std::string(k) + "\": " : std::string(k) + " = "; };
    std::string o = "{" + key("name") + strLit(t.name) + ", " + key("group") + strLit(t.group) + ", " + key("object") +
                    strLit(t.object);
    if (!t.model.empty())
        o += ", " + key("model") + strLit(t.model);
    o += ", " + key("x") + fnum(t.p[0]) + ", " + key("y") + fnum(t.p[1]) + ", " + key("z") + fnum(t.p[2]);
    if (t.yaw != 0.0f)
        o += ", " + key("yaw") + fnum(t.yaw);
    o += ", " + key("mode") + strLit(t.add ? "add" : "replace");
    return o + "}";
}

inline std::string placementJson() {
    const Placement& pl = placement();
    std::string o = "{\n  \"format\": 1";
    for (int i = 0; i < kPCount; ++i) {
        const PlaceSpot& s = pl.item[i];
        if (!s.set)
            continue;
        o += ",\n  \"" + std::string(kPlaceKeys[i]) + "\": ";
        switch (placeKind(i)) {
        case 0:
            o += "{\"x\": " + fnum(s.p[0]) + ", \"y\": " + fnum(s.p[1]) + ", \"z\": " + fnum(s.p[2]) +
                 ", \"yaw\": " + fnum(s.yaw) + "}";
            break;
        case 1:
            o += "{\"x\": " + fnum(s.p[0]) + ", \"y\": " + fnum(s.p[1]) + ", \"z\": " + fnum(s.p[2]) +
                 ", \"r\": " + fnum(s.r);
            if (i == kPAmbient) {
                o += ", \"use\": " + strLit(s.use) + ", \"blend\": " + fnum(s.blend);
                if (!s.skySet.empty())
                    o += ", \"sky\": " + strLit(s.skySet);
                if (s.lightning >= 0)
                    o += std::string(", \"lightning\": ") + (s.lightning != 0 ? "true" : "false");
                if (!s.music.empty())
                    o += ", \"music\": " + (s.music == "none" ? std::string("false") : strLit(s.music));
                if (!s.sound.empty())
                    o += ", \"sound\": " + (s.sound == "none" ? std::string("false") : strLit(s.sound));
                if (s.taken)
                    o += ", " + lookJson(s);
            }
            if (i == kPWater)
                o += ", \"surface\": " + fnum(std::isnan(s.surface) ? s.p[1] : s.surface) +
                     ", \"current\": {\"dir\": " + fnum(s.currentDir) + ", \"speed\": " + fnum(s.currentSpeed) + "}" +
                     (s.bedLake ? ", \"bed\": \"lake\"" : "");
            o += "}";
            break;
        default:
            o += "{\"at\": " + vec3Json(s.p) + ", \"look\": " + vec3Json(s.look) + ", \"fov\": " + fnum(s.fov) + "}";
            break;
        }
    }
    // The starter's main.lua reads home_radius (the brain's home circle around the colossus spawn).
    if (pl.item[kPArena].set)
        o += ",\n  \"home_radius\": " + fnum(pl.item[kPArena].r);
    if (!pl.paths.empty()) {
        o += ",\n  \"paths\": {";
        for (std::size_t i = 0; i < pl.paths.size(); ++i) {
            const PlacePath& pp = pl.paths[i];
            o += std::string(i == 0 ? "" : ",") + "\n    " + strLit(pp.name) + ": {\"loop\": " +
                 (pp.loop == 1   ? "\"pingpong\""
                  : pp.loop == 2 ? "false"
                                 : "true") +
                 ", \"points\": [";
            for (std::size_t k = 0; k < pp.pts.size(); ++k)
                o += std::string(k == 0 ? "" : ", ") + vec3Json(pp.pts[k].data());
            o += "]}";
        }
        o += "\n  }";
    }
    if (!pl.objects.empty()) {
        o += ",\n  \"objects\": [";
        for (std::size_t i = 0; i < pl.objects.size(); ++i)
            o += std::string(i == 0 ? "" : ",") + "\n    " + placeObjText(pl.objects[i], true);
        o += "\n  ]";
    }
    if (!pl.sets.empty()) {
        o += ",\n  \"terrain\": [";
        for (std::size_t i = 0; i < pl.sets.size(); ++i)
            o += std::string(i == 0 ? "" : ",") + "\n    " + placeSetText(pl.sets[i], true);
        o += "\n  ]";
    }
    return o + "\n}\n";
}

inline std::string placementLua() {
    const Placement& pl = placement();
    std::string o = "{mod = " + strLit(pl.mod);
    for (int i = 0; i < kPCount; ++i) {
        const PlaceSpot& s = pl.item[i];
        if (!s.set)
            continue;
        o += ", " + std::string(kPlaceKeys[i]) + " = ";
        switch (placeKind(i)) {
        case 0:
            o += "{x = " + fnum(s.p[0]) + ", y = " + fnum(s.p[1]) + ", z = " + fnum(s.p[2]) + ", yaw = " + fnum(s.yaw) +
                 ", ground = " + (s.ground ? "true" : "false") + "}";
            break;
        case 1:
            o += "{x = " + fnum(s.p[0]) + ", y = " + fnum(s.p[1]) + ", z = " + fnum(s.p[2]) + ", r = " + fnum(s.r) +
                 ", ground = " + (s.ground ? "true" : "false");
            if (i == kPAmbient)
                o += ", use = " + strLit(s.use) + ", blend = " + fnum(s.blend);
            if (i == kPWater)
                o += ", surface = " + fnum(std::isnan(s.surface) ? s.p[1] : s.surface) +
                     ", current = {dir = " + fnum(s.currentDir) + ", speed = " + fnum(s.currentSpeed) + "}" +
                     (s.bedLake ? ", bed = \"lake\"" : "");
            o += "}";
            break;
        default:
            o += "{at = " + vec3Lua(s.p) + ", look = " + vec3Lua(s.look) + ", fov = " + fnum(s.fov) + "}";
            break;
        }
    }
    if (!pl.paths.empty()) {
        o += ", paths = {";
        for (const PlacePath& pp : pl.paths) {
            o += "[" + strLit(pp.name) + "] = {loop = " +
                 (pp.loop == 1   ? "\"pingpong\""
                  : pp.loop == 2 ? "false"
                                 : "true") +
                 ", points = {";
            for (const auto& q : pp.pts)
                o += vec3Lua(q.data()) + ", ";
            o += "}}, ";
        }
        o += "}";
    }
    if (!pl.objects.empty()) {
        o += ", objects = {";
        for (const PlaceObj& ob : pl.objects)
            o += placeObjText(ob, false) + ", ";
        o += "}";
    }
    if (!pl.sets.empty()) {
        o += ", terrain = {";
        for (const PlaceSet& t : pl.sets)
            o += placeSetText(t, false) + ", ";
        o += "}";
    }
    return o + "}";
}

inline bool placementSave(std::string& path, std::string& err) {
    Placement& pl = placement();
    if (pl.mod.empty()) {
        err = "choose the mod to save into";
        return false;
    }
    if (!::kernel::platform::modsWriteDataText(pl.mod, "placement.json", placementJson(), err))
        return false;
    std::filesystem::path p;
    std::string e2;
    if (::kernel::platform::modsDataFile(pl.mod, "placement.json", p, e2)) {
        const std::u8string u = p.u8string();
        path.assign(u.begin(), u.end());
    }
    pl.dirty = false;
    return true;
}

inline bool placementLoad(std::string& err) {
    Placement& pl = placement();
    std::map<std::string, ModJsonLeaf> f;
    if (!::kernel::platform::modsReadDataJson(pl.mod, "placement.json", f, err))
        return false;
    auto get = [&](const std::string& k, float& v) {
        auto it = f.find(k);
        if (it == f.end() || it->second.isStr)
            return false;
        v = static_cast<float>(it->second.num);
        return true;
    };
    for (int i = 0; i < kPCount; ++i) {
        PlaceSpot s;
        const std::string b = kPlaceKeys[i];
        if (placeKind(i) == 2) {
            bool all = true;
            for (int k = 0; k < 3; ++k) {
                all = get(b + ".at." + std::to_string(k + 1), s.p[k]) && all;
                all = get(b + ".look." + std::to_string(k + 1), s.look[k]) && all;
            }
            get(b + ".fov", s.fov);
            s.set = all;
        } else {
            s.set = get(b + ".x", s.p[0]) && get(b + ".z", s.p[2]);
            s.ground = get(b + ".y", s.p[1]);
            if (!s.ground)
                snapItem(s);
            get(b + ".yaw", s.yaw);
            get(b + ".r", s.r);
            if (i == kPWater) {
                if (!get(b + ".surface", s.surface))
                    s.surface = s.p[1];
                get(b + ".current.dir", s.currentDir);
                get(b + ".current.speed", s.currentSpeed);
                auto bed = f.find(b + ".bed");
                s.bedLake = bed != f.end() && bed->second.isStr && bed->second.text == "lake";
            }
            if (i == kPAmbient) {
                auto u = f.find(b + ".use");
                if (u != f.end() && u->second.isStr)
                    s.use = u->second.text;
                get(b + ".blend", s.blend);
                s.skySet.clear();
                auto sk = f.find(b + ".sky");
                if (sk != f.end() && sk->second.isStr)
                    for (const char* n : ::kernel::platform::kSkySets)
                        if (sk->second.text == n)
                            s.skySet = n;
                auto lt = f.find(b + ".lightning");
                s.lightning = lt != f.end() && lt->second.isBool ? (lt->second.num != 0 ? 1 : 0) : -1;
                for (auto [key, out] : {std::pair<const char*, std::string*>{".music", &s.music},
                                        std::pair<const char*, std::string*>{".sound", &s.sound}}) {
                    auto it = f.find(b + key);
                    out->clear();
                    if (it != f.end() && it->second.isStr)
                        *out = it->second.text;
                    else if (it != f.end() && it->second.isBool && it->second.num == 0)
                        *out = "none";
                }
                // a taken look: every field, else none
                auto num = [&](const std::string& k, double& v) {
                    auto it = f.find(b + "." + k);
                    if (it == f.end() || it->second.isStr)
                        return false;
                    v = it->second.isBool ? (it->second.num != 0 ? 1.0 : 0.0) : it->second.num;
                    return true;
                };
                bool all = true;
                for (int k = 0; k < 3; ++k) {
                    all = num("fog.color." + std::to_string(k + 1), s.lookFog[k]) && all;
                    all = num("light.ambient." + std::to_string(k + 1), s.lookLight[k]) && all;
                }
                const char* const fogKeys[] = {"near", "far", "near_rate", "far_rate", "offset"};
                for (int k = 0; k < 5; ++k)
                    all = num(std::string("fog.") + fogKeys[k], s.lookFog[3 + k]) && all;
                all = num("light.ambient_on", s.lookLight[3]) && all;
                for (int li = 0; li < 3; ++li) {
                    const std::string lb = "light.lights." + std::to_string(li + 1) + ".";
                    double* x = s.lookLight + 5 + 7 * li;
                    all = num(lb + "on", x[0]) && all;
                    for (int k = 0; k < 3; ++k) {
                        all = num(lb + "color." + std::to_string(k + 1), x[1 + k]) && all;
                        all = num(lb + "dir." + std::to_string(k + 1), x[4 + k]) && all;
                    }
                }
                s.taken = all;
            }
        }
        pl.item[i] = s;
    }
    pl.paths.clear();
    for (const auto& kv : f) {
        // paths.<name>.points.<i>.<1..3>
        const std::string& k = kv.first;
        if (k.rfind("paths.", 0) != 0)
            continue;
        const std::size_t dot = k.find(".points.", 6);
        if (dot == std::string::npos || k.compare(k.size() - 2, 2, ".1") != 0)
            continue;
        const std::string name = k.substr(6, dot - 6);
        if (!validName(name))
            continue;
        bool known = false;
        for (const PlacePath& pp : pl.paths)
            known = known || pp.name == name;
        if (known)
            continue;
        PlacePath pp;
        pp.name = name;
        for (int i = 1;; ++i) {
            const std::string b = "paths." + name + ".points." + std::to_string(i) + ".";
            std::array<float, 3> q = {0, 0, 0};
            if (!get(b + "1", q[0]) || !get(b + "3", q[2]))
                break;
            get(b + "2", q[1]);
            pp.pts.push_back(q);
        }
        auto lp = f.find("paths." + name + ".loop");
        if (lp != f.end())
            pp.loop = lp->second.isStr        ? (lp->second.text == "pingpong" ? 1
                                                 : lp->second.text == "once"   ? 2
                                                                               : 0)
                      : lp->second.num != 0.0 ? 0
                                              : 2;
        pl.paths.push_back(pp);
    }
    pl.pathSel = pl.paths.empty() ? -1 : 0;
    pl.pointSel = -1;
    // objects.<i>.<field>: the world objects, until an index holds neither an id nor an object
    pl.objects.clear();
    for (int i = 1;; ++i) {
        const std::string b = "objects." + std::to_string(i) + ".";
        auto str = [&](const char* k, std::string& v) {
            auto it = f.find(b + k);
            if (it != f.end() && it->second.isStr)
                v = it->second.text;
        };
        auto flag = [&](const char* k) {
            auto it = f.find(b + k);
            return it != f.end() && it->second.isBool && it->second.num != 0;
        };
        PlaceObj o;
        str("id", o.id);
        str("object", o.object);
        if (o.id.empty() == o.object.empty())
            break;
        str("part", o.part);
        str("group", o.group);
        float v = 0;
        if (get(b + "index", v))
            o.index = static_cast<int>(v);
        if (get(b + "stage", v))
            o.stage = static_cast<int>(v);
        o.hasPos = get(b + "x", o.p[0]) && get(b + "y", o.p[1]) && get(b + "z", o.p[2]);
        o.hasRot = get(b + "rot.1", o.rot[0]) && get(b + "rot.2", o.rot[1]) && get(b + "rot.3", o.rot[2]);
        get(b + "scale", o.scale);
        o.hide = flag("hide");
        o.broken = flag("broken");
        pl.objects.push_back(o);
    }
    pl.objSel = pl.objects.empty() ? -1 : 0;
    // terrain.<i>.<field>: the sets, until an index holds no name
    pl.sets.clear();
    for (int i = 1;; ++i) {
        const std::string b = "terrain." + std::to_string(i) + ".";
        auto str = [&](const char* k, std::string& v) {
            auto it = f.find(b + k);
            if (it != f.end() && it->second.isStr)
                v = it->second.text;
        };
        PlaceSet t;
        str("name", t.name);
        if (t.name.empty())
            break;
        str("group", t.group);
        str("object", t.object);
        str("model", t.model);
        get(b + "x", t.p[0]);
        get(b + "y", t.p[1]);
        get(b + "z", t.p[2]);
        get(b + "yaw", t.yaw);
        std::string mode;
        str("mode", mode);
        t.add = mode == "add";
        pl.sets.push_back(t);
    }
    pl.setSel = pl.sets.empty() ? -1 : 0;
    // A file the starter wrote: no arena, a home_radius around the colossus.
    float home = 0;
    if (!pl.item[kPArena].set && pl.item[kPColossus].set && get("home_radius", home)) {
        PlaceSpot& a = pl.item[kPArena];
        for (int k = 0; k < 3; ++k)
            a.p[k] = pl.item[kPColossus].p[k];
        a.ground = pl.item[kPColossus].ground;
        a.r = home;
        a.set = true;
    }
    pl.dirty = false;
    return true;
}

// The colossus at the spawn spot: the workbench's colossus placed there if it is this mod's, else one spawned there
// from the mod's first asset group at the preview scale.
inline bool placementPreview(int handle, std::string& err) {
    Placement& pl = placement();
    const PlaceSpot& c = pl.item[kPColossus];
    if (!c.set) {
        err = "set the colossus spawn first";
        return false;
    }
    Slot* s = slotOf(handle);
    if (s != nullptr && s->state == State::Ready) {
        ColossusCall p;
        p.op = "place";
        p.handle = s->handle;
        p.num = {c.p[0], c.p[2], 0, 0, 1, c.yaw};
        if (!dispatch(p)) {
            err = p.err;
            return false;
        }
        say("placement: colossus " + std::to_string(s->handle) + " placed at the spawn (" + fnum(c.p[0]) + ", " +
            fnum(c.p[2]) + "), facing " + fnum(c.yaw));
        return true;
    }
    std::vector<::kernel::NicoOverlay::ModGroup> groups;
    {
        ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
        std::lock_guard<std::recursive_mutex> lock(o.mu);
        for (const auto& g : o.modGroups)
            if (g.mod == pl.mod && g.segment >= 0 && !g.tex && g.blob)
                groups.push_back(g);
    }
    if (groups.empty()) {
        err = "the mod " + pl.mod + " lists no asset group to spawn from";
        return false;
    }
    const std::vector<std::string> objs = ::kernel::platform::modGroupGameObjects(*groups.front().blob);
    if (objs.empty()) {
        err = "the group " + groups.front().name + " holds no game object";
        return false;
    }
    ColossusCall sp;
    sp.op = "spawn";
    sp.str = objs.front();
    sp.num = {static_cast<double>(groups.front().segment), c.p[0], c.p[2], 0, 0, pl.previewScale, c.yaw};
    if (!dispatch(sp)) {
        err = sp.err;
        return false;
    }
    bench().target = static_cast<int>(sp.out[0]);
    say("placement: spawned " + objs.front() + " (" + std::to_string(bench().target) + ") at the spawn spot");
    return true;
}

inline void startTravel(float x, float z) {
    Travel& t = placement().travel;
    t = Travel{};
    t.on = true;
    t.x = x;
    t.z = z;
    placeSay("taking the player to (" + fnum(x) + ", " + fnum(z) + "): waiting for the ground there", false);
}
inline void tickTravel() {
    Travel& t = placement().travel;
    if (!t.on)
        return;
    ColossusCall c;
    c.op = "place_player";
    float y = 0;
    const bool ground = ++t.frames >= 30 && groundY(t.x, t.z, y);
    c.num = {t.x, ground ? y + 1.5 : 400.0, t.z, 0};
    dispatch(c);
    if (ground) {
        t.on = false;
        placeSay("the player stands at (" + fnum(t.x) + ", " + fnum(y) + ", " + fnum(t.z) + ")", false);
    } else if (t.frames > 3600) {
        t.on = false;
        placeSay("the ground at (" + fnum(t.x) + ", " + fnum(t.z) + ") never streamed in (is the game paused?)", true);
    }
}

inline void ringOf(PlaceSpot& s) {
    const bool same = s.ringKey[0] == s.p[0] && s.ringKey[1] == s.p[2] && s.ringKey[2] == s.r;
    if (same && (s.ringMisses == 0 || ++s.ringAge < 120))
        return;
    s.ringKey[0] = s.p[0];
    s.ringKey[1] = s.p[2];
    s.ringKey[2] = s.r;
    s.ringAge = 0;
    s.ringMisses = 0;
    s.ring.clear();
    const int n = 48;
    for (int k = 0; k <= n; ++k) {
        const float a = 6.2831853f * static_cast<float>(k) / static_cast<float>(n);
        std::array<float, 3> q = {s.p[0] + std::sin(a) * s.r, s.p[1], s.p[2] + std::cos(a) * s.r};
        float y = 0;
        if (groundY(q[0], q[2], y))
            q[1] = y;
        else
            ++s.ringMisses;
        q[1] += 0.3f;
        s.ring.push_back(q);
    }
}

inline void placementMarkers() {
    Placement& pl = placement();
    if (!pl.show)
        return;
    auto& dd = ::manager::debugDraw();
    static const std::uint32_t kColour[kPCount] = {0xFF20A0FFu, 0xFF40FF40u, 0xFFFFFF40u, 0xFFFF40FFu,
                                                   0xFF40C0FFu, 0xFFFF6020u, 0xFFFFFFFFu, 0xFF4040FFu};
    for (int i = 0; i < kPCount; ++i) {
        PlaceSpot& s = pl.item[i];
        if (!s.set)
            continue;
        const std::uint32_t col = i == pl.sel ? 0xFF00FFFFu : kColour[i];
        switch (placeKind(i)) {
        case 0: {
            const float h = i == kPColossus ? 30.0f : 6.0f;
            const float top[3] = {s.p[0], s.p[1] + h, s.p[2]};
            dd.line(s.p, top, col);
            const float a = deg2rad(s.yaw), len = i == kPColossus ? 20.0f : 5.0f;
            const float tip[3] = {s.p[0] + std::sin(a) * len, s.p[1] + 1.0f, s.p[2] + std::cos(a) * len};
            const float base[3] = {s.p[0], s.p[1] + 1.0f, s.p[2]};
            dd.line(base, tip, col);
            for (const float side : {-0.5f, 0.5f}) {
                const float w[3] = {tip[0] - std::sin(a + side) * len * 0.3f, tip[1],
                                    tip[2] - std::cos(a + side) * len * 0.3f};
                dd.line(tip, w, col);
            }
            break;
        }
        case 1:
            if (s.r > 0.0f) {
                ringOf(s);
                drawRing(s.ring, col);
                const float top[3] = {s.p[0], s.p[1] + 4.0f, s.p[2]};
                dd.line(s.p, top, col);
            }
            break;
        default:
            drawCamera(s.p, s.look, s.fov, col, 4.0f);
            break;
        }
    }
    // Paths: a post at each point (the first taller), a line from each to the next (back to the first when it goes
    // round); the selected path bright, its selected point marked.
    for (std::size_t i = 0; i < pl.paths.size(); ++i) {
        const PlacePath& pp = pl.paths[i];
        const bool selPath = static_cast<int>(i) == pl.pathSel;
        const std::uint32_t col = selPath ? 0xFF40E0FFu : 0xFF2080A0u;
        for (std::size_t k = 0; k < pp.pts.size(); ++k) {
            const float* q = pp.pts[k].data();
            const bool selPoint = selPath && static_cast<int>(k) == pl.pointSel;
            const float top[3] = {q[0], q[1] + (k == 0 ? 10.0f : 6.0f), q[2]};
            dd.line(q, top, selPoint ? 0xFF00FFFFu : col);
            if (selPoint)
                for (const float a : {0.0f, 1.5707963f}) {
                    const float l0[3] = {q[0] - std::sin(a) * 2.0f, q[1] + 0.3f, q[2] - std::cos(a) * 2.0f};
                    const float l1[3] = {q[0] + std::sin(a) * 2.0f, q[1] + 0.3f, q[2] + std::cos(a) * 2.0f};
                    dd.line(l0, l1, 0xFF00FFFFu);
                }
            const bool last = k + 1 == pp.pts.size();
            if (last && (pp.loop != 0 || pp.pts.size() < 3))
                continue;
            const float* n = pp.pts[last ? 0 : k + 1].data();
            const float a[3] = {q[0], q[1] + 0.5f, q[2]}, b[3] = {n[0], n[1] + 0.5f, n[2]};
            dd.line(a, b, col);
            // an arrowhead halfway, pointing along the walk
            const float dx = b[0] - a[0], dz = b[2] - a[2], len = std::sqrt(dx * dx + dz * dz);
            if (len > 0.5f) {
                const float m[3] = {(a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f};
                const float ux = dx / len, uz = dz / len, h = std::min(3.0f, len * 0.2f);
                for (const float side : {-1.0f, 1.0f}) {
                    const float w[3] = {m[0] - ux * h + uz * h * 0.5f * side, m[1],
                                        m[2] - uz * h - ux * h * 0.5f * side};
                    dd.line(m, w, col);
                }
            }
        }
    }
    // World objects with a place (moved or added): a post, the selected one bright.
    for (std::size_t i = 0; i < pl.objects.size(); ++i) {
        const PlaceObj& o = pl.objects[i];
        if (!o.hasPos)
            continue;
        const float top[3] = {o.p[0], o.p[1] + 8.0f, o.p[2]};
        dd.line(o.p, top, static_cast<int>(i) == pl.objSel ? 0xFF00FFFFu : 0xFFA060FFu);
    }
}

// The path tool of the Placement tab: named paths, their points set where the view aims.
inline void placementPathsUi() {
    Placement& pl = placement();
    ImGui::Separator();
    ImGui::Text("Paths");
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("A path a colossus walks while it is not after the player: a table brain's mode names it "
                          "(path = \"name\"), a Lua brain calls colossus.follow_path(h, \"name\"). Saved in "
                          "data/placement.json under paths.");
    ImGui::SetNextItemWidth(140);
    ImGui::InputText("##pathname", pl.pathName, sizeof pl.pathName);
    ImGui::SameLine();
    if (ImGui::Button("New path")) {
        const std::string name = pl.pathName;
        bool taken = false;
        for (const PlacePath& pp : pl.paths)
            taken = taken || pp.name == name;
        if (!validName(name)) {
            placeSay("a path's name is letters, digits, _ and -", true);
        } else if (taken) {
            placeSay("there is a path named " + name + " already", true);
        } else {
            PlacePath pp;
            pp.name = name;
            pl.paths.push_back(pp);
            pl.pathSel = static_cast<int>(pl.paths.size()) - 1;
            pl.pointSel = -1;
            pl.dirty = true;
            placeSay("path " + name + ": add its points with Add a point where I aim", false);
        }
    }
    for (std::size_t i = 0; i < pl.paths.size(); ++i) {
        ImGui::PushID(1000 + static_cast<int>(i));
        const std::string label = pl.paths[i].name + "  (" + std::to_string(pl.paths[i].pts.size()) + " points)";
        if (ImGui::Selectable(label.c_str(), pl.pathSel == static_cast<int>(i), 0, ImVec2(220, 0))) {
            pl.pathSel = static_cast<int>(i);
            pl.pointSel = -1;
        }
        ImGui::PopID();
    }
    if (pl.pathSel < 0 || pl.pathSel >= static_cast<int>(pl.paths.size()))
        return;
    PlacePath& pp = pl.paths[static_cast<std::size_t>(pl.pathSel)];
    const char* loops[] = {"Round (back to the first)", "Back and forth", "Once (stops at the last)"};
    ImGui::SetNextItemWidth(220);
    if (ImGui::Combo("Walk##pathloop", &pp.loop, loops, 3))
        pl.dirty = true;
    if (ImGui::Button("Add a point where I aim")) {
        float a[3];
        std::string how;
        if (aimPoint(a, how)) {
            // after the selected point, else at the end
            const std::size_t at = pl.pointSel >= 0 ? static_cast<std::size_t>(pl.pointSel) + 1 : pp.pts.size();
            pp.pts.insert(pp.pts.begin() + static_cast<std::ptrdiff_t>(at), {a[0], a[1], a[2]});
            pl.pointSel = static_cast<int>(at);
            pl.dirty = true;
            placeSay("point " + std::to_string(at + 1) + " of " + pp.name + " at " + how, false);
        } else {
            placeSay(how, true);
        }
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("After the selected point, else at the end. With the free camera on: where its centre meets "
                          "the ground. Off: the player's feet.");
    const bool hasPoint = pl.pointSel >= 0 && pl.pointSel < static_cast<int>(pp.pts.size());
    ImGui::BeginDisabled(!hasPoint);
    ImGui::SameLine();
    if (ImGui::Button("Move it to where I aim") && hasPoint) {
        float a[3];
        std::string how;
        if (aimPoint(a, how)) {
            pp.pts[static_cast<std::size_t>(pl.pointSel)] = {a[0], a[1], a[2]};
            pl.dirty = true;
            placeSay("point " + std::to_string(pl.pointSel + 1) + " moved to " + how, false);
        } else {
            placeSay(how, true);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete the point") && hasPoint) {
        pp.pts.erase(pp.pts.begin() + pl.pointSel);
        pl.pointSel = std::min(pl.pointSel, static_cast<int>(pp.pts.size()) - 1);
        pl.dirty = true;
    }
    ImGui::EndDisabled();
    for (std::size_t k = 0; k < pp.pts.size(); ++k) {
        ImGui::PushID(2000 + static_cast<int>(k));
        char row[96];
        std::snprintf(row, sizeof row, "%zu  (%.1f, %.1f, %.1f)", k + 1, pp.pts[k][0], pp.pts[k][1], pp.pts[k][2]);
        if (ImGui::Selectable(row, pl.pointSel == static_cast<int>(k), 0, ImVec2(220, 0)))
            pl.pointSel = static_cast<int>(k);
        ImGui::PopID();
    }
    if (hasPoint) {
        auto& q = pp.pts[static_cast<std::size_t>(pl.pointSel)];
        float xz[2] = {q[0], q[2]};
        if (ImGui::DragFloat2("x, z##pathpoint", xz, 0.25f)) {
            q[0] = xz[0];
            q[2] = xz[1];
            float y = 0;
            if (groundY(q[0], q[2], y))
                q[1] = y;
            pl.dirty = true;
        }
        if (ImGui::SmallButton("Take the player there##pathpoint"))
            startTravel(q[0], q[2]);
    }
    if (pp.pts.size() < 2)
        ImGui::TextDisabled("A path needs at least 2 points.");
    if (ImGui::SmallButton("Delete this path")) {
        pl.paths.erase(pl.paths.begin() + pl.pathSel);
        pl.pathSel = pl.paths.empty() ? -1 : 0;
        pl.pointSel = -1;
        pl.dirty = true;
    }
}

// ---- world objects

// Where one of the game's objects stands now (its live object), false when it is not standing.
inline bool liveObjectAt(const std::string& id, float out[3], bool* breakable = nullptr) {
    namespace mp = ::gamecore::mod_placed;
    const std::size_t hash = id.rfind('#');
    if (hash == std::string::npos)
        return false;
    const mp::Live* const l = mp::liveOf(id.substr(0, hash), std::atoi(id.c_str() + hash + 1));
    if (l == nullptr || !posOf(l->obj, out))
        return false;
    if (breakable != nullptr)
        *breakable = mp::isLwsOrientObj(l->obj);
    return true;
}

// The game's object standing nearest (x, z), within 25: its id and name.
inline bool nearestObject(const float at[3], std::string& id, std::string& name) {
    float best = 25.0f;
    for (const ::gamecore::mod_placed::Live& l : ::gamecore::mod_placed::placed().live) {
        float w[3];
        if (!posOf(l.obj, w))
            continue;
        const float d = std::hypot(w[0] - at[0], w[2] - at[2]);
        if (d < best) {
            best = d;
            id = l.stage + "#" + std::to_string(l.row);
            name = l.object;
        }
    }
    return best < 25.0f;
}

// The list's changes made now under the workbench's own name (each preview first takes the last one back); off:
// taken back. The number of changes that failed, with the first error.
inline int objectsPreview(bool on, std::string& firstErr) {
    Placement& pl = placement();
    ColossusCall r;
    r.op = "po_restore";
    r.str = "workbench";
    placedOp(r);
    if (!on)
        return 0;
    const std::string owner = "workbench";
    int failed = 0;
    for (const PlaceObj& o : pl.objects) {
        std::vector<ColossusCall> calls;
        const std::size_t hash = o.id.rfind('#');
        const std::string stage = hash == std::string::npos ? std::string() : o.id.substr(0, hash);
        const double row = hash == std::string::npos ? -1.0 : std::atof(o.id.c_str() + hash + 1);
        if (!o.object.empty()) {
            std::string mod = pl.mod, group = o.group;
            if (const std::size_t slash = group.find('/'); slash != std::string::npos) {
                mod = group.substr(0, slash);
                group = group.substr(slash + 1);
            }
            ColossusCall c;
            c.op = "po_add";
            c.str = owner + '\x1f' + o.object + '\x1f' + o.part + '\x1f' + (group.empty() ? std::string() : mod) +
                    '\x1f' + group;
            c.num = {o.p[0],
                     o.p[1],
                     o.p[2],
                     o.rot[0],
                     o.rot[1],
                     o.rot[2],
                     o.scale,
                     o.index > 0 ? o.index - 1.0 : 0.0,
                     static_cast<double>(o.stage),
                     o.broken ? 1.0 : 0.0};
            calls.push_back(c);
        } else if (o.hide) {
            ColossusCall c;
            c.op = "po_hide";
            c.str = owner + '\x1f' + stage;
            c.num = {row};
            calls.push_back(c);
        } else {
            if (o.hasPos) {
                ColossusCall c;
                c.op = "po_move";
                c.str = owner + '\x1f' + stage;
                c.num = {row, o.p[0], o.p[1], o.p[2]};
                if (o.hasRot)
                    c.num.insert(c.num.end(), {o.rot[0], o.rot[1], o.rot[2]});
                calls.push_back(c);
            }
            if (o.broken) {
                ColossusCall c;
                c.op = "po_destruct";
                c.str = owner + '\x1f' + o.id;
                c.num = {1.0, 1.0};
                calls.push_back(c);
            }
        }
        for (ColossusCall& c : calls)
            if (!placedOp(c)) {
                if (failed++ == 0)
                    firstErr = (o.id.empty() ? o.object : o.id) + ": " + c.err;
                break;
            }
    }
    return failed;
}

inline std::string objectLine(const PlaceObj& o) {
    std::string s;
    if (!o.object.empty()) {
        s = "add " + o.object + (o.part.empty() ? "" : " " + o.part);
        s += " at (" + fnum(o.p[0]) + ", " + fnum(o.p[2]) + ")";
    } else {
        s = (o.label.empty() ? o.id : o.label + "  " + o.id) + ":";
        if (o.hide)
            s += " hidden";
        else if (o.hasPos)
            s += " moved to (" + fnum(o.p[0]) + ", " + fnum(o.p[2]) + ")";
    }
    if (o.broken)
        s += ", broken";
    return s;
}

// The World objects tool of the Placement tab: the game's objects hidden, moved or broken, and objects added.
inline void placementObjectsUi() {
    Placement& pl = placement();
    ImGui::Separator();
    ImGui::Text("World objects");
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Changes to the objects the open world places (statues, arches, altars, ruins) and objects "
                          "added. Saved in data/placement.json under objects; a mod makes them with "
                          "placed.apply(place.objects).");
    bool changed = false;
    if (ImGui::Button("Pick the object where I aim")) {
        float a[3];
        std::string how, id, name;
        if (!aimPoint(a, how)) {
            placeSay(how, true);
        } else if (!nearestObject(a, id, name)) {
            placeSay("no placed object stands within 25 of " + how, true);
        } else {
            auto it = std::find_if(pl.objects.begin(), pl.objects.end(), [&](const PlaceObj& o) { return o.id == id; });
            if (it == pl.objects.end()) {
                PlaceObj o;
                o.id = id;
                o.label = name;
                o.hide = true;
                pl.objects.push_back(o);
                it = pl.objects.end() - 1;
                changed = true;
            }
            pl.objSel = static_cast<int>(it - pl.objects.begin());
            placeSay(name + " (" + id + ") picked: hidden until you move it or tick Broken", false);
        }
    }
    ImGui::SetNextItemWidth(150);
    ImGui::InputText("Object##objname", pl.objName, sizeof pl.objName);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70);
    ImGui::InputInt("Stage##objstage", &pl.objStage, 0);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    ImGui::InputText("Group##objgroup", pl.objGroup, sizeof pl.objGroup);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("An asset group of your mod (or \"mod/name\"); empty for the game's objects, with the Stage "
                          "that holds them (-1: already loaded).");
    if (ImGui::Button("Add an object where I aim")) {
        float a[3];
        std::string how;
        if (pl.objName[0] == '\0') {
            placeSay("type the object's name: a layout object or a breakable, such as RUINS_WALL_C", true);
        } else if (!aimPoint(a, how)) {
            placeSay(how, true);
        } else {
            PlaceObj o;
            o.object = pl.objName;
            o.group = pl.objGroup;
            o.stage = o.group.empty() ? pl.objStage : -1;
            o.hasPos = true;
            std::copy(a, a + 3, o.p);
            pl.objects.push_back(o);
            pl.objSel = static_cast<int>(pl.objects.size()) - 1;
            changed = true;
            placeSay(o.object + " added at " + how, false);
        }
    }
    for (std::size_t i = 0; i < pl.objects.size(); ++i) {
        ImGui::PushID(3000 + static_cast<int>(i));
        if (ImGui::Selectable(objectLine(pl.objects[i]).c_str(), pl.objSel == static_cast<int>(i), 0, ImVec2(420, 0)))
            pl.objSel = static_cast<int>(i);
        ImGui::PopID();
    }
    if (pl.objSel >= 0 && pl.objSel < static_cast<int>(pl.objects.size())) {
        PlaceObj& o = pl.objects[static_cast<std::size_t>(pl.objSel)];
        float at[3];
        bool breakable = !o.object.empty();
        const bool standing = !o.id.empty() && liveObjectAt(o.id, at, &breakable);
        if (!o.id.empty()) {
            if (ImGui::Checkbox("Hide it", &o.hide))
                changed = true;
            ImGui::BeginDisabled(o.hide);
            ImGui::SameLine();
            if (ImGui::Button("Move it to where I aim")) {
                float a[3];
                std::string how;
                if (aimPoint(a, how)) {
                    std::copy(a, a + 3, o.p);
                    o.hasPos = true;
                    changed = true;
                } else {
                    placeSay(how, true);
                }
            }
            if (o.hasPos) {
                ImGui::SameLine();
                if (ImGui::SmallButton("Back to its own place")) {
                    o.hasPos = o.hasRot = false;
                    changed = true;
                }
            }
            ImGui::EndDisabled();
            if (!standing)
                ImGui::TextDisabled("Not standing now: its area has not streamed in.");
        }
        if (o.hasPos) {
            float xz[2] = {o.p[0], o.p[2]};
            if (ImGui::DragFloat2("x, z##objxz", xz, 0.25f)) {
                o.p[0] = xz[0];
                o.p[2] = xz[1];
                float y = 0;
                if (groundY(o.p[0], o.p[2], y))
                    o.p[1] = y;
                changed = true;
            }
            if (ImGui::DragFloat("Height##objy", &o.p[1], 0.05f))
                changed = true;
            if (ImGui::SliderFloat("Facing##objyaw", &o.rot[1], -180.0f, 180.0f, "%.0f deg")) {
                o.hasRot = true;
                changed = true;
            }
            if (!o.object.empty() && ImGui::SliderFloat("Scale##objscale", &o.scale, 0.1f, 10.0f, "%.2f"))
                changed = true;
        }
        if (breakable || o.broken) {
            ImGui::BeginDisabled(o.hide);
            if (ImGui::Checkbox("Broken", &o.broken))
                changed = true;
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("A breakable shown broken (the game's at once; an added one placed broken).");
        }
        if (ImGui::SmallButton("Delete##obj")) {
            pl.objects.erase(pl.objects.begin() + pl.objSel);
            pl.objSel = pl.objects.empty() ? -1 : 0;
            changed = true;
        }
    }
    bool toggled = false;
    if (ImGui::Button(pl.objPreview ? "Stop the preview##obj" : "Preview in the world##obj")) {
        pl.objPreview = !pl.objPreview;
        toggled = true;
    }
    if (changed)
        pl.dirty = true;
    if (toggled || (pl.objPreview && changed)) {
        std::string err;
        const int failed = objectsPreview(pl.objPreview, err);
        if (failed > 0)
            placeSay(std::to_string(failed) + " change(s) could not be made: " + err, true);
        else if (toggled)
            placeSay(pl.objPreview ? "the world objects are made in the world" : "the world is back as it was", false);
    }
}

// ---- world arena sets

// The list's sets placed now under the workbench's own name (each preview first takes the last one back); off: taken
// away. The number that failed, with the first error.
inline int setsPreview(bool on, std::string& firstErr) {
    Placement& pl = placement();
    ColossusCall r;
    r.op = "tr_remove";
    r.str = "workbench";
    terrainOp(r);
    if (!on)
        return 0;
    int failed = 0;
    for (const PlaceSet& t : pl.sets) {
        std::string mod = pl.mod, group = t.group;
        if (const std::size_t slash = group.find('/'); slash != std::string::npos) {
            mod = group.substr(0, slash);
            group = group.substr(slash + 1);
        }
        ColossusCall c;
        c.op = "tr_place";
        c.str = std::string("workbench") + '\x1f' + t.name + '\x1f' + mod + '\x1f' + group + '\x1f' + t.model + '\x1f' +
                t.object;
        c.num = {t.p[0], t.p[1], t.p[2], t.yaw, t.add ? 0.0 : 1.0};
        if (!terrainOp(c) && failed++ == 0)
            firstErr = t.name + ": " + c.err;
    }
    return failed;
}

// The World arena sets tool of the Placement tab: a mod's arena set down in the open world over several chips.
inline void placementSetsUi() {
    Placement& pl = placement();
    ImGui::Separator();
    ImGui::Text("World arena sets");
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("A layout object of your mod (model and collision) set in the open world, over as many map "
                          "chips as it covers, streamed in and out with them. Saved in data/placement.json under "
                          "terrain; a mod places them with terrain.place(t) for each t in place.terrain.");
    bool changed = false;
    ImGui::SetNextItemWidth(100);
    ImGui::InputText("Name##setname", pl.setName, sizeof pl.setName);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    ImGui::InputText("Group##setgroup", pl.setGroup, sizeof pl.setGroup);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(130);
    ImGui::InputText("Object##setobj", pl.setObject, sizeof pl.setObject);
    if (ImGui::Button("Set it where I aim")) {
        float a[3];
        std::string how;
        if (pl.setName[0] == '\0' || pl.setGroup[0] == '\0' || pl.setObject[0] == '\0') {
            placeSay("type the set's name, its asset group and its layout object", true);
        } else if (!aimPoint(a, how)) {
            placeSay(how, true);
        } else {
            PlaceSet t;
            t.name = pl.setName;
            t.group = pl.setGroup;
            t.object = pl.setObject;
            std::copy(a, a + 3, t.p);
            auto it = std::find_if(pl.sets.begin(), pl.sets.end(), [&](const PlaceSet& o) { return o.name == t.name; });
            if (it != pl.sets.end())
                *it = t;
            else
                pl.sets.push_back(t);
            pl.setSel = static_cast<int>(
                std::find_if(pl.sets.begin(), pl.sets.end(), [&](const PlaceSet& o) { return o.name == t.name; }) -
                pl.sets.begin());
            changed = true;
            placeSay(t.name + " set at " + how, false);
        }
    }
    for (std::size_t i = 0; i < pl.sets.size(); ++i) {
        const PlaceSet& t = pl.sets[i];
        ImGui::PushID(4000 + static_cast<int>(i));
        const std::string line = t.name + ": " + t.object + " at (" + fnum(t.p[0]) + ", " + fnum(t.p[1]) + ", " +
                                 fnum(t.p[2]) + ")" + (t.add ? ", added" : ", replacing");
        if (ImGui::Selectable(line.c_str(), pl.setSel == static_cast<int>(i), 0, ImVec2(420, 0)))
            pl.setSel = static_cast<int>(i);
        ImGui::PopID();
    }
    if (pl.setSel >= 0 && pl.setSel < static_cast<int>(pl.sets.size())) {
        PlaceSet& t = pl.sets[static_cast<std::size_t>(pl.setSel)];
        if (ImGui::DragFloat3("x, y, z##setxyz", t.p, 0.25f))
            changed = true;
        if (ImGui::SliderFloat("Facing##setyaw", &t.yaw, -180.0f, 180.0f, "%.0f deg"))
            changed = true;
        if (ImGui::Checkbox("Add to the game's ground (else replace it)", &t.add))
            changed = true;
        if (ImGui::SmallButton("Delete##set")) {
            pl.sets.erase(pl.sets.begin() + pl.setSel);
            pl.setSel = pl.sets.empty() ? -1 : 0;
            changed = true;
        }
    }
    bool toggled = false;
    if (ImGui::Button(pl.setPreview ? "Stop the preview##set" : "Preview in the world##set")) {
        pl.setPreview = !pl.setPreview;
        toggled = true;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The sets stand from the next time their chips stream in: walk or fly away and back.");
    if (changed)
        pl.dirty = true;
    if (toggled || (pl.setPreview && changed)) {
        std::string err;
        const int failed = setsPreview(pl.setPreview, err);
        if (failed > 0)
            placeSay(std::to_string(failed) + " set(s) could not be placed: " + err, true);
        else if (toggled)
            placeSay(pl.setPreview ? "the sets are placed: they stand as their chips next stream in"
                                   : "the sets are taken away: the game's chips come back as they stream in",
                     false);
    }
}

// The ambient zone's look: which game area's set, its blend, and a preview of it where the player stands.
inline void ambientZoneLook(PlaceSpot& s) {
    Placement& pl = placement();
    static bool previewing = false;
    ImGui::Separator();
    // A colossus's name is the look drawn at its fight; "shrine" is its square's record.
    const auto label = [](const ::kernel::platform::AmbientNamedSet& n) {
        return std::string(n.name) +
               (std::string(n.name) == "shrine"
                    ? std::string(" (") + static_cast<char>('A' + n.area % 10) + std::to_string(n.area / 10) + ")"
                    : std::string(" (its fight)"));
    };
    std::string preview = s.use;
    for (const ::kernel::platform::AmbientNamedSet& n : ::kernel::platform::kAmbientNamedSets)
        if (s.use == n.name)
            preview = label(n);
    ImGui::SetNextItemWidth(200);
    if (ImGui::BeginCombo("Look", preview.c_str())) {
        for (const ::kernel::platform::AmbientNamedSet& n : ::kernel::platform::kAmbientNamedSets) {
            if (ImGui::Selectable(label(n).c_str(), s.use == n.name)) {
                s.use = n.name;
                pl.dirty = true;
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The fog and light the game draws at a colossus's fight, or the shrine square's.");
    ImGui::SameLine();
    char buf[16];
    std::snprintf(buf, sizeof buf, "%s", s.use.c_str());
    ImGui::SetNextItemWidth(70);
    if (ImGui::InputText("Square", buf, sizeof buf, ImGuiInputTextFlags_EnterReturnsTrue) && buf[0] != '\0') {
        s.use = buf;
        pl.dirty = true;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Any square, A0 to J9, or an area number 0 to 99; Enter to take it.");
    ImGui::SetNextItemWidth(160);
    if (ImGui::SliderFloat("Blend", &s.blend, 0.0f, 10.0f, "%.1f s"))
        pl.dirty = true;
    ImGui::SetNextItemWidth(160);
    if (ImGui::BeginCombo("Sky", s.skySet.empty() ? "the game's" : s.skySet.c_str())) {
        if (ImGui::Selectable("the game's", s.skySet.empty())) {
            s.skySet.clear();
            pl.dirty = true;
        }
        for (const char* n : ::kernel::platform::kSkySets)
            if (ImGui::Selectable(n, s.skySet == n)) {
                s.skySet = n;
                pl.dirty = true;
            }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("world: the game's sky dome alone. malus: Malus's dark sky over it. none: no dome.");
    ImGui::SameLine();
    const char* const lightningNames[] = {"the game's", "off", "on"};
    int lt = s.lightning + 1;
    ImGui::SetNextItemWidth(110);
    if (ImGui::Combo("Lightning", &lt, lightningNames, 3)) {
        s.lightning = lt - 1;
        pl.dirty = true;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("on: the storm's lightning over Malus's shrine flashes here. off: Malus's own is stopped.");
    for (auto [label, field, tip] :
         {std::tuple<const char*, std::string*, const char*>{
              "Music", &s.music,
              "A track that plays while the player is in the zone (such as M14B_01, or a colossus's name for its "
              "fight's music), \"none\" for no music, empty for the game's. Enter to take it."},
          std::tuple<const char*, std::string*, const char*>{
              "Ambient sound", &s.sound,
              "A square's ambient set (such as G2), one stream (such as Wat_amb27), \"none\" for silence, empty for "
              "the game's. Enter to take it."}}) {
        char text[64];
        std::snprintf(text, sizeof text, "%s", field->c_str());
        ImGui::SetNextItemWidth(160);
        if (ImGui::InputText(label, text, sizeof text, ImGuiInputTextFlags_EnterReturnsTrue)) {
            *field = text;
            pl.dirty = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", tip);
    }
    if (ImGui::Button("Take the look from here")) {
        ::kernel::platform::AmbientCall g;
        g.op = "get";
        g.owner = "workbench";
        if (previewing || !::kernel::platform::modAmbientRun(g) || g.out.size() < 44) {
            placeSay(previewing ? "stop the preview first: it would take the preview's look"
                                : "the look here cannot be read: " + g.err,
                     true);
        } else {
            for (int i = 0; i < 8; ++i)
                s.lookFog[i] = g.out[9 + static_cast<std::size_t>(i)];
            for (int i = 0; i < 26; ++i)
                s.lookLight[i] = g.out[18 + static_cast<std::size_t>(i)];
            s.taken = true;
            pl.dirty = true;
            placeSay("took the look drawn here (" + g.outStr.substr(0, g.outStr.find('|')) +
                         "), the game's fog volumes included",
                     false);
        }
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Stand where the game draws the look you want (such as Avion's lake) and take its fog and "
                          "light exactly, the fog volumes there included. It is saved with the zone.");
    if (s.taken) {
        ImGui::SameLine();
        ImGui::TextDisabled("fog %d,%d,%d from %.0f", static_cast<int>(s.lookFog[0]), static_cast<int>(s.lookFog[1]),
                            static_cast<int>(s.lookFog[2]), s.lookFog[3]);
        ImGui::SameLine();
        if (ImGui::SmallButton("Forget it")) {
            s.taken = false;
            pl.dirty = true;
        }
    }
    if (ImGui::Button(previewing ? "Stop the preview" : "Preview the look")) {
        ::kernel::platform::AmbientCall c;
        c.owner = "workbench";
        if (previewing) {
            c.op = "forget";
        } else {
            c.op = "set";
            c.use = s.use;
            c.blend = s.blend;
            if (!s.skySet.empty()) {
                c.look.sky = s.skySet;
                c.look.skyMask |= ::kernel::platform::AmbientLook::kSky;
            }
            if (s.lightning >= 0) {
                c.look.lightning = s.lightning;
                c.look.skyMask |= ::kernel::platform::AmbientLook::kLightning;
            }
            if (!s.music.empty()) {
                c.look.music = s.music == "none" ? std::string() : s.music;
                c.look.soundMask |= ::kernel::platform::AmbientLook::kMusic;
            }
            if (!s.sound.empty()) {
                c.look.sound = s.sound == "none" ? std::string() : s.sound;
                c.look.soundMask |= ::kernel::platform::AmbientLook::kSound;
            }
            if (s.taken) {
                using ::kernel::platform::AmbientLook;
                AmbientLook& k = c.look;
                const double* f = s.lookFog;
                for (int i = 0; i < 3; ++i)
                    k.fogColor[i] = static_cast<std::int32_t>(f[i]);
                k.fogNear = static_cast<float>(f[3]);
                k.fogFar = static_cast<float>(f[4]);
                k.fogNearRate = static_cast<float>(f[5]);
                k.fogFarRate = static_cast<float>(f[6]);
                k.fogOffset = static_cast<std::int32_t>(f[7]);
                k.fogMask = AmbientLook::kFogColor | AmbientLook::kFogNear | AmbientLook::kFogFar |
                            AmbientLook::kFogNearRate | AmbientLook::kFogFarRate | AmbientLook::kFogOffset;
                const double* l = s.lookLight;
                for (int i = 0; i < 3; ++i)
                    k.ambient[i] = static_cast<float>(l[i]);
                k.ambientOn = l[3] != 0 ? 1 : 0;
                k.lightMask = AmbientLook::kAmbient | AmbientLook::kAmbientOn;
                for (int li = 0; li < 3; ++li) {
                    const double* x = l + 5 + 7 * li;
                    k.on[li] = x[0] != 0 ? 1 : 0;
                    for (int i = 0; i < 3; ++i) {
                        k.color[li][i] = static_cast<float>(x[1 + i]);
                        k.dir[li][i] = static_cast<float>(x[4 + i]);
                    }
                    k.lightMask |= AmbientLook::lightColor(li) | AmbientLook::lightDir(li) | AmbientLook::lightOn(li);
                }
            }
        }
        if (::kernel::platform::modAmbientRun(c)) {
            previewing = !previewing;
            placeSay(previewing ? "previewing the look of " + s.use + " where you stand"
                                : "the preview stopped: the game's look again",
                     false);
        } else {
            placeSay("preview: " + c.err, true);
        }
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Blends to this look where you stand, as entering the zone will.");
    ImGui::TextDisabled("A mod blends to this look while the player stands in the zone: "
                        "ambient.zone(\"zone\", place.ambient_zone).");
}

// The water body item: its surface and current, and a preview that declares it (water.add) under the workbench's own
// name until it stops.
inline void waterBodyUi(PlaceSpot& s) {
    Placement& pl = placement();
    static bool previewing = false;
    ImGui::Separator();
    if (std::isnan(s.surface))
        s.surface = s.p[1] + 2.0f;
    bool edited = false;
    ImGui::SetNextItemWidth(160);
    if (ImGui::DragFloat("Surface", &s.surface, 0.05f, s.p[1] - 50.0f, s.p[1] + 50.0f, "%.2f"))
        edited = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The water's height in the world. The ground at the centre is %.2f.", s.p[1]);
    ImGui::SameLine();
    ImGui::TextDisabled("%.2f above the ground", s.surface - s.p[1]);
    ImGui::SetNextItemWidth(160);
    if (ImGui::SliderFloat("Current heading", &s.currentDir, 0.0f, 360.0f, "%.0f deg"))
        edited = true;
    ImGui::SetNextItemWidth(160);
    if (ImGui::SliderFloat("Current speed", &s.currentSpeed, 0.0f, 10.0f, "%.2f a second"))
        edited = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("How fast the water carries a swimmer, along the heading (0 is +z, 90 is +x). 0: still.");
    if (ImGui::Checkbox("Lake bed", &s.bedLake))
        edited = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The ground under the water takes the game's lake-bed material, so the splashes, bubbles and "
                          "sounds that depend on it play as at the game's lakes. Footsteps wading there change too.");
    if (edited)
        pl.dirty = true;
    bool toggled = false;
    if (ImGui::Button(previewing ? "Stop the preview" : "Preview the water")) {
        previewing = !previewing;
        toggled = true;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("While the preview runs the circle is water: walk the player in.");
    ::kernel::platform::WaterCall c;
    c.owner = "workbench";
    c.name = "preview";
    if (previewing && (toggled || edited)) {
        c.op = "add";
        c.body.owner = c.owner;
        c.body.name = c.name;
        c.body.kind = ::kernel::platform::WaterBody::kCircle;
        c.body.x = s.p[0];
        c.body.z = s.p[2];
        c.body.r = s.r;
        c.body.y = s.surface;
        const float dir = deg2rad(s.currentDir);
        c.body.currentX = std::sin(dir) * s.currentSpeed;
        c.body.currentZ = std::cos(dir) * s.currentSpeed;
        c.body.bedLake = s.bedLake;
        if (!::kernel::platform::modWaterRun(c)) {
            previewing = false;
            placeSay("preview: " + c.err, true);
        } else if (toggled) {
            placeSay("the circle is water now; walk the player in", false);
        }
    } else if (!previewing && toggled) {
        c.op = "remove";
        ::kernel::platform::modWaterRun(c);
        placeSay("the preview stopped: no water there", false);
    }
    ImGui::TextDisabled("A mod declares it: water.add(\"lake\", {x = place.water.x, z = place.water.z, "
                        "r = place.water.r, y = place.water.surface, current = place.water.current, "
                        "bed = place.water.bed}).");
}

inline void placementTab() {
    Placement& pl = placement();
    Bench& st = bench();
    ImGui::TextWrapped(
        "Where the fight happens. Fly the free camera (or walk), aim at a spot and press Set; the markers show what is "
        "set. Save writes data/placement.json in the mod, which its main.lua reads with json.load.");
    const std::string before = pl.mod;
    modCombo("Mod", pl.mod);
    if (pl.mod != before && !pl.mod.empty()) {
        std::string err;
        if (placementLoad(err))
            placeSay("loaded data/placement.json of " + pl.mod, false);
        else
            placeSay(err + "; start from nothing and save", false);
    }
    ImGui::BeginDisabled(pl.mod.empty());
    if (ImGui::Button("Save")) {
        std::string path, err;
        if (placementSave(path, err))
            placeSay("saved " + path, false);
        else
            placeSay("not saved: " + err, true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load")) {
        std::string err;
        if (placementLoad(err))
            placeSay("loaded data/placement.json of " + pl.mod, false);
        else
            placeSay(err, true);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::Checkbox("Markers", &pl.show);
    ImGui::SameLine();
    bool fc = ::aom::freeCam().enabled;
    if (ImGui::Checkbox("Free camera##place", &fc))
        ::aom::freeCam().enabled = fc;
    if (pl.dirty)
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.35f, 1.0f), "Changed since the last save.");
    statusLine(pl.status, pl.bad);
    ImGui::Separator();

    for (int i = 0; i < kPCount; ++i) {
        PlaceSpot& s = pl.item[i];
        ImGui::PushID(i);
        const bool selected = pl.sel == i;
        if (ImGui::Selectable(kPlaceLabels[i], selected, 0, ImVec2(150, 0)))
            pl.sel = i;
        ImGui::SameLine(160);
        if (!s.set)
            ImGui::TextDisabled("not set");
        else if (placeKind(i) == 0)
            ImGui::Text("(%.1f, %.1f, %.1f) facing %.0f%s", s.p[0], s.p[1], s.p[2], s.yaw,
                        s.ground ? "" : "  [no ground answers]");
        else if (placeKind(i) == 1)
            ImGui::Text("(%.1f, %.1f), radius %.1f%s", s.p[0], s.p[2], s.r, s.ground ? "" : "  [no ground answers]");
        else
            ImGui::Text("at (%.1f, %.1f, %.1f), fov %.0f", s.p[0], s.p[1], s.p[2], s.fov);
        ImGui::PopID();
    }
    ImGui::Separator();

    PlaceSpot& s = pl.item[pl.sel];
    ImGui::Text("%s", kPlaceLabels[pl.sel]);
    if (placeKind(pl.sel) == 2) {
        ImGui::SetNextItemWidth(160);
        ImGui::SliderFloat("Field of view", &pl.camFov, 10.0f, 90.0f, "%.0f");
        if (ImGui::Button("Set from the free camera")) {
            std::string err;
            if (placeFromView(pl.sel, err)) {
                pl.dirty = true;
                placeSay(std::string(kPlaceLabels[pl.sel]) + " set from the free camera", false);
            } else {
                placeSay(err, true);
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!s.set);
        if (ImGui::Button("Look through it")) {
            putFreeCam(s.p, s.look);
            placeSay("the free camera is at the " + std::string(kPlaceLabels[pl.sel]), false);
        }
        ImGui::EndDisabled();
        if (s.set && ImGui::SliderFloat("Its field of view", &s.fov, 10.0f, 90.0f, "%.0f"))
            pl.dirty = true;
    } else {
        if (ImGui::Button("Set where I aim")) {
            std::string how;
            if (placeFromView(pl.sel, how)) {
                pl.dirty = true;
                placeSay(std::string(kPlaceLabels[pl.sel]) + " set at " + how, false);
            } else {
                placeSay(how, true);
            }
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("With the free camera on: where its centre meets the ground. Off: the player's feet.");
        if (s.set) {
            ImGui::SameLine();
            if (ImGui::Button("Snap to the ground")) {
                if (snapItem(s))
                    placeSay("on the ground at y " + fnum(s.p[1]), false);
                else
                    placeSay("no ground answers at (" + fnum(s.p[0]) + ", " + fnum(s.p[2]) +
                                 "): it has not streamed in. Take the player there first.",
                             true);
                pl.dirty = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Take the player there"))
                startTravel(s.p[0], s.p[2]);
            float xz[2] = {s.p[0], s.p[2]};
            if (ImGui::DragFloat2("x, z", xz, 0.25f)) {
                s.p[0] = xz[0];
                s.p[2] = xz[1];
                snapItem(s);
                pl.dirty = true;
            }
            if (placeKind(pl.sel) == 0) {
                if (ImGui::SliderFloat("Facing", &s.yaw, -180.0f, 180.0f, "%.0f deg"))
                    pl.dirty = true;
                const int other = pl.sel == kPColossus ? kPPlayer : kPColossus;
                if (pl.item[other].set) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton(pl.sel == kPColossus ? "Face the player start" : "Face the colossus")) {
                        s.yaw = rad2deg(std::atan2(pl.item[other].p[0] - s.p[0], pl.item[other].p[2] - s.p[2]));
                        pl.dirty = true;
                    }
                }
            } else {
                if (ImGui::SliderFloat("Radius", &s.r, 1.0f, 300.0f, "%.1f"))
                    pl.dirty = true;
                ImGui::SameLine();
                if (ImGui::SmallButton("Radius to where I aim")) {
                    float a[3];
                    std::string how;
                    if (aimPoint(a, how)) {
                        const float d[3] = {a[0] - s.p[0], 0.0f, a[2] - s.p[2]};
                        s.r = std::max(1.0f, vlen(d));
                        pl.dirty = true;
                    } else {
                        placeSay(how, true);
                    }
                }
            }
        }
    }
    if (pl.sel == kPAmbient && s.set)
        ambientZoneLook(s);
    if (pl.sel == kPWater && s.set)
        waterBodyUi(s);
    if (s.set && ImGui::SmallButton("Clear this one")) {
        s = PlaceSpot{};
        pl.dirty = true;
    }

    if (pl.sel == kPColossus && s.set) {
        ImGui::Separator();
        ImGui::SetNextItemWidth(160);
        ImGui::SliderFloat("Preview scale", &pl.previewScale, 0.25f, 8.0f, "%.2f");
        ImGui::SameLine();
        if (ImGui::Button("Preview the colossus here")) {
            std::string err;
            if (placementPreview(st.target, err))
                placeSay("the colossus stands at the spawn spot", false);
            else
                placeSay("preview: " + err, true);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Places the workbench's colossus there, or spawns one from the mod's asset group.");
    }
    if (pl.sel == kPTrigger || pl.sel == kPArena)
        ImGui::TextDisabled(pl.sel == kPTrigger
                                ? "A mod watches it with colossus.trigger(\"fight\", place.trigger) and starts its "
                                  "fight in colossus.on_trigger."
                                : "The brain's home circle: lunges stop at it. Saved as arena and home_radius.");
    placementPathsUi();
    placementObjectsUi();
    placementSetsUi();
}

// ------------------------------------------------ the cutscene director

struct Director {
    std::string mod, name = "intro", status;
    bool bad = false, dirty = false;
    float length = 6.0f;
    int ease = 3;  // the whole path's, easeOf's kinds
    bool letterbox = true;
    float endBlend = 1.0f;
    std::vector<CamKey> keys;  // the handles of colossus points are set from the workbench's colossus when used
    int sel = -1;
    float scrub = 0.0f;
    bool playing = false, show = true, bars = false, hold = false;
    std::chrono::steady_clock::time_point last;
    // what a new key takes
    int lookMode =
        0;  // 0 ahead of the camera, 1 a node of the colossus, 2 where the centre meets the body, 3 the ground
    float lookDist = 20.0f;
    int lookNode = 12;
    bool atOnColossus = false;
    float fov = 45.0f;
    int keyEase = -1;
    // the preview through cutscene.play
    bool previewing = false, camWasOn = false;
};
inline Director& director() {
    static Director d;
    return d;
}
inline void dirSay(const std::string& text, bool bad) {
    Director& d = director();
    d.status = text;
    d.bad = bad;
    say("director: " + text);
}

constexpr const char* kEaseNames[4] = {"linear", "in", "out", "inout"};
inline int easeIndex(const std::string& n) {
    for (int i = 0; i < 4; ++i)
        if (n == kEaseNames[i])
            return i;
    return n == "smooth" ? 3 : -1;
}

inline std::vector<CamKey> boundKeys() {
    std::vector<CamKey> keys = director().keys;
    for (CamKey& k : keys)
        for (CamPoint* p : {&k.at, &k.look}) {
            p->handle = bench().target;
            p->hasLast = false;
        }
    return keys;
}
// The cut's pose at time t (the editor's own evaluation of the path cutscene.play runs).
inline bool dirEval(float t, float eye[3], float look[3], float& fov) {
    std::vector<CamKey> keys = boundKeys();
    if (!evalKeys(keys, director().ease, t, 45.0f, eye, look, fov))
        return false;
    if (fov <= 0.0f)
        fov = 45.0f;
    return true;
}
inline bool dirScrub(float t, std::string& err) {
    Director& d = director();
    d.scrub = std::max(0.0f, std::min(t, d.length));
    float eye[3], look[3], fov = 45.0f;
    if (!dirEval(d.scrub, eye, look, fov)) {
        err = d.keys.empty() ? "no keys yet" : "a key names a colossus point and no colossus is ready";
        return false;
    }
    putFreeCam(eye, look);
    return true;
}

inline void sortKeys() {
    Director& d = director();
    const float selT = d.sel >= 0 && d.sel < static_cast<int>(d.keys.size()) ? d.keys[d.sel].t : -1.0f;
    std::stable_sort(d.keys.begin(), d.keys.end(), [](const CamKey& a, const CamKey& b) { return a.t < b.t; });
    d.sel = -1;
    for (int i = 0; i < static_cast<int>(d.keys.size()); ++i)
        if (d.keys[i].t == selT)
            d.sel = i;
}

// A key from the free camera at the scrub time (replacing a key within a frame of it), or as `given` sets it.
inline int dirAddKey(const CamKey* given, int index, std::string& err) {
    Director& d = director();
    CamKey k;
    if (given != nullptr) {
        k = *given;
    } else {
        const ::aom::FreeCam& fc = ::aom::freeCam();
        if (!fc.enabled) {
            err = "turn the free camera on and frame the shot first";
            return -1;
        }
        Slot* s = slotOf(bench().target);
        const bool body = s != nullptr && s->state == State::Ready;
        k.t = d.scrub;
        k.fov = d.fov;
        k.ease = d.keyEase;
        const float eye[3] = {fc.x, fc.y, fc.z};
        if (d.atOnColossus) {
            if (!body) {
                err = "\"stand on the colossus\" needs a colossus up";
                return -1;
            }
            k.at.kind = CamPoint::Local;
            worldToLocal(*s, eye, k.at.v);
        } else {
            k.at.kind = CamPoint::World;
            std::memcpy(k.at.v, eye, sizeof eye);
        }
        float f[3];
        ::aom::freeCamForward(f);
        switch (d.lookMode) {
        case 1:
            if (!body) {
                err = "looking at a node needs a colossus up";
                return -1;
            }
            k.look.kind = CamPoint::Node;
            k.look.node = d.lookNode;
            {
                float w[3];
                if (!nodeWorld(*s, d.lookNode, w)) {
                    err = "the colossus has no node " + std::to_string(d.lookNode);
                    return -1;
                }
            }
            break;
        case 2: {
            if (!body) {
                err = "looking at the body needs a colossus up";
                return -1;
            }
            const float b[3] = {fc.x + f[0] * 400.0f, fc.y + f[1] * 400.0f, fc.z + f[2] * 400.0f};
            float hit[3];
            if (!bodyRay(s->obj, eye, b, hit, nullptr)) {
                err = "the camera's centre misses the body";
                return -1;
            }
            k.look.kind = CamPoint::Local;
            worldToLocal(*s, hit, k.look.v);
            break;
        }
        case 3: {
            float hit[3];
            std::string how;
            if (!aimPoint(hit, how)) {
                err = how;
                return -1;
            }
            k.look.kind = CamPoint::World;
            std::memcpy(k.look.v, hit, sizeof hit);
            break;
        }
        default:
            k.look.kind = CamPoint::World;
            for (int i = 0; i < 3; ++i)
                k.look.v[i] = eye[i] + f[i] * d.lookDist;
            break;
        }
    }
    if (k.t < 0.0f || !std::isfinite(k.t)) {
        err = "a key's time is 0 or more seconds";
        return -1;
    }
    if (index >= 0 && index < static_cast<int>(d.keys.size())) {
        d.keys[static_cast<std::size_t>(index)] = k;
        d.sel = index;
    } else {
        int near = -1;
        for (int i = 0; i < static_cast<int>(d.keys.size()); ++i)
            if (std::fabs(d.keys[i].t - k.t) < 0.5f / 60.0f)
                near = i;
        if (near >= 0) {
            d.keys[static_cast<std::size_t>(near)] = k;
            d.sel = near;
        } else {
            if (d.keys.size() >= 64) {
                err = "a cut holds at most 64 keys";
                return -1;
            }
            d.keys.push_back(k);
            d.sel = static_cast<int>(d.keys.size()) - 1;
        }
    }
    sortKeys();
    for (int i = 0; i < static_cast<int>(d.keys.size()); ++i)
        if (d.keys[i].t == k.t)
            d.sel = i;
    d.length = std::max(d.length, k.t);
    d.dirty = true;
    return d.sel;
}

inline std::string pointJson(const CamPoint& p) {
    switch (p.kind) {
    case CamPoint::Node:
        return "{\"node\": " + std::to_string(p.node) + ", \"offset\": " + vec3Json(p.v) + "}";
    case CamPoint::Local:
        return "{\"local\": " + vec3Json(p.v) + "}";
    case CamPoint::Player:
        return "{\"player\": true, \"offset\": " + vec3Json(p.v) + "}";
    default:
        return vec3Json(p.v);
    }
}
inline std::string pointLua(const CamPoint& p) {
    switch (p.kind) {
    case CamPoint::Node:
        return "{node = " + std::to_string(p.node) + ", offset = " + vec3Lua(p.v) + "}";
    case CamPoint::Local:
        return "{[\"local\"] = " + vec3Lua(p.v) + "}";
    case CamPoint::Player:
        return "{player = true, offset = " + vec3Lua(p.v) + "}";
    default:
        return vec3Lua(p.v);
    }
}
inline std::string pointText(const CamPoint& p) {
    char b[96];
    switch (p.kind) {
    case CamPoint::Node:
        std::snprintf(b, sizeof b, "node %d", p.node);
        break;
    case CamPoint::Local:
        std::snprintf(b, sizeof b, "body (%.1f, %.1f, %.1f)", p.v[0], p.v[1], p.v[2]);
        break;
    case CamPoint::Player:
        std::snprintf(b, sizeof b, "player");
        break;
    default:
        std::snprintf(b, sizeof b, "(%.1f, %.1f, %.1f)", p.v[0], p.v[1], p.v[2]);
        break;
    }
    return b;
}

inline std::string directorJson() {
    const Director& d = director();
    std::string o = "{\n  \"format\": 1,\n  \"name\": " + strLit(d.name) + ",\n  \"length\": " + fnum(d.length) +
                    ",\n  \"ease\": " + strLit(kEaseNames[std::clamp(d.ease, 0, 3)]) +
                    ",\n  \"letterbox\": " + (d.letterbox ? "true" : "false") +
                    ",\n  \"end_blend\": " + fnum(d.endBlend) + ",\n  \"keys\": [";
    for (std::size_t i = 0; i < d.keys.size(); ++i) {
        const CamKey& k = d.keys[i];
        o += std::string(i == 0 ? "\n" : ",\n") + "    {\"t\": " + fnum(k.t) + ", \"at\": " + pointJson(k.at) +
             ", \"look\": " + pointJson(k.look);
        if (k.fov > 0.0f)
            o += ", \"fov\": " + fnum(k.fov);
        if (k.ease >= 0)
            o += ", \"ease\": " + strLit(kEaseNames[std::clamp(k.ease, 0, 3)]);
        o += "}";
    }
    return o + "\n  ]\n}\n";
}
inline std::string directorLua() {
    const Director& d = director();
    std::string o = "{mod = " + strLit(d.mod) + ", name = " + strLit(d.name) + ", length = " + fnum(d.length) +
                    ", ease = " + strLit(kEaseNames[std::clamp(d.ease, 0, 3)]) +
                    ", letterbox = " + (d.letterbox ? "true" : "false") + ", end_blend = " + fnum(d.endBlend) +
                    ", scrub = " + fnum(d.scrub) + ", keys = {";
    for (std::size_t i = 0; i < d.keys.size(); ++i) {
        const CamKey& k = d.keys[i];
        o += std::string(i == 0 ? "" : ", ") + "{t = " + fnum(k.t) + ", at = " + pointLua(k.at) +
             ", look = " + pointLua(k.look);
        if (k.fov > 0.0f)
            o += ", fov = " + fnum(k.fov);
        if (k.ease >= 0)
            o += ", ease = " + strLit(kEaseNames[std::clamp(k.ease, 0, 3)]);
        o += "}";
    }
    return o + "}}";
}

inline bool directorSave(std::string& path, std::string& err) {
    Director& d = director();
    if (d.mod.empty()) {
        err = "choose the mod to save into";
        return false;
    }
    if (!validName(d.name)) {
        err = "a cut's name is 1 to 40 letters, digits, _ and -";
        return false;
    }
    if (d.keys.empty()) {
        err = "drop at least one key first";
        return false;
    }
    const std::string rel = "cutscenes/" + d.name + ".json";
    if (!::kernel::platform::modsWriteDataText(d.mod, rel, directorJson(), err))
        return false;
    std::filesystem::path p;
    std::string e2;
    if (::kernel::platform::modsDataFile(d.mod, rel, p, e2)) {
        const std::u8string u = p.u8string();
        path.assign(u.begin(), u.end());
    }
    d.dirty = false;
    return true;
}

inline bool readPoint(const std::map<std::string, ModJsonLeaf>& f, const std::string& b, CamPoint& p) {
    auto get = [&](const std::string& k, float& v) {
        auto it = f.find(k);
        if (it == f.end() || it->second.isStr)
            return false;
        v = static_cast<float>(it->second.num);
        return true;
    };
    auto v3 = [&](const std::string& k) {
        bool all = true;
        for (int i = 0; i < 3; ++i) {
            p.v[i] = 0.0f;
            all = get(k + "." + std::to_string(i + 1), p.v[i]) && all;
        }
        return all;
    };
    p = CamPoint{};
    auto str = f.find(b);
    if (str != f.end() && str->second.isStr && str->second.text == "player") {
        p.kind = CamPoint::Player;
        return true;
    }
    if (v3(b)) {
        p.kind = CamPoint::World;
        return true;
    }
    float node = 0;
    if (get(b + ".node", node)) {
        p.kind = CamPoint::Node;
        p.node = static_cast<int>(node);
        v3(b + ".offset");
        return true;
    }
    if (v3(b + ".local")) {
        p.kind = CamPoint::Local;
        return true;
    }
    if (f.count(b + ".player") != 0) {
        p.kind = CamPoint::Player;
        v3(b + ".offset");
        return true;
    }
    return false;
}

inline bool directorLoad(const std::string& name, std::string& err) {
    Director& d = director();
    if (!validName(name)) {
        err = "a cut's name is 1 to 40 letters, digits, _ and -";
        return false;
    }
    std::map<std::string, ModJsonLeaf> f;
    if (!::kernel::platform::modsReadDataJson(d.mod, "cutscenes/" + name + ".json", f, err))
        return false;
    auto get = [&](const std::string& k, float& v) {
        auto it = f.find(k);
        if (it == f.end() || it->second.isStr)
            return false;
        v = static_cast<float>(it->second.num);
        return true;
    };
    std::vector<CamKey> keys;
    for (int i = 1; i <= 64; ++i) {
        const std::string b = "keys." + std::to_string(i);
        CamKey k;
        if (!get(b + ".t", k.t))
            break;
        if (!readPoint(f, b + ".at", k.at) || !readPoint(f, b + ".look", k.look)) {
            err = "key " + std::to_string(i) + "'s at or look names nothing";
            return false;
        }
        get(b + ".fov", k.fov);
        auto e = f.find(b + ".ease");
        k.ease = e != f.end() && e->second.isStr ? easeIndex(e->second.text) : -1;
        keys.push_back(k);
    }
    if (keys.empty()) {
        err = "cutscenes/" + name + ".json has no keys";
        return false;
    }
    d.name = name;
    d.keys = keys;
    d.length = keys.back().t;
    get("length", d.length);
    auto e = f.find("ease");
    d.ease = e != f.end() && e->second.isStr && easeIndex(e->second.text) >= 0 ? easeIndex(e->second.text) : 3;
    auto lb = f.find("letterbox");
    d.letterbox = lb == f.end() || lb->second.num != 0.0;
    d.endBlend = 1.0f;
    get("end_blend", d.endBlend);
    d.sel = 0;
    d.scrub = 0.0f;
    d.dirty = false;
    sortKeys();
    return true;
}

inline std::vector<std::string> savedCuts(const std::string& mod) {
    std::vector<std::string> out;
    std::filesystem::path dir;
    std::string err;
    if (mod.empty() || !::kernel::platform::modsDataFile(mod, "cutscenes", dir, err))
        return out;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
        const std::u8string u = e.path().filename().u8string();
        std::string n(u.begin(), u.end());
        if (n.size() > 5 && n.compare(n.size() - 5, 5, ".json") == 0 && validName(n.substr(0, n.size() - 5)))
            out.push_back(n.substr(0, n.size() - 5));
    }
    std::sort(out.begin(), out.end());
    return out;
}

inline bool directorPreview(std::string& err) {
    Director& d = director();
    std::string path;
    if (!directorSave(path, err))
        return false;
    ::aom::FreeCam& fc = ::aom::freeCam();
    d.camWasOn = fc.enabled;
    fc.enabled = false;
    d.playing = false;
    if (d.bars) {
        ::gamecore::setDemoBar(0.0f, 0.0f);
        d.bars = false;
    }
    if (::aom::dbg::gameTransportPaused()) {
        ::aom::dbg::gameTransportSetPaused(false);
        say("director: the game was paused; resumed for the preview");
    }
    ::kernel::platform::modCutscenePreview(d.mod, d.name, bench().target);
    d.previewing = true;
    return true;
}

// Q9 (a choice): while editing, the colossus is held in its motion at its frame and its brain paused.
inline void dirHold(bool on) {
    Director& d = director();
    d.hold = on;
    Slot* s = slotOf(bench().target);
    if (s == nullptr || s->state != State::Ready)
        return;
    s->brainPaused = on;
    if (!on)
        return;
    ColossusCall ms;
    ms.op = "motion_state";
    ms.handle = s->handle;
    std::string err;
    if (dispatch(ms) && !ms.outStr.empty() && !ms.out.empty())
        holdMotionFrame(*s, ms.outStr, static_cast<float>(ms.out[0]), err);
}

inline void directorFrame() {
    Director& d = director();
    if (d.previewing) {
        const std::string pv = ::kernel::platform::modCutscenePreviewState();
        if (pv == "done" || pv.rfind("failed", 0) == 0) {
            d.previewing = false;
            ::aom::freeCam().enabled = d.camWasOn;
            dirSay(pv == "done" ? "preview ended: " + std::to_string(cut().keysHit) + " of " +
                                      std::to_string(d.keys.size()) + " keys reached"
                                : "preview " + pv,
                   pv != "done");
        }
    }
    if (d.playing) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::min(0.1f, std::chrono::duration<float>(now - d.last).count());
        d.last = now;
        std::string err;
        if (d.scrub + dt >= d.length) {
            d.playing = false;
            dirScrub(d.length, err);
        } else {
            dirScrub(d.scrub + dt, err);
        }
    }
    if (!d.show || d.keys.empty() || d.previewing)
        return;
    // The path the eye takes, then each key as a small camera.
    auto& dd = ::manager::debugDraw();
    float prev[3] = {0, 0, 0}, eye[3], look[3], fov = 45.0f;
    bool have = false;
    const int n = 64;
    for (int i = 0; i <= n; ++i) {
        if (!dirEval(d.length * static_cast<float>(i) / static_cast<float>(n), eye, look, fov))
            break;
        if (have)
            dd.line(prev, eye, 0xFFFFFF40u);
        std::memcpy(prev, eye, sizeof eye);
        have = true;
    }
    std::vector<CamKey> keys = boundKeys();
    for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
        float a[3], l[3];
        if (resolvePoint(keys[i].at, a) && resolvePoint(keys[i].look, l))
            drawCamera(a, l, keys[i].fov > 0.0f ? keys[i].fov : 45.0f, i == d.sel ? 0xFF00FFFFu : 0xFFFFFFFFu, 3.0f);
    }
}

inline void directorTab() {
    Director& d = director();
    Bench& st = bench();
    Slot* s = slotOf(st.target);
    const bool body = s != nullptr && s->state == State::Ready;
    ImGui::TextWrapped(
        "A camera cut for the mod's cutscenes. Fly the free camera, frame a shot, set the time and press Drop a key; "
        "drag Time to scrub. Save writes data/cutscenes/<name>.json; the mod plays it with "
        "cutscene.play(cutscene.load(name, {colossus = h})). Preview plays it the same way.");
    modCombo("Mod##dir", d.mod);
    char nameBuf[48];
    std::snprintf(nameBuf, sizeof nameBuf, "%s", d.name.c_str());
    ImGui::SetNextItemWidth(160);
    if (ImGui::InputText("Name", nameBuf, sizeof nameBuf)) {
        d.name = nameBuf;
        d.dirty = true;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(d.mod.empty());
    if (ImGui::Button("Save##dir")) {
        std::string path, err;
        if (directorSave(path, err))
            dirSay("saved " + path, false);
        else
            dirSay("not saved: " + err, true);
    }
    ImGui::SameLine();
    if (ImGui::BeginCombo("##open", "Open...", ImGuiComboFlags_NoPreview)) {
        const std::vector<std::string> cuts = savedCuts(d.mod);
        if (cuts.empty())
            ImGui::TextDisabled("no saved cut in data/cutscenes/");
        for (const std::string& c : cuts)
            if (ImGui::Selectable(c.c_str())) {
                std::string err;
                if (directorLoad(c, err))
                    dirSay("opened " + c, false);
                else
                    dirSay(err, true);
            }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (d.dirty)
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.35f, 1.0f), "Changed since the last save.");
    statusLine(d.status, d.bad);
    if (!body)
        ImGui::TextDisabled("No colossus is up: keys can stand and look at world points only.");
    ImGui::Separator();

    // ---- the cut
    ImGui::SetNextItemWidth(140);
    if (ImGui::DragFloat("Length (s)", &d.length, 0.05f, 0.1f, 120.0f, "%.2f")) {
        if (!d.keys.empty())
            d.length = std::max(d.length, d.keys.back().t);
        d.dirty = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100);
    if (ImGui::Combo("Path ease", &d.ease, kEaseNames, 4))
        d.dirty = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Bars", &d.letterbox))
        d.dirty = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The game's black bars while the cut plays.");
    ImGui::SetNextItemWidth(140);
    if (ImGui::DragFloat("Blend back (s)", &d.endBlend, 0.05f, 0.0f, 10.0f, "%.2f"))
        d.dirty = true;

    // ---- the timeline: the scrub slider, the keys as marks under it
    ImGui::Separator();
    if (ImGui::Button(d.playing ? "Stop" : "Play")) {
        d.playing = !d.playing && !d.keys.empty();
        if (d.playing && d.scrub >= d.length - 1e-3f)
            d.scrub = 0.0f;
        d.last = std::chrono::steady_clock::now();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    float t = d.scrub;
    if (ImGui::SliderFloat("##time", &t, 0.0f, d.length, "Time %.2f s")) {
        d.playing = false;
        std::string err;
        if (!dirScrub(t, err)) {
            d.scrub = t;
            dirSay(err, true);
        }
    }
    {
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = 14.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + h), IM_COL32(40, 40, 40, 255));
        for (int i = 0; i < static_cast<int>(d.keys.size()); ++i) {
            const float x = p0.x + w * (d.length > 0 ? d.keys[i].t / d.length : 0.0f);
            dl->AddTriangleFilled(ImVec2(x, p0.y + 1), ImVec2(x - 5, p0.y + h - 1), ImVec2(x + 5, p0.y + h - 1),
                                  i == d.sel ? IM_COL32(255, 220, 0, 255) : IM_COL32(220, 220, 220, 255));
        }
        const float sx = p0.x + w * (d.length > 0 ? d.scrub / d.length : 0.0f);
        dl->AddLine(ImVec2(sx, p0.y), ImVec2(sx, p0.y + h), IM_COL32(80, 200, 255, 255), 2.0f);
        ImGui::InvisibleButton("##marks", ImVec2(w, h));
        if (ImGui::IsItemClicked() && d.length > 0) {
            const float at = (ImGui::GetMousePos().x - p0.x) / w * d.length;
            int best = -1;
            for (int i = 0; i < static_cast<int>(d.keys.size()); ++i)
                if (std::fabs(d.keys[i].t - at) < d.length * 0.03f &&
                    (best < 0 || std::fabs(d.keys[i].t - at) < std::fabs(d.keys[best].t - at)))
                    best = i;
            std::string err;
            if (best >= 0) {
                d.sel = best;
                dirScrub(d.keys[best].t, err);
            } else {
                dirScrub(at, err);
            }
        }
    }
    bool bars = d.bars;
    if (ImGui::Checkbox("Show the bars while editing", &bars)) {
        d.bars = bars;
        ::gamecore::setDemoBar(bars ? 1.0f : 0.0f, 0.3f);
    }
    ImGui::SameLine();
    bool hold = d.hold;
    if (ImGui::Checkbox("Hold the colossus", &hold))
        dirHold(hold);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Pauses its brain and holds its motion at the frame it is on (the Motions section picks "
                          "another), so the keys on its body stay put while you scrub.");
    ImGui::SameLine();
    ImGui::Checkbox("Draw the path", &d.show);

    // ---- a new key
    ImGui::Separator();
    static const char* const kLook[] = {"ahead of the camera", "a node of the colossus", "the body under the centre",
                                        "the ground under the centre"};
    ImGui::SetNextItemWidth(220);
    ImGui::Combo("Looks at", &d.lookMode, kLook, 4);
    if (d.lookMode == 0) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100);
        ImGui::DragFloat("Distance", &d.lookDist, 0.5f, 1.0f, 400.0f, "%.0f");
    } else if (d.lookMode == 1) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100);
        ImGui::InputInt("Node", &d.lookNode);
        d.lookNode = std::max(0, d.lookNode);
    }
    ImGui::Checkbox("Stands on the colossus (moves with it)", &d.atOnColossus);
    ImGui::SetNextItemWidth(140);
    ImGui::SliderFloat("Field of view##key", &d.fov, 10.0f, 90.0f, "%.0f");
    ImGui::SameLine();
    static const char* const kKeyEase[] = {"the path's", "linear", "in", "out", "inout"};
    int ke = d.keyEase + 1;
    ImGui::SetNextItemWidth(110);
    if (ImGui::Combo("Ease to the next", &ke, kKeyEase, 5))
        d.keyEase = ke - 1;
    if (ImGui::Button(("Drop a key at " + fnum(d.scrub) + " s").c_str())) {
        std::string err;
        const int i = dirAddKey(nullptr, -1, err);
        if (i >= 0)
            dirSay("key " + std::to_string(i + 1) + " at " + fnum(d.keys[i].t) + " s", false);
        else
            dirSay(err, true);
    }

    // ---- the keys
    if (!d.keys.empty() && ImGui::BeginTable("keys", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 22);
        ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 48);
        ImGui::TableSetupColumn("Stands at");
        ImGui::TableSetupColumn("Looks at");
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableHeadersRow();
        int remove = -1;
        for (int i = 0; i < static_cast<int>(d.keys.size()); ++i) {
            const CamKey& k = d.keys[i];
            ImGui::PushID(1000 + i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Selectable(std::to_string(i + 1).c_str(), d.sel == i, ImGuiSelectableFlags_SpanAllColumns)) {
                d.sel = i;
                std::string err;
                dirScrub(k.t, err);
            }
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", k.t);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(pointText(k.at).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(pointText(k.look).c_str());
            ImGui::TableNextColumn();
            if (ImGui::SmallButton("Retake")) {
                std::string err;
                const float keepT = k.t;
                const float scrub = d.scrub;
                d.scrub = keepT;
                if (dirAddKey(nullptr, i, err) < 0)
                    dirSay(err, true);
                else
                    dirSay("key " + std::to_string(i + 1) + " retaken from the free camera", false);
                d.scrub = scrub;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Delete"))
                remove = i;
            ImGui::PopID();
        }
        ImGui::EndTable();
        if (remove >= 0) {
            d.keys.erase(d.keys.begin() + remove);
            d.sel = std::min(d.sel, static_cast<int>(d.keys.size()) - 1);
            d.dirty = true;
            dirSay("key " + std::to_string(remove + 1) + " deleted", false);
        }
    }
    if (d.sel >= 0 && d.sel < static_cast<int>(d.keys.size())) {
        CamKey& k = d.keys[d.sel];
        ImGui::Text("Key %d", d.sel + 1);
        ImGui::SetNextItemWidth(120);
        if (ImGui::DragFloat("Time##sel", &k.t, 0.02f, 0.0f, 120.0f, "%.2f s")) {
            k.t = std::max(0.0f, k.t);
            d.length = std::max(d.length, k.t);
            sortKeys();
            d.dirty = true;
        }
        ImGui::SameLine();
        float fov = k.fov > 0.0f ? k.fov : 45.0f;
        ImGui::SetNextItemWidth(120);
        if (ImGui::SliderFloat("Field of view##sel", &fov, 10.0f, 90.0f, "%.0f")) {
            k.fov = fov;
            d.dirty = true;
        }
        if (d.sel < static_cast<int>(d.keys.size())) {
            int e = d.keys[d.sel].ease + 1;
            ImGui::SameLine();
            ImGui::SetNextItemWidth(110);
            if (ImGui::Combo("Ease##sel", &e, kKeyEase, 5)) {
                d.keys[d.sel].ease = e - 1;
                d.dirty = true;
            }
        }
    }

    // ---- the preview
    ImGui::Separator();
    ImGui::BeginDisabled(d.keys.empty() || d.mod.empty() || d.previewing);
    if (ImGui::Button("Save and preview through cutscene.play")) {
        std::string err;
        if (directorPreview(err))
            dirSay("preview queued: the mod plays it on the next tick", false);
        else
            dirSay("preview: " + err, true);
    }
    ImGui::EndDisabled();
    if (d.previewing) {
        const Cutscene& k = cut();
        ImGui::Text("Playing: %.2f of %.2f s, %d of %zu keys reached", static_cast<float>(k.camFrame) / 60.0f, d.length,
                    k.keysHit, d.keys.size());
        ImGui::ProgressBar(d.length > 0 ? std::min(1.0f, static_cast<float>(k.camFrame) / 60.0f / d.length) : 0.0f);
        ImGui::TextDisabled("Start skips it, as in play.");
    }
}

// ------------------------------------------------ once a frame

inline void sceneFrame() {
    tickTravel();
    placementMarkers();
    directorFrame();
}

// ------------------------------------------------ the Lua side (workbench.placement ... workbench.director_load)

// c.str: the calling mod, a line of the op's own text, then a table in the brain's wire form (empty: none).
inline bool splitCall(const std::string& s, std::string& mod, std::string& extra, std::string& wire) {
    const std::size_t a = s.find('\n');
    if (a == std::string::npos)
        return false;
    const std::size_t b = s.find('\n', a + 1);
    if (b == std::string::npos)
        return false;
    mod = s.substr(0, a);
    extra = s.substr(a + 1, b - a - 1);
    wire = s.substr(b + 1);
    return true;
}
inline bool wireNum(const BNode* n, float& v) {
    if (n == nullptr || n->kind != BNode::Num)
        return false;
    v = static_cast<float>(n->num);
    return true;
}
inline bool wireVec(const BNode* n, float v[3]) {
    if (n == nullptr || n->kind != BNode::Tab)
        return false;
    for (int i = 0; i < 3; ++i) {
        auto it = n->items.find(i + 1);
        const BNode* e = it != n->items.end() ? &it->second : n->get(i == 0 ? "x" : i == 1 ? "y" : "z");
        if (!wireNum(e, v[i]))
            return false;
    }
    return true;
}
inline bool wirePoint(const BNode* n, CamPoint& p, std::string& err) {
    p = CamPoint{};
    if (n == nullptr) {
        err = "missing";
        return false;
    }
    if (n->kind == BNode::Str && n->str == "player") {
        p.kind = CamPoint::Player;
        return true;
    }
    if (n->kind != BNode::Tab) {
        err = "must be {x, y, z}, {node =, offset =}, {[\"local\"] =} or \"player\"";
        return false;
    }
    if (n->items.count(1) != 0) {
        p.kind = CamPoint::World;
        if (!wireVec(n, p.v))
            return err = "{x, y, z} needs three numbers", false;
        return true;
    }
    float node = 0;
    if (wireNum(n->get("node"), node)) {
        p.kind = CamPoint::Node;
        p.node = static_cast<int>(node);
        wireVec(n->get("offset"), p.v);
        return true;
    }
    if (n->get("local") != nullptr) {
        p.kind = CamPoint::Local;
        if (!wireVec(n->get("local"), p.v))
            return err = "local needs three numbers", false;
        return true;
    }
    if (n->get("player") != nullptr) {
        p.kind = CamPoint::Player;
        wireVec(n->get("offset"), p.v);
        return true;
    }
    err = "names nothing";
    return false;
}

// One placement item from a table: a spot {x, z [, y] [, yaw]}, a circle {x, z, r [, y]}, a camera {at, look [, fov]};
// a spot or circle without y is put on the ground, unless snap = false.
inline bool wirePlace(int item, const BNode& n, std::string& err) {
    PlaceSpot& s = placement().item[item];
    PlaceSpot v = s;
    if (placeKind(item) == 2) {
        if (!wireVec(n.get("at"), v.p) || !wireVec(n.get("look"), v.look))
            return err = std::string(kPlaceKeys[item]) + " needs at and look as {x, y, z}", false;
        wireNum(n.get("fov"), v.fov);
    } else {
        if (!wireNum(n.get("x"), v.p[0]) || !wireNum(n.get("z"), v.p[2]))
            return err = std::string(kPlaceKeys[item]) + " needs x and z", false;
        const bool hasY = wireNum(n.get("y"), v.p[1]);
        const BNode* snap = n.get("snap");
        const bool doSnap = !hasY && !(snap != nullptr && snap->kind == BNode::Bool && !snap->flag);
        v.ground = doSnap ? snapItem(v) : hasY;
        if (placeKind(item) == 0)
            wireNum(n.get("yaw"), v.yaw);
        else if (!wireNum(n.get("r"), v.r) && v.r <= 0.0f)
            return err = std::string(kPlaceKeys[item]) + " needs r", false;
        if (item == kPAmbient) {
            const BNode* use = n.get("use");
            if (use != nullptr && use->kind == BNode::Str)
                v.use = use->str;
            wireNum(n.get("blend"), v.blend);
        }
        if (item == kPWater) {
            if (!wireNum(n.get("surface"), v.surface) && std::isnan(v.surface))
                v.surface = v.p[1] + 2.0f;
            const BNode* cur = n.get("current");
            if (cur != nullptr && cur->kind == BNode::Tab) {
                wireNum(cur->get("dir"), v.currentDir);
                wireNum(cur->get("speed"), v.currentSpeed);
            }
            const BNode* bed = n.get("bed");
            v.bedLake = bed != nullptr && bed->kind == BNode::Str && bed->str == "lake";
        }
    }
    v.set = true;
    s = v;
    placement().dirty = true;
    return true;
}

// One world object from a table: {id = "<stage>#<row>", hide | x, y, z [, rot] | broken} or placed.add's fields.
inline bool wireObj(const BNode& n, PlaceObj& o, std::string& err) {
    o = PlaceObj{};
    auto str = [&](const char* k, std::string& v) {
        const BNode* s = n.get(k);
        if (s == nullptr)
            return true;
        if (s->kind != BNode::Str)
            return false;
        v = s->str;
        return true;
    };
    if (!str("id", o.id) || !str("object", o.object) || !str("part", o.part) || !str("group", o.group))
        return err = "id, object, part and group are names", false;
    if (o.id.empty() == o.object.empty())
        return err = "a world object has an id (one of the game's) or an object (one to add)", false;
    if (!o.id.empty() && o.id.rfind('#') == std::string::npos)
        return err = o.id + " is not a game object's id (placed.near lists them)", false;
    float v = 0;
    if (wireNum(n.get("index"), v))
        o.index = static_cast<int>(v);
    if (wireNum(n.get("stage"), v))
        o.stage = static_cast<int>(v);
    const bool x = wireNum(n.get("x"), o.p[0]), y = wireNum(n.get("y"), o.p[1]), z = wireNum(n.get("z"), o.p[2]);
    if ((x || y || z) && !(x && y && z))
        return err = "a world object's place needs x, y and z", false;
    o.hasPos = x;
    if (!o.object.empty() && !o.hasPos)
        return err = "an added object needs x, y and z", false;
    o.hasRot = wireVec(n.get("rot"), o.rot);
    wireNum(n.get("scale"), o.scale);
    const BNode* h = n.get("hide");
    o.hide = h != nullptr && h->kind == BNode::Bool && h->flag;
    const BNode* b = n.get("broken");
    o.broken = b != nullptr && b->kind == BNode::Bool && b->flag;
    if (!o.id.empty() && !o.hide && !o.hasPos && !o.broken)
        return err = o.id + ": hide, x, y and z, or broken", false;
    return true;
}

inline bool wireKey(const BNode& n, CamKey& k, std::string& err) {
    Director& d = director();
    float t = d.scrub;
    wireNum(n.get("t"), t);
    k.t = t;
    std::string e;
    if (!wirePoint(n.get("at"), k.at, e))
        return err = "a key's at " + e, false;
    if (!wirePoint(n.get("look"), k.look, e))
        return err = "a key's look " + e, false;
    k.fov = -1.0f;
    wireNum(n.get("fov"), k.fov);
    const BNode* ease = n.get("ease");
    k.ease = ease != nullptr && ease->kind == BNode::Str ? easeIndex(ease->str) : -1;
    if (ease != nullptr && k.ease < 0)
        return err = "a key's ease is linear, in, out or inout", false;
    return true;
}

// The Lua ops; false with c.err set. handled: the op is one of these.
inline bool sceneOp(ColossusCall& c, bool& handled) {
    handled = true;
    const std::string& op = c.op;
    std::string mod, extra, wire, err;
    if (op.rfind("wb_placement", 0) != 0 && op != "wb_place" && op.rfind("wb_director", 0) != 0 && op != "wb_camera") {
        handled = false;
        return false;
    }
    if (!splitCall(c.str, mod, extra, wire)) {
        c.err = "bad call";
        return false;
    }
    BNode n;
    if (!wire.empty()) {
        std::size_t i = 0;
        if (!bparse(wire, i, n, err, 0)) {
            c.err = err;
            return false;
        }
    }
    if (op == "wb_camera") {
        ::aom::FreeCam& fc = ::aom::freeCam();
        if (n.kind == BNode::Tab) {
            float v = 0;
            if (wireNum(n.get("x"), v))
                fc.x = v;
            if (wireNum(n.get("y"), v))
                fc.y = v;
            if (wireNum(n.get("z"), v))
                fc.z = v;
            if (wireNum(n.get("yaw"), v))
                fc.yaw = deg2rad(v);
            if (wireNum(n.get("pitch"), v))
                fc.pitch = std::max(-1.553f, std::min(1.553f, deg2rad(v)));
            fc.inited = true;
        }
        c.outStr = "{x = " + fnum(fc.x) + ", y = " + fnum(fc.y) + ", z = " + fnum(fc.z) +
                   ", yaw = " + fnum(rad2deg(fc.yaw)) + ", pitch = " + fnum(rad2deg(fc.pitch)) +
                   ", on = " + (fc.enabled ? "true" : "false") + "}";
        return true;
    }
    if (op.rfind("wb_place", 0) == 0) {
        Placement& pl = placement();
        if (pl.mod != mod) {
            pl = Placement{};
            pl.mod = mod;
        }
        if (op == "wb_placement") {
            if (n.kind == BNode::Tab)
                for (int i = 0; i < kPCount; ++i) {
                    const BNode* it = n.get(kPlaceKeys[i]);
                    if (it == nullptr)
                        continue;
                    if (it->kind == BNode::Bool && !it->flag) {
                        pl.item[i] = PlaceSpot{};
                        continue;
                    }
                    if (it->kind != BNode::Tab || !wirePlace(i, *it, err)) {
                        c.err = err.empty() ? std::string(kPlaceKeys[i]) + " must be a table or false" : err;
                        return false;
                    }
                }
            if (const BNode* ps = n.kind == BNode::Tab ? n.get("paths") : nullptr) {
                if (ps->kind != BNode::Tab) {
                    c.err = "paths is a table of named paths";
                    return false;
                }
                for (const auto& kv : ps->fields) {
                    if (!validName(kv.first)) {
                        c.err = "paths." + kv.first + ": a path's name is letters, digits, _ and -";
                        return false;
                    }
                    auto at = std::find_if(pl.paths.begin(), pl.paths.end(),
                                           [&](const PlacePath& q) { return q.name == kv.first; });
                    if (kv.second.kind == BNode::Bool && !kv.second.flag) {
                        if (at != pl.paths.end())
                            pl.paths.erase(at);
                        continue;
                    }
                    PathRun r;
                    if (!pathFromNode(kv.second, r, err)) {
                        c.err = "paths." + kv.first + ": " + err;
                        return false;
                    }
                    PlacePath pp;
                    pp.name = kv.first;
                    pp.loop = r.loop;
                    for (const auto& q : r.pts) {
                        std::array<float, 3> g = {q[0], 0.0f, q[1]};
                        groundY(g[0], g[2], g[1]);
                        pp.pts.push_back(g);
                    }
                    if (at != pl.paths.end())
                        *at = pp;
                    else
                        pl.paths.push_back(pp);
                }
                pl.pathSel = pl.paths.empty() ? -1 : 0;
                pl.pointSel = -1;
                pl.dirty = true;
            }
            if (const BNode* os = n.kind == BNode::Tab ? n.get("objects") : nullptr) {
                std::vector<PlaceObj> list;
                if (os->kind == BNode::Tab) {
                    const std::vector<const BNode*> items = os->list();
                    for (std::size_t i = 0; i < items.size(); ++i) {
                        PlaceObj o;
                        if (items[i]->kind != BNode::Tab || !wireObj(*items[i], o, err)) {
                            c.err = "objects[" + std::to_string(i + 1) + "]: " + (err.empty() ? "a table" : err);
                            return false;
                        }
                        list.push_back(o);
                    }
                } else if (!(os->kind == BNode::Bool && !os->flag)) {
                    c.err = "objects is a list of world objects, or false";
                    return false;
                }
                pl.objects = list;
                pl.objSel = pl.objects.empty() ? -1 : 0;
                pl.dirty = true;
            }
        } else if (op == "wb_place") {
            const int item = placeIndex(extra);
            if (item < 0) {
                c.err = "no placement item " + extra +
                        " (colossus, player, arena, trigger, ambient_zone, intro_camera, death_camera)";
                return false;
            }
            if (n.kind == BNode::Tab) {
                if (!wirePlace(item, n, err)) {
                    c.err = err;
                    return false;
                }
            } else if (!placeFromView(item, err)) {
                c.err = err;
                return false;
            } else {
                pl.dirty = true;
            }
            say("placement: " + std::string(kPlaceKeys[item]) + " set (" + fnum(pl.item[item].p[0]) + ", " +
                fnum(pl.item[item].p[1]) + ", " + fnum(pl.item[item].p[2]) + ")" +
                (placeKind(item) == 2 || pl.item[item].ground ? "" : ", no ground answers there"));
        } else if (op == "wb_placement_save") {
            std::string path;
            if (!placementSave(path, err)) {
                c.err = err;
                return false;
            }
            say("placement: saved " + path);
            c.outStr = strLit(path);
            return true;
        } else if (op == "wb_placement_load") {
            if (!placementLoad(err)) {
                c.err = err;
                return false;
            }
            say("placement: loaded data/placement.json of " + mod);
        } else if (op == "wb_placement_preview") {
            if (!placementPreview(c.handle, err)) {
                c.err = err;
                return false;
            }
        } else {
            c.err = "no operation named " + op;
            return false;
        }
        c.outStr = placementLua();
        return true;
    }
    // the director
    Director& d = director();
    if (d.mod != mod) {
        d = Director{};
        d.mod = mod;
    }
    if (op == "wb_director") {
        if (n.kind == BNode::Tab) {
            const BNode* v = n.get("name");
            if (v != nullptr) {
                if (v->kind != BNode::Str || !validName(v->str)) {
                    c.err = "name is 1 to 40 letters, digits, _ and -";
                    return false;
                }
                d.name = v->str;
            }
            float f = 0;
            if (wireNum(n.get("length"), f))
                d.length = std::max(0.1f, f);
            if (wireNum(n.get("end_blend"), f))
                d.endBlend = std::max(0.0f, f);
            if (wireNum(n.get("colossus"), f))
                bench().target = static_cast<int>(f);
            v = n.get("ease");
            if (v != nullptr) {
                if (v->kind != BNode::Str || easeIndex(v->str) < 0) {
                    c.err = "ease is linear, in, out or inout";
                    return false;
                }
                d.ease = easeIndex(v->str);
            }
            v = n.get("letterbox");
            if (v != nullptr && v->kind == BNode::Bool)
                d.letterbox = v->flag;
            v = n.get("keys");
            if (v != nullptr) {
                std::vector<CamKey> keys;
                for (const BNode* kn : v->list()) {
                    CamKey k;
                    if (kn->kind != BNode::Tab || !wireKey(*kn, k, err)) {
                        c.err = "key " + std::to_string(keys.size() + 1) + ": " + (err.empty() ? "not a table" : err);
                        return false;
                    }
                    keys.push_back(k);
                }
                d.keys = keys;
                sortKeys();
                if (!d.keys.empty())
                    d.length = std::max(d.length, d.keys.back().t);
            }
            d.dirty = true;
        }
    } else if (op == "wb_director_key") {
        CamKey k;
        const bool given = n.kind == BNode::Tab && n.get("at") != nullptr;
        float idx = -1;
        if (n.kind == BNode::Tab)
            wireNum(n.get("index"), idx);
        if (given && !wireKey(n, k, err)) {
            c.err = err;
            return false;
        }
        if (!given && n.kind == BNode::Tab) {
            float t = 0;
            if (wireNum(n.get("t"), t))
                d.scrub = t;
        }
        const int at = dirAddKey(given ? &k : nullptr, static_cast<int>(idx) - 1, err);
        if (at < 0) {
            c.err = err;
            return false;
        }
        say("director: key " + std::to_string(at + 1) + " of " + std::to_string(d.keys.size()) + " at " +
            fnum(d.keys[at].t) + " s, at " + pointText(d.keys[at].at) + ", looking at " + pointText(d.keys[at].look));
    } else if (op == "wb_director_delete") {
        const int i = std::atoi(extra.c_str()) - 1;
        if (i < 0 || i >= static_cast<int>(d.keys.size())) {
            c.err = "no key " + extra;
            return false;
        }
        d.keys.erase(d.keys.begin() + i);
        d.sel = std::min(d.sel, static_cast<int>(d.keys.size()) - 1);
        d.dirty = true;
    } else if (op == "wb_director_scrub") {
        if (!dirScrub(static_cast<float>(std::atof(extra.c_str())), err)) {
            c.err = err;
            return false;
        }
        float eye[3], look[3], fov = 45.0f;
        dirEval(d.scrub, eye, look, fov);
        c.outStr = "{t = " + fnum(d.scrub) + ", at = " + vec3Lua(eye) + ", look = " + vec3Lua(look) +
                   ", fov = " + fnum(fov) + "}";
        return true;
    } else if (op == "wb_director_save") {
        std::string path;
        if (!directorSave(path, err)) {
            c.err = err;
            return false;
        }
        say("director: saved " + path + " (" + std::to_string(d.keys.size()) + " keys, " + fnum(d.length) + " s)");
        c.outStr = strLit(path);
        return true;
    } else if (op == "wb_director_load") {
        if (!directorLoad(extra, err)) {
            c.err = err;
            return false;
        }
    } else {
        c.err = "no operation named " + op;
        return false;
    }
    c.outStr = directorLua();
    return true;
}

}  // namespace wb
}  // namespace mod_colossus
}  // namespace gamecore
#endif  // AOM_MOD_HOOKS && AOM_DEBUG_TOOLS
