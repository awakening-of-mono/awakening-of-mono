#pragma once
// Texture enhancement seam (PC only, no PS2 equivalent). For each NTO2 texture the host decodes
// (ModelRenderer, cloth, sprites, VU1 particles), in this order: the replacement a PCSX2-format pack
// gives it (texture_pack), then an upscale of its decode (texture_upscale), else the original decode.
// With texture_pack and texture_upscale empty and AOM_TEXTURE_DUMP unset, nothing here runs.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bimg/bimg.h>
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/error.h>
#include <bx/file.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../kernel/platform/data_location_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../debug/loaded_textures.h"
#include "texture_pack_install_backend.h"
#include "texture_pack_key_backend.h"
#include "texture_pack_levels_backend.h"
#include "../asset/nto_half_backend.h"
#include "texture_upscale_backend.h"

namespace manager {
namespace texenh {

inline std::filesystem::path u8p(const std::string& s) {
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}
inline std::string u8s(const std::filesystem::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

// A replacement image ready for bgfx: every level back to back, as createTexture2D takes them.
struct Image {
    bgfx::TextureFormat::Enum fmt = bgfx::TextureFormat::RGBA8;
    uint32_t w = 0, h = 0;
    bool mips = false;
    bool plain = false;  // a compressed file with its first level alone
    std::vector<uint8_t> data;
};

// ---- replacement alpha -------------------------------------------------------------------------
// PCSX2 samples a replacement's alpha on the PS2 scale (0x80 = 1.0; GSTextureReplacementLoaders.cpp
// gives an alpha-less image 0x80). The host convention maps GS 0x80 to 0xFF, so a replacement alpha a
// becomes min(255, 2a). Compressed blocks are rewritten in place: BC2 exactly; BC3 and BC7 by their
// alpha endpoints (exact while both endpoints of a block lie on one side of 0x80).

inline uint8_t dbl(uint32_t a) {
    return static_cast<uint8_t>(std::min<uint32_t>(255, a * 2));
}

inline void alphaRgba8(uint8_t* p, size_t texels) {
    for (size_t i = 0; i < texels; ++i)
        p[i * 4 + 3] = dbl(p[i * 4 + 3]);
}

inline void alphaBc2(uint8_t* b) {
    for (int i = 0; i < 8; ++i) {
        const uint32_t lo = b[i] & 0xF, hi = b[i] >> 4;
        b[i] = static_cast<uint8_t>(std::min<uint32_t>(15, lo * 2) | std::min<uint32_t>(15, hi * 2) << 4);
    }
}

// The BC4-style alpha half of a BC3 block.
inline void alphaBc3(uint8_t* b) {
    const uint32_t a0 = b[0], a1 = b[1];
    if (std::max(a0, a1) <= 127) {
        b[0] = static_cast<uint8_t>(a0 * 2);
        b[1] = static_cast<uint8_t>(a1 * 2);
        return;
    }
    uint32_t pal[8] = {a0, a1};
    if (a0 > a1) {
        for (int i = 2; i < 8; ++i)
            pal[i] = ((8 - i) * a0 + (i - 1) * a1) / 7;
    } else {
        for (int i = 2; i < 6; ++i)
            pal[i] = ((6 - i) * a0 + (i - 1) * a1) / 5;
        pal[6] = 0;
        pal[7] = 255;
    }
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i)
        bits |= static_cast<uint64_t>(b[2 + i]) << (8 * i);
    uint32_t v[16], mn = 255, mx = 0;
    for (int i = 0; i < 16; ++i) {
        v[i] = dbl(pal[(bits >> (3 * i)) & 7]);
        mn = std::min(mn, v[i]);
        mx = std::max(mx, v[i]);
    }
    uint64_t out = 0;
    if (mx > mn) {
        for (int i = 0; i < 16; ++i) {
            const uint32_t t = ((mx - v[i]) * 7 + (mx - mn) / 2) / (mx - mn);
            out |= static_cast<uint64_t>(t == 0 ? 0 : (t == 7 ? 1 : t + 1)) << (3 * i);
        }
    }
    // a0 > a1 selects the eight-value palette; one value throughout is index 0 of it.
    b[0] = static_cast<uint8_t>(mx);
    b[1] = static_cast<uint8_t>(mx > mn ? mn : (mx > 0 ? mx - 1 : 0));
    for (int i = 0; i < 6; ++i)
        b[2 + i] = static_cast<uint8_t>(out >> (8 * i));
}

// BC7 (modes 4-7 carry alpha; 0-3 are opaque). An endpoint field of `n` bits, with a p-bit when
// `pb` >= 0, is replaced by the field value whose 8-bit expansion is nearest min(255, 2 x its own).
inline uint32_t bc7Get(const uint64_t q[2], int pos, int n) {
    uint32_t v = 0;
    for (int i = 0; i < n; ++i)
        v |= static_cast<uint32_t>((q[(pos + i) >> 6] >> ((pos + i) & 63)) & 1) << i;
    return v;
}
inline void bc7Set(uint64_t q[2], int pos, int n, uint32_t v) {
    for (int i = 0; i < n; ++i) {
        const uint64_t m = 1ull << ((pos + i) & 63);
        q[(pos + i) >> 6] = (v >> i) & 1 ? q[(pos + i) >> 6] | m : q[(pos + i) >> 6] & ~m;
    }
}
inline uint32_t bc7Expand(uint32_t v, int bits) {
    return bits >= 8 ? v : (v << (8 - bits)) | (v >> (2 * bits - 8));
}
// lut[n][p][target]: the n-bit field (p-bit p, or none for p 2) nearest `target`.
inline const uint8_t* bc7Lut(int n, int p) {
    static const auto s = [] {
        std::vector<uint8_t> t(9 * 3 * 256, 0);
        for (int n = 4; n <= 8; ++n)
            for (int p = 0; p < 3; ++p)
                for (int target = 0; target < 256; ++target) {
                    int best = 0, err = 1 << 20;
                    for (int f = 0; f < (1 << n); ++f) {
                        const int e = p == 2 ? static_cast<int>(bc7Expand(f, n))
                                             : static_cast<int>(bc7Expand((f << 1) | p, n + 1));
                        if (std::abs(e - target) < err) {
                            err = std::abs(e - target);
                            best = f;
                        }
                    }
                    t[(n * 3 + p) * 256 + target] = static_cast<uint8_t>(best);
                }
        return t;
    }();
    return s.data() + (n * 3 + p) * 256;
}
inline void bc7Field(uint64_t q[2], int pos, int n, int pbPos) {
    const uint32_t f = bc7Get(q, pos, n);
    const int p = pbPos >= 0 ? static_cast<int>(bc7Get(q, pbPos, 1)) : 2;
    const uint32_t cur = p == 2 ? bc7Expand(f, n) : bc7Expand((f << 1) | p, n + 1);
    bc7Set(q, pos, n, bc7Lut(n, p)[dbl(cur)]);
}
inline void alphaBc7(uint8_t* b) {
    uint64_t q[2];
    std::memcpy(q, b, 16);
    const uint32_t lowByte = static_cast<uint32_t>(q[0] & 0xFF);
    if (!lowByte)
        return;
    int mode = 0;
    while (!((lowByte >> mode) & 1))
        ++mode;
    if (mode < 4)
        return;
    if (mode == 4) {
        // Rotation 1..3 stores alpha in the R/G/B field and that channel in the alpha field.
        static const int pos[4] = {38, 8, 18, 28}, bits[4] = {6, 5, 5, 5};
        const uint32_t rot = bc7Get(q, 5, 2);
        bc7Field(q, pos[rot], bits[rot], -1);
        bc7Field(q, pos[rot] + bits[rot], bits[rot], -1);
    } else if (mode == 5) {
        static const int pos[4] = {50, 8, 22, 36}, bits[4] = {8, 7, 7, 7};
        const uint32_t rot = bc7Get(q, 6, 2);
        bc7Field(q, pos[rot], bits[rot], -1);
        bc7Field(q, pos[rot] + bits[rot], bits[rot], -1);
    } else if (mode == 6) {
        bc7Field(q, 49, 7, 63);
        bc7Field(q, 56, 7, 64);
    } else {
        for (int e = 0; e < 4; ++e)
            bc7Field(q, 74 + 5 * e, 5, 94 + e);
    }
    std::memcpy(b, q, 16);
}

inline void alphaBlocks(Image& img) {
    const size_t blockBytes = img.fmt == bgfx::TextureFormat::BC1 ? 8 : 16;
    if (img.fmt == bgfx::TextureFormat::BC1)
        return;  // 1-bit alpha: 0 and 255 map to themselves
    for (size_t at = 0; at + blockBytes <= img.data.size(); at += blockBytes) {
        uint8_t* b = img.data.data() + at;
        if (img.fmt == bgfx::TextureFormat::BC2)
            alphaBc2(b);
        else if (img.fmt == bgfx::TextureFormat::BC3)
            alphaBc3(b);
        else
            alphaBc7(b);
    }
}

// The 2x2 box-filtered levels below an RGBA8 level 0, down to 1x1.
inline void appendMips(Image& img) {
    uint32_t w = img.w, h = img.h;
    size_t last = 0;
    while (w > 1 || h > 1) {
        const uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
        const size_t at = img.data.size();
        img.data.resize(at + static_cast<size_t>(nw) * nh * 4);
        uint8_t* d = img.data.data();
        for (uint32_t y = 0; y < nh; ++y)
            for (uint32_t x = 0; x < nw; ++x)
                for (int c = 0; c < 4; ++c) {
                    uint32_t sum = 0;
                    for (uint32_t dy = 0; dy < 2; ++dy)
                        for (uint32_t dx = 0; dx < 2; ++dx) {
                            const uint32_t sx = std::min(w - 1, x * 2 + dx), sy = std::min(h - 1, y * 2 + dy);
                            sum += d[last + (static_cast<size_t>(sy) * w + sx) * 4 + c];
                        }
                    d[at + (static_cast<size_t>(y) * nw + x) * 4 + c] = static_cast<uint8_t>((sum + 2) / 4);
                }
        last = at;
        w = nw;
        h = nh;
    }
    img.mips = true;
}

inline bool compressedOk(bgfx::TextureFormat::Enum f) {
    return f == bgfx::TextureFormat::BC1 || f == bgfx::TextureFormat::BC2 || f == bgfx::TextureFormat::BC3 ||
           f == bgfx::TextureFormat::BC7;
}

// The renderer takes `f` as it is. Any thread.
inline bool samples(bgfx::TextureFormat::Enum f) {
#if AOM_DEBUG_TOOLS
    // AOM_TEXTURE_PACK_DECODE=1: as on a graphics chip without block compression, which many phones have; =2: and
    // without ASTC.
    static const int s_decode = [] {
        const char* v = std::getenv("AOM_TEXTURE_PACK_DECODE");
        return v ? std::max(1, std::atoi(v)) : 0;
    }();
    if (s_decode >= (compressedOk(f) ? 1 : 2))
        return false;
#endif
    const bgfx::Caps* const caps = bgfx::getCaps();
    return caps && (caps->formats[f] & BGFX_CAPS_FORMAT_TEXTURE_2D) != 0;
}

// texprep::Item::toAstc of this renderer: the BC formats it does not take, if it takes ASTC.
inline uint32_t toAstc() {
    uint32_t m = 0;
    if (samples(bgfx::TextureFormat::ASTC4x4))
        for (const auto f :
             {bgfx::TextureFormat::BC1, bgfx::TextureFormat::BC2, bgfx::TextureFormat::BC3, bgfx::TextureFormat::BC7})
            m |= samples(f) ? 0 : 1u << f;
    return m;
}

// Reads a PNG or DDS replacement (GSTextureReplacementLoaders.cpp's formats). A BC1/BC2/BC3/BC7 DDS the
// renderer can sample stays compressed, with its own mips; the ones it lacks are made here when they are few,
// and else are those the game keeps for it in `prepared` (texprep; empty: no folder). Until those are there it
// has its first level alone. Where the renderer takes ASTC and not the file's format, it is converted: read from
// `prepared` when it was, else made here, which is slow. Everything else becomes RGBA8 with generated mips.
inline std::shared_ptr<Image> loadImage(const std::string& path, std::string& why,
                                        const std::filesystem::path& prepared) {
    const bgfx::Caps* caps = bgfx::getCaps();
    const uint32_t maxSize = caps ? caps->limits.maxTextureSize : 16384, astc = toAstc();
    if (astc != 0 && !prepared.empty()) {
        texprep::Source s;
        if (std::vector<uint8_t> kept = texprep::readAstc(prepared, u8p(path), astc, s);
            !kept.empty() && s.w <= maxSize && s.h <= maxSize) {
            auto img = std::make_shared<Image>();
            img->fmt = bgfx::TextureFormat::ASTC4x4;
            img->w = s.w;
            img->h = s.h;
            img->mips = true;
            img->data = std::move(kept);
            return img;
        }
    }
    std::ifstream f(u8p(path), std::ios::binary | std::ios::ate);
    if (!f) {
        why = "unreadable";
        return nullptr;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (bytes.size() < 8) {
        why = "short file";
        return nullptr;
    }
    static bx::DefaultAllocator s_alloc;
    auto img = std::make_shared<Image>();
    const bool dds = std::memcmp(bytes.data(), "DDS ", 4) == 0;
    if (dds) {
        bimg::ImageContainer ic;
        bx::Error err;
        if (!bimg::imageParse(ic, bytes.data(), static_cast<uint32_t>(bytes.size()), &err) || ic.m_cubeMap ||
            ic.m_depth > 1 || ic.m_numLayers > 1) {
            why = "DDS not parsed";
            return nullptr;
        }
        img->w = ic.m_width;
        img->h = ic.m_height;
        if (img->w == 0 || img->h == 0 || img->w > maxSize || img->h > maxSize) {
            why = "size";
            return nullptr;
        }
        const auto fmt = static_cast<bgfx::TextureFormat::Enum>(ic.m_format);
        const bool convert = compressedOk(fmt) && (astc >> fmt & 1) != 0;
        if (compressedOk(fmt) && (convert || samples(fmt)) && img->w % 4 == 0 && img->h % 4 == 0) {
            texprep::Source s;
            uint32_t at = 0;
            if (!texprep::blockSource(bytes.data(), bytes.size(), bytes.size(), s, at)) {
                why = "DDS level missing";
                return nullptr;
            }
            const uint8_t* const first = bytes.data() + at;
            if (convert) {
                s.astc = true;
                img->data = texprep::makeLevels(s, first, false);
                img->fmt = bgfx::TextureFormat::ASTC4x4;
                img->mips = true;
                return img;
            }
            img->data.assign(first, first + texprep::ownBytes(s));
            img->fmt = fmt;
            img->mips = true;
            alphaBlocks(*img);
            const std::vector<uint8_t> rest = texprep::restOf(s, bytes, at, prepared, u8p(path));
            img->data.insert(img->data.end(), rest.begin(), rest.end());
            if (rest.size() != texprep::lowerBytes(s)) {
                img->data.resize(texprep::levelBytes(s, 0));
                img->mips = false;
                img->plain = !prepared.empty();
            }
            return img;
        }
        bimg::ImageMip mip;
        if (!bimg::imageGetRawData(ic, 0, 0, bytes.data(), static_cast<uint32_t>(bytes.size()), mip) ||
            ic.m_offset > bytes.size() || mip.m_size > bytes.size() - ic.m_offset) {
            why = "DDS level missing";
            return nullptr;
        }
        img->data.resize(static_cast<size_t>(img->w) * img->h * 4);
        bimg::imageDecodeToRgba8(&s_alloc, img->data.data(), mip.m_data, img->w, img->h, img->w * 4,
                                 static_cast<bimg::TextureFormat::Enum>(mip.m_format));
        // m_hasAlpha is a header flag that writers leave out of block-compressed files; their alpha ends at 0x80, as
        // alphaBlocks leaves it on a renderer that samples them.
        const bool blocks = compressedOk(fmt);
        for (size_t i = 0; i < static_cast<size_t>(img->w) * img->h; ++i) {
            uint8_t& a = img->data[i * 4 + 3];
            a = blocks ? std::min<uint8_t>(a, 0x80) : ic.m_hasAlpha ? a : 0x80;
        }
    } else {
        bx::Error err;
        bimg::ImageContainer* ic = bimg::imageParse(&s_alloc, bytes.data(), static_cast<uint32_t>(bytes.size()),
                                                    bimg::TextureFormat::RGBA8, &err);
        if (!ic) {
            why = "PNG not parsed";
            return nullptr;
        }
        img->w = ic->m_width;
        img->h = ic->m_height;
        bimg::ImageMip mip;
        const bool ok = img->w && img->h && img->w <= maxSize && img->h <= maxSize &&
                        bimg::imageGetRawData(*ic, 0, 0, ic->m_data, ic->m_size, mip) &&
                        mip.m_size >= static_cast<size_t>(img->w) * img->h * 4;
        if (ok)
            img->data.assign(mip.m_data, mip.m_data + static_cast<size_t>(img->w) * img->h * 4);
        bimg::imageFree(ic);
        if (!ok) {
            why = "PNG size";
            return nullptr;
        }
    }
    img->fmt = bgfx::TextureFormat::RGBA8;
    const size_t texels = static_cast<size_t>(img->w) * img->h;
    NtoTexture hi;
    for (size_t i = 0; i < texels && hi.alphaHi.empty(); ++i)
        if (img->data[i * 4 + 3] > 0x80) {
            hi.alphaHi.resize(texels);
            for (size_t j = 0; j < texels; ++j)
                hi.alphaHi[j] = img->data[j * 4 + 3];
        }
    alphaRgba8(img->data.data(), texels);
    appendMips(*img);
    if (!hi.alphaHi.empty()) {
        // Alpha above 0x80 (above 1.0): RGBA16F, as the decoded NTO2 levels (ntohalf::levels).
        hi.width = img->w;
        hi.height = img->h;
        img->data = ntohalf::levels(hi, img->data);
        img->fmt = bgfx::TextureFormat::RGBA16F;
    }
    return img;
}

// ---- the packs folder --------------------------------------------------------------------------
// texture_packs in the data location holds one pack per sub-folder, named by its folder. texture_pack
// holds that name (or, for testing, a full path); empty is off, the original textures.

inline std::filesystem::path packsDir() {
    return ::kernel::platform::dataRoot() / "texture_packs";
}

// The packs a menu lists, by folder name, sorted without regard to case.
inline std::vector<std::string> packNames() {
    namespace fs = std::filesystem;
    std::vector<std::string> names;
    std::error_code ec;
    for (fs::directory_iterator it(packsDir(), ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec) && it->path().filename() != texinstall::kWorkFolder)
            names.push_back(u8s(it->path().filename()));
    auto lower = [](std::string s) {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    std::sort(names.begin(), names.end(),
              [&](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
    return names;
}

// The folder a texture_pack value names.
inline std::filesystem::path packFolder(const std::string& v) {
    const std::filesystem::path p = u8p(v);
    return p.is_absolute() ? p : packsDir() / p;
}

// The texture_pack value in force.
inline std::string& packChoice() {
    static std::string s = [] {
        const char* v = ::kernel::platform::setting("AOM_TEXTURE_PACK");
        return std::string(v ? v : "");
    }();
    return s;
}

// A pack folder's replacements: the folder itself, or SCES-53326/replacements or replacements in it or one level
// down (a pack unpacked with its archive's own folder).
inline std::filesystem::path replacementsRoot(const std::filesystem::path& folder) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<fs::path> tops{folder};
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec))
            tops.push_back(it->path());
    for (const fs::path& top : tops)
        for (const char* sub : {"SCES-53326/replacements", "replacements"})
            if (fs::is_directory(top / u8p(sub), ec))
                return top / u8p(sub);
    return folder;
}

using KeyFiles = std::unordered_map<texpack::Key, std::string, texpack::KeyHash>;

// FileSystem::FindFiles on Windows, recursive: each folder in NTFS order (names upper-cased),
// a sub-folder entered where it sorts. The first file of a key wins (GSTextureReplacements.cpp:388).
inline void scanReplacements(const std::filesystem::path& dir, KeyFiles& into, uint32_t& files, uint32_t& dups,
                             uint32_t& other) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<fs::directory_entry> entries;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        entries.push_back(*it);
    auto upper = [](const fs::path& p) {
        std::wstring s = p.filename().wstring();
        for (wchar_t& c : s)
            c = static_cast<wchar_t>(std::towupper(c));
        return s;
    };
    std::sort(entries.begin(), entries.end(),
              [&](const fs::directory_entry& a, const fs::directory_entry& b) { return upper(a) < upper(b); });
    for (const fs::directory_entry& e : entries) {
        if (e.is_directory(ec)) {
            if (e.path().filename() == texinstall::kPreparedFolder)
                continue;
            scanReplacements(e.path(), into, files, dups, other);
            continue;
        }
        texpack::Key k;
        if (!texpack::replacementFile(u8s(e.path().filename()), k)) {
            ++other;
            continue;
        }
        ++files;
        if (!into.emplace(k, u8s(e.path())).second)
            ++dups;
    }
}

// ---- mods' textures ----------------------------------------------------------
// Each enabled mod's textures/ folder, read once at startup in load order: a later mod's file of a key wins over an
// earlier mod's. Every pack in force draws them over its own files of the same keys, and with no pack they are
// the pack. Empty with no mod.
struct ModTextureResult {
    std::vector<size_t> files;  // keys per folder
    struct Conflict {
        std::string key, winner, loser;
    };
    std::vector<Conflict> conflicts;
};
inline KeyFiles& modTextureFiles() {
    static KeyFiles f;
    return f;
}
inline bool& packStateMade() {
    static bool b = false;
    return b;
}
inline void switchPack(const std::string& v);

// `folders`: (mod id, its textures folder), in load order.
inline ModTextureResult setModTextures(const std::vector<std::pair<std::string, std::filesystem::path>>& folders) {
    ModTextureResult r;
    KeyFiles all;
    std::unordered_map<texpack::Key, std::string, texpack::KeyHash> owner;
    for (const auto& [mod, folder] : folders) {
        KeyFiles one;
        uint32_t files = 0, dups = 0, other = 0;
        const std::filesystem::path root = replacementsRoot(folder);
        scanReplacements(root, one, files, dups, other);
        r.files.push_back(one.size());
        SDL_Log("[mod-textures] %s: %zu keys from %s (%u duplicates dropped, %u other files)", mod.c_str(), one.size(),
                u8s(root).c_str(), dups, other);
        for (auto& [k, path] : one) {
            const auto o = owner.find(k);
            if (o != owner.end() && o->second != mod) {
                r.conflicts.push_back({texpack::keyName(k), mod, o->second});
                SDL_Log("[mod-textures] %s: %s replaces %s's, later in the load order", texpack::keyName(k).c_str(),
                        mod.c_str(), o->second.c_str());
            }
            owner[k] = mod;
            all[k] = path;
        }
    }
    modTextureFiles() = std::move(all);
    if (packStateMade())
        switchPack(packChoice());
    return r;
}

// ---- textures let go ---------------------------------------------------------------------------
// A dropped pack or upscale texture is destroyed 3 frames and 100 ms later, not at once: a draw queued under a held
// tick can still bind it, and until then its idx stays allocated, so no other texture takes it while a late
// release() of it comes in. Main thread.
struct Doomed {
    bgfx::TextureHandle h;
    uint32_t frames, at;
};
inline std::vector<Doomed>& doomed() {
    static std::vector<Doomed> s;
    return s;
}
inline void doom(bgfx::TextureHandle h) {
    doomed().push_back(Doomed{h, 0, SDL_GetTicks()});
}
inline bool isDoomed(bgfx::TextureHandle h) {
    for (const Doomed& d : doomed())
        if (d.h.idx == h.idx)
            return true;
    return false;
}
// Main thread, once a frame after its draws are submitted.
inline void reapDoomed() {
    std::vector<Doomed>& v = doomed();
    const uint32_t now = SDL_GetTicks();
    size_t keep = 0;
    for (Doomed& d : v) {
        if (++d.frames >= 3 && now - d.at >= 100)
            bgfx::destroy(d.h);
        else
            v[keep++] = d;
    }
    v.resize(keep);
}

// ---- the pack ----------------------------------------------------------------------------------

// Of each texture handle a pack made, how many levels lie above the PS2 texture's level 0 (Pack::Use::lodShift), or
// kPlain for a compressed one with its first level alone. 0: neither. Main thread.
inline constexpr float kPlain = -1.0f;
inline std::array<float, 65536>& packLevels() {
    static std::array<float, 65536> s{};
    return s;
}

// The renderer takes block-compressed textures, a pack's own or converted ones, so a pack's are worth preparing.
inline bool drawsBlocks() {
    return samples(bgfx::TextureFormat::BC7) || samples(bgfx::TextureFormat::BC3) || toAstc() != 0;
}

// The files to prepare of a pack that is not in the game yet, as Pack::preparationItems. Any thread.
inline std::vector<texprep::Item> packItems(const std::filesystem::path& folder) {
    std::vector<texprep::Item> items;
    if (!drawsBlocks())
        return items;
    KeyFiles files;
    uint32_t n = 0, dups = 0, other = 0;
    const std::filesystem::path root = replacementsRoot(folder);
    scanReplacements(root, files, n, dups, other);
    for (const auto& f : files)
        if (const std::filesystem::path p = u8p(f.second); texinstall::lower(u8s(p.extension())) == ".dds")
            items.push_back({p, root / texinstall::kPreparedFolder, toAstc()});
    return items;
}

class Pack {
public:
    struct Use {
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        float lodShift = 0.0f;  // log2(replacement size / PS2 size), for a replacement with mips
    };

