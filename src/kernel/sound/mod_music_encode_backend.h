#pragma once
// Mods' music files: a WAV, OGG or MP3 from a mod's music/ folder,
// encoded once into the stream the game's disc tracks are: 2048-byte sectors, each the two channels' 1024 bytes of PS2
// ADPCM one after the other, behind a 120-byte 'EXST' header (+4 0x00020000 two channels, +8 the rate in Hz, +0xC loop,
// +0x10 the loop's first sector, +0x14 the sector count, +0x18/+0x38 each track's left and right base volume). The
// stream reader (adpcmQueueSectorReads and the SG2IOPM1 refill) plays it as it plays a disc track. A loop runs between
// sector boundaries, as the disc's do: the loop's body is resampled to whole sectors and the header's rate set so it
// lasts as long as it did, the way the disc's own rates (21893 to 22049 Hz) are near 22050 Hz.
#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY
#define DR_MP3_NO_STDIO
#include "dr_mp3.h"
#undef DR_MP3_NO_STDIO

namespace kernel {
namespace modmusic {

constexpr int kSector = 2048;
constexpr int kChannels = 2;
constexpr int kChanBytes = kSector / kChannels;                 // one channel's share of a sector
constexpr int kBlockSamples = 28;                               // a 16-byte ADPCM block
constexpr int kSectorFrames = kChanBytes / 16 * kBlockSamples;  // 1792 frames a sector
constexpr int kRate = 22050;                                    // the disc's tracks
constexpr int kBaseVolume = 16383;  // a track's base volume at full (the disc's are 7740..16511)
constexpr double kMinLoopSeconds = 1.0;
constexpr double kMaxSeconds = 600.0;
constexpr std::uintmax_t kMaxFileBytes = 96u << 20;

// What a mod asks of a file: the loop, when it does not take the file's own.
struct LoopRequest {
    bool set = false;  // false: the file's loop tags, else the whole file
    bool loop = true;
    double start = 0;  // seconds
    double end = -1;   // seconds, < 0: the file's end
};

struct Stream {
    std::vector<std::uint8_t> header;  // 120 bytes
    std::vector<std::uint8_t> data;    // sectors * 2048
    int sectors = 0;
    int loopSector = 0;
    bool loop = false;
    int rate = kRate;
    double seconds = 0, loopStart = 0, loopEnd = 0;  // of the source
    double snrDb = 0;
    std::string from;
};

// ------------------------------------------------ PS2 ADPCM

constexpr int kFilter[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

struct Channel {
    std::int32_t s1 = 0, s2 = 0;  // the decoder's last two samples
};

// One block of 28 samples into 16 bytes; `fresh` takes filter 0 only, which needs no history (a loop's first block).
inline void encodeBlock(const std::int16_t* x, Channel& ch, bool fresh, std::uint8_t out[16], double& errSum) {
    int bestF = 0, bestShift = 12;
    double bestErr = -1;
    std::uint8_t bestNib[kBlockSamples] = {};
    std::int32_t bestS1 = 0, bestS2 = 0;
    for (int f = 0; f < (fresh ? 1 : 5); ++f) {
        // the step the block needs, from the prediction on the source itself
        std::int32_t p1 = ch.s1, p2 = ch.s2, maxR = 0;
        for (int i = 0; i < kBlockSamples; ++i) {
            const std::int32_t pred = (p1 * kFilter[f][0] + p2 * kFilter[f][1] + 32) >> 6;
            maxR = std::max(maxR, std::abs(static_cast<std::int32_t>(x[i]) - pred));
            p2 = p1;
            p1 = x[i];
        }
        int e = 0;
        while (e < 12 && (7 << e) < maxR)
            ++e;
        for (int ee = std::max(0, e - 1); ee <= std::min(12, e + 1); ++ee) {
            const int shift = 12 - ee;
            std::int32_t s1 = ch.s1, s2 = ch.s2;
            double err = 0;
            std::uint8_t nib[kBlockSamples];
            for (int i = 0; i < kBlockSamples; ++i) {
                const std::int32_t pred = (s1 * kFilter[f][0] + s2 * kFilter[f][1] + 32) >> 6;
                const std::int32_t r = static_cast<std::int32_t>(x[i]) - pred;
                const double step = static_cast<double>(1 << ee);
                int q = static_cast<int>(std::llround(r / step));
                q = std::clamp(q, -8, 7);
                const std::int32_t t = static_cast<std::int32_t>(static_cast<std::int16_t>(q << 12)) >> shift;
                const std::int32_t s = std::clamp(t + pred, -0x8000, 0x7FFF);
                const double d = static_cast<double>(s - x[i]);
                err += d * d;
                nib[i] = static_cast<std::uint8_t>(q & 0xF);
                s2 = s1;
                s1 = s;
            }
            if (bestErr < 0 || err < bestErr) {
                bestErr = err;
                bestF = f;
                bestShift = shift;
                std::memcpy(bestNib, nib, sizeof nib);
                bestS1 = s1;
                bestS2 = s2;
            }
        }
    }
    out[0] = static_cast<std::uint8_t>((bestF << 4) | bestShift);
    out[1] = 0;  // the stream's loop flags are the IOP refill's (sg2iopStreamRefill)
    for (int i = 0; i < 14; ++i)
        out[2 + i] = static_cast<std::uint8_t>(bestNib[2 * i] | (bestNib[2 * i + 1] << 4));
    ch.s1 = bestS1;
    ch.s2 = bestS2;
    errSum += bestErr;
}

// ------------------------------------------------ reading a file

inline std::uint32_t le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

// A WAV's first 'smpl' loop, in frames: false when it has none.
inline bool wavLoop(const std::vector<std::uint8_t>& b, std::int64_t& start, std::int64_t& end) {
    std::size_t at = 12;
    while (at + 8 <= b.size()) {
        const std::uint32_t size = le32(&b[at + 4]);
        if (std::memcmp(&b[at], "smpl", 4) == 0 && at + 8 + 36 <= b.size()) {
            const std::uint8_t* c = &b[at + 8];
            if (le32(c + 28) >= 1 && at + 8 + 36 + 24 <= b.size()) {
                start = le32(c + 36 + 8);
                end = static_cast<std::int64_t>(le32(c + 36 + 12)) + 1;  // the smpl end frame is played
                return end > start;
            }
            return false;
        }
        at += 8 + size + (size & 1u);
    }
    return false;
}

inline bool tagValue(const char* comment, const char* key, std::int64_t& v) {
    const std::size_t n = std::strlen(key);
    for (std::size_t i = 0; i < n; ++i)
        if (comment[i] == '\0' || std::toupper(static_cast<unsigned char>(comment[i])) != key[i])
            return false;
    if (comment[n] != '=')
        return false;
    char* endp = nullptr;
    const long long x = std::strtoll(comment + n + 1, &endp, 10);
    if (endp == comment + n + 1 || x < 0)
        return false;
    v = x;
    return true;
}

// Interleaved stereo s16 at `outRate`, from any SDL format at its own rate and channels.
inline bool convert(SDL_AudioFormat fmt, int channels, int rate, const void* pcm, std::size_t bytes, int outRate,
                    std::vector<std::int16_t>& out, std::string& err) {
    SDL_AudioStream* s = SDL_NewAudioStream(fmt, static_cast<Uint8>(channels), rate, AUDIO_S16SYS, kChannels, outRate);
    if (s == nullptr) {
        err = std::string("cannot convert it: ") + SDL_GetError();
        return false;
    }
    const std::uint8_t* p = static_cast<const std::uint8_t*>(pcm);
    constexpr std::size_t kChunk = 1u << 20;
    bool ok = true;
    for (std::size_t at = 0; ok && at < bytes; at += kChunk)
        ok = SDL_AudioStreamPut(s, p + at, static_cast<int>(std::min(kChunk, bytes - at))) == 0;
    ok = ok && SDL_AudioStreamFlush(s) == 0;
    out.clear();
    if (ok) {
        const int avail = SDL_AudioStreamAvailable(s);
        out.resize(static_cast<std::size_t>(avail) / sizeof(std::int16_t));
        ok = SDL_AudioStreamGet(s, out.data(), avail) == avail;
    }
    if (!ok)
        err = std::string("cannot convert it: ") + SDL_GetError();
    SDL_FreeAudioStream(s);
    return ok;
}

// An MP3 by its first bytes (an ID3v2 tag or a frame sync), else by its name.
inline bool isMp3(const std::filesystem::path& file, const std::vector<std::uint8_t>& b) {
    if (b.size() >= 3 && std::memcmp(b.data(), "ID3", 3) == 0)
        return true;
    if (b.size() >= 2 && b[0] == 0xFF && (b[1] & 0xE0) == 0xE0)
        return true;
    std::string ext = file.extension().string();
    for (char& ch : ext)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return ext == ".mp3";
}

// The source as stereo s16 at `outRate`, its length, and its loop tags (in seconds; loopEnd < 0 when it has none).
struct Source {
    SDL_AudioFormat fmt = AUDIO_S16SYS;
    int channels = 0, rate = 0;
    std::vector<std::uint8_t> pcm;  // as decoded
    double seconds = 0;
    double loopStart = 0, loopEnd = -1;
    std::string from;
};

inline bool readSource(const std::filesystem::path& file, Source& src, std::string& err) {
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec) {
        err = "no such file";
        return false;
    }
    if (size == 0 || size > kMaxFileBytes) {
        err = "a music file must be 1 byte to 96 MB";
        return false;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    {
        std::ifstream f(file, std::ios::binary);
        if (!f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
            err = "cannot read it";
            return false;
        }
    }
    char from[96] = {};
    std::int64_t ls = -1, le = -1;
    if (bytes.size() >= 12 && std::memcmp(bytes.data(), "RIFF", 4) == 0 &&
        std::memcmp(bytes.data() + 8, "WAVE", 4) == 0) {
        SDL_AudioSpec spec{};
        Uint8* buf = nullptr;
        Uint32 len = 0;
        SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
        if (SDL_LoadWAV_RW(rw, 1, &spec, &buf, &len) == nullptr) {
            err = std::string("not a WAV the game reads: ") + SDL_GetError();
            return false;
        }
        src.fmt = spec.format;
        src.channels = spec.channels;
        src.rate = spec.freq;
        src.pcm.assign(buf, buf + len);
        SDL_FreeWAV(buf);
        std::snprintf(from, sizeof from, "WAV %d Hz, %d channel(s)", spec.freq, spec.channels);
        wavLoop(bytes, ls, le);
    } else if (bytes.size() >= 4 && std::memcmp(bytes.data(), "OggS", 4) == 0) {
        int e = 0;
        stb_vorbis* v = stb_vorbis_open_memory(bytes.data(), static_cast<int>(bytes.size()), &e, nullptr);
        if (v == nullptr) {
            err = "not an Ogg Vorbis file the game reads";
            return false;
        }
        const stb_vorbis_info info = stb_vorbis_get_info(v);
        if (info.channels < 1 || info.channels > 8 || info.sample_rate <= 0) {
            stb_vorbis_close(v);
            err = "not an Ogg Vorbis file the game reads";
            return false;
        }
        const stb_vorbis_comment c = stb_vorbis_get_comment(v);
        std::int64_t loopLen = -1;
        for (int i = 0; i < c.comment_list_length; ++i) {
            tagValue(c.comment_list[i], "LOOPSTART", ls);
            tagValue(c.comment_list[i], "LOOPLENGTH", loopLen);
            tagValue(c.comment_list[i], "LOOPEND", le);
        }
        if (ls >= 0 && loopLen > 0)
            le = ls + loopLen;
        src.fmt = AUDIO_S16SYS;
        src.channels = info.channels;
        src.rate = static_cast<int>(info.sample_rate);
        std::vector<short> chunk(static_cast<std::size_t>(4096 * info.channels));
        const double maxFrames = kMaxSeconds * info.sample_rate + 1;
        for (;;) {
            const int n = stb_vorbis_get_samples_short_interleaved(v, info.channels, chunk.data(),
                                                                   static_cast<int>(chunk.size()));
            if (n <= 0)
                break;
            const auto* p = reinterpret_cast<const std::uint8_t*>(chunk.data());
            src.pcm.insert(src.pcm.end(), p, p + static_cast<std::size_t>(n) * info.channels * 2u);
            if (static_cast<double>(src.pcm.size()) / (2.0 * info.channels) > maxFrames)
                break;
        }
        stb_vorbis_close(v);
        std::snprintf(from, sizeof from, "OGG %d Hz, %d channel(s)", src.rate, src.channels);
    } else if (isMp3(file, bytes)) {
        // MP3 has no standard loop tag: its loop is music.define's, else the whole file. The decoder's state (tens of
        // KB) is on the heap, not on the calling fiber's stack.
        auto mp3 = std::make_unique<drmp3>();
        if (!drmp3_init_memory(mp3.get(), bytes.data(), bytes.size(), nullptr)) {
            err = "not an MP3 file the game reads";
            return false;
        }
        const int channels = static_cast<int>(mp3->channels);
        const int rate = static_cast<int>(mp3->sampleRate);
        if (channels < 1 || channels > 2 || rate <= 0) {
            drmp3_uninit(mp3.get());
            err = "not an MP3 file the game reads";
            return false;
        }
        src.fmt = AUDIO_S16SYS;
        src.channels = channels;
        src.rate = rate;
        constexpr drmp3_uint64 kChunkFrames = 4096;
        std::vector<drmp3_int16> chunk(static_cast<std::size_t>(kChunkFrames) * static_cast<std::size_t>(channels));
        const double maxFrames = kMaxSeconds * rate + 1;
        for (;;) {
            const drmp3_uint64 n = drmp3_read_pcm_frames_s16(mp3.get(), kChunkFrames, chunk.data());
            if (n == 0)
                break;
            const auto* p = reinterpret_cast<const std::uint8_t*>(chunk.data());
            src.pcm.insert(src.pcm.end(), p, p + static_cast<std::size_t>(n) * static_cast<std::size_t>(channels) * 2u);
            if (static_cast<double>(src.pcm.size()) / (2.0 * channels) > maxFrames)
                break;
        }
        drmp3_uninit(mp3.get());
        std::snprintf(from, sizeof from, "MP3 %d Hz, %d channel(s)", rate, channels);
    } else {
        err = "not a WAV, OGG or MP3 file";
        return false;
    }
    const int frameBytes = SDL_AUDIO_BITSIZE(src.fmt) / 8 * src.channels;
    if (frameBytes <= 0 || src.rate <= 0 || src.pcm.empty()) {
        err = "it holds no sound";
        return false;
    }
    src.seconds = static_cast<double>(src.pcm.size() / static_cast<std::size_t>(frameBytes)) / src.rate;
    if (src.seconds > kMaxSeconds) {
        err = "a music file may last 10 minutes at most";
        return false;
    }
    if (ls >= 0 && le > ls) {
        src.loopStart = static_cast<double>(ls) / src.rate;
        src.loopEnd = std::min(static_cast<double>(le) / src.rate, src.seconds);
    }
    src.from = from;
    return true;
}

// ------------------------------------------------ the stream

// Frames [from, from + count) of a stereo buffer stretched to `outCount` frames (Catmull-Rom); `wrap` reads past the
// end from the start again (a loop's body, so its end runs into its start).
inline void stretch(const std::vector<std::int16_t>& in, std::size_t from, std::size_t count, std::size_t outCount,
                    bool wrap, std::vector<std::int16_t>& out) {
    auto at = [&](std::int64_t i, int c) -> double {
        if (wrap)
            i = ((i % static_cast<std::int64_t>(count)) + static_cast<std::int64_t>(count)) %
                static_cast<std::int64_t>(count);
        else
            i = std::clamp<std::int64_t>(i, 0, static_cast<std::int64_t>(count) - 1);
        return in[2 * (from + static_cast<std::size_t>(i)) + static_cast<std::size_t>(c)];
    };
    const double ratio = static_cast<double>(count) / static_cast<double>(outCount);
    for (std::size_t j = 0; j < outCount; ++j) {
        const double pos = static_cast<double>(j) * ratio;
        const std::int64_t i = static_cast<std::int64_t>(std::floor(pos));
        const double t = pos - static_cast<double>(i);
        for (int c = 0; c < 2; ++c) {
            const double p0 = at(i - 1, c), p1 = at(i, c), p2 = at(i + 1, c), p3 = at(i + 2, c);
            const double v =
                p1 + 0.5 * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
            out.push_back(static_cast<std::int16_t>(std::clamp(std::llround(v), -32768LL, 32767LL)));
        }
    }
}

inline void putLe32(std::uint8_t* p, std::int32_t v) {
    const std::uint32_t u = static_cast<std::uint32_t>(v);
    p[0] = static_cast<std::uint8_t>(u);
    p[1] = static_cast<std::uint8_t>(u >> 8);
    p[2] = static_cast<std::uint8_t>(u >> 16);
    p[3] = static_cast<std::uint8_t>(u >> 24);
}

inline bool encode(const std::filesystem::path& file, const LoopRequest& req, Stream& st, std::string& err) {
    Source src;
    if (!readSource(file, src, err))
        return false;
    bool loop = true;
    double ls = 0, le = src.seconds;
    if (req.set) {
        loop = req.loop;
        ls = req.start;
        le = req.end < 0 ? src.seconds : req.end;
    } else if (src.loopEnd > 0) {
        ls = src.loopStart;
        le = src.loopEnd;
    }
    if (loop && (ls < 0 || le > src.seconds + 1e-6 || le - ls < kMinLoopSeconds)) {
        char b[160];
        std::snprintf(b, sizeof b, "its loop (%.3f s to %.3f s of %.3f s) must lie inside it and last 1 second or more",
                      ls, le, src.seconds);
        err = b;
        return false;
    }
    // the loop's body as whole sectors, played at the rate that keeps its length
    int rate = kRate;
    std::size_t bodySectors = 0;
    if (loop) {
        bodySectors = static_cast<std::size_t>(std::max(1LL, std::llround((le - ls) * kRate / kSectorFrames)));
        rate = static_cast<int>(std::llround(static_cast<double>(bodySectors) * kSectorFrames / (le - ls)));
    }
    // SDL's stream holds back its resampler's last ~46 ms even after a flush: a quarter second of silence after the
    // sound, and the result cut to the source's own length, so the loop's end is the file's
    const int frameBytes = SDL_AUDIO_BITSIZE(src.fmt) / 8 * src.channels;
    src.pcm.resize(src.pcm.size() + static_cast<std::size_t>(src.rate / 4) * static_cast<std::size_t>(frameBytes),
                   src.fmt == AUDIO_U8 ? 0x80 : 0);
    std::vector<std::int16_t> pcm;
    if (!convert(src.fmt, src.channels, src.rate, src.pcm.data(), src.pcm.size(), rate, pcm, err))
        return false;
    src.pcm.clear();
    src.pcm.shrink_to_fit();
    pcm.resize(2u * static_cast<std::size_t>(std::llround(src.seconds * rate)), 0);
    const std::size_t frames = pcm.size() / 2u;
    std::vector<std::int16_t> lay;  // the stream's frames, stereo
    std::size_t loopFrame = 0;
    if (loop) {
        const std::size_t a = std::min(frames, static_cast<std::size_t>(std::llround(ls * rate)));
        const std::size_t b = std::min(frames, static_cast<std::size_t>(std::llround(le * rate)));
        if (b <= a + 1) {
            err = "its loop holds no sound";
            return false;
        }
        // the intro ends on a sector boundary: silence before it
        const std::size_t introSectors = (a + kSectorFrames - 1) / kSectorFrames;
        loopFrame = introSectors * kSectorFrames;
        lay.assign(2u * (loopFrame - a), 0);
        lay.insert(lay.end(), pcm.begin(), pcm.begin() + static_cast<std::ptrdiff_t>(2u * a));
        stretch(pcm, a, b - a, bodySectors * kSectorFrames, true, lay);
    } else {
        lay = std::move(pcm);
        const std::size_t padded = (frames + kSectorFrames - 1) / kSectorFrames * kSectorFrames;
        lay.resize(2u * std::max<std::size_t>(padded, kSectorFrames), 0);
    }
    const std::size_t total = lay.size() / 2u;
    st.sectors = static_cast<int>(total / kSectorFrames);
    st.loopSector = static_cast<int>(loopFrame / kSectorFrames);
    st.loop = loop;
    st.rate = rate;
    st.seconds = src.seconds;
    st.loopStart = loop ? ls : 0;
    st.loopEnd = loop ? le : src.seconds;
    st.data.assign(static_cast<std::size_t>(st.sectors) * kSector, 0);
    double errSum = 0, sigSum = 0;
    std::int16_t block[kBlockSamples];
    for (int c = 0; c < kChannels; ++c) {
        Channel ch;
        for (int sec = 0; sec < st.sectors; ++sec) {
            for (int k = 0; k < kChanBytes / 16; ++k) {
                const std::size_t f0 =
                    static_cast<std::size_t>(sec) * kSectorFrames + static_cast<std::size_t>(k) * kBlockSamples;
                for (int i = 0; i < kBlockSamples; ++i) {
                    block[i] = lay[2u * (f0 + static_cast<std::size_t>(i)) + static_cast<std::size_t>(c)];
                    sigSum += static_cast<double>(block[i]) * block[i];
                }
                const bool fresh = loop && sec == st.loopSector && k == 0;
                encodeBlock(block, ch, fresh,
                            &st.data[static_cast<std::size_t>(sec) * kSector +
                                     static_cast<std::size_t>(c) * kChanBytes + static_cast<std::size_t>(k) * 16u],
                            errSum);
            }
        }
    }
    st.snrDb = errSum > 0 ? 10.0 * std::log10(std::max(sigSum, 1.0) / errSum) : 99.0;
    st.header.assign(120, 0);
    std::memcpy(st.header.data(), "EXST", 4);
    putLe32(&st.header[0x04], 0x00020000);
    putLe32(&st.header[0x08], rate);
    putLe32(&st.header[0x0C], loop ? 1 : 0);
    putLe32(&st.header[0x10], st.loopSector);
    putLe32(&st.header[0x14], st.sectors);
    putLe32(&st.header[0x18 + 0 * 4], kBaseVolume);  // track 0 (the left channel's voice): left
    putLe32(&st.header[0x38 + 1 * 4], kBaseVolume);  // track 1 (the right channel's voice): right
    st.from = src.from;
    return true;
}

}  // namespace modmusic
}  // namespace kernel
