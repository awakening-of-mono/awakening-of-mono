#pragma once
#include <cstddef>
#include <cstdint>
#include "boss_decls.h"
#include "boss_status_struct.h"
#include "../stage/stage_data_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of SCRGetBossTypeDef (PREVIEW GAMECORE 0x40139090)
// UPGRADED: mods -- SCRGetBossTypeDef is hookable
// a0 is forwarded to GetSCRCharaAIWorkPtr: the `jal` at 0x40139098 has a nop delay slot and the
// prologue saves only ra.
inline uint32_t SCRGetBossTypeDef(void* obj) {
    AOM_MOD_HOOK(SCRGetBossTypeDef, obj);
    int* aiWork = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(obj));
    int bossDefPtr = *aiWork;  // 401390a0 lw v1,0(v0)
    if (bossDefPtr == 0) {
        return 0;  // 401390a8 daddu v0,zero,zero (delay slot)
    }
    return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(bossDefPtr));
}

inline void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
// Exact port of BossSprStatusBegin (RETAIL GAMECORE 0x401BF840)
// UPGRADED: mods -- BossSprStatusBegin is hookable
inline void BossSprStatusBegin() {
    AOM_MOD_HOOK(BossSprStatusBegin);
    auto* const activeFlag = &bossSprStatusActive();  // 401bf84c
    if (*activeFlag != 0) {                           // 401bf850/854
        return;                                       // 401bf888..890
    }
    const uint32_t layoutDef = ::kernel::xff_import::rd32(
        ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_BOSS_LIFE_LAYOUT"));  // sect=0 import
    *activeFlag = 1;                                                                             // 401bf87c
    _SCRStartSpriteMenuAnim(layoutDef,                                                           // a0  401bf864
                            0,                                                                   // a1  401bf86c
                            nullptr,                                                             // a2  401bf870
                            nullptr,                                                             // a3  401bf874
                            reinterpret_cast<void*>(&bossSprStatusActive()),                     // t0  401bf858
                            nullptr);                                                            // t1  401bf878
}

// Exact port of BossSprStatusEnd (RETAIL GAMECORE 0x401BF898)
// UPGRADED: mods -- BossSprStatusEnd is hookable
// RETAIL-ANCHORED: `sw zero` to the same sect-5 +0x17C8 flag BossSprStatusBegin sets.
inline void BossSprStatusEnd() {
    AOM_MOD_HOOK(BossSprStatusEnd);
    bossSprStatusActive() = 0;
}

// Exact port of bossStatSetDeadBoss (RETAIL GAMECORE 0x40110588)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FAC8 -- boss status rows are 0xEC bytes, fields from +0x14 at +4
// UPGRADED: mods -- bossStatSetDeadBoss is hookable
extern "C" inline void bossStatSetDeadBoss(std::int32_t boss) {
    AOM_MOD_HOOK(bossStatSetDeadBoss, boss);
    // sw a0,0x4022C978 — store the boss-status pointer into the global dead-boss slot.
    deadBoss() = static_cast<int32_t>(boss);
    // a0 = *(int32_t*)(status + 0x18); j _gameFlagCls — clear that defeat game flag.
    _gameFlagCls(::kernel::ps2mem::ps2ptr<const BossStatus>(static_cast<std::uint32_t>(boss))->deadFlag);
}

}  // namespace gamecore
namespace manager {
void ExchangeLWVector(float* out, const float* in);
}  // namespace manager
namespace gamecore {

// Exact port of bossStatGetBossCloudPos (PREVIEW GAMECORE 0x4010FFE8)
// UPGRADED: mods -- bossStatGetBossCloudPos is hookable
inline void bossStatGetBossCloudPos(uint8_t* out, int32_t bossStatusRaw) {
    AOM_MOD_HOOK(bossStatGetBossCloudPos, out, bossStatusRaw);
    ::gamecore::BossStatus* const bossStatus =
        ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(bossStatusRaw));
    const BossStatus* status = bossStatus;
    float* outF = reinterpret_cast<float*>(out);
    outF[0] = status->cloudPos[0];
    outF[1] = status->cloudPos[1];
    outF[2] = status->cloudPos[2];
    outF[3] = 1.0f;
    ::manager::ExchangeLWVector(outF, outF);
}

