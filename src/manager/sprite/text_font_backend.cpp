#include "text_font_backend.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb_truetype.h>

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <system_error>

#include "../../kernel/io/text_pack_backend.h"
#include "../../kernel/platform/data_location_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../asset/asset_jobs_backend.h"

namespace manager {
namespace {

struct Font : std::enable_shared_from_this<Font> {  // a TextJob on a worker keeps its font
    std::vector<unsigned char> data;
    stbtt_fontinfo info{};
    float ascent = 0, descent = 0, gap = 0;  // font units
};

// stb_truetype sizes a glyph's bitmap from the box in its glyf header. LibertinusSans-Bold stores a zero box
// on 162 outlined glyphs (U+00BF and U+00A1 among them), which then draw nothing; their box is recomputed
// here from the outline.
void repairGlyphBoxes(Font& f) {
    if (f.info.cff.size != 0)  // an .otf's outlines have no such header
        return;
    for (int g = 0; g < f.info.numGlyphs; ++g) {
        const int off = stbtt__GetGlyfOffset(&f.info, g);
        if (off < 0)
            continue;
        unsigned char* h = f.data.data() + off;
        if (ttSHORT(h) <= 0 || ttSHORT(h + 2) != 0 || ttSHORT(h + 4) != 0 || ttSHORT(h + 6) != 0 || ttSHORT(h + 8) != 0)
            continue;
        stbtt_vertex* v = nullptr;
        const int n = stbtt_GetGlyphShape(&f.info, g, &v);
        if (n <= 0) {
            stbtt_FreeShape(&f.info, v);
            continue;
        }
        int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
        for (int i = 0; i < n; ++i) {
            x0 = std::min({x0, static_cast<int>(v[i].x), v[i].type == STBTT_vcurve ? static_cast<int>(v[i].cx) : x0});
            y0 = std::min({y0, static_cast<int>(v[i].y), v[i].type == STBTT_vcurve ? static_cast<int>(v[i].cy) : y0});
            x1 = std::max({x1, static_cast<int>(v[i].x), v[i].type == STBTT_vcurve ? static_cast<int>(v[i].cx) : x1});
            y1 = std::max({y1, static_cast<int>(v[i].y), v[i].type == STBTT_vcurve ? static_cast<int>(v[i].cy) : y1});
        }
        stbtt_FreeShape(&f.info, v);
        const int box[4] = {x0, y0, x1, y1};
        for (int k = 0; k < 4; ++k) {
            h[2 + 2 * k] = static_cast<unsigned char>((box[k] >> 8) & 0xFF);
            h[3 + 2 * k] = static_cast<unsigned char>(box[k] & 0xFF);
        }
    }
}

std::string lowered(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<unsigned char> readFile(const std::string& path) {
    std::ifstream in(::kernel::platform::dataPathFromUtf8(path.c_str()), std::ios::binary);
    std::vector<unsigned char> r;
    if (in.seekg(0, std::ios::end) && in.tellg() > 0) {
        r.resize(static_cast<std::size_t>(in.tellg()));
        in.seekg(0);
        in.read(reinterpret_cast<char*>(r.data()), static_cast<std::streamsize>(r.size()));
        r.resize(static_cast<std::size_t>(in.gcount()));
    }
    return r;
}

void logCannotLoad(const std::string& path) {
    static std::set<std::string> s_logged;
    if (s_logged.insert(path).second)
        SDL_Log("[text-font] cannot load font %s", path.c_str());
}

// The tables stb_truetype reads of the face at off lie inside data, which it does not check itself: a font cut short
// would send it past the end.
bool tablesInside(const std::vector<unsigned char>& data, std::size_t off) {
    if (off + 12 > data.size())
        return false;
    unsigned char* const d = const_cast<unsigned char*>(data.data());  // stb_truetype's readers take no const
    const std::size_t n = ttUSHORT(d + off + 4);
    if (off + 12 + n * 16 > data.size())
        return false;
    static const std::pair<const char*, std::uint64_t> kLeast[] = {{"cmap", 4}, {"head", 54}, {"hhea", 36}, {"maxp", 6},
                                                                   {"hmtx", 4}, {"loca", 2},  {"glyf", 0},  {"CFF ", 4},
                                                                   {"kern", 4}, {"GPOS", 10}, {"name", 6}};
    for (std::size_t i = 0; i < n; ++i) {
        unsigned char* const r = d + off + 12 + i * 16;
        const std::uint64_t at = ttULONG(r + 8), size = ttULONG(r + 12);
        for (const auto& [tag, least] : kLeast)
            if (std::memcmp(r, tag, 4) == 0 && (size < least || at + size > data.size()))
                return false;
        if (std::memcmp(r, "name", 4) == 0 && 6 + 12 * static_cast<std::uint64_t>(ttUSHORT(d + at + 2)) > size)
            return false;
    }
    return true;
}

// The first face of the font in data (a .ttc's first) into info; false when stb_truetype cannot read it, it is cut
// short or it has no line height.
bool initFont(const std::vector<unsigned char>& data, stbtt_fontinfo& info) {
    const int off = data.size() < 16 ? -1 : stbtt_GetFontOffsetForIndex(data.data(), 0);
    if (off < 0 || !tablesInside(data, static_cast<std::size_t>(off)) || !stbtt_InitFont(&info, data.data(), off))
        return false;
    if (info.cff.size == 0) {
        const std::size_t entry = info.indexToLocFormat == 0 ? 2 : 4;
        if (static_cast<std::size_t>(info.loca) + (static_cast<std::size_t>(info.numGlyphs) + 1) * entry > data.size())
            return false;
        for (int g = 0; g < info.numGlyphs; ++g)
            if (const std::int64_t at = stbtt__GetGlyfOffset(&info, g);
                at != -1 && (at < 0 || static_cast<std::size_t>(at) + 10 > data.size()))
                return false;
    }
    int a = 0, d = 0, g = 0;
    stbtt_GetFontVMetrics(&info, &a, &d, &g);
    return a - d > 0;
}

std::unordered_map<std::string, std::shared_ptr<Font>>& loadedFonts() {
    static std::unordered_map<std::string, std::shared_ptr<Font>> s;
    return s;
}

// The font in the file at path (UTF-8), read once (until textPlayerFontsChanged()); nullptr when it does not load.
const Font* loadFontAt(const std::string& path) {
    auto& s_fonts = loadedFonts();
    const auto it = s_fonts.find(path);
    if (it != s_fonts.end())
        return it->second.get();
    auto f = std::make_shared<Font>();
    f->data = readFile(path);
    if (!initFont(f->data, f->info)) {
        logCannotLoad(path);
        f.reset();
    } else {
        repairGlyphBoxes(*f);
        int a = 0, d = 0, g = 0;
        stbtt_GetFontVMetrics(&f->info, &a, &d, &g);
        f->ascent = static_cast<float>(a);
        f->descent = static_cast<float>(d);
        f->gap = static_cast<float>(g);
    }
    return (s_fonts[path] = std::move(f)).get();
}

// The name table's family (ID 16, else 1) as Windows Unicode, UTF-16BE: ASCII letters only, others dropped.
std::string familyName(const std::vector<unsigned char>& data, const stbtt_fontinfo& info) {
    for (const int nameId : {16, 1}) {
        int len = 0;
        const char* n = stbtt_GetFontNameString(&info, &len, STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
                                                STBTT_MS_LANG_ENGLISH, nameId);
        if (!n || reinterpret_cast<const unsigned char*>(n) + len > data.data() + data.size())
            continue;
        std::string r;
        for (int i = 0; i + 1 < len; i += 2)
            if (n[i] == 0 && n[i + 1] >= 0x20 && n[i + 1] < 0x7F && n[i + 1] != '{' && n[i + 1] != '}')
                r += n[i + 1];
        if (!r.empty())
            return r;
    }
    return std::string();
}

// Whether a player's font file loads, and its family; read again when the file's size or time changes.
struct FontFileInfo {
    std::uintmax_t size = 0;
    std::filesystem::file_time_type time{};
    bool loads = false;
    std::string family;
};

std::map<std::string, FontFileInfo>& probedFonts() {
    static std::map<std::string, FontFileInfo> s;
    return s;
}

const FontFileInfo& probeFontFile(const std::string& path) {
    namespace fs = std::filesystem;
    std::map<std::string, FontFileInfo>& s_files = probedFonts();
    const fs::path p = ::kernel::platform::dataPathFromUtf8(path.c_str());
    std::error_code e1, e2;
    const std::uintmax_t size = fs::file_size(p, e1);
    const fs::file_time_type time = fs::last_write_time(p, e2);
    const auto it = s_files.find(path);
    if (it != s_files.end() && it->second.size == size && it->second.time == time)
        return it->second;
    FontFileInfo& r = s_files[path];
    r.size = size;
    r.time = time;
    const std::vector<unsigned char> data = readFile(path);
    stbtt_fontinfo info{};
    r.loads = initFont(data, info);
    r.family = r.loads ? familyName(data, info) : std::string();
    if (!r.loads)
        logCannotLoad(path);
    return r;
}

// The .ttf, .otf and .ttc files of textPlayerFontFolders() as {name, UTF-8 path}: folder by folder, each folder's by
// name; a name an earlier folder holds is left out.
std::vector<std::pair<std::string, std::string>> playerFontFiles() {
    namespace fs = std::filesystem;
    std::vector<std::pair<std::string, std::string>> r;
    std::set<std::string> seen;
    for (const std::string& dir : textPlayerFontFolders()) {
        std::error_code ec;
        std::map<std::string, std::string> found;
        for (fs::directory_iterator it(::kernel::platform::dataPathFromUtf8(dir.c_str()), ec), end; !ec && it != end;
             it.increment(ec)) {
            const std::string ext = lowered(::kernel::platform::dataPathToUtf8(it->path().extension()));
            std::error_code fe;
            if ((ext == ".ttf" || ext == ".otf" || ext == ".ttc") && it->is_regular_file(fe))
                found.emplace(::kernel::platform::dataPathToUtf8(it->path().filename()),
                              ::kernel::platform::dataPathToUtf8(it->path()));
        }
        for (const auto& [name, path] : found)
            if (seen.insert(name).second)
                r.emplace_back(name, path);
    }
    return r;
}

// What subtitle_font makes kTextCaptionFont load, decided again after each settings save: nullptr for Macondo itself.
struct CaptionSwap {
    const Font* font = nullptr;
    std::string value;               // subtitle_font as saved
    std::string choice = "macondo";  // textSubtitleFontChoice()
    std::uint32_t generation = 0;
    std::uint32_t settings = ~0u;
};

CaptionSwap g_captionSwap;

CaptionSwap& captionSwap() {
    CaptionSwap& s = g_captionSwap;
    const std::uint32_t g = ::kernel::platform::settingsGeneration();
    if (s.settings == g)
        return s;
    s.settings = g;
    const char* v = ::kernel::platform::setting("AOM_SUBTITLE_FONT");
    const std::string value = v ? v : "";
    const std::string key = lowered(value);
    const Font* f = nullptr;
    std::string choice = "macondo", tail;
    if (key == "almendra" || key == "lato") {
        const char* file = key == "lato" ? kTextCaptionFontLato : kTextCaptionFontAlmendra;
        f = loadFontAt(textFolder() + file);
        choice = key;
        tail = f ? file : kTextCaptionFont;
    } else if (key == "own") {
        // The first player's font that loads, folder by folder, each folder's by name.
        for (const auto& [name, path] : playerFontFiles())
            if (probeFontFile(path).loads && (f = loadFontAt(path)) != nullptr) {
                choice = name;
                tail = "own: " + path;
                break;
            }
        if (!f)
            tail = "own: no font found that loads, Macondo draws";
    } else if (!key.empty() && key != "macondo") {
        // A player's font file by its name: the exact name, else the same name in another case.
        const std::vector<std::pair<std::string, std::string>> files = playerFontFiles();
        auto it = std::find_if(files.begin(), files.end(), [&](const auto& e) { return e.first == value; });
        if (it == files.end())
            it = std::find_if(files.begin(), files.end(), [&](const auto& e) { return lowered(e.first) == key; });
        choice = it == files.end() ? value : it->first;
        f = it == files.end() ? nullptr : loadFontAt(it->second);
        tail = value + ": " +
               (it == files.end() ? std::string("no such font file, Macondo draws")
                : f               ? it->second
                                  : std::string("does not load, Macondo draws"));
    } else {
        tail = kTextCaptionFont;
    }
    if (f != s.font || choice != s.choice || value != s.value) {
        SDL_Log("[text-font] subtitle_font %s", tail.c_str());
        if (f != s.font)
            ++s.generation;
        s.font = f;
        s.choice = choice;
        s.value = value;
    }
    return s;
}

const Font* loadFont(const std::string& file) {
    if (file == kTextCaptionFont)
        if (const Font* f = captionSwap().font)
            return f;
    return loadFontAt(textFolder() + file);
}

bool decodeUtf8(const std::string& s, std::vector<uint32_t>& out) {
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int n = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0)
            return false;
        uint32_t cp = n == 0 ? c : c & (0x3F >> n);
        for (int k = 1; k <= n; ++k) {
            if (i + k >= s.size())
                return false;
            const unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80)
                return false;
            cp = (cp << 6) | (cc & 0x3F);
        }
        out.push_back(cp);
        i += n + 1;
    }
    return true;
}

