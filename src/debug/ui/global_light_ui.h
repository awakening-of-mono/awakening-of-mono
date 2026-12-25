#pragma once
#if AOM_DEBUG_TOOLS

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <SDL.h>
#include "debug_ui.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/math/get_quaternion_by_euler_yxz.h"
#include "../../manager/lighting/ambient_distant_light.h"
#include "../../manager/lighting/light_col_man.h"

// TOOL_GLOBAL_LIGHT (e3demo GRPTOOLS): edits one global-light class of the light-col-man's
// active group (+0x51c) through a 0xf0-byte work copy.
// The work block and the select list live in
// host memory (GRPTOOLS takes them from rootPtn); the param-menu windows are the host window below.
namespace manager {
namespace global_light_tool {

inline std::uint8_t* hostp(std::int32_t a) {
    return reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a)));
}

// One parallel light of the work block: Euler angles in degrees (GetEulerYXZFromQuaternion's four words), colour and
// intensity.
struct GlobalLightToolSlot {
    float rot[4];
    float color[3];
    float intensity;
};
static_assert(offsetof(GlobalLightToolSlot, color) == 0x10);
static_assert(offsetof(GlobalLightToolSlot, intensity) == 0x1c);
static_assert(sizeof(GlobalLightToolSlot) == 0x20);

// The work create_global_light_param_menu takes from rootPtn (0x110 bytes, 16-aligned) and keeps at GRPTOOLS .data
// 0x5c3c: the edited light's values as the rows show them (degrees, ranges doubled), the select list's state and the
// light being edited. +0x84..+0x8f and +0x104..+0x10f are only cleared by the 0x110 memset.
struct GlobalLightToolWork {
    float position[4];
    float rot[4];
    float inner[4];
    float outer[4];
    float outerMagn[3];
    std::int32_t unused_outerMagnW;
    std::int32_t distantLightNum;
    std::int32_t lightNum;
    std::int32_t ambient;
    float innerRangeRate;
    float ambientColor[3];
    float ambientIntensity;
    std::int32_t lightOn[3];
    std::int32_t box;
    std::int32_t constType;
    std::uint8_t unused_84[0xc];
    GlobalLightToolSlot slots[3];
    std::int32_t unused_f0;
    std::int32_t selectOpen;
    std::int32_t globalLight;
    std::int32_t selectClasses;
    std::int32_t selectRows;
    std::uint8_t unused_104[0xc];
};
static_assert(offsetof(GlobalLightToolWork, rot) == 0x10);
static_assert(offsetof(GlobalLightToolWork, inner) == 0x20);
static_assert(offsetof(GlobalLightToolWork, outer) == 0x30);
static_assert(offsetof(GlobalLightToolWork, outerMagn) == 0x40);
static_assert(offsetof(GlobalLightToolWork, unused_outerMagnW) == 0x4c);
static_assert(offsetof(GlobalLightToolWork, distantLightNum) == 0x50);
static_assert(offsetof(GlobalLightToolWork, lightNum) == 0x54);
static_assert(offsetof(GlobalLightToolWork, ambient) == 0x58);
static_assert(offsetof(GlobalLightToolWork, innerRangeRate) == 0x5c);
static_assert(offsetof(GlobalLightToolWork, ambientColor) == 0x60);
static_assert(offsetof(GlobalLightToolWork, ambientIntensity) == 0x6c);
static_assert(offsetof(GlobalLightToolWork, lightOn) == 0x70);
static_assert(offsetof(GlobalLightToolWork, box) == 0x7c);
static_assert(offsetof(GlobalLightToolWork, constType) == 0x80);
static_assert(offsetof(GlobalLightToolWork, slots) == 0x90);
static_assert(offsetof(GlobalLightToolWork, unused_f0) == 0xf0);
static_assert(offsetof(GlobalLightToolWork, selectOpen) == 0xf4);
static_assert(offsetof(GlobalLightToolWork, globalLight) == 0xf8);
static_assert(offsetof(GlobalLightToolWork, selectClasses) == 0xfc);
static_assert(offsetof(GlobalLightToolWork, selectRows) == 0x100);
static_assert(sizeof(GlobalLightToolWork) == 0x110);

