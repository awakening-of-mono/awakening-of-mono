#pragma once
// Pure body fragment - namespace / includes provided by the sheet_fs.h umbrella.

inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);
inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);

inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);
// Exact port of sheetExecMake (PREVIEW MANAGER 0x402D8DB8)
// UPGRADED: mods -- sheetExecMake is hookable
inline int32_t sheetExecMake() {
    AOM_MOD_HOOK(sheetExecMake);

    int32_t outResult[4];  // sp+0x00 -- the recv header, 12 bytes written
    int32_t sendBuf[8];    // sp+0x10 -- the nicosysd send tracker
    char cmd[12];          // sp+0x30 -- "nicomkdata" + NUL

    std::memcpy(cmd,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::sheetCmdNicoMkData)),
                11);                                                                           // 40128DD8..DFC
    const int32_t size = static_cast<int32_t>(std::strlen(cmd)) + 1;                           // 40128E00/E0C

    nicosysdSendDataStart(sendBuf, 0x3EB,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          size);                // 40128E20
    nicosysdSendDataWrite(sendBuf, cmd, size);  // 40128E30
    nicosysdExec(sendBuf, outResult,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::nicosysdEchoDdebugPrintReadCallBack))));  // 40128E44
    return outResult[1];                                                                             // 40128E4C
}

inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);
// Exact port of sheetExecClean (PREVIEW MANAGER 0x402D8FB0)
// UPGRADED: mods -- sheetExecClean is hookable
inline int32_t sheetExecClean() {
    AOM_MOD_HOOK(sheetExecClean);

    int32_t outResult[4];
    int32_t sendBuf[8];
    char cmd[12];

    std::memcpy(cmd, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::sheetCmdNicoClean)),
                11);                                                                           // 40128FD0..FF4
    const int32_t size = static_cast<int32_t>(std::strlen(cmd)) + 1;                           // 40128FF0/FFC

    nicosysdSendDataStart(sendBuf, 0x3EB,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          size);                // 40129010
    nicosysdSendDataWrite(sendBuf, cmd, size);  // 40129020
    nicosysdExec(sendBuf, outResult,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::nicosysdEchoDdebugPrintReadCallBack))));  // 40129034
    return outResult[1];
}

inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);
// Exact port of sheetExecCommit (PREVIEW MANAGER 0x402D8E68)
// UPGRADED: mods -- sheetExecCommit is hookable
inline int32_t sheetExecCommit() {
    AOM_MOD_HOOK(sheetExecCommit);

    int32_t outResult[4];
    int32_t sendBuf[8];
    char cmd[12];

    std::memcpy(cmd,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::sheetCmdNicoCommit)),
                11);                                                                           // 40128E88..EAC
    const int32_t size = static_cast<int32_t>(std::strlen(cmd)) + 1;                           // 40128EB0/EBC

    nicosysdSendDataStart(sendBuf, 0x3EB,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          size);                // 40128ED0
    nicosysdSendDataWrite(sendBuf, cmd, size);  // 40128EE0
    nicosysdExec(sendBuf, outResult,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::nicosysdEchoDdebugPrintReadCallBack))));  // 40128EF4
    return outResult[1];
}

inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);
// Exact port of sheetExecUpdate (PREVIEW MANAGER 0x402D8F18):
// UPGRADED: mods -- sheetExecUpdate is hookable
inline int32_t sheetExecUpdate() {
    AOM_MOD_HOOK(sheetExecUpdate);

    alignas(8) uint8_t data[0x140];
    int32_t sendBuf[8];
    int32_t outResult[4];  // sp+0x00 -- the 12-byte recv header

    *reinterpret_cast<int64_t*>(data) =
        *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(cell::manager::sheetCmdNicoUpd));

    int32_t result = static_cast<int32_t>(std::strlen(reinterpret_cast<const char*>(data)));

    nicosysdSendDataStart(sendBuf, 0x3EB,  // a2 = &rootPtn (0x40032D38)
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          result + 1);
    nicosysdSendDataWrite(sendBuf, data, result + 1);
    nicosysdExec(
        sendBuf, outResult,
        ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::nicosysdEchoDdebugPrintReadCallBack)));  // a1 = sp (40128f90)

    return outResult[1];  // 40128f94 lw v0,4(sp)
}
