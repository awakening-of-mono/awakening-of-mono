inline void _sceMpegError(int32_t mpegCtx, int32_t message);
extern "C" int64_t aomcc_mpeg_execCallback(uint32_t ps2CodeWord, uint32_t mpegCtx);  // link_bridges.h

// Exact port of _sceMpegAlalcAlloc (PREVIEW MANAGER 0x402E7790)
// UPGRADED: mods -- _sceMpegAlalcAlloc is hookable
inline int32_t _sceMpegAlalcAlloc(int32_t mpegCtx, int32_t allocCtx, int32_t size, int32_t align) {
    AOM_MOD_HOOK(_sceMpegAlalcAlloc, mpegCtx, allocCtx, size, align);
    int32_t* ctx = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx));
    if (align == 0) {
        std::abort();
    }
    int32_t aligned = ((ctx[2] + align - 1) / align) * align;
    if (static_cast<uint32_t>(ctx[0] + ctx[1]) < static_cast<uint32_t>(aligned + size)) {
        // 0x4031AD98 = "work area size is too small". NOT 0x4030AD98: reloc @0x402e77e8
        // = sect10 symBase 0x40314740 + addend 0x6658. The old value was 0x10000 LOW
        // (missing HI16 carry) and holds ZEROS, so the error reported an empty message.
        _sceMpegError(mpegCtx, static_cast<std::int32_t>(cell::manager::mpegErrAlalcWorkTooSmall));
        return 0;
    }
    ctx[2] = aligned + size;
    return aligned;
}

// Exact port of _sceMpegDispatchMpegCbNodata (PREVIEW MANAGER 0x402E7478)
// UPGRADED: mods -- _sceMpegDispatchMpegCbNodata is hookable
inline int32_t _sceMpegDispatchMpegCbNodata(int32_t mpegCtx) {
    AOM_MOD_HOOK(_sceMpegDispatchMpegCbNodata, mpegCtx);
    int32_t packet[8] = {};
    packet[0] = 1;
    if (mpegCtx != 0) {
        int32_t table = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x40));
        if (table != 0) {
            const uint32_t callbackAddr =
                *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(table + 0x18));
            if (callbackAddr != 0) {
                aomcc_mpeg_execCallback(callbackAddr, static_cast<uint32_t>(mpegCtx));
            }
        }
    }
    return 1;
}
inline uint64_t g_sceMpegStreamTypeTable[10][2] = {
    {0x000000e000000000ULL, 0x000000ff00000000ULL},  // [0] video      0xe000<<24, mask 0xff00<<24
    {0x000000bdffc00000ULL, 0x000000ffffffffffULL},  // [1] 0xbdffc0   mask 0xffffffffff
    {0x000000bdffa00000ULL, 0x000000ffffffffffULL},  // [2] 0xbdffa0
    {0x000000bdffa10000ULL, 0x000000ffffffffffULL},  // [3] 0xbdffa1
    {0x000000bdff900000ULL, 0x000000ffffffffffULL},  // [4] 0xbdff90
    {0x000000c000000000ULL, 0x000000ff00000000ULL},  // [5] audio      0xc000<<24
    {0x000000bd80000000ULL, 0x000000ffff000000ULL},  // [6] 0xbd80<<24 mask 0xffff<<24
    {0x000000bda0000000ULL, 0x000000ffff000000ULL},  // [7] 0xbda0<<24
    {0x000000bd88000000ULL, 0x000000ffff000000ULL},  // [8] 0xbd88<<24
    {0x000000bd90000000ULL, 0x000000ffff000000ULL},  // [9] 0xbd90<<24
};

inline int32_t _sceMpegSetBrokenLink(int32_t mpegCtx, int32_t flag) {
    int32_t state = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x40));
    int32_t old = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(state + 0xFC));
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(state + 0xFC)) = flag;
    return old;
}