    // `v`: a texture_pack value; `gen`: the switch that made it the pack in force (0: the first).
    Pack(const std::string& v, uint32_t gen) : m_gen(gen) {
        if (const char* mb = ::kernel::platform::setting("AOM_TEXTURE_PACK_VRAM"); mb && std::atoi(mb) > 0)
            m_budget = static_cast<size_t>(std::atoi(mb)) << 20;
        // Mods' textures go in first, so a pack's own file of the same key is the duplicate dropped.
        m_files = modTextureFiles();
        if (!m_files.empty())
            SDL_Log("[texpack] %zu keys from mods", m_files.size());
        if (!v.empty())
            addPack(v);
    }
    // Main thread, with the renderer up; the first call starts the preparation of the pack's files. `go`: its go.
    void prepareLevels(bool go) {
        if (m_asked)
            return;
        m_asked = true;
        if (std::vector<texprep::Item> items = preparationItems(); !items.empty())
            m_preparation = texprep::startPreparation(std::move(items), go);
    }
    // None is started, and an ended one is done with.
    void skipPreparation() {
        m_asked = true;
        m_preparation.reset();
    }
    // Null when the pack has no file that may need one.
    const std::shared_ptr<texprep::Preparation>& preparation() const { return m_preparation; }
    uint32_t gen() const { return m_gen; }
    bool on() const { return !m_files.empty(); }
    const std::string* file(const texpack::Key& k) const {
        const auto it = m_files.find(k);
        return it == m_files.end() ? nullptr : &it->second;
    }

