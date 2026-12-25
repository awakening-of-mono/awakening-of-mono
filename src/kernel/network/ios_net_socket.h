#pragma once

#include <cstdint>
#include "../kernel_decls.h"
#include "../memory/ps2_memory.h"

namespace kernel {

// PS2 SDK network library imports (external functions, not ported)
// These are Sony's libnet/libinetctl APIs from the PS2 SDK
extern "C" {
// sceInetClose: closes a network socket descriptor
void sceInetClose(void* sockDesc, uint32_t arg1, uint32_t arg2, uint32_t arg3);

// sceLibnetTerminate: terminates network library for a socket
void sceLibnetTerminate(void* sockDesc);
}

constexpr std::uintptr_t kSocketTableBase = cell::kernel::socketTableBase;
constexpr std::uint32_t kSocketTableEntrySize = 0x44u;
constexpr std::uint32_t kSocketTableCount = 10u;

// Exact port of iosNetCloseSocket (PREVIEW KERNEL 0x40004DA8)
// Name invented: not in the binary
// UPGRADED: mods -- iosNetCloseSocket is hookable
inline uint32_t iosNetCloseSocket(uint32_t socketIndex, uint32_t param) {
    AOM_MOD_HOOK(iosNetCloseSocket, socketIndex, param);
    // Calculate offsets into the descriptor array (68 bytes per entry)
    uint32_t offset = socketIndex * kSocketTableEntrySize;
    // The reloc here is sect11 + 0xA378 and the table base is sect11 + 0xA370, so this
    // is entry+8 -- the libnet context field. Entry +0 is status and +4 is the buffer
    // pointer, exactly the layout the create side (iosNetOpenSocket) writes.
    uint8_t* basePtr = reinterpret_cast<uint8_t*>(kSocketTableBase) + offset + 8;
    uint32_t* statusPtr = reinterpret_cast<uint32_t*>(basePtr - 8);
    uint32_t* bufferPtr = reinterpret_cast<uint32_t*>(basePtr - 4);

    // Load values before the calls
    uint32_t bufferVal = *bufferPtr;
    uint32_t statusVal = *statusPtr;

    // Close the socket
    sceInetClose(static_cast<void*>(basePtr), bufferVal, statusVal, param);

    // Mark status as invalid
    *statusPtr = static_cast<uint32_t>(-1);

    // Terminate the network library
    sceLibnetTerminate(static_cast<void*>(basePtr));

    // Free the allocated buffer
    iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(bufferVal)));

    // Clear the buffer pointer
    *bufferPtr = 0;

    return 1;
}

}  // namespace kernel

#include <cstdint>
#include <cstring>

namespace kernel {

// PS2 SDK imports (EE-ELF runtime-linked)
extern "C" {
void* memset(void* ptr, int value, size_t num);
char* strcpy(char* dest, const char* src);
size_t strlen(const char* str);
int sscanf(const char* str, const char* format, ...);
int sceSifMInitRpc(int mode);
int sceLibnetInitialize(void* socket, int send_size, int recv_size, int flags);
int sceLibnetRegisterHandler(void* socket, void* buffer);
int sceInetName2Address(void* socket, void* buffer, int arg2, void* addr_out, int timeout1, int timeout2);
int sceInetCreate(void* socket, void* buffer, int flags);
int sceInetOpen(void* socket, void* buffer, int socket_fd, int flags);
}

// Socket table entry structure (0x44 bytes each, 10 entries total)
// Located in KERNEL section 11 (NOBITS) at offset 0xA370
struct SocketTableEntry {
    int32_t status;        // +0x00: -1 = empty, other values = in use
    uint32_t buffer_ptr;   // +0x04: malloc'd buffer pointer
    uint32_t libnet_ctx;   // +0x08: libnet context object
    uint32_t libnetCtx04;  // +0x0c: libnet context +4 (the context starts at +0x08); only the SCE library touches it
    uint32_t libnetCtx08;  // +0x10: libnet context +8
    // ... structure continues to 0x44 bytes
};

inline SocketTableEntry* g_socketTable = reinterpret_cast<SocketTableEntry*>(kSocketTableBase);

// Exact port of iosNetOpenSocket (PREVIEW KERNEL 0x40004B98)
// Name invented: not in the binary
// UPGRADED: mods -- iosNetOpenSocket is hookable
inline int32_t iosNetOpenSocket(const char* input_hostport) {
    AOM_MOD_HOOK(iosNetOpenSocket, input_hostport);
    // All MIPS registers declared once at function scope
    uint32_t v0, v1, v2, v3, a0, a1, a2, a3, portStr, a5, t0, t1, t2;
    uint32_t s0, s1, s2, s3, slotIndex, s5, stackBase, socketTableAddr, hostBuf;
    // In the low-4GB arena: the body keeps sp in a 32-bit register.
    static thread_local const std::uintptr_t s_localstack =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * (400), 0x10);
    uint8_t* const localstack = reinterpret_cast<uint8_t*>(s_localstack);

