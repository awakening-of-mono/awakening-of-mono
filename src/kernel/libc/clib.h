#pragma once
#include "../kernel_decls.h"

namespace kernel {
inline const char* strstr(const char* haystack, const char* needle) {
    return std::strstr(haystack, needle);
}

// Exact port of mktimeNormalize (PREVIEW KERNEL 0x4002F1D0)
// Name invented: not in the binary
// UPGRADED: mods -- mktimeNormalize is hookable
// mktime's field-normalisation helper --
// newlib's `validate_structure`: it carries seconds into minutes, minutes into hours, hours
// into days and months into years, then walks the day count across month and year boundaries.
// UNRECOVERABLE: the function is in neither KERNEL symbol table, so its identifier is not in
// the binary and it is spelled by ADDRESS.
// ONE argument -- a0 is read at 4002F1E4 before any write.  Returns void.
// Its only caller is mktime (`jal` at 0x4002F5B4), which is why the address is settled even
// though the symbol is not.
//   4002f1f4/f25c/f2c4/f330 jal 0x4002F8C0, R_MIPS_26 name='div' -- the div_t pair comes back
//              ;   packed in the 64-bit v0 and is unpacked through the stack by the
//              ;   dsll32/dsrl32 + ldl/ldr + sdl/sdr dance; sp+0 is the QUOTIENT, sp+4 the
//              ;   REMAINDER
//   4002f1e8/f250/f2b8 sltiu ; the sec/min/hour bounds are UNSIGNED, so a NEGATIVE field also
//              ;   enters the divide path -- 4002f320 `slti` for the month is SIGNED
//   4002f1f0 addiu s1,zero,28 ; delay slot of a PLAIN bne -- February defaults to 28 whatever
//              ;   the seconds field holds
//   4002f448 bne v1,zero / 4002f44c addiu s1,zero,29 ; a PLAIN bne, so 29 is written on BOTH
//              ;   arms and the %400 test can only take it back
inline void mktimeNormalize(std::tm* tm) {
    AOM_MOD_HOOK(mktimeNormalize, tm);
    static const std::int32_t daysInMonth[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
    };
    std::int32_t febDays = 28;  // s1

    if (!(static_cast<std::uint32_t>(tm->tm_sec) < 60u)) {  // sltiu v0,a0,60 ; bne
        const div_t r = div(tm->tm_sec, 60);                // jal 'div'
        const std::int32_t carried = tm->tm_min + r.quot;
        tm->tm_min = carried;
        tm->tm_sec = r.rem;
        if (r.rem < 0) {
            tm->tm_sec = r.rem + 60;
            tm->tm_min = carried - 1;
        }
    }
    if (!(static_cast<std::uint32_t>(tm->tm_min) < 60u)) {  // sltiu v0,a0,60 ; bnel
        const div_t r = div(tm->tm_min, 60);
        const std::int32_t carried = tm->tm_hour + r.quot;
        tm->tm_hour = carried;  // sw v1,8(s0)
        tm->tm_min = r.rem;     // sw a1,4(s0) -- ALWAYS
        if (r.rem < 0) {        // bgez a1
            tm->tm_min = r.rem + 60;
            tm->tm_hour = carried - 1;
        }
    }
    if (!(static_cast<std::uint32_t>(tm->tm_hour) < 24u)) {  // sltiu v0,a0,24 ; bnel
        const div_t r = div(tm->tm_hour, 24);
        const std::int32_t carried = tm->tm_mday + r.quot;
        tm->tm_mday = carried;  // sw v1,12(s0)
        tm->tm_hour = r.rem;    // sw a1,8(s0) -- ALWAYS
        if (r.rem < 0) {        // bgez a1
            tm->tm_hour = r.rem + 24;
            tm->tm_mday = carried - 1;
        }
    }
    if (!(tm->tm_mon < 12)) {  // slti v0,a1,12 (SIGNED)
        const div_t r = div(tm->tm_mon, 12);
        const std::int32_t carried = tm->tm_year + r.quot;
        tm->tm_year = carried;  // sw v0,20(s0)
        tm->tm_mon = r.rem;     // sw v1,16(s0) -- ALWAYS
        if (r.rem < 0) {        // bgez v1
            tm->tm_mon = r.rem + 12;
            tm->tm_year = carried - 1;
        }
    }
    {                                        // 4002f398..4002f3e4 -- February's length for the CURRENT year
        const std::int32_t y = tm->tm_year;  // lw a0,20(s0)
        if ((y & 3) == 0) {                  // andi v0,a0,3 ; bnel
            if (y % 100 != 0)
                febDays = 29;  // div a0,100 ; mfhi ; bnel
            else if ((y + 1900) % 400 == 0)
                febDays = 29;  // div (y+1900),400 ; mfhi
        }
    }
    std::int32_t mon = tm->tm_mon;    // a1
    std::int32_t mday = tm->tm_mday;  // a2
    if (mday > 0) {                   // bgtz a2 -> 0x4002F558
        for (;;) {
            const std::int32_t dim = (mon == 1) ? febDays  // beq a1,t1
                                                : daysInMonth[mon];
            if (!(dim < mday))
                break;
            mday = mday - dim;
            tm->tm_mday = mday;
            const std::int32_t next = mon + 1;
            tm->tm_mon = next;
            if (next != 12) {
                mon = next;
                continue;
            }                                    // bne v1,t3
            const std::int32_t y = tm->tm_year;  // lw a1,20(s0)
            tm->tm_mon = 0;                      // sw zero,16(s0)
            const std::int32_t y1 = y + 1;
            tm->tm_year = y1;     // sw v1,20(s0) -- ALWAYS
            febDays = 28;         // 4002f540 / 4002f52c
            if ((y1 & 3) == 0) {  // andi v0,v1,3 ; bne
                if (y1 % 100 != 0)
                    febDays = 29;  // div v1,t0 ; mfhi ; bne
                else if ((y + 1901) % 400 == 0)
                    febDays = 29;  // div (y+1901),a3 ; mfhi
            }
            mon = 0;  // daddu a1,zero,zero
        }
    } else {
        do {
            const std::int32_t prev = mon - 1;
            tm->tm_mon = prev;
            if (prev == -1) {
                const std::int32_t y = tm->tm_year;
                tm->tm_mon = 11;
                const std::int32_t y1 = y - 1;
                tm->tm_year = y1;     // sw v1,20(s0) -- ALWAYS
                febDays = 28;         // 4002f478 / 4002f46c
                if ((y1 & 3) == 0) {  // andi v0,v1,3 ; bne
                    if (y1 % 100 != 0)
                        febDays = 29;  // div v1,100 ; mfhi ; bne
                    else if ((y + 1899) % 400 == 0)
                        febDays = 29;
                }
            }
            mon = tm->tm_mon;                    // lw a1,16(s0)
            mday = mday + ((mon == 1) ? febDays  // beq a1,v0(1)
                                      : daysInMonth[mon]);
            tm->tm_mday = mday;  // sw v0,12(s0)
        } while (mday <= 0);  // blez v0
    }
}

// Exact port of mktime (RETAIL KERNEL 0x40030CF0)
// The EE's newlib mktime: no time zone and no DST, and any tm_year in [-10000, 10000] converts.
inline std::time_t mktime(std::tm* tm) {
    static const std::int32_t daysBeforeMonth[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    auto daysInYear = [](std::int32_t year) -> std::int64_t {
        if ((year & 3) != 0)
            return 365;
        if (year % 100 != 0)
            return 366;
        return (year + 1900) % 400 != 0 ? 365 : 366;
    };

    mktimeNormalize(tm);
    const std::int32_t secs = tm->tm_sec + tm->tm_min * 60 + tm->tm_hour * 3600;
    std::int64_t days = static_cast<std::int64_t>(tm->tm_mday - 1) + daysBeforeMonth[tm->tm_mon];
    const std::int32_t year = tm->tm_year;
    if (tm->tm_mon >= 2 && daysInYear(year) == 366)
        ++days;
    tm->tm_yday = static_cast<std::int32_t>(days);

    if (static_cast<std::uint32_t>(year + 10000) >= 20001u)
        return -1;
    if (year > 70) {
        for (std::int32_t y = 70; y < year; ++y)
            days += daysInYear(y);
    } else if (year < 70) {
        std::int32_t y = 69;
        for (; y > year; --y)
            days -= daysInYear(y);
        days -= daysInYear(y);
    }

    std::int32_t wday = static_cast<std::int32_t>((days + 4) % 7);
    tm->tm_wday = wday;
    if (wday < 0)
        tm->tm_wday = wday + 7;
    return static_cast<std::time_t>(secs) + days * 86400;
}

}  // namespace kernel