    bool resident(const texpack::Key& k, uint32_t flags) {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_gpu.count(Slot{k, flags}) != 0;
    }

    // Any thread: the image of a key the pack has, unless it is already a texture.
    std::shared_ptr<const Image> load(const texpack::Key& k, uint32_t flags) {
        const std::string* path = file(k);
        if (!path || resident(k, flags))
            return nullptr;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_failed.count(k))
                return nullptr;
        }
        std::string why;
        std::shared_ptr<Image> img = loadImage(*path, why, preparedFolder(*path));
        if (!img) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_failed.insert(k).second)
                SDL_Log("[texpack] cannot load %s: %s", path->c_str(), why.c_str());
        }
        return img;
    }

    // Main thread: the texture of key `k` (created from `img`, or loaded now), one reference more.
    Use acquire(const texpack::Key& k, uint32_t flags, uint32_t ps2W, uint32_t ps2H, std::shared_ptr<const Image> img) {
        Use u;
        const Slot slot{k, flags};
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            const auto it = m_gpu.find(slot);
            if (it != m_gpu.end()) {
                ++it->second.refs;
                it->second.lastUse = ++m_clock;
                u.h = it->second.h;
                u.lodShift = it->second.lodShift;
                return u;
            }
        }
        if (!img)
            img = load(k, flags);
        if (!img)
            return u;
        const size_t bytes = img->data.size();
        if (!makeRoom(bytes)) {
            if (++m_refused <= 8 || (m_refused & 63) == 0)
                SDL_Log("[texpack] over the %zu MB budget: %s drawn as the original (%u refused)", m_budget >> 20,
                        texpack::keyName(k).c_str(), m_refused);
            return u;
        }
        using Ref = std::shared_ptr<const Image>;
        const bgfx::Memory* mem = bgfx::makeRef(
            img->data.data(), static_cast<uint32_t>(bytes), [](void*, void* ref) { delete static_cast<Ref*>(ref); },
            new Ref(img));
        u.h = bgfx::createTexture2D(static_cast<uint16_t>(img->w), static_cast<uint16_t>(img->h), img->mips, 1,
                                    img->fmt, flags, mem);
        if (!bgfx::isValid(u.h))
            return u;
        if (img->fmt == bgfx::TextureFormat::RGBA16F)
            ntohalf::handles().insert(u.h.idx);
        const float sx = static_cast<float>(img->w) / std::max(1u, ps2W),
                    sy = static_cast<float>(img->h) / std::max(1u, ps2H);
        u.lodShift = img->mips ? std::max(0.0f, std::log2(std::max(sx, sy))) : 0.0f;
        packLevels()[u.h.idx] = img->plain ? kPlain : u.lodShift;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_gpu[slot] = Resident{u.h, bytes, 1, ++m_clock, u.lodShift};
        m_byHandle[u.h.idx] = slot;
        // Under the PS2 size: SpriteBackend::draw reads a sprite atlas's size from this registry.
        registerLoadedTexture("pack_" + texpack::keyName(k), u.h, ps2W, ps2H, "texture-pack");
        m_used += bytes;
        ++m_uploaded;
        SDL_Log("[texpack] hit %s -> %s %ux%u %s (PS2 %ux%u, %zu MB resident, %u textures)",
                texpack::keyName(k).c_str(), relPath(k).c_str(), img->w, img->h,
                bimg::getName(static_cast<bimg::TextureFormat::Enum>(img->fmt)), ps2W, ps2H, m_used >> 20, m_uploaded);
        return u;
    }

    // Main thread: one reference less; true when `h` is a pack texture.
    bool release(bgfx::TextureHandle h) {
        if (!bgfx::isValid(h))
            return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto s = m_byHandle.find(h.idx);
        if (s == m_byHandle.end())
            return false;
        const auto it = m_gpu.find(s->second);
        if (it != m_gpu.end() && it->second.refs > 0)
            --it->second.refs;
        if (m_retired && it != m_gpu.end() && it->second.refs == 0)
            drop(it);
        return true;
    }

    // Main thread, once another pack is in force: frees the textures nothing draws now, and each
    // other one as it is let go. True when none is left.
    bool retire() {
        if (m_preparation)
            m_preparation->cancel = true;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_retired = true;
        for (auto it = m_gpu.begin(); it != m_gpu.end();)
            it = it->second.refs == 0 ? drop(it) : std::next(it);
        return m_gpu.empty();
    }
    bool empty() {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_gpu.empty();
    }

    // The unique keys looked up and how many the pack has, logged as they grow.
    void count(const texpack::Key& k) {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_seen.insert(k).second)
            return;
        if (file(k))
            ++m_hits;
        const size_t n = m_seen.size();
        if (n <= 16 || (n & 63) == 0)
            SDL_Log("[texpack] %zu unique textures looked up, %u in the pack, %zu not", n, m_hits, n - m_hits);
    }

