#pragma once
#include "../game_util/game_util_decls.h"
#include "user_path_work_struct.h"

namespace gamecore {

// Global sentinel value used for null object checks
extern int32_t DldSysUndefSymbol;

// --- Event Script Utilities ---

// --- Path Work Setters ---

// Exact port of delISysPathObj (PREVIEW GAMECORE 0x401D9A50):
// UPGRADED: mods -- delISysPathObj is hookable
//   return;
// Empty destructor/cleanup function (no-op).
inline void delISysPathObj(void) {
    AOM_MOD_HOOK(delISysPathObj);
    return;
}

extern uint32_t& g_bossPathColiGroup;
extern uint32_t& g_horsePathColiGroup;

// Defined below in this file; forward-declared so getPathColiGroup can name its reloc-proven
// tail-call target.
inline uint32_t getPathColiGroupByType(int pathType);

// Exact port of getPathColiGroup (RETAIL GAMECORE 0x401F8968)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9A78 -- user path work offsets
// UPGRADED: mods -- getPathColiGroup is hookable
inline uintptr_t getPathColiGroup(uint32_t pathWorkRaw) {
    AOM_MOD_HOOK(getPathColiGroup, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork = ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(pathWorkRaw);
    const uint32_t coliGroupIdx = static_cast<const uint32_t>(pathWork->areaIdx);
    return getPathColiGroupByType(static_cast<int>(coliGroupIdx));
}

// Exact port of getPathColiGroupByType (RETAIL GAMECORE 0x401F8980)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9A90 -- any other type returns 0 (preview gcGlobalVar+0x2B8)
// UPGRADED: mods -- getPathColiGroupByType is hookable
inline uint32_t getPathColiGroupByType(int pathType) {
    AOM_MOD_HOOK(getPathColiGroupByType, pathType);
    if (pathType == 0)
        return g_bossPathColiGroup;
    if (pathType == 1)
        return g_horsePathColiGroup;
    return 0;
}

extern uint32_t getColiGroupByUserPathWork(uint8_t* obj);  // 0x401dbc90

// Exact port of changedDPGroupID (RETAIL GAMECORE 0x401FC838)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD490 -- user path work offsets
// UPGRADED: mods -- changedDPGroupID is hookable
inline uint32_t changedDPGroupID(const void* selfObj, const void* workRaw, uint32_t newGroupA, uint32_t newGroupB) {
    AOM_MOD_HOOK(changedDPGroupID, selfObj, workRaw, newGroupA, newGroupB);
    const ::gamecore::UserPathWorkEx* const work = reinterpret_cast<const ::gamecore::UserPathWorkEx*>(workRaw);
    const ::gamecore::UserPathWorkEx* w = work;
    uint32_t oldGroupA = w->groupId[0];
    uint32_t oldGroupB = w->groupId[1];
    return (newGroupA != oldGroupA || newGroupB != oldGroupB) ? 1 : 0;
}

// Exact port of getWayForRoute (RETAIL GAMECORE 0x401F9508)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA340 -- user path work offsets
// UPGRADED: mods -- getWayForRoute is hookable
inline uint32_t getWayForRoute(int pathWorkRaw) {
    AOM_MOD_HOOK(getWayForRoute, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    return static_cast<uint32_t>(pathWork->wayForRoute);
}

// Exact port of deleteUserPathWork (RETAIL GAMECORE 0x401F8CF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9D58 -- user path work offsets
// UPGRADED: mods -- deleteUserPathWork is hookable
inline void deleteUserPathWork(int pathWorkAddr) {
    AOM_MOD_HOOK(deleteUserPathWork, pathWorkAddr);
    ::gamecore::UserPathWork* const param_1Obj =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    if (param_1Obj->attainLinked != 0) {
        param_1Obj->attainLinked = 0;
        ::manager::DeleteTwoWayLink(
            static_cast<int32_t>(pathWorkAddr + static_cast<int>(offsetof(::gamecore::UserPathWork, attainLink))));
    }
}

// --- Human Control Work ---

// Exact port of chkUpPointForLineYZ (PREVIEW GAMECORE 0x401EDE10):
// UPGRADED: mods -- chkUpPointForLineYZ is hookable
inline bool chkUpPointForLineYZ(const void* point, const void* lineStart, const void* lineEnd) {
    AOM_MOD_HOOK(chkUpPointForLineYZ, point, lineStart, lineEnd);
    using namespace vu0;

    // Load all three points into stack buffer
    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    vec4f vPoint = load(point);
    vec4f vStart = load(lineStart);
    vec4f vEnd = load(lineEnd);

    store(sp0, vPoint);
    store(sp10, vStart);
    store(sp20, vEnd);

    // Zero X components (work in YZ plane only)
    *reinterpret_cast<uint32_t*>(&sp0[0]) = 0;
    *reinterpret_cast<uint32_t*>(&sp10[0]) = 0;
    *reinterpret_cast<uint32_t*>(&sp20[0]) = 0;

    // Normalize sp20 (lineEnd with X=0)
    vec4f vf5 = load(sp20);
    vec4f vf7 = vmul(vf5, vf5);            // square components
    float len_sq = vf7.x + vf7.y + vf7.z;  // sum into scalar
    vf7.w = len_sq;
    float Q = vrsqrt(VF00.w, vf7.w);  // Q = 1/sqrt(len²)
    vf5.x *= Q;
    vf5.y *= Q;
    vf5.z *= Q;
    store(sp20, vf5);

    // Compute line direction: point - lineStart (sp0 - sp10)
    vec4f vf5_pt = load(sp0);
    vec4f vf6_start = load(sp10);
    vec4f vf7_diff = vsub(vf5_pt, vf6_start);
    store(sp30, vf7_diff);

    // Normalize sp30 (line direction)
    vec4f vf5_dir = load(sp30);
    vec4f vf7_sq = vmul(vf5_dir, vf5_dir);
    float len_sq2 = vf7_sq.x + vf7_sq.y + vf7_sq.z;
    vf7_sq.w = len_sq2;
    float Q2 = vrsqrt(VF00.w, vf7_sq.w);
    vf5_dir.x *= Q2;
    vf5_dir.y *= Q2;
    vf5_dir.z *= Q2;
    store(sp30, vf5_dir);

    // 2D cross product in YZ plane: cross(normalized_lineEnd, normalized_dir).x
    float dir_y, dir_z, end_y, end_z;
    std::memcpy(&dir_y, &sp30[1], 4);  // normalized direction Y
    std::memcpy(&dir_z, &sp30[2], 4);  // normalized direction Z
    std::memcpy(&end_y, &sp20[1], 4);  // normalized lineEnd Y
    std::memcpy(&end_z, &sp20[2], 4);  // normalized lineEnd Z

    float cross = end_y * dir_z - end_z * dir_y;

    return 0.0f <= cross;
}
}  // namespace gamecore
