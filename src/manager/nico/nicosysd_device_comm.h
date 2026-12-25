#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>

// Canonical: src/kernel/thread/thread_backend.h -- the true form is variadic.
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

namespace manager {

// Loader stat import (reloc sym 1152, 0x001030e0) — backend seam, decl-only.
extern "C" int32_t LoaderSysGetstat(const char* path, void* stat);
// dsys pool layer (debug/excel_auto_mod_file.h defines these earlier in every TU):
inline void dsysClose(int32_t handle);
inline int32_t _dsysOpen(const char* name, int32_t mode, int32_t flags);
inline int32_t dsysWrite(int32_t handle, const void* buf, int32_t len);

// Exact port of nicosysdRebootRequest (PREVIEW MANAGER 0x402D3590)
// UPGRADED: mods -- nicosysdRebootRequest is hookable
inline void nicosysdRebootRequest() {
    AOM_MOD_HOOK(nicosysdRebootRequest);
    if (nicosysdEnable() == 0) {
        return;  // daemon config absent
    }
    const int32_t fd = _dsysOpen(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoBootPath)), 0, 2);
    if (fd == 0) {
        return;
    }
    const char* const serverName =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoServerPath));
    (void)std::strlen(serverName);  // sizes the alloca in the binary
    char pathBuf[208];              // s4
    ::kernel::iosSPrintf(
        pathBuf, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdHostPathFmt)),
        serverName);
    uint8_t statA[64];  // s8+0
    uint8_t cmd[16];    // s8+64
    uint8_t statB[64];  // s8+80
    if (LoaderSysGetstat(pathBuf, statA) != 0) {
        __debugbreak();  // break @0x40123630
    }
    std::memcpy(cmd, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::nicosysdRebootCmd)),
                7);            // "reboot\0" lwl/lwr+sb copy
    int32_t rem = 7, off = 0;  // s0, s1
    do {
        const int32_t n = dsysWrite(fd, cmd + off, rem);
        if (n < 0) {
            break;
        }  // bltz @0x40123680
        rem -= n;
        off += n;
    } while (rem > 0);
    dsysClose(fd);
    for (;;) {
        if (LoaderSysGetstat(pathBuf, statB) == 0 && std::memcmp(statA + 12, statB + 12, 8) != 0) {
            break;  // mtime changed -> daemon is up
        }
        for (volatile int32_t i = 999999; i != -1; i -= 4) {
        }  // 0xF423F countdown
    }
}

// Exact port of nicosysdSendDataWrite (PREVIEW MANAGER 0x402D3790):
// UPGRADED: mods -- nicosysdSendDataWrite is hookable
inline void nicosysdSendDataWrite(int32_t* buffer, const void* src, int32_t byteCount) {
    AOM_MOD_HOOK(nicosysdSendDataWrite, buffer, src, byteCount);
    // 0x40123790/0x40123798: gate cell, reloc-resolved to 0x40313960 (see note above).
    if (nicosysdEnable() != 0) {
        // PS2: memcpy(buffer[3]+buffer[2], src, byteCount)
        std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(buffer[3] + buffer[2])), src,
                    static_cast<size_t>(byteCount));
        int32_t newOffset = buffer[2] + byteCount;
        buffer[2] = newOffset;  // Advance write offset
        if (buffer[4] < newOffset) {
            // 0x401237c4/0x401237cc -> 0x4031a300 = the LF-terminated ASCII string
            // "nicosysdSendDataWritesend buff over".
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdSendBuffOver)));
        }
    }
}

int32_t _dsysOpen(const char* name, int32_t a1, int32_t mode);  // 0x402D2DD0 -> fd, 0 on fail
int32_t dsysWrite(int32_t fd, const void* buf, int32_t len);    // 0x402D2FC0 -> bytes