private:
    struct Slot {
        texpack::Key k;
        uint32_t flags;
        bool operator==(const Slot& o) const { return k == o.k && flags == o.flags; }
    };
    struct SlotHash {
        size_t operator()(const Slot& s) const { return texpack::KeyHash{}(s.k) ^ (s.flags * 0x9E3779B9u); }
    };
    struct Resident {
        bgfx::TextureHandle h;
        size_t bytes;
        uint32_t refs;
        uint64_t lastUse;
        float lodShift;
    };

    void addPack(const std::string& v) {
        namespace fs = std::filesystem;
        const fs::path root = replacementsRoot(packFolder(v));
        std::error_code ec;
        if (!fs::is_directory(root, ec)) {
            SDL_Log("[texpack] texture_pack: no folder %s", u8s(root).c_str());
            return;
        }
        m_root = root;
        uint32_t files = 0, dups = 0, other = 0;
        const size_t mods = m_files.size();
        scanReplacements(root, m_files, files, dups, other);
        SDL_Log("[texpack] %s: %u replacement files, %zu keys (%u duplicates dropped, %u other files), "
                "budget %zu MB",
                u8s(root).c_str(), files, m_files.size() - mods, dups, other, m_budget >> 20);
    }

    // Where the smaller levels of `file` are kept. Empty for a mod's texture: a mod's folder is its author's.
    std::filesystem::path preparedFolder(const std::string& file) const {
        const std::string root = u8s(m_root);
        return root.empty() || file.compare(0, root.size(), root) != 0 ? std::filesystem::path()
                                                                       : m_root / texinstall::kPreparedFolder;
    }
    std::vector<texprep::Item> preparationItems() const {
        std::vector<texprep::Item> items;
        if (!drawsBlocks())
            return items;
        for (const auto& f : m_files) {
            const std::filesystem::path p = u8p(f.second), to = preparedFolder(f.second);
            if (!to.empty() && texinstall::lower(u8s(p.extension())) == ".dds")
                items.push_back({p, to, toAstc()});
        }
        return items;
    }

    std::string relPath(const texpack::Key& k) const {
        const std::string* p = file(k);
        if (!p)
            return {};
        if (m_root.empty())
            return *p;
        std::error_code ec;
        const std::filesystem::path r = std::filesystem::relative(u8p(*p), m_root, ec);
        return ec ? *p : u8s(r);
    }

    // Frees textures nothing draws, oldest first, until `bytes` more fit the budget.
    bool makeRoom(size_t bytes) {
        std::lock_guard<std::mutex> lock(m_mutex);
        while (m_used + bytes > m_budget) {
            auto victim = m_gpu.end();
            for (auto it = m_gpu.begin(); it != m_gpu.end(); ++it)
                if (it->second.refs == 0 && (victim == m_gpu.end() || it->second.lastUse < victim->second.lastUse))
                    victim = it;
            if (victim == m_gpu.end())
                return false;
            drop(victim);
        }
        return true;
    }

    // Under m_mutex.
    std::unordered_map<Slot, Resident, SlotHash>::iterator
    drop(std::unordered_map<Slot, Resident, SlotHash>::iterator it) {
        unregisterLoadedTexture(it->second.h);
        ntohalf::forget(it->second.h);
        doom(it->second.h);
        packLevels()[it->second.h.idx] = 0.0f;
        m_byHandle.erase(it->second.h.idx);
        m_used -= it->second.bytes;
        return m_gpu.erase(it);
    }

    std::filesystem::path m_root;
    std::shared_ptr<texprep::Preparation> m_preparation;
    bool m_asked = false;
    std::unordered_map<texpack::Key, std::string, texpack::KeyHash> m_files;
    std::mutex m_mutex;
    std::unordered_map<Slot, Resident, SlotHash> m_gpu;
    std::unordered_map<uint16_t, Slot> m_byHandle;
    std::unordered_set<texpack::Key, texpack::KeyHash> m_failed, m_seen;
    size_t m_budget = static_cast<size_t>(2048) << 20, m_used = 0;
    uint64_t m_clock = 0;
    uint32_t m_uploaded = 0, m_refused = 0, m_hits = 0;
    uint32_t m_gen = 0;
    bool m_retired = false;
};

// ---- debug dump (AOM_TEXTURE_DUMP=<dir>) -------------------------------------------------------
// Each key once, as PCSX2 names a dump: <key>.png (level 0, alpha back on the PS2 scale, so a dump is
// a pack template), the NTO2 bytes as <key>.nto, and a manifest.txt line.
inline const std::string& dumpDir() {
    static const std::string s = [] {
        const char* d = std::getenv("AOM_TEXTURE_DUMP");
        std::string r = d ? d : "";
        if (!r.empty()) {
            std::error_code ec;
            std::filesystem::create_directories(u8p(r), ec);
            if (r.back() != '/' && r.back() != '\\')
                r += '/';
        }
        return r;
    }();
    return s;
}

// ---- texture_upscale ---------------------------------------------------------------------------
// A decode the pack has no file for is drawn from texture_upscale::upscaleChain of its levels. The
// result is cached in memory by (key, edges) under the mode in force (the key holds the live CLUT's
// hash, so each palette of an animated texture is upscaled once), and its texture is kept by (key,
// edges, sampler flags) like a pack's. A model decode upscales on its worker thread; a main-thread
// decode queues the upscale on a background thread and draws the original until it is done.

struct UpMode {
    texture_upscale::Method method = texture_upscale::Method::Xbrz;
    int scale = 0;  // 0: off
    bool on() const { return scale >= 2; }
};

// "" or "0": off; xbrz2 .. xbrz6; lanczos2, lanczos4.
inline UpMode parseUpMode(const std::string& v) {
    std::string t;
    for (char c : v)
        if (!std::isspace(static_cast<unsigned char>(c)))
            t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    UpMode m;
    if (t.size() == 5 && t.compare(0, 4, "xbrz") == 0 && t[4] >= '2' && t[4] <= '6') {
        m.scale = t[4] - '0';
    } else if (t == "lanczos2" || t == "lanczos4") {
        m.method = texture_upscale::Method::Lanczos;
        m.scale = t[7] - '0';
    } else if (!t.empty() && t != "0") {
        SDL_Log("[texupscale] texture_upscale=%s is not one of xbrz2..xbrz6, lanczos2, lanczos4: off", v.c_str());
    }
    return m;
}
inline std::string upModeName(const UpMode& m) {
    if (!m.on())
        return "off";
    return (m.method == texture_upscale::Method::Lanczos ? "lanczos" : "xbrz") + std::to_string(m.scale);
}

// The texture_upscale and texture_upscale_sprites values in force.
inline std::string& upscaleChoice() {
    static std::string s = [] {
        const char* v = ::kernel::platform::setting("AOM_TEXTURE_UPSCALE");
        return std::string(v ? v : "");
    }();
    return s;
}
inline bool& upscaleSpritesChoice() {
    static bool b = [] {
        const char* v = ::kernel::platform::setting("AOM_TEXTURE_UPSCALE_SPRITES");
        return v && std::atoi(v) == 1;
    }();
    return b;
}

