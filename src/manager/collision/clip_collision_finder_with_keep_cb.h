#pragma once

#include <cstdint>
#include <cstring>
#include <cstdio>
#include "../../kernel/memory/ps2_memory.h"
#include "collision_edge_link_db_struct.h"

// ClipCollisionFinderWithKeep4DSlopeLimitCB's two callback words (link_bridges.h).
extern "C" std::int32_t aomcc_clip_keep4dFilter(std::uint32_t ps2CodeWord, std::int32_t record, std::uint8_t* userData);
extern "C" void aomcc_clip_keep4dHit(std::uint32_t ps2CodeWord, std::int32_t record, std::int32_t result,
                                     std::uint8_t* userData);
// ClipCollisionFinderWithKeepSlopeLimitCB's MANAGER-side callback words (link_bridges.h).
extern "C" std::int32_t aomcc_clip_keepSlopeFilter(std::uint32_t ps2CodeWord, std::int32_t record,
                                                   std::uint8_t* userData);
extern "C" void aomcc_clip_keepSlopeHit(std::uint32_t ps2CodeWord, std::int32_t record, std::int32_t result,
                                        std::uint8_t* userData);

namespace manager {

uint64_t testSegmentGeometryIntersection(float margin, int32_t* outHit, int32_t* outPlane, const float* segStart,
                                         const float* segEnd,
                                         uint64_t surface);  // 0x402972E0
std::uint32_t collConstraintSolver(float scale, std::uint32_t* out, std::uint32_t* outPlane, const float* segStart,
                                   std::uint32_t* state,
                                   std::uint64_t surface);  // 0x40297A78
inline std::uint32_t collConstraintSolver4D(float scale, std::uint32_t* out, std::uint32_t* outPlane,
                                            const float* point, const float* startPos, const std::uint32_t* state,
                                            const std::int32_t* entry);
std::uint32_t checkCharEdgeWorker(std::int32_t edgeWork, const std::uint8_t* edgeRec, std::int32_t unusedGeoDb,
                                  std::uint8_t* posVec, std::int32_t finder, std::int32_t unusedZero,
                                  std::uint8_t* invMatrix);                    // 0x402559E8
int32_t GetCollisionDBEdgeInfoNext3(int32_t* out, const int32_t* collResult);  // 0x40295BA0
int32_t* findNearbyCollisionSurface(const int32_t* surface,
                                    int32_t* finder);  // 0x40255810
std::uint32_t collisionMultiDepSurfBoundary(float scaleLimit, std::uint8_t* hitOutA, std::uint8_t* outB,
                                            std::uint8_t* basis, std::uint8_t* rayDesc, std::uint8_t* entry,
                                            std::uint8_t* keyDB);  // 0x40299028
std::int32_t transformCollisionPoint(float* outPoint, const std::int32_t* entry, const float* refParam,
                                     std::int32_t useCurrent);  // 0x40293B68

namespace dynclose_re_xz_adapters_detail {

// Exact port of checkStateAndCopyVector (PREVIEW MANAGER 0x402A4290)
// Name invented: not in the binary
// UPGRADED: mods -- checkStateAndCopyVector is hookable
// float-restored.
inline std::uint32_t checkStateAndCopyVector(std::uint8_t* hitBuf,         // a0 -> s3
                                             std::uint8_t* keepBuf,        // a1 -> s2
                                             const float* endPos,          // a2 -> s0
                                             const std::uint8_t* bestVec,  // a3 (quad read once)
                                             const std::uint8_t* entry,    // t0 -> s1 (8-byte record)
                                             float limit) {                // f12 -> f20
    AOM_MOD_HOOK(checkStateAndCopyVector, hitBuf, keepBuf, endPos, bestVec, entry, limit);
    // local[0..15] = *(q*)bestVec        (lq 0x400F42C0 / sq 0x400F42CC)
    alignas(16) std::uint8_t localVec[16];
    std::memcpy(localVec, bestVec, 16);

    // jal 0x402972E0 — a0=hitBuf, a1=keepBuf, a2=endPos, a3=local, t0=entry,
    // f12 unchanged. Float-first port takes the entry's two words by value.
    std::uint64_t entryVal;
    std::memcpy(&entryVal, entry, sizeof(entryVal));
    const std::uint64_t r = ::manager::testSegmentGeometryIntersection(
        limit, reinterpret_cast<std::int32_t*>(hitBuf), reinterpret_cast<std::int32_t*>(keepBuf), endPos,
        reinterpret_cast<const float*>(localVec), entryVal);

    bool found = false;                            // 0x400F42F4 (delay slot)
    if (r == 1) {                                  // bne v1,s1 0x400F42F0
        std::memcpy(localVec, hitBuf + 0x40, 16);  // lq 0x400F42F8 / sq 0x400F4300
        found = true;                              // 0x400F42FC
    }
    if (r != 0) {      // bne v1,zero 0x400F4304
        return found;  // r==2 => 0, no solver call
    }

    // jal 0x40297A78 — same registers, f12=f20 (restored 0x400F42E8).
    // surface = t0, the entry record ADDRESS (zero-extended).
    const std::uint32_t r2 = ::manager::collConstraintSolver(
        limit, reinterpret_cast<std::uint32_t*>(hitBuf), reinterpret_cast<std::uint32_t*>(keepBuf), endPos,
        reinterpret_cast<std::uint32_t*>(localVec),
        static_cast<std::uint64_t>(static_cast<std::uint32_t>(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))))));
    if (r2 != 0) {  // movn 0x400F4314
        found = true;
    }
    return found;
}

}  // namespace dynclose_re_xz_adapters_detail