// Exact port of nicosysdSendFifo (PREVIEW MANAGER 0x402D33E8)
// Name invented: not in the binary
// UPGRADED: mods -- nicosysdSendFifo is hookable
// symtab-absent
inline void nicosysdSendFifo(int32_t* buffer) {
    AOM_MOD_HOOK(nicosysdSendFifo, buffer);
    int32_t err;  // v0 through the boot block
    if (nicosysdBooted() == 0) {
        err = -1;  // daemon not booted
    } else if (nicosysdSendFd() != 0) {
        err = 1;  // fds already open (bne delay v0=1)
    } else {
        int32_t fd = _dsysOpen(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoServerPath)), 0,
            2);
        nicosysdSendFd() = fd;
        if (fd == 0) {
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdFifoNotOpen)));
        }  // a1 = send name (dropped)
        fd = _dsysOpen(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoClientPath)), 0,
            1);
        nicosysdRecvFd() = fd;
        if (fd == 0) {
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdFifoNotOpen)));
        }  // a1 = recv name (dropped)
        err = 0;
    }
    if (err < 0) {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errNicosysdNotBooted)));  // "not boot nicosysd"
    }
    const int32_t fd = nicosysdSendFd();
    {                                     // 12-byte header from the buffer
        int32_t remaining = 12, off = 0;  // s0, s1
        err = 0;
        for (;;) {
            const int32_t n = dsysWrite(fd, reinterpret_cast<uint8_t*>(buffer) + off, remaining);
            if (n < 0) {
                err = -1;
                break;
            }  // bltz v0
            remaining -= n;
            off += n;
            if (remaining <= 0)
                break;  // bgtz s0
        }
    }
    if (err != 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSendFifoHeader)));
    }  // header send error (a1 = send name)
    const int32_t len = buffer[2];  // lw a2,8(s3)
    if (len != 0) {
        uint8_t* const payload = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(buffer[3]));  // lw s4,12(s3)
        int32_t remaining = len, off = 0;
        err = 0;
        while (remaining > 0) {  // blez guard + bgtz loop
            const int32_t n = dsysWrite(fd, payload + off, remaining);
            if (n < 0) {
                err = -1;
                break;
            }
            remaining -= n;
            off += n;
        }
        if (err != 0) {
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSendFifoData)));
        }  // data send error (a1 = send name)
    }
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(  // tail j, a0 = *(s3+0xc) reload
        static_cast<uint32_t>(buffer[3])));
}

int32_t dsysRead(int32_t fd, void* buf, int32_t len);
// Exact port of LoaderSysCheckCDBootMode (PREVIEW BOOT-ELF 0x00102FE0)
// UPGRADED: mods -- LoaderSysCheckCDBootMode is hookable
inline int32_t LoaderSysCheckCDBootMode() {
    AOM_MOD_HOOK(LoaderSysCheckCDBootMode);
    return 2;  // 00102fe4 addiu v0,zero,2
}

// Exact port of readRecvBuff (PREVIEW MANAGER 0x402D3068)
// Name invented: not in the binary
// UPGRADED: mods -- readRecvBuff is hookable
// symtab-absent
inline int32_t readRecvBuff(int32_t fd, void* dst, int32_t len) {
    AOM_MOD_HOOK(readRecvBuff, fd, dst, len);
    int32_t& staged = nicosysdRecvStaged();
    int32_t& pending = nicosysdRecvPending();
    uint8_t* const stage =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::nicosysdRecvStage));
    int32_t progress = 0;  // s6
    if (pending < len) {
        // a1 = pending, a2 = len still live -> the two %d args
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errRecvBuffOver)));  // "readRecvBuff:recv size over"
    }
    if (len == 0) {
        return 0;
    }  // beq s3,zero @0x401230c8
    do {
        // drain the 1-byte stage (capacity s8 = 1, consumed counter `staged`)
        const int32_t inStage = 1 - staged;                       // subu v1,s8,a1
        const int32_t copyNow = (inStage < len) ? inStage : len;  // slt/movz
        if (copyNow != 0) {
            std::memcpy(static_cast<uint8_t*>(dst) + progress, stage + staged,
                        static_cast<size_t>(copyNow));  // jal memcpy @0x40123108
            len -= copyNow;
            progress += copyNow;
            pending -= copyNow;
            staged += copyNow;
        }
        if (len > 0) {                                                    // blez s3 @0x40123134
            uint8_t* const dst2 = static_cast<uint8_t*>(dst) + progress;  // s2
            if (LoaderSysCheckCDBootMode() == 1) {
                dsysRead(fd, dst2, len);  // single read @0x4012315c
            } else {
                int32_t rem = len, got = 0;  // s0, s1
                do {
                    const int32_t n = dsysRead(fd, dst2 + got, rem);
                    if (n < 0) {
                        break;
                    }  // bltz v0 @0x40123180
                    rem -= n;
                    got += n;
                } while (rem > 0);
            }
            pending -= len;  // avail reloaded @0x40123190/94
            len = 0;         // daddu s3,zero @0x40123198
        }
        // re-stage the next byte for the NEXT call (0x401231a0..0x4012322c)
        if (pending != 0 && staged == 1) {                     // beq a2,zero / bne s2,s8
            staged = 0;                                        // sw zero @0x401231c4
            const int32_t next = (pending < 2) ? pending : 1;  // slti/movn -> min(pending,1)
            if (LoaderSysCheckCDBootMode() == 1) {
                dsysRead(fd, stage, next);  // @0x401231f0
            } else {
                int32_t rem = next, off = 0;  // s1, s0
                while (rem > 0) {             // blez s1 @0x40123200
                    const int32_t n = dsysRead(fd, stage + off, rem);
                    if (n < 0) {
                        break;
                    }  // bltz v0 @0x40123220
                    rem -= n;
                    off += n;
                }
            }
        }
    } while (len != 0);  // bnel s3,zero @0x40123230
    return 0;
}

