#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../save/save_data.h"

namespace gamecore {

inline uint8_t* aom_coopPickupFlag(int table, int op, int32_t a, int32_t b, int& bit);  // link/bridges/coop_pickups.h
inline void aom_coopPickupTailsAllClr();

// Exact port of _gameFWorkSet (PREVIEW GAMECORE 0x40112FF0)
// UPGRADED: mods -- _gameFWorkSet is hookable
inline void _gameFWorkSet(int32_t index, float value) {
    AOM_MOD_HOOK(_gameFWorkSet, index, value);
    const uint32_t table = gameFWorkTable();
    ::kernel::ps2mem::ps2ptr<float>(table)[index] = value;  // 40113004 swc1 f12
}

// Exact port of _gameFWorkChk (PREVIEW GAMECORE 0x40113050)
// UPGRADED: mods -- _gameFWorkChk is hookable
inline float _gameFWorkChk(int32_t index) {
    AOM_MOD_HOOK(_gameFWorkChk, index);
    const uint32_t table = gameFWorkTable();
    return ::kernel::ps2mem::ps2ptr<const float>(table)[index];  // 40113064 lwc1
}

// Exact port of getGameDataExistIcoData (PREVIEW GAMECORE 0x40113148)
// UPGRADED: mods -- getGameDataExistIcoData is hookable
inline uint32_t getGameDataExistIcoData() {
    AOM_MOD_HOOK(getGameDataExistIcoData);
    return reinterpret_cast<uint32_t&>(gameDataExistIcoData());
}

// Exact port of fruitsFlagSet (PREVIEW GAMECORE 0x40113080).
// UPGRADED: mods -- fruitsFlagSet is hookable
inline void fruitsFlagSet(uint32_t treeId, uint32_t fruitId) {
    AOM_MOD_HOOK(fruitsFlagSet, treeId, fruitId);
    uint8_t* const table = fruitsFlags();
    const int32_t fruitSigned = static_cast<int32_t>(fruitId);  // slti / bgezl read a1 SIGNED
    uint8_t* p = nullptr;                                       // a0 on the reject paths
    int32_t bit = 0;
    if (treeId < 100u && fruitSigned < 32 && fruitSigned >= 0) {
        bit = static_cast<int32_t>(treeId << 5) + fruitSigned;
        p = table + (bit >> 3);
    }
    if (p != nullptr) {
        *p = static_cast<uint8_t>(*p | (1u << (bit & 7)));
    }
}

// Exact port of fruitsFlagChk (PREVIEW GAMECORE 0x401130E0).
// UPGRADED: mods -- fruitsFlagChk is hookable
inline int fruitsFlagChk(int treeId, int fruitId) {
    AOM_MOD_HOOK(fruitsFlagChk, treeId, fruitId);
    uint8_t* const table = fruitsFlags();
    uint8_t* p = nullptr;  // v0 on the reject paths
    int32_t bit = 0;
    if (static_cast<uint32_t>(treeId) < 100u && fruitId < 32 && fruitId >= 0) {
        bit = static_cast<int32_t>(static_cast<uint32_t>(treeId) << 5) + fruitId;
        p = table + (bit >> 3);
    }
    if (p == nullptr) {
        return 0;
    }
    return (*p >> (bit & 7)) & 1;
}

// Exact port of tailsFlagSet (PREVIEW GAMECORE 0x40113620).
// UPGRADED: coop -- an extra co-op lizard's flag is a host bit, never the image's
// UPGRADED: mods -- tailsFlagSet is hookable
inline void tailsFlagSet(uint32_t areaId, uint32_t tailId) {
    AOM_MOD_HOOK(tailsFlagSet, areaId, tailId);
    if (int hb = 0;
        uint8_t* const h = aom_coopPickupFlag(1, 1, static_cast<int32_t>(areaId), static_cast<int32_t>(tailId), hb)) {
        *h = static_cast<uint8_t>(*h | (1u << hb));
        return;
    }
    uint8_t* const table = tailsFlags();
    const int32_t areaSigned = static_cast<int32_t>(areaId);  // slti reads a0 SIGNED
    const int32_t tailSigned = static_cast<int32_t>(tailId);  // slti reads a1 SIGNED
    uint8_t* p = nullptr;                                     // a0 on the reject paths
    int32_t bit = 0;
    if (areaSigned < 100 && tailSigned < 64) {
        bit = static_cast<int32_t>((areaId << 6) + tailId);
        p = table + (bit >> 3);
    }
    if (p != nullptr) {
        *p = static_cast<uint8_t>(*p | (1u << (bit & 7)));
    }
}

// Exact port of tailsFlagClr (PREVIEW GAMECORE 0x40113678).
// UPGRADED: coop -- an extra co-op lizard's flag is a host bit, never the image's
// UPGRADED: mods -- tailsFlagClr is hookable
inline void tailsFlagClr(uint32_t areaId, uint32_t tailId) {
    AOM_MOD_HOOK(tailsFlagClr, areaId, tailId);
    if (int hb = 0;
        uint8_t* const h = aom_coopPickupFlag(1, 2, static_cast<int32_t>(areaId), static_cast<int32_t>(tailId), hb)) {
        *h = static_cast<uint8_t>(*h & ~(1u << hb));
        return;
    }
    uint8_t* const table = tailsFlags();
    const int32_t areaSigned = static_cast<int32_t>(areaId);
    const int32_t tailSigned = static_cast<int32_t>(tailId);
    uint8_t* p = nullptr;
    int32_t bit = 0;
    if (areaSigned < 100 && tailSigned < 64) {
        bit = static_cast<int32_t>((areaId << 6) + tailId);
        p = table + (bit >> 3);
    }
    if (p != nullptr) {
        *p = static_cast<uint8_t>(*p & ~(1u << (bit & 7)));
    }
}

// Exact port of tailsFlagsAllClr (PREVIEW GAMECORE 0x401136D8).
// UPGRADED: coop -- the extra co-op lizards' tails grow back with the others
// UPGRADED: mods -- tailsFlagsAllClr is hookable
inline void tailsFlagsAllClr() {
    AOM_MOD_HOOK(tailsFlagsAllClr);
    aom_coopPickupTailsAllClr();
    std::memset(tailsFlags(), 0, 800);
}

// Exact port of tailsFlagChk (PREVIEW GAMECORE 0x40113700).
// UPGRADED: coop -- an extra co-op lizard's flag is a host bit, never the image's
// UPGRADED: mods -- tailsFlagChk is hookable
inline int32_t tailsFlagChk(int32_t areaId, int32_t tailId) {
    AOM_MOD_HOOK(tailsFlagChk, areaId, tailId);
    if (int hb = 0;
        uint8_t* const h = aom_coopPickupFlag(1, 0, static_cast<int32_t>(areaId), static_cast<int32_t>(tailId), hb)) {
        return (*h >> hb) & 1;
    }
    uint8_t* const table = tailsFlags();
    uint8_t* p = nullptr;
    int32_t bit = 0;
    if (areaId < 100 && tailId < 64) {
        bit = static_cast<int32_t>((static_cast<uint32_t>(areaId) << 6) + static_cast<uint32_t>(tailId));
        p = table + (bit >> 3);
    }
    if (p == nullptr) {
        return 0;
    }
    return (*p >> (bit & 7)) & 1;
}

// Exact port of gexsFlagSet (PREVIEW GAMECORE 0x40113760)
// tailsFlagSet with the LO16 addend 0x860 (the gexs array 0x40210260) in place of 0x540.
// UPGRADED: coop -- an extra co-op lizard's flag is a host bit, never the image's
// UPGRADED: mods -- gexsFlagSet is hookable
inline void gexsFlagSet(int32_t areaId, int32_t gexId) {
    AOM_MOD_HOOK(gexsFlagSet, areaId, gexId);
    if (int hb = 0;
        uint8_t* const h = aom_coopPickupFlag(2, 1, static_cast<int32_t>(areaId), static_cast<int32_t>(gexId), hb)) {
        *h = static_cast<uint8_t>(*h | (1u << hb));
        return;
    }
    uint8_t* const table = gexsFlags();
    uint8_t* p = nullptr;
    int32_t bit = 0;
    if (areaId < 100 && gexId < 64) {
        bit = static_cast<int32_t>((static_cast<uint32_t>(areaId) << 6) + static_cast<uint32_t>(gexId));
        p = table + (bit >> 3);
    }
    if (p != nullptr) {
        *p = static_cast<uint8_t>(*p | (1u << (bit & 7)));
    }
}

// Exact port of gexsFlagClr (PREVIEW GAMECORE 0x401137B8).
// UPGRADED: coop -- an extra co-op lizard's flag is a host bit, never the image's
// UPGRADED: mods -- gexsFlagClr is hookable
inline void gexsFlagClr(int32_t areaId, int32_t gexId) {
    AOM_MOD_HOOK(gexsFlagClr, areaId, gexId);
    if (int hb = 0;
        uint8_t* const h = aom_coopPickupFlag(2, 2, static_cast<int32_t>(areaId), static_cast<int32_t>(gexId), hb)) {
        *h = static_cast<uint8_t>(*h & ~(1u << hb));
        return;
    }
    uint8_t* const table = gexsFlags();
    uint8_t* p = nullptr;
    int32_t bit = 0;
    if (areaId < 100 && gexId < 64) {
        bit = static_cast<int32_t>((static_cast<uint32_t>(areaId) << 6) + static_cast<uint32_t>(gexId));
        p = table + (bit >> 3);
    }
    if (p != nullptr) {
        *p = static_cast<uint8_t>(*p & ~(1u << (bit & 7)));
    }
}

// Exact port of gexsFlagChk (PREVIEW GAMECORE 0x40113818)
// UPGRADED: coop -- an extra co-op lizard's flag is a host bit, never the image's
// UPGRADED: mods -- gexsFlagChk is hookable
inline int32_t gexsFlagChk(int32_t areaId, int32_t gexId) {
    AOM_MOD_HOOK(gexsFlagChk, areaId, gexId);
    if (int hb = 0;
        uint8_t* const h = aom_coopPickupFlag(2, 0, static_cast<int32_t>(areaId), static_cast<int32_t>(gexId), hb)) {
        return (*h >> hb) & 1;
    }
    uint8_t* const table = gexsFlags();
    uint8_t* p = nullptr;
    int32_t bit = 0;
    if (areaId < 100 && gexId < 64) {
        bit = static_cast<int32_t>((static_cast<uint32_t>(areaId) << 6) + static_cast<uint32_t>(gexId));
        p = table + (bit >> 3);
    }
    if (p == nullptr) {
        return 0;
    }
    return (*p >> (bit & 7)) & 1;
}

}  // namespace gamecore