// Exact port of ClipCollisionFinderWithKeep (RETAIL MANAGER 0x402AD128)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0CC0 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderWithKeep is hookable
inline std::int32_t ClipCollisionFinderWithKeep(std::uint8_t* out, const float* endPos, const std::uint8_t* startPos,
                                                const std::int32_t* finder, float limit) {
    AOM_MOD_HOOK(ClipCollisionFinderWithKeep, out, endPos, startPos, finder, limit);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    using namespace dynclose_re_xz_adapters_detail;

    // count = min(finderObj->entryCount, finderObj->capacity)    (slt/movn 0x400F0CF8/0x400F0CFC)
    std::int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count) {
        count = finderObj->capacity;
    }
    if (count == 0) {  // beq 0x400F0D00 — out untouched
        return 0;
    }

    // *(q*)out = *(q*)startPos             (lq 0x400F0D08 / sq 0x400F0D20 —
    // delay slot of the dead count-1==-1 guard; executes whenever count != 0)
    std::memcpy(out, startPos, 16);

    // Frame slots sp+16 / sp+0 — single buffers REUSED across iterations,
    // never cleared (reproduced: declared once, outside the loop).
    alignas(16) std::uint8_t hitBuf[80];
    alignas(16) std::uint8_t keepBuf[16];

    const std::uint8_t* entry = reinterpret_cast<std::uint8_t*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(finderObj->entryArray.addr)));
    bool found = false;  // s4

    // Loop counter count-1 down to -1 (bne 0x400F0D80); records walk ASCENDING
    // (addiu s0,s0,8 in the loop-back delay slot 0x400F0D84).
    for (std::int32_t ctr = count - 1; ctr != -1; --ctr, entry += 8) {
        if (*reinterpret_cast<const std::int32_t*>(entry) != 0) {  // beq 0x400F0D34
            // jal 0x402A4290 — a0=hitBuf, a1=keepBuf, a2=endPos, a3=out
            // (current best), t0=entry, f12=f20 (mov.s 0x400F0D50).
            const std::uint32_t r = checkStateAndCopyVector(hitBuf, keepBuf, endPos, out, entry, limit);
            if (r != 0) {                                    // beq 0x400F0D54
                found = true;                                // 0x400F0D5C
                std::memcpy(out + 0x00, hitBuf + 0x40, 16);  // sq 0x400F0D64
                std::memcpy(out + 0x10, keepBuf, 16);        // sq 0x400F0D68
                std::memcpy(out + 0x20, entry, 8);           // sw 0x400F0D70/78
            }
        }
    }
    return found;  // bne 0x400F0D88 / v0=1 / v0=0
}

