#pragma once
// Mods' own sounds: a WAV or OGG file from a mod's sounds/, decoded
// once to 48 kHz stereo and mixed over the SPU2's output (spu2_backend.h setExtraMix) at the Master and Effects
// volume settings, so it follows the game's own volume and goes where the game's sound goes (a device, the null
// sink of a headless run, AOM_SPU2_DUMP).
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "spu2_backend.h"

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY

namespace kernel {
namespace modsound {

constexpr int kRate = 48000;
constexpr std::size_t kMaxFrames = static_cast<std::size_t>(kRate) * 30;  // a mod's sound: 30 s at most
constexpr std::uintmax_t kMaxFileBytes = 16u << 20;
constexpr int kMaxVoices = 32;

struct Clip {
    std::vector<std::int16_t> pcm;  // 48 kHz stereo
    std::string from;               // what it was decoded from, for the log
};
struct Voice {
    int handle = 0;
    std::shared_ptr<const Clip> clip;
    std::size_t pos = 0;  // frames played
    float volume = 1;
    bool loop = false;
    std::string name;
    int peak = 0;
};
struct Mixer {
    std::mutex mu;
    std::map<std::string, std::shared_ptr<const Clip>> cache;  // by path
    std::vector<Voice> voices;
    int next = 1;
    bool installed = false;
};
inline Mixer& mixer() {
    static Mixer m;
    return m;
}

// Interleaved s16 at rate x channels -> 48 kHz stereo through SDL's converter.
inline bool toOutput(const std::int16_t* pcm, std::size_t frames, int channels, int rate,
                     std::vector<std::int16_t>& out, std::string& err) {
    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt, AUDIO_S16SYS, static_cast<Uint8>(channels), rate, AUDIO_S16SYS, 2, kRate) < 0) {
        err = std::string("cannot convert it: ") + SDL_GetError();
        return false;
    }
    const std::size_t bytes = frames * static_cast<std::size_t>(channels) * 2u;
    if (bytes > 0x7FFFFFFFu / static_cast<std::size_t>(std::max(1, cvt.len_mult))) {
        err = "it is too long";
        return false;
    }
    std::vector<Uint8> buf(bytes * static_cast<std::size_t>(std::max(1, cvt.len_mult)));
    std::memcpy(buf.data(), pcm, bytes);
    cvt.buf = buf.data();
    cvt.len = static_cast<int>(bytes);
    if (cvt.needed && SDL_ConvertAudio(&cvt) < 0) {
        err = std::string("cannot convert it: ") + SDL_GetError();
        return false;
    }
    const std::size_t outBytes = cvt.needed ? static_cast<std::size_t>(cvt.len_cvt) : bytes;
    out.resize(outBytes / 2u);
    std::memcpy(out.data(), buf.data(), out.size() * 2u);
    return true;
}

inline std::shared_ptr<const Clip> decode(const std::filesystem::path& file, std::string& err) {
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec) {
        err = "no such file";
        return nullptr;
    }
    if (size == 0 || size > kMaxFileBytes) {
        err = "a sound file must be 1 byte to 16 MB";
        return nullptr;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    {
        std::ifstream f(file, std::ios::binary);
        if (!f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
            err = "cannot read it";
            return nullptr;
        }
    }
    auto clip = std::make_shared<Clip>();
    char from[96] = {};
    if (bytes.size() >= 12 && std::memcmp(bytes.data(), "RIFF", 4) == 0 &&
        std::memcmp(bytes.data() + 8, "WAVE", 4) == 0) {
        SDL_AudioSpec spec{};
        Uint8* buf = nullptr;
        Uint32 len = 0;
        SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
        if (SDL_LoadWAV_RW(rw, 1, &spec, &buf, &len) == nullptr) {
            err = std::string("not a WAV the game reads: ") + SDL_GetError();
            return nullptr;
        }
        SDL_AudioCVT cvt;
        const int built = SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq, AUDIO_S16SYS, 2, kRate);
        bool ok = built >= 0;
        std::vector<Uint8> work;
        if (ok) {
            work.resize(static_cast<std::size_t>(len) * static_cast<std::size_t>(std::max(1, cvt.len_mult)));
            std::memcpy(work.data(), buf, len);
            cvt.buf = work.data();
            cvt.len = static_cast<int>(len);
            ok = !cvt.needed || SDL_ConvertAudio(&cvt) == 0;
        }
        std::snprintf(from, sizeof from, "WAV %d Hz, %d channel(s)", spec.freq, spec.channels);
        SDL_FreeWAV(buf);
        if (!ok) {
            err = std::string("cannot convert it: ") + SDL_GetError();
            return nullptr;
        }
        const std::size_t outBytes = cvt.needed ? static_cast<std::size_t>(cvt.len_cvt) : len;
        clip->pcm.resize(outBytes / 2u);
        std::memcpy(clip->pcm.data(), work.data(), clip->pcm.size() * 2u);
    } else if (bytes.size() >= 4 && std::memcmp(bytes.data(), "OggS", 4) == 0) {
        int channels = 0, rate = 0;
        short* pcm = nullptr;
        const int frames =
            stb_vorbis_decode_memory(bytes.data(), static_cast<int>(bytes.size()), &channels, &rate, &pcm);
        if (frames <= 0 || pcm == nullptr || channels < 1 || channels > 8 || rate <= 0) {
            std::free(pcm);
            err = "not an Ogg Vorbis file the game reads";
            return nullptr;
        }
        const bool ok = toOutput(pcm, static_cast<std::size_t>(frames), channels, rate, clip->pcm, err);
        std::free(pcm);
        if (!ok)
            return nullptr;
        std::snprintf(from, sizeof from, "OGG %d Hz, %d channel(s)", rate, channels);
    } else {
        err = "not a WAV or OGG file";
        return nullptr;
    }
    if (clip->pcm.size() / 2u > kMaxFrames) {
        err = "a mod's sound may last 30 seconds at most";
        return nullptr;
    }
    clip->from = from;
    return clip;
}

