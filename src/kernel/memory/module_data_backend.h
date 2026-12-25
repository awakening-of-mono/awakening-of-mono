#pragma once
// Host module data (no PS2 equivalent): the KERNEL, GAMECORE and MANAGER .data/.rodata as the XFF loader
// places them, built from the player's own KERNEL.XFF, GAMECORE.XFF and MANAGER.XFF into module_data.bin in the data
// location.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "monocypher.h"

namespace kernel {
namespace module_data {

namespace fs = std::filesystem;

constexpr const char* kFileName = "module_data.bin";
constexpr char kMagic[8] = {'A', 'O', 'M', 'M', 'O', 'D', 'D', '1'};
// BLAKE2b-256 of the file the European release's modules (SCES-53326) give. A change of the format changes it.
constexpr char kFileHash[] = "97d022326a2363ecfb54dfb6b670e72cad8def300475cf96e49998903f60b417";

struct ModuleSource {
    const char* name;
    const char* file;
    std::uint32_t base;  // where the host places the module
};
constexpr std::size_t kModuleCount = 3;
constexpr ModuleSource kModules[kModuleCount] = {
    {"KERNEL", "KERNEL.XFF", 0x40000000u},
    {"GAMECORE", "GAMECORE.XFF", 0x40100000u},
    {"MANAGER", "MANAGER.XFF", 0x40200000u},
};

struct Segment {
    std::uint32_t base = 0;
    std::string name;  // "<MODULE> 0x<base>"
    std::vector<std::uint8_t> bytes;
};
struct Cell {
    std::uint32_t addr = 0;
    std::uint32_t value = 0;
    std::string symbol;  // "<MODULE> <name>"; empty when neither the relocation nor the symbol table names the target
};
struct Image {
    std::vector<Segment> segments;
    std::vector<Cell> imports;    // cells left zero: another module's symbol, filled by name (name_registry_backend.h)
    std::vector<Cell> textCells;  // every cell holding an address in its own module's .text
};

inline std::uint32_t rd32(const std::vector<std::uint8_t>& d, std::size_t at) {
    std::uint32_t v = 0;
    if (at + 4 <= d.size())
        std::memcpy(&v, &d[at], 4);
    return v;
}

// One module's data sections with their R_MIPS_32 relocations applied, appended to out. False: not a usable XFF.
inline bool addModule(const ModuleSource& mod, const std::vector<std::uint8_t>& d, Image& out) {
    constexpr std::uint32_t kProgbits = 1, kNobits = 8, kFunc = 18, kRelMips32 = 2;
    if (d.size() < 0x80 || std::memcmp(d.data(), "xff2", 4) != 0)
        return false;
    const std::uint32_t symCount = rd32(d, 0x24), relCount = rd32(d, 0x38), sectCount = rd32(d, 0x40);
    const std::uint32_t symOff = rd32(d, 0x54), strOff = rd32(d, 0x58), sectOff = rd32(d, 0x5c), relOff = rd32(d, 0x64);
    if (sectCount == 0 || sectCount > 256 || sectOff + 0x20ull * sectCount > d.size() ||
        symOff + 0x10ull * symCount > d.size() || relOff + 0x1cull * relCount > d.size())
        return false;

    struct Section {
        std::uint32_t size, align, type, file;
        std::uint32_t base = 0;  // 0: not placed
        bool text = false;
    };
    std::vector<Section> sects;
    for (std::uint32_t i = 0; i < sectCount; ++i) {
        const std::size_t at = sectOff + 0x20ull * i;
        sects.push_back({rd32(d, at + 8), std::max(rd32(d, at + 12), 1u), rd32(d, at + 16), rd32(d, at + 28)});
        const Section& s = sects.back();
        if ((s.align & (s.align - 1)) != 0 || s.size > 0x400000u ||
            (s.type == kProgbits && s.size != 0 && static_cast<std::uint64_t>(s.file) + s.size > d.size()))
            return false;
    }
    // The PROGBITS sections packed in file order from the base, then the NOBITS ones.
    std::uint32_t at = mod.base;
    for (const std::uint32_t type : {kProgbits, kNobits})
        for (Section& s : sects)
            if (s.type == type && s.size != 0) {
                const std::uint32_t a = type == kProgbits ? std::max(s.align, 16u) : s.align;
                at = (at + a - 1) & ~(a - 1);
                s.base = at;
                at += s.size;
            }

    struct Symbol {
        std::uint32_t addr, sect;
        std::string name;
    };
    std::vector<Symbol> syms;
    std::map<std::uint32_t, std::string> functions;
    for (int pass = 0; pass < 2; ++pass)
        for (std::uint32_t i = 0; i < symCount; ++i) {
            const std::size_t e = symOff + 0x10ull * i;
            const std::uint32_t sect = d[e + 14] | static_cast<std::uint32_t>(d[e + 15]) << 8;
            const bool func = d[e + 12] == kFunc && sect < sects.size() && sects[sect].type == kProgbits;
            if (pass == 0) {
                if (func)
                    sects[sect].text = true;
                Symbol s{rd32(d, e + 4), sect, {}};
                const std::uint32_t n = rd32(d, e);
                for (std::size_t p = static_cast<std::size_t>(strOff) + n; n != 0 && p < d.size() && d[p] != 0; ++p)
                    s.name.push_back(static_cast<char>(d[p]));
                syms.push_back(std::move(s));
            } else if (func && !syms[i].name.empty()) {
                functions.emplace(sects[sect].base + syms[i].addr, syms[i].name);
            }
        }

    std::vector<Segment> segs(sects.size());
    for (std::size_t i = 0; i < sects.size(); ++i) {
        const Section& s = sects[i];
        if (s.type != kProgbits || s.size == 0 || s.text)
            continue;
        char name[32];
        std::snprintf(name, sizeof name, "%s 0x%08X", mod.name, s.base);
        segs[i] = {s.base, name, {d.begin() + s.file, d.begin() + s.file + s.size}};
    }
    for (std::uint32_t r = 0; r < relCount; ++r) {
        const std::size_t e = relOff + 0x1cull * r;
        const std::uint32_t n = rd32(d, e + 4), sect = rd32(d, e + 8), list = rd32(d, e + 20);
        if (sect >= segs.size() || segs[sect].bytes.empty())
            continue;
        if (list + 8ull * n > d.size())
            return false;
        std::vector<std::uint8_t>& bytes = segs[sect].bytes;
        for (std::uint32_t i = 0; i < n; ++i) {
            const std::uint32_t off = rd32(d, list + 8ull * i), info = rd32(d, list + 8ull * i + 4);
            if ((info & 0xFF) != kRelMips32)
                continue;
            const std::uint32_t sym = info >> 8;
            if (off + 4ull > bytes.size() || sym >= syms.size())
                return false;
            const Symbol& s = syms[sym];
            const std::uint32_t cell = segs[sect].base + off;
            std::uint32_t value = 0;
            if (s.sect < sects.size() && sects[s.sect].base != 0) {
                value = sects[s.sect].base + s.addr + rd32(d, sects[sect].file + static_cast<std::size_t>(off));
                if (sects[s.sect].text) {
                    std::string name = s.name;
                    if (const auto f = functions.find(value); name.empty() && f != functions.end())
                        name = f->second;
                    out.textCells.push_back({cell, value, name.empty() ? name : mod.name + (" " + name)});
                }
            } else {
                out.imports.push_back({cell, 0, mod.name + (" " + s.name)});
            }
            std::memcpy(&bytes[off], &value, 4);
        }
    }
    for (Segment& s : segs)
        if (!s.bytes.empty())
            out.segments.push_back(std::move(s));
    return true;
}

// The file: kMagic, then the segments, the imports and the text cells, each list behind its u32 count, little-endian.
// A segment is u32 base, a string, u32 size and its bytes; a cell is u32 address, u32 value and a string; a string is
// a byte of length and its characters.
inline std::vector<std::uint8_t> serialize(Image& image) {
    std::vector<std::uint8_t> out(kMagic, kMagic + sizeof kMagic);
    const auto u32 = [&out](std::size_t v) {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    };
    const auto str = [&out](const std::string& s) {
        const std::size_t n = std::min<std::size_t>(s.size(), 255);
        out.push_back(static_cast<std::uint8_t>(n));
        out.insert(out.end(), s.begin(), s.begin() + static_cast<std::ptrdiff_t>(n));
    };
    u32(image.segments.size());
    for (const Segment& s : image.segments) {
        u32(s.base);
        str(s.name);
        u32(s.bytes.size());
        out.insert(out.end(), s.bytes.begin(), s.bytes.end());
    }
    for (std::vector<Cell>* cells : {&image.imports, &image.textCells}) {
        std::sort(cells->begin(), cells->end(), [](const Cell& a, const Cell& b) { return a.addr < b.addr; });
        u32(cells->size());
        for (const Cell& c : *cells) {
            u32(c.addr);
            u32(c.value);
            str(c.symbol);
        }
    }
    return out;
}

inline bool parse(const std::vector<std::uint8_t>& d, Image& image) {
    image = {};
    if (d.size() < sizeof kMagic || std::memcmp(d.data(), kMagic, sizeof kMagic) != 0)
        return false;
    std::size_t at = sizeof kMagic;
    bool ok = true;
    const auto u32 = [&] {
        ok = ok && at + 4 <= d.size();
        const std::uint32_t v = ok ? rd32(d, at) : 0;
        at += 4;
        return v;
    };
    const auto bytes = [&](std::size_t n) {
        ok = ok && at <= d.size() && n <= d.size() - at;
        const auto first = d.begin() + static_cast<std::ptrdiff_t>(ok ? at : 0);
        std::vector<std::uint8_t> v(first, first + static_cast<std::ptrdiff_t>(ok ? n : 0));
        at += n;
        return v;
    };
    const auto str = [&] {
        const std::vector<std::uint8_t> n = bytes(1);
        const std::vector<std::uint8_t> v = bytes(n.empty() ? 0 : n[0]);
        return std::string(v.begin(), v.end());
    };
    for (std::uint32_t n = u32(); ok && n > 0; --n) {
        Segment s;
        s.base = u32();
        s.name = str();
        s.bytes = bytes(u32());
        image.segments.push_back(std::move(s));
    }
    for (std::vector<Cell>* cells : {&image.imports, &image.textCells})
        for (std::uint32_t n = u32(); ok && n > 0; --n) {
            Cell c;
            c.addr = u32();
            c.value = u32();
            c.symbol = str();
            cells->push_back(std::move(c));
        }
    return ok && at == d.size();
}

inline bool isExpected(const std::vector<std::uint8_t>& file) {
    std::uint8_t hash[32];
    crypto_blake2b(hash, sizeof hash, file.data(), file.size());
    std::string hex;
    for (const std::uint8_t b : hash) {
        hex.push_back("0123456789abcdef"[b >> 4]);
        hex.push_back("0123456789abcdef"[b & 15]);
    }
    return hex == kFileHash;
}

inline bool readAll(const fs::path& p, std::vector<std::uint8_t>& out) {
    out.clear();
#ifdef _WIN32
    std::FILE* const f = _wfopen(p.c_str(), L"rb");
#else
    std::FILE* const f = std::fopen(p.c_str(), "rb");
#endif
    if (!f)
        return false;
    std::uint8_t buf[65536];
    for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0 && out.size() < (64u << 20);)
        out.insert(out.end(), buf, buf + n);
    const bool ok = std::ferror(f) == 0;
    std::fclose(f);
    return ok;
}

// Written beside and renamed, under a name of its own: runs that start together each write the same bytes.
inline bool writeAll(const fs::path& p, const std::vector<std::uint8_t>& bytes) {
    fs::path tmp = p;
    tmp += "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".tmp";
#ifdef _WIN32
    std::FILE* const f = _wfopen(tmp.c_str(), L"wbx");
#else
    std::FILE* const f = std::fopen(tmp.c_str(), "wbx");
#endif
    if (!f)
        return false;
    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    std::error_code ec;
    if (std::fclose(f) == 0 && ok)
        fs::rename(tmp, p, ec);
    else
        ec = std::make_error_code(std::errc::io_error);
    if (ec) {
        std::error_code gone;
        fs::remove(tmp, gone);
    }
    return !ec;
}

// The file's bytes from the modules in discDir; empty when one is missing or they are not the release's. `find` maps
// a path to the name it has on this host.
template <class Find> std::vector<std::uint8_t> buildFrom(const fs::path& discDir, Find find) {
    Image image;
    for (const ModuleSource& m : kModules) {
        std::vector<std::uint8_t> xff;
        if (!readAll(find(discDir / m.file), xff)) {
            std::fprintf(stderr, "[module-data] cannot read %s\n", m.file);
            return {};
        }
        if (!addModule(m, xff, image)) {
            std::fprintf(stderr, "[module-data] %s is damaged\n", m.file);
            return {};
        }
    }
    std::vector<std::uint8_t> file = serialize(image);
    if (!isExpected(file)) {
        std::fprintf(stderr, "[module-data] the modules are not the ones of SCES-53326\n");
        return {};
    }
    return file;
}

// The module data for a start: dataRoot's file, else built from the modules in discDir and written there. A file that
// cannot be written is only logged: the next start builds it again.
template <class Find> bool load(const fs::path& dataRoot, const fs::path& discDir, Find find, Image& image) {
    std::vector<std::uint8_t> file;
    const fs::path path = dataRoot / kFileName;
    if (!readAll(path, file) || !isExpected(file)) {
        file = buildFrom(discDir, find);
        if (file.empty())
            return false;
        // Quiet when it works: only a first start builds it. Another run starting now may hold or have just written it.
        std::error_code ec;
        if (!writeAll(path, file) && !fs::is_regular_file(path, ec))
            std::fprintf(stderr, "[module-data] %s could not be written; every start builds it\n", kFileName);
    }
    return parse(file, image);
}

}  // namespace module_data
}  // namespace kernel