// Exact port of ClipCollisionFinderWithKeepSlopeLimitCB (RETAIL MANAGER 0x402AD780)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A11E0 -- the volume pass slopes from a start point seeded with the end position and moved by codes 5/6; the two passes share one frame
// UPGRADED: mods -- ClipCollisionFinderWithKeepSlopeLimitCB is hookable
//   UNRECOVERABLE: the SOURCE ORDER of the float against the integers. GPR and
//   FP argument registers come from independent pools on PS2, so every
//   permutation that keeps the integers in a0..t3 order and the float in f12
//   compiles to byte-identical code; the disassembly cannot separate them.
//   CHOICE: float LAST. Tie-breaker = the sibling ClipCollisionFinderWithKeep in this file and the
//   sole demander clip_collision_direct_callback_one_obj.h's fra_ls adapter, which carry the float last.
//
//   The frame quads overlap across the passes, so they are one array: the volume pass uses
//   sp+32 (hit, 80 bytes), sp+16 (keep) and sp+0 (slope start); the finder pass uses sp+16 (hit),
//   sp+0 (keep) and sp+96 (local).
//
//   NOT null-tested: the filter callback (both binary call sites gate on it themselves).
inline std::int32_t ClipCollisionFinderWithKeepSlopeLimitCB(std::uint8_t* outHit,         // a0 -> s3
                                                            std::uint8_t* endPos,         // a1 -> sp+0x70
                                                            const std::uint8_t* srcQuad,  // a2 (quad copied into *out)
                                                            const std::int32_t* collFinder,  // a3 -> s7
                                                            std::uint8_t* volList,           // t0 -> s4
                                                            std::int32_t filterCB,           // t1 -> sp+0x74
                                                            std::int32_t postCB,             // t2 -> s6
                                                            std::uint8_t* userData,          // t3 -> s5
                                                            float limit) {                   // f12 -> f20
    AOM_MOD_HOOK(ClipCollisionFinderWithKeepSlopeLimitCB, outHit, endPos, srcQuad, collFinder, volList, filterCB,
                 postCB, userData, limit);
    using namespace dynclose_re_xz_adapters_detail;

    std::uint8_t* const out = outHit;
    const std::uint32_t filterWord = static_cast<std::uint32_t>(filterCB);
    const std::uint32_t postWord = static_cast<std::uint32_t>(postCB);
    std::memcpy(out, srcQuad, 16);

    alignas(16) std::uint8_t sp0[0x10] = {};
    alignas(16) std::uint8_t hitRec[0x60] = {};
    std::int32_t found = 0;  // s8

    // ---- volume list (t0), stride 20 ----
    if (volList != nullptr) {
        const ::manager::CollisionEdgeLinkDB* const volDB =
            reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(volList);
        const std::int32_t n = volDB->entryCount;
        if (n != 0) {
            const std::uint8_t* entry =
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(volDB->entries.addr));
            std::memcpy(sp0, endPos, 16);
            for (std::int32_t ctr = n - 1; ctr != -1; --ctr, entry += 20) {
                if (aomcc_clip_keepSlopeFilter(
                        filterWord,
                        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))),
                        userData) == 0)
                    continue;
                const std::uint32_t r = ::manager::collisionMultiDepSurfBoundary(
                    limit, hitRec + 0x10, hitRec, sp0, out, const_cast<std::uint8_t*>(entry), volList);
                if (r == 0)
                    continue;
                if (r - 5u < 2u)
                    std::memcpy(sp0, hitRec + 0x50, 16);
                found = static_cast<std::int32_t>(r);
                std::memcpy(out + 0x00, hitRec + 0x50, 16);
                std::memcpy(out + 0x10, hitRec, 16);
                std::memcpy(out + 0x20, entry, 8);
                if (postCB != 0)
                    aomcc_clip_keepSlopeHit(
                        postWord,
                        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))),
                        found, userData);
            }
        }
    }

    // ---- finder list (a3), stride 8; finder[0..2] are read before s7 is repurposed ----
    const std::int32_t* const finder = collFinder;
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    std::int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count)
        count = finderObj->capacity;
    if (count != 0) {
        const std::uint8_t* entry = reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(finderObj->entryArray.addr)));
        for (std::int32_t ctr = count - 1; ctr != -1; --ctr, entry += 8) {
            if (*reinterpret_cast<const std::int32_t*>(entry) == 0)
                continue;
            if (aomcc_clip_keepSlopeFilter(
                    filterWord,
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))),
                    userData) == 0)
                continue;
            std::memcpy(hitRec + 0x50, out, 16);  // the jal's delay slot
            bool hit = false;
            std::uint64_t entryVal;
            std::memcpy(&entryVal, entry, sizeof(entryVal));
            const std::uint64_t r = ::manager::testSegmentGeometryIntersection(
                limit, reinterpret_cast<std::int32_t*>(hitRec), reinterpret_cast<std::int32_t*>(sp0),
                reinterpret_cast<const float*>(endPos), reinterpret_cast<const float*>(hitRec + 0x50), entryVal);
            if (r == 1) {
                std::memcpy(hitRec + 0x50, hitRec + 0x40, 16);
                hit = true;
            }
            if (r == 0) {
                const std::uint32_t r2 = ::manager::collConstraintSolver(
                    limit, reinterpret_cast<std::uint32_t*>(hitRec), reinterpret_cast<std::uint32_t*>(sp0),
                    reinterpret_cast<const float*>(endPos), reinterpret_cast<std::uint32_t*>(hitRec + 0x50),
                    static_cast<std::uint64_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))));
                if (r2 != 0)
                    hit = true;
            }
            if (!hit)
                continue;
            found = hit;
            std::memcpy(out + 0x00, hitRec + 0x40, 16);
            std::memcpy(out + 0x10, sp0, 16);
            std::memcpy(out + 0x20, entry, 8);
            if (postCB != 0)
                aomcc_clip_keepSlopeHit(
                    postWord,
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))),
                    found, userData);
        }
    }
    return found;
}