// Exact port of nicosysdRecvFifo (PREVIEW MANAGER 0x402D3270)
// Name invented: not in the binary
// UPGRADED: mods -- nicosysdRecvFifo is hookable
// symtab-absent
inline void nicosysdRecvFifo(int32_t* outResult, void* callback) {
    AOM_MOD_HOOK(nicosysdRecvFifo, outResult, callback);
    const int32_t fd = nicosysdRecvFd();
    int32_t err = 0;
    if (LoaderSysCheckCDBootMode() == 1) {
        dsysRead(fd, outResult, 12);  // single 12-byte header read
    } else {
        int32_t remaining = 12, got = 0;  // s0, s1
        for (;;) {
            const int32_t n = dsysRead(fd, reinterpret_cast<uint8_t*>(outResult) + got, remaining);
            if (n < 0) {
                err = -1;
                break;
            }  // bltz v0
            remaining -= n;
            got += n;
            if (remaining <= 0)
                break;  // bgtz s0
        }
    }
    if (err != 0) {
        // a1 = 0x40324518 (device name for the %s) — dropped by the 1-arg host binding.
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errRecvFifoHeader)));  // "...header recv error"
    }
    const int32_t len = outResult[2];  // lw a2,8(s4)
    if (len == 0) {
        return;
    }
    nicosysdRecvStaged() = 0;
    nicosysdRecvPending() = len;
    int32_t chunk = (len < 2) ? len : 1;  // slti/movn: 1 for any len >= 1
    int32_t off = 0;                      // s2
    if (LoaderSysCheckCDBootMode() == 1) {
        dsysRead(fd,
                 ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::nicosysdRecvStage)) + off,
                 chunk);
    } else {
        while (chunk > 0) {
            const int32_t n = dsysRead(
                fd,
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::nicosysdRecvStage)) + off,
                chunk);
            if (n < 0) {
                break;
            }
            chunk -= n;
            off += n;
        }
    }
    if (callback == nullptr) {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errRecvFifoNoReadFunc)));  // "recvFIFO: readFunc not entry"
    }
    reinterpret_cast<void (*)(int32_t, int32_t*)>(callback)(fd, outResult);  // jalr s5
}

// Exact port of nicosysdSendDataStart (PREVIEW MANAGER 0x402D3730)
// UPGRADED: mods -- nicosysdSendDataStart is hookable
inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize) {
    AOM_MOD_HOOK(nicosysdSendDataStart, buffer, scriptId, partition, dataSize);
    if (nicosysdEnable() == 0) {
        return;  // daemon not up
    }
    buffer[4] = dataSize;
    if (dataSize != 0) {
        buffer[3] = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(reinterpret_cast<uintptr_t>(partition)),
                                     static_cast<size_t>(dataSize), 16))));
    }
    buffer[0] = scriptId;
    buffer[2] = 0;
}

