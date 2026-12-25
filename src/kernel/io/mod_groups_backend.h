#pragma once

// Mod asset groups: a mod's groups/<name>/ folder packed into a NICO.DAT
// group blob, and the root group's SH_StageDataDEFAULT grown by one row per new group, so NicoOverlay can serve each
// as a new stage segment. The byte layouts are tools/extract_mod_assets.py's pack and tools/write_xff2_def.py's build;
// both are byte-identical to the disc on the disc's own groups and defs.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace kernel {
namespace modgroups {

struct Sub {
    std::uint32_t elem = 0, field = 0;
    std::vector<std::uint8_t> path;  // with its NUL
    std::vector<std::uint8_t> data;
};
struct Entry {
    std::uint32_t type = 0, hash = 0;
    std::vector<std::uint8_t> name;  // with its NUL
    std::vector<std::uint8_t> xff;
    bool payload = false;
    std::vector<std::uint8_t> payloadName;
    std::vector<Sub> subs;
};

inline std::uint32_t rd32(const std::uint8_t* p) {
    std::uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}
inline void put32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
    b.insert(b.end(), p, p + 4);
}
inline void set32(std::uint8_t* p, std::uint32_t v) {
    std::memcpy(p, &v, 4);
}
inline void append(std::vector<std::uint8_t>& b, const std::vector<std::uint8_t>& s) {
    b.insert(b.end(), s.begin(), s.end());
}

// u32 n; n x {type, hash, 8 + nameLen + xffSize, payload size}; per entry [nameLen][xffSize][name][xff]; then the
// payloads: u32 nSub, u32 nameLen, name, per sub {elem, field, pathLen, dataLen, padLen, path, pad, data} with the data
// 2048-aligned from the group's start.
inline std::vector<std::uint8_t> encodeGroup(const std::vector<Entry>& ents) {
    std::vector<std::uint8_t> body;
    for (const Entry& e : ents) {
        put32(body, static_cast<std::uint32_t>(e.name.size()));
        put32(body, static_cast<std::uint32_t>(e.xff.size()));
        append(body, e.name);
        append(body, e.xff);
    }
    std::size_t pos = 4 + 16 * ents.size() + body.size();
    std::vector<std::vector<std::uint8_t>> pays;
    for (const Entry& e : ents) {
        std::vector<std::uint8_t> p;
        if (e.payload) {
            put32(p, static_cast<std::uint32_t>(e.subs.size()));
            put32(p, static_cast<std::uint32_t>(e.payloadName.size()));
            append(p, e.payloadName);
            for (const Sub& s : e.subs) {
                const std::size_t here = pos + p.size() + 20 + s.path.size();
                const std::uint32_t pad = static_cast<std::uint32_t>((2048 - here % 2048) % 2048);
                put32(p, s.elem);
                put32(p, s.field);
                put32(p, static_cast<std::uint32_t>(s.path.size()));
                put32(p, static_cast<std::uint32_t>(s.data.size()));
                put32(p, pad);
                append(p, s.path);
                p.insert(p.end(), pad, 0);
                append(p, s.data);
            }
        }
        pos += p.size();
        pays.push_back(std::move(p));
    }
    std::vector<std::uint8_t> out;
    out.reserve(pos);
    put32(out, static_cast<std::uint32_t>(ents.size()));
    for (std::size_t i = 0; i < ents.size(); ++i) {
        put32(out, ents[i].type);
        put32(out, ents[i].hash);
        put32(out, static_cast<std::uint32_t>(8 + ents[i].name.size() + ents[i].xff.size()));
        put32(out, static_cast<std::uint32_t>(pays[i].size()));
    }
    append(out, body);
    for (const auto& p : pays)
        append(out, p);
    return out;
}

