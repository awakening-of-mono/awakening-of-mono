// Offline renderer: pushes disc data through the SPU2 host mixer (src/kernel/sound/spu2_backend.h)
// via the same libsd calls a driver makes, and writes 48 kHz stereo WAVs.
//
//   render_spu2_wav <NICO.DAT> <out_prefix> [bgm .sts name] [SE bank base name] [bgm seconds]
//                   [effect mode 0-9 [depth [delay [feedback]]]]
//   defaults: sound/test_adpcm/M01.sts  sound/se/com_sys  60, no effect
// Writes <out_prefix>_bgm.wav, <out_prefix>_se.wav and <out_prefix>_pcm.wav (a 1 kHz tone through the
// auto-DMA input). With an effect mode, BGM and SE run through core 0's reverb set as SG2IOPM1 sets it
// (effect enable, sceSdSetEffectAttr with mode | 0x100), and an impulse through every mode is written
// to <out_prefix>_ir<mode>.wav with a peak-decay table. Exit 0 ok, 1 PCM self-check failed, 2 data
// not found, 3 I/O error.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#ifndef _WIN32
#define _fseeki64 fseeko
#endif
#include <vector>
#include "../src/kernel/sound/spu2_backend.h"
#define SDL_MAIN_HANDLED
#include "../src/kernel/sound/spu2_output_backend.h"

namespace {

using namespace kernel;
using namespace kernel::spu2::sd;
namespace spu2 = kernel::spu2;

std::uint32_t rd32(const std::uint8_t* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (std::uint32_t(p[3]) << 24);
}

bool readAt(FILE* f, std::uint64_t off, void* dst, std::size_t n) {
    if (_fseeki64(f, static_cast<long long>(off), SEEK_SET) != 0)
        return false;
    return std::fread(dst, 1, n, f) == n;
}

// The (lsn, size) table of ADPCM stream files, after the file entries of the NICO index header.
std::vector<std::pair<std::uint32_t, std::uint32_t>> streamTable(const std::vector<std::uint8_t>& h) {
    std::size_t o = 16;
    auto u = [&]() {
        const std::uint32_t v = rd32(&h[o]);
        o += 4;
        return v;
    };
    const std::uint32_t defc = u(), nb = u();
    o += nb;
    for (std::uint32_t i = 0; i < defc; ++i) {
        const std::uint32_t e1 = u();
        o += e1 * 2;
        const std::uint32_t e3 = u(), e4 = u();
        o += 8 * (e3 + e4);
    }
    const std::uint32_t fc = u();
    for (std::uint32_t i = 0; i < fc; ++i) {
        const std::uint32_t bs = u();
        o += bs;
        const std::uint32_t e1 = u(), e2 = u(), e3 = u();
        o += 16 * (e1 + e2 + e3);
        o += 12 * u();
    }
    std::vector<std::pair<std::uint32_t, std::uint32_t>> t(u());
    for (auto& e : t) {
        e.first = u();
        e.second = u();
    }
    return t;
}

// A `{u32 nameLen, u32 size, name, data}` record anywhere in NICO.DAT.
bool findRecord(FILE* f, const std::string& name, std::vector<std::uint8_t>& out) {
    const std::string key = name + std::string(1, '\0');
    const std::size_t kChunk = 64u << 20, kOverlap = 4096;
    std::vector<std::uint8_t> buf(kChunk + kOverlap);
    std::uint64_t base = 0;
    for (;;) {
        if (_fseeki64(f, static_cast<long long>(base), SEEK_SET) != 0)
            return false;
        const std::size_t n = std::fread(buf.data(), 1, buf.size(), f);
        if (n < key.size() + 8)
            return false;
        auto it = buf.begin() + 8;
        const auto end = buf.begin() + static_cast<std::ptrdiff_t>(n);
        while ((it = std::search(it, end, key.begin(), key.end())) != end) {
            const std::size_t at = static_cast<std::size_t>(it - buf.begin());
            const std::uint32_t nl = rd32(&buf[at - 8]), sz = rd32(&buf[at - 4]);
            if (nl == key.size() && sz > 0 && sz < (64u << 20)) {
                out.resize(sz);
                return readAt(f, base + at + nl, out.data(), sz);
            }
            ++it;
        }
        if (n < buf.size())
            return false;
        base += kChunk;
    }
}

bool writeWav(const std::string& path, const std::vector<std::int16_t>& pcm) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f)
        return false;
    const std::uint32_t data = static_cast<std::uint32_t>(pcm.size() * 2), rate = spu2::kSampleRate;
    auto w32 = [&](std::uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto w16 = [&](std::uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f);
    w32(36 + data);
    std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16);
    w16(1);
    w16(2);
    w32(rate);
    w32(rate * 4);
    w16(4);
    w16(16);
    std::fwrite("data", 1, 4, f);
    w32(data);
    std::fwrite(pcm.data(), 2, pcm.size(), f);
    return std::fclose(f) == 0;
}

