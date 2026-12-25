#pragma once
// draw_stream_dump.h -- AOM_DRAW_DUMP=<file>: the frame's draws in execution order, for A/B equality of host
// changes to the draw submission (host debug tooling).
//
// A path-1 draw (GsPath1Backend) is recorded with the bytes of everything it sets (view, program, state, scissor,
// textures, uniforms) and a digest of its vertices; every other draw noted through AOM_DBG_DRAW is recorded by its
// view, state and element count. Within a view, consecutive path-1 draws with equal bytes and no other draw between
// them are one record (their vertices digested as one array), so a stream that submits such draws one by one and
// one that submits them as one draw write the same file. Each frame's records are written grouped by view, in
// submission order within a view (the order a Sequential view runs them in). <file>.stats gets one CSV row a frame:
// path-1 submits, path-1 records, other draws, path-1 destination-reader primitives. <file>.sites: the other draws by
// the source file of their AOM_DBG_DRAW, over the whole run.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace aom::dbg {

struct DrawDump {
    struct Rec {
        uint32_t view;
        uint32_t seq;
        bool path1;
        uint64_t keyHash;
        uint64_t state;
        uint64_t vertHash;
        uint64_t count;
        std::vector<uint8_t> key;
    };
    std::FILE* f = nullptr;
    std::FILE* stats = nullptr;
    std::vector<Rec> recs;
    std::vector<int32_t> open;  // per view: the record a path-1 draw may still extend, or -1
    uint32_t frame = 0, seq = 0;
    uint32_t p1Submits = 0, others = 0, dstPrims = 0;
    bool suppress = false;  // the path-1 site's own AOM_DBG_DRAW
    std::string path;
    std::map<const char*, uint64_t> sites;  // by the literal's address: one entry per including TU
};

inline DrawDump* drawDump() {
    static DrawDump* const s_d = [] {
        const char* p = std::getenv("AOM_DRAW_DUMP");
        if (p == nullptr || *p == 0)
            return static_cast<DrawDump*>(nullptr);
        auto* d = new DrawDump;
        d->path = p;
        d->f = std::fopen(p, "w");
        d->stats = std::fopen((std::string(p) + ".stats").c_str(), "w");
        if (d->stats)
            std::fprintf(d->stats, "frame,p1_submits,p1_records,other_draws,p1_dst_prims\n");
        return d->f ? d : static_cast<DrawDump*>(nullptr);
    }();
    return s_d;
}

inline uint64_t drawDumpMix(uint64_t h, const void* p, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        uint64_t v;
        std::memcpy(&v, b + i, 8);
        h = (h ^ v) * 0x100000001B3ull;
        h ^= h >> 29;
    }
    for (; i < n; ++i) {
        h = (h ^ b[i]) * 0x100000001B3ull;
        h ^= h >> 29;
    }
    return h;
}

inline void drawDumpOther(unsigned view, unsigned long long state, unsigned elems, const char* site = nullptr) {
    DrawDump* d = drawDump();
    if (d == nullptr || d->suppress)
        return;
    ++d->others;
    ++d->sites[site];
    if (view < d->open.size())
        d->open[view] = -1;
    DrawDump::Rec r{};
    r.view = view;
    r.seq = d->seq++;
    r.state = state;
    r.count = elems;
    d->recs.push_back(std::move(r));
}

// A path-1 draw: `key` the bytes of what it sets, `verts` n vertices of `stride` bytes.
inline void drawDumpPath1(unsigned view, const void* key, size_t keyBytes, const void* verts, uint32_t n,
                          size_t stride) {
    DrawDump* d = drawDump();
    if (d == nullptr)
        return;
    ++d->p1Submits;
    if (view >= d->open.size())
        d->open.resize(view + 1, -1);
    int32_t& o = d->open[view];
    if (o >= 0) {
        DrawDump::Rec& r = d->recs[static_cast<size_t>(o)];
        if (r.key.size() == keyBytes && std::memcmp(r.key.data(), key, keyBytes) == 0) {
            const uint8_t* v = static_cast<const uint8_t*>(verts);
            for (uint32_t i = 0; i < n; ++i)
                r.vertHash = drawDumpMix(r.vertHash, v + i * stride, stride);
            r.count += n;
            return;
        }
    }
    DrawDump::Rec r{};
    r.view = view;
    r.seq = d->seq++;
    r.path1 = true;
    r.key.assign(static_cast<const uint8_t*>(key), static_cast<const uint8_t*>(key) + keyBytes);
    r.keyHash = drawDumpMix(0x9E3779B97F4A7C15ull, key, keyBytes);
    r.vertHash = 0xCBF29CE484222325ull;
    const uint8_t* v = static_cast<const uint8_t*>(verts);
    for (uint32_t i = 0; i < n; ++i)
        r.vertHash = drawDumpMix(r.vertHash, v + i * stride, stride);
    r.count = n;
    o = static_cast<int32_t>(d->recs.size());
    d->recs.push_back(std::move(r));
}

// One primitive of a path-1 destination reader drawn on its own (census only).
inline void drawDumpDstPrim() {
    if (DrawDump* d = drawDump())
        ++d->dstPrims;
}

inline void drawDumpEndFrame() {
    DrawDump* d = drawDump();
    if (d == nullptr)
        return;
    std::stable_sort(d->recs.begin(), d->recs.end(),
                     [](const DrawDump::Rec& a, const DrawDump::Rec& b) { return a.view < b.view; });
    uint32_t p1Recs = 0;
    std::fprintf(d->f, "F %u %zu\n", d->frame, d->recs.size());
    for (const DrawDump::Rec& r : d->recs) {
        if (r.path1) {
            ++p1Recs;
            std::fprintf(d->f, "%u P %016llx %llu %016llx\n", r.view, static_cast<unsigned long long>(r.keyHash),
                         static_cast<unsigned long long>(r.count), static_cast<unsigned long long>(r.vertHash));
        } else {
            std::fprintf(d->f, "%u O %016llx %llu\n", r.view, static_cast<unsigned long long>(r.state),
                         static_cast<unsigned long long>(r.count));
        }
    }
    if (d->stats)
        std::fprintf(d->stats, "%u,%u,%u,%u,%u\n", d->frame, d->p1Submits, p1Recs, d->others, d->dstPrims);
    d->recs.clear();
    std::fill(d->open.begin(), d->open.end(), -1);
    d->seq = 0;
    d->p1Submits = d->others = d->dstPrims = 0;
    ++d->frame;
    if ((d->frame & 63u) == 0) {
        std::fflush(d->f);
        if (d->stats)
            std::fflush(d->stats);
        std::map<std::string, uint64_t> bySite;
        for (const auto& s : d->sites) {
            std::string n = s.first ? s.first : "(no site)";
            const size_t at = n.find("src");
            bySite[at == std::string::npos ? n : n.substr(at)] += s.second;
        }
        if (std::FILE* sf = std::fopen((d->path + ".sites").c_str(), "w")) {
            std::fprintf(sf, "frames %u\n", d->frame);
            for (const auto& s : bySite)
                std::fprintf(sf, "%llu %s\n", static_cast<unsigned long long>(s.second), s.first.c_str());
            std::fclose(sf);
        }
    }
}

}  // namespace aom::dbg
