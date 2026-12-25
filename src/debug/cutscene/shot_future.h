#pragma once
#include <cmath>
#include "../../manager/camera/camera_lws_slot_struct.h"
#include <cstdint>
#include <cstring>
#include "../../gamecore/camera/lws_anime_mode_base_struct.h"

namespace aom::dbg {

template <class Sample> inline void sampleShotFuture(std::int32_t popAddr, Sample sample) {
#if AOM_DEBUG_TOOLS
    ::gamecore::CutsceneDirectorState& cd = ::gamecore::cutsceneDirector();
    cd.futureCount = 0;
    int32_t* slotp = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(popAddr)));
    const int32_t rp = slotp[0x11];
    if (rp != 0) {
        const int count = *reinterpret_cast<int16_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(rp)) + 4);
        float* clockp = &reinterpret_cast<::manager::CameraLwsSlot*>(slotp)->animationClass.animationFrame;
        const float t0 = *clockp;
        // PLAYHEAD within the current cut (keyframe-frames).  The LWS clock runs on the scaled
        // host tick, so it FREEZES on pause -> this is the exact "time of the shot" reported by
        // the copy/readout, independent of the render-frame count.
        cd.shotCutTime = t0;
        cd.shotCutFrames = count;
        const float tEnd = static_cast<float>(count);
        if (cd.showFuture && count > 1 && tEnd > t0 + 0.01f) {
            uint8_t savedAC[0x2C];
            uint8_t* acp =
                reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::CameraLwsSlot*>(slotp)->animationClass);
            std::memcpy(savedAC, acp, 0x2C);
            const int N = ::gamecore::CutsceneDirectorState::FUTURE_MAX;
            const float step = (tEnd - t0) / static_cast<float>(N);
            using LwsPose = ::gamecore::CameraLwsAnimeData;
            alignas(16) LwsPose fb;
            for (int k = 1; k <= N; ++k) {
                float tf = t0 + step * static_cast<float>(k);
                if (tf > tEnd)
                    tf = tEnd;
                *clockp = tf;
                sample(reinterpret_cast<std::int32_t*>(&fb));
                const float* fe = fb.eyePos;
                if (std::isfinite(fe[0]) && std::isfinite(fe[1]) && std::isfinite(fe[2]) &&
                    cd.futureCount < ::gamecore::CutsceneDirectorState::FUTURE_MAX) {
                    cd.futurePts[cd.futureCount][0] = fe[0];
                    cd.futurePts[cd.futureCount][1] = fe[1];
                    cd.futurePts[cd.futureCount][2] = fe[2];
                    ++cd.futureCount;
                }
            }
            std::memcpy(acp, savedAC, 0x2C);  // restore the live anim class
        }
    }
#else
    (void)popAddr;
    (void)sample;
#endif
}

}  // namespace aom::dbg