std::vector<std::uint8_t> g_iop(2u << 20);

std::uint8_t* iopBytes(std::uintptr_t addr, std::uint32_t bytes) {
    return addr <= g_iop.size() && bytes <= g_iop.size() - addr ? g_iop.data() + addr : nullptr;
}

std::uint8_t* iopAddr(std::uint32_t addr) {
    return reinterpret_cast<std::uint8_t*>(std::uintptr_t{addr});
}

void renderFields(std::vector<std::int16_t>& pcm, int fields, const std::function<void()>& perField) {
    std::int16_t frame[2 * 1024];
    for (int i = 0; i < fields; ++i) {
        const int n = spu2::advanceField(frame);
        pcm.insert(pcm.end(), frame, frame + 2 * n);
        if (perField)
            perField();
    }
}

struct Effect {
    int mode = -1;
    short depth = 0x3FFF;
    int delay = 0x7F, feedback = 0x40;
} g_effect;

void mixerDefaults() {
    sceSdInit(0);
    for (int c = 0; c < 2; ++c) {
        sceSdSetParam(P_MVOLL | c, 0x3FFF);
        sceSdSetParam(P_MVOLR | c, 0x3FFF);
    }
    if (g_effect.mode < 0)
        return;
    for (int c = 0; c < 2; ++c)
        sceSdSetCoreAttr(CORE_EFFECT_ENABLE | c, 1);
    sceSdEffectAttr attr{0, g_effect.mode | 0x100, g_effect.depth, g_effect.depth, g_effect.delay, g_effect.feedback};
    const int rc = sceSdSetEffectAttr(0, &attr);
    std::printf("effect: core 0 mode %d depth 0x%X delay %d feedback %d, ESA 0x%X EEA 0x%X, rc %d\n", g_effect.mode,
                g_effect.depth, g_effect.delay, g_effect.feedback, sceSdGetAddr(A_ESA | 0), sceSdGetAddr(A_EEA | 0),
                rc);
}