    v1 = 0;

    socketTableAddr = static_cast<uint32_t>(kSocketTableBase);

    // 0x40004BAC: a1 = -1
    a1 = static_cast<uint32_t>(-1);

    // 0x40004BD0: s0 = input arg (hostport string)
    s0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(input_hostport));

    // 0x40004BD4: a0 = s7 + 0xA370 (but s7 already points to table, so a0 = s7)
    a0 = socketTableAddr;

    const bool slotFound = [&]() {
        for (;;) {
            v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(a0);

            // 0x40004BE0: if (v0 == -1) found empty slot
            if (v0 == a1)
                return true;
            // 0x40004BE4: a0 += 68 (next entry)
            a0 = a0 + 0x44;

            v1 = v1 + 1;

            v0 = (v1 < 10) ? 1 : 0;

            // 0x40004BFC: if (v0 != 0) continue search
            if (v0 == 0)
                return false;
        }
    }();
    if (!slotFound) {
        // No slot found, return -1
        v0 = static_cast<uint32_t>(-1);
    } else {
        // 0x40004C30: s4 = v1 (slot index)
        slotIndex = v1;

        // 0x40004C08: s5 = s4 << 4
        s5 = slotIndex << 4;

        v1 = socketTableAddr;

        v0 = s5 + slotIndex;

        v0 = v0 << 2;

        v0 = v0 + v1;

        // 0x40004C1C: if (s4 < 0) return -1
        if (static_cast<int32_t>(slotIndex) < 0) {
            v0 = static_cast<uint32_t>(-1);
        } else {
            *::kernel::ps2mem::ps2ptr<uint32_t>(v0) = 0;

            // 0x40004C38: s8 = sp + 256
            hostBuf = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(localstack + 0x100));

            // 0x40004C3C: a1 = 0
            a1 = 0;

            // 0x40004C40: a0 = s8
            a0 = hostBuf;

            // 0x40004C44: memset(s8, 0, 0x40)
            a2 = 0x40;
            memset(::kernel::ps2mem::ps2ptr<void>(a0), static_cast<int>(a1), a2);

            v1 = 1;

            v0 = static_cast<uint32_t>(-1);

            // 0x40004C54: a1 = s0 (input string)
            a1 = s0;

            // 0x40004C58: a0 = sp + 0
            a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(localstack));

            // 0x40004C5C: store 1 at sp+0x100
            *reinterpret_cast<uint32_t*>(localstack + 0x100) = v1;

            // 0x40004C60: store -1 at sp+0x118
            *reinterpret_cast<uint32_t*>(localstack + 0x118) = v0;

            // 0x40004C64: s0 = 0
            s0 = 0;

            // 0x40004C68: strcpy(sp, input_string)
            *reinterpret_cast<uint32_t*>(localstack + 0x104) = v0;
            strcpy(::kernel::ps2mem::ps2ptr<char>(a0), reinterpret_cast<const char*>(a1));

            // 0x40004C70: s6 = sp
            stackBase = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(localstack));

            // 0x40004C74: s1 = ':' (0x3A)
            s1 = 0x3A;

            // 0x40004C78-0x40004CA0: s2 = format string address
            s2 = cell::kernel::strPercentD;

            for (;;) {
                // 0x40004C80: a0 = s6
                a0 = stackBase;

                v0 = strlen(::kernel::ps2mem::ps2ptr<const char>(a0));

                v0 = (s0 < v0) ? 1 : 0;

                v1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(localstack)) + s0;

                // 0x40004C90: if (s0 >= strlen) break
                if (v0 != 0) {
                    // 0x40004C94: s0 += 1
                    s0 = s0 + 1;

                    v0 = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int8_t>(v1));

                    // 0x40004C9C: if (v0 != ':') continue
                    if (v0 != s1) {
                        continue;
                    }

                    *::kernel::ps2mem::ps2ptr<uint8_t>(v1) = 0;

                    // 0x40004CA8: a4 = v1 + 1
                    portStr = v1 + 1;

                    // 0x40004CAC: sscanf(a4, s2, sp+0x118)
                    a5 = s2;
                    a2 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(localstack + 0x118));
                    sscanf(::kernel::ps2mem::ps2ptr<const char>(portStr), ::kernel::ps2mem::ps2ptr<const char>(a5),
                           ::kernel::ps2mem::ps2ptr<void>(a2));
                }
                break;
            }
            // 0x40004CB4: a0 = 0
            a0 = 0;

            // 0x40004CB8: sceSifMInitRpc(0)
            sceSifMInitRpc(static_cast<int>(a0));

            // 0x40004CBC: s0 = &g_socketTable
            s0 = socketTableAddr;

            // 0x40004CC0-0x40004CC8: a0 = rootPtn address
            a0 = ::kernel::rootPtn;

            // 0x40004CC4: s2 = s5 + s4
            s2 = s5 + slotIndex;

            // 0x40004CCC: a1 = 0x800
            a1 = 0x800;

            // 0x40004CD0: a2 = 0x40
            a2 = 0x40;

            // 0x40004CD4: s3 = s0 + 8
            s3 = s0 + 8;

            // 0x40004CD8: s0 = s0 + 4
            s0 = s0 + 4;

            // 0x40004CDC: iosMallocAlign(0x800, rootPtn, 0x40)
            v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(iosMallocAlign(
                static_cast<Partition>(a0), static_cast<std::size_t>(a1), static_cast<std::size_t>(a2))));

            // 0x40004CE0: s2 = s2 << 2
            s2 = s2 << 2;

            // 0x40004CE4: s0 = s2 + s0 (entry+4)
            s0 = s2 + s0;

            // 0x40004CE8: s1 = s2 + s3 (entry+8)
            s1 = s2 + s3;

            // 0x40004CEC: store malloc result at entry+4
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0)) = v0;

            // 0x40004CF0-0x40004CFC: sceLibnetInitialize(s1, 0x800, 0x2000, 0x20)
            a0 = s1;
            a1 = 0x800;
            a2 = 0x2000;
            a3 = 0x20;
            sceLibnetInitialize(reinterpret_cast<void*>(a0), static_cast<int>(a1), static_cast<int>(a2),
                                static_cast<int>(a3));

            // 0x40004D04-0x40004D0C: sceLibnetRegisterHandler(s1, *s0)
            a0 = s1;
            a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0));
            sceLibnetRegisterHandler(reinterpret_cast<void*>(a0), reinterpret_cast<void*>(a1));

            // 0x40004D10-0x40004D2C: sceInetName2Address(s1, *s0, 0, sp+0x108, -1, -1)
            a0 = s1;
            a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0));
            t0 = stackBase;  // sp base
            a2 = 0;
            a3 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(localstack + 0x108));
            t1 = static_cast<uint32_t>(-1);
            t2 = static_cast<uint32_t>(-1);
            sceInetName2Address(reinterpret_cast<void*>(a0), reinterpret_cast<void*>(a1), static_cast<int>(a2),
                                reinterpret_cast<void*>(a3), static_cast<int>(t1), static_cast<int>(t2));

            // 0x40004D30-0x40004D3C: sceInetCreate(s1, *s0, s8)
            a0 = s1;
            a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0));
            a2 = hostBuf;
            v0 = sceInetCreate(reinterpret_cast<void*>(a0), reinterpret_cast<void*>(a1), static_cast<int>(a2));

            // 0x40004D40: s1 = socket fd
            s1 = v0;

            // 0x40004D44-0x40004D54: sceInetOpen(s2+s3, *s0, s1, -1)
            a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0));
            a0 = s2 + s3;
            a2 = s1;
            a3 = static_cast<uint32_t>(-1);
            v0 = sceInetOpen(reinterpret_cast<void*>(a0), reinterpret_cast<void*>(a1), static_cast<int>(a2),
                             static_cast<int>(a3));

            // 0x40004D58: if (v0 != 0) return -1
            if (v0 != 0) {
                v0 = static_cast<uint32_t>(-1);
            } else {
                v1 = s5 + slotIndex;

                // 0x40004D64: a0 = &g_socketTable
                a0 = socketTableAddr;

                v1 = v1 << 2;

                v0 = slotIndex;

                v1 = v1 + a0;

                *::kernel::ps2mem::ps2ptr<uint32_t>(v1) = s1;
            }
        }
    }
    // Epilogue and return
    return static_cast<int32_t>(v0);
}

}  // namespace kernel