// What a decode site gives the upscale: its levels as ModelRenderer::ntoTextureChain makes them (or
// level 0 alone), and the GS CLAMP of its draws. RGBA8 only: a decode with GS alpha above 0x80
// (RGBA16F, ntohalf) passes none and draws unupscaled.
struct UpSrc {
    const uint8_t* chain = nullptr;
    size_t bytes = 0;
    uint32_t w = 0, h = 0;
    texture_upscale::Edge u = texture_upscale::Edge::Repeat, v = texture_upscale::Edge::Repeat;
    bool now = false;     // upscale on this thread (a model's worker); else on the background thread
    bool sprite = false;  // a sprite atlas: only with texture_upscale_sprites
};
inline texture_upscale::Edge edgeOf(uint32_t wm) {
    return wm == 1 || wm == 2 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat;
}

struct UpKey {
    texpack::Key k;
    uint8_t edges = 0;  // bit 0: U clamps, bit 1: V clamps
    bool operator==(const UpKey& o) const { return k == o.k && edges == o.edges; }
};
struct UpKeyHash {
    size_t operator()(const UpKey& u) const { return texpack::KeyHash{}(u.k) ^ (u.edges * 0x9E3779B9u); }
};
struct UpImage {
    std::vector<uint8_t> chain;  // every level, level 0 at w x h
    uint32_t w = 0, h = 0, ps2W = 0, ps2H = 0, lodOffset = 0;
};

// The host levels above the PS2 level 0 of each texture handle the upscaler made (0: none). Main thread.
inline std::array<uint8_t, 65536>& upLevels() {
    static std::array<uint8_t, 65536> s{};
    return s;
}
// `h` is an upscale: every alpha it holds is one of its source levels' (texture_upscale::upscaleChain).
inline bool isUpscale(bgfx::TextureHandle h) {
    return bgfx::isValid(h) && upLevels()[h.idx] != 0;
}

class Upscaler;
// The background thread for main-thread decodes; low priority, never stopped (it is left running at exit).
struct UpJob {
    std::weak_ptr<Upscaler> owner;
    UpKey key;
    std::shared_ptr<const std::vector<uint8_t>> chain;
    uint32_t w = 0, h = 0;
};
struct UpWorker {
    std::mutex m;
    std::condition_variable cv;
    std::deque<UpJob> q;
    static UpWorker& get();
};

class Upscaler : public std::enable_shared_from_this<Upscaler> {
public:
    Upscaler(UpMode m, bool sprites, uint32_t gen) : mode(m), sprites(sprites), gen(gen) {}
    const UpMode mode;
    const bool sprites;
    const uint32_t gen;
    std::atomic<bool> retired{false};

    std::shared_ptr<const UpImage> find(const UpKey& k) {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto it = m_cpu.find(k);
        if (it == m_cpu.end())
            return nullptr;
        it->second.lastUse = ++m_clock;
        return it->second.img;
    }

    // Any thread: upscales `chain` now with `threads` xBRZ slices, and caches the result.
    std::shared_ptr<const UpImage> make(const UpKey& k, const uint8_t* chain, size_t bytes, uint32_t w, uint32_t h,
                                        unsigned threads) {
        const uint64_t t0 = SDL_GetPerformanceCounter();
        texture_upscale::UpscaledChain r = texture_upscale::upscaleChain(
            chain, bytes, w, h, mode.scale, k.edges & 1 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat,
            k.edges & 2 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat, threads, mode.method);
        const uint64_t us = (SDL_GetPerformanceCounter() - t0) * 1000000 / SDL_GetPerformanceFrequency();
        if (r.chain.empty())
            return nullptr;
        auto img = std::make_shared<UpImage>();
        img->chain = std::move(r.chain);
        img->w = r.width;
        img->h = r.height;
        img->ps2W = w;
        img->ps2H = h;
        img->lodOffset = r.lodOffset;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_burstUs += us;
        ++m_burstN;
        m_burstLast = SDL_GetTicks();
        if (SDL_ThreadID() == m_mainThread)
            m_burstMainUs += us;
        const auto it = m_cpu.find(k);
        if (it != m_cpu.end())
            return it->second.img;
        while (!m_cpu.empty() && m_cpuBytes + img->chain.size() > kCpuBudget) {
            auto victim = m_cpu.begin();
            for (auto e = m_cpu.begin(); e != m_cpu.end(); ++e)
                if (e->second.lastUse < victim->second.lastUse)
                    victim = e;
            m_cpuBytes -= victim->second.img->chain.size();
            m_cpu.erase(victim);
        }
        m_cpuBytes += img->chain.size();
        m_cpu[k] = Cpu{img, ++m_clock};
        return img;
    }

    // Main thread: queues `make` on the background thread, unless it is cached or queued. A texture's
    // older CLUT still waiting is dropped: a fade asks for a new palette every frame.
    void request(const UpKey& k, const std::shared_ptr<const std::vector<uint8_t>>& chain, uint32_t w, uint32_t h) {
        if (!chain || find(k))
            return;
        UpWorker& wk = UpWorker::get();
        {
            std::lock_guard<std::mutex> lock(wk.m);
            for (auto it = wk.q.begin(); it != wk.q.end();) {
                const std::shared_ptr<Upscaler> o = it->owner.lock();
                if (o.get() == this && it->key == k)
                    return;
                const bool stale =
                    !o || o->retired || (o.get() == this && it->key.k.tex == k.k.tex && it->key.edges == k.edges);
                it = stale ? wk.q.erase(it) : std::next(it);
            }
            wk.q.push_back(UpJob{weak_from_this(), k, chain, w, h});
        }
        wk.cv.notify_one();
    }

    // Any thread: true while a texture of `k` is resident, so a rebuilt model need not upscale again.
    bool onGpu(const UpKey& k) {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_onGpu.count(k) != 0;
    }

    // Main thread: the texture of an upscale, one reference more; invalid past the VRAM budget, or
    // when it is not resident and `img` is null.
    bgfx::TextureHandle acquire(const UpKey& k, uint32_t flags, const std::shared_ptr<const UpImage>& img) {
        const Slot slot{k, flags};
        const auto it = m_gpu.find(slot);
        if (it != m_gpu.end()) {
            if (it->second.refs++ == 0) {
                m_idleBytes -= it->second.bytes;
                --m_idleCount;
            }
            it->second.lastUse = ++m_gpuClock;
            return it->second.h;
        }
        if (!img)
            return BGFX_INVALID_HANDLE;
        if (!makeRoom(img->chain.size())) {
            if (++m_refused <= 8 || (m_refused & 63) == 0)
                SDL_Log("[texupscale] over the %zu MB / %zu texture budget: %s drawn as the original (%u refused)",
                        kGpuBudget >> 20, kMaxResident, texpack::keyName(k.k).c_str(), m_refused);
            return BGFX_INVALID_HANDLE;
        }
        using Ref = std::shared_ptr<const UpImage>;
        const bgfx::Memory* mem = bgfx::makeRef(
            img->chain.data(), static_cast<uint32_t>(img->chain.size()),
            [](void*, void* ref) { delete static_cast<Ref*>(ref); }, new Ref(img));
        const bgfx::TextureHandle h =
            bgfx::createTexture2D(static_cast<uint16_t>(img->w), static_cast<uint16_t>(img->h), true, 1,
                                  bgfx::TextureFormat::RGBA8, flags, mem);
        if (!bgfx::isValid(h))
            return h;
        m_gpu[slot] = Resident{h, img->chain.size(), 1, ++m_gpuClock};
        m_byHandle[h.idx] = slot;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            ++m_onGpu[k];
        }
        upLevels()[h.idx] = static_cast<uint8_t>(img->lodOffset);
        // Under the PS2 size: SpriteBackend::draw reads a sprite atlas's size from this registry.
        registerLoadedTexture("upscale_" + texpack::keyName(k.k), h, img->ps2W, img->ps2H, "texture-upscale");
        m_gpuBytes += img->chain.size();
        ++m_uploaded;
        return h;
    }

    // Main thread: one reference less; true when `h` is an upscaled texture.
    bool release(bgfx::TextureHandle h) {
        if (!bgfx::isValid(h))
            return false;
        const auto s = m_byHandle.find(h.idx);
        if (s == m_byHandle.end())
            return false;
        const auto it = m_gpu.find(s->second);
        if (it != m_gpu.end() && it->second.refs > 0 && --it->second.refs == 0) {
            m_idleBytes += it->second.bytes;
            ++m_idleCount;
        }
        if (retired && it != m_gpu.end() && it->second.refs == 0)
            drop(it);
        return true;
    }

    // Main thread, once a frame: frees the textures nothing draws, oldest first, past kIdleBudget or kIdleMax.
    // Without it they stay resident up to kGpuBudget for the rest of the run, a return to the title included.
    void trimIdle() {
        while ((m_idleBytes > kIdleBudget || m_idleCount > kIdleMax) && dropOldestIdle()) {
        }
    }

    // Main thread, once another mode is in force: as Pack::retire.
    bool retire() {
        retired = true;
        for (auto it = m_gpu.begin(); it != m_gpu.end();)
            it = it->second.refs == 0 ? drop(it) : std::next(it);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_cpu.clear();
        m_cpuBytes = 0;
        return m_gpu.empty();
    }
    bool empty() const { return m_gpu.empty(); }

    // Main thread, once a frame: a burst of upscales (a stage load) is logged once none has run for 2 s.
    void report() {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_mainThread == 0)
            m_mainThread = SDL_ThreadID();
        if (m_burstN == 0 || SDL_GetTicks() - m_burstLast < 2000)
            return;
        SDL_Log("[texupscale] %s: %u textures upscaled in %.1f ms of CPU (%.1f ms on the draw thread); %zu MB cached, "
                "%zu MB of textures (%u made in all)",
                upModeName(mode).c_str(), m_burstN, m_burstUs / 1000.0, m_burstMainUs / 1000.0, m_cpuBytes >> 20,
                m_gpuBytes >> 20, m_uploaded);
        m_burstN = 0;
        m_burstUs = m_burstMainUs = 0;
        if (texture_upscale::verifyOn()) {
            const texture_upscale::VerifyCounts& v = texture_upscale::verifyCounts();
            SDL_Log("[texupscale-verify] %u textures compared, %u differ (scalar passes %.1f ms, SIMD %.1f ms)",
                    v.compared.load(), v.differ.load(), v.scalarUs.load() / 1000.0, v.simdUs.load() / 1000.0);
        }
    }

