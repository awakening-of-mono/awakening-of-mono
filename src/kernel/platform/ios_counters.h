#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of iosDebPcVsyncCounterCheck (PREVIEW KERNEL 0x400007B8)
// UPGRADED: mods -- iosDebPcVsyncCounterCheck is hookable
inline void iosDebPcVsyncCounterCheck() {
    AOM_MOD_HOOK(iosDebPcVsyncCounterCheck);
    /* faithful empty: 0x400007B8 is `jr ra` + `nop` */
}

// Exact port of iosGetClockSecond (RETAIL KERNEL 0x40000AC8)
// UPGRADED: mods -- iosGetClockSecond is hookable
// The sceCdCLOCK bytes go into the tm as they are, BCD and two-digit year included (tm_year is
// byte - 1900): only differences of two results are meaningful, as on the console.
inline std::int64_t iosGetClockSecond(const std::int64_t* clockRecord) {
    AOM_MOD_HOOK(iosGetClockSecond, clockRecord);
    const std::uint8_t* const clk = reinterpret_cast<const std::uint8_t*>(clockRecord);
    if (clk[0] != 0)
        return 0;
    std::tm t{};
    t.tm_sec = clk[1];
    t.tm_min = clk[2];
    t.tm_hour = clk[3];
    t.tm_mday = clk[5];
    t.tm_mon = clk[6] - 1;
    t.tm_year = clk[7] - 1900;
    return ::kernel::mktime(&t);
}

// Exact port of iosGetCnt0Pc (PREVIEW KERNEL 0x400007C0).
// UPGRADED: mods -- iosGetCnt0Pc is hookable
inline int32_t iosGetCnt0Pc() {
    AOM_MOD_HOOK(iosGetCnt0Pc);
    return 0; /* PS2 body is `jr ra; v0 = 0` — see banner */
}

// Exact port of iosGetCnt1Pc (PREVIEW KERNEL 0x400007C8).
// UPGRADED: mods -- iosGetCnt1Pc is hookable
inline int32_t iosGetCnt1Pc() {
    AOM_MOD_HOOK(iosGetCnt1Pc);
    return 0; /* PS2 body is `jr ra; v0 = 0` — see banner */
}

// Exact port of iosGetIVSyncMode (PREVIEW KERNEL 0x4001A4B8)
// UPGRADED: mods -- iosGetIVSyncMode is hookable
inline int32_t iosGetIVSyncMode() {
    AOM_MOD_HOOK(iosGetIVSyncMode);
    return ivSyncMode();  // 4001a4c0 lw
}

}  // namespace kernel