// Two SPU2 ring halves per channel, refilled by voice transfer as NAX leaves each half, with the
// flag bytes and ADSR of SG2IOPM1's stream engine.
int renderBgm(FILE* f, const std::vector<std::uint8_t>& head, const std::string& name, int seconds,
              std::vector<std::int16_t>& pcm) {
    const std::string key = name + std::string(1, '\0') + "EXST";
    auto it = std::search(head.begin(), head.end(), key.begin(), key.end());
    if (it == head.end())
        return 2;
    const std::size_t at = static_cast<std::size_t>(it - head.begin());
    const std::uint8_t* sts = &head[at + name.size() + 1];
    const std::uint32_t index = rd32(&head[at - 16]);
    const int nch = static_cast<std::int16_t>(sts[6] | (sts[7] << 8));
    const std::uint32_t rateHz = rd32(sts + 8), totalSectors = rd32(sts + 0x14);
    const auto table = streamTable(head);
    if (index >= table.size() || nch < 1 || nch > 2)
        return 2;
    const std::uint64_t fileOff = std::uint64_t(table[index].first) * 2048u;
    const std::uint32_t chBytes = 2048u / static_cast<std::uint32_t>(nch);
    std::printf("bgm %s: stream %u lsn %u size %u, %d ch, %u Hz, %u sectors\n", name.c_str(), index, table[index].first,
                table[index].second, nch, rateHz, totalSectors);

    mixerDefaults();
    constexpr std::uint32_t kHalf = 0x1000u, kRing0 = 0x10000u;
    const std::uint32_t sectorsPerHalf = kHalf / chBytes;
    std::uint32_t nextSector = 0;
    std::vector<std::uint8_t> sector(2048);
    auto fill = [&](int half) {
        for (int ch = 0; ch < nch; ++ch) {
            std::uint8_t* stage = g_iop.data() + 0x1000u * static_cast<std::uint32_t>(ch);
            for (std::uint32_t s = 0; s < sectorsPerHalf; ++s) {
                const std::uint32_t sec = nextSector + s;
                if (sec < totalSectors && readAt(f, fileOff + std::uint64_t(sec) * 2048u, sector.data(), 2048))
                    std::memcpy(stage + s * chBytes, sector.data() + static_cast<std::uint32_t>(ch) * chBytes, chBytes);
                else
                    std::memset(stage + s * chBytes, 0, chBytes);
            }
            for (std::uint32_t b = 0; b < kHalf; b += 16)
                stage[b + 1] = 2;
            stage[1] = half == 0 ? 6 : 2;
            stage[kHalf - 16 + 1] = half == 0 ? 2 : 3;
            const std::uint32_t spu = kRing0 + 0x2000u * static_cast<std::uint32_t>(ch) + kHalf * half;
            sceSdVoiceTrans(1, TRANS_MODE_WRITE, iopAddr(0x1000u * static_cast<std::uint32_t>(ch)), spu, kHalf);
        }
        nextSector += sectorsPerHalf;
    };
    fill(0);
    fill(1);
    const std::uint16_t pitch = static_cast<std::uint16_t>(std::min<std::uint32_t>(0x3FFF, rateHz * 4096u / 48000u));
    std::uint32_t mask = 0;
    for (int ch = 0; ch < nch; ++ch) {
        const std::uint16_t v = VOICE(0, ch);
        sceSdSetParam(v | VP_VOLL, nch == 1 || ch == 0 ? 0x3FFF : 0);
        sceSdSetParam(v | VP_VOLR, nch == 1 || ch == 1 ? 0x3FFF : 0);
        sceSdSetParam(v | VP_PITCH, pitch);
        sceSdSetParam(v | VP_ADSR1, 0x8080);
        sceSdSetParam(v | VP_ADSR2, 0x808A);
        sceSdSetAddr(v | VA_SSA, kRing0 + 0x2000u * static_cast<std::uint32_t>(ch));
        mask |= 1u << ch;
    }
    sceSdSetSwitch(S_KON | 0, mask);
    int playing = 0;
    const int fields = seconds * 60000 / 1001;
    renderFields(pcm, fields, [&]() {
        const std::uint32_t nax = sceSdGetAddr(VOICE(0, 0) | VA_NAX);
        const int now = (nax - kRing0) >= kHalf ? 1 : 0;
        if (now != playing) {
            fill(playing);
            playing = now;
        }
    });
    return 0;
}

