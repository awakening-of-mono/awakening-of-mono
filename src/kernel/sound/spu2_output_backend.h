#pragma once
// Host audio device for the SPU2 mixer (spu2_backend.h). The mixer runs on the game tick; the SDL
// callback only drains finished frames from a single-producer single-consumer ring, so nothing the
// game sees depends on the audio thread. AOM_HEADLESS and AOM_MUTE select a null output.
#include <SDL.h>
#include "../../gamecore/audio/bgm_channel_struct.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "spu2_backend.h"
#include "iop/sg2iop_state.h"
#include "../memory/ps2_memory.h"
#include "../platform/settings_backend.h"
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <dlfcn.h>
#include <algorithm>
#include <type_traits>
#endif

namespace kernel {
namespace spu2 {

struct OutputRing {
    static constexpr std::uint32_t kFrames = 1u << 14;  // ~341 ms at 48 kHz
    // Latency budget ~105 ms (ring ~94 + device 512 frames): a game frame up to ~85 ms plays through.
    static constexpr std::uint32_t kMaxFill = 6400;  // ~133 ms: the latency cap
    static constexpr std::uint32_t kPrime = 4352;    // fill the callback waits for after an underrun
    static constexpr int kDeviceFrames = 512;
    std::int16_t buf[kFrames * 2];
    std::atomic<std::uint32_t> head{0}, tail{0};  // head: producer, tail: consumer
    SDL_AudioDeviceID dev = 0;
    bool open = false;
    bool primed = false;                      // consumer thread only
    std::atomic<std::uint32_t> underruns{0};  // drains the ring could not fill after it was primed
    std::uint32_t underrunsLogged = 0;
#if defined(__ANDROID__) && AOM_ANDROID_APK
    void* aaudio = nullptr;  // the AAudioStream when the output is AAudio's, else SDL's device
    std::int32_t burst = 0, bufferFrames = 0, xruns = 0;
    std::atomic<bool> disconnected{false};
#endif
};

inline OutputRing& outputRing() {
    static OutputRing* r = new OutputRing();
    return *r;
}

// Producer side (game tick thread). Only a full ring drops the newest frames; the consumer alone
// moves the tail.
inline void outputPush(const std::int16_t* frames, int count, void*) {
    OutputRing& r = outputRing();
    const std::uint32_t h = r.head.load(std::memory_order_relaxed);
    const std::uint32_t t = r.tail.load(std::memory_order_acquire);
    const std::uint32_t fill = h - t;
    const std::uint32_t room = fill < OutputRing::kFrames ? OutputRing::kFrames - fill : 0u;
    const std::uint32_t n = static_cast<std::uint32_t>(count) < room ? static_cast<std::uint32_t>(count) : room;
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t at = ((h + i) & (OutputRing::kFrames - 1u)) * 2u;
        r.buf[at] = frames[2 * i];
        r.buf[at + 1] = frames[2 * i + 1];
    }
    r.head.store(h + n, std::memory_order_release);
}

// Consumer side (SDL audio thread). An underrun plays silence until kPrime frames are queued again;
// past kMaxFill the oldest frames are skipped down to kPrime, so the device plays current audio when
// the game produces faster than the device consumes (unthrottled or turbo runs, clock skew).
inline void SDLCALL outputDrain(void*, Uint8* stream, int len) {
    OutputRing& r = outputRing();
    std::int16_t* out = reinterpret_cast<std::int16_t*>(stream);
    const std::uint32_t want = static_cast<std::uint32_t>(len) / 4u;
    std::uint32_t t = r.tail.load(std::memory_order_relaxed);
    const std::uint32_t h = r.head.load(std::memory_order_acquire);
    std::uint32_t fill = h - t;
    if (fill > OutputRing::kMaxFill) {
        t += fill - OutputRing::kPrime;
        fill = OutputRing::kPrime;
    }
    if (!r.primed && fill >= OutputRing::kPrime)
        r.primed = true;
    std::uint32_t n = 0;
    if (r.primed) {
        n = fill < want ? fill : want;
        if (n < want) {
            r.primed = false;
            r.underruns.fetch_add(1, std::memory_order_relaxed);
        }
    }
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t at = ((t + i) & (OutputRing::kFrames - 1u)) * 2u;
        out[2 * i] = r.buf[at];
        out[2 * i + 1] = r.buf[at + 1];
    }
    std::memset(out + 2 * n, 0, (want - n) * 4u);
    r.tail.store(t + n, std::memory_order_release);
}