// 0x40490FDA, one ulp below the nearest float to pi; the tool's degree/radian factor.
inline float toolPi() {
    const std::uint32_t bits = 0x40490FDAu;
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

constexpr int kSelectMax = 128;  // GRPTOOLS allocates 0x1c00 / 0x38 rows and 0x200 / 4 class slots

struct Work {
    alignas(16) GlobalLightToolWork block;
    std::int32_t selectClass[kSelectMax];  // work+0xfc
    int selectCount;                       // select header +0x28
    std::int32_t takenName;                // host: class +0x114 when work+0xf8 was chosen
};
inline Work& work() {
    static Work w;
    return w;
}
inline GlobalLightToolWork*& workPtr() {  // GRPTOOLS .data 0x5c3c
    static GlobalLightToolWork* p = nullptr;
    return p;
}

// Exact port of globalLightToolCopyIn (E3DEMO GRPTOOLS 0x22E8)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolCopyIn is hookable
inline void globalLightToolCopyIn(GlobalLightToolWork* w, std::int32_t glcAddr) {
    AOM_MOD_HOOK(globalLightToolCopyIn, w, glcAddr);
    ::manager::GlobalLightClass* const g =
        ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(static_cast<std::uint32_t>(glcAddr));
    const float pi = toolPi();
    std::memset(w, 0, 0xf0);
    std::memcpy(w->position, g->position, 16);
    ::kernel::GetEulerYXZFromQuaternion(w->rot, g->quaternion);
    w->rot[0] = w->rot[0] * 180.0f / pi;
    w->rot[1] = -(w->rot[1] * 180.0f / pi);
    w->rot[2] = w->rot[2] * 180.0f / pi;
    std::memcpy(w->inner, g->inRange, 16);
    std::memcpy(w->outer, g->outRange, 16);
    for (int i = 0; i < 4; ++i) {
        w->inner[i] = w->inner[i] * 2.0f;
        w->outer[i] = w->outer[i] * 2.0f;
    }
    w->unused_outerMagnW = 0;
    w->outerMagn[0] = w->outer[0] / w->inner[0];
    w->outerMagn[2] = w->outer[2] / w->inner[2];
    w->outerMagn[1] = w->outer[1] / w->inner[1];
    w->distantLightNum = g->distantLightNum;
    w->lightNum = g->lightNum;
    w->innerRangeRate = g->rateScale;
    if (g->flags & kGlobalLightAmbient)
        w->ambient = 1;
    if (g->flags & 0x40u)
        w->lightOn[0] = 1;
    if (g->flags & 0x80u)
        w->lightOn[1] = 1;
    if (g->flags & 0x100u)
        w->lightOn[2] = 1;
    w->ambientColor[0] = g->ambientColor[0];
    w->ambientColor[1] = g->ambientColor[1];
    w->ambientColor[2] = g->ambientColor[2];
    w->ambientIntensity = g->ambientIntensity;
    w->box = (g->flags & kGlobalLightBall) ? 0 : 1;
    std::int32_t constType = -1;
    if (glcAddr != 0) {
        const std::uint32_t fl = g->flags;
        constType = (fl & kGlobalLightFixed) ? 0 : (fl & kGlobalLightEnvelope) ? 1 : 2;
    }
    w->constType = constType;
    for (int i = 0; i < 3; ++i) {
        GlobalLightToolSlot* const pl = &w->slots[i];
        ::manager::GlobalLightSlot* const src = &g->slots[i];
        ::kernel::GetEulerYXZFromQuaternion(pl->rot, src->quaternion);
        pl->rot[0] = pl->rot[0] * 180.0f / pi;
        pl->rot[1] = -(pl->rot[1] * 180.0f / pi);
        pl->rot[2] = pl->rot[2] * 180.0f / pi;
        pl->color[0] = src->color[0];
        pl->color[1] = src->color[1];
        pl->color[2] = src->color[2];
        pl->intensity = src->intensity;
    }
}

// Exact port of globalLightToolCopyOut (E3DEMO GRPTOOLS 0x25C0)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolCopyOut is hookable
inline void globalLightToolCopyOut(std::int32_t glcAddr, GlobalLightToolWork* w) {
    AOM_MOD_HOOK(globalLightToolCopyOut, glcAddr, w);
    ::manager::GlobalLightClass* const g =
        ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(static_cast<std::uint32_t>(glcAddr));
    const float pi = toolPi();
    g->rateScale = w->innerRangeRate;
    std::memcpy(g->position, w->position, 16);
    ::kernel::GetQuaternionByEulerYXZ(g->quaternion, w->rot[0] * pi / 180.0f, -(w->rot[1] * pi / 180.0f),
                                      w->rot[2] * pi / 180.0f);
    std::memcpy(g->inRange, w->inner, 16);
    std::memcpy(g->outRange, w->outer, 16);
    for (int i = 0; i < 4; ++i) {
        g->inRange[i] = g->inRange[i] * 0.5f;
        g->outRange[i] = g->outRange[i] * 0.5f;
    }
    const std::uint32_t masked = g->flags & 0xFFFFFE03u;
    g->distantLightNum = w->distantLightNum;
    g->flags = masked;
    const std::int32_t nrParal = w->distantLightNum;
    if (nrParal == 1)
        g->flags = masked | 0x08u;
    else if (nrParal == 2)
        g->flags = masked | 0x18u;
    else if (nrParal == 3)
        g->flags = masked | 0x38u;
    if (w->ambient != 0) {
        g->flags |= kGlobalLightAmbient;
        g->lightNum = g->distantLightNum + 1;
    } else {
        g->lightNum = g->distantLightNum;
    }
    g->ambientColor[0] = w->ambientColor[0];
    g->ambientColor[1] = w->ambientColor[1];
    g->ambientColor[2] = w->ambientColor[2];
    g->ambientIntensity = w->ambientIntensity;
    ::manager::CalcColorParamAmbientLight(reinterpret_cast<std::uint8_t*>(g));
    ::manager::GlobalLightCalcOutSideParam(glcAddr);
    const std::uint32_t shape = g->flags & ~0x3u;
    g->flags = shape | (w->box != 0 ? kGlobalLightBox : kGlobalLightBall);
    static const std::uint32_t kLightOn[3] = {0x40u, 0x80u, 0x100u};
    for (int i = 0; i < 3; ++i) {
        const GlobalLightToolSlot* const pl = &w->slots[i];
        ::manager::GlobalLightSlot* const dst = &g->slots[i];
        ::kernel::GetQuaternionByEulerYXZ(dst->quaternion, pl->rot[0] * pi / 180.0f, -(pl->rot[1] * pi / 180.0f),
                                          pl->rot[2] * pi / 180.0f);
        dst->color[0] = pl->color[0];
        dst->color[1] = pl->color[1];
        dst->color[2] = pl->color[2];
        dst->intensity = pl->intensity;
        ::manager::CalcColorParamDistantLight(reinterpret_cast<std::uint8_t*>(dst));
        if (w->lightOn[i] != 0)
            g->flags |= kLightOn[i];
    }
}

// Exact port of create_global_light_param_menu (E3DEMO GRPTOOLS 0x34C0)
// UPGRADED: mods -- create_global_light_param_menu is hookable
inline void create_global_light_param_menu() {
    AOM_MOD_HOOK(create_global_light_param_menu);
    if (workPtr() != nullptr)
        return;
    GlobalLightToolWork* const w = &work().block;
    workPtr() = w;
    ::manager::LightColMan* const lcm =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(::manager::GetLightColMan()));
    std::memset(w, 0, 0x110);
    if (lcm->globalLightCount != 0) {
        // Host isysGroupForFirst returns the member object (the binary's `lw s0,0(v0)` at 0x3544).
        const std::int32_t obj = ::kernel::isysGroupForFirst(
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&lcm->globalLightActiveGroup)));
        if (obj != 0) {
            w->globalLight =
                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetGlobalLightClass(obj)));
            ::kernel::isysGroupForExit(obj);
        }
        w->unused_f0 = 0;
    }
    if (w->globalLight != 0)
        globalLightToolCopyIn(w, w->globalLight);
}