inline bool decodeGroup(const std::vector<std::uint8_t>& b, std::vector<Entry>& out) {
    out.clear();
    if (b.size() < 4)
        return false;
    const std::uint32_t n = rd32(b.data());
    if (n == 0 || n > 20000 || 4 + 16ull * n > b.size())
        return false;
    std::vector<std::uint32_t> f3(n);
    out.resize(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        out[i].type = rd32(&b[4 + 16 * i]);
        out[i].hash = rd32(&b[8 + 16 * i]);
        f3[i] = rd32(&b[16 + 16 * i]);
    }
    std::size_t o = 4 + 16 * n;
    for (Entry& e : out) {
        if (o + 8 > b.size())
            return false;
        const std::uint32_t nl = rd32(&b[o]), xs = rd32(&b[o + 4]);
        if (o + 8 + nl + xs > b.size())
            return false;
        e.name.assign(b.begin() + o + 8, b.begin() + o + 8 + nl);
        e.xff.assign(b.begin() + o + 8 + nl, b.begin() + o + 8 + nl + xs);
        o += 8 + nl + xs;
    }
    for (std::uint32_t i = 0; i < n; ++i) {
        Entry& e = out[i];
        const std::size_t end = o + f3[i];
        if (end > b.size())
            return false;
        if (f3[i]) {
            e.payload = true;
            std::size_t q = o;
            const std::uint32_t nsub = rd32(&b[q]), nl = rd32(&b[q + 4]);
            q += 8;
            e.payloadName.assign(b.begin() + q, b.begin() + q + nl);
            q += nl;
            for (std::uint32_t k = 0; k < nsub; ++k) {
                if (q + 20 > end)
                    return false;
                Sub s;
                s.elem = rd32(&b[q]);
                s.field = rd32(&b[q + 4]);
                const std::uint32_t pl = rd32(&b[q + 8]), dl = rd32(&b[q + 12]), pad = rd32(&b[q + 16]);
                q += 20;
                if (q + pl + pad + dl > end)
                    return false;
                s.path.assign(b.begin() + q, b.begin() + q + pl);
                q += pl + pad;
                s.data.assign(b.begin() + q, b.begin() + q + dl);
                q += dl;
                e.subs.push_back(std::move(s));
            }
            if (q != end)
                return false;
        }
        o = end;
    }
    return o == b.size();
}

// ------------------------------------------------------------------ xff2 def modules (tools/write_xff2_def.py)

struct Xff2Glob {
    std::string name;
    std::uint32_t addr = 0, size = 0;
    std::uint16_t sect = 0;
};
struct Xff2Rel {
    std::uint32_t off = 0, sym = 0, type = 0, addend = 0;
};
struct Xff2 {
    std::uint32_t w[28] = {};
    std::vector<std::array<std::uint32_t, 8>> secs;
    struct Sym {
        std::uint32_t name, addr, size;
        std::uint8_t info, other;
        std::uint16_t sect;
    };
    std::vector<Sym> syms;
    std::vector<std::array<std::uint32_t, 7>> blks;
    std::map<int, std::vector<std::uint8_t>> data;
    std::vector<Xff2Glob> globals;
    std::map<int, std::vector<Xff2Rel>> rel;
};

inline bool xff2Decode(const std::vector<std::uint8_t>& x, Xff2& m) {
    if (x.size() < 0x70)
        return false;
    for (int i = 0; i < 28; ++i)
        m.w[i] = rd32(&x[4 * i]);
    const std::uint32_t nsec = m.w[16], nsym = m.w[9], nblk = m.w[14];
    if (m.w[23] + 32ull * nsec > x.size() || m.w[21] + 16ull * nsym > x.size() || m.w[25] + 28ull * nblk > x.size())
        return false;
    m.secs.assign(nsec, {});
    for (std::uint32_t i = 0; i < nsec; ++i)
        for (int k = 0; k < 8; ++k)
            m.secs[i][k] = rd32(&x[m.w[23] + 32 * i + 4 * k]);
    m.syms.resize(nsym);
    for (std::uint32_t i = 0; i < nsym; ++i) {
        const std::uint8_t* p = &x[m.w[21] + 16 * i];
        m.syms[i] = {rd32(p), rd32(p + 4), rd32(p + 8), p[12], p[13], static_cast<std::uint16_t>(p[14] | p[15] << 8)};
    }
    m.blks.assign(nblk, {});
    for (std::uint32_t i = 0; i < nblk; ++i)
        for (int k = 0; k < 7; ++k)
            m.blks[i][k] = rd32(&x[m.w[25] + 28 * i + 4 * k]);
    const std::uint32_t nloc = m.w[3] + 1;
    for (std::uint32_t i = 0; i < nsec; ++i)
        if (m.secs[i][4] == 1 && m.secs[i][2]) {
            if (m.secs[i][7] + static_cast<std::uint64_t>(m.secs[i][2]) > x.size())
                return false;
            m.data[static_cast<int>(i)].assign(x.begin() + m.secs[i][7], x.begin() + m.secs[i][7] + m.secs[i][2]);
        }
    for (std::uint32_t i = nloc; i < nsym; ++i) {
        const std::uint32_t at = m.w[22] + m.syms[i].name;
        if (at >= x.size())
            return false;
        const char* s = reinterpret_cast<const char*>(&x[at]);
        m.globals.push_back(
            {std::string(s, strnlen(s, x.size() - at)), m.syms[i].addr, m.syms[i].size, m.syms[i].sect});
    }
    for (const auto& b : m.blks) {
        if (!b[1])
            continue;
        if (b[5] + 8ull * b[1] > x.size() || b[6] + 8ull * b[1] > x.size())
            return false;
        auto& rows = m.rel[static_cast<int>(b[2])];
        for (std::uint32_t j = 0; j < b[1]; ++j) {
            const std::uint32_t info = rd32(&x[b[5] + 8 * j + 4]);
            rows.push_back({rd32(&x[b[5] + 8 * j]), info >> 8, info & 0xFF, rd32(&x[b[6] + 8 * j])});
        }
    }
    return true;
}