inline void outputNull(const std::int16_t*, int, void*) {}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// AAudio directly (SDL 2.30 opens OpenSL ES first, and its AAudio driver blocks in writes without a performance mode):
// a low-latency stream whose data callback drains the ring, its buffer two bursts, grown by a burst after an xrun.
// AOM_AAUDIO=0 or a named SDL_AUDIODRIVER keeps SDL's device.
struct AAudioApi {
    using DataCb = std::int32_t (*)(void*, void*, void*, std::int32_t);
    using ErrorCb = void (*)(void*, void*, std::int32_t);
    std::int32_t (*createBuilder)(void**) = nullptr;
    void (*setI32[5])(void*, std::int32_t) = {};  // sample rate, channels, format, performance mode, usage
    void (*setDataCb)(void*, DataCb, void*) = nullptr;
    void (*setErrorCb)(void*, ErrorCb, void*) = nullptr;
    std::int32_t (*openStream)(void*, void**) = nullptr;
    std::int32_t (*deleteBuilder)(void*) = nullptr;
    std::int32_t (*streamOp[4])(void*) = {};  // requestStart, requestPause, requestStop, close
    std::int32_t (*getI32[6])(void*) = {};    // sample rate, frames per burst, capacity, xruns, state, perf mode
    std::int32_t (*setBufferSize)(void*, std::int32_t) = nullptr;
    bool ok = false;
};

inline const AAudioApi& aaudioApi() {
    static const AAudioApi api = [] {
        AAudioApi a;
        void* lib = dlopen("libaaudio.so", RTLD_NOW);
        if (lib == nullptr)
            return a;
        auto sym = [&](auto& fn, const char* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(lib, name));
            return fn != nullptr;
        };
        static constexpr const char* kSet[5] = {
            "AAudioStreamBuilder_setSampleRate", "AAudioStreamBuilder_setChannelCount", "AAudioStreamBuilder_setFormat",
            "AAudioStreamBuilder_setPerformanceMode", "AAudioStreamBuilder_setUsage"};
        static constexpr const char* kOp[4] = {"AAudioStream_requestStart", "AAudioStream_requestPause",
                                               "AAudioStream_requestStop", "AAudioStream_close"};
        static constexpr const char* kGet[6] = {
            "AAudioStream_getSampleRate", "AAudioStream_getFramesPerBurst", "AAudioStream_getBufferCapacityInFrames",
            "AAudioStream_getXRunCount",  "AAudioStream_getState",          "AAudioStream_getPerformanceMode"};
        bool ok = sym(a.createBuilder, "AAudio_createStreamBuilder") &&
                  sym(a.setDataCb, "AAudioStreamBuilder_setDataCallback") &&
                  sym(a.setErrorCb, "AAudioStreamBuilder_setErrorCallback") &&
                  sym(a.openStream, "AAudioStreamBuilder_openStream") &&
                  sym(a.deleteBuilder, "AAudioStreamBuilder_delete") &&
                  sym(a.setBufferSize, "AAudioStream_setBufferSizeInFrames");
        for (int i = 0; i < 5; ++i)
            ok = sym(a.setI32[i], kSet[i]) && ok;
        for (int i = 0; i < 6; ++i)
            ok = sym(a.getI32[i], kGet[i]) && ok;
        for (int i = 0; i < 4; ++i)
            ok = sym(a.streamOp[i], kOp[i]) && ok;
        a.ok = ok;
        return a;
    }();
    return api;
}

inline std::int32_t aaudioData(void*, void*, void* data, std::int32_t frames) {
    outputDrain(nullptr, static_cast<Uint8*>(data), frames * 4);
    return 0;  // AAUDIO_CALLBACK_RESULT_CONTINUE
}

// On AAudio's own thread: the stream is gone (a headset change, another app); the game thread opens it again.
inline void aaudioError(void*, void*, std::int32_t) {
    outputRing().disconnected.store(true, std::memory_order_release);
}

inline bool openAAudio() {
    OutputRing& r = outputRing();
    const char* off = std::getenv("AOM_AAUDIO");
    const AAudioApi& a = aaudioApi();
    if ((off != nullptr && off[0] == '0') ||
        (std::getenv("SDL_AUDIODRIVER") != nullptr && std::getenv("SDL_AUDIODRIVER")[0] != 0) || !a.ok)
        return false;
    void* b = nullptr;
    if (a.createBuilder(&b) != 0 || b == nullptr)
        return false;
    a.setI32[0](b, kSampleRate);
    a.setI32[1](b, 2);
    a.setI32[2](b, 1);   // AAUDIO_FORMAT_PCM_I16
    a.setI32[3](b, 12);  // AAUDIO_PERFORMANCE_MODE_LOW_LATENCY
    a.setI32[4](b, 14);  // AAUDIO_USAGE_GAME
    a.setDataCb(b, aaudioData, nullptr);
    a.setErrorCb(b, aaudioError, nullptr);
    void* st = nullptr;
    const std::int32_t res = a.openStream(b, &st);
    a.deleteBuilder(b);
    if (res != 0 || st == nullptr)
        return false;
    if (a.getI32[0](st) != kSampleRate) {
        a.streamOp[3](st);
        return false;
    }
    r.burst = a.getI32[1](st);
    r.xruns = 0;
    r.disconnected.store(false, std::memory_order_relaxed);
    r.bufferFrames = a.setBufferSize(st, 2 * r.burst);
    if (a.streamOp[0](st) != 0) {
        a.streamOp[3](st);
        return false;
    }
    r.aaudio = st;
    SDL_Log("[audio] aaudio: %d Hz, 2 ch, performance mode %d, burst %d frames, buffer %d of %d", kSampleRate,
            a.getI32[5](st), r.burst, r.bufferFrames, a.getI32[2](st));
    return true;
}