// A {NAME} button picture or digit-cell value: not drawable from a font.
bool hasToken(const std::string& s) {
    for (size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1)) {
        size_t j = i + 1;
        while (j < s.size() && (std::isupper(static_cast<unsigned char>(s[j])) ||
                                std::isdigit(static_cast<unsigned char>(s[j])) || s[j] == '_'))
            ++j;
        if (j > i + 1 && j < s.size() && s[j] == '}')
            return true;
    }
    return false;
}

bool isSpace(uint32_t c) {
    return c == ' ' || c == 0x3000;
}

// Every letter of utf8 (its {TOKEN} pictures, spaces and line breaks aside) is in f; true when utf8 is not UTF-8,
// which the caller then refuses itself.
bool fontCovers(const Font& f, const std::string& utf8, uint32_t& missing) {
    std::string plain;
    for (size_t i = 0; i < utf8.size(); ++i) {
        if (utf8[i] == '{') {
            size_t j = i + 1;
            while (j < utf8.size() && (std::isupper(static_cast<unsigned char>(utf8[j])) ||
                                       std::isdigit(static_cast<unsigned char>(utf8[j])) || utf8[j] == '_'))
                ++j;
            if (j > i + 1 && j < utf8.size() && utf8[j] == '}') {
                i = j;
                continue;
            }
        }
        plain += utf8[i];
    }
    std::vector<uint32_t> cps;
    if (!decodeUtf8(plain, cps))
        return true;
    for (uint32_t c : cps)
        if (c != '\n' && c != '\r' && !isSpace(c) && stbtt_FindGlyphIndex(&f.info, static_cast<int>(c)) == 0) {
            missing = c;
            return false;
        }
    return true;
}

// loadFont for drawing utf8: Macondo itself when subtitle_font's font lacks one of its letters.
const Font* fontFor(const std::string& file, const std::string& utf8) {
    const Font* f = loadFont(file);
    uint32_t missing = 0;
    if (!f || file != kTextCaptionFont || f != captionSwap().font || fontCovers(*f, utf8, missing))
        return f;
    static std::set<uint32_t> s_logged;
    if (s_logged.size() < 256 && s_logged.insert(missing).second)
        SDL_Log("[text-font] subtitle_font has no glyph U+%04X: Macondo draws the strings holding it", missing);
    return loadFontAt(textFolder() + file);
}

bool isCjk(uint32_t c) {
    return (c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF) ||
           c == 0x2026 || c == 0x2025 || c == 0x2015 || c == 0x2014;
}

template <size_t N> bool inList(const uint32_t (&k)[N], uint32_t c) {
    return std::find(k, k + N, c) != k + N;
}

// Japanese line-breaking (kinsoku): a line never starts with closing brackets, Japanese punctuation,
// the prolonged sound mark, small kana or an ellipsis ...
bool noLineStart(uint32_t c) {
    static const uint32_t k[] = {0x3001, 0x3002, 0xFF0C, 0xFF0E, 0x30FB, 0xFF1A, 0xFF1B, 0xFF1F, 0xFF01, 0x309B, 0x309C,
                                 0x30FD, 0x30FE, 0x309D, 0x309E, 0x3005, 0x30FC, 0x300D, 0x300F, 0xFF09, 0x3015, 0xFF3D,
                                 0xFF5D, 0x3009, 0x300B, 0x3011, 0x3019, 0x3017, 0x2026, 0x2025, 0xFF5E, 0x3041, 0x3043,
                                 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x308E, 0x30A1, 0x30A3, 0x30A5,
                                 0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7, 0x30EE, 0x30F5, 0x30F6, 0x2015, '!',
                                 ')',    ',',    '.',    ':',    ';',    '?',    ']',    '}'};
    return inList(k, c);
}
// ... and never ends with an opening bracket.
bool noLineEnd(uint32_t c) {
    static const uint32_t k[] = {0x300C, 0x300E, 0xFF08, 0x3014, 0xFF3B, 0xFF5B, 0x3008,
                                 0x300A, 0x3010, 0x3018, 0x3016, '(',    '[',    '{'};
    return inList(k, c);
}

using Line = std::vector<uint32_t>;

float lineWidth(const Font& f, const Line& line, float s) {
    float w = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&f.info, static_cast<int>(line[i]), &adv, &lsb);
        w += adv * s;
        if (i + 1 < line.size())
            w += stbtt_GetCodepointKernAdvance(&f.info, static_cast<int>(line[i]), static_cast<int>(line[i + 1])) * s;
    }
    return w;
}

Line trimmed(const Line& l) {
    size_t a = 0, b = l.size();
    while (a < b && isSpace(l[a]))
        ++a;
    while (b > a && isSpace(l[b - 1]))
        --b;
    return Line(l.begin() + a, l.begin() + b);
}

// May a line end before line[i]?
bool canBreakBefore(const Line& l, size_t i) {
    if (i == 0 || i >= l.size())
        return false;
    if (isSpace(l[i - 1]) || isSpace(l[i]))
        return !noLineStart(l[i]);
    if (!isCjk(l[i - 1]) && !isCjk(l[i]))
        return false;
    return !noLineStart(l[i]) && !noLineEnd(l[i - 1]);
}

void wrapLine(const Font& f, const Line& line, float s, float maxW, std::vector<Line>& out) {
    Line rest = trimmed(line);
    while (!rest.empty() && lineWidth(f, rest, s) > maxW) {
        size_t fit = 1;
        while (fit < rest.size() && lineWidth(f, Line(rest.begin(), rest.begin() + fit + 1), s) <= maxW)
            ++fit;
        size_t cut = fit;
        while (cut > 0 && !canBreakBefore(rest, cut))
            --cut;
        if (cut == 0)
            cut = fit;  // no break opportunity: break inside the word
        out.push_back(trimmed(Line(rest.begin(), rest.begin() + cut)));
        rest = trimmed(Line(rest.begin() + cut, rest.end()));
    }
    out.push_back(rest);
}

struct Fit {
    std::vector<Line> lines;
    float s = 0;  // stbtt scale
};

float fitFactor(const Font& f, const std::vector<Line>& lines, float s, float availW, float availH) {
    float w = 0;
    for (const Line& l : lines)
        w = std::max(w, lineWidth(f, l, s));
    const float h = (lines.size() * (f.ascent - f.descent + f.gap) - f.gap) * s;
    float k = 1.0f;
    if (w > availW)
        k = std::min(k, availW / w);
    if (h > availH)
        k = std::min(k, availH / h);
    return k;
}

Fit layout(const Font& f, const std::vector<Line>& lines, float px, float availW, float availH) {
    const float unit = 1.0f / (f.ascent - f.descent);
    const float minPx = px * 0.6f;
    Fit r{lines, px * unit};
    r.s *= fitFactor(f, r.lines, r.s, availW, availH);
    if (r.s < minPx * unit) {
        Fit w{{}, minPx * unit};
        for (const Line& l : lines)
            wrapLine(f, l, w.s, availW, w.lines);
        w.s *= fitFactor(f, w.lines, w.s, availW, availH);
        if (w.s > r.s)
            r = std::move(w);
    }
    r.s *= 0.999f;
    return r;
}

// Glyph bitmap g (gw x gh) into the W x H alpha a at (ox, oy), each pixel the larger of the two.
void blendGlyph(std::vector<uint8_t>& a, int W, int H, const unsigned char* g, int gw, int gh, int ox, int oy) {
    const int x0 = std::max(0, -ox), x1 = std::min(gw, W - ox);
    const int y0 = std::max(0, -oy), y1 = std::min(gh, H - oy);
    for (int y = y0; y < y1; ++y) {
        uint8_t* const d = a.data() + static_cast<ptrdiff_t>(oy + y) * W + ox;
        const unsigned char* const src = g + static_cast<size_t>(y) * gw;
        for (int x = x0; x < x1; ++x)
            d[x] = std::max<uint8_t>(d[x], src[x]);
    }
}