// Each sample of the bank (a LOOP_END block plus its 0x07 dummy block ends it) keyed on at its
// centre note, which SG2IOPM1 cmd 4 plays at 4096 * 441 / 480, with the ADSR pair the HD carries,
// until ENDX, then 0.25 s of release.
int renderSe(FILE* f, const std::string& base, std::vector<std::int16_t>& pcm) {
    std::vector<std::uint8_t> hd, bd;
    if (!findRecord(f, base + ".hd", hd) || !findRecord(f, base + ".bd", bd))
        return 2;
    const std::uint8_t pat[4] = {0xFF, 0x80, 0xC0, 0x5F};
    auto it = std::search(hd.begin(), hd.end(), pat, pat + 4);
    if (it == hd.end() || bd.size() > g_iop.size())
        return 2;
    const std::uint16_t adsr1 = static_cast<std::uint16_t>(it[0] | (it[1] << 8));
    const std::uint16_t adsr2 = static_cast<std::uint16_t>(it[2] | (it[3] << 8));
    std::vector<std::uint32_t> starts{0};
    for (std::uint32_t b = 0; b + 32 <= bd.size(); b += 16)
        if ((bd[b + 1] & 1) && bd[b + 16 + 1] == 7 && b + 32 < bd.size())
            starts.push_back(b + 32);
    std::printf("se %s: hd %zu bd %zu bytes, %zu samples, ADSR %04x/%04x\n", base.c_str(), hd.size(), bd.size(),
                starts.size(), adsr1, adsr2);

    mixerDefaults();
    constexpr std::uint32_t kBank = 0x20000u;
    std::memcpy(g_iop.data(), bd.data(), bd.size());
    sceSdVoiceTrans(1, TRANS_MODE_WRITE, iopAddr(0), kBank, static_cast<std::uint32_t>(bd.size()));
    const std::uint16_t v = VOICE(0, 2);
    sceSdSetParam(v | VP_VOLL, 0x3FFF);
    sceSdSetParam(v | VP_VOLR, 0x3FFF);
    sceSdSetParam(v | VP_PITCH, 4096 * 441 / 480);
    sceSdSetParam(v | VP_ADSR1, adsr1);
    sceSdSetParam(v | VP_ADSR2, adsr2);
    for (std::uint32_t start : starts) {
        sceSdSetAddr(v | VA_SSA, kBank + start);
        sceSdSetSwitch(S_KON | 0, 1u << 2);
        for (int i = 0; i < 60 * 30; ++i) {
            renderFields(pcm, 1, nullptr);
            if (i > 0 && (sceSdGetSwitch(S_ENDX | 0) & (1u << 2)))
                break;
        }
        sceSdSetSwitch(S_KOFF | 0, 1u << 2);
        renderFields(pcm, 15, nullptr);
    }
    return 0;
}

// SG2IOPM1's PCM path: a 2 KB loop buffer on core 0's ADMA input, its idle 1 KB half refilled from
// a ring by the per-half transfer handler (sg2iopPcmTransHandler). The ring holds a 1000 Hz tone in
// 256-sample L/R blocks; the check counts rising zero crossings and the largest step (a clean tone
// of amplitude 12000 steps at most 1571, so a seam between halves shows as a larger one).
constexpr std::uint32_t kPcmBuf = 0x8000u, kPcmRing = 0x10000u,
                        kPcmRingBytes = 240u * 1024u;  // 61440 samples, a whole number of 1 kHz periods
std::uint32_t g_pcmOffset = 0;

int pcmHandler(int, void*) {
    const std::uint32_t idle = 1u - ((sceSdBlockTransStatus(0, 0) >> 24) & 1u);
    g_pcmOffset = (g_pcmOffset + 1024u) % kPcmRingBytes;
    std::memcpy(g_iop.data() + kPcmBuf + idle * 1024u, g_iop.data() + kPcmRing + g_pcmOffset, 1024);
    return 1;
}