private:
    static constexpr size_t kCpuBudget = static_cast<size_t>(512) << 20;
    static constexpr size_t kGpuBudget = static_cast<size_t>(1024) << 20;
    static constexpr size_t kIdleBudget = static_cast<size_t>(256) << 20;
    // bgfx has 16384 texture handles (BGFX_CONFIG_MAX_TEXTURES, CMakeLists.txt); the upscales keep at most 2048.
    static constexpr size_t kMaxResident = 2048, kIdleMax = 512;
    struct Cpu {
        std::shared_ptr<const UpImage> img;
        uint64_t lastUse;
    };
    struct Slot {
        UpKey k;
        uint32_t flags;
        bool operator==(const Slot& o) const { return k == o.k && flags == o.flags; }
    };
    struct SlotHash {
        size_t operator()(const Slot& s) const { return UpKeyHash{}(s.k) ^ (s.flags * 0x85EBCA6Bu); }
    };
    struct Resident {
        bgfx::TextureHandle h;
        size_t bytes;
        uint32_t refs;
        uint64_t lastUse;
    };
    bool makeRoom(size_t bytes) {
        while (m_gpuBytes + bytes > kGpuBudget || m_gpu.size() >= kMaxResident)
            if (!dropOldestIdle())
                return false;
        return true;
    }
    bool dropOldestIdle() {
        auto victim = m_gpu.end();
        for (auto it = m_gpu.begin(); it != m_gpu.end(); ++it)
            if (it->second.refs == 0 && (victim == m_gpu.end() || it->second.lastUse < victim->second.lastUse))
                victim = it;
        if (victim == m_gpu.end())
            return false;
        drop(victim);
        return true;
    }
    std::unordered_map<Slot, Resident, SlotHash>::iterator
    drop(std::unordered_map<Slot, Resident, SlotHash>::iterator it) {
        upLevels()[it->second.h.idx] = 0;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            const auto g = m_onGpu.find(it->first.k);
            if (g != m_onGpu.end() && --g->second == 0)
                m_onGpu.erase(g);
        }
        unregisterLoadedTexture(it->second.h);
        doom(it->second.h);
        m_byHandle.erase(it->second.h.idx);
        m_gpuBytes -= it->second.bytes;
        if (it->second.refs == 0) {
            m_idleBytes -= it->second.bytes;
            --m_idleCount;
        }
        return m_gpu.erase(it);
    }

    std::mutex m_mutex;  // m_cpu and the burst counts; the GPU side is the main thread's
    std::unordered_map<UpKey, Cpu, UpKeyHash> m_cpu;
    std::unordered_map<UpKey, uint32_t, UpKeyHash> m_onGpu;  // resident textures per key (one per sampler flags)
    size_t m_cpuBytes = 0;
    uint64_t m_clock = 0;
    uint64_t m_burstUs = 0, m_burstMainUs = 0;
    uint32_t m_burstN = 0, m_burstLast = 0;
    SDL_threadID m_mainThread = 0;
    std::unordered_map<Slot, Resident, SlotHash> m_gpu;
    std::unordered_map<uint16_t, Slot> m_byHandle;
    size_t m_gpuBytes = 0, m_idleBytes = 0, m_idleCount = 0;  // idle: resident with no reference
    uint64_t m_gpuClock = 0;
    uint32_t m_uploaded = 0, m_refused = 0;
};

inline UpWorker& UpWorker::get() {
    static UpWorker* s = [] {
        auto* w = new UpWorker;  // never freed: the thread outlives static destruction
        std::thread([w] {
            SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
            const unsigned threads = std::max(1u, std::thread::hardware_concurrency() / 4);
            for (;;) {
                UpJob job;
                {
                    std::unique_lock<std::mutex> lk(w->m);
                    w->cv.wait(lk, [w] { return !w->q.empty(); });
                    job = std::move(w->q.front());
                    w->q.pop_front();
                }
                const std::shared_ptr<Upscaler> o = job.owner.lock();
                if (o && !o->retired && !o->find(job.key))
                    o->make(job.key, job.chain->data(), job.chain->size(), job.w, job.h, threads);
            }
        }).detach();
        return w;
    }();
    return *s;
}

// ---- gen_mips ----------------------------------------------------------------------------------
// A draw whose TEX1 gives MXL 0 samples level 0 at every distance, so a far surface minifies its
// texture many-fold and the pattern crawls as it moves. gen_mips = 1 gives the model and cloth decodes
// of one level a host chain down to 1x1 (genChain), and those draws take the level from the pixel's
// footprint (genMipsDraw). Off: nothing here runs and every texture is created as before.
inline std::atomic<bool>& genMipsFlag() {
    static std::atomic<bool> b{[] {
        const char* v = ::kernel::platform::setting("AOM_GEN_MIPS");
        return v && std::atoi(v) == 1;
    }()};
    return b;
}
inline bool genMipsOn() {
    return genMipsFlag().load(std::memory_order_acquire);
}

// `level0` (w x h RGBA8) and every level below it to 1x1, each texel the mean of its 2x2 with colour
// weighted by alpha: a transparent texel adds no colour, so a blended edge keeps its own.
inline std::vector<uint8_t> genChain(const std::vector<uint8_t>& level0, uint32_t w, uint32_t h) {
    std::vector<uint8_t> chain(level0);
    if (level0.size() != static_cast<size_t>(w) * h * 4)
        return chain;
    size_t last = 0;
    while (w > 1 || h > 1) {
        const uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
        const size_t at = chain.size();
        chain.resize(at + static_cast<size_t>(nw) * nh * 4);
        for (uint32_t y = 0; y < nh; ++y)
            for (uint32_t x = 0; x < nw; ++x) {
                uint32_t a = 0, c[3] = {0, 0, 0}, plain[3] = {0, 0, 0};
                for (uint32_t dy = 0; dy < 2; ++dy)
                    for (uint32_t dx = 0; dx < 2; ++dx) {
                        const uint8_t* s = &chain[last + (static_cast<size_t>(std::min(h - 1, y * 2 + dy)) * w +
                                                          std::min(w - 1, x * 2 + dx)) *
                                                             4];
                        a += s[3];
                        for (int k = 0; k < 3; ++k) {
                            c[k] += s[k] * s[3];
                            plain[k] += s[k];
                        }
                    }
                uint8_t* d = &chain[at + (static_cast<size_t>(y) * nw + x) * 4];
                for (int k = 0; k < 3; ++k)
                    d[k] = static_cast<uint8_t>(a ? (c[k] + a / 2) / a : (plain[k] + 2) / 4);
                d[3] = static_cast<uint8_t>((a + 2) / 4);
            }
        last = at;
        w = nw;
        h = nh;
    }
    return chain;
}

// ---- the pack in force -------------------------------------------------------------------------
// A switch puts a new Pack in force at the end of a frame; the old one lives on, retired, until
// every texture drawn from it is let go. Each owner of textures rebuilds them on its first use
// after the switch, seeing generation() change.
struct PackState {
    std::mutex m;
    std::shared_ptr<Pack> cur;
    std::vector<std::shared_ptr<Pack>> retired;
    std::shared_ptr<Upscaler> up;  // as `cur`, for texture_upscale
    std::vector<std::shared_ptr<Upscaler>> retiredUp;
    std::atomic<uint32_t> gen{0}, upGen{0}, mipGen{0};
    std::atomic<bool> on{false}, anyRetired{false};
    std::string request;  // main thread
    bool requested = false, upRequested = false, mipRequested = false;
    std::shared_ptr<Pack> next;                   // main thread: chosen, and in force once its preparation has ended
    std::string inForce;                          // main thread: the choice `cur` was made from
    std::shared_ptr<texprep::Preparation> ended;  // main thread: the last one that ended, since the last choice
    PackState() {
        packStateMade() = true;
        texinstall::cleanAtStart(packsDir());
        std::string list;
        for (const std::string& n : packNames())
            list += (list.empty() ? "" : ", ") + n;
        if (!list.empty() || !packChoice().empty())
            SDL_Log("[texpack] packs: %s", list.empty() ? "(none)" : list.c_str());
        inForce = packChoice();
        cur = std::make_shared<Pack>(inForce, 0);
        up = std::make_shared<Upscaler>(parseUpMode(upscaleChoice()), upscaleSpritesChoice(), 0);
        if (up->mode.on())
            SDL_Log("[texupscale] texture_upscale %s, sprites %s", upModeName(up->mode).c_str(),
                    up->sprites ? "on" : "off");
        if (genMipsOn())
            SDL_Log("[genmips] gen_mips on");
        on = cur->on() || up->mode.on() || !dumpDir().empty();
    }
};
inline PackState& packState() {
    static PackState s;
    return s;
}
inline std::shared_ptr<Pack> currentPack() {
    PackState& s = packState();
    std::lock_guard<std::mutex> lock(s.m);
    return s.cur;
}
inline std::shared_ptr<Upscaler> currentUpscaler() {
    PackState& s = packState();
    std::lock_guard<std::mutex> lock(s.m);
    return s.up;
}
// Changes when the pack or the upscale mode in force changes.
inline uint32_t generation() {
    PackState& s = packState();
    return s.gen.load(std::memory_order_acquire) + s.upGen.load(std::memory_order_acquire) +
           s.mipGen.load(std::memory_order_acquire);
}

// Main thread, between frames: puts `next`, made from the choice `v`, in force.
inline void putInForce(std::shared_ptr<Pack> next, const std::string& v) {
    PackState& s = packState();
    if (s.next && s.next != next && s.next->preparation())
        s.next->preparation()->cancel = true;
    s.next.reset();
    {
        std::lock_guard<std::mutex> lock(s.m);
        if (!s.cur->retire())
            s.retired.push_back(s.cur);
        s.cur = next;
        s.anyRetired = !s.retired.empty() || !s.retiredUp.empty();
    }
    s.inForce = v;
    s.on = next->on() || s.up->mode.on() || !dumpDir().empty();
    s.gen.store(next->gen(), std::memory_order_release);
    SDL_Log("[texpack] texture_pack now %s (switch %u)", v.empty() ? "off" : v.c_str(), next->gen());
}