// The dark outline: the text alpha dilated by a disc of the radius with a one-pixel soft edge, at 0.85. Each pixel is
// the largest v * w over the text pixels v around it, w = clamp(radius + 0.5 - distance, 0, 1). The discs' cores
// (w = 1) go row by row. A soft offset is written only from a pixel whose neighbours one step nearer the target are
// both lower: one that is not lower gives the target at least as much, being nearer.
std::vector<uint8_t> dilateOutline(const std::vector<uint8_t>& a, int W, int H, int radius) {
    std::vector<uint8_t> o(a.size(), 0);
    struct Soft {
        int dx, dy, level;
    };
    using Level = std::array<uint8_t, 256>;  // v -> its outline alpha at one weight
    const auto level = [](float w) {
        Level l;
        for (int v = 0; v < 256; ++v)
            l[v] = static_cast<uint8_t>(v * w * 0.85f + 0.5f);
        return l;
    };
    std::vector<Level> levels;
    std::vector<int> core(radius + 1, -1);  // by |dy|: the farthest dx of weight 1
    std::vector<Soft> alongX, alongY, both;
    std::map<int, int> levelOf;  // squared distance -> levels index
    for (int dy = 0; dy <= radius; ++dy)
        for (int dx = 0; dx <= radius; ++dx) {
            const int d2 = dx * dx + dy * dy;
            const float w = std::clamp(radius + 0.5f - std::sqrt(float(d2)), 0.0f, 1.0f);
            if (w >= 1.0f) {
                core[dy] = dx;
            } else if (w > 0.0f) {
                const auto at = levelOf.emplace(d2, static_cast<int>(levels.size()));
                if (at.second)
                    levels.push_back(level(w));
                (dy == 0 ? alongX : dx == 0 ? alongY : both).push_back({dx, dy, at.first->second});
            }
        }
    const Level full = level(1.0f);

    std::vector<uint8_t> base(W + 4 * static_cast<size_t>(radius)), grown(base.size());
    for (int y = 0; y < H; ++y) {
        const uint8_t* const row = &a[static_cast<size_t>(y) * W];
        int lo = 0, hi = W;
        while (lo < hi && row[lo] == 0)
            ++lo;
        while (hi > lo && row[hi - 1] == 0)
            --hi;
        if (lo == hi)
            continue;
        // grown: the row's outline alpha spread k pixels to each side; index 2 * radius + x - lo.
        const int n = hi - lo + 2 * radius;
        std::fill(base.begin(), base.begin() + n + 2 * radius, uint8_t{0});
        for (int x = lo; x < hi; ++x)
            base[2 * radius + x - lo] = full[row[x]];
        std::copy(base.begin(), base.begin() + n + 2 * radius, grown.begin());
        const int x0 = std::max(0, lo - radius), x1 = std::min(W, hi + radius);
        for (int dy = radius, k = 0; dy >= 0; --dy) {
            if (core[dy] < 0)
                continue;
            while (k < core[dy]) {
                ++k;
                const uint8_t* const left = base.data() + radius - k;
                const uint8_t* const right = base.data() + radius + k;
                uint8_t* const d = grown.data() + radius;
                for (int i = 0; i < n; ++i) {
                    const uint8_t side = std::max(left[i], right[i]);
                    d[i] = std::max(d[i], side);
                }
            }
            for (const int yy : {y - dy, y + dy}) {
                if (yy < 0 || yy >= H)
                    continue;
                uint8_t* const d = &o[static_cast<size_t>(yy) * W + x0];
                const uint8_t* const src = grown.data() + 2 * radius + x0 - lo;
                for (int i = 0; i < x1 - x0; ++i)
                    d[i] = std::max(d[i], src[i]);
            }
        }

        const uint8_t* const above = y > 0 ? row - W : nullptr;
        const uint8_t* const below = y + 1 < H ? row + W : nullptr;
        for (int x = lo; x < hi; ++x) {
            const uint8_t v = row[x];
            if (v == 0)
                continue;
            const int sx[2] = {x > 0 && row[x - 1] >= v ? 0 : -1, x + 1 < W && row[x + 1] >= v ? 0 : 1};
            const int sy[2] = {above && above[x] >= v ? 0 : -1, below && below[x] >= v ? 0 : 1};
            const auto put = [&](const Soft& t, int dirX, int dirY) {
                const int xx = x + t.dx * dirX, yy = y + t.dy * dirY;
                if (xx < 0 || xx >= W || yy < 0 || yy >= H)
                    return;
                uint8_t& d = o[static_cast<size_t>(yy) * W + xx];
                d = std::max(d, levels[t.level][v]);
            };
            for (const int dirX : sx) {
                if (dirX == 0)
                    continue;
                for (const Soft& t : alongX)
                    put(t, dirX, 0);
                for (const int dirY : sy)
                    if (dirY != 0)
                        for (const Soft& t : both)
                            put(t, dirX, dirY);
            }
            for (const int dirY : sy)
                if (dirY != 0)
                    for (const Soft& t : alongY)
                        put(t, 0, dirY);
        }
    }
    return o;
}

std::unordered_map<std::string, std::unique_ptr<TextPack>>& packs() {
    static std::unordered_map<std::string, std::unique_ptr<TextPack>> s;
    return s;
}

std::string unescape(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char c = s[++i];
            o += c == 'n' ? '\n' : c == 't' ? '\t' : c;
        } else {
            o += s[i];
        }
    }
    return o;
}

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> f;
    size_t a = 0;
    for (size_t b; (b = line.find('\t', a)) != std::string::npos; a = b + 1)
        f.push_back(line.substr(a, b - a));
    f.push_back(line.substr(a));
    return f;
}

bool parseHash(const std::string& s, uint32_t& out) {
    if (s.size() != 8)
        return false;
    char* end = nullptr;
    out = static_cast<uint32_t>(std::strtoul(s.c_str(), &end, 16));
    return end == s.c_str() + 8;
}

bool parseInt(const std::string& s, int& out) {
    if (s.empty())
        return false;
    char* end = nullptr;
    out = static_cast<int>(std::strtol(s.c_str(), &end, 10));
    return end == s.c_str() + s.size();
}

bool parseFloat(const std::string& s, float& out) {
    if (s.empty())
        return false;
    char* end = nullptr;
    out = std::strtof(s.c_str(), &end);
    return end == s.c_str() + s.size();
}

std::vector<std::string> splitOn(const std::string& s, char sep) {
    std::vector<std::string> f;
    std::stringstream in(s);
    std::string item;
    while (std::getline(in, item, sep))
        f.push_back(item);
    return f;
}

// A Y record's fields; '-' is an empty list or an absent number.
bool parseLayer(const std::vector<std::string>& f, TextPackLayer& l) {
    if (f.size() != 16 || !parseHash(f[3], l.layerHash) || !parseHash(f[4], l.markHash) || !parseFloat(f[6], l.cx) ||
        !parseFloat(f[7], l.top) || !parseFloat(f[8], l.bottom) || !parseFloat(f[9], l.pitch) ||
        (f[15] != "u" && f[15] != "d"))
        return false;
    l.growDown = f[15] == "d";
    l.menu = f[1];
    l.layer = f[2];
    l.tier = f[5];
    l.leftAligned = f[10] != "-";
    if (l.leftAligned && !parseFloat(f[10], l.left))
        return false;
    if (f[11].rfind("h:", 0) == 0) {
        for (const std::string& x : splitOn(f[11].substr(2), ',')) {
            float v = 0;
            if (!parseFloat(x, v))
                return false;
            l.sideX.push_back(v);
        }
    } else if (f[11] != "v" && f[11] != "n") {
        return false;
    }
    if (f[12] != "-")
        l.messages = splitOn(f[12], ';');
    if (f[13] != "-") {
        for (const std::string& c : splitOn(f[13], ';')) {
            const size_t colon = c.find(':');
            TextPackLayerChoice choice;
            if (colon == std::string::npos || colon + 1 >= c.size() || !parseInt(c.substr(0, colon), choice.id))
                return false;
            (c[colon + 1] == '@' ? choice.values : choice.text) = c.substr(colon + (c[colon + 1] == '@' ? 2 : 1));
            l.choices.push_back(std::move(choice));
        }
    }
    if (f[14] != "-") {
        for (const std::string& c : splitOn(f[14], ';')) {
            const std::vector<std::string> p = splitOn(c, ':');
            TextPackLayerContent item;
            if (p.size() != 4 || p[0].empty() || (p[1] != "-" && !parseHash(p[1], item.part)) ||
                (p[3] != "-" && !parseInt(p[3], item.absentValue)))
                return false;
            item.kind = p[0];
            if (p[2] != "-")
                item.forId = p[2];
            l.content.push_back(std::move(item));
        }
    }
    return true;
}

// A row naming a string the pack lacks, or an empty one, would draw a blank: it leaves the table, so its layer
// keeps the art.
bool layerResolves(const TextPack& p, const TextPackLayer& l) {
    const auto has = [&p](const std::string& id) {
        const auto it = p.layerText.find(id);
        return it != p.layerText.end() && !it->second.empty();
    };
    for (const std::string& id : l.messages)
        if (!has(id))
            return false;
    for (const TextPackLayerChoice& c : l.choices) {
        if (c.values.empty() && !has(c.text))
            return false;
        if (!c.values.empty()) {
            bool any = false;
            for (const auto& v : p.layerValues) {
                if (v.first.rfind(c.values + ":", 0) != 0)
                    continue;
                any = true;
                if (!has(v.second))
                    return false;
            }
            if (!any)
                return false;
        }
    }
    for (const TextPackLayerContent& c : l.content)
        if (!c.forId.empty() && !has(c.forId))
            return false;
    return true;
}

