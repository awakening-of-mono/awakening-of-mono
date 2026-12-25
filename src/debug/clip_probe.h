#pragma once
#include <cstdint>
#include <cstdlib>

namespace aom::dbg {

struct ClipSolidTrace {
    int exit = 0;  // 1 flag-cull, 2 near-cull, 3 one-LOD, 4 tier, 5 overflow -1, 6 last, 7 frustum -2, 8 visible
    int objType = -1;
    int lodCount = 0;
    float thr[3] = {0, 0, 0};
    float hyst = 0;
    float dist = 0;
    float tier = 0;
    float prev = 0;
    float sortDepth = 0;
    std::uint32_t clipRes = 0;
    float bmin[3] = {0, 0, 0};
    float bmax[3] = {0, 0, 0};
};

inline ClipSolidTrace& clipSolidTrace() {
    static ClipSolidTrace t;
    return t;
}
inline std::uint32_t& clipProbeFrame() {
    static std::uint32_t f = 0;
    return f;
}
inline bool clipProbeSampled() {
    static std::uint32_t every = [] {
        const char* e = std::getenv("AOM_DIAG_TERRCLIP_EVERY");
        const int n = e ? std::atoi(e) : 300;
        return static_cast<std::uint32_t>(n > 0 ? n : 300);
    }();
    return clipProbeFrame() % every == 0;
}

}  // namespace aom::dbg
