#pragma once
// Photo mode's shutter sound (PC feature, photo mode): one of
// the game's own sound effects, its sample decoded from the bank the game loaded into SPU2 RAM and fed straight to the
// audio output, as the freeze holds the SPU2 and nothing the game keys on would sound. Included from
// link/bridges/photo_mode.h, where the sound manager's types are complete.
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/sound/spu2_backend.h"
#include "../../kernel/sound/spu2_output_backend.h"

namespace manager {
namespace photo_shutter {

// A sound effect by its SeList symbol, whose record names the bank and the sequence that keys its notes.
struct Choice {
    const char* se;
    const char* what;  // the .wav name the user listens to
};
// The candidates; kShutter is the one photo mode plays.
inline constexpr Choice kCandidates[] = {
    {"SeList_decide", "menu_confirm"},
    {"SeList_cursor", "menu_cursor"},
    {"SeList_pause", "pause_open"},
    {"SeList_pause_out", "pause_close"},
};
inline constexpr int kShutter = 0;

struct Clip {
    std::vector<std::int16_t> pcm;  // 48 kHz stereo
};

namespace detail {

inline std::uint32_t rd32(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<const std::uint32_t>(a);
}

// The SeList record of `se` and the bank it plays through, as seHandlerNodeLink finds the link: its vab id, or -1.
inline std::int32_t recordVab(const char* se, std::uint32_t& record) {
    record = 0;
    const std::uint32_t cell = ::kernel::xff_import::resolveImport(se);
    if (cell == 0 || cell == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
        return -1;
    record = rd32(cell);
    if (record == 0 || !::kernel::ps2mem::isMapped(record))
        return -1;
    const SeNodeRec* const node = ::kernel::ps2mem::ps2ptr<const SeNodeRec>(record);
    const std::uint32_t off = node->emitterRef.back();
    const std::uint32_t base =
        off != 0
            ? *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const std::uint8_t*>(&node->emitterRef) - off)
            : 0u;
    if (base == 0 || base == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
        return -1;
    const ::kernel::SheetHeader* const sh = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(base);
    const std::uint32_t entry = sh->dataAdrs + node->emitterRef.index() * sh->type->recordSize;
    const std::uint32_t link = entry != 0 ? ::kernel::ps2mem::ps2ptr<const SeEmitterEntry>(entry)->voiceLink : 0u;
    if (link == 0)
        return -1;
    return static_cast<std::int32_t>(rd32(link + 4u));
}

// SPU2 ADPCM from byte address `at` to the block flagged end (at most `maxBlocks`).
inline std::vector<std::int16_t> decodeAdpcm(std::uint32_t at, int maxBlocks) {
    static const int kFilter[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    const std::uint8_t* const ram = ::kernel::spu2::state().ram;
    std::vector<std::int16_t> out;
    std::int32_t h1 = 0, h2 = 0;
    for (int b = 0; b < maxBlocks; ++b) {
        const std::uint8_t* const blk = ram + ((at + static_cast<std::uint32_t>(b) * 16u) & ::kernel::spu2::kRamMask);
        const int shift = blk[0] & 0x0F, filt = std::min(blk[0] >> 4, 4);
        for (int i = 2; i < 16; ++i)
            for (int nib = 0; nib < 2; ++nib) {
                std::int32_t s = static_cast<std::int16_t>(
                    static_cast<std::uint16_t>(((nib == 0 ? blk[i] & 0x0F : blk[i] >> 4) << 12) & 0xFFFF));
                s >>= shift;
                s += (h1 * kFilter[filt][0] + h2 * kFilter[filt][1] + 32) >> 6;
                s = std::clamp(s, -32768, 32767);
                h2 = h1;
                h1 = s;
                out.push_back(static_cast<std::int16_t>(s));
            }
        if ((blk[1] & 1) != 0)
            break;
    }
    return out;
}

}  // namespace detail

// The voices' VOL registers at key-on were 0.72 of split volume x velocity for all four candidates (measured).
inline constexpr float kLevel = 0.72f;

// The sound `c` makes, as the SPU2 would play its notes: its record's sequence (vab_get_seseq, the seq and sub of its
// flags as seHandlerNodeLink reads them) walked for its key events (status 0xA: note, velocity, one byte, then the
// delta), each note's split (SE program 0) decoded from SPU2 RAM, pitched to the note (centre note and fine tune, as
// tools/extract_se_bank.py) at 48 kHz, scaled by split volume x velocity and mixed. The deltas of the candidates are
// all 0 (a chord); a later note is mixed from the start too.
inline bool render(const Choice& c, Clip& out, std::string& why) {
    std::uint32_t record = 0;
    const std::int32_t vab = detail::recordVab(c.se, record);
    if (vab < 0 || vab >= ::kernel::SG2_MAX_VABS) {
        why = std::string(c.se) + ": no bank";
        return false;
    }
    const SeNodeRec* const node = ::kernel::ps2mem::ps2ptr<const SeNodeRec>(record);
    const std::uint8_t* q = ::kernel::vab_get_seseq(vab, static_cast<std::int32_t>(node->flags & 0x1Fu),
                                                    static_cast<std::int32_t>((node->flags >> 5) & 0x7Fu));
    const std::uint8_t* const prog = ::kernel::vab_get_seprogchunk(vab, 0);
    if (q == nullptr || prog == nullptr) {
        why = std::string(c.se) + ": no sequence or program";
        return false;
    }
    const std::uint32_t bd = static_cast<std::uint32_t>(::sg2VabTable()[vab].bd);
    std::vector<float> mix;
    std::uint8_t status = 0;
    int notes = 0;
    for (int ev = 0; ev < 32; ++ev) {
        if ((q[0] & 0x80) != 0)
            status = *q++;
        if (status == 0xFF || (status >> 4) != 0xA && (status >> 4) != 0xB)
            break;
        const std::uint8_t b0 = q[0], b1 = q[1];
        q += (status >> 4) == 0xA ? 3 : 4;
        while ((*q++ & 0x80) != 0) {
        }
        if ((status >> 4) != 0xA || b0 < prog[6] || b0 > prog[7] || b1 == 0)
            continue;
        const std::uint8_t* const split = ::kernel::vab_get_splitchunk(prog) + (b0 - prog[6]) * 16;
        const int centre = split[2], fine = static_cast<std::int8_t>(split[3]);
        const std::uint32_t ssa = static_cast<std::uint32_t>(split[4] | (split[5] << 8)) * 8u;
        // HOST CHOICE: at most 4 s of 44.1 kHz samples (5300 blocks); every candidate ends well before.
        const std::vector<std::int16_t> src = detail::decodeAdpcm(bd + ssa, 5300);
        const double rate = 44100.0 * std::exp2((b0 - centre) / 12.0 + fine / 192.0);
        const double step = rate / ::kernel::spu2::kSampleRate;
        const std::size_t n = src.empty() ? 0 : static_cast<std::size_t>((src.size() - 1) / step);
        const float gain = kLevel * static_cast<float>(split[11]) / 127.0f * static_cast<float>(b1) / 127.0f;
        if (mix.size() < n)
            mix.resize(n, 0.0f);
        for (std::size_t i = 0; i < n; ++i) {
            const double p = static_cast<double>(i) * step;
            const std::size_t k = static_cast<std::size_t>(p);
            const double f = p - static_cast<double>(k);
            mix[i] += static_cast<float>(src[k] + (src[std::min(k + 1, src.size() - 1)] - src[k]) * f) * gain;
        }
        ++notes;
        SDL_Log(
            "[photo-shutter] %s (%s): vab %d bd 0x%06x note %d velocity %d: centre %d fine %d ssa 0x%06x vol %d, %zu "
            "samples at %.0f Hz",
            c.se, c.what, static_cast<int>(vab), bd, b0, b1, centre, fine, ssa, split[11], src.size(), rate);
    }
    out.pcm.assign(mix.size() * 2, 0);
    for (std::size_t i = 0; i < mix.size(); ++i)
        out.pcm[2 * i] = out.pcm[2 * i + 1] =
            static_cast<std::int16_t>(std::lround(std::clamp(mix[i], -32768.0f, 32767.0f)));
    if (notes == 0)
        why = std::string(c.se) + ": no note in its sequence";
    return notes > 0 && !mix.empty();
}

struct Player {
    Clip clip;
    std::vector<std::int16_t> out;  // the clip at this play's volume
    bool rendered = false, on = false;
    std::size_t pos = 0;
    std::uint64_t last = 0;
};
inline Player& player() {
    static Player p;
    return p;
}

// Save Photo: the shutter starts from its beginning, at the volume settings of now.
inline void play() {
    Player& p = player();
    if (!p.rendered) {
        std::string why;
        p.rendered = render(kCandidates[kShutter], p.clip, why);
        if (!p.rendered) {
            SDL_Log("[photo-shutter] no shutter sound: %s", why.c_str());
            return;
        }
    }
    std::int32_t gains[::kernel::spu2::kGains];
    ::kernel::spu2::readVolumeGains(gains);
    const float g = static_cast<float>(gains[::kernel::spu2::kGainMaster]) / ::kernel::spu2::kGainUnity *
                    static_cast<float>(gains[::kernel::spu2::kGainEffects]) / ::kernel::spu2::kGainUnity;
    p.out.resize(p.clip.pcm.size());
    for (std::size_t i = 0; i < p.out.size(); ++i)
        p.out[i] = static_cast<std::int16_t>(std::lround(p.clip.pcm[i] * g));
    p.on = true;
    p.pos = 0;
    p.last = SDL_GetPerformanceCounter();
}

// Once a display frame: while the SPU2 is held, the next frames of the shutter to the output, keeping the device's
// queue near kFill (inside spu2_output_backend.h's latency cap); another sink takes them at the wall clock's pace.
// The game's sound running again ends it.
inline void pump() {
    Player& p = player();
    if (!p.on)
        return;
    ::kernel::spu2::State& s = ::kernel::spu2::state();
    const std::size_t total = p.out.size() / 2;
    if (!s.hold || p.pos >= total || s.sink == nullptr) {
        p.on = false;
        return;
    }
    constexpr std::uint32_t kFill = 6000;
    const std::uint64_t now = SDL_GetPerformanceCounter();
    std::size_t n = 0;
    if (s.sink == &::kernel::spu2::outputPush) {
        const ::kernel::spu2::OutputRing& r = ::kernel::spu2::outputRing();
        const std::uint32_t fill = r.head.load() - r.tail.load();
        n = fill < kFill ? kFill - fill : 0;
    } else {
        n = p.pos == 0 ? kFill
                       : static_cast<std::size_t>((now - p.last) * ::kernel::spu2::kSampleRate /
                                                  SDL_GetPerformanceFrequency());
    }
    n = std::min(n, total - p.pos);
    if (n == 0)
        return;
    p.last = now;
    s.sink(p.out.data() + 2 * p.pos, static_cast<int>(n), s.sinkUser);
    p.pos += n;
    if (p.pos >= total)
        SDL_Log("[photo-shutter] played %zu frames", total);
}

#if AOM_DEBUG_TOOLS
// Test only. AOM_PHOTO_SE_SURVEY=<display frame>: from that frame, every 120 frames, the next candidate played the
// game's way (sePlaySystemSound) with its record, bank and sequence logged. AOM_PHOTO_SE_WAV=<prefix>: each candidate
// as render() makes it, written as <prefix><what>.wav (48 kHz stereo, before the volume settings).
inline void surveyTick() {
    static long start = -2, frame = 0;
    if (start == -2) {
        const char* e = std::getenv("AOM_PHOTO_SE_SURVEY");
        start = e != nullptr ? std::atol(e) : -1;
    }
    if (start < 0)
        return;
    const long f = frame++ - start;
    constexpr int kN = static_cast<int>(sizeof kCandidates / sizeof kCandidates[0]);
    if (f < 0 || f % 120 != 0 || f / 120 >= kN)
        return;
    const Choice& c = kCandidates[f / 120];
    std::uint32_t record = 0;
    const std::int32_t vab = detail::recordVab(c.se, record);
    if (vab < 0) {
        SDL_Log("[photo-se-survey] %s: no record or bank", c.se);
        return;
    }
    const SeNodeRec* const node = ::kernel::ps2mem::ps2ptr<const SeNodeRec>(record);
    const int seq = static_cast<int>(node->flags & 0x1Fu), sub = static_cast<int>((node->flags >> 5) & 0x7Fu);
    char bytes[3 * 48 + 1] = {};
    if (const std::uint8_t* q = ::kernel::vab_get_seseq(vab, seq, sub))
        for (int i = 0; i < 48; ++i)
            std::snprintf(bytes + 3 * i, 4, "%02x ", q[i]);
    SDL_Log("[photo-se-survey] %s: record 0x%08x vab %d bd 0x%06x seq %d sub %d volume %.3f: %s", c.se, record,
            static_cast<int>(vab), static_cast<unsigned>(::sg2VabTable()[vab].bd), seq, sub,
            static_cast<double>(node->volume), bytes);
    ::manager::sePlaySystemSound(static_cast<std::int32_t>(record));
    if (const char* prefix = std::getenv("AOM_PHOTO_SE_WAV")) {
        Clip clip;
        std::string why;
        if (!render(c, clip, why)) {
            SDL_Log("[photo-se-survey] %s: %s", c.se, why.c_str());
            return;
        }
        const std::string path = std::string(prefix) + c.what + ".wav";
        if (std::FILE* w = std::fopen(path.c_str(), "wb")) {
            const std::uint32_t data = static_cast<std::uint32_t>(clip.pcm.size() * 2);
            const std::uint32_t rate = ::kernel::spu2::kSampleRate, bps = rate * 4;
            const std::uint16_t fmt[] = {1, 2};
            const std::uint16_t align[] = {4, 16};
            const std::uint32_t sizes[] = {36 + data, 16};
            std::fwrite("RIFF", 1, 4, w);
            std::fwrite(&sizes[0], 4, 1, w);
            std::fwrite("WAVEfmt ", 1, 8, w);
            std::fwrite(&sizes[1], 4, 1, w);
            std::fwrite(fmt, 2, 2, w);
            std::fwrite(&rate, 4, 1, w);
            std::fwrite(&bps, 4, 1, w);
            std::fwrite(align, 2, 2, w);
            std::fwrite("data", 1, 4, w);
            std::fwrite(&data, 4, 1, w);
            std::fwrite(clip.pcm.data(), 2, clip.pcm.size(), w);
            std::fclose(w);
            SDL_Log("[photo-se-survey] wrote %s", path.c_str());
        }
    }
}
#else
inline void surveyTick() {}
#endif

}  // namespace photo_shutter
}  // namespace manager