int renderPcm(std::vector<std::int16_t>& pcm) {
    mixerDefaults();
    std::int16_t* ring = reinterpret_cast<std::int16_t*>(g_iop.data() + kPcmRing);
    for (std::uint32_t blk = 0; blk < kPcmRingBytes / 1024u; ++blk)
        for (int i = 0; i < 256; ++i) {
            const double t = (blk * 256.0 + i) / 48000.0;
            const auto v =
                static_cast<std::int16_t>(std::lround(12000.0 * std::sin(2.0 * 3.14159265358979 * 1000.0 * t)));
            ring[blk * 512 + i] = v;
            ring[blk * 512 + 256 + i] = v;
        }
    std::memcpy(g_iop.data() + kPcmBuf, g_iop.data() + kPcmRing, 2048);
    g_pcmOffset = 1024u;
    sceSdSetParam(P_BVOLL | 0, 0x7FFF);
    sceSdSetParam(P_BVOLR | 0, 0x7FFF);
    sceSdSetTransIntrHandler(0, pcmHandler, nullptr);
    if (sceSdBlockTrans(0, TRANS_MODE_WRITE | TRANS_LOOP, iopAddr(kPcmBuf), 2048) != 0)
        return 1;
    renderFields(pcm, 120, nullptr);
    sceSdBlockTrans(0, TRANS_MODE_STOP, nullptr, 0);
    sceSdSetTransIntrHandler(0, nullptr, nullptr);
    int crossings = 0, maxStep = 0, peak = 0;
    const std::size_t skip = 2 * 1024;
    for (std::size_t i = skip + 2; i < pcm.size(); i += 2) {
        crossings += pcm[i - 2] < 0 && pcm[i] >= 0;
        maxStep = std::max(maxStep, std::abs(pcm[i] - pcm[i - 2]));
        peak = std::max(peak, std::abs(static_cast<int>(pcm[i])));
    }
    const double secs = (pcm.size() - skip) / 2 / 48000.0;
    std::printf("pcm: %.3f s, %d rising crossings (%.1f Hz), peak %d, largest step %d\n", secs, crossings,
                crossings / secs, peak, maxStep);
    return std::abs(crossings / secs - 1000.0) < 2.0 && maxStep < 1700 && peak > 1000 ? 0 : 1;
}

// One 20000 sample on the ADMA input of core 0, wet path only (MMIX 0x30), EVOL 0x7FFF, 3 s.
int zeroHandler(int, void*) {
    const std::uint32_t idle = 1u - ((sceSdBlockTransStatus(0, 0) >> 24) & 1u);
    std::memset(g_iop.data() + kPcmBuf + idle * 1024u, 0, 1024);
    return 1;
}

std::vector<std::int16_t> renderImpulse(int mode) {
    std::vector<std::int16_t> pcm;
    const Effect keep = g_effect;
    g_effect.mode = mode;
    g_effect.depth = 0x7FFF;
    mixerDefaults();
    g_effect = keep;
    std::memset(g_iop.data() + kPcmBuf, 0, 0x1000);
    sceSdVoiceTrans(1, TRANS_MODE_WRITE, iopAddr(kPcmBuf), 0x4000u, 0x1000u);  // the ADMA input areas
    std::vector<std::int16_t> flush;
    renderFields(flush, 6, nullptr);  // drains the FIR rings of the previous render
    reinterpret_cast<std::int16_t*>(g_iop.data() + kPcmBuf)[0] = 20000;
    reinterpret_cast<std::int16_t*>(g_iop.data() + kPcmBuf)[256] = 20000;
    sceSdSetParam(P_MMIX | 0, 0x0030);
    sceSdSetParam(P_BVOLL | 0, 0x7FFF);
    sceSdSetParam(P_BVOLR | 0, 0x7FFF);
    sceSdSetTransIntrHandler(0, zeroHandler, nullptr);
    sceSdBlockTrans(0, TRANS_MODE_WRITE | TRANS_LOOP, iopAddr(kPcmBuf), 2048);
    renderFields(pcm, 180, nullptr);
    sceSdBlockTrans(0, TRANS_MODE_STOP, nullptr, 0);
    sceSdSetTransIntrHandler(0, nullptr, nullptr);
    return pcm;
}