// spu2's extra mix: every voice at its volume times the Master and Effects settings.
inline void mix(std::int16_t* frames, int count, const std::int32_t* gains) {
    Mixer& m = mixer();
    std::lock_guard<std::mutex> lock(m.mu);
    if (m.voices.empty())
        return;
    const double g = static_cast<double>(gains[spu2::kGainMaster]) / spu2::kGainUnity *
                     (static_cast<double>(gains[spu2::kGainEffects]) / spu2::kGainUnity);
    for (Voice& v : m.voices) {
        const std::size_t len = v.clip->pcm.size() / 2u;
        const std::int32_t q = static_cast<std::int32_t>(v.volume * g * 65536.0);
        for (int i = 0; i < count && v.pos < len; ++i) {
            for (int c = 0; c < 2; ++c) {
                const std::int32_t s = (static_cast<std::int32_t>(v.clip->pcm[2 * v.pos + c]) * q) >> 16;
                const std::int32_t o = std::clamp(frames[2 * i + c] + s, -32768, 32767);
                frames[2 * i + c] = static_cast<std::int16_t>(o);
                v.peak = std::max(v.peak, s < 0 ? -s : s);
            }
            if (++v.pos == len && v.loop)
                v.pos = 0;
        }
    }
    for (auto it = m.voices.begin(); it != m.voices.end();) {
        if (it->pos >= it->clip->pcm.size() / 2u) {
            std::fprintf(stderr, "[mod-sound] %d %s: done, %zu frames mixed, peak %d at master %.2f x effects %.2f\n",
                         it->handle, it->name.c_str(), it->pos, it->peak,
                         static_cast<double>(gains[spu2::kGainMaster]) / spu2::kGainUnity,
                         static_cast<double>(gains[spu2::kGainEffects]) / spu2::kGainUnity);
            it = m.voices.erase(it);
        } else {
            ++it;
        }
    }
}

inline int play(const std::filesystem::path& file, float volume, bool loop, std::string& err) {
    Mixer& m = mixer();
    if (!m.installed) {
        spu2::setExtraMix(&mix);
        m.installed = true;
    }
    const std::string key = file.string();
    std::shared_ptr<const Clip> clip;
    {
        std::lock_guard<std::mutex> lock(m.mu);
        const auto it = m.cache.find(key);
        if (it != m.cache.end())
            clip = it->second;
        if (m.voices.size() >= static_cast<std::size_t>(kMaxVoices)) {
            err = "at most 32 mod sounds play at once";
            return 0;
        }
    }
    if (!clip) {
        clip = decode(file, err);
        if (!clip)
            return 0;
        std::lock_guard<std::mutex> lock(m.mu);
        m.cache[key] = clip;
    }
    std::lock_guard<std::mutex> lock(m.mu);
    Voice v;
    v.handle = m.next++;
    v.clip = clip;
    v.volume = volume;
    v.loop = loop;
    v.name = file.filename().string();
    std::fprintf(stderr, "[mod-sound] %d %s: %s, %zu frames at 48 kHz stereo, volume %.2f%s\n", v.handle,
                 v.name.c_str(), clip->from.c_str(), clip->pcm.size() / 2u, volume, loop ? ", looped" : "");
    m.voices.push_back(std::move(v));
    return m.voices.back().handle;
}

inline void stop(int handle) {
    Mixer& m = mixer();
    std::lock_guard<std::mutex> lock(m.mu);
    m.voices.erase(std::remove_if(m.voices.begin(), m.voices.end(), [&](const Voice& v) { return v.handle == handle; }),
                   m.voices.end());
}

inline bool playing(int handle) {
    Mixer& m = mixer();
    std::lock_guard<std::mutex> lock(m.mu);
    return std::any_of(m.voices.begin(), m.voices.end(), [&](const Voice& v) { return v.handle == handle; });
}

}  // namespace modsound
}  // namespace kernel