inline const char* className(std::int32_t glc) {
    if (glc == 0)
        return "(none)";
    const std::int32_t name = static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(static_cast<std::uint32_t>(glc))->name.addr);
    return name != 0 ? reinterpret_cast<const char*>(hostp(name)) : "(no name)";
}

inline std::int32_t nameOf(std::int32_t glc) {
    return glc != 0
               ? static_cast<std::int32_t>(
                     ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(static_cast<std::uint32_t>(glc))->name.addr)
               : 0;
}

// Host: glc is still a member of the light-col-man's +0x51c group and still carries the name it
// had when the work copy was taken. Light objects are pooled (DeleteGlobalLight returns one to
// +0x514, AddGlLightMan reuses it), so membership alone passes for a slot the new stage reused.
// Name invented: not in the binary
inline bool globalLightToolLive(std::int32_t glc) {
    if (glc == 0)
        return false;
    ::manager::LightColMan* const lcm =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(::manager::GetLightColMan()));
    bool member = false;
    std::int32_t last = 0;
    for (std::int32_t obj = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&lcm->globalLightActiveGroup)));
         obj != 0; obj = ::kernel::isysGroupForNext(obj)) {
        last = obj;
        if (static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetGlobalLightClass(obj))) == glc) {
            member = true;
            break;
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    return member && nameOf(glc) == work().takenName;
}