std::unique_ptr<TextPack> readPack(const std::string& lang) {
    const std::string path = textFolder() + lang + ".bin";
    std::string why, line;
    std::istringstream in(
        ::kernel::textpack::open(::kernel::platform::dataPathFromUtf8(textFolder().c_str()), lang, why));
    if (!std::getline(in, line) || line.rfind("#aom-text-pack 1", 0) != 0) {
        SDL_Log("[text-font] no string pack %s: %s", path.c_str(), why.empty() ? "not a string pack" : why.c_str());
        return nullptr;
    }
    std::unique_ptr<TextPack> p(new TextPack);
    int bad = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        const std::vector<std::string> f = splitTabs(line);
        uint32_t h = 0;
        int u = 0, v = 0, w = 0, ht = 0, row = 0;
        if (f[0] == "lang" && f.size() == 2) {
            p->lang = f[1];
        } else if (f[0] == "font" && f.size() == 2) {
            p->font = f[1];
        } else if (f[0] == "menufont" && f.size() == 2) {
            p->menuFont = f[1];
        } else if (f[0] == "outline" && f.size() == 2) {
            p->outline = f[1] == "1";
        } else if (f[0] == "creditfont" && f.size() == 2) {
            p->creditFont = f[1];
        } else if (f[0] == "S" && f.size() == 4 && f[2].size() == 1 && std::strchr("clr", f[2][0])) {
            const std::string key = textCreditKey(f[1]);
            p->strings[key] = unescape(f[3]);
            p->creditAlign[key] = f[2][0];
        } else if (f[0] == "R" && f.size() == 3 && parseInt(f[1], row) && row >= 0 && !f[2].empty()) {
            p->rollEntries.push_back({static_cast<uint32_t>(row), f[2]});
        } else if (f[0] == "RT" && f.size() == 2 && parseInt(f[1], row) && row >= 0) {
            p->rollTail = static_cast<uint32_t>(row);
        } else if (f[0] == "C" && f.size() == 5 && parseHash(f[1], h) && parseInt(f[2], row)) {
            const std::string key = textCaptionKey(h, row);
            p->strings[key] = unescape(f[4]);
            p->category[key] = f[3];
        } else if (f[0] == "CA" && f.size() == 5 && !f[1].empty() && parseHash(f[2], h) && parseInt(f[3], row)) {
            p->characterCaptions[f[1] + "|" + textCaptionKey(h, row)].second = unescape(f[4]);
        } else if (f[0] == "M" && f.size() == 7 && parseHash(f[1], h) && parseInt(f[2], u) && parseInt(f[3], v) &&
                   parseInt(f[4], w) && parseInt(f[5], ht)) {
            p->strings[textMenuKey(h, u, v, w, ht)] = unescape(f[6]);
        } else if (f[0] == "F" && f.size() == 7 && parseHash(f[1], h) && parseInt(f[2], u) && parseInt(f[3], v) &&
                   parseInt(f[4], w) && parseInt(f[5], ht) && !f[6].empty()) {
            p->fontCells[textMenuKey(h, u, v, w, ht)] = unescape(f[6]);
        } else if (f[0] == "G" && f.size() == 4) {
            TextPackGroup g{f[1], {}};
            std::stringstream cells(f[3]);
            std::string c;
            bool ok = true;
            while (ok && std::getline(cells, c, ';')) {
                TextPackCell cell{};
                ok = c.size() > 9 && c[8] == ':' && parseHash(c.substr(0, 8), cell.hash) &&
                     std::sscanf(c.c_str() + 9, "%d,%d,%d,%d", &cell.u, &cell.v, &cell.w, &cell.h) == 4;
                g.cells.push_back(cell);
            }
            if (ok && !g.cells.empty()) {
                p->strings[textGroupKey(g.id)] = unescape(f[2]);
                p->groups.push_back(std::move(g));
            } else {
                ++bad;
            }
        } else if (f[0] == "P" && f.size() == 4 && f[3] == "G") {
            p->saveGroupText[f[1]] = unescape(f[2]);
        } else if (f[0] == "P" && f.size() == 4) {
            TextPackSaveMessage m{f[1], unescape(f[2]), {}};
            std::stringstream rows(f[3]);
            std::string row, c;
            bool ok = true;
            while (ok && std::getline(rows, row, '|')) {
                m.rows.emplace_back();
                std::stringstream cells(row);
                while (ok && std::getline(cells, c, ';')) {
                    TextPackCell cell{};
                    ok = c == "*" ||
                         (c.size() > 9 && c[8] == ':' && parseHash(c.substr(0, 8), cell.hash) &&
                          std::sscanf(c.c_str() + 9, "%d,%d,%d,%d", &cell.u, &cell.v, &cell.w, &cell.h) == 4 &&
                          cell.w > 0);
                    m.rows.back().push_back(cell);
                }
                ok = ok && !m.rows.back().empty();
            }
            if (ok && !m.rows.empty() && m.rows[0][0].w > 0)
                p->saveMessages.push_back(std::move(m));
            else
                ++bad;
        } else if (f[0] == "L" && f.size() == 3) {
            p->legends[f[1]] = unescape(f[2]);
        } else if (f[0] == "N" && f.size() == 3) {
            p->strings[textNamedKey(f[1])] = unescape(f[2]);
        } else if (f[0] == "E" && f.size() == 3) {
            p->groupEn[f[1]] = unescape(f[2]);
        } else if (f[0] == "W" && f.size() == 7 && parseHash(f[1], h) && parseInt(f[2], u) && parseInt(f[3], v) &&
                   parseInt(f[4], w) && parseInt(f[5], ht)) {
            p->cellEn[textMenuKey(h, u, v, w, ht)] = unescape(f[6]);
        } else if (f[0] == "D" && f.size() == 7 && parseHash(f[1], h) && parseInt(f[2], u) && parseInt(f[3], v) &&
                   parseInt(f[4], w) && parseInt(f[5], ht) && f[6].size() == 1) {
            p->glyphs[textMenuKey(h, u, v, w, ht)] = f[6][0];
        } else if (f[0] == "H" && f.size() == 6 && parseHash(f[1], h) && parseInt(f[2], u) && parseInt(f[3], v) &&
                   parseInt(f[4], w) && parseInt(f[5], ht)) {
            p->hiddenCells.insert(textMenuKey(h, u, v, w, ht));
        } else if (f[0] == "K" && f.size() == 4 && parseHash(f[1], h) && parseInt(f[2], ht) && parseInt(f[3], row) &&
                   ht > 0 && row >= ht) {
            p->capLine[h] = {static_cast<float>(ht), static_cast<float>(row)};
        } else if (f[0] == "Y") {
            TextPackLayer l;
            if (parseLayer(f, l))
                p->layers.push_back(std::move(l));
            else
                ++bad;
        } else if (f[0] == "V" && f.size() == 4 && !f[1].empty() && parseInt(f[2], u) && !f[3].empty()) {
            p->layerValues[f[1] + ":" + f[2]] = f[3];
        } else if (f[0] == "T" && f.size() == 4 && !f[1].empty() && !f[2].empty()) {
            p->layerText[f[1]] = unescape(f[2]);
            if (!f[3].empty())
                p->layerPcText[f[1]] = unescape(f[3]);
        } else {
            ++bad;
        }
    }
    if (p->font.empty()) {
        SDL_Log("[text-font] string pack %s names no font", path.c_str());
        return nullptr;
    }
    {
        const size_t rows = p->layers.size();
        p->layers.erase(std::remove_if(p->layers.begin(), p->layers.end(),
                                       [&p](const TextPackLayer& l) { return !layerResolves(*p, l); }),
                        p->layers.end());
        bad += static_cast<int>(rows - p->layers.size());
    }
    for (auto it = p->characterCaptions.begin(); it != p->characterCaptions.end();) {
        const auto c = p->strings.find(it->first.substr(it->first.find('|') + 1));
        if (c == p->strings.end()) {
            it = p->characterCaptions.erase(it);
            ++bad;
        } else {
            it->second.first = c->second;
            ++it;
        }
    }
    if (!p->layerText.empty())
        SDL_Log("[text-font] %s: %u layer(s), %u layer string(s)", lang.c_str(),
                static_cast<unsigned>(p->layers.size()), static_cast<unsigned>(p->layerText.size()));
    SDL_Log("[text-font] read %s: %u string(s), %u group(s), %d bad record(s), font %s", path.c_str(),
            static_cast<unsigned>(p->strings.size()), static_cast<unsigned>(p->groups.size()), bad, p->font.c_str());
    return p;
}

}  // namespace

std::string textCaptionKey(uint32_t pageHash, int row) {
    char b[32];
    std::snprintf(b, sizeof(b), "C:%08x:%d", pageHash, row);
    return b;
}

std::string textMenuKey(uint32_t texHash, int u, int v, int w, int h) {
    char b[64];
    std::snprintf(b, sizeof(b), "M:%08x:%d,%d,%d,%d", texHash, u, v, w, h);
    return b;
}

std::string textGroupKey(const std::string& id) {
    return "G:" + id;
}

std::string textCreditKey(const std::string& drawn) {
    return "S:" + drawn;
}

std::string textNamedKey(const std::string& id) {
    return "N:" + id;
}

std::string textFolder() {
    static const std::string s = [] {
        char* base = SDL_GetBasePath();
        std::string r = std::string(base ? base : "") + "assets/text/";
        SDL_free(base);
        return r;
    }();
    return s;
}

std::vector<std::string> textPlayerFontFolders() {
    std::vector<std::string> r{::kernel::platform::dataPathToUtf8(::kernel::platform::dataRoot() / "fonts")};
#if defined(__ANDROID__) && AOM_ANDROID_APK
    // The app's own storage cannot be reached from outside the app, this folder can.
    if (const std::string& shared = ::kernel::platform::androidSharedFolder(); !shared.empty())
        r.push_back(shared + "/fonts");
#endif
    return r;
}

void textMakePlayerFontFolders() {
    for (const std::string& dir : textPlayerFontFolders()) {
        std::error_code ec;
        std::filesystem::create_directory(::kernel::platform::dataPathFromUtf8(dir.c_str()), ec);
    }
}

std::vector<TextPlayerFont> textPlayerFonts() {
    std::vector<TextPlayerFont> r;
    for (const auto& [name, path] : playerFontFiles()) {
        const FontFileInfo& i = probeFontFile(path);
        if (i.loads)
            r.push_back({name, i.family.empty() ? name.substr(0, name.rfind('.')) : i.family});
    }
    // A name the list holds twice, or one of the game's own fonts, takes its file name.
    std::map<std::string, int> uses{{"macondo", 1}, {"almendra", 1}, {"lato", 1}};
    for (const TextPlayerFont& f : r)
        ++uses[lowered(f.label)];
    for (TextPlayerFont& f : r)
        if (uses[lowered(f.label)] > 1)
            f.label += " (" + f.file + ")";
    std::sort(r.begin(), r.end(), [](const TextPlayerFont& a, const TextPlayerFont& b) {
        const std::string la = lowered(a.label), lb = lowered(b.label);
        return la != lb ? la < lb : lowered(a.file) < lowered(b.file);
    });
    return r;
}

bool textFontLoads(const std::vector<unsigned char>& data) {
    stbtt_fontinfo info{};
    return initFont(data, info);
}

void textPlayerFontsChanged() {
    for (const std::string& dir : textPlayerFontFolders()) {
        const std::string under =
            ::kernel::platform::dataPathToUtf8(::kernel::platform::dataPathFromUtf8(dir.c_str()) / "");
        for (auto it = loadedFonts().begin(); it != loadedFonts().end();)
            it = it->first.compare(0, under.size(), under) == 0 ? loadedFonts().erase(it) : std::next(it);
    }
    probedFonts().clear();
    // Decided again on the next read. The generation moves here: a new font can take the freed one's address.
    CaptionSwap& s = g_captionSwap;
    s.font = nullptr;
    s.settings = ~0u;
    ++s.generation;
}

std::string textSubtitleFontChoice() {
    return captionSwap().choice;
}

std::uint32_t textCaptionFontGeneration() {
    return captionSwap().generation;
}