inline void closeAAudio() {
    OutputRing& r = outputRing();
    if (r.aaudio == nullptr)
        return;
    aaudioApi().streamOp[2](r.aaudio);
    aaudioApi().streamOp[3](r.aaudio);
    r.aaudio = nullptr;
}
#endif

// The category of a voice being keyed on. A voice the driver keyed on as an ADPCM stream (SG2IOPM1
// stream slot state 2, slot = core * 24 + voice) is Ambience when its EE stream channel belongs to
// the environment BGM channel (0x4022D350, set by envBgmAttributeDispatch), else Music; every
// other voice is Effects. The chain: BGM channels 0x40238C30 (3 x 0x40, +0x18 the BGM slot), BGM
// slots (+0x00 the ADPCM pool index once state +0x08 >= 2), ADPCM pool 0x40332068 (3 x 0x560, the
// stream work at +0x280 holds its voice mask at +0xA0).
inline VoiceCategory classifyVoice(int core, int voice) {
    using ::kernel::ps2mem::ps2ptr;
    const int slot = core * kVoices + voice;
    if (::kernel::sg2iopm1::module().record7218[slot].state != 2)
        return kCatEffects;
    const std::uint32_t envChan = *ps2ptr<std::uint32_t>(cell::gamecore::envBgmChannel);
    for (std::uint32_t i = 0; i < 3; ++i) {
        const std::uint32_t chan = cell::gamecore::bgmChannels + i * 0x40u;
        if (*ps2ptr<std::int32_t>(chan) == 0)
            continue;
        const std::uint32_t bgmSlot = static_cast<std::uint32_t>(ps2ptr<const ::gamecore::BgmChannel>(chan)->slot);
        if (bgmSlot == 0 || *ps2ptr<std::int32_t>(bgmSlot + 0x08u) < 2)
            continue;
        const std::int32_t pool = *ps2ptr<std::int32_t>(bgmSlot);
        if (pool < 0 || pool > 2)
            continue;
        const std::uint32_t rec = cell::manager::adpcmChannels + static_cast<std::uint32_t>(pool) * 0x560u;
        if (*ps2ptr<std::int32_t>(rec) == 0)
            continue;
        if ((*ps2ptr<std::uint64_t>(rec + 0x280u + 0xA0u) >> slot) & 1u)
            return chan == envChan ? kCatAmbience : kCatMusic;
    }
    return kCatMusic;
}

// volume_* settings, 0..100 (empty or unreadable: 100), as Q16 gains on the square of the fraction
// so each step of 10 is a similar loudness step. Read once per mixer advance, on the game thread
// that also runs the menu, so a change applies within one field.
// Of the copies of online_test only the one in front is heard.
inline void readVolumeGains(std::int32_t* gains) {
    if (::kernel::platform::onlineTestCopy() != 0 && SDL_GetKeyboardFocus() == nullptr) {
        std::fill_n(gains, kGains, 0);
        return;
    }
    static constexpr const char* kEnv[kGains] = {"AOM_VOLUME_MASTER", "AOM_VOLUME_MUSIC", "AOM_VOLUME_AMBIENCE",
                                                 "AOM_VOLUME_EFFECTS", "AOM_VOLUME_REVERB"};
    for (int i = 0; i < kGains; ++i) {
        const char* v = ::kernel::platform::setting(kEnv[i]);
        int pct = 100;
        if (v != nullptr && *v != '\0') {
            char* end = nullptr;
            const std::int32_t n = std::strtol(v, &end, 10);
            if (end != v)
                pct = n < 0 ? 0 : (n > 100 ? 100 : static_cast<int>(n));
        }
        gains[i] = static_cast<std::int32_t>((static_cast<std::int64_t>(pct) * pct * kGainUnity) / 10000);
    }
}

// AOM_SPU2_DUMP=<file>: the mixer output as raw 48 kHz stereo s16le instead of the device.
inline void outputDump(const std::int16_t* frames, int count, void* user) {
    std::FILE* f = static_cast<std::FILE*>(user);
    std::fwrite(frames, 4, static_cast<std::size_t>(count), f);
    std::fflush(f);
}