// Exact port of nicosysdExec (PREVIEW MANAGER 0x402D3838)
// UPGRADED: mods -- nicosysdExec is hookable
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback) {
    AOM_MOD_HOOK(nicosysdExec, buffer, outResult, callback);
    if (nicosysdEnable() == 0) {
        return;  // daemon not up
    }
    int32_t* const semaId = &nicosysdSema();
    ::kernel::iosWaitSema(*semaId);         // jal WaitSema
    nicosysdSendFifo(buffer);               // send pump (a0)
    nicosysdRecvFifo(outResult, callback);  // read-callback register (a1, a2)
    ::kernel::iosSignalSema(*semaId);       // j SignalSema (tail; lw a0,0(s0) reload)
}

// Exact port of nicosysdRecvDataRead (PREVIEW MANAGER 0x402D3800)
// UPGRADED: mods -- nicosysdRecvDataRead is hookable
inline int32_t nicosysdRecvDataRead(int32_t fd, void* dst, int32_t len) {
    AOM_MOD_HOOK(nicosysdRecvDataRead, fd, dst, len);
    if (nicosysdEnable() == 0) {
        return 0;
    }
    return readRecvBuff(fd, dst, len);  // tail j readRecvBuff
}

// Exact port of csvMakeDiscardReadCallBack (PREVIEW MANAGER 0x402D3CD0)
// Name invented: not in the binary
// UPGRADED: mods -- csvMakeDiscardReadCallBack is hookable
// symtab-absent
inline void csvMakeDiscardReadCallBack(int32_t fd, int32_t* outResult) {
    AOM_MOD_HOOK(csvMakeDiscardReadCallBack, fd, outResult);
    const int32_t len = outResult[2];  // lw a2,8(a1)
    void* const discard = ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>((len + 15) & ~15), 16);
    nicosysdRecvDataRead(fd, discard, len);  // jal @0x40123cfc
    ::kernel::iosFree(discard);
}

// Exact port of nicosysdDummyReadCallBack (PREVIEW MANAGER 0x402D38D0)
// UPGRADED: mods -- nicosysdDummyReadCallBack is hookable
inline void nicosysdDummyReadCallBack(int32_t fd, int32_t* outResult) {
    AOM_MOD_HOOK(nicosysdDummyReadCallBack, fd, outResult);
    if (nicosysdEnable() == 0) {
        return;  // 401238FC daemon not up
    }
    int32_t remaining = outResult[2];  // 40123904 lw s1,8(a1)
    if (remaining <= 0) {
        return;
    }  // 40123908 blezl
    char* const buf = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdEchoBuf));  // s5
    int32_t gate = nicosysdEnable();  // 40123920
    do {
        const int32_t chunk = (remaining < 1001) ? remaining : 1000;  // 40123928 slti / movn
        int32_t err = 0;                                              // 40123930 daddu a0,zero,zero
        if (gate != 0) {                                              // 40123934 beq v1,zero
            err = readRecvBuff(fd, buf, chunk);                       // 40123944 readRecvBuff
        }
        if (err != 0) {  // 40123950 beql a0,zero
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdEchoRead)));  // 40123958 sect10+0x5C00
        }
        remaining -= chunk;       // 40123954 / 40123960 subu s1,s1,s0
        gate = nicosysdEnable();  // 40123968 (delay slot, always runs)
    } while (remaining > 0);  // 40123964 bgtz
}

