#pragma once

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <malloc.h>  // alloca (MSVC)

namespace manager {

// nicosysd send path (defined in nico/nicosysd_device_comm.h — included AFTER this file
// by every umbrella, so namespace-scope inline fwd decls, not block-scope externs):
inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);
// Canonical: src/kernel/thread/thread_backend.h -- the true form is variadic.
}
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}
namespace manager {

// Exact port of csvMakeOpen (PREVIEW MANAGER 0x402D3D20)
// UPGRADED: mods -- csvMakeOpen is hookable
inline int32_t csvMakeOpen(int32_t filename) {
    AOM_MOD_HOOK(csvMakeOpen, filename);
    int32_t finalizer[4];  // sp+0x20 (recv header, 12 bytes used)
    int32_t tracker[8];    // the nicosysd send tracker
    const char* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(filename)));
    const int32_t len = static_cast<int32_t>(std::strlen(name));
    int32_t cmdId = 1000;            // sp+0x30
    int32_t totalSize = len + 0x3c;  // sp+0x34
    char* pathBuf = static_cast<char*>(alloca(static_cast<size_t>((len + 75) & ~15)));
    ::kernel::iosSPrintf(
        pathBuf, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::csvMakePathFmt)),
        name);  // "%s"
    nicosysdSendDataStart(tracker, 0x3e9,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          len + 0x44);
    nicosysdSendDataWrite(tracker, &cmdId, 4);
    nicosysdSendDataWrite(tracker, &totalSize, 4);
    nicosysdSendDataWrite(tracker, pathBuf, totalSize);  // a2 = *(s8+0x34)
    nicosysdExec(tracker, finalizer,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::csvMakeDiscardReadCallBack))));
    return finalizer[1];  // lw v0,36(s8)
}

// Exact port of csvMakeBlockWriteData (PREVIEW MANAGER 0x402D3E08)
inline int32_t csvMakeBlockWriteData(int32_t handle, int32_t fmt, ...) {
    int32_t finalizer[4];
    int32_t tracker[8];
    char* buf = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::csvMakeBuffer));
    int32_t cmdId = 0x7d6;  // sp+0x30
    buf[0x1000] = 0;        // sb zero,4096(s0)
    std::va_list ap;
    va_start(ap, fmt);
    std::vsprintf(buf, reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(fmt))), ap);
    va_end(ap);
    if (buf[0x1000] != 0) {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errCsvMakeBufferOver)));  // "csvMakeBlockWriteData:buffer over\n"
    }
    int32_t len1 = static_cast<int32_t>(std::strlen(buf)) + 1;  // sp+0x38
    nicosysdSendDataStart(tracker, 0x3e9,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          len1 + 12);  // strlen+13
    nicosysdSendDataWrite(tracker, &cmdId, 4);
    nicosysdSendDataWrite(tracker, &handle, 4);  // sp+0x34
    nicosysdSendDataWrite(tracker, &len1, 4);
    nicosysdSendDataWrite(tracker, buf, len1);
    nicosysdExec(tracker, finalizer,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::csvMakeDiscardReadCallBack))));
    return finalizer[1];  // lw v0,36(sp)
}

// Exact port of csvMakeClose (PREVIEW MANAGER 0x402D3F18)
// cmdId=2000; sendStart size 8; writes cmdId then handle.  (Family defects: see note above.)
// UPGRADED: mods -- csvMakeClose is hookable
inline int32_t csvMakeClose(int32_t handle) {
    AOM_MOD_HOOK(csvMakeClose, handle);
    int32_t finalizer[4];
    int32_t tracker[8];
    int32_t cmdId = 2000;  // sp+0x30
    nicosysdSendDataStart(tracker, 0x3e9,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))), 8);
    nicosysdSendDataWrite(tracker, &cmdId, 4);
    nicosysdSendDataWrite(tracker, &handle, 4);  // sp+0x34
    nicosysdExec(tracker, finalizer,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::csvMakeDiscardReadCallBack))));
    return finalizer[1];  // lw v0,36(sp)
}

// Exact port of csvMakeDeleteSegment (PREVIEW MANAGER 0x402D3F88)
// cmdId=0x7D1 (2001); len1=strlen(name)+1 (jal reloc-NAMED 'strlen');
// sendStart size strlen+13; writes cmdId, handle, len1, name(len1).  (Family note above.)
// UPGRADED: mods -- csvMakeDeleteSegment is hookable
inline int32_t csvMakeDeleteSegment(int32_t handle, int32_t name) {
    AOM_MOD_HOOK(csvMakeDeleteSegment, handle, name);
    int32_t finalizer[4];
    int32_t tracker[8];
    int32_t cmdId = 0x7d1;  // sp+0x30
    int32_t len1 =
        static_cast<int32_t>(std::strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(name)))) +
        1;  // sp+0x38
    nicosysdSendDataStart(tracker, 0x3e9,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          len1 + 12);
    nicosysdSendDataWrite(tracker, &cmdId, 4);
    nicosysdSendDataWrite(tracker, &handle, 4);  // sp+0x34
    nicosysdSendDataWrite(tracker, &len1, 4);
    nicosysdSendDataWrite(tracker, ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(name)), len1);
    nicosysdExec(tracker, finalizer,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::csvMakeDiscardReadCallBack))));
    return finalizer[1];  // lw v0,36(sp)
}

// Exact port of csvMakeCreateNewSegment (PREVIEW MANAGER 0x402D4038)
// UPGRADED: mods -- csvMakeCreateNewSegment is hookable
// Identical shape to csvMakeDeleteSegment with cmdId=0x7D3 (2003).
inline int32_t csvMakeCreateNewSegment(int32_t handle, int32_t name) {
    AOM_MOD_HOOK(csvMakeCreateNewSegment, handle, name);
    int32_t finalizer[4];
    int32_t tracker[8];
    int32_t cmdId = 0x7d3;  // sp+0x30
    int32_t len1 =
        static_cast<int32_t>(std::strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(name)))) +
        1;  // sp+0x38
    nicosysdSendDataStart(tracker, 0x3e9,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          len1 + 12);
    nicosysdSendDataWrite(tracker, &cmdId, 4);
    nicosysdSendDataWrite(tracker, &handle, 4);  // sp+0x34
    nicosysdSendDataWrite(tracker, &len1, 4);
    nicosysdSendDataWrite(tracker, ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(name)), len1);
    nicosysdExec(tracker, finalizer,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::csvMakeDiscardReadCallBack))));
    return finalizer[1];  // lw v0,36(sp)
}

}  // namespace manager