std::string textLanguage(const char* gameLang) {
    const char* v = ::kernel::platform::setting("AOM_TEXT_LANGUAGE");
    std::string r = (v && *v) ? v : (gameLang ? gameLang : "");
    for (char& c : r)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

const TextPackLayer* textPackLayer(const TextPack& pack, uint32_t layerHash,
                                   const std::function<bool(uint32_t)>& menuHasLayer) {
    for (const TextPackLayer& l : pack.layers)
        if (l.layerHash == layerHash && menuHasLayer(l.markHash))
            return &l;
    return nullptr;
}

const std::string* textCaptionString(const TextPack& pack, const std::string& key, const std::string& character) {
    const auto st = pack.strings.find(key);
    if (st == pack.strings.end())
        return nullptr;
    if (!character.empty() && !pack.characterCaptions.empty()) {
        std::string who = character;
        for (char& c : who)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const auto alt = pack.characterCaptions.find(who + "|" + key);
        if (alt != pack.characterCaptions.end() && alt->second.first == st->second)
            return &alt->second.second;
    }
    return &st->second;
}

namespace {
unsigned g_modStringGeneration = 0;  // bumped by every textSetModString: textTexture's cache follows it
}

bool textSetModString(const std::string& lang, const std::string& key, const std::string* text) {
    TextPack* p = const_cast<TextPack*>(textPack(lang));
    if (p == nullptr)
        return false;
    // The pack's own string for each key a mod has set (absent: the key is the mod's).
    static std::map<std::pair<std::string, std::string>, std::pair<bool, std::string>> s_orig;
    const auto k = std::make_pair(lang, key);
    const auto o = s_orig.find(k);
    if (text != nullptr) {
        if (o == s_orig.end()) {
            const auto it = p->strings.find(key);
            s_orig[k] =
                it != p->strings.end() ? std::make_pair(true, it->second) : std::make_pair(false, std::string());
        }
        p->strings[key] = *text;
    } else if (o != s_orig.end()) {
        if (o->second.first)
            p->strings[key] = o->second.second;
        else
            p->strings.erase(key);
        s_orig.erase(o);
    }
    ++g_modStringGeneration;
    return true;
}

const TextPack* textPack(const std::string& lang) {
    if (lang.empty() || lang.size() > 3 ||
        !std::all_of(lang.begin(), lang.end(), [](char c) { return c >= 'a' && c <= 'z'; }))
        return nullptr;
    auto& m = packs();
    const auto it = m.find(lang);
    if (it != m.end())
        return it->second.get();
    return (m[lang] = readPack(lang)).get();
}

TextRaster textRasterize(const std::string& fontFile, const std::string& utf8, int boxW, int boxH, float scale,
                         float nominalPx, bool outline) {
    TextRaster r;
    const Font* f = fontFor(fontFile, utf8);
    const int W = static_cast<int>(std::lround(boxW * scale)), H = static_cast<int>(std::lround(boxH * scale));
    if (!f || W <= 0 || H <= 0 || W > 8192 || H > 8192 || nominalPx <= 0 || hasToken(utf8))
        return r;
    std::vector<uint32_t> cps;
    if (!decodeUtf8(utf8, cps) || cps.empty())
        return r;
    std::vector<Line> lines(1);
    for (uint32_t c : cps) {
        if (c == '\n') {
            lines.emplace_back();
        } else if (c == '\r') {
        } else if (!isSpace(c) && stbtt_FindGlyphIndex(&f->info, static_cast<int>(c)) == 0) {
            SDL_Log("[text-font] %s has no glyph U+%04X", fontFile.c_str(), c);
            return r;
        } else {
            lines.back().push_back(c);
        }
    }
    for (Line& l : lines)
        l = trimmed(l);

    const float px = nominalPx * scale;
    const int radius = outline ? std::max(1, static_cast<int>(std::lround(px * 0.08f))) : 0;
    const float pad = static_cast<float>(radius + 1);
    const Fit fit = layout(*f, lines, px, W - 2 * pad, H - 2 * pad);
    const float s = fit.s;
    const float lineAdv = (f->ascent - f->descent + f->gap) * s;
    const float blockH = fit.lines.size() * lineAdv - f->gap * s;

    std::vector<uint8_t> a(static_cast<size_t>(W) * H, 0);
    std::vector<unsigned char> g;
    for (size_t li = 0; li < fit.lines.size(); ++li) {
        const Line& l = fit.lines[li];
        const int baseline = static_cast<int>(std::lround((H - blockH) * 0.5f + f->ascent * s + li * lineAdv));
        float x = (W - lineWidth(*f, l, s)) * 0.5f;
        for (size_t i = 0; i < l.size(); ++i) {
            const int cp = static_cast<int>(l[i]);
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(&f->info, cp, &adv, &lsb);
            const float ix = std::floor(x);
            const float shift = x - ix;
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            stbtt_GetCodepointBitmapBoxSubpixel(&f->info, cp, s, s, shift, 0, &x0, &y0, &x1, &y1);
            const int gw = x1 - x0, gh = y1 - y0;
            if (gw > 0 && gh > 0) {
                g.assign(static_cast<size_t>(gw) * gh, 0);
                stbtt_MakeCodepointBitmapSubpixel(&f->info, g.data(), gw, gh, gw, s, s, shift, 0, cp);
                const int ox = static_cast<int>(ix) + x0, oy = baseline + y0;
                blendGlyph(a, W, H, g.data(), gw, gh, ox, oy);
            }
            x += adv * s;
            if (i + 1 < l.size())
                x += stbtt_GetCodepointKernAdvance(&f->info, cp, static_cast<int>(l[i + 1])) * s;
        }
    }

    const std::vector<uint8_t> o = radius > 0 ? dilateOutline(a, W, H, radius) : std::vector<uint8_t>();

    r.w = W;
    r.h = H;
    r.rgba.resize(static_cast<size_t>(W) * H * 4);
    for (size_t i = 0; i < a.size(); ++i) {
        const float ta = a[i] / 255.0f;
        const float oa = o.empty() ? 0.0f : o[i] / 255.0f;
        const float out = ta + oa * (1 - ta);
        const float c = out > 0 ? ta / out : 1.0f;  // white over black, straight alpha
        r.rgba[i * 4 + 0] = r.rgba[i * 4 + 1] = r.rgba[i * 4 + 2] = static_cast<uint8_t>(c * 255 + 0.5f);
        r.rgba[i * 4 + 3] = static_cast<uint8_t>(out * 255 + 0.5f);
    }
    return r;
}

namespace {
std::uint32_t g_textTexturesDestroyed = 0;
}  // namespace

std::uint32_t textTexturesDestroyed() {
    return g_textTexturesDestroyed;
}

bgfx::TextureHandle textTexture(const std::string& key, const std::string& lang, int boxW, int boxH, float scale,
                                float nominalPx) {
    static std::unordered_map<std::string, bgfx::TextureHandle> s_cache;
    static float s_scale = 0;
    static unsigned s_generation = 0;
    static std::uint32_t s_fontGeneration = 0;
    if (scale != s_scale || s_generation != g_modStringGeneration || s_fontGeneration != textCaptionFontGeneration()) {
        for (auto& kv : s_cache)
            if (bgfx::isValid(kv.second))
                bgfx::destroy(kv.second);
        if (!s_cache.empty())
            ++g_textTexturesDestroyed;
        s_cache.clear();
        s_scale = scale;
        s_generation = g_modStringGeneration;
        s_fontGeneration = textCaptionFontGeneration();
    }
    char dims[48];
    std::snprintf(dims, sizeof(dims), "|%dx%d|%g", boxW, boxH, nominalPx);
    const std::string ck = key + "|" + lang + dims;
    const auto it = s_cache.find(ck);
    if (it != s_cache.end())
        return it->second;
    bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
    const TextPack* p = textPack(lang);
    const auto st = p ? p->strings.find(key) : std::unordered_map<std::string, std::string>::const_iterator{};
    if (p && st != p->strings.end()) {
        const TextRaster ras = textRasterize(p->font, st->second, boxW, boxH, scale, nominalPx, p->outline);
        if (ras.valid())
            h = bgfx::createTexture2D(static_cast<uint16_t>(ras.w), static_cast<uint16_t>(ras.h), false, 1,
                                      bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                      bgfx::copy(ras.rgba.data(), static_cast<uint32_t>(ras.rgba.size())));
    }
    s_cache[ck] = h;
    return h;
}

}  // namespace manager

namespace manager {
namespace {

TextIconSource s_iconSource = nullptr;
TextTokenMap s_tokenMap = nullptr;
TextIconEpoch s_iconEpoch = nullptr;

constexpr uint32_t kIconBase = 0xF0000;  // supplementary private use: one code point per inline picture

struct RichText {
    std::vector<Line> lines;
    std::vector<TextIcon> icons;
};

// utf8 with {TOKEN} pictures as kIconBase + index; false on bad UTF-8, a missing picture or a glyph
// the font lacks.
bool parseRich(const Font& f, const std::string& fontFile, const std::string& utf8, RichText& out, bool trim = true) {
    out.lines.assign(1, {});
    std::string run;
    auto flush = [&]() -> bool {
        std::vector<uint32_t> cps;
        if (!decodeUtf8(run, cps))
            return false;
        run.clear();
        for (uint32_t c : cps) {
            if (c == '\n') {
                out.lines.emplace_back();
            } else if (c == '\r') {
            } else if (!isSpace(c) && stbtt_FindGlyphIndex(&f.info, static_cast<int>(c)) == 0) {
                SDL_Log("[text-font] %s has no glyph U+%04X", fontFile.c_str(), c);
                return false;
            } else {
                out.lines.back().push_back(c);
            }
        }
        return true;
    };
    for (size_t i = 0; i < utf8.size();) {
        if (utf8[i] == '{') {
            size_t j = i + 1;
            while (j < utf8.size() && (std::isupper(static_cast<unsigned char>(utf8[j])) ||
                                       std::isdigit(static_cast<unsigned char>(utf8[j])) || utf8[j] == '_'))
                ++j;
            if (j > i + 1 && j < utf8.size() && utf8[j] == '}') {
                TextIcon icon;
                if (!s_iconSource || !s_iconSource(utf8.substr(i + 1, j - i - 1), icon) || icon.w <= 0 || icon.h <= 0 ||
                    icon.rgba.size() != static_cast<size_t>(icon.w) * icon.h * 4)
                    return false;
                if (!flush())
                    return false;
                out.lines.back().push_back(kIconBase + static_cast<uint32_t>(out.icons.size()));
                out.icons.push_back(std::move(icon));
                i = j + 1;
                continue;
            }
        }
        run += utf8[i];
        ++i;
    }
    if (!flush())
        return false;
    if (trim)
        for (Line& l : out.lines)
            l = trimmed(l);
    return true;
}

struct RichMetrics {
    const Font& f;
    const RichText& t;
    float iconW(uint32_t c, float s) const {
        const TextIcon& ic = t.icons[c - kIconBase];
        return (f.ascent - f.descent) * s * ic.w / ic.h;
    }
    float width(const Line& line, float s) const {
        float w = 0;
        for (size_t i = 0; i < line.size(); ++i) {
            if (line[i] >= kIconBase) {
                w += iconW(line[i], s);
                continue;
            }
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(&f.info, static_cast<int>(line[i]), &adv, &lsb);
            w += adv * s;
            if (i + 1 < line.size() && line[i + 1] < kIconBase)
                w += stbtt_GetCodepointKernAdvance(&f.info, static_cast<int>(line[i]), static_cast<int>(line[i + 1])) *
                     s;
        }
        return w;
    }
    void wrap(const Line& line, float s, float maxW, std::vector<Line>& out) const {
        Line rest = trimmed(line);
        while (!rest.empty() && width(rest, s) > maxW) {
            size_t fit = 1;
            while (fit < rest.size() && width(Line(rest.begin(), rest.begin() + fit + 1), s) <= maxW)
                ++fit;
            size_t cut = fit;
            while (cut > 0 && !canBreakBefore(rest, cut))
                --cut;
            if (cut == 0)
                cut = fit;
            out.push_back(trimmed(Line(rest.begin(), rest.begin() + cut)));
            rest = trimmed(Line(rest.begin() + cut, rest.end()));
        }
        out.push_back(rest);
    }
    float fitFactor(const std::vector<Line>& lines, float s, float availW, float availH) const {
        float w = 0;
        for (const Line& l : lines)
            w = std::max(w, width(l, s));
        const float h = (lines.size() * (f.ascent - f.descent + f.gap) - f.gap) * s;
        float k = 1.0f;
        if (w > availW)
            k = std::min(k, availW / w);
        if (h > availH)
            k = std::min(k, availH / h);
        return k;
    }
    // The lines as written when each fits maxW; else the whole text re-flowed (a line break joins
    // with a space unless CJK meets it) into the fewest lines that fit, at the narrowest width that
    // keeps that count, so the lines come out of similar width.
    std::vector<Line> balanced(float s, float maxW) const {
        if (std::all_of(t.lines.begin(), t.lines.end(), [&](const Line& l) { return width(l, s) <= maxW; }))
            return t.lines;
        const auto cjk = [](uint32_t c) { return c >= 0x2E80 && c < kIconBase; };
        Line all;
        for (const Line& l : t.lines) {
            if (l.empty())
                continue;
            if (!all.empty() && !cjk(all.back()) && !cjk(l.front()))
                all.push_back(' ');
            all.insert(all.end(), l.begin(), l.end());
        }
        std::vector<Line> fewest;
        wrap(all, s, maxW, fewest);
        float lo = 0, hi = maxW;
        for (int i = 0; i < 24; ++i) {
            const float mid = (lo + hi) * 0.5f;
            std::vector<Line> trial;
            wrap(all, s, mid, trial);
            (trial.size() <= fewest.size() ? hi : lo) = mid;
        }
        std::vector<Line> out;
        wrap(all, s, hi, out);
        return out;
    }