inline std::uint32_t bfdHash(const std::string& s) {
    std::uint32_t h = 0;
    for (unsigned char c : s) {
        h = h + c + (static_cast<std::uint32_t>(c) << 17);
        h ^= h >> 2;
    }
    const std::uint32_t n = static_cast<std::uint32_t>(s.size());
    h = h + n + (n << 17);
    h ^= h >> 2;
    return h;
}

// The module from `m`'s content, laid out as its donor (`donor`, the module m was decoded from) is.
inline std::vector<std::uint8_t> xff2Build(const std::vector<std::uint8_t>& donor, const Xff2& m) {
    constexpr std::uint32_t kBase = 0x40010000;
    auto al = [](std::uint32_t n, std::uint32_t a) { return a ? (n + a - 1) / a * a : n; };
    const std::uint32_t nsec = static_cast<std::uint32_t>(m.secs.size());
    const std::uint32_t nloc = m.w[3] + 1;
    std::uint32_t shstrI = 0;
    for (std::uint32_t i = 0; i < nsec; ++i)
        if (m.secs[i][4] == 3) {
            shstrI = i;
            break;
        }
    const std::uint32_t shstrSize = m.secs[shstrI][2];
    std::vector<Xff2Glob> glob = m.globals;
    std::stable_sort(glob.begin(), glob.end(), [](const Xff2Glob& a, const Xff2Glob& b) {
        return bfdHash(a.name) % 4051 < bfdHash(b.name) % 4051;
    });
    const std::uint32_t nsym = nloc + static_cast<std::uint32_t>(glob.size());
    std::uint32_t o = 0x70;
    const std::uint32_t oShname = o;
    o += 4 * nsec;
    const std::uint32_t oSect = o;
    o += 32 * nsec;
    const std::uint32_t oSymaddr = o;
    o += 4 * nsym;
    const std::uint32_t oBlk = o;
    o += 28 * static_cast<std::uint32_t>(m.blks.size());
    const std::uint32_t oShstr = o;
    o += shstrSize;
    std::map<std::uint32_t, std::uint32_t> dataOff;
    for (std::uint32_t i = 0; i < nsec; ++i)
        if (m.secs[i][4] == 1 && m.secs[i][2]) {
            o = al(o, m.secs[i][3]);
            dataOff[i] = o;
            o += static_cast<std::uint32_t>(m.data.at(static_cast<int>(i)).size());
        }
    std::uint32_t symtabI = 0;
    for (std::uint32_t i = 0; i < nsec; ++i)
        if (m.secs[i][4] == 2) {
            symtabI = i;
            break;
        }
    o = al(o, m.secs[symtabI][3]);
    const std::uint32_t oSym = o;
    o += 16 * nsym;
    std::vector<std::uint8_t> strtab(1, 0);
    std::vector<std::uint32_t> nameOff;
    for (const Xff2Glob& g : glob) {
        nameOff.push_back(static_cast<std::uint32_t>(strtab.size()));
        strtab.insert(strtab.end(), g.name.begin(), g.name.end());
        strtab.push_back(0);
    }
    const std::uint32_t oStr = o;
    o += static_cast<std::uint32_t>(strtab.size());
    o = al(o, 4);
    std::vector<std::uint32_t> relSecs;
    for (const auto& b : m.blks)
        if (b[1] != 0)
            relSecs.push_back(b[2]);
    std::map<std::uint32_t, std::uint32_t> entOff, addOff;
    auto relOf = [&](std::uint32_t s) -> const std::vector<Xff2Rel>& {
        static const std::vector<Xff2Rel> none;
        const auto it = m.rel.find(static_cast<int>(s));
        return it == m.rel.end() ? none : it->second;
    };
    for (std::uint32_t s : relSecs) {
        entOff[s] = o;
        o += 8 * static_cast<std::uint32_t>(relOf(s).size());
    }
    for (std::uint32_t s : relSecs) {
        addOff[s] = o;
        o += 8 * static_cast<std::uint32_t>(relOf(s).size());
    }
    std::vector<std::uint8_t> out(o, 0);
    std::uint32_t hw[28];
    std::memcpy(hw, m.w, sizeof hw);
    hw[5] = o;
    hw[8] = kBase + oShstr;
    hw[9] = nsym;
    hw[10] = kBase + oSym;
    hw[11] = kBase + oStr;
    hw[12] = kBase + oSect;
    hw[13] = kBase + oSymaddr;
    hw[15] = kBase + oBlk;
    hw[17] = kBase + oShname;
    hw[18] = kBase + oShstr;
    for (const Xff2Glob& g : glob)
        if (g.name.compare(0, 3, "SH_") == 0) {
            hw[19] = g.addr;
            break;
        }
    hw[20] = oShstr;
    hw[21] = oSym;
    hw[22] = oStr;
    hw[23] = oSect;
    hw[24] = oSymaddr;
    hw[25] = oBlk;
    hw[26] = oShname;
    hw[27] = oShstr;
    for (int i = 0; i < 28; ++i)
        set32(&out[4 * i], hw[i]);
    std::memcpy(&out[oShname], &donor[m.w[26]], 4 * nsec);
    for (std::uint32_t i = 0; i < nsec; ++i) {
        std::array<std::uint32_t, 8> s = m.secs[i];
        if (dataOff.count(i)) {
            s[1] = kBase + dataOff[i];
            s[2] = static_cast<std::uint32_t>(m.data.at(static_cast<int>(i)).size());
            s[7] = dataOff[i];
        } else if (i == symtabI) {
            s[1] = kBase + oSym;
            s[2] = 16 * nsym;
            s[7] = oSym;
        } else if (s[4] == 3 && i != shstrI) {
            s[2] = static_cast<std::uint32_t>(strtab.size());
        } else if (s[4] == 9 && s[2]) {
            std::uint32_t prog = 0;
            for (const auto& d : dataOff)
                if (d.first < i)
                    prog = d.first;
            s[2] = 8 * static_cast<std::uint32_t>(relOf(prog).size());
        }
        for (int k = 0; k < 8; ++k)
            set32(&out[oSect + 32 * i + 4 * k], s[k]);
    }
    for (std::uint32_t i = 0; i < nsym; ++i)
        set32(&out[oSymaddr + 4 * i], i >= nloc ? glob[i - nloc].addr : 0);
    std::uint32_t first = o;
    for (const auto& e : entOff)
        first = std::min(first, e.second);
    for (std::size_t i = 0; i < m.blks.size(); ++i) {
        std::array<std::uint32_t, 7> b = m.blks[i];
        if (b[1] != 0) {
            const std::uint32_t s = b[2];
            b[1] = static_cast<std::uint32_t>(relOf(s).size());
            b[3] = kBase + entOff[s];
            b[4] = kBase + addOff[s];
            b[5] = entOff[s];
            b[6] = addOff[s];
        } else {
            b[3] = b[4] = kBase + first;
            b[5] = b[6] = first;
        }
        for (int k = 0; k < 7; ++k)
            set32(&out[oBlk + 28 * i + 4 * k], b[k]);
    }
    std::memcpy(&out[oShstr], &donor[m.w[20]], shstrSize);
    for (const auto& d : dataOff) {
        const auto& bytes = m.data.at(static_cast<int>(d.first));
        std::copy(bytes.begin(), bytes.end(), out.begin() + d.second);
    }
    for (std::uint32_t i = 0; i < nloc; ++i) {
        std::uint8_t* p = &out[oSym + 16 * i];
        const Xff2::Sym& s = m.syms[i];
        set32(p, s.name);
        set32(p + 4, s.addr);
        set32(p + 8, s.size);
        p[12] = s.info;
        p[13] = s.other;
        p[14] = static_cast<std::uint8_t>(s.sect);
        p[15] = static_cast<std::uint8_t>(s.sect >> 8);
    }
    for (std::size_t k = 0; k < glob.size(); ++k) {
        std::uint8_t* p = &out[oSym + 16 * (nloc + k)];
        set32(p, nameOff[k]);
        set32(p + 4, glob[k].addr);
        set32(p + 8, glob[k].size);
        p[12] = 0x11;
        p[13] = 0;
        p[14] = static_cast<std::uint8_t>(glob[k].sect);
        p[15] = static_cast<std::uint8_t>(glob[k].sect >> 8);
    }
    std::copy(strtab.begin(), strtab.end(), out.begin() + oStr);
    for (std::uint32_t s : relSecs) {
        const auto& rows = relOf(s);
        for (std::size_t j = 0; j < rows.size(); ++j) {
            set32(&out[entOff[s] + 8 * j], rows[j].off);
            set32(&out[entOff[s] + 8 * j + 4], (rows[j].sym << 8) | rows[j].type);
            set32(&out[addOff[s] + 8 * j], rows[j].addend);
        }
    }
    return out;
}