// Exact port of setBossClearCnt (PREVIEW GAMECORE 0x40113168).
// UPGRADED: mods -- setBossClearCnt is hookable
inline void setBossClearCnt(int32_t count) {
    AOM_MOD_HOOK(setBossClearCnt, count);
    // sect11 base 0x4020FA00 + addend 0xB98.
    bossClearCnt() = count;
}

// Exact port of getWeakPointEffectIntensity (PREVIEW GAMECORE 0x40147B10).
// UPGRADED: mods -- getWeakPointEffectIntensity is hookable
inline float getWeakPointEffectIntensity(int32_t index) {
    AOM_MOD_HOOK(getWeakPointEffectIntensity, index);
    // sect11 base 0x4020FA00 + addend 0x6714, stride 0x78.  The offset is folded in 32-bit
    // arithmetic first, the way `sll`/`subu`/`sll`/`addu` do, before widening to a host pointer.
    const uint32_t addr32 = cell::gamecore::weakPointEffectIntensity + static_cast<uint32_t>(index) * 120u;
    return *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(addr32));
}

extern int32_t DldSysUndefSymbol;  // *(0x40032F94), the DldSysUndefSymbol marker word

}  // namespace gamecore
namespace manager {
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
}  // namespace manager
namespace gamecore {
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline int32_t GetStageAreaNumberByPos(void* pos);

// Exact port of bossStatGetFromIconGObj (RETAIL GAMECORE 0x4010F928)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FDE0 -- 0xEC rows; matches the +0x28 or +0x2C link, else the row whose area byte +0x51 is the player's area (*outAreaMatch = 1); outs written unconditionally
// UPGRADED: mods -- bossStatGetFromIconGObj is hookable
inline int bossStatGetFromIconGObj(uint32_t iconGObj, int32_t* outStatusIdx, int32_t* outAreaMatch) {
    AOM_MOD_HOOK(bossStatGetFromIconGObj, iconGObj, outStatusIdx, outAreaMatch);
    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t importBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));
    uint32_t base = 0;
    if (static_cast<uint32_t>(DldSysUndefSymbol) != importBase) {  // 4010f960
        base = importBase;
    }
    uint32_t rec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;  // 4010f984

    const uint64_t player = SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0, 4010f988
    ::manager::LayoutClass* const cls = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(player)));
    const int32_t area = GetStageAreaNumberByPos(ps2ptr<uint8_t>(cls->posPtr.addr));

    const int32_t count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);  // 4010f9a0
    *outAreaMatch = 0;                                     // 4010f9a8
    *outStatusIdx = 0;                                     // 4010f9b0
    if (count > 0) {
        do {
            if (iconGObj != 0) {  // 4010f9c8
                constexpr uint32_t kIcon0 = offsetof(BossStatus, sekibanIconGObj), kRef = sizeof(BossStatus::Ref);
                for (uint32_t linkOff = kIcon0; linkOff <= kIcon0 + kRef; linkOff += kRef) {  // 4010f9cc / 4010fa2c
                    const uint32_t node = rec + linkOff;
                    const uint32_t word = static_cast<uint32_t>(*ps2ptr<int32_t>(node));
                    const uint32_t backOffset = word & ::kernel::ps2mem::kBackRefOffsetMask;
                    int32_t owner = 0;
                    if (backOffset != 0) {
                        owner = *ps2ptr<int32_t>(node - backOffset);
                    }
                    uint32_t resolved = 0;
                    if (owner != 0 && owner != DldSysUndefSymbol) {
                        const int32_t descriptor = static_cast<int32_t>(
                            ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->type.addr);
                        const uint32_t index =
                            (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                        const int32_t arrayBase =
                            static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->dataAdrs);
                        const int32_t size = static_cast<int32_t>(
                            ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(descriptor))->recordSize);
                        resolved = static_cast<uint32_t>(arrayBase) + index * static_cast<uint32_t>(size);
                    }
                    if (resolved == iconGObj) {
                        return static_cast<int>(rec);  // 4010fa24 / 4010fa8c
                    }
                }
            }
            if (area == static_cast<int32_t>(ps2ptr<BossStatus>(rec)->area)) {  // 4010fa98 / 4010fa9c
                *outAreaMatch = 1;                                              // 4010f978
                return static_cast<int>(rec);
            }
            rec += sizeof(BossStatus);  // 4010faa8
            ++*outStatusIdx;            // 4010faa4..fab8
        } while (*outStatusIdx < count);
    }
    *outStatusIdx = -1;  // 4010fabc..fac4
    return 0;
}