    Fit layout(float px, float availW, float availH, float wrapAt) const {
        const float unit = 1.0f / (f.ascent - f.descent);
        const float minPx = px * wrapAt;
        Fit r{t.lines, px * unit};
        r.s *= fitFactor(r.lines, r.s, availW, availH);
        if (r.s < minPx * unit) {
            Fit w{{}, minPx * unit};
            if (wrapAt >= 1.0f) {
                w.lines = balanced(w.s, availW);
            } else {
                for (const Line& l : t.lines)
                    wrap(l, w.s, availW, w.lines);
            }
            w.s *= fitFactor(w.lines, w.s, availW, availH);
            if (w.s > r.s)
                r = std::move(w);
        }
        r.s *= 0.999f;
        return r;
    }
};

// Bilinear sample of a straight-alpha picture at (x, y) in its pixels, premultiplied (0..255, alpha 0..1).
void sampleIcon(const TextIcon& ic, float x, float y, float out[4]) {
    x = std::clamp(x - 0.5f, 0.0f, static_cast<float>(ic.w - 1));
    y = std::clamp(y - 0.5f, 0.0f, static_cast<float>(ic.h - 1));
    const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    const int x1 = std::min(x0 + 1, ic.w - 1), y1 = std::min(y0 + 1, ic.h - 1);
    const float fx = x - x0, fy = y - y0;
    const int xs[2] = {x0, x1}, ys[2] = {y0, y1};
    const float wx[2] = {1 - fx, fx}, wy[2] = {1 - fy, fy};
    out[0] = out[1] = out[2] = out[3] = 0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const uint8_t* p = &ic.rgba[(static_cast<size_t>(ys[j]) * ic.w + xs[i]) * 4];
            const float w = wx[i] * wy[j] * p[3] / 255.0f;
            out[0] += p[0] * w;
            out[1] += p[1] * w;
            out[2] += p[2] * w;
            out[3] += w;
        }
}

struct CachedTex {
    bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
    uint32_t retryAt = 0;  // SDL ticks; 0 = final
    uint32_t usedAt = 0;   // SDL ticks of its last lookup
    size_t bytes = 0;
};

// Keyed by scale too: captions (window scale) and menus (display-pixel scale) share it. A resize
// leaves stale scales behind, dropped all at once past kMax entries.
// A string that changes every frame (the Time Attack timer's times) is a new texture every frame. Once the cache
// holds kSweepAt textures or kSweepBytes, those not drawn for kIdleMs go (at most every kSweepMs): left to pile up to
// kMax, they took bgfx's last texture handles and the timer's times were not drawn (playtest #83).
std::unordered_map<std::string, CachedTex>& richCache() {
    static std::unordered_map<std::string, CachedTex> s;
    return s;
}
size_t g_richBytes = 0;  // of its textures

// A pool worker's normal priority during a job the game thread needs soon.
struct RaisedWorker {
    const bool on = tl_assetJobsSerial && texJobsOn();
    RaisedWorker() {
        if (on)
            SDL_SetThreadPriority(SDL_THREAD_PRIORITY_NORMAL);
    }
    ~RaisedWorker() {
        if (on)
            SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    }
};

// One textRasterizeRich call, read from the game thread's fonts and pictures: textJobRaster runs on any thread.
struct TextJob {
    std::shared_ptr<const Font> f;  // null: the call fails
    RichText t;
    int W = 0, H = 0;
    float px = 0, wrapAt = 0;
    bool outline = false, leftAlign = false;
    uint32_t ink = 0;
};

// A texture asked for ahead of its first draw (textPrepareString): its raster is made on a worker.
struct Ahead {
    TextJob job;
    TextRaster ras;
    std::atomic<bool> done{false};
    std::shared_ptr<JobGroup> run;
};
std::unordered_map<std::string, std::shared_ptr<Ahead>>& aheadJobs() {
    static std::unordered_map<std::string, std::shared_ptr<Ahead>> s;
    return s;
}

std::string richKey(const std::string& key, float scale) {
    char sc[24];
    std::snprintf(sc, sizeof(sc), "|s%g", scale);
    return key + sc;
}

bgfx::TextureHandle keepRich(const std::string& ck, TextRaster&& ras, bool retryOnFail) {
    constexpr size_t kMax = 2048, kSweepAt = 256, kSweepBytes = size_t{128} << 20;
    constexpr uint32_t kIdleMs = 2000, kSweepMs = 500;
    static uint32_t s_nextSweep = 0;
    auto& cache = richCache();
    const uint32_t now = SDL_GetTicks();
    const auto drop = [](const CachedTex& c) {
        if (bgfx::isValid(c.h))
            bgfx::destroy(c.h);
        g_richBytes -= c.bytes;
    };
    if ((cache.size() >= kSweepAt || g_richBytes >= kSweepBytes) && now >= s_nextSweep) {
        bool swept = false;
        for (auto it = cache.begin(); it != cache.end();) {
            if (now - it->second.usedAt <= kIdleMs) {
                ++it;
                continue;
            }
            drop(it->second);
            it = cache.erase(it);
            swept = true;
        }
        if (swept)
            ++g_textTexturesDestroyed;
        s_nextSweep = now + kSweepMs;
    }
    if (cache.size() >= kMax) {
        for (auto& kv : cache)
            drop(kv.second);
        ++g_textTexturesDestroyed;
        cache.clear();
    }
    CachedTex c;
    c.usedAt = now;
    const bool valid = ras.valid();
    if (valid) {
        // bgfx frees the pixels once they are uploaded.
        auto* const px = new std::vector<uint8_t>(std::move(ras.rgba));
        const bgfx::Memory* const mem = bgfx::makeRef(
            px->data(), static_cast<uint32_t>(px->size()),
            [](void*, void* owner) { delete static_cast<std::vector<uint8_t>*>(owner); }, px);
        c.bytes = px->size();
        c.h = bgfx::createTexture2D(static_cast<uint16_t>(ras.w), static_cast<uint16_t>(ras.h), false, 1,
                                    bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, mem);
    }
    if (!bgfx::isValid(c.h)) {
        c.bytes = 0;
        // A failure (no raster, or no texture handle or memory) is retried, not kept for the rest of the run.
        if (retryOnFail || valid)
            c.retryAt = std::max(1u, SDL_GetTicks() + 1000u);
    }
    g_richBytes += c.bytes;
    CachedTex& slot = cache[ck];
    drop(slot);
    slot = c;
    return c.h;
}

template <typename Make>
bgfx::TextureHandle cachedRich(const std::string& key, float scale, Make make, bool retryOnFail) {
    const std::string ck = richKey(key, scale);
    const uint32_t now = SDL_GetTicks();
    const auto it = richCache().find(ck);
    if (it != richCache().end() && (it->second.retryAt == 0 || now < it->second.retryAt)) {
        it->second.usedAt = now;
        return it->second.h;
    }
    if (const auto ah = aheadJobs().find(ck); ah != aheadJobs().end()) {
        const std::shared_ptr<Ahead> a = ah->second;
        aheadJobs().erase(ah);
        // Never waited for: a busy machine can keep a low-priority worker off the processor for seconds.
        if (a->done.load(std::memory_order_acquire))
            return keepRich(ck, std::move(a->ras), retryOnFail);
    }
    return keepRich(ck, make(), retryOnFail);
}

}  // namespace

void textSetIconSource(TextIconSource source) {
    s_iconSource = source;
}

void textSetTokenMap(TextTokenMap map) {
    s_tokenMap = map;
}

void textSetIconEpoch(TextIconEpoch epoch) {
    s_iconEpoch = epoch;
}