// Exact port of ClipCollisionFinderWithKeep4DSlopeLimitCB (RETAIL MANAGER 0x402A60B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1420 -- each entry is transformed from the start point
// first; codes 5/6 move the slope start; the keep fallback is collConstraintSolver4D
// UPGRADED: mods -- ClipCollisionFinderWithKeep4DSlopeLimitCB is hookable
// UNRECOVERABLE: the source position of the float among the eight integers (independent PS2
// argument pools). CHOICE: float last, as the sibling ClipCollisionFinderWithKeepSlopeLimitCB above,
// whose call sites in charrootdyn_HslidecollisionCB stage the same registers.
inline std::int32_t ClipCollisionFinderWithKeep4DSlopeLimitCB(std::uint8_t* outHit, std::uint8_t* a1_endPos,
                                                              const std::uint8_t* srcQuad,
                                                              const std::int32_t* collFinder, std::uint8_t* volList,
                                                              std::int32_t filterCB, std::int32_t hitCB,
                                                              std::uint8_t* userData, float limit) {
    AOM_MOD_HOOK(ClipCollisionFinderWithKeep4DSlopeLimitCB, outHit, a1_endPos, srcQuad, collFinder, volList, filterCB,
                 hitCB, userData, limit);
    using namespace dynclose_re_xz_adapters_detail;

    std::uint8_t* const out = outHit;
    const std::uint32_t filterWord = static_cast<std::uint32_t>(filterCB);
    const std::uint32_t hitWord = static_cast<std::uint32_t>(hitCB);
    const float* const startPos = reinterpret_cast<const float*>(a1_endPos);
    const auto recordWord = [](const std::uint8_t* entry) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry)));
    };

    alignas(16) std::uint8_t sp0[0x10] = {};
    alignas(16) std::uint8_t hitRec[0x60] = {};
    alignas(16) std::uint8_t sp70[0x10] = {};
    std::int32_t found = 0;

    std::memcpy(out, srcQuad, 16);

    if (volList != nullptr) {
        const std::int32_t n = reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(volList)->entryCount;
        if (n != 0) {
            std::memcpy(sp0, startPos, 16);
            const std::uint8_t* entry = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
                reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(volList)->entries.addr));
            for (std::int32_t ctr = n - 1; ctr != -1; --ctr, entry += 20) {
                if (aomcc_clip_keep4dFilter(filterWord, recordWord(entry), userData) == 0)
                    continue;
                ::manager::transformCollisionPoint(reinterpret_cast<float*>(sp70),
                                                   reinterpret_cast<const std::int32_t*>(entry),
                                                   reinterpret_cast<const float*>(sp0), 1);
                const std::uint32_t r = ::manager::collisionMultiDepSurfBoundary(
                    limit, hitRec + 0x10, hitRec, sp70, out, const_cast<std::uint8_t*>(entry), volList);
                if (r == 0)
                    continue;
                if (r - 5 < 2)
                    std::memcpy(sp0, hitRec + 0x50, 16);
                found = static_cast<std::int32_t>(r);
                std::memcpy(out + 0x00, hitRec + 0x50, 16);
                std::memcpy(out + 0x10, hitRec, 16);
                std::memcpy(out + 0x20, entry, 8);
                if (hitWord != 0)
                    aomcc_clip_keep4dHit(hitWord, recordWord(entry), found, userData);
            }
        }
    }

    const std::int32_t* const finder = collFinder;
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    std::int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count)
        count = finderObj->capacity;
    if (count == 0)
        return found;
    const std::uint8_t* entry = reinterpret_cast<std::uint8_t*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(finderObj->entryArray.addr)));
    for (std::int32_t ctr = count - 1; ctr != -1; --ctr, entry += 8) {
        if (*reinterpret_cast<const std::int32_t*>(entry) == 0)
            continue;
        if (aomcc_clip_keep4dFilter(filterWord, recordWord(entry), userData) == 0)
            continue;
        ::manager::transformCollisionPoint(reinterpret_cast<float*>(hitRec + 0x50),
                                           reinterpret_cast<const std::int32_t*>(entry), startPos, 1);
        std::memcpy(sp70, out, 16);
        std::uint64_t entryVal;
        std::memcpy(&entryVal, entry, sizeof(entryVal));
        const std::uint64_t r = ::manager::testSegmentGeometryIntersection(
            limit, reinterpret_cast<std::int32_t*>(hitRec), reinterpret_cast<std::int32_t*>(sp0),
            reinterpret_cast<const float*>(hitRec + 0x50), reinterpret_cast<const float*>(sp70), entryVal);
        bool hit = false;
        if (r == 1) {
            hit = true;
            std::memcpy(sp70, hitRec + 0x40, 16);
        }
        if (r == 0 && ::manager::collConstraintSolver4D(limit, reinterpret_cast<std::uint32_t*>(hitRec),
                                                        reinterpret_cast<std::uint32_t*>(sp0),
                                                        reinterpret_cast<const float*>(hitRec + 0x50), startPos,
                                                        reinterpret_cast<const std::uint32_t*>(sp70),
                                                        reinterpret_cast<const std::int32_t*>(entry)) != 0)
            hit = true;
        if (!hit)
            continue;
        found = hit;
        std::memcpy(out + 0x00, hitRec + 0x40, 16);
        std::memcpy(out + 0x10, sp0, 16);
        std::memcpy(out + 0x20, entry, 8);
        if (hitWord != 0)
            aomcc_clip_keep4dHit(hitWord, recordWord(entry), found, userData);
    }
    return found;
}