// Exact port of globalLightToolRowSet (E3DEMO GRPTOOLS 0x2F80)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolRowSet is hookable
// Deviation: GRPTOOLS writes back unconditionally; a light that left the active group is skipped.
inline void globalLightToolRowSet() {
    AOM_MOD_HOOK(globalLightToolRowSet);
    GlobalLightToolWork* const w = workPtr();
    if (w->globalLight != 0) {
        if (globalLightToolLive(w->globalLight))
            globalLightToolCopyOut(w->globalLight, w);
        else
            SDL_Log("[global-light] edit: light left the active group, edit dropped");
    }
}

// Exact port of globalLightToolClose (E3DEMO GRPTOOLS 0x3460)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolClose is hookable
// Deviation: GRPTOOLS writes back unconditionally; a light that left the active group is skipped.
inline void globalLightToolClose() {
    AOM_MOD_HOOK(globalLightToolClose);
    GlobalLightToolWork* const w = workPtr();
    if (w->globalLight != 0) {
        if (globalLightToolLive(w->globalLight)) {
            globalLightToolCopyOut(w->globalLight, w);
            SDL_Log("[global-light] close: wrote back %s", className(w->globalLight));
        } else {
            SDL_Log("[global-light] close: light left the active group, work copy dropped");
        }
    }
    workPtr() = nullptr;
}

// Exact port of globalLightToolSelectList (E3DEMO GRPTOOLS 0x28B8)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolSelectList is hookable
inline void globalLightToolSelectList() {
    AOM_MOD_HOOK(globalLightToolSelectList);
    GlobalLightToolWork* const w = workPtr();
    ::manager::LightColMan* const lcm =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(::manager::GetLightColMan()));
    if (w->selectOpen != 0)
        return;
    w->selectOpen = 1;
    Work& wk = work();
    std::memset(wk.selectClass, 0, sizeof wk.selectClass);
    int n = 0;
    std::int32_t obj = ::kernel::isysGroupForFirst(
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&lcm->globalLightActiveGroup)));
    std::int32_t last = 0;
    while (obj != 0) {
        last = obj;
        // GRPTOOLS has no bound here: a 129th member would run past both 0x1c00 / 0x200 blocks.
        if (n < kSelectMax)
            wk.selectClass[n++] =
                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetGlobalLightClass(obj)));
        obj = ::kernel::isysGroupForNext(obj);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    wk.selectCount = n;
}