namespace {

TextJob textJob(const std::string& fontFile, const std::string& utf8, int boxW, int boxH, float scale, float nominalPx,
                bool outline, uint32_t ink, bool leftAlign, float wrapAt) {
    TextJob j;
    const Font* f = fontFor(fontFile, utf8);
    j.W = static_cast<int>(std::lround(boxW * scale));
    j.H = static_cast<int>(std::lround(boxH * scale));
    if (!f || j.W <= 0 || j.H <= 0 || j.W > 8192 || j.H > 8192 || nominalPx <= 0)
        return j;
    if (!parseRich(*f, fontFile, utf8, j.t))
        return j;
    if (std::all_of(j.t.lines.begin(), j.t.lines.end(), [](const Line& l) { return l.empty(); }))
        return j;
    j.px = nominalPx * scale;
    j.wrapAt = wrapAt;
    j.outline = outline;
    j.leftAlign = leftAlign;
    j.ink = ink;
    j.f = f->shared_from_this();
    return j;
}

TextRaster textJobRaster(const TextJob& j) {
    TextRaster r;
    if (!j.f)
        return r;
    const Font* const f = j.f.get();
    const RichText& t = j.t;
    const RichMetrics m{*f, t};
    const int W = j.W, H = j.H;
    const uint32_t ink = j.ink;
    const float px = j.px;
    const int radius = j.outline ? std::max(1, static_cast<int>(std::lround(px * 0.08f))) : 0;
    const float pad = static_cast<float>(radius + 1);
    const Fit fit = m.layout(px, W - 2 * pad, H - 2 * pad, j.wrapAt);
    const float s = fit.s;
    const float lineAdv = (f->ascent - f->descent + f->gap) * s;
    const float blockH = fit.lines.size() * lineAdv - f->gap * s;

    std::vector<uint8_t> a(static_cast<size_t>(W) * H, 0);
    struct Placed {
        const TextIcon* ic;
        float x, top, w, h;
        int x0, y0, x1, y1;
    };
    std::vector<Placed> placed;
    std::vector<unsigned char> g;
    for (size_t li = 0; li < fit.lines.size(); ++li) {
        const Line& l = fit.lines[li];
        const float top = (H - blockH) * 0.5f + li * lineAdv;
        const int baseline = static_cast<int>(std::lround(top + f->ascent * s));
        float x = j.leftAlign ? pad : (W - m.width(l, s)) * 0.5f;
        for (size_t i = 0; i < l.size(); ++i) {
            if (l[i] >= kIconBase) {
                const TextIcon& ic = t.icons[l[i] - kIconBase];
                const float iw = m.iconW(l[i], s), ih = (f->ascent - f->descent) * s;
                placed.push_back({&ic, x, top, iw, ih, std::max(0, static_cast<int>(std::floor(x))),
                                  std::max(0, static_cast<int>(std::floor(top))),
                                  std::min(W, static_cast<int>(std::ceil(x + iw))),
                                  std::min(H, static_cast<int>(std::ceil(top + ih)))});
                x += iw;
                continue;
            }
            const int cp = static_cast<int>(l[i]);
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(&f->info, cp, &adv, &lsb);
            const float ix = std::floor(x);
            const float shift = x - ix;
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            stbtt_GetCodepointBitmapBoxSubpixel(&f->info, cp, s, s, shift, 0, &x0, &y0, &x1, &y1);
            const int gw = x1 - x0, gh = y1 - y0;
            if (gw > 0 && gh > 0) {
                g.assign(static_cast<size_t>(gw) * gh, 0);
                stbtt_MakeCodepointBitmapSubpixel(&f->info, g.data(), gw, gh, gw, s, s, shift, 0, cp);
                const int ox = static_cast<int>(ix) + x0, oy = baseline + y0;
                blendGlyph(a, W, H, g.data(), gw, gh, ox, oy);
            }
            x += adv * s;
            if (i + 1 < l.size() && l[i + 1] < kIconBase)
                x += stbtt_GetCodepointKernAdvance(&f->info, cp, static_cast<int>(l[i + 1])) * s;
        }
    }

    // The pictures, premultiplied, over the box that holds them all.
    int bx0 = W, by0 = H, bx1 = 0, by1 = 0;
    for (const Placed& p : placed) {
        bx0 = std::min(bx0, p.x0);
        by0 = std::min(by0, p.y0);
        bx1 = std::max(bx1, p.x1);
        by1 = std::max(by1, p.y1);
    }
    const int bw = std::max(0, bx1 - bx0), bh = std::max(0, by1 - by0);
    std::vector<float> icon(static_cast<size_t>(bw) * bh * 4, 0.0f);
    for (const Placed& p : placed)
        for (int y = p.y0; y < p.y1; ++y)
            for (int xx = p.x0; xx < p.x1; ++xx) {
                float smp[4];
                sampleIcon(*p.ic, (xx + 0.5f - p.x) * p.ic->w / p.w, (y + 0.5f - p.top) * p.ic->h / p.h, smp);
                float* d = &icon[(static_cast<size_t>(y - by0) * bw + (xx - bx0)) * 4];
                for (int k = 0; k < 4; ++k)
                    d[k] = smp[k] + d[k] * (1 - smp[3]);
            }

    const float inkC[3] = {((ink >> 16) & 0xFF) / 255.0f, ((ink >> 8) & 0xFF) / 255.0f, (ink & 0xFF) / 255.0f};
    // Ink text over its dark outline, premultiplied, then the picture over both.
    const auto pixel = [&inkC](uint8_t text, uint8_t outlined, const float ic[4], uint8_t* d) {
        const float ta = text / 255.0f;
        const float oa = outlined / 255.0f;
        const float pa = ic[3] + (ta + oa * (1 - ta)) * (1 - ic[3]);
        for (int k = 0; k < 3; ++k) {
            const float pc = ic[k] / 255.0f + inkC[k] * ta * (1 - ic[3]);
            d[k] = static_cast<uint8_t>(std::clamp(pa > 0 ? pc / pa : 1.0f, 0.0f, 1.0f) * 255 + 0.5f);
        }
        d[3] = static_cast<uint8_t>(std::clamp(pa, 0.0f, 1.0f) * 255 + 0.5f);
    };
    static const float kNoIcon[4] = {0, 0, 0, 0};
    // The pixels of no text at each outline alpha, and those of full text, which hides the outline.
    std::array<std::array<uint8_t, 4>, 256> bare;
    for (int v = 0; v < 256; ++v)
        pixel(0, static_cast<uint8_t>(v), kNoIcon, bare[v].data());
    std::array<uint8_t, 4> solid;
    pixel(255, 0, kNoIcon, solid.data());
    r.w = W;
    r.h = H;
    r.rgba.resize(static_cast<size_t>(W) * H * 4);
    const std::vector<uint8_t> o = radius > 0 ? dilateOutline(a, W, H, radius) : std::vector<uint8_t>();
    for (int y = 0; y < H; ++y) {
        const bool iconRow = y >= by0 && y < by1;
        for (int x = 0; x < W; ++x) {
            const size_t i = static_cast<size_t>(y) * W + x;
            uint8_t* const d = &r.rgba[i * 4];
            const uint8_t outlined = o.empty() ? uint8_t{0} : o[i];
            if (iconRow && x >= bx0 && x < bx1)
                pixel(a[i], outlined, &icon[(static_cast<size_t>(y - by0) * bw + (x - bx0)) * 4], d);
            else if (a[i] == 0)
                std::memcpy(d, bare[outlined].data(), 4);
            else if (a[i] == 255)
                std::memcpy(d, solid.data(), 4);
            else
                pixel(a[i], outlined, kNoIcon, d);
        }
    }
    return r;
}

}  // namespace

TextRaster textRasterizeRich(const std::string& fontFile, const std::string& utf8, int boxW, int boxH, float scale,
                             float nominalPx, bool outline, uint32_t ink, bool leftAlign, float wrapAt) {
    return textJobRaster(textJob(fontFile, utf8, boxW, boxH, scale, nominalPx, outline, ink, leftAlign, wrapAt));
}

bgfx::TextureHandle textTextureIcons(const std::string& key, const std::string& lang, int boxW, int boxH, float scale,
                                     float nominalPx, float wrapAt, int outline) {
    const TextPack* p = textPack(lang);
    const auto st = p ? p->strings.find(key) : std::unordered_map<std::string, std::string>::const_iterator{};
    if (!p || st == p->strings.end())
        return BGFX_INVALID_HANDLE;
    return textTextureString(st->second, lang, boxW, boxH, scale, nominalPx, 0xFFFFFF, false, false, wrapAt, outline);
}

// The block textRasterizeRich with wrapAt 1 lays out unshrunk in a boxW-wide box: its height, and in wOut the width
// of its widest line, both with the padding and in box units.
static float wrappedHeight(const TextPack* p, const std::string& font, const std::string& utf8, int boxW, float scale,
                           float nominalPx, bool ol, float* wOut = nullptr) {
    const Font* f = p ? fontFor(font, utf8) : nullptr;
    const int W = static_cast<int>(std::lround(boxW * scale));
    RichText t;
    if (!f || W <= 0 || scale <= 0 || nominalPx <= 0 || !parseRich(*f, font, utf8, t))
        return 0;
    const RichMetrics m{*f, t};
    const float px = nominalPx * scale;
    const int radius = ol ? std::max(1, static_cast<int>(std::lround(px * 0.08f))) : 0;
    const float pad = static_cast<float>(radius + 1);
    const float s = px / (f->ascent - f->descent);
    const std::vector<Line> lines = m.balanced(s, W - 2 * pad);
    if (wOut != nullptr) {
        float w = 0;
        for (const Line& l : lines)
            w = std::max(w, m.width(l, s));
        *wOut = (w + 2 * pad) / scale;
    }
    const float blockH = lines.size() * (f->ascent - f->descent + f->gap) * s - f->gap * s;
    return (blockH + 2 * pad) / scale;
}

float textWrappedHeight(const std::string& key, const std::string& lang, int boxW, float scale, float nominalPx,
                        int outline) {
    const TextPack* p = textPack(lang);
    const auto st = p ? p->strings.find(key) : std::unordered_map<std::string, std::string>::const_iterator{};
    if (!p || st == p->strings.end())
        return 0;
    return wrappedHeight(p, p->font, st->second, boxW, scale, nominalPx, outline < 0 ? p->outline : outline != 0);
}

float textStringWrappedHeight(const std::string& utf8, const std::string& lang, int boxW, float scale, float nominalPx,
                              bool menu, int outline) {
    const TextPack* p = textPack(lang);
    if (!p)
        return 0;
    const std::string& font = menu && !p->menuFont.empty() ? p->menuFont : p->font;
    return wrappedHeight(p, font, utf8, boxW, scale, nominalPx, outline < 0 ? p->outline && !menu : outline != 0);
}

float textStringWrappedWidth(const std::string& utf8, const std::string& lang, int boxW, float scale, float nominalPx,
                             bool menu, int outline) {
    const TextPack* p = textPack(lang);
    if (!p)
        return 0;
    const std::string& font = menu && !p->menuFont.empty() ? p->menuFont : p->font;
    float w = 0;
    if (wrappedHeight(p, font, utf8, boxW, scale, nominalPx, outline < 0 ? p->outline && !menu : outline != 0, &w) <= 0)
        return 0;
    return w;
}