// Exact port of bossStatLayoutChk (RETAIL GAMECORE 0x40110500)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FA40 -- boss status rows are 0xEC bytes, fields from +0x14 at +4
// UPGRADED: mods -- bossStatLayoutChk is hookable
inline int32_t bossStatLayoutChk(void* statusRec) {
    AOM_MOD_HOOK(bossStatLayoutChk, statusRec);
    const uint32_t node =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(statusRec)) + offsetof(BossStatus, stageRef);  // 40110504
    const uint32_t word = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(node));    // 40110514
    const uint32_t backOffset = word & ::kernel::ps2mem::kBackRefOffsetMask;                        // 4011050c/10/18
    int32_t owner = 0;                                                                              // 40110530
    if (backOffset != 0) {                                                                          // 4011051c
        owner = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(node - backOffset));  // 40110520/28
    }

    uint32_t gobj = 0;                               // 40110568
    if (owner != 0 && owner != DldSysUndefSymbol) {  // 40110534 / 40110540
        const int32_t descriptor = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))->type.addr);  // 40110548
        const uint32_t index =
            (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 40110544/4c
        const int32_t base = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))->dataAdrs);  // 40110550
        const int32_t size =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(descriptor))
                                     ->recordSize);                                 // 40110554
        gobj = static_cast<uint32_t>(base) + index * static_cast<uint32_t>(size);   // 40110558/560
    }

    // 40110570, the jal's delay slot -- executes on every path, gobj == 0 included.
    const int32_t flagId =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::gamecore::StageData>(gobj)->loadBlockFlag);

    return (_gameFlagChk(static_cast<uint32_t>(flagId)) == 0) ? 1 : 0;  // 40110578 sltiu v0,v0,1
}

// Exact port of bossStatChkDeadBoss (RETAIL GAMECORE 0x401105B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FAF8 -- boss status rows are 0xEC bytes, fields from +0x14 at +4
// UPGRADED: mods -- bossStatChkDeadBoss is hookable
inline int32_t bossStatChkDeadBoss(::gamecore::BossStatus* statusRec) {
    AOM_MOD_HOOK(bossStatChkDeadBoss, statusRec);
    const uint32_t flagId = statusRec->deadFlag;  // 401105c4
    return (_gameFlagChk(flagId) == 0) ? 1 : 0;   // 401105cc
}

// Exact port of bossStatSrhSheetAliveBoss (RETAIL GAMECORE 0x40110768)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FC80 -- boss status rows are 0xEC bytes, fields from +0x14 at +4
// UPGRADED: mods -- bossStatSrhSheetAliveBoss is hookable
inline std::int32_t bossStatSrhSheetAliveBoss() {
    AOM_MOD_HOOK(bossStatSrhSheetAliveBoss);
    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)
    extern int DldSysUndefSymbol;

    // Sub-64KB PS2 addresses must be read through the low-RAM shadow; see the note above.

    const std::uint32_t importBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    std::uint32_t base = 0;                                             // 40110784
    if (importBase != static_cast<std::uint32_t>(DldSysUndefSymbol)) {  // 4011078c
        base = importBase;                                              // 40110794
    }

    std::int32_t count =
        static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 40110798
    std::int32_t i = 0;                                                            // 4011079c
    std::uint32_t rec = static_cast<std::uint32_t>(static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs));                    // 401107a4 (delay slot)
    if (count <= 0) {                                                                         // 401107a0 blez
        return 0;                                                                             // 401107cc
    }

    for (;;) {
        const std::uint32_t flagId = ::kernel::ps2mem::ps2ptr<BossStatus>(rec)->deadFlag;  // 401107ac (jal delay)
        if (_gameFlagChk(flagId) != 0) {                                                   // 401107b0
            return static_cast<std::int32_t>(rec);                                         // 401107b4
        }
        count = static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 401107b8 -- RELOADED
        ++i;                                                              // 401107bc
        if (!(i < count)) {                                               // 401107c0/c4
            break;
        }
        rec += sizeof(BossStatus);  // 401107c8
    }
    return 0;  // 401107cc
}

