#pragma once

#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

// Forward declarations for CD system calls (defined in platform_backend.h)
extern int32_t sceCdStatus();
extern int32_t sceCdDiskReady(int32_t mode);
extern int32_t sceCdSearchFile(void* fp, const char* path);
extern int32_t sceCdRead(uint32_t lsn, uint32_t sectors, void* buffer, void* mode);
extern int32_t sceCdSync(int32_t mode);
extern int32_t sceCdGetError();
extern void DelayThread(uint32_t usec);
extern "C" int64_t LoaderSysFSeek64(int32_t fd, uint64_t offset, int32_t whence);
extern "C" int32_t LoaderSysFRead(int32_t fd, void* buf, int32_t len);

// KERNEL .bss cells (sect 11, base 0x40036C40); references bound in link/link_globals.cpp.
extern uint32_t& g_cdLoaderGlobal_0x18;       // 0x40036C58
extern uint32_t& g_cdLoaderGlobal_0x14;       // 0x40036C54
extern uint64_t& g_cdLoaderGlobal_0x8040;     // 0x4003EC80, `sd`
extern uint64_t& g_cdLoaderGlobal_0x8048;     // 0x4003EC88, `sd`
extern uint32_t& g_cdLoaderGlobal_0xc;        // 0x40036C4C
extern uint8_t (&g_cdLoaderBuffer_0x40)[64];  // 0x40036C80
extern uint8_t (&g_cdLoaderPath_0x8058)[64];  // 0x4003EC98

extern uint32_t& g_cdCallback1;         // 0x40032bf0+0x0 = 0x40032bf0
extern uint32_t& g_cdCallback2;         // 0x40032bf0+0x4 = 0x40032bf4
extern uint32_t& g_cdLoaderFileHandle;  // .bss+0x1C = 0x40036C5C (0x40000208/10)

