#pragma once

#include "gcmaingp_task_decl.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "game_loop.h"                             // accumulateTimingAndUpdate (0x4010B178) -- the tail call below
#include "../boss/boss_status_struct.h"
#include "../stage/stage_data_struct.h"

namespace gamecore {
// Forward decl (0x4010ef88).
void bossStatSetActiveBoss(std::int32_t boss);

// Exact port of processEntityGameFlags (RETAIL GAMECORE 0x40110250)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010F5D0 -- boss status rows are 0xEC bytes, flag +0x18, link +0x24
// UPGRADED: mods -- processEntityGameFlags is hookable
inline void processEntityGameFlags() {
    AOM_MOD_HOOK(processEntityGameFlags);
    uint32_t rowDeadFlag;
    uint32_t stageRefWord;
    int rowBase;
    uint32_t relOffset;
    int clearedCount;
    int rowsLeft;
    int publishRow;
    ::gamecore::BossStatus* publishRowObj = nullptr;

    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kActiveCountCell = cell::gamecore::bossStatusRowIndex;  // .bss + 0x2DC
    constexpr std::uint32_t kActiveBossRow = cell::gamecore::activeBossStatusRow;   // .bss + 0x278
    constexpr std::uint32_t kRowPublishCell = cell::gamecore::deadBoss;             // .data, reloc 0x401102b0

    // 40110260/268 v1 = &SH_BossStatusDEFAULT; 40110264/280/288 null it if it equals
    // DldSysUndefSymbol (the import never resolved).
    std::uint32_t hdrAddr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    if (hdrAddr == static_cast<std::uint32_t>(DldSysUndefSymbol))
        hdrAddr = 0;
    const ::kernel::SheetHeader* const hdr = ps2ptr<const ::kernel::SheetHeader>(hdrAddr);

    rowBase = static_cast<int>(hdr->dataAdrs);  // lw s2,16(v1)  @401102a4
    rowsLeft = static_cast<int>(hdr->count);    // lw s3,12(v1)  @4011029c
    clearedCount = 0;
    publishRow = rowBase;
    publishRowObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(
        static_cast<std::uint32_t>(publishRow));                                           // daddu s0,s2,zero @401102ac
    if (0 < static_cast<int32_t>(*ps2ptr<std::uint32_t>(kActiveCountCell))) {              // blez a0 @401102a0
        *ps2ptr<std::uint32_t>(kRowPublishCell) = static_cast<std::uint32_t>(publishRow);  // sw s0,-13960(s4) @401102b0
        do {
            clearedCount = clearedCount + 1;
            _gameFlagCls(publishRowObj->deadFlag);
            publishRow = publishRow + static_cast<int>(sizeof(BossStatus));
            publishRowObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(publishRow));
            // 401102d4 `sw s0,-13960(s4)` sits in the `bnel` DELAY SLOT, so the publish happens
            // only when the loop continues -- the store before the loop covers the first row.
            if (clearedCount < static_cast<int32_t>(*ps2ptr<std::uint32_t>(kActiveCountCell)))
                *ps2ptr<std::uint32_t>(kRowPublishCell) = static_cast<std::uint32_t>(publishRow);
        } while (clearedCount < static_cast<int32_t>(*ps2ptr<std::uint32_t>(kActiveCountCell)));
    }
    if (clearedCount < rowsLeft) {
        rowsLeft = rowsLeft - clearedCount;
        const BossStatus* row = ::kernel::ps2mem::ps2ptr<const BossStatus>(
            static_cast<std::uint32_t>(clearedCount * static_cast<int>(sizeof(BossStatus)) + rowBase));
        rowDeadFlag = row->deadFlag;
        while (true) {
            ++row;
            rowsLeft = rowsLeft + -1;
            _gameFlagSet(rowDeadFlag);
            if (rowsLeft == 0)
                break;
            rowDeadFlag = row->deadFlag;
        }
    }
    int rowIndex = 0;
    ::gamecore::BossStatus* indexAsRow =
        ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(rowIndex));
    int rowAddr = rowBase;  // the row base again
    // 4011031c/320/32c/330 redo the same import gate in `movn` form and 40110334 reads the
    // count off it; 401103c0 re-reads it each pass.
    if (0 < static_cast<int32_t>(hdr->count)) {
        do {
            const std::uint32_t ref = static_cast<std::uint32_t>(rowAddr) + offsetof(BossStatus, stageRef);
            stageRefWord = *ps2ptr<std::uint32_t>(ref);
            relOffset = stageRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
            const std::uint32_t base = relOffset != 0 ? *ps2ptr<std::uint32_t>((ref - relOffset)) : 0u;
            const std::uint32_t entry = (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                            ? ps2ptr<const ::kernel::SheetHeader>(base)->dataAdrs +
                                                  ((stageRefWord >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                   ::kernel::ps2mem::kBackRefIndexMask) *
                                                      ps2ptr<const ::kernel::SheetHeader>(base)->type->recordSize
                                            : 0u;
            if (rowAddr == 0) {
                _gameFlagCls(ps2ptr<const ::gamecore::StageData>(entry)->loadBlockFlag);  // 401103a0 / 401103a4
            } else {
                _gameFlagSet(ps2ptr<const ::gamecore::StageData>(entry)->loadBlockFlag);  // 401103a0 / 401103b8
            }
            rowIndex = rowIndex + 1;
            indexAsRow = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(rowIndex));
            rowAddr = rowAddr + static_cast<int>(sizeof(BossStatus));
        } while (rowIndex < static_cast<int32_t>(hdr->count));  // lw v0,12(s1) @401103c0
    }
    // 401103d4 re-reads the ACTIVE COUNT, 401103e0..780 is the *0xec shift chain
    // (v0<<4 -v0 =*15, <<2 =*60, -v0 =*59, <<2 =*236), 40110408 adds the row base.
    const std::int32_t activeRow = rowBase + static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(kActiveCountCell)) *
                                                 static_cast<int>(sizeof(BossStatus));
    *ps2ptr<std::uint32_t>(kActiveBossRow) = static_cast<std::uint32_t>(activeRow);  // sw s2,648(a1) @40110414
    bossStatSetActiveBoss(activeRow);  // a0 = s2 @40110410; tail-call j bossStatSetActiveBoss @40110420
}

}  // namespace gamecore