// Exact port of bossStatSetActiveBoss (RETAIL GAMECORE 0x4010F740)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010EF88 -- boss status rows are 0xEC bytes, fields from +0x14 at +4
// UPGRADED: mods -- bossStatSetActiveBoss is hookable
inline void bossStatSetActiveBoss(std::int32_t boss) {
    AOM_MOD_HOOK(bossStatSetActiveBoss, boss);
    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)
    extern void _gameFlagSet(std::int32_t flagId);

    // Sub-64KB PS2 addresses must be read through the low-RAM shadow; see the note above.

    const std::uint32_t importBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    const std::uint32_t target = static_cast<std::uint32_t>(boss);  // 4010f770 daddu s3,a0,zero
    ::gamecore::BossStatus* const targetObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(target);

    std::uint32_t base = 0;                                             // 4010f760
    if (static_cast<std::uint32_t>(DldSysUndefSymbol) != importBase) {  // 4010f778/80
        base = importBase;
    }

    std::int32_t count =
        static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 4010f788
    std::uint32_t rec = static_cast<std::uint32_t>(static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs));                    // 4010f790 (delay slot)
    if (count > 0) {                                                                          // 4010f78c blez
        std::int32_t i = 0;                                                                   // 4010f768
        for (;;) {
            // The packed back-reference decode, identical to bossStatLayoutChk's above.
            const std::uint32_t node = rec + offsetof(BossStatus, stageRef);  // 4010f7a0
            const std::uint32_t word =
                static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<std::int32_t>(node));  // 4010f7a4
            const std::uint32_t backOffset = word & ::kernel::ps2mem::kBackRefOffsetMask;   // 4010f7a8 (s4 mask)
            std::int32_t owner = 0;                                                         // 4010f7c0
            if (backOffset != 0) {                                                          // 4010f7ac
                owner = *::kernel::ps2mem::ps2ptr<std::int32_t>((node - backOffset));       // 4010f7b0/4010f7b8
            }

            std::uint32_t gobj = 0;                          // 4010f7f0
            if (owner != 0 && owner != DldSysUndefSymbol) {  // 4010f7c4 / 4010f7cc
                const std::int32_t descriptor = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))
                        ->type.addr);                                // 4010f7d4
                const std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                            ::kernel::ps2mem::kBackRefIndexMask;  // 4010f7d0/4010f7d8
                const std::int32_t base2 = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(owner))
                        ->dataAdrs);  // 4010f7dc
                const std::int32_t size = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(descriptor))
                        ->recordSize);  // 4010f7e0
                gobj =
                    static_cast<std::uint32_t>(base2) + index * static_cast<std::uint32_t>(size);  // 4010f7e4/4010f7ec
            }

            // 4010f7f8 -- the bne's delay slot, so this load runs on EVERY path, gobj == 0 included.
            const std::int32_t flagId =
                static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<const ::gamecore::StageData>(gobj)->loadBlockFlag);
            if (target == rec) {                                   // 4010f7f4 bne s3,s0
                _gameFlagCls(static_cast<std::uint32_t>(flagId));  // 4010f7fc
            } else {
                _gameFlagSet(flagId);  // 4010f810
            }

            count = static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)
                                                  ->count);  // 4010f808 / 4010f818 -- RELOADED on both arms
            ++i;                  // 4010f81c
            if (!(i < count)) {   // 4010f820/4010f824
                break;
            }
            rec += sizeof(BossStatus);  // 4010f828 (delay slot; dead on the exit iteration)
        }
    }

    if (target == 0) {        // 4010f82c bnel (LIKELY -- see the note above)
        _gameWorkSet(8, -1);  // 4010f834/38/3c
        setBossClearCnt(0);   // 4010f840 a0 = 0, tail `j` at 4010f864
        return;
    }

    // 4010f870.. -- s2 = &marker was set in the LIKELY branch's delay slot at 4010f830.
    std::uint32_t base2 = 0;                                            // 4010f878
    if (static_cast<std::uint32_t>(DldSysUndefSymbol) != importBase) {  // 4010f874/84/90
        base2 = importBase;
    }
    // 4010f888/8c: `beql a1,zero -> break` is the divide-by-zero trap for the `divu` below; the
    // divisor is the literal 236, so the branch never fires and the `break` is always nullified.
    const std::uint32_t recArray = static_cast<std::uint32_t>(
        static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base2)->dataAdrs));  // 4010f894
    const std::uint32_t index = (target - recArray) / std::uint32_t{sizeof(BossStatus)};       // 4010f898/9c/a0

    _gameWorkSet(8, static_cast<std::int32_t>(index));             // 4010f880/a4/a8
    setBossClearCnt(static_cast<std::int32_t>(index));             // 4010f8ac/b0
    _gameFlagSet(static_cast<std::int32_t>(targetObj->deadFlag));  // 4010f8b4/b8

    // 4010f8bc/c0/c4 -- the guard once more, `movz` this time, off a freshly reloaded marker word.
    std::uint32_t base3 = importBase;
    if (static_cast<std::uint32_t>(DldSysUndefSymbol) == importBase) {
        base3 = 0;
    }

    const std::int32_t total =
        static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base3)->count);  // 4010f8c8
    std::uint32_t rec2 = static_cast<std::uint32_t>(static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base3)->dataAdrs));                    // 4010f8d0 (delay slot)
    if (total <= 0) {                                                                          // 4010f8cc blez
        return;
    }

    std::int32_t left = total;                                                             // 4010f8d4
    std::uint32_t word = ::kernel::ps2mem::ps2ptr<BossStatus>(rec2)->clearOnActivateFlag;  // 4010f8d8 (pre-loop)
    for (;;) {
        rec2 += sizeof(BossStatus);                          // 4010f8e0
        if (word != 0) {                                     // 4010f8e4
            _gameFlagCls(static_cast<std::uint32_t>(word));  // 4010f8e8/ec
        }
        --left;           // 4010f8f4
        if (left == 0) {  // 4010f8f8 bnel (LIKELY)
            break;
        }
        word = ::kernel::ps2mem::ps2ptr<BossStatus>(rec2)->clearOnActivateFlag;  // 4010f8fc (taken only)
    }
}