// Main thread, between frames: puts the pack `v` names (empty: none) in force.
inline void switchPack(const std::string& v) {
    putInForce(std::make_shared<Pack>(v, packState().gen.load() + 1), v);
}

inline void savePackChoice(const std::string& v) {
    packChoice() = v;
    ::kernel::platform::SettingsBackend::get().save("texture_pack", v);
}

// Main thread, between frames. A pack chosen in a menu is prepared before it is put in force, and the one before it is
// drawn meanwhile; the player's Cancel goes back to that one. The pack in force at the start is drawn unprepared until
// the title menu lets its preparation go (gamecore/ui/texture_pack_prepare_backend.h); its textures are then made
// again, or on a Cancel it is turned off.
inline void stepPreparation() {
    const auto givenUp = [](const texprep::Preparation& p) { return p.discard && p.why == texinstall::Why::Cancelled; };
    PackState& s = packState();
    if (s.requested) {
        s.requested = false;
        s.ended.reset();
        if (s.next && s.next->preparation())
            s.next->preparation()->cancel = true;
        s.next = std::make_shared<Pack>(s.request, s.gen.load() + 1);
        s.next->prepareLevels(true);
    }
    if (s.next) {
        const auto p = s.next->preparation();
        if (!p || p->finished) {
            s.ended = p;
            s.next->skipPreparation();
            if (p && givenUp(*p)) {
                s.next.reset();
                savePackChoice(s.inForce);
                SDL_Log("[texpack] texture_pack stays %s", s.inForce.empty() ? "off" : s.inForce.c_str());
            } else {
                putInForce(s.next, packChoice());
            }
        }
        return;
    }
    s.cur->prepareLevels(false);
    if (const auto p = s.cur->preparation(); p && p->finished) {
        s.ended = p;
        s.cur->skipPreparation();
        if (givenUp(*p))
            savePackChoice("");
        else if (p->made == 0)
            return;
        auto again = std::make_shared<Pack>(packChoice(), s.gen.load() + 1);
        again->skipPreparation();
        putInForce(std::move(again), packChoice());
    }
}

// Main thread: the preparation of the pack chosen, until it has ended; else null. packRequested: a choice of setPack is
// not in force yet. endedPreparation: the last one that ended since then; may be null.
inline std::shared_ptr<texprep::Preparation> endedPreparation() {
    return packState().ended;
}
inline std::shared_ptr<texprep::Preparation> packPreparation() {
    PackState& s = packState();
    const auto p = s.requested ? nullptr : s.next ? s.next->preparation() : s.cur->preparation();
    return p && !p->finished ? p : nullptr;
}
inline bool packRequested() {
    return packState().requested || packState().next;
}

// Main thread, between frames: puts the upscale mode `v` names in force, sprites or not.
inline void switchUpscale(const std::string& v, bool sprites) {
    PackState& s = packState();
    auto next = std::make_shared<Upscaler>(parseUpMode(v), sprites, s.upGen.load() + 1);
    {
        std::lock_guard<std::mutex> lock(s.m);
        if (!s.up->retire())
            s.retiredUp.push_back(s.up);
        s.up = next;
        s.anyRetired = !s.retired.empty() || !s.retiredUp.empty();
    }
    s.on = s.cur->on() || next->mode.on() || !dumpDir().empty();
    s.upGen.store(next->gen, std::memory_order_release);
    SDL_Log("[texupscale] texture_upscale now %s, sprites %s (switch %u)", upModeName(next->mode).c_str(),
            sprites ? "on" : "off", next->gen);
}

inline void dump(const texpack::Key& k, uint32_t w, uint32_t h, const uint8_t* rgba0, const uint8_t* file, size_t size,
                 const char* site) {
    static std::mutex s_mutex;
    static std::unordered_set<texpack::Key, texpack::KeyHash> s_done;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_done.insert(k).second)
            return;
    }
    const std::string name = texpack::keyName(k);
    if (rgba0) {
        std::vector<uint8_t> px(rgba0, rgba0 + static_cast<size_t>(w) * h * 4);
        for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i)
            px[i * 4 + 3] = px[i * 4 + 3] == 255 ? 0x80 : px[i * 4 + 3] / 2;
        bx::FileWriter writer;
        bx::Error err;
        if (bx::open(&writer, bx::FilePath((dumpDir() + name + ".png").c_str()), false, &err)) {
            bimg::imageWritePng(&writer, w, h, w * 4, px.data(), bimg::TextureFormat::RGBA8, false, &err);
            bx::close(&writer);
        }
    }
    if (file && size) {
        std::ofstream nto(u8p(dumpDir() + name + ".nto"), std::ios::binary);
        nto.write(reinterpret_cast<const char*>(file), static_cast<std::streamsize>(size));
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    std::ofstream man(u8p(dumpDir() + "manifest.txt"), std::ios::app);
    man << name << " " << w << "x" << h << " psm=" << (k.bits & 0x3F) << " site=" << site
        << " pack=" << (currentPack()->file(k) ? "hit" : "miss") << "\n";
}

// ---- the seam ----------------------------------------------------------------------------------

inline bool active() {
    return packState().on.load(std::memory_order_relaxed);
}

// The key of a decode and, on a pack hit not yet uploaded, its image, or else its upscale: any thread.
struct Pending {
    bool keyed = false;
    texpack::Key key;
    uint32_t w = 0, h = 0;
    uint32_t gen = 0;  // the pack `img` came from
    std::shared_ptr<const Image> img;
    bool upKeyed = false;  // the upscale in force takes it
    UpKey upKey;
    uint32_t upGen = 0;
    std::shared_ptr<const UpImage> up;                  // made by the preparing thread
    std::shared_ptr<const std::vector<uint8_t>> upSrc;  // queued: its levels, while the job is pending
    uint32_t upW = 0, upH = 0;
};
struct Choice {
    bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
    float lodShift = 0.0f;
    bool wait = false;  // the upscale is not ready: draw the original, choose() the Pending again later
    bool valid() const { return bgfx::isValid(h); }
};

inline void prepareUpscale(Pending& p, const UpSrc& src) {
    const std::shared_ptr<Upscaler> u = currentUpscaler();
    if (!u->mode.on() || (src.sprite && !u->sprites) || !src.chain || src.w == 0 || src.h == 0 ||
        src.bytes < static_cast<size_t>(src.w) * src.h * 4)
        return;
    const bgfx::Caps* caps = bgfx::getCaps();
    const uint32_t maxSize = caps ? caps->limits.maxTextureSize : 16384;
    if (std::max(src.w, src.h) * 4 > maxSize)
        return;
    p.upKeyed = true;
    p.upKey.k = p.key;
    p.upKey.edges = static_cast<uint8_t>((src.u == texture_upscale::Edge::Clamp ? 1 : 0) |
                                         (src.v == texture_upscale::Edge::Clamp ? 2 : 0));
    p.upGen = u->gen;
    p.upW = src.w;
    p.upH = src.h;
    p.up = u->find(p.upKey);
    if (p.up)
        return;
    const bool resident = u->onGpu(p.upKey);
    if (src.now) {
        if (!resident)
            p.up = u->make(p.upKey, src.chain, src.bytes, src.w, src.h, 1);
        return;
    }
    p.upSrc = std::make_shared<const std::vector<uint8_t>>(src.chain, src.chain + src.bytes);
    if (!resident)
        u->request(p.upKey, p.upSrc, src.w, src.h);
}

// The key `k` of a decode with level 0 `rgba0` (for the dump): any thread. `up`: the decode's levels,
// for the upscale when the pack has no file for `k`.
inline Pending prepareKey(const texpack::Key& k, uint32_t w, uint32_t h, const uint8_t* rgba0, const uint8_t* file,
                          size_t size, uint32_t flags, const char* site, const UpSrc* up = nullptr) {
    Pending p;
    p.key = k;
    p.w = w;
    p.h = h;
    p.keyed = true;
    if (!dumpDir().empty())
        dump(k, w, h, rgba0, file, size, site);
    const std::shared_ptr<Pack> pack = currentPack();
    p.gen = pack->gen();
    if (pack->on()) {
        pack->count(k);
        p.img = pack->load(k, flags);
    }
    if (up && !(pack->on() && pack->file(k)))
        prepareUpscale(p, *up);
    return p;
}

// `clut`: the CLUT the draw uses (stored layout); `rgba0`: the decoded level 0, for the dump.
inline Pending prepare(const uint8_t* file, size_t size, const uint8_t* clut, size_t clutLen, const uint8_t* rgba0,
                       uint32_t flags, const char* site, const UpSrc* up = nullptr) {
    texpack::NtoBase n;
    if (!active() || !file || !size || !texpack::ntoBase(file, size, n))
        return Pending{};
    texpack::Key k;
    k.tex = texpack::texelHash(n);
    k.clut = texpack::palettized(n.psm) ? texpack::clutHash(n.psm, clut, clutLen) : 0;
    k.bits = texpack::keyBits(n);
    return prepareKey(k, 1u << n.tw, 1u << n.th, rgba0, file, size, flags, site, up);
}

// Main thread: the texture to draw in place of the original, or none. The order is the pack, then
// the upscale, then none.
inline Choice choose(const Pending& p, uint32_t flags) {
    Choice c;
    if (!p.keyed)
        return c;
    const std::shared_ptr<Pack> pack = currentPack();
    const bool fresh = p.gen == pack->gen();
    if (!fresh && pack->on())
        pack->count(p.key);
    if (pack->on() && pack->file(p.key)) {
        const Pack::Use u = pack->acquire(p.key, flags, p.w, p.h, fresh ? p.img : nullptr);
        c.h = u.h;
        c.lodShift = u.lodShift;
        return c;
    }
    if (!p.upKeyed)
        return c;
    const std::shared_ptr<Upscaler> up = currentUpscaler();
    if (up->gen != p.upGen)
        return c;
    const std::shared_ptr<const UpImage> img = p.up ? p.up : up->find(p.upKey);
    c.h = up->acquire(p.upKey, flags, img);
    if (!c.valid() && !img && p.upSrc) {
        up->request(p.upKey, p.upSrc, p.upW, p.upH);
        c.wait = true;
    }
    return c;
}

