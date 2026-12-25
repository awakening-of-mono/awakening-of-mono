#pragma once

#include "../kernel_decls.h"
#include "settings_backend.h"

namespace kernel {
namespace platform {

// Host equivalent of sceScfGetLanguage (RETAIL KERNEL 0x40034690)
// GetOsdConfigParam is hostOsdConfigParam (settings_backend.h).
inline int sceScfGetLanguage() {
    // 0x40034650: 'T' at 0x40035C94 marks a T10000 dev kit.  The initialiser 0x400345E0 that would
    // set it reads a dev-kit file, so this is false on the host.
    if (scfT10kMarker() == 0x54) {
        return scfT10kLanguage();
    }
    const uint32_t osd = hostOsdConfigParam();
    return ((osd >> 13) & 7) != 0 ? static_cast<int>((osd >> 16) & 0x1F) : static_cast<int>((osd >> 4) & 1);
}

// Host equivalent of sceScfGetAspect (RETAIL KERNEL 0x40034710)
inline int sceScfGetAspect() {
    if (scfT10kMarker() == 0x54) {
        return scfT10kAspect();
    }
    return static_cast<int>((hostOsdConfigParam() >> 1) & 3);
}

// Host equivalent of sceScfGetDateNotation (RETAIL KERNEL 0x400347E0)
inline int sceScfGetDateNotation() {
    if (scfT10kMarker() == 0x54) {
        return scfT10kDateNotation();
    }
    if (((hostOsdConfigParam() >> 13) & 7) == 0)
        return 0;
    return hostOsdConfigParam2() >> 6;
}

// Host equivalent of sceScfGetTimeNotation (RETAIL KERNEL 0x400348B0)
inline int sceScfGetTimeNotation() {
    if (scfT10kMarker() == 0x54) {
        return *reinterpret_cast<const unsigned char*>(static_cast<uintptr_t>(cell::kernel::scfT10kTimeNotation));
    }
    if (((hostOsdConfigParam() >> 13) & 7) == 0)
        return 0;
    return (hostOsdConfigParam2() >> 5) & 1;
}

// Host equivalent of sceScfGetTimeZone (RETAIL KERNEL 0x40034790)
inline int sceScfGetTimeZone() {
    // Get current time in local and GMT to calculate offset
    auto now = std::chrono::system_clock::now();
    auto now_c = std::chrono::system_clock::to_time_t(now);
    std::tm local_tm, gmt_tm;
#ifdef _WIN32
    localtime_s(&local_tm, &now_c);
    gmtime_s(&gmt_tm, &now_c);
#else
    localtime_r(&now_c, &local_tm);
    gmtime_r(&now_c, &gmt_tm);
#endif
    // Calculate offset in minutes
    // mktime interprets as local, so we need to be careful here
    // Simpler: just use tm_gmtoff on POSIX or _timezone on Windows
#ifdef _WIN32
    // Windows: _get_timezone returns seconds west of UTC (negative for east)
    long timezone_seconds = 0;
    _get_timezone(&timezone_seconds);
    return static_cast<int>(-timezone_seconds / 60);  // Convert to minutes east of UTC
#else
    // POSIX: tm_gmtoff is seconds east of UTC
    return static_cast<int>(local_tm.tm_gmtoff / 60);
#endif
}

// Host equivalent of sceScfGetSummerTime (RETAIL KERNEL 0x40034848)
inline int sceScfGetSummerTime() {
    auto now = std::chrono::system_clock::now();
    auto now_c = std::chrono::system_clock::to_time_t(now);
    std::tm local_tm;
#ifdef _WIN32
    localtime_s(&local_tm, &now_c);
#else
    localtime_r(&now_c, &local_tm);
#endif
    return (local_tm.tm_isdst > 0) ? 1 : 0;
}

// The libscf clock helpers below work on a sceCdCLOCK: +1 second, +2 minute, +3 hour, +5 day,
// +6 month, +7 two-digit year. The binary names none of them.

// Exact port of scfBinToBcd (RETAIL KERNEL 0x40034918)
// Name invented: not in the binary
// UPGRADED: mods -- scfBinToBcd is hookable
inline std::uint8_t scfBinToBcd(std::uint8_t v) {
    AOM_MOD_HOOK(scfBinToBcd, v);
    return static_cast<std::uint8_t>((v / 10) * 6 + v);
}

// Exact port of scfBcdToBin (RETAIL KERNEL 0x40034948)
// Name invented: not in the binary
// UPGRADED: mods -- scfBcdToBin is hookable
inline std::uint8_t scfBcdToBin(std::uint8_t v) {
    AOM_MOD_HOOK(scfBcdToBin, v);
    return static_cast<std::uint8_t>(v - (v >> 4) * 6);
}

// Exact port of scfClockBcdToBin (RETAIL KERNEL 0x40034968)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockBcdToBin is hookable
inline void scfClockBcdToBin(std::uint8_t* clk) {
    AOM_MOD_HOOK(scfClockBcdToBin, clk);
    clk[7] = scfBcdToBin(clk[7]);
    clk[6] = scfBcdToBin(clk[6]);
    clk[5] = scfBcdToBin(clk[5]);
    clk[3] = scfBcdToBin(clk[3]);
    clk[2] = scfBcdToBin(clk[2]);
    clk[1] = scfBcdToBin(clk[1]);
}

// Exact port of scfClockBinToBcd (RETAIL KERNEL 0x400349D0)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockBinToBcd is hookable
inline void scfClockBinToBcd(std::uint8_t* clk) {
    AOM_MOD_HOOK(scfClockBinToBcd, clk);
    clk[7] = scfBinToBcd(clk[7]);
    clk[6] = scfBinToBcd(clk[6]);
    clk[5] = scfBinToBcd(clk[5]);
    clk[3] = scfBinToBcd(clk[3]);
    clk[2] = scfBinToBcd(clk[2]);
    clk[1] = scfBinToBcd(clk[1]);
}

// The KERNEL .data month lengths both day helpers copy to the stack.
inline const std::int8_t scfDaysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

// Exact port of scfClockNextDay (RETAIL KERNEL 0x40034A38)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockNextDay is hookable
inline void scfClockNextDay(std::uint8_t* clk) {
    AOM_MOD_HOOK(scfClockNextDay, clk);
    const std::uint8_t year = clk[7];
    clk[5] = static_cast<std::uint8_t>(clk[5] + 1);
    std::int8_t days[12];
    std::memcpy(days, scfDaysInMonth, sizeof(days));
    if ((year & 3) == 0)
        days[1] = 29;
    if (days[clk[6] - 1] < clk[5]) {
        clk[5] = 1;
        clk[6] = static_cast<std::uint8_t>(clk[6] + 1);
        if (clk[6] == 13) {
            clk[7] = clk[7] == 99 ? 0 : static_cast<std::uint8_t>(clk[7] + 1);
            clk[6] = 1;
        }
    }
}

// Exact port of scfClockPrevDay (RETAIL KERNEL 0x40034AF0)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockPrevDay is hookable
inline void scfClockPrevDay(std::uint8_t* clk) {
    AOM_MOD_HOOK(scfClockPrevDay, clk);
    const std::uint8_t year = clk[7];
    std::int8_t days[12];
    std::memcpy(days, scfDaysInMonth, sizeof(days));
    clk[5] = static_cast<std::uint8_t>(clk[5] - 1);
    if ((year & 3) == 0)
        days[1] = 29;
    if (clk[5] != 0)
        return;
    clk[6] = static_cast<std::uint8_t>(clk[6] - 1);
    if (clk[6] == 0) {
        clk[7] = clk[7] == 0 ? 99 : static_cast<std::uint8_t>(clk[7] - 1);
        clk[6] = 12;
    }
    clk[5] = static_cast<std::uint8_t>(days[clk[6] - 1]);
}

// Exact port of scfClockNextHour (RETAIL KERNEL 0x40034B98)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockNextHour is hookable
inline void scfClockNextHour(std::uint8_t* clk) {
    AOM_MOD_HOOK(scfClockNextHour, clk);
    clk[3] = static_cast<std::uint8_t>(clk[3] + 1);
    if (clk[3] == 24) {
        clk[3] = 0;
        scfClockNextDay(clk);
    }
}

// Exact port of scfClockPrevHour (RETAIL KERNEL 0x40034BC8)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockPrevHour is hookable
inline void scfClockPrevHour(std::uint8_t* clk) {
    AOM_MOD_HOOK(scfClockPrevHour, clk);
    if (clk[3] == 0) {
        clk[3] = 23;
        scfClockPrevDay(clk);
        return;
    }
    clk[3] = static_cast<std::uint8_t>(clk[3] - 1);
}

// Exact port of scfClockAddMinutes (RETAIL KERNEL 0x40034BF0)
// Name invented: not in the binary
// UPGRADED: mods -- scfClockAddMinutes is hookable
inline void scfClockAddMinutes(std::uint8_t* clk, std::int32_t minutes) {
    AOM_MOD_HOOK(scfClockAddMinutes, clk, minutes);
    scfClockBcdToBin(clk);
    std::int32_t m = clk[2] + minutes;
    if (m < 0) {
        do {
            m += 60;
            scfClockPrevHour(clk);
        } while (m < 0);
    } else if (m >= 60) {
        do {
            scfClockNextHour(clk);
            m -= 60;
        } while (m >= 60);
    }
    clk[2] = static_cast<std::uint8_t>(m);
    scfClockBinToBcd(clk);
}

// Exact port of sceScfGetLocalTimefromRTC (RETAIL KERNEL 0x40034C88)
// UPGRADED: mods -- sceScfGetLocalTimefromRTC is hookable
inline void sceScfGetLocalTimefromRTC(void* clockPtr) {
    AOM_MOD_HOOK(sceScfGetLocalTimefromRTC, clockPtr);
    const int zone = sceScfGetTimeZone();
    const int summer = sceScfGetSummerTime();
    scfClockAddMinutes(static_cast<std::uint8_t*>(clockPtr), zone + (summer * 60 - 540));
}

// Exact port of sceScfGetGMTfromRTC (RETAIL KERNEL 0x40034C80)
// UPGRADED: mods -- sceScfGetGMTfromRTC is hookable
inline void sceScfGetGMTfromRTC(void* clockPtr) {
    AOM_MOD_HOOK(sceScfGetGMTfromRTC, clockPtr);
    scfClockAddMinutes(static_cast<std::uint8_t*>(clockPtr), -540);
}

// Host equivalent of sceScfGetSpdif (RETAIL KERNEL 0x40034750)
inline int sceScfGetSpdif() {
    if (scfT10kMarker() == 0x54) {
        return scfT10kSpdif();
    }
    return static_cast<int>(hostOsdConfigParam() & 1);
}

// Exact port of sceScfSetT10kConfig (RETAIL KERNEL 0x400346F0)
// UPGRADED: mods -- sceScfSetT10kConfig is hookable
inline void sceScfSetT10kConfig(const void* config) {
    AOM_MOD_HOOK(sceScfSetT10kConfig, config);
    if (config == nullptr)
        return;
    std::memcpy(reinterpret_cast<void*>(&scfT10kConfig()), config, 8);
}

}  // namespace platform
}  // namespace kernel