// Declared at gamecore namespace scope so the body below names the entity link_globals.cpp
// defines (gamecore::g_bossStatusBase), not a block-scope redeclaration.
extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)

// Exact port of bossStatGetDeadBossNum (RETAIL GAMECORE 0x401105D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010FB18 -- boss status rows are 0xEC bytes, fields from +0x14 at +4
// UPGRADED: mods -- bossStatGetDeadBossNum is hookable
inline std::int64_t bossStatGetDeadBossNum() {
    AOM_MOD_HOOK(bossStatGetDeadBossNum);
    // Sub-64KB PS2 addresses must be read through the low-RAM shadow: when the import never
    // resolved the sheet base is 0 and the binary still loads *(0xc) and *(0x10).

    const std::uint32_t importBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    std::uint32_t base = 0;                                             // 4011060c
    if (static_cast<std::uint32_t>(DldSysUndefSymbol) != importBase) {  // 40110604 xor / fb50 movn
        base = importBase;
    }

    std::int32_t dead = 0;                                                               // 401105f4
    const std::int32_t first =
        static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 40110614
    std::uint32_t rec = static_cast<std::uint32_t>(static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs));                    // 4011061c (delay slot)
    if (first > 0) {                                                                          // 40110618 blez
        std::int32_t i = 0;                                                                   // 401105fc
        for (;;) {
            const std::uint32_t flagId = ::kernel::ps2mem::ps2ptr<BossStatus>(rec)->deadFlag;  // 40110620
            rec += sizeof(BossStatus);                                                         // 40110624
            const std::int32_t chk = _gameFlagChk(flagId);                                     // 40110628
            ++i;                                                                               // 4011062c (delay slot)
            const std::int32_t total = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 40110634 -- RELOADED
            // 40110640 `movz s2,a0,v0` sits in the delay slot of the PLAIN `bne` at 4011063c, so
            // it also runs on the iteration that leaves the loop. Not a missing guard.
            if (chk == 0) {
                ++dead;
            }
            if (!(i < total)) {  // 40110638/3c
                break;
            }
        }
    }
    return static_cast<std::int64_t>(dead);  // 40110644/48
}

}  // namespace gamecore