// SH_StageDataDEFAULT with `rows` zero rows (20 bytes each) appended to its table, so stage numbers count..count+rows-1
// exist: gcGetStageData indexes the table and initgc sizes the sheet manager's per-segment load counts by its count.
// A zero row names nothing and its load count starts at 0. Empty on failure, with the reason in `why`.
inline std::vector<std::uint8_t> growStageData(const std::vector<std::uint8_t>& x, std::uint32_t rows,
                                               std::string& why) {
    Xff2 m;
    if (!xff2Decode(x, m)) {
        why = "SH_StageDataDEFAULT does not decode";
        return {};
    }
    if (xff2Build(x, m) != x) {
        why = "SH_StageDataDEFAULT does not rebuild byte-identical";
        return {};
    }
    const Xff2Glob* sh = nullptr;
    for (const Xff2Glob& g : m.globals)
        if (g.name == "SH_StageDataDEFAULT")
            sh = &g;
    if (sh == nullptr || sh->sect != 1 || !m.data.count(1) || !m.rel.count(1)) {
        why = "no SH_StageDataDEFAULT in section 1";
        return {};
    }
    std::vector<std::uint8_t>& s1 = m.data[1];
    const std::uint32_t shAt = sh->addr;
    if (shAt + 20 > s1.size()) {
        why = "SH_StageDataDEFAULT is past its section";
        return {};
    }
    const std::uint32_t count = rd32(&s1[shAt + 12]);
    std::uint32_t table = 0;
    bool haveTable = false;
    for (const Xff2Rel& r : m.rel[1])
        if (r.off == shAt + 16) {
            table = r.addend;
            haveTable = true;
        }
    const std::uint32_t ins = table + 20 * count;
    if (!haveTable || ins > s1.size()) {
        why = "the stage table is not where SH_StageDataDEFAULT points";
        return {};
    }
    const std::uint32_t delta = 20 * rows;
    const std::uint32_t nloc = m.w[3] + 1;
    auto symSect = [&](std::uint32_t i) -> std::uint32_t {
        return i < nloc ? m.syms[i].sect : (i - nloc < m.globals.size() ? m.globals[i - nloc].sect : 0u);
    };
    s1.insert(s1.begin() + ins, delta, 0);
    for (auto& kv : m.rel) {
        std::vector<std::uint8_t>* sec = m.data.count(kv.first) ? &m.data[kv.first] : nullptr;
        for (Xff2Rel& r : kv.second) {
            if (kv.first == 1 && r.off >= ins)
                r.off += delta;
            if (symSect(r.sym) == 1 && r.addend >= ins) {
                if (sec == nullptr || r.off + 4 > sec->size() || rd32(&(*sec)[r.off]) != r.addend) {
                    why = "a relocated word differs from its addend";
                    return {};
                }
                r.addend += delta;
                set32(&(*sec)[r.off], r.addend);
            }
        }
    }
    for (Xff2Glob& g : m.globals) {
        if (g.sect != 1)
            continue;
        if (g.addr >= ins)
            g.addr += delta;
        else if (g.addr + g.size == ins)
            g.size += delta;
    }
    set32(&s1[shAt + delta + 12], count + rows);
    return xff2Build(x, m);
}

}  // namespace modgroups
}  // namespace kernel