namespace {

struct StringTex {
    std::string utf8, font, key;
    bool outline = false;
};

// What textTextureString draws and its cache key (without the scale); false when lang has no pack.
bool stringTex(StringTex& t, const std::string& written, const std::string& lang, int boxW, int boxH, float nominalPx,
               uint32_t ink, bool leftAlign, bool menu, float wrapAt, int outline) {
    const TextPack* p = textPack(lang);
    if (!p)
        return false;
    t.utf8 = s_tokenMap && written.find('{') != std::string::npos ? s_tokenMap(written) : written;
    t.font = menu && !p->menuFont.empty() ? p->menuFont : p->font;
    t.outline = outline < 0 ? p->outline && !menu : outline != 0;
    char dims[64];
    std::snprintf(dims, sizeof(dims), "|%dx%d|%g|%06x|%d%d|%g|%d", boxW, boxH, nominalPx, ink & 0xFFFFFFu,
                  leftAlign ? 1 : 0, menu ? 1 : 0, wrapAt, t.outline ? 1 : 0);
    t.key = t.utf8 + "|" + lang + dims;
    if (t.font == kTextCaptionFont)
        t.key += "|f" + std::to_string(textCaptionFontGeneration());
    if (s_iconEpoch && t.utf8.find('{') != std::string::npos)
        t.key += "|e" + std::to_string(s_iconEpoch());
    return true;
}

}  // namespace

bgfx::TextureHandle textTextureString(const std::string& written, const std::string& lang, int boxW, int boxH,
                                      float scale, float nominalPx, uint32_t ink, bool leftAlign, bool menu,
                                      float wrapAt, int outline) {
    StringTex t;
    if (!stringTex(t, written, lang, boxW, boxH, nominalPx, ink, leftAlign, menu, wrapAt, outline))
        return BGFX_INVALID_HANDLE;
    return cachedRich(
        t.key, scale,
        [&]() {
            return textRasterizeRich(t.font, t.utf8, boxW, boxH, scale, nominalPx, t.outline, ink, leftAlign, wrapAt);
        },
        t.utf8.find('{') != std::string::npos);
}

bool textPrepareString(const std::string& written, const std::string& lang, int boxW, int boxH, float scale,
                       float nominalPx, uint32_t ink, bool leftAlign, bool menu, float wrapAt, int outline) {
    StringTex t;
    if (!stringTex(t, written, lang, boxW, boxH, nominalPx, ink, leftAlign, menu, wrapAt, outline))
        return true;
    const std::string ck = richKey(t.key, scale);
    if (const auto it = richCache().find(ck); it != richCache().end()) {
        it->second.usedAt = SDL_GetTicks();
        return true;
    }
    auto& jobs = aheadJobs();
    if (jobs.find(ck) != jobs.end())
        return false;
    constexpr size_t kMaxAhead = 8;
    if (jobs.size() >= kMaxAhead)
        return false;
    auto a = std::make_shared<Ahead>();
    a->job = textJob(t.font, t.utf8, boxW, boxH, scale, nominalPx, t.outline, ink, leftAlign, wrapAt);
    if (!a->job.f)
        return true;
    Ahead* const raw = a.get();
    a->run = std::make_shared<JobGroup>(1, [raw](size_t) {
        const RaisedWorker raised;
        raw->ras = textJobRaster(raw->job);
        raw->done.store(true, std::memory_order_release);
    });
    jobs.emplace(ck, a);
    texJobs().postTextures(std::shared_ptr<JobGroup>(a, a->run.get()), true);  // the group keeps a alive
    return false;
}

void textPreparedTextures() {
    auto& jobs = aheadJobs();
    for (auto it = jobs.begin(); it != jobs.end(); ++it)
        if (it->second->done.load(std::memory_order_acquire)) {
            const std::string ck = it->first;
            const std::shared_ptr<Ahead> a = it->second;
            jobs.erase(it);
            keepRich(ck, std::move(a->ras), false);
            return;
        }
}

float textStringWidth(const std::string& utf8, const std::string& lang, float nominalPx, bool menu) {
    const TextPack* p = textPack(lang);
    if (!p)
        return -1;
    const std::string& font = menu && !p->menuFont.empty() ? p->menuFont : p->font;
    const Font* f = fontFor(font, utf8);
    RichText t;
    if (!f || nominalPx <= 0 || !parseRich(*f, font, utf8, t, false))
        return -1;
    const RichMetrics m{*f, t};
    const float s = nominalPx / (f->ascent - f->descent);
    float w = 0;
    for (const Line& l : t.lines)
        w = std::max(w, m.width(l, s));
    return w;
}

float textAscentRatio(const std::string& fontFile) {
    const Font* f = loadFont(fontFile);
    return f ? f->ascent / (f->ascent - f->descent) : 0.0f;
}

float textLineCapRatio(const std::string& fontFile) {
    const Font* f = loadFont(fontFile);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!f || !stbtt_GetCodepointBox(&f->info, 'H', &x0, &y0, &x1, &y1) || y1 <= 0)
        return 0;
    return (f->ascent - f->descent) / static_cast<float>(y1);
}

float textInkHeight(const std::string& fontFile, const std::string& utf8) {
    const Font* f = fontFor(fontFile, utf8);
    std::vector<uint32_t> cps;
    if (!f || !decodeUtf8(utf8, cps) || cps.empty())
        return 0;
    int top = INT_MIN, bottom = INT_MAX;
    for (uint32_t c : cps) {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (stbtt_FindGlyphIndex(&f->info, static_cast<int>(c)) == 0 ||
            !stbtt_GetCodepointBox(&f->info, static_cast<int>(c), &x0, &y0, &x1, &y1))
            return 0;
        top = std::max(top, y1);
        bottom = std::min(bottom, y0);
    }
    return static_cast<float>(top - bottom) / (f->ascent - f->descent);
}

TextLine textRasterizeLine(const std::string& fontFile, const std::string& utf8, float emPx) {
    TextLine out;
    const Font* f = loadFont(fontFile);
    std::vector<uint32_t> cps;
    if (!f || emPx <= 0 || !decodeUtf8(utf8, cps) || cps.empty())
        return out;
    const float s = stbtt_ScaleForMappingEmToPixels(&f->info, emPx);
    float adv = 0;
    for (size_t i = 0; i < cps.size(); ++i) {
        if (stbtt_FindGlyphIndex(&f->info, static_cast<int>(cps[i])) == 0)
            return out;
        int a = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&f->info, static_cast<int>(cps[i]), &a, &lsb);
        adv += a * s;
        if (i + 1 < cps.size())
            adv += stbtt_GetCodepointKernAdvance(&f->info, static_cast<int>(cps[i]), static_cast<int>(cps[i + 1])) * s;
    }
    // A glyph may reach past its advance on either side: half an em of margin each way.
    const int margin = static_cast<int>(std::ceil(emPx * 0.5f)) + 2;
    const int W = static_cast<int>(std::ceil(adv)) + 2 * margin;
    const int asc = static_cast<int>(std::ceil(f->ascent * s)) + 2;
    const int H = asc + static_cast<int>(std::ceil(-f->descent * s)) + 2;
    if (W <= 0 || H <= 0 || W > 8192 || H > 8192)
        return out;
    out.penX = static_cast<float>(margin);
    out.baseline = static_cast<float>(asc);
    out.advance = adv;
    std::vector<uint8_t> a(static_cast<size_t>(W) * H, 0);
    std::vector<unsigned char> g;
    float x = out.penX;
    for (size_t i = 0; i < cps.size(); ++i) {
        const int cp = static_cast<int>(cps[i]);
        int ad = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&f->info, cp, &ad, &lsb);
        const float ix = std::floor(x);
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetCodepointBitmapBoxSubpixel(&f->info, cp, s, s, x - ix, 0, &x0, &y0, &x1, &y1);
        const int gw = x1 - x0, gh = y1 - y0;
        if (gw > 0 && gh > 0) {
            g.assign(static_cast<size_t>(gw) * gh, 0);
            stbtt_MakeCodepointBitmapSubpixel(&f->info, g.data(), gw, gh, gw, s, s, x - ix, 0, cp);
            const int ox = static_cast<int>(ix) + x0, oy = asc + y0;
            for (int y = 0; y < gh; ++y)
                for (int xx = 0; xx < gw; ++xx)
                    if (oy + y >= 0 && oy + y < H && ox + xx >= 0 && ox + xx < W) {
                        uint8_t& d = a[static_cast<size_t>(oy + y) * W + ox + xx];
                        d = std::max(d, g[static_cast<size_t>(y) * gw + xx]);
                    }
        }
        x += ad * s;
        if (i + 1 < cps.size())
            x += stbtt_GetCodepointKernAdvance(&f->info, cp, static_cast<int>(cps[i + 1])) * s;
    }
    out.r.w = W;
    out.r.h = H;
    out.r.rgba.assign(static_cast<size_t>(W) * H * 4, 255);
    for (size_t i = 0; i < a.size(); ++i)
        out.r.rgba[i * 4 + 3] = a[i];
    return out;
}

TextLineMetrics textCreditMetrics(const std::string& utf8, const std::string& lang, int boxH, float scale,
                                  float capPx) {
    TextLineMetrics r;
    const TextPack* p = textPack(lang);
    if (!p || p->creditFont.empty() || boxH <= 0 || scale <= 0 || capPx <= 0)
        return r;
    const Font* f = loadFont(p->creditFont);
    const float ratio = textLineCapRatio(p->creditFont);
    RichText t;
    if (!f || ratio <= 0 || !parseRich(*f, p->creditFont, utf8, t) || t.lines.size() != 1 || t.lines[0].empty() ||
        !t.icons.empty())
        return r;
    // textRasterizeRich's one-line layout in a box that does not shrink it: Fit's 0.999, pad 1 (no
    // outline), the line block centred vertically.
    const float s = capPx * ratio * scale / (f->ascent - f->descent) * 0.999f;
    const float H = static_cast<float>(std::lround(boxH * scale));
    r.baseline = std::lround((H - (f->ascent - f->descent) * s) * 0.5f + f->ascent * s) / scale;
    r.left = 1.0f / scale;
    r.width = RichMetrics{*f, t}.width(t.lines[0], s) / scale;
    return r;
}

TextRaster textRasterizeCredit(const std::string& utf8, const std::string& lang, int boxW, int boxH, float scale,
                               float capPx) {
    const TextPack* p = textPack(lang);
    const float ratio = p && !p->creditFont.empty() ? textLineCapRatio(p->creditFont) : 0.0f;
    if (ratio <= 0 || capPx <= 0)
        return TextRaster{};
    return textRasterizeRich(p->creditFont, utf8, boxW, boxH, scale, capPx * ratio, false, 0xFFFFFF, true);
}

bgfx::TextureHandle textTextureCredit(const std::string& utf8, const std::string& lang, int boxW, int boxH, float scale,
                                      float capPx) {
    char dims[64];
    std::snprintf(dims, sizeof(dims), "|credit|%dx%d|%g", boxW, boxH, capPx);
    return cachedRich(
        utf8 + "|" + lang + dims, scale, [&]() { return textRasterizeCredit(utf8, lang, boxW, boxH, scale, capPx); },
        false);
}

}  // namespace manager
