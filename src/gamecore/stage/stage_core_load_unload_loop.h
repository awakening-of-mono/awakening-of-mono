#pragma once
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace gamecore {
inline uint32_t* gcGetStageData(int stageNumber);  // stage/stage_manager.h
inline int32_t GetStageAreaNumber();               // stage/stage_area_queries.h
inline void stagemanager_loadstagecore(uint64_t param1, uint64_t param2, uint64_t param3, uint64_t param4);
inline void stagemanager_unloadstagecore(uint64_t param);
inline int bgmStandby(std::uint32_t voiceSetup, std::uint32_t attr, std::uint32_t hook, std::uint32_t hookArg);
inline void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime);
inline void active_demo_end();
}  // namespace gamecore

// Exact port of stageCoreLoadUnloadLoop (RETAIL GAMECORE 0x4010E8C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E3A0 -- activedemoInfo stage at +8 (preview +4), a demo BGM held in .bss 0x40233FB0 across the stage load, active_demo_end before the unload, one pass
// UPGRADED: mods -- stageCoreLoadUnloadLoop is hookable
inline void stageCoreLoadUnloadLoop() {
    AOM_MOD_HOOK(stageCoreLoadUnloadLoop);
    // 4010e8cc/d4: s2 = 0xCCCCCCCD.
    const uint32_t MAGIC_DIV5 = 0xCCCCCCCDu;

    // 4010e8c4/e0: s1 = activedemoInfo.
    uint32_t* const info =
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo));
    uint32_t* const demoBgm = &activeDemoBgm();  // sect 11 +0x30
    const uint32_t rootPtn = ::kernel::rootPtn;  // 4010e8f0 / e92c

    uint32_t flags = info[0];  // 4010e8f8 lw v1,0(s1)
    for (;;) {
        if (((flags >> 3) & 1u) == 0) {  // 4010e8fc/900/904  bit 3 clear
            const int32_t base =
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(::gamecore::gcGetStageData(0)));  // 4010e90c (a0 = 0)
            int32_t idx = static_cast<int32_t>(info[2]) - base;                     // 4010e914 / e91c (delay)
            const int32_t area = ::gamecore::GetStageAreaNumber();                  // 4010e918 -> a2 (e924)
            idx >>= 2;                                                              // 4010e920 sra s0,s0,2
            idx = static_cast<int32_t>(static_cast<uint32_t>(idx) * MAGIC_DIV5);    // 4010e928 mult (LO)
            ::gamecore::stagemanager_loadstagecore(static_cast<uint64_t>(rootPtn),  // 4010e92c a0
                                                   static_cast<uint64_t>(idx),      // 4010e938 a1
                                                   static_cast<uint64_t>(area),     // 4010e924 a2
                                                   0);                              // 4010e930 a3
            // 4010e950..968: the demo BGM is retried every frame until bgmStandby hands out a work;
            // the store at 4010e968 is the beq's delay slot, so a 0 is stored too.
            for (;;) {
                const int32_t work = ::gamecore::bgmStandby(
                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("AdpcmSeq_F8_HORSE_DOWN")), 0u, 0u,
                    0u);                                 // 4010e950 / e95c
                *demoBgm = static_cast<uint32_t>(work);  // 4010e968
                if (work != 0) {                         // 4010e964
                    break;
                }
                ::gamecore::scrRun();  // 4010e948
            }
            info[0] = info[0] | 8u;  // 4010e96c/970/978
            flags = info[0];         // 4010e8f8 (TOP)
            continue;
        }

        if (((flags >> 2) & 1u) == 0) {  // 4010e908 (likely slot) / e980/984  bit 2 clear
            ::gamecore::scrRun();        // 4010ea08
            flags = info[0];             // 4010ea14 (delay slot)
            continue;                    // 4010ea10 -> 4010e8fc
        }

        const int32_t base =
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(::gamecore::gcGetStageData(0)));       // 4010e98c (a0 = 0)
        int32_t idx = static_cast<int32_t>(info[2]);                                                // 4010e994
        const uint32_t cur = info[0];                                                               // 4010e998
        idx -= base;                                                                                // 4010e9a0
        const uint32_t work = *demoBgm;                                                             // 4010e9a4
        idx >>= 2;                                                                                  // 4010e9a8
        idx = static_cast<int32_t>(static_cast<uint32_t>(idx) * MAGIC_DIV5);                        // 4010e9b0 mult
        info[0] = cur & ~8u;                                                                        // 4010e9ac / e9b4
        ::gamecore::bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(work)), nullptr, 3.0f);  // 4010e9c0
        ::gamecore::active_demo_end();                                                              // 4010e9c8
        ::gamecore::stagemanager_unloadstagecore(static_cast<uint64_t>(idx));                       // 4010e9d0
        break;
    }

    // 4010e9d8/e0/e8 + 4010e9fc `j memset`: tail-call memset(s1, 0, 16).
    std::memset(info, 0, 16);
}