// Exact port of nicosysdEchoReadCallBack (PREVIEW MANAGER 0x402D3998)
// UPGRADED: mods -- nicosysdEchoReadCallBack is hookable
inline void nicosysdEchoReadCallBack(int32_t fd, int32_t* outResult) {
    AOM_MOD_HOOK(nicosysdEchoReadCallBack, fd, outResult);
    if (nicosysdEnable() == 0) {
        return;  // daemon not up
    }
    int32_t remaining = outResult[2];  // lw s1,8(a1)
    if (remaining <= 0) {
        return;
    }  // blezl @0x401239d0
    char* const buf = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdEchoBuf));  // s2
    do {
        const int32_t chunk = (remaining < 1001) ? remaining : 1000;  // slti/movn
        int32_t err = 0;                                              // a0 @0x401239f4
        if (nicosysdEnable() != 0) {
            err = readRecvBuff(fd, buf, chunk);  // readRecvBuff @0x40123a08
        }
        if (err != 0) {
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdEchoRead)));  // sect10+0x5C00
        }
        remaining -= chunk;  // subu s1,s1,s0
        buf[chunk] = 0;      // sb zero,0(v0) (delay, always)
    } while (remaining > 0);  // bgtz @0x40123a2c
}

// Exact port of nicosysdForceEchoReadCallBack (PREVIEW MANAGER 0x402D3A60)
// UPGRADED: mods -- nicosysdForceEchoReadCallBack is hookable
inline void nicosysdForceEchoReadCallBack(int32_t fd, int32_t* outResult) {
    AOM_MOD_HOOK(nicosysdForceEchoReadCallBack, fd, outResult);
    if (nicosysdEnable() == 0) {
        return;  // daemon not up @0x40123A8C
    }
    int32_t remaining = outResult[2];  // lw s1,8(a1) @0x40123A94
    if (remaining <= 0) {
        return;
    }  // blezl @0x40123A98
    char* const buf = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdEchoBuf));  // s2
    do {
        const int32_t chunk = (remaining < 1001) ? remaining : 1000;  // slti/movn @0x40123AB4
        int32_t err = 0;                                              // daddu a0,zero,zero @0x40123ABC
        if (nicosysdEnable() != 0) {
            err = readRecvBuff(fd, buf, chunk);  // @0x40123AD0
        }
        if (err != 0) {  // beq a0,zero @0x40123ADC
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdEchoRead)));  // @0x40123AE4
        }
        remaining -= chunk;  // subu s1,s1,s0 @0x40123AF0
        buf[chunk] = 0;      // sb zero,0(v0) (delay, always)
    } while (remaining > 0);  // bgtz @0x40123AF4
}

// Exact port of nicosysdEchoDdebugPrintReadCallBack (PREVIEW MANAGER 0x402D3B28)
// UPGRADED: mods -- nicosysdEchoDdebugPrintReadCallBack is hookable
inline void nicosysdEchoDdebugPrintReadCallBack(int32_t fd, int32_t* outResult) {
    AOM_MOD_HOOK(nicosysdEchoDdebugPrintReadCallBack, fd, outResult);
    if (nicosysdEnable() == 0) {
        return;  // beq v0,zero @0x40123B58
    }
    int32_t remaining = outResult[2];  // lw s1,8(a1) @0x40123B60
    if (remaining <= 0) {
        return;
    }  // blezl @0x40123B64
    char* const buf = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdEchoBuf));  // s2
    do {
        const int32_t chunk = (remaining < 1001) ? remaining : 1000;  // slti/movn @0x40123B88
        int32_t err = 0;                                              // daddu a0,zero,zero @0x40123B90
        // The gate is re-read every iteration (@0x40123B80 first, then @0x40123BDC in the
        // loop-bottom PLAIN delay slot), so a drain that takes the daemon down stops the reads.
        if (nicosysdEnable() != 0) {
            err = readRecvBuff(fd, buf, chunk);  // readRecvBuff @0x40123BA4
        }
        if (err != 0) {  // beq a0,zero @0x40123BB0
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errNicosysdEchoRead)));  // @0x40123BB8
        }
        remaining -= chunk;  // subu s1,s1,s0 @0x40123BC4
        buf[chunk] = 0;      // sb zero,0(v0) @0x40123BC8
        // @0x40123BD0: a0 = 0x4031A370 ("%s"), a1 = the sink.  See the dbgPrintf host
        // equivalent in kernel/thread/thread_backend.h for why it is a no-op.
        ::kernel::dbgPrintf("%s", buf);
    } while (remaining > 0);  // bgtz @0x40123BD8
}

}  // namespace manager
