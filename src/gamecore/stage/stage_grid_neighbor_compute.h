#pragma once

#include <cstdint>
#include "stage_align_param_struct.h"
#include "segment_variation_swap.h"      // getSegmentIndexFromCoords, checkSegmentInGridCell
#include "../../link/canonical_decls.h"  // manager::iosInitKPrintfContext

namespace gamecore {

extern int DldSysUndefSymbol;

// Exact port of computeStageGridNeighbors (RETAIL GAMECORE 0x40128770), unnamed FUN_40124c98
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40124C98 -- the cell-link pass skips segments already covered; the covered list is terminated
// UPGRADED: mods -- computeStageGridNeighbors is hookable
// a0 = output list (s4), a1 = the previous list (s3); both end at their first negative entry.
// getSegmentIndexFromCoords overwrites a0 before reading it, so every call passes 0.
inline void computeStageGridNeighbors(int32_t* outList, int32_t* srcList) {
    AOM_MOD_HOOK(computeStageGridNeighbors, outList, srcList);
    namespace pm = ::kernel::ps2mem;

    constexpr uint32_t kInfo = cell::gamecore::stageManagerState;       // sect 5 +0xFC0
    constexpr uint32_t kChips = cell::gamecore::stageLayoutData;        // sect 5 +0xFC4
    constexpr uint32_t kVariation = cell::gamecore::segmentVariation;   // sect 5 +0xFCC
    constexpr uint32_t kCount = cell::gamecore::stageGridCoveredCount;  // sect 5 +0xFD8
    constexpr uint32_t kPos =
        (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, cameraPos));  // gcGlobalVar +0x340
    constexpr uint32_t kKCtx = cell::gamecore::stageGridKCtx;                          // sect 11 +0x4BD0
    constexpr uint32_t kCovered = cell::gamecore::stageCoveredChipList;                // sect 11 +0x4C18