// Exact port of cdFillReadRing (PREVIEW KERNEL 0x40000030)
// Name invented: not in the binary
// UPGRADED: mods -- cdFillReadRing is hookable
inline uint32_t cdFillReadRing(uint32_t sector) {
    AOM_MOD_HOOK(cdFillReadRing, sector);
    // All MIPS registers declared once at function scope
    uint32_t v0, v1, a0, a1, a2, a3, a4, a5, a6, a7;
    uint32_t s0, s1, s2, s3, s4, statShellOpen, diskReadyComplete, readIssued, s8;
    uint32_t t0, t1, t2, t3, t4, t5, t6, t7, t8, t9;
    uint32_t ra;
    uint64_t v0_64, a1_64;
    uint8_t stackBuffer[128];

    s8 = sector;

    a1 = s8;

    a0 = g_cdLoaderGlobal_0x18;

    v0_64 = static_cast<uint64_t>(a1) << 11;
    v0 = static_cast<uint32_t>(v0_64);

    // 0x40000050-0x4000006c: sd s0-s7,ra to stack (saved)

    g_cdLoaderGlobal_0x8040 = v0_64;

    if (a0 != 0) {
        // alternate path at 0x40000208
        a1_64 = static_cast<uint64_t>(a1) << 11;
        a1 = static_cast<uint32_t>(a1_64);

        s0 = 0x1c;

        a2 = 0;

        a0 = g_cdLoaderFileHandle;
        LoaderSysFSeek64(static_cast<int32_t>(a0), a1_64, static_cast<int32_t>(a2));

        a0 = g_cdLoaderFileHandle;

        a2 = 0x8000;
        LoaderSysFRead(static_cast<int32_t>(a0), g_cdLoaderBuffer_0x40, static_cast<int32_t>(a2));
    } else {
        readIssued = 1;
        for (;;) {  // main_cd_read_40000128
            a0 = s8;

            a3 = g_cdLoaderGlobal_0xc;

            a1 = 16;

            v0 = static_cast<uint32_t>(sceCdRead(a0, a1, g_cdLoaderBuffer_0x40, ps2mem::ps2ptr<void>(a3)));

            if (v0 != readIssued) {
                s0 = 0;

                // retry_loop_40000088
                diskReadyComplete = 2;
                statShellOpen = 1;
                s4 = cell::kernel::cdCallback1;
                s3 = cell::kernel::cdCallback1;
                for (;;) {  // status_check_loop_40000118
                    a0 = 1;
                    v0 = static_cast<uint32_t>(sceCdDiskReady(static_cast<int32_t>(a0)));

                    if (v0 == diskReadyComplete) {
                        break;
                    }

                    // status_poll_400000a0
                    v0 = static_cast<uint32_t>(sceCdStatus());

                    v1 = s0 + 1;
                    if (v0 == 0) {
                        s0 = v1;
                    }

                    bool recover = true;
                    if (v0 != statShellOpen) {
                        v0 = (s0 < 5) ? 1 : 0;
                        recover = v0 == 0;
                    }
                    if (recover) {
                        v0 = g_cdCallback1;

                        s1 = 0x00010000;

                        if (v0 != 0) {
                            switch (::kernel::name_registry::functionOf(v0)) {  // jalr ra,v0 -- see the cell's
                            case ::kernel::name_registry::fn::kernel::ischedStop:
                                ischedStop();
                                break;  // declaration
                            case ::kernel::name_registry::fn::kernel::ischedRestart:
                                ischedRestart();
                                break;
                            default:
                                ::kernel::name_registry::missingFunction("cd error callback", v0);
                                break;
                            }
                        }

                        // disk_ready_loop_400000d4
                        s2 = 0;

                        for (;;) {  // disk_ready_wait_400000d8
                            a0 = 0;
                            sceCdDiskReady(static_cast<int32_t>(a0));

                            a1 = 0x8058;

                            v0 = static_cast<uint32_t>(
                                sceCdSearchFile(reinterpret_cast<void*>(stackBuffer),
                                                reinterpret_cast<const char*>(static_cast<uintptr_t>(a1))));

                            v1 = g_cdLoaderGlobal_0x14;

                            if (v0 == 0) {
                                continue;
                            }

                            v0 = *reinterpret_cast<uint32_t*>(stackBuffer);

                            v0 = g_cdCallback2;

                            if (v1 != *reinterpret_cast<uint32_t*>(stackBuffer)) {
                                continue;
                            }
                            break;
                        }

                        if (v0 != 0) {
                            switch (::kernel::name_registry::functionOf(v0)) {  // jalr ra,v0 -- see the cell's
                            case ::kernel::name_registry::fn::kernel::ischedStop:
                                ischedStop();
                                break;  // declaration
                            case ::kernel::name_registry::fn::kernel::ischedRestart:
                                ischedRestart();
                                break;
                            default:
                                ::kernel::name_registry::missingFunction("cd error callback", v0);
                                break;
                            }
                        }
                    }

                    // delay_thread_40000110
                    a0 = 2083;
                    DelayThread(a0);
                }
                continue;
            }

            a0 = 0;
            sceCdSync(static_cast<int32_t>(a0));

            v0 = static_cast<uint32_t>(sceCdGetError());

            s0 = 0;

            if (v0 == 0) {
                break;
            }

            diskReadyComplete = 2;
            statShellOpen = 1;
            s4 = cell::kernel::cdCallback1;
            s3 = cell::kernel::cdCallback1;
            for (;;) {  // error_retry_loop_400001f0
                a0 = 1;
                v0 = static_cast<uint32_t>(sceCdDiskReady(static_cast<int32_t>(a0)));

                readIssued = 1;

                if (v0 == diskReadyComplete) {
                    break;
                }

                // error_status_poll_40000178
                v0 = static_cast<uint32_t>(sceCdStatus());

                v1 = s0 + 1;
                if (v0 == 0) {
                    s0 = v1;
                }

                bool recover = true;
                if (v0 != statShellOpen) {
                    v0 = (s0 < 5) ? 1 : 0;
                    recover = v0 == 0;
                }
                if (recover) {
                    v0 = g_cdCallback1;

                    s1 = 0x00010000;

                    if (v0 != 0) {
                        switch (::kernel::name_registry::functionOf(v0)) {  // jalr ra,v0 -- see the cell's
                        case ::kernel::name_registry::fn::kernel::ischedStop:
                            ischedStop();
                            break;  // declaration
                        case ::kernel::name_registry::fn::kernel::ischedRestart:
                            ischedRestart();
                            break;
                        default:
                            ::kernel::name_registry::missingFunction("cd error callback", v0);
                            break;
                        }
                    }

                    // error_disk_ready_loop_400001ac
                    s2 = 0;

                    for (;;) {  // error_disk_ready_wait_400001b0
                        a0 = 0;
                        sceCdDiskReady(static_cast<int32_t>(a0));

                        a1 = 0x8058;

                        v0 = static_cast<uint32_t>(
                            sceCdSearchFile(reinterpret_cast<void*>(stackBuffer),
                                            reinterpret_cast<const char*>(static_cast<uintptr_t>(a1))));

                        v1 = g_cdLoaderGlobal_0x14;

                        if (v0 == 0) {
                            continue;
                        }

                        v0 = *reinterpret_cast<uint32_t*>(stackBuffer);

                        v0 = g_cdCallback2;

                        if (v1 != *reinterpret_cast<uint32_t*>(stackBuffer)) {
                            continue;
                        }
                        break;
                    }

                    if (v0 != 0) {
                        switch (::kernel::name_registry::functionOf(v0)) {  // jalr ra,v0 -- see the cell's
                        case ::kernel::name_registry::fn::kernel::ischedStop:
                            ischedStop();
                            break;  // declaration
                        case ::kernel::name_registry::fn::kernel::ischedRestart:
                            ischedRestart();
                            break;
                        default:
                            ::kernel::name_registry::missingFunction("cd error callback", v0);
                            break;
                        }
                    }
                }

                // error_delay_400001e8
                a0 = 2083;
                DelayThread(a0);
            }
        }
    }

    // epilogue_40000234
    v0 = s8 + 16;

    // 0x40000238-0x40000264: ld s8,s0-s7,ra from stack (restore)

    v0_64 = static_cast<uint64_t>(v0) << 11;

    g_cdLoaderGlobal_0x8048 = v0_64;

    return static_cast<uint32_t>(v0_64);
}

}  // namespace kernel