// Exact port of globalLightToolSelectRow (E3DEMO GRPTOOLS 0x3190)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolSelectRow is hookable
inline void globalLightToolSelectRow(int row) {
    AOM_MOD_HOOK(globalLightToolSelectRow, row);
    GlobalLightToolWork* const w = workPtr();
    if (w->selectOpen == 0)
        return;
    w->globalLight = work().selectClass[row];
    globalLightToolCopyIn(w, w->globalLight);
    // 0x31E8 then calls 0x2F50, the DebugDispGlobalLightClass gizmo, which retail does not have.
}

// Exact port of globalLightToolSelectClose (E3DEMO GRPTOOLS 0x3138)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolSelectClose is hookable
inline void globalLightToolSelectClose() {
    AOM_MOD_HOOK(globalLightToolSelectClose);
    GlobalLightToolWork* const w = workPtr();
    w->selectOpen = 0;
    work().selectCount = 0;
}

// Exact port of globalLightToolInnerX (E3DEMO GRPTOOLS 0x3340)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolInnerX is hookable
inline float* globalLightToolInnerX() {
    AOM_MOD_HOOK(globalLightToolInnerX);
    GlobalLightToolWork* const w = workPtr();
    if (w->outer[0] < w->inner[0])
        w->inner[0] = w->outer[0];
    return &w->inner[0];
}

// Exact port of globalLightToolInnerY (E3DEMO GRPTOOLS 0x3368)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolInnerY is hookable
inline float* globalLightToolInnerY() {
    AOM_MOD_HOOK(globalLightToolInnerY);
    GlobalLightToolWork* const w = workPtr();
    if (w->outer[1] < w->inner[1])
        w->inner[1] = w->outer[1];
    return &w->inner[1];
}

// Exact port of globalLightToolInnerZ (E3DEMO GRPTOOLS 0x3390)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolInnerZ is hookable
inline float* globalLightToolInnerZ() {
    AOM_MOD_HOOK(globalLightToolInnerZ);
    GlobalLightToolWork* const w = workPtr();
    if (w->outer[2] < w->inner[2])
        w->inner[2] = w->outer[2];
    return &w->inner[2];
}

// Exact port of globalLightToolOuterX (E3DEMO GRPTOOLS 0x33B8)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolOuterX is hookable
inline float* globalLightToolOuterX() {
    AOM_MOD_HOOK(globalLightToolOuterX);
    GlobalLightToolWork* const w = workPtr();
    if (w->outer[0] < w->inner[0])
        w->outer[0] = w->inner[0];
    return &w->outer[0];
}

// Exact port of globalLightToolOuterY (E3DEMO GRPTOOLS 0x33E0)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolOuterY is hookable
inline float* globalLightToolOuterY() {
    AOM_MOD_HOOK(globalLightToolOuterY);
    GlobalLightToolWork* const w = workPtr();
    if (w->outer[1] < w->inner[1])
        w->outer[1] = w->inner[1];
    return &w->outer[1];
}

// Exact port of globalLightToolOuterZ (E3DEMO GRPTOOLS 0x3408)
// Name invented: not in the binary
// UPGRADED: mods -- globalLightToolOuterZ is hookable
inline float* globalLightToolOuterZ() {
    AOM_MOD_HOOK(globalLightToolOuterZ);
    GlobalLightToolWork* const w = workPtr();
    if (w->outer[2] < w->inner[2])
        w->outer[2] = w->inner[2];
    return &w->outer[2];
}

// ---- host window ----

enum Kind { kFloat, kInt, kReadInt, kReadFloat, kShape, kConstType };

