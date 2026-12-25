#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "path_info_struct.h"
#include "coop_path_backend.h"
#include "user_path_work_struct.h"

namespace manager {
std::uint8_t* getPointData(std::uint8_t* array, std::int32_t index);        // 0x402E3C80
std::uint8_t* getConnectLineArray(std::uint8_t* base, std::int32_t index);  // 0x402E3CC0
std::uint8_t* getLineData(std::uint8_t* array, std::int32_t index);         // 0x402E3D18
}  // namespace manager

namespace gamecore {

// Exact port of getNearPointPosUserPathWork (RETAIL GAMECORE 0x401F70B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D8B78 -- five arguments (attribute mask, point type), work +0x3C50, returns 1/0
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getNearPointPosUserPathWork is hookable
inline std::int32_t getNearPointPosUserPathWork(std::uint8_t* workRaw, std::uint8_t* outPos, const std::uint8_t* refPos,
                                                std::int32_t attrMask, std::int32_t pointTypeId) {
    AOM_MOD_HOOK(getNearPointPosUserPathWork, workRaw, outPos, refPos, attrMask, pointTypeId);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    // f20: 0x401F70C8/0x401F7140, *(float*)0x40233AB8, bit pattern 0x7FFFFFFF.
    float best = 3.4028235e38f;
    std::int32_t bestPoint = -1;   // sp+20 (0x401F711C)
    std::int32_t bestAreaId = -1;  // sp+24 (0x401F712C)

    const std::int64_t mask64 = static_cast<std::int64_t>(attrMask);

    // 0x401F70F0..0x401F7130: area = 0x40230BF8 + work[0x3C50] * 152.
    ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(work)[work->areaIdx];

    // 0x401F7138: entry count at +0x90; `blez` skips the whole scan.
    std::int32_t entryCount = area->entryCount;
    if (entryCount > 0) {
        std::int32_t i = 0;  // sp+28
        do {
            // 0x401F7168/0x401F716C: field0 carries the id, field1 the point count.
            std::uint8_t* const listCount =
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(area->rec00[i].pointDataHeader.addr));
            // 0x401F7170 / 0x401F717C: either being empty continues the outer loop.
            // NOTE the `lw s2,28(a0)` at 0x401F7174 is a PLAIN-branch delay slot, so it runs even
            // when the branch is taken; it is dead in that case.
            if (listCount != nullptr) {
                const std::int32_t areaId = area->rec00[i].pathData->areaType;
                if (*reinterpret_cast<std::int32_t*>(listCount) != 0) {
                    std::uint32_t pt = 0;  // s4
                    do {
                        // --- inlined getPointDataByAreaIdx(work, pt, areaId) -----
                        std::uint8_t* point = nullptr;  // s0
                        {
                            ::gamecore::PathInfo* const a = &::gamecore::coopPathTableOf(work)[work->areaIdx];
                            const std::int32_t n = a->entryCount;
                            const ::gamecore::PathAreaInfo* hit = nullptr;
                            for (std::int32_t k = 0; k < n; ++k) {
                                const ::gamecore::PathAreaInfo* const e = &a->rec00[k];
                                if (e->pathData->areaType == areaId) {
                                    hit = e;
                                    break;
                                }
                            }
                            if (hit != nullptr) {
                                point =
                                    ::manager::getPointData(reinterpret_cast<std::uint8_t*>(
                                                                static_cast<std::uintptr_t>(hit->pointDataHeader.addr)),
                                                            static_cast<std::int32_t>(pt));  // 0x401F71F4
                            }
                        }

                        // 0x401F7218/0x401F7220: RETAIL gates the point on `attrMask & flags`,
                        // where preview tested bit 0 alone (`andi v0,v0,0x0001`).
                        const std::int64_t flags = static_cast<std::int64_t>(
                            reinterpret_cast<::gamecore::UserPathPointData*>(point)->attrFlags);
                        if ((mask64 & flags) != 0) {
                            // --- inlined getConnectLineArrayByAreaIdx(work, pt, areaId)
                            std::uint8_t* conn = nullptr;  // v1 -> s1
                            {
                                ::gamecore::PathInfo* const a = &::gamecore::coopPathTableOf(work)[work->areaIdx];
                                const std::int32_t n = a->entryCount;
                                const ::gamecore::PathAreaInfo* hit = nullptr;
                                for (std::int32_t k = 0; k < n; ++k) {
                                    const ::gamecore::PathAreaInfo* const e = &a->rec00[k];
                                    if (e->pathData->areaType == areaId) {
                                        hit = e;
                                        break;
                                    }
                                }
                                if (hit != nullptr) {
                                    conn = ::manager::getConnectLineArray(
                                        reinterpret_cast<std::uint8_t*>(
                                            static_cast<std::uintptr_t>(hit->pointDataHeader.addr)),
                                        static_cast<std::int32_t>(pt));  // 0x401F729C
                                }
                            }

                            // 0x401F7258 `daddu s7,zero,zero` is the delay slot of the PLAIN
                            // `blez` at 0x401F7254, so it always runs -- once per point.
                            bool qualifies = false;  // s7
                            // 0x401F72A8: connect count at point+0x10.
                            if (reinterpret_cast<::gamecore::UserPathPointData*>(point)->connectLineCount != 0) {
                                std::uint32_t c = 0;          // s3
                                std::uint8_t* cursor = conn;  // s1, uint16 stride
                                do {
                                    // 0x401F72E8: line index is a uint16 read BEFORE the scan (a
                                    // `blez` delay slot, so it always runs).
                                    const std::uint16_t lineIdx = *reinterpret_cast<std::uint16_t*>(cursor);
                                    // --- inlined getLineDataByAreaIdx(work, lineIdx, areaId)
                                    std::uint8_t* lineData = nullptr;
                                    {
                                        ::gamecore::PathInfo* const a =
                                            &::gamecore::coopPathTableOf(work)[work->areaIdx];
                                        const std::int32_t n = a->entryCount;
                                        const ::gamecore::PathAreaInfo* hit = nullptr;
                                        for (std::int32_t k = 0; k < n; ++k) {
                                            const ::gamecore::PathAreaInfo* const e = &a->rec00[k];
                                            if (e->pathData->areaType == areaId) {
                                                hit = e;
                                                break;
                                            }
                                        }
                                        if (hit != nullptr) {
                                            lineData = ::manager::getLineData(
                                                reinterpret_cast<std::uint8_t*>(
                                                    static_cast<std::uintptr_t>(hit->lineDataHeader.addr)),
                                                static_cast<std::int32_t>(lineIdx));  // 0x401F7328
                                        }
                                    }
                                    // 0x401F7334 / 0x401F7340: both arms converge on
                                    // `lw v1,8(<lineData>)` -- 32 BITS in retail, where preview
                                    // used a 64-bit `ld`.  Sign-extended into the 64-bit register.
                                    const std::int64_t attr = static_cast<std::int64_t>(static_cast<std::int32_t>(
                                        reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags));
                                    // 0x401F7348 `bnel v0,zero`: bit 2 set REJECTS the line and
                                    // continues (its delay slot reloads the count, so the loop
                                    // test still runs).
                                    if ((attr & ::gamecore::kPathLineClosed) == 0) {
                                        // 0x401F7358 `bnel v0,zero`: the mask hit ACCEPTS, and its
                                        // delay slot `addiu s7,zero,1` runs only when taken.
                                        if ((mask64 & attr) != 0) {
                                            qualifies = true;
                                            break;
                                        }
                                    }
                                    ++c;
                                    cursor += 2;  // 0x401F7370
                                } while (c < reinterpret_cast<::gamecore::UserPathPointData*>(point)->connectLineCount);
                            }

                            if (qualifies) {
                                // 0x401F737C..0x401F7394: VU0 squared distance --
                                // vsub.xyzw, vmul.xyz, vaddbc.x.y, vaddbc.x.z, qmfc2 x.
                                const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(point), ::vu0::load(refPos));
                                const ::vu0::vec4f sq = ::vu0::vmul(d, d);
                                const float d2 = ::vu0::detail_vu0::vuAdd(::vu0::detail_vu0::vuAdd(sq.x, sq.y), sq.z);
                                // 0x401F739C `c.olt.s f0,f20` + `bc1fl`: the update runs exactly
                                // when d2 < best.
                                if (d2 < best) {
                                    bool accept = true;
                                    if (pointTypeId != -1) {
                                        const std::int32_t kind =
                                            reinterpret_cast<::gamecore::UserPathPointData*>(point)->eventId;
                                        accept = (kind == pointTypeId);
                                    }
                                    if (accept) {
                                        bestPoint = static_cast<std::int32_t>(pt);
                                        best = d2;            // 0x401F73C8 mov.s f20,f0
                                        bestAreaId = areaId;  // 0x401F73CC
                                    }
                                }
                            }
                        }
                        ++pt;
                        // 0x401F73D8 `sltu` -- the point count is compared UNSIGNED and re-read
                        // from listCount every iteration.
                    } while (pt < *reinterpret_cast<std::uint32_t*>(listCount));
                }
            }
            // 0x401F73E4..0x401F7408.  The two `continue` branches land at 0x401F73EC and skip the
            // count reload at 0x401F73E8; nothing writes the table, so the reloaded value is the
            // same one.
            entryCount = area->entryCount;
            ++i;
        } while (i < entryCount);
    }

    // 0x401F7418: nothing qualified -> 0x401F74C0 `daddu v0,zero,zero`, outPos untouched.
    if (bestPoint == -1) {
        return 0;
    }

    // 0x401F741C..0x401F7494: re-resolve the winning point.  Note this last scan compares against
    // bestAreaId (sp+24), not the loop's areaId.
    std::uint8_t* winner = nullptr;
    {
        ::gamecore::PathInfo* const a = &::gamecore::coopPathTableOf(work)[work->areaIdx];
        const std::int32_t n = a->entryCount;
        const ::gamecore::PathAreaInfo* hit = nullptr;
        for (std::int32_t k = 0; k < n; ++k) {
            const ::gamecore::PathAreaInfo* const e = &a->rec00[k];
            if (e->pathData->areaType == bestAreaId) {
                hit = e;
                break;
            }
        }
        if (hit != nullptr) {
            winner = ::manager::getPointData(
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(hit->pointDataHeader.addr)),
                bestPoint);  // 0x401F7490
        }
    }
    // 0x401F74A8: a null winner falls to 0x401F74C0 and returns 0.
    if (winner == nullptr) {
        return 0;
    }
    // 0x401F74B0 `lq v1,0(v0)` / 0x401F74BC `sq v1,0(a0)` -- one quadword, in the delay slot of
    // the plain `beq` that carries 0x401F74B4's `addiu v0,zero,1` to the epilogue.
    std::memcpy(outPos, winner, 16);
    return 1;
}

}  // namespace gamecore
