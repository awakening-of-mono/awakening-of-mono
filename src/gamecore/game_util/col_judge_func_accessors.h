#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // was ../../ -> resolves above src/, which does not exist  // canonical unresolved helper decls
#include "../path/user_path_work_struct.h"

// Exact port of check_flags_equal (PREVIEW GAMECORE 0x401F8048)
// Name invented: not in the binary
// UPGRADED: mods -- check_flags_equal is hookable
inline bool check_flags_equal(void* collisionDB, const uint64_t* maskAndValue) {
    AOM_MOD_HOOK(check_flags_equal, collisionDB, maskAndValue);
    // jal 0x000a0860 -> GetCollisionDBAttributeAdr(a0=collisionDB); delay slot s0 = a1 (maskAndValue)
    // v0 = returned pointer; v1 = ld 0(v0) = *(u64*)attrPtr
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(collisionDB));
    uint64_t attrValue = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));

    // a0 = ld 0(s0) = maskAndValue[0] (mask); v0 = ld 8(s0) = maskAndValue[1] (expected)
    uint64_t mask = maskAndValue[0];
    uint64_t expected = maskAndValue[1];

    // v1 = v1 & a0 (attrValue & mask); v0 = v0 ^ v1 (expected ^ masked); v0 = sltiu v0,1 -> (v0 == 0)
    return (attrValue & mask) == expected;
}

// Exact port of check_flags_at_least (PREVIEW GAMECORE 0x401F8088)
// Name invented: not in the binary
// UPGRADED: mods -- check_flags_at_least is hookable
inline bool check_flags_at_least(void* collisionDB, const uint64_t* maskAndThreshold) {
    AOM_MOD_HOOK(check_flags_at_least, collisionDB, maskAndThreshold);
    // jal 0x000a0860 -> GetCollisionDBAttributeAdr(a0=collisionDB); delay slot s0 = a1 (maskAndThreshold)
    // v0 = returned pointer; v0 = ld 0(v0) = *(u64*)attrPtr
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(collisionDB));
    uint64_t attrValue = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));

    // v1 = ld 0(s0) = maskAndThreshold[0] (mask); a0 = ld 8(s0) = maskAndThreshold[1] (threshold)
    uint64_t mask = maskAndThreshold[0];
    uint64_t threshold = maskAndThreshold[1];

    return (attrValue & mask) >= threshold;
}

// Exact port of getRealColJudgeFunc (RETAIL GAMECORE 0x401f8be8).
// UPGRADED: mods -- getRealColJudgeFunc is hookable
inline uint32_t getRealColJudgeFunc(uint8_t* objRaw) {
    AOM_MOD_HOOK(getRealColJudgeFunc, objRaw);
    ::gamecore::UserPathWork* const obj = reinterpret_cast<::gamecore::UserPathWork*>(objRaw);
    return obj->realColJudgeFunc;
}

// Exact port of setRealColJudgeFunc (RETAIL GAMECORE 0x401F8BE0):
// UPGRADED: mods -- setRealColJudgeFunc is hookable
// BUILD: RETAIL.  The retail GAMECORE symbol table names 0x401f8be0 `setRealColJudgeFunc`;
inline void setRealColJudgeFunc(::gamecore::UserPathWork* obj, uint32_t funcPtr) {
    AOM_MOD_HOOK(setRealColJudgeFunc, obj, funcPtr);
    obj->realColJudgeFunc = funcPtr;
}

// Exact port of setSelfColAndNearMinDist (RETAIL GAMECORE 0x401F8BF0):
// UPGRADED: mods -- setSelfColAndNearMinDist is hookable
// BUILD: RETAIL.  The retail GAMECORE symbol table names 0x401f8bf0; preview has no symbol
// UNRECOVERABLE: the ORDER of the float and int parameters is undecidable from the binary.
//   PS2 EABI draws a1 (GPR) and f12 (FP) from independent register pools, so
//   `f(obj, float, int)` and `f(obj, int, float)` compile to byte-identical PS2 code.  The
//   pools are NOT independent on the x64 host, so the choice is load-bearing at call sites.
//   CHOICE: (obj, float, int).  Tie-breaker: it is what both ported copies already spelled and
//   what boss/eel.h's two call sites pass -- `setSelfColAndNearMinDist(pathWork, 30.0f, selfCol)`.
inline void setSelfColAndNearMinDist(::gamecore::UserPathWork* obj, float minDist, int32_t config) {
    AOM_MOD_HOOK(setSelfColAndNearMinDist, obj, minDist, config);
    obj->nearMinDist = minDist;
    obj->selfCol = config;
}

// Exact port of forceAddPassageWork (RETAIL GAMECORE 0x401FA5B0):
// UPGRADED: mods -- forceAddPassageWork is hookable
// Adds passage work entry by index (array of 0x20-byte entries at base+0x100).
// Returns 1 if index < 20 and entry added, else 0.
inline int32_t forceAddPassageWork(uint8_t* base, int16_t param1, int32_t param2, const uint8_t* vecPtr, int16_t param3,
                                   int32_t index) {
    AOM_MOD_HOOK(forceAddPassageWork, base, param1, param2, vecPtr, param3, index);
    if (index >= 20) {
        return 0;
    }

    ::gamecore::PassageWork* const passage = &reinterpret_cast<::gamecore::UserPathWork*>(base)->passages[index];
    uint8_t* entry = reinterpret_cast<uint8_t*>(passage);

    // Copy quadword from vecPtr to entry+0x0
    const uint64_t* src = reinterpret_cast<const uint64_t*>(vecPtr);
    uint64_t* dst = reinterpret_cast<uint64_t*>(entry);
    dst[0] = src[0];
    dst[1] = src[1];

    // Set fields
    passage->routeEnd = 0;
    passage->pointIdx = param1;
    passage->lineIdx = param3;
    passage->lock = 0;
    passage->rayCut = 1;
    passage->areaIdx = param2;

    return 1;
}