int impulseTable(const std::string& prefix) {
    static const char* const names[10] = {"OFF",  "ROOM",  "STUDIO_A", "STUDIO_B", "STUDIO_C",
                                          "HALL", "SPACE", "ECHO",     "DELAY",    "PIPE"};
    static const int edgesMs[] = {0, 50, 100, 200, 400, 700, 1000, 1500, 2000, 3000};
    constexpr int kWindows = static_cast<int>(sizeof(edgesMs) / sizeof(edgesMs[0])) - 1;
    std::printf("impulse: 20000 at t=0 on the wet input, EVOL 0x7FFF, MVOL 0x3FFF; max |L|,|R| per window (ms)\n");
    std::printf("%-9s", "mode");
    for (int w = 0; w < kWindows; ++w)
        std::printf(" %5d-%-5d", edgesMs[w], edgesMs[w + 1]);
    std::printf("\n");
    for (int mode = 0; mode < 10; ++mode) {
        const std::vector<std::int16_t> pcm = renderImpulse(mode);
        if (!writeWav(prefix + "_ir" + std::to_string(mode) + ".wav", pcm))
            return 3;
        std::printf("%-9s", names[mode]);
        for (int w = 0; w < kWindows; ++w) {
            int peak = 0;
            const std::size_t a = static_cast<std::size_t>(edgesMs[w]) * 48u;
            const std::size_t b = std::min(pcm.size() / 2, static_cast<std::size_t>(edgesMs[w + 1]) * 48u);
            for (std::size_t i = a; i < b; ++i)
                peak = std::max(
                    {peak, std::abs(static_cast<int>(pcm[2 * i])), std::abs(static_cast<int>(pcm[2 * i + 1]))});
            std::printf(" %11d", peak);
        }
        std::printf("\n");
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <NICO.DAT> <out_prefix> [bgm.sts] [se base] [seconds]\n", argv[0]);
        return 3;
    }
    const std::string prefix = argv[2];
    const std::string bgm = argc > 3 ? argv[3] : "sound/test_adpcm/M01.sts";
    const std::string se = argc > 4 ? argv[4] : "sound/se/com_sys";
    const int seconds = argc > 5 ? std::atoi(argv[5]) : 60;
    if (argc > 6)
        g_effect.mode = std::atoi(argv[6]) % 10;
    if (argc > 7)
        g_effect.depth = static_cast<short>(std::strtol(argv[7], nullptr, 0));
    if (argc > 8)
        g_effect.delay = std::atoi(argv[8]);
    if (argc > 9)
        g_effect.feedback = std::atoi(argv[9]);
    FILE* f = std::fopen(argv[1], "rb");
    if (!f)
        return 3;
    std::vector<std::uint8_t> head(8u << 20);
    if (!readAt(f, 0, head.data(), head.size()))
        return 3;
    spu2::setIopAccessor(iopBytes);

    std::vector<std::int16_t> pcm;
    int rc = renderBgm(f, head, bgm, seconds, pcm);
    if (rc != 0) {
        std::fprintf(stderr, "bgm %s not found\n", bgm.c_str());
        return rc;
    }
    if (!writeWav(prefix + "_bgm.wav", pcm))
        return 3;
    pcm.clear();
    rc = renderSe(f, se, pcm);
    if (rc != 0) {
        std::fprintf(stderr, "se bank %s not found\n", se.c_str());
        return rc;
    }
    if (!writeWav(prefix + "_se.wav", pcm))
        return 3;
    std::fclose(f);
    pcm.clear();
    const Effect effect = g_effect;
    g_effect.mode = -1;  // the seam check reads the dry tone
    const int pcmRc = renderPcm(pcm);
    g_effect = effect;
    if (!writeWav(prefix + "_pcm.wav", pcm))
        return 3;
    std::printf("wrote %s_bgm.wav %s_se.wav %s_pcm.wav\n", prefix.c_str(), prefix.c_str(), prefix.c_str());
    if (g_effect.mode >= 0 && impulseTable(prefix) != 0)
        return 3;
    if (pcmRc != 0) {
        std::fprintf(stderr, "pcm self-check FAILED\n");
        return 1;
    }
    return 0;
}