// Exact port of charrootdyn_detectCharEdge (PREVIEW MANAGER 0x4025ED50) — register-faithful
// UPGRADED: mods -- charrootdyn_detectCharEdge is hookable
inline std::int32_t charrootdyn_detectCharEdge(std::int32_t edgeWork, std::int32_t geoDB, std::uint8_t* geoPos,
                                               std::int32_t finder, std::int32_t t0_zero, std::uint8_t* invMatrix,
                                               float f12) {
    AOM_MOD_HOOK(charrootdyn_detectCharEdge, edgeWork, geoDB, geoPos, finder, t0_zero, invMatrix, f12);
    using namespace dynclose_re_xz_adapters_detail;

    std::uint8_t* ew = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(edgeWork));
    // Prologue stores (0x400AED9C..0x400AEDB4; +0x3C is the jal delay slot):
    std::memset(ew + 0x20, 0, 4);
    std::memcpy(ew + 0x98, &f12, 4);
    std::memcpy(ew + 0x38, &f12, 4);
    std::memset(ew + 0x80, 0, 4);
    std::memset(ew + 0x8C, 0, 4);
    std::memcpy(ew + 0x3C, &f12, 4);

    // sp+0..143 — 9 records x 16 bytes (frame 0xE0, saves start at sp+144).
    alignas(16) std::int32_t buf[36] = {};

    // jal 0x40295BA0 — (a0=buf, a1=geoDB)
    std::int32_t cnt = ::manager::GetCollisionDBEdgeInfoNext3(
        buf, reinterpret_cast<const std::int32_t*>(
                 reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(geoDB)))));

    // Loop 1 (0x400AEDC4..0x400AEDF8): records ASCENDING, exactly cnt calls.
    // Worker regs: a0=edgeWork, a1=record, a2=geoDB, a3=geoPos,
    //              t0=a3_orig, t1=t0_orig, t2=t1_orig.
    std::uint32_t result = 0;  // s4
    for (std::int32_t i = 0; i < cnt; ++i) {
        result |= ::manager::checkCharEdgeWorker(edgeWork, reinterpret_cast<const std::uint8_t*>(buf) + i * 16, geoDB,
                                                 geoPos, finder, t0_zero, invMatrix);
    }

    if (result == 0) {  // bne 0x400AEE00
        // jal 0x40255810 — (a0=geoDB, a1=a3_orig)
        std::int32_t* fb = ::manager::findNearbyCollisionSurface(
            reinterpret_cast<const std::int32_t*>(
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(geoDB)))),
            reinterpret_cast<std::int32_t*>(
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(finder)))));
        if (fb != nullptr) {  // beq 0x400AEE18
            // jal 0x40295BA0 — (a0=buf, a1=fb)
            cnt = ::manager::GetCollisionDBEdgeInfoNext3(buf, fb);
            result = 0;  // 0x400AEE28 (re-cleared)
            // Loop 2 (0x400AEE38..0x400AEE70): identical, dbPtr = fb.
            const std::int32_t fbAddr =
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(fb)));
            for (std::int32_t i = 0; i < cnt; ++i) {
                result |= ::manager::checkCharEdgeWorker(edgeWork, reinterpret_cast<const std::uint8_t*>(buf) + i * 16,
                                                         fbAddr, geoPos, finder, t0_zero, invMatrix);
            }
        }
    }
    return static_cast<std::int32_t>(result);  // v0 = s4
}

}  // namespace manager