struct Row {
    const char* label;
    void* (*cell)(GlobalLightToolWork& w);  // nullptr: EffWorkNr, the light-col-man's count
    Kind kind;
    float lo, hi, step;
};

constexpr float kBig = 16770000.0f;

inline const Row* rows(int& n) {
    using W = GlobalLightToolWork;
    static const Row kRows[] = {
        {"NrLight", [](W& w) -> void* { return &w.lightNum; }, kReadInt, 0, 4, 0},
        {"NrParalLights", [](W& w) -> void* { return &w.distantLightNum; }, kInt, 0, 3, 1},
        {"InnerRangeRate", [](W& w) -> void* { return &w.innerRangeRate; }, kFloat, 0, 1, 0.1f},
        {"Amb R", [](W& w) -> void* { return &w.ambientColor[0]; }, kFloat, 0, 255, 1},
        {"Amb G", [](W& w) -> void* { return &w.ambientColor[1]; }, kFloat, 0, 255, 1},
        {"Amb B", [](W& w) -> void* { return &w.ambientColor[2]; }, kFloat, 0, 255, 1},
        {"Amb Intensity", [](W& w) -> void* { return &w.ambientIntensity; }, kFloat, -kBig, kBig, 0.1f},
        {"pos X", [](W& w) -> void* { return &w.position[0]; }, kFloat, -kBig, kBig, 0.1f},
        {"pos Y", [](W& w) -> void* { return &w.position[1]; }, kFloat, -kBig, kBig, 0.1f},
        {"pos Z", [](W& w) -> void* { return &w.position[2]; }, kFloat, -kBig, kBig, 0.1f},
        {"rot X", [](W& w) -> void* { return &w.rot[0]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"rot Y", [](W& w) -> void* { return &w.rot[1]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"rot Z", [](W& w) -> void* { return &w.rot[2]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"Inner X", [](W&) -> void* { return globalLightToolInnerX(); }, kFloat, -kBig, kBig, 0.1f},
        {"Inner Y", [](W&) -> void* { return globalLightToolInnerY(); }, kFloat, -kBig, kBig, 0.1f},
        {"Inner Z", [](W&) -> void* { return globalLightToolInnerZ(); }, kFloat, -kBig, kBig, 0.1f},
        {"Outer X", [](W&) -> void* { return globalLightToolOuterX(); }, kFloat, -kBig, kBig, 0.1f},
        {"Outer Y", [](W&) -> void* { return globalLightToolOuterY(); }, kFloat, -kBig, kBig, 0.1f},
        {"Outer Z", [](W&) -> void* { return globalLightToolOuterZ(); }, kFloat, -kBig, kBig, 0.1f},
        {"OMagn X", [](W& w) -> void* { return &w.outerMagn[0]; }, kReadFloat, 0, 0, 0},
        {"OMagn Y", [](W& w) -> void* { return &w.outerMagn[1]; }, kReadFloat, 0, 0, 0},
        {"OMagn Z", [](W& w) -> void* { return &w.outerMagn[2]; }, kReadFloat, 0, 0, 0},
        {"EffWorkNr", nullptr, kReadInt, 0, 127, 0},
        {"constType", [](W& w) -> void* { return &w.constType; }, kConstType, 0, 3, 0},
        {"Shape type", [](W& w) -> void* { return &w.box; }, kShape, 0, 1, 1},
        {"ParallelL 1 R", [](W& w) -> void* { return &w.slots[0].color[0]; }, kFloat, 0, 255, 1},
        {"ParallelL 1 G", [](W& w) -> void* { return &w.slots[0].color[1]; }, kFloat, 0, 255, 1},
        {"ParallelL 1 B", [](W& w) -> void* { return &w.slots[0].color[2]; }, kFloat, 0, 255, 1},
        {"PL 1 Intensity", [](W& w) -> void* { return &w.slots[0].intensity; }, kFloat, -kBig, kBig, 0.1f},
        {"PL 1 rot X", [](W& w) -> void* { return &w.slots[0].rot[0]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"PL 1 rot Y", [](W& w) -> void* { return &w.slots[0].rot[1]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"PL 1 rot Z", [](W& w) -> void* { return &w.slots[0].rot[2]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"ParallelL 2 R", [](W& w) -> void* { return &w.slots[1].color[0]; }, kFloat, 0, 255, 1},
        {"ParallelL 2 G", [](W& w) -> void* { return &w.slots[1].color[1]; }, kFloat, 0, 255, 1},
        {"ParallelL 2 B", [](W& w) -> void* { return &w.slots[1].color[2]; }, kFloat, 0, 255, 1},
        {"PL 2 Intensity", [](W& w) -> void* { return &w.slots[1].intensity; }, kFloat, -kBig, kBig, 0.1f},
        {"PL 2 rot X", [](W& w) -> void* { return &w.slots[1].rot[0]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"PL 2 rot Y", [](W& w) -> void* { return &w.slots[1].rot[1]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"PL 2 rot Z", [](W& w) -> void* { return &w.slots[1].rot[2]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"ParallelL 3 R", [](W& w) -> void* { return &w.slots[2].color[0]; }, kFloat, 0, 255, 1},
        {"ParallelL 3 G", [](W& w) -> void* { return &w.slots[2].color[1]; }, kFloat, 0, 255, 1},
        {"ParallelL 3 B", [](W& w) -> void* { return &w.slots[2].color[2]; }, kFloat, 0, 255, 1},
        {"PL 3 Intensity", [](W& w) -> void* { return &w.slots[2].intensity; }, kFloat, -kBig, kBig, 0.1f},
        {"PL 3 rot X", [](W& w) -> void* { return &w.slots[2].rot[0]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"PL 3 rot Y", [](W& w) -> void* { return &w.slots[2].rot[1]; }, kFloat, -179.99998f, 179.99998f, 1},
        {"PL 3 rot Z", [](W& w) -> void* { return &w.slots[2].rot[2]; }, kFloat, -179.99998f, 179.99998f, 1},
    };
    n = static_cast<int>(sizeof kRows / sizeof kRows[0]);
    return kRows;
}

// The test retail ExecGlobalLightMan makes this frame (+0x144 available, +0x128 < +0x118 range,
// +0x11c rate >= 0): the volume that lights the camera target now.
inline bool lightingNow(std::int32_t glc) {
    const ::manager::GlobalLightClass* const g =
        ::kernel::ps2mem::ps2ptr<const ::manager::GlobalLightClass>(static_cast<std::uint32_t>(glc));
    return g->available != 0 && g->distanceSq < g->rangeSq && g->rate >= 0.0f;
}

inline bool stageReady() {
    const std::int32_t lcm = ::manager::GetLightColMan();
    return lcm != 0;
}

}  // namespace global_light_tool

inline void DebugUI::drawGlobalLight() {
#if HAS_IMGUI
    namespace G = global_light_tool;
    if (!showGlobalLight && G::workPtr() != nullptr && G::stageReady())
        G::globalLightToolClose();
    if (!ImGuiDrv::shown(showGlobalLight))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(420, 680), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Global light", &showGlobalLight)) {
        ImGuiDrv::End();
        return;
    }
    if (!G::stageReady()) {
        ImGui::TextDisabled("No stage light work yet (GetLightColMan is 0).");
        ImGuiDrv::End();
        return;
    }
    const bool opening = G::workPtr() == nullptr;
    G::create_global_light_param_menu();
    G::GlobalLightToolWork* const w = G::workPtr();
    if (opening)
        G::work().takenName = G::nameOf(w->globalLight);
    const std::int32_t cur = w->globalLight;

    char preview[96];
    std::snprintf(preview, sizeof preview, "%s%s", G::className(cur),
                  cur != 0 && G::lightingNow(cur) ? "  [lit now]" : "");
    if (ImGuiDrv::BeginCombo("SlectID", preview)) {
        G::globalLightToolSelectList();
        for (int i = 0; i < G::work().selectCount; ++i) {
            const std::int32_t c = G::work().selectClass[i];
            char item[112];
            std::snprintf(item, sizeof item, "%s%s##%d", G::className(c), G::lightingNow(c) ? "  [lit now]" : "", i);
            if (ImGuiDrv::Selectable(item, c == cur)) {
                G::globalLightToolSelectRow(i);
                G::work().takenName = G::nameOf(c);
            }
        }
        ImGuiDrv::EndCombo();
    } else if (w->selectOpen != 0) {
        G::globalLightToolSelectClose();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The tool opens on the first light of the active group, not on the volume\n"
                          "lighting the player. [lit now] marks the volumes ExecGlobalLightMan\n"
                          "selected this frame.");
    ImGui::SameLine();
    if (ImGuiDrv::SmallButton("<>"))
        G::globalLightToolCopyIn(w, w->globalLight);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Reload: copy the light's current values into the rows (GRPTOOLS 0x22E8).");

    if (cur == 0) {
        ImGui::TextDisabled("No global light in this stage's active group.");
        ImGuiDrv::End();
        return;
    }

    static const char* const kShape[] = {"Ball", "Box"};
    static const char* const kConst[] = {"one", "env", "etc"};
    int n = 0;
    const G::Row* rows = G::rows(n);
    for (int i = 0; i < n; ++i) {
        const G::Row& r = rows[i];
        if (i == 7 || i == 22 || i == 25 || i == 32 || i == 39)
            ImGui::Separator();
        ImGui::PushID(i);
        bool changed = false;
        switch (r.kind) {
        case G::kReadInt: {
            const int v = r.cell == nullptr ? ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(
                                                  static_cast<std::uint32_t>(::manager::GetLightColMan()))
                                                  ->globalLightCount
                                            : *static_cast<std::int32_t*>(r.cell(*w));
            ImGui::Text("%-16s %d", r.label, v);
            break;
        }
        case G::kReadFloat:
            ImGui::Text("%-16s %.3f", r.label, static_cast<double>(*static_cast<float*>(r.cell(*w))));
            break;
        case G::kConstType: {
            const int v = *static_cast<std::int32_t*>(r.cell(*w));
            ImGui::Text("%-16s %s", r.label, v >= 0 && v < 3 ? kConst[v] : "-");
            break;
        }
        case G::kShape: {
            std::int32_t* const cell = static_cast<std::int32_t*>(r.cell(*w));
            int v = *cell != 0 ? 1 : 0;
            if (ImGuiDrv::Combo(r.label, &v, kShape, 2)) {
                *cell = v;
                changed = true;
            }
            break;
        }
        case G::kInt: {
            std::int32_t* const cell = static_cast<std::int32_t*>(r.cell(*w));
            int v = *cell;
            if (ImGuiDrv::SliderInt(r.label, &v, static_cast<int>(r.lo), static_cast<int>(r.hi))) {
                *cell = v;
                changed = true;
            }
            break;
        }
        case G::kFloat: {
            float* const cell = static_cast<float*>(r.cell(*w));
            float v = *cell;
            const bool ok = r.hi - r.lo <= 360.0f ? ImGuiDrv::SliderFloat(r.label, &v, r.lo, r.hi, "%.3f")
                                                  : ImGuiDrv::DragFloat(r.label, &v, r.step, r.lo, r.hi, "%.3f");
            if (ok) {
                *cell = v;
                changed = true;
            }
            break;
        }
        }
        if (changed)
            G::globalLightToolRowSet();
        ImGui::PopID();
    }
    ImGui::TextDisabled("Every edit copies the work block back into the light (GRPTOOLS 0x25C0),\n"
                        "then CalcColorParamAmbientLight / GlobalLightCalcOutSideParam /\n"
                        "CalcColorParamDistantLight. Inside a volume these lights replace the\n"
                        "stage's default lights (Render > Light source), which take only the\n"
                        "weight the volumes leave below 1.");
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