    // No null test at any of the 19 sites: a null entity reads and writes page 0 (the shadow).
    StageAlignParam* const info = pm::ps2ptr<StageAlignParam>(static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kInfo)));
    const float chipW = info->chipWidth;
    const float chipH = info->chipHeight;
    const int32_t stepZ = static_cast<int32_t>(::vu0::ps2_div(chipH, static_cast<float>(info->subDivZ)));  // s8
    const int32_t x =
        static_cast<int32_t>(chipW * static_cast<float>(info->chipCountX) * 0.5f - *pm::ps2ptr<float>(kPos));
    const int32_t z =
        static_cast<int32_t>(*pm::ps2ptr<float>(kPos + 8u) + chipH * static_cast<float>(info->chipCountZ) * 0.5f);
    const int32_t stepX = static_cast<int32_t>(::vu0::ps2_div(chipW, static_cast<float>(info->subDivX)));  // s1
    const int32_t cz = z / stepZ, rz = z % stepZ;  // rz spilled to sp+0
    const int32_t cx = x / stepX, rx = x % stepX;  // trapped on stepX == 0

    const int32_t seg0 = getSegmentIndexFromCoords(0, cx, cz);
    if (seg0 < 0) {
        int32_t i = 0;
        for (; srcList[i] >= 0; ++i)
            outList[i] = srcList[i];
        outList[i] = -1;
        return;
    }
    uint32_t rec2 = 0;
    {
        const uint32_t ref =
            (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
             static_cast<uint32_t>(((seg0) >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask) * 0x9Cu +
             8u) +
            (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kVariation)) << 2);
        const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            rec2 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const uint32_t segmentRef =
        rec2 + static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg0) << 27) >> 27) * 0x3C) + 0x38u;

    const int32_t w = ::kernel::getDrawScreenWidth();
    ::manager::iosInitKPrintfContext(static_cast<float>(-w) * 0.5f + 30.0f, 130.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                                     ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kKCtx)), 1u, 0u);

    for (uint32_t p = kCovered; *pm::ps2ptr<int32_t>(p) >= 0; p += 4u) {
        const int32_t seg = *pm::ps2ptr<int32_t>(p);
        uint32_t rec3 = 0;
        {
            const uint32_t ref =
                (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                 static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask) *
                     0x9Cu +
                 8u);
            const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                rec3 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        const uint32_t f =
            rec3 + static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) * 0x3C) + 4u;
        *pm::ps2ptr<int32_t>(f) = static_cast<int32_t>(static_cast<uint32_t>(*pm::ps2ptr<int32_t>(f)) & 0xFFFFFFFDu);
    }
    *pm::ps2ptr<int32_t>(kCount) = 0;

    int32_t n = 0;  // s1
    {
        const int32_t s = getSegmentIndexFromCoords(0, cx, cz);
        if (s >= 0) {
            if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                outList[n] = s;
                ++n;
            } else {
                const int32_t seg = s;
                uint32_t rec1 = 0;
                {
                    const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                          static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                ::gamecore::kStageSegAreaMask) *
                                              0x9Cu +
                                          8u);
                    const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                        rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                const uint32_t flagCell =
                    rec1 +
                    static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) * 0x3C) + 4u;
                const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
            }
        }
    }
    const int32_t half = stepX >> 1, m = stepX >> 6;
    if (rx < half - m) {
        {
            const int32_t s = getSegmentIndexFromCoords(0, cx - 1, cz);
            if (s >= 0) {
                if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                    outList[n] = s;
                    ++n;
                } else {
                    const int32_t seg = s;
                    uint32_t rec1 = 0;
                    {
                        const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                              static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                    ::gamecore::kStageSegAreaMask) *
                                                  0x9Cu +
                                              8u);
                        const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                            rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                   tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    const uint32_t flagCell =
                        rec1 +
                        static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) * 0x3C) +
                        4u;
                    const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                    *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                    const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                    *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                    *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                }
            }
        }
        {
            const int32_t dx = cx - 1;
            const int32_t halfZ = stepZ >> 1, mZ = stepZ >> 6;
            if (rz < halfZ - mZ) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, cz - 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, cz - 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            } else if (halfZ + mZ < rz) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, cz + 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, cz + 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            } else {
                int32_t ezC = cz - 1;
                {
                    bool hit = false;
                    {
                        const int32_t s = getSegmentIndexFromCoords(0, cx, cz - 1);
                        if (s >= 0)
                            for (const int32_t* p = srcList; *p >= 0; ++p)
                                if (*p == s) {
                                    hit = true;
                                    break;
                                }
                    }
                    if (!hit) {
                        {
                            const int32_t s = getSegmentIndexFromCoords(0, cx, cz + 1);
                            if (s >= 0)
                                for (const int32_t* p = srcList; *p >= 0; ++p)
                                    if (*p == s) {
                                        hit = true;
                                        break;
                                    }
                        }
                        if (hit)
                            ezC = cz + 1;
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, ezC);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                int32_t ezD = cz - 1;
                {
                    bool hit = false;
                    {
                        const int32_t s = getSegmentIndexFromCoords(0, dx, cz - 1);
                        if (s >= 0)
                            for (const int32_t* p = srcList; *p >= 0; ++p)
                                if (*p == s) {
                                    hit = true;
                                    break;
                                }
                    }
                    if (!hit) {
                        {
                            const int32_t s = getSegmentIndexFromCoords(0, dx, cz + 1);
                            if (s >= 0)
                                for (const int32_t* p = srcList; *p >= 0; ++p)
                                    if (*p == s) {
                                        hit = true;
                                        break;
                                    }
                        }
                        if (hit)
                            ezD = cz + 1;
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, ezD);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            }
        }
    } else if (half + m < rx) {
        {
            const int32_t s = getSegmentIndexFromCoords(0, cx + 1, cz);
            if (s >= 0) {
                if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                    outList[n] = s;
                    ++n;
                } else {
                    const int32_t seg = s;
                    uint32_t rec1 = 0;
                    {
                        const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                              static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                    ::gamecore::kStageSegAreaMask) *
                                                  0x9Cu +
                                              8u);
                        const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                            rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                   tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    const uint32_t flagCell =
                        rec1 +
                        static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) * 0x3C) +
                        4u;
                    const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                    *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                    const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                    *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                    *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                }
            }
        }
        {
            const int32_t dx = cx + 1;
            const int32_t halfZ = stepZ >> 1, mZ = stepZ >> 6;
            if (rz < halfZ - mZ) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, cz - 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, cz - 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            } else if (halfZ + mZ < rz) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, cz + 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, cz + 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            } else {
                int32_t ezC = cz - 1;
                {
                    bool hit = false;
                    {
                        const int32_t s = getSegmentIndexFromCoords(0, cx, cz - 1);
                        if (s >= 0)
                            for (const int32_t* p = srcList; *p >= 0; ++p)
                                if (*p == s) {
                                    hit = true;
                                    break;
                                }
                    }
                    if (!hit) {
                        {
                            const int32_t s = getSegmentIndexFromCoords(0, cx, cz + 1);
                            if (s >= 0)
                                for (const int32_t* p = srcList; *p >= 0; ++p)
                                    if (*p == s) {
                                        hit = true;
                                        break;
                                    }
                        }
                        if (hit)
                            ezC = cz + 1;
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, ezC);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                int32_t ezD = cz - 1;
                {
                    bool hit = false;
                    {
                        const int32_t s = getSegmentIndexFromCoords(0, dx, cz - 1);
                        if (s >= 0)
                            for (const int32_t* p = srcList; *p >= 0; ++p)
                                if (*p == s) {
                                    hit = true;
                                    break;
                                }
                    }
                    if (!hit) {
                        {
                            const int32_t s = getSegmentIndexFromCoords(0, dx, cz + 1);
                            if (s >= 0)
                                for (const int32_t* p = srcList; *p >= 0; ++p)
                                    if (*p == s) {
                                        hit = true;
                                        break;
                                    }
                        }
                        if (hit)
                            ezD = cz + 1;
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, ezD);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            }
        }
    } else {
        int32_t dir = -1;  // sp+4
        bool hit = false;
        {
            const int32_t s = getSegmentIndexFromCoords(0, cx - 1, cz);
            if (s >= 0)
                for (const int32_t* p = srcList; *p >= 0; ++p)
                    if (*p == s) {
                        hit = true;
                        break;
                    }
        }
        if (hit) {
            {
                const int32_t s = getSegmentIndexFromCoords(0, cx - 1, cz);
                if (s >= 0) {
                    if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                        outList[n] = s;
                        ++n;
                    } else {
                        const int32_t seg = s;
                        uint32_t rec1 = 0;
                        {
                            const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                  static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                        ::gamecore::kStageSegAreaMask) *
                                                      0x9Cu +
                                                  8u);
                            const ::kernel::ps2mem::BackRef<void> tag =
                                *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                            const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                       tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                        }
                        const uint32_t flagCell =
                            rec1 +
                            static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                  0x3C) +
                            4u;
                        const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                        *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                        const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                        *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                        *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                    }
                }
            }
        } else {
            {
                const int32_t s = getSegmentIndexFromCoords(0, cx + 1, cz);
                if (s >= 0)
                    for (const int32_t* p = srcList; *p >= 0; ++p)
                        if (*p == s) {
                            hit = true;
                            break;
                        }
            }
            if (hit) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx + 1, cz);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                dir = 1;
            } else {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx - 1, cz);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            }
        }
        {
            const int32_t dx = cx + dir;
            const int32_t halfZ = stepZ >> 1, mZ = stepZ >> 6;
            if (rz < halfZ - mZ) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, cz - 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, cz - 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            } else if (halfZ + mZ < rz) {
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, cz + 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, cz + 1);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            } else {
                int32_t ezC = cz - 1;
                {
                    bool hit = false;
                    {
                        const int32_t s = getSegmentIndexFromCoords(0, cx, cz - 1);
                        if (s >= 0)
                            for (const int32_t* p = srcList; *p >= 0; ++p)
                                if (*p == s) {
                                    hit = true;
                                    break;
                                }
                    }
                    if (!hit) {
                        {
                            const int32_t s = getSegmentIndexFromCoords(0, cx, cz + 1);
                            if (s >= 0)
                                for (const int32_t* p = srcList; *p >= 0; ++p)
                                    if (*p == s) {
                                        hit = true;
                                        break;
                                    }
                        }
                        if (hit)
                            ezC = cz + 1;
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, cx, ezC);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
                int32_t ezD = cz - 1;
                {
                    bool hit = false;
                    {
                        const int32_t s = getSegmentIndexFromCoords(0, dx, cz - 1);
                        if (s >= 0)
                            for (const int32_t* p = srcList; *p >= 0; ++p)
                                if (*p == s) {
                                    hit = true;
                                    break;
                                }
                    }
                    if (!hit) {
                        {
                            const int32_t s = getSegmentIndexFromCoords(0, dx, cz + 1);
                            if (s >= 0)
                                for (const int32_t* p = srcList; *p >= 0; ++p)
                                    if (*p == s) {
                                        hit = true;
                                        break;
                                    }
                        }
                        if (hit)
                            ezD = cz + 1;
                    }
                }
                {
                    const int32_t s = getSegmentIndexFromCoords(0, dx, ezD);
                    if (s >= 0) {
                        if (segmentRef == 0u || checkSegmentInGridCell(s, pm::ps2ptr<uint32_t>(segmentRef)) == 0) {
                            outList[n] = s;
                            ++n;
                        } else {
                            const int32_t seg = s;
                            uint32_t rec1 = 0;
                            {
                                const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                                      static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                            ::gamecore::kStageSegAreaMask) *
                                                          0x9Cu +
                                                      8u);
                                const ::kernel::ps2mem::BackRef<void> tag =
                                    *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                                const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                                if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                    rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                            }
                            const uint32_t flagCell =
                                rec1 +
                                static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) *
                                                      0x3C) +
                                4u;
                            const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                            *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                            const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                            *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                            *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                        }
                    }
                }
            }
        }
    }
    outList[n] = -1;

    if (outList[0] < 0) {
        *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kCount)) * 4u) = -1;
        return;
    }
    int32_t i = 0;                   // s7
    const int32_t* outer = outList;  // s2
    do {
        uint32_t rec4 = 0;
        {
            const uint32_t ref =
                (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                 static_cast<uint32_t>(((*outer) >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask) *
                     0x9Cu +
                 8u) +
                (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kVariation)) << 2);
            const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                rec4 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        const uint32_t link =
            rec4 + static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(*outer) << 27) >> 27) * 0x3C) +
            0x38u;
        uint32_t rec5 = 0;
        {
            const uint32_t ref = link;
            const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                rec5 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (rec5 != 0u && outList[0] >= 0) {
            int32_t j = 0;                   // s5
            const int32_t* inner = outList;  // s0
            do {
                bool covered = true;
                if (i != j && checkSegmentInGridCell(*inner, pm::ps2ptr<uint32_t>(link)) != 0) {
                    covered = false;
                    for (int32_t k = 0; k < *pm::ps2ptr<int32_t>(kCount); ++k) {
                        if (*pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(k) * 4u) == *inner) {
                            covered = true;
                            break;
                        }
                    }
                }
                if (!covered) {
                    const int32_t seg = *inner;
                    uint32_t rec1 = 0;
                    {
                        const uint32_t ref = (static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kChips)) +
                                              static_cast<uint32_t>(((seg) >> ::gamecore::kStageSegAreaShift) &
                                                                    ::gamecore::kStageSegAreaMask) *
                                                  0x9Cu +
                                              8u);
                        const ::kernel::ps2mem::BackRef<void> tag = *pm::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *pm::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                            rec1 = pm::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                   tag.index() * pm::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    const uint32_t flagCell =
                        rec1 +
                        static_cast<uint32_t>((static_cast<int32_t>(static_cast<uint32_t>(seg) << 27) >> 27) * 0x3C) +
                        4u;
                    const uint32_t word = static_cast<uint32_t>(*pm::ps2ptr<int32_t>(flagCell));
                    *pm::ps2ptr<int32_t>(flagCell) = static_cast<int32_t>((word & ~3u) | ((word & 3u) | 2u));
                    const int32_t cov = *pm::ps2ptr<int32_t>(kCount);
                    *pm::ps2ptr<int32_t>(kCount) = cov + 1;
                    *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(cov) * 4u) = seg;
                }
                ++inner;
                ++j;
            } while (*inner >= 0);
        }
        ++outer;
        ++i;
    } while (*outer >= 0);
    *pm::ps2ptr<int32_t>(kCovered + static_cast<uint32_t>(*pm::ps2ptr<int32_t>(kCount)) * 4u) = -1;
}

}  // namespace gamecore