// Opens the device and routes the mixer to it; headless or a failed open routes to the null sink.
inline bool openOutput() {
    OutputRing& r = outputRing();
    if (r.open)
        return true;
    setVolumeHooks(classifyVoice, readVolumeGains);
    if (const char* dump = std::getenv("AOM_SPU2_DUMP")) {
        if (std::FILE* f = std::fopen(dump, "wb")) {
            setOutputSink(outputDump, f);
            return false;
        }
    }
    // A hidden window is an automated run: silent unless a capture driver (SDL_AUDIODRIVER) is named.
    const bool hiddenRun = std::getenv("AOM_HIDDEN_WINDOW") != nullptr && std::getenv("SDL_AUDIODRIVER") == nullptr;
    const char* mute = ::kernel::platform::setting("AOM_MUTE");
    const bool muted = mute != nullptr && std::strcmp(mute, "0") != 0;
    if (std::getenv("AOM_HEADLESS") != nullptr || muted || hiddenRun) {
        setOutputSink(outputNull, nullptr);
        return false;
    }
#if defined(__ANDROID__) && AOM_ANDROID_APK
    if (openAAudio()) {
        r.open = true;
        setOutputSink(outputPush, nullptr);
        return true;
    }
#endif
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        setOutputSink(outputNull, nullptr);
        return false;
    }
    SDL_AudioSpec want{}, have{};
    want.freq = kSampleRate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = OutputRing::kDeviceFrames;
    want.callback = outputDrain;
    r.dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (r.dev == 0) {
        SDL_Log("[audio] SDL_OpenAudioDevice failed: %s", SDL_GetError());
        setOutputSink(outputNull, nullptr);
        return false;
    }
    SDL_Log("[audio] %s: %d Hz, %d ch, %d-frame buffer", SDL_GetCurrentAudioDriver(), have.freq, have.channels,
            have.samples);
    r.open = true;
    setOutputSink(outputPush, nullptr);
    SDL_PauseAudioDevice(r.dev, 0);
    return true;
}

inline void closeOutput() {
    OutputRing& r = outputRing();
    setOutputSink(outputNull, nullptr);
#if defined(__ANDROID__) && AOM_ANDROID_APK
    if (r.aaudio != nullptr) {
        closeAAudio();
        r.open = false;
        return;
    }
#endif
    if (r.open) {
        SDL_CloseAudioDevice(r.dev);
        r.dev = 0;
        r.open = false;
    }
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// The app back in the foreground: SDL resumes the device it paused, but a stream the system disconnected meanwhile
// (another app took the output, a headset change) stays stopped and is opened again.
inline void restartOutputIfStopped() {
    OutputRing& r = outputRing();
    if (!r.open)
        return;
    if (r.aaudio != nullptr) {
        if (!r.disconnected.load(std::memory_order_acquire) && aaudioApi().streamOp[0](r.aaudio) == 0)
            return;
        SDL_Log("[audio] the aaudio stream is gone (state %d): opening it again", aaudioApi().getI32[4](r.aaudio));
        closeOutput();
        openOutput();
        return;
    }
    const SDL_AudioStatus st = SDL_GetAudioDeviceStatus(r.dev);
    if (st == SDL_AUDIO_PLAYING)
        return;
    SDL_Log("[audio] the device is stopped (status %d): opening it again", static_cast<int>(st));
    closeOutput();
    openOutput();
}

// The app going to the background: SDL pauses its own device; an AAudio stream is paused here.
inline void pauseOutput() {
    if (outputRing().aaudio != nullptr)
        aaudioApi().streamOp[1](outputRing().aaudio);
}

// Polled by the game thread (runtime::dlSwap, about once a second): the ring's underruns and AAudio's xruns as they
// change; an xrun grows the device buffer by a burst, a lost stream is opened again.
inline void outputPoll() {
    OutputRing& r = outputRing();
    const std::uint32_t u = r.underruns.load(std::memory_order_relaxed);
    if (u != r.underrunsLogged) {
        SDL_Log("[audio] ring underruns: %u", u);
        r.underrunsLogged = u;
    }
    if (r.aaudio == nullptr)
        return;
    if (r.disconnected.load(std::memory_order_acquire)) {
        restartOutputIfStopped();
        return;
    }
    const AAudioApi& a = aaudioApi();
    const std::int32_t x = a.getI32[3](r.aaudio);
    if (x > r.xruns) {
        const std::int32_t size = a.setBufferSize(r.aaudio, std::min(a.getI32[2](r.aaudio), r.bufferFrames + r.burst));
        if (size > 0)
            r.bufferFrames = size;
        SDL_Log("[audio] aaudio xruns: %d, buffer now %d frames", x, r.bufferFrames);
        r.xruns = x;
    }
}
#endif

}  // namespace spu2
}  // namespace kernel