// Main thread: drops a Choice's reference; true when `h` came from choose().
inline bool release(bgfx::TextureHandle h) {
    PackState& s = packState();
    if (!doomed().empty() && isDoomed(h))
        return true;
    if (!s.on && !s.anyRetired)
        return false;
    std::lock_guard<std::mutex> lock(s.m);
    if (s.cur->release(h) || s.up->release(h))
        return true;
    for (auto it = s.retired.begin(); it != s.retired.end(); ++it)
        if ((*it)->release(h)) {
            if ((*it)->empty())
                s.retired.erase(it);
            s.anyRetired = !s.retired.empty() || !s.retiredUp.empty();
            return true;
        }
    for (auto it = s.retiredUp.begin(); it != s.retiredUp.end(); ++it)
        if ((*it)->release(h)) {
            if ((*it)->empty())
                s.retiredUp.erase(it);
            s.anyRetired = !s.retired.empty() || !s.retiredUp.empty();
            return true;
        }
    return false;
}

// ---- the menu's side ---------------------------------------------------------------------------
// packNames() lists the choices and packChoice() is the one in force (empty: Off). setPack saves a
// choice; it applies at the end of the frame, and every texture drawn after that is from it.
inline void setPack(const std::string& v) {
    savePackChoice(v);
    PackState& s = packState();
    s.request = v;
    s.requested = true;
}

// The texture_upscale side: setUpscale / setUpscaleSprites save a choice, applied as setPack's.
inline void setUpscale(const std::string& v) {
    upscaleChoice() = v;
    ::kernel::platform::SettingsBackend::get().save("texture_upscale", v);
    packState().upRequested = true;
}
inline void setUpscaleSprites(bool on) {
    upscaleSpritesChoice() = on;
    ::kernel::platform::SettingsBackend::get().saveFlag("texture_upscale_sprites", on);
    packState().upRequested = true;
}

// The gen_mips side: setGenMips saves a choice, applied as setPack's; every model and cloth texture is
// made again under it.
inline bool& genMipsChoice() {
    static bool b = genMipsOn();
    return b;
}
inline void switchGenMips(bool on) {
    PackState& s = packState();
    if (genMipsOn() == on)
        return;
    genMipsFlag().store(on, std::memory_order_release);
    s.mipGen.fetch_add(1, std::memory_order_release);
    SDL_Log("[genmips] gen_mips now %s (switch %u)", on ? "on" : "off", s.mipGen.load());
}
inline void setGenMips(bool on) {
    genMipsChoice() = on;
    ::kernel::platform::SettingsBackend::get().saveFlag("gen_mips", on);
    packState().mipRequested = true;
}

// <frame>=<value>[;<frame>=<value>...]
inline std::vector<std::pair<uint32_t, std::string>> frameSwitches(const char* env) {
    std::vector<std::pair<uint32_t, std::string>> r;
    const char* e = std::getenv(env);
    std::string all = e ? e : "";
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find(';', at), all.size());
        const std::string one = all.substr(at, end - at);
        const size_t eq = one.find('=');
        if (eq != std::string::npos)
            r.emplace_back(static_cast<uint32_t>(std::strtoul(one.c_str(), nullptr, 10)), one.substr(eq + 1));
        at = end + 1;
    }
    return r;
}

// Main thread, once a frame after its draws are submitted (GsMeshBackend::endFrame). Debug:
// AOM_TEXTURE_PACK_SWITCH (AOM_TEXTURE_UPSCALE_SWITCH)=<frame>=<value>[;<frame>=<value>...] switches
// texture_pack (texture_upscale) at those frames of the count `frame` gives, without saving it.
inline void applyRequestedPack(uint32_t frame) {
    static const std::vector<std::pair<uint32_t, std::string>> s_debug = frameSwitches("AOM_TEXTURE_PACK_SWITCH");
    static const std::vector<std::pair<uint32_t, std::string>> s_debugUp = frameSwitches("AOM_TEXTURE_UPSCALE_SWITCH");
    static const std::vector<std::pair<uint32_t, std::string>> s_debugMip = frameSwitches("AOM_GEN_MIPS_SWITCH");
    for (const auto& d : s_debug)
        if (d.first == frame) {
            packChoice() = d.second;
            switchPack(d.second);
        }
    for (const auto& d : s_debugUp)
        if (d.first == frame) {
            upscaleChoice() = d.second;
            switchUpscale(d.second, upscaleSpritesChoice());
        }
    PackState& s = packState();
    stepPreparation();
    if (s.upRequested) {
        s.upRequested = false;
        switchUpscale(upscaleChoice(), upscaleSpritesChoice());
    }
    for (const auto& d : s_debugMip)
        if (d.first == frame)
            switchGenMips(std::atoi(d.second.c_str()) == 1);
    if (s.mipRequested) {
        s.mipRequested = false;
        switchGenMips(genMipsChoice());
    }
    reapDoomed();
    if (s.on) {
        s.up->trimIdle();
        s.up->report();
    }
}

// u_gsLod (1, K/16, 2^L, MXL) of a surface drawn with a replacement `shift` levels larger: level n
// of the PS2 chain is level n + shift of the replacement's. A texture without mips is left alone.
inline void shiftLod(float lod[4], float shift) {
    if (shift > 0.0f && lod[3] > 0.0f) {
        lod[1] += shift;
        lod[3] += shift;
    }
}

// u_gsLod of a surface drawn with the pack texture `h`, `lod` being shiftLod's. The GS picks a level by distance alone,
// or level 0 at any distance (MXL 0); the replacement is many times larger, so it takes the level kPackTaps taps along
// the pixel's footprint ask for (fs_modeltex, z 0), never one smaller than the PS2 texture's smallest. Against a 4K
// picture that is sharper and calmer than any bias of the level. Without smaller levels one tap has to do: more of them
// read all over a large level 0.
inline constexpr float kPackTaps = 4.0f;
inline void packLod(bgfx::TextureHandle h, float lod[4]) {
    const float n = bgfx::isValid(h) ? packLevels()[h.idx] : 0.0f;
    if (n == kPlain) {
        lod[0] = std::min(lod[0], 1.0f);
    } else if (n > 0.0f) {
        lod[0] = std::max(lod[0], kPackTaps);
        lod[1] = 0.0f;
        lod[2] = 0.0f;
        lod[3] = std::max(lod[3], n);
    }
}

// u_gsLod of a surface drawn with `h`: an upscaled texture holds the PS2 chain from level n down, n the
// levels the upscale added, so K and MXL move by n, a texture with one level included. Outside TEX1:
// MXL + n can pass its 3 bits.
inline void upscaleLod(bgfx::TextureHandle h, float lod[4]) {
    const uint8_t n = bgfx::isValid(h) ? upLevels()[h.idx] : 0;
    if (n) {
        lod[1] += n;
        lod[3] += n;
    }
}

// samplerFlagsLod for `h` with `tex1`. The host sampler magnifies only below level 0, where the GS does
// below the PS2 level 0. For a one-level PS2 texture the off path always magnifies (LOD clamped to 0),
// so its upscale, or a pack's texture, minifies, and blends levels, with MMAG's filter. With mips the levels keep MMIN's
// filter, so the PS2's own levels sample as they do with the setting off; the levels added above them
// take it too (a choice: the hardware has one minification filter per draw).
inline uint32_t upscaleSampler(bgfx::TextureHandle h, uint64_t tex1, uint32_t flags) {
    if (!bgfx::isValid(h) || (!upLevels()[h.idx] && packLevels()[h.idx] <= 0.0f) || ((tex1 >> 2) & 7) != 0)
        return flags;
    flags &= ~static_cast<uint32_t>(BGFX_SAMPLER_MIN_MASK | BGFX_SAMPLER_MIP_MASK);
    if (((tex1 >> 5) & 1) == 0)
        flags |= BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MIP_POINT;
    return flags;
}

// gen_mips: true when a draw with `tex1` and TEST `test` takes its level from the pixel's footprint.
// A draw whose alpha test drops the failing texels (AFAIL KEEP or ZB_ONLY) keeps level 0, as averaged
// alpha would thin a cut-out's coverage with distance; FB_ONLY and RGB_ONLY still write the colour.
inline bool genMipsDraw(uint64_t tex1, uint64_t test) {
    if (!genMipsOn() || ((tex1 >> 2) & 7) != 0)
        return false;
    const uint32_t atst = static_cast<uint32_t>((test >> 1) & 7), afail = static_cast<uint32_t>((test >> 12) & 3);
    return !((test & 1) && atst != 1 && (afail == 0 || afail == 2));
}
// u_gsLod x = 0: fs_modeltex samples with the host's own level, from the screen footprint.
inline void genMipsLod(uint64_t tex1, uint64_t test, float lod[4]) {
    if (genMipsDraw(tex1, test))
        lod[0] = 0.0f;
}
// The sampler of such a draw: MMAG's filter at every level, as the GS samples MXL 0 at any distance,
// and the levels blended when it is bilinear.
inline uint32_t genMipsSampler(uint64_t tex1, uint64_t test, uint32_t flags) {
    if (!genMipsDraw(tex1, test))
        return flags;
    flags &= ~static_cast<uint32_t>(BGFX_SAMPLER_MIN_MASK | BGFX_SAMPLER_MIP_MASK);
    if (((tex1 >> 5) & 1) == 0)
        flags |= BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MIP_POINT;
    return flags;
}

}  // namespace texenh
}  // namespace manager
