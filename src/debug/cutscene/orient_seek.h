#pragma once
#include <cstdint>

namespace aom::dbg {

#if AOM_DEBUG_TOOLS
namespace orient_seek_detail {
inline std::int32_t rd(std::int32_t a) {
    return *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a)));
}
// base / count of a demo orient table from the ADDRESS of its records packed-ref, decoded exactly
// as GetDemoOrientNext (0x40269C80) does (stride 0xc).
inline bool orientTable(std::int32_t a1c, std::int32_t nullSentinel, std::int32_t& base, std::int32_t& count) {
    base = 0;
    count = 0;
    if (a1c <= 0x1000)
        return false;
    const std::uint32_t packed = static_cast<std::uint32_t>(rd(a1c));
    const std::uint32_t bk = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::int32_t cont = bk ? rd(a1c - static_cast<std::int32_t>(bk)) : 0;
    if (!(cont > 0x1000 && cont != nullSentinel))
        return false;
    count = rd(cont + 0xc);
    base = rd(cont + 0x10) + static_cast<std::int32_t>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                       ::kernel::ps2mem::kBackRefIndexMask) *
                                 rd(rd(cont + 8) + 0xc);
    return base > 0x1000 && count > 0;
}
}  // namespace orient_seek_detail
#endif

// outBuf[4] = the orient-table packed-ref address, outBuf[5] = the cut iterator GetDemoOrientNext
// advances.
inline void orientCutPublish(const std::int32_t* outBuf, std::int32_t nullSentinel) {
#if AOM_DEBUG_TOOLS
    using namespace orient_seek_detail;
    std::int32_t base = 0, count = 0;
    if (!orientTable(outBuf[4], nullSentinel, base, count))
        return;
    ::gamecore::CutsceneDirectorState& cd = ::gamecore::cutsceneDirector();
    if (outBuf[5] >= base - 0xc)
        cd.curCutIndex = (outBuf[5] - base) / 0xc;
    cd.cutCount = count;
#else
    (void)outBuf;
    (void)nullSentinel;
#endif
}

// a6 = the demo orient cut-table base the camera-orient task decodes each frame; publishes the LWS
// camera-cut number (cd.curCutNumber) for the Cutscene Director readout. Defined in debug_menu_impl.h.
#if AOM_DEBUG_TOOLS
void orientCutNumberPublish(std::int32_t a6, std::uint32_t nullSentinel);
#else
inline void orientCutNumberPublish(std::int32_t, std::uint32_t) {}
#endif

}  // namespace aom::dbg
