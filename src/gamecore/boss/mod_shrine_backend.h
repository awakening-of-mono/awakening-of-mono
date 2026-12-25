#pragma once
// Mods: Dormin's lines at the shrine and in-fight hints for mod colossi, the
// game side of the Lua `shrine` table. Included at the end of mod_cutscene_backend.h, whose
// shrine return it extends; the Lua side is in kernel/platform/mod_cutscene_lua_backend.cpp. No ported body changes.
//
// The lines: the shrine scene (the row's stage +0x94, a camera-orient demo) starts its captions from its cut records
// with DisplayCaptionTableChild(table, cut task, priority 2). While a mod's shrine return plays, a host hook on that
// call hands the scene's first table over for a table of the mod's lines and each later one for an empty table, so
// the game's own caption task (st_dispcaptiontable, st_dispcaption) shows them on the scene's camera and timing. The
// voice is the scene's stream (the row's +0x9C sequence, played when the scene starts); the mod may name another or
// none, and give each line a sound of its own, started with the line's task.
//
// The camera: the scene's cuts are the row's stage; a mod may name another row's scene (mod_cutscene_backend.h,
// shrineSceneFrom) or lay a camera path over the scene's cameras, through the cutscene module's camera hook, from the
// stage's fade-in to the scene's end.
//
// The hints: the game shows a colossus hint as an event demo whose caption child is waitSheetAndShowCaption (the
// sheet's caption table through DisplayCaptionTableBlock, priority 3). A mod hint runs that same function on a host
// fiber with a stand-in event demo slot, and a host hook on DisplayCaptionTableBlock hands the sheet's table over for
// one with the mod's line. A hint's enable, show and clear conditions are SCRConditionDef lists as an SCRHintStatus
// row holds them, run by execCondition on the colossus's own fiber as updateHintWork runs its row's.
//
// The words: a mod table's rows name the template caption's page (a loaded caption texture) with rows 12..15 of it;
// when a line's task starts, the text pack's string for that page and row is set to the line's text in every
// language (manager::textSetModString), and each one the module set is put back afterwards. Font-drawn text only: a
// line or hint the font cannot draw in the language shown (no text pack, a glyph the font lacks) is left out, as the
// strip would otherwise draw the page's own art for that row.
#include <algorithm>
#include "../ui/sprite_caption_table_struct.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "../../kernel/sound/mod_sound_backend.h"

namespace gamecore {
namespace mod_colossus {

constexpr int kShrineLangs = 6;
inline const char* const kShrineLang[kShrineLangs] = {"en", "fr", "de", "it", "es", "ja"};
// Strip rows of the template page that carry the mod's words, used in turn so lines that overlap in their fades
// each keep their own (st_dispcaption's UV register holds rows 0..15).
constexpr int kShrineRowBase = 12, kShrineRows = 4;
constexpr int kShrineMaxLines = 48;
// A caption sheet (SH_StageDataDEFAULT index) whose table is one short line: the shrine area's "be on thy way" (sheet
// 165, measured). A mod hint loads it as the game's hint does, and borrows its page for the mod's words.
constexpr int kHintSheet = 165;
// A hint's conditions: SCRHintStatus +0x00 enable, +0x04 show, +0x10 clear.
enum HintCond { kHintEnable = 0, kHintShow = 1, kHintClear = 2, kHintConds = 3 };
constexpr int kHintMaxHints = 32, kHintMaxCalls = 8;
constexpr std::uint32_t kHintCondChunk = 0x360;  // a slot, a header and 9 rows of 80, a reference cell
constexpr std::uint32_t kHintCondBytes = kHintCondChunk * kHintMaxHints * kHintConds;

struct ShrineLine {
    std::string text[kShrineLangs];
    std::string voice;  // a mod sound file, started with the line; empty none
    bool drawable = true;
    float start = 0, time = 5, fadeIn = 1, fadeOut = 1;
};

// A caption table in guest memory as st_dispcaptiontable reads it: the reference cell, its sheet header and type,
// one 0x18-byte row per line whose caption reference resolves to the template's caption container.
struct ModTable {
    std::uint32_t mem = 0;
    std::uint32_t ref = 0, emptyRef = 0, texture = 0, page = 0;
    int lines = 0;
};

struct ShrineHint {
    std::string text[kShrineLangs];
    float after = 60, every = 0, time = 6;
    int tries = 1, times = 1;
    std::uint32_t cond[kHintConds] = {0, 0, 0};  // reference cells to SCRConditionDef lists; 0 none
    // this try
    int shown = 0;
    float clock = 0, nextAt = 0;
    bool cleared = false;
    // the colossus fiber's last evaluation
    bool ok[kHintConds] = {true, true, false};
    bool due = false;
};
struct HintSet {
    int handle = 0;
    std::string name;
    std::vector<ShrineHint> hints;
    bool sequence = false;  // one live hint at a time, the next once its clear condition holds
    bool fighting = false;
    std::uint32_t condMem = 0;
};

struct ShrineMod {
    // the lines for the next shrine return a death step plays
    std::vector<ShrineLine> lines;
    bool armed = false;
    int voiceMode = 0;  // 0: the scene's own stream; 1: voiceName; 2: none
    std::string voiceName;
    // the scene playing
    bool sceneOn = false;
    int tables = 0, spawned = 0;
    std::vector<ShrineLine> playing;
    ModTable table;
    std::vector<int> voices;
    // the camera path over the next shrine scene
    std::vector<CamKey> camKeys;
    int camEase = 3;
    bool camArmed = false, camOn = false;
    std::int32_t camFrames0 = 0;
    // hints
    std::vector<HintSet> sets;
    std::vector<std::pair<std::string, int>> tries;  // name -> tries counted
    std::vector<std::pair<std::string, int>> rows;   // name -> the live hint of a sequence
    std::vector<std::uint32_t> freeCond;
    bool hintBusy = false, hintPending = false;
    ShrineLine hintLine;
    std::string hintName;
    ModTable hintTable;
    std::uint32_t hintSlot = 0, hintThread = 0;
    // the strings this module set, to put back
    std::vector<std::string> keys;
    // the line each strip row carries now
    int rowLine[kShrineRows] = {-1, -1, -1, -1};
};
inline ShrineMod& shrineMod() {
    static ShrineMod m;
    return m;
}

inline int& shrineNamed(std::vector<std::pair<std::string, int>>& v, const std::string& name) {
    for (auto& t : v)
        if (t.first == name)
            return t.second;
    v.push_back({name, 0});
    return v.back().second;
}
inline int& shrineTries(const std::string& name) {
    return shrineNamed(shrineMod().tries, name);
}
inline int& shrineSeqRow(const std::string& name) {
    return shrineNamed(shrineMod().rows, name);
}

// The container a packed back-reference cell names, 0 when unresolved.
inline std::uint32_t shrineDeref(std::uint32_t ref) {
    const std::uint32_t w = rd(ref);
    const std::uint32_t back = w & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t c = back != 0 ? rd(ref - back) : 0u;
    return c == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ? 0u : c;
}
// The texture a caption container draws from in the game's language, as st_dispcaptiontable resolves it.
inline std::uint32_t captionTexture(std::uint32_t capC) {
    const std::uint32_t langTable = capC != 0 ? rd(capC + 0x10u) : 0u;
    if (langTable == 0)
        return 0;
    const std::uint32_t langC =
        shrineDeref(langTable + static_cast<std::uint32_t>(::gamecore::sheetFsLanguageCode) * 4u - 4u);
    const std::uint32_t caption = langC != 0 ? rd(langC + 0x10u) : 0u;
    return caption != 0 ? rd(caption + 0x0Cu) : 0u;
}

// Whether the font text draws `text` in the language it shows now (the caption strip's font; a hint also the plate's
// menu font); `why` says what is missing. The strip draws the page's art when it does not.
inline bool shrineDrawable(const std::string text[kShrineLangs], bool hint, std::string& why) {
    const std::string lang = ::manager::textLanguage(::manager::CaptionTextBackend::gameLanguage());
    int k = -1;
    for (int i = 0; i < kShrineLangs; ++i)
        if (lang == kShrineLang[i])
            k = i;
    if (k < 0 || ::manager::textPack(lang) == nullptr) {
        why = "no font text for the language '" + lang + "'";
        return false;
    }
    if (::manager::textStringWidth(text[k], lang, 30.0f, false) < 0.0f ||
        (hint && ::manager::textStringWidth(text[k], lang, 15.0f, true) < 0.0f)) {
        why = "the " + lang + " font cannot draw it";
        return false;
    }
    return true;
}

// Builds `t` from the first row of the game's caption table `gameRef` (its caption container and vertical place),
// with one row per line. False when the game's table has no row or its page is not a known caption page.
inline bool buildModTable(ModTable& t, std::uint32_t gameRef, const std::vector<ShrineLine>& lines) {
    const std::uint32_t c = shrineDeref(gameRef);
    if (c == 0 || rd(c + 0x0Cu) == 0)
        return false;
    const std::uint32_t row0 =
        rd(c + 0x10u) + ((rd(gameRef) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            rd(rd(c + 8u) + 0x0Cu);
    const std::uint32_t capC = shrineDeref(row0);
    t.texture = captionTexture(capC);
    t.page = t.texture != 0 ? ::manager::getCaptionTextBackend().pageOf(t.texture) : 0u;
    if (capC == 0 || t.texture == 0 || t.page == 0)
        return false;
    if (t.mem == 0)
        t.mem = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x800, 0x40));
    if (t.mem == 0)
        return false;
    const std::uint32_t b = t.mem;
    std::memset(ps2ptr<std::uint8_t>(b), 0, 0x800);
    const int n = static_cast<int>(std::min<std::size_t>(lines.size(), kShrineMaxLines));
    wr(b + 0x0Cu, 0x18u);  // SheetType: recordSize
    for (const std::uint32_t h : {0x40u, 0x60u}) {
        wr(b + h + 0x08u, b);  // SheetHeader: type
        wr(b + h + 0x0Cu, h == 0x40u ? static_cast<std::uint32_t>(n) : 0u);
        wr(b + h + 0x10u, b + 0x100u);  // dataAdrs
    }
    wr(b + 0x80u, b + 0x40u);  // the table's slot and reference cell
    wr(b + 0x84u, 4u);
    wr(b + 0x88u, b + 0x60u);  // the empty table's
    wr(b + 0x8Cu, 4u);
    wr(b + 0x90u, capC);  // the caption container's slot
    const std::uint16_t yoff = ps2ptr<const ::gamecore::SSpriteCaptionTable>(row0)->yOffset;
    for (int i = 0; i < n; ++i) {
        const std::uint32_t e = b + 0x100u + static_cast<std::uint32_t>(i) * 0x18u;
        wr(e, e - (b + 0x90u));
        ps2ptr<::gamecore::SSpriteCaptionTable>(e)->priority =
            static_cast<std::uint8_t>(kShrineRowBase + i % kShrineRows);
        ps2ptr<::gamecore::SSpriteCaptionTable>(e)->yOffset = yoff;
        wrf(e + 0x08u, lines[static_cast<std::size_t>(i)].start);
        wrf(e + 0x0Cu, lines[static_cast<std::size_t>(i)].start + lines[static_cast<std::size_t>(i)].time);
        wrf(e + 0x10u, lines[static_cast<std::size_t>(i)].fadeIn);
        wrf(e + 0x14u, lines[static_cast<std::size_t>(i)].fadeOut);
    }
    t.ref = b + 0x84u;
    t.emptyRef = b + 0x8Cu;
    t.lines = n;
    return true;
}

inline void shrineSetWords(const ModTable& t, int row, const ShrineLine& line) {
    ShrineMod& m = shrineMod();
    const std::string key = ::manager::textCaptionKey(t.page, row);
    for (int k = 0; k < kShrineLangs; ++k)
        ::manager::textSetModString(kShrineLang[k], key, &line.text[k]);
    for (const std::string& x : m.keys)
        if (x == key)
            return;
    m.keys.push_back(key);
}
inline void shrinePutWordsBack() {
    ShrineMod& m = shrineMod();
    for (const std::string& key : m.keys)
        for (int k = 0; k < kShrineLangs; ++k)
            ::manager::textSetModString(kShrineLang[k], key, nullptr);
    m.keys.clear();
}

// DisplayCaptionTableChild(captionTableRef, parent, priority) during a mod's shrine return: the scene's caption cuts
// pass priority 2; the first table becomes the mod's, the rest empty.
inline bool hookShrineCaptionChild(Frame& f) {
    ShrineMod& m = shrineMod();
    if (!m.sceneOn || f.args[2].i != 2)
        return false;
    const std::uint32_t gameRef = static_cast<std::uint32_t>(f.args[0].i);
    ++m.tables;
    if (m.tables == 1 && !m.playing.empty() && buildModTable(m.table, gameRef, m.playing)) {
        f.args[0].i = m.table.ref;
        std::fprintf(stderr,
                     "[shrine] scene caption table 1 (ref 0x%08x) handed over for the mod's %d line(s): page %08x, "
                     "strip rows %d..%d\n",
                     gameRef, m.table.lines, m.table.page, kShrineRowBase, kShrineRowBase + kShrineRows - 1);
    } else {
        if (m.table.emptyRef == 0 && m.tables == 1)
            buildModTable(m.table, gameRef, {});
        f.args[0].i = m.table.emptyRef != 0 ? m.table.emptyRef : gameRef;
        std::fprintf(stderr, "[shrine] scene caption table %d (ref 0x%08x) left empty\n", m.tables, gameRef);
    }
    f.argsChanged = true;
    return false;
}

// DisplayCaptionTableBlock(captionTable, parentScriptObj, priority, statusCell) from a mod hint's own fiber.
inline bool hookShrineCaptionBlock(Frame& f) {
    ShrineMod& m = shrineMod();
    if (!m.hintPending || static_cast<std::uint32_t>(f.args[1].i) != m.hintThread)
        return false;
    m.hintPending = false;
    const std::uint32_t gameRef = static_cast<std::uint32_t>(f.args[0].i);
    std::vector<ShrineLine> one{m.hintLine};
    if (!buildModTable(m.hintTable, gameRef, one)) {
        std::fprintf(stderr, "[shrine] hint %s: sheet %d's caption table has no page to borrow\n", m.hintName.c_str(),
                     kHintSheet);
        return false;
    }
    f.args[0].i = m.hintTable.ref;
    f.argsChanged = true;
    return false;
}

// st_dispcaption(line): a line of a mod table starting; its strip row gets the line's words, and its voice starts.
inline bool hookShrineLine(Frame& f) {
    ShrineMod& m = shrineMod();
    const std::uint32_t w = static_cast<std::uint32_t>(f.args[0].i);
    const std::uint32_t node = rd(w + 4u) - 0x14u;
    const std::uint32_t ref = rd(node);
    const int row = static_cast<int>(rd(w + 0x0Cu)) - kShrineRowBase;
    if (row < 0 || row >= kShrineRows)
        return false;
    if (m.table.ref != 0 && ref == m.table.ref && rd(w) == m.table.texture) {
        const int i = m.spawned++;
        if (i < static_cast<int>(m.playing.size())) {
            const ShrineLine& line = m.playing[static_cast<std::size_t>(i)];
            shrineSetWords(m.table, kShrineRowBase + row, line);
            std::fprintf(stderr, "[shrine] line %d of %d shown (strip row %d, %.2f s, death frame %d): \"%s\"\n", i + 1,
                         static_cast<int>(m.playing.size()), kShrineRowBase + row, rdf(w + 0x18u),
                         static_cast<int>(cut().death.frames), line.text[0].c_str());
            if (!line.voice.empty()) {
                std::string err;
                const int h = ::kernel::modsound::play(std::filesystem::u8path(line.voice), 1.0f, false, err);
                if (h > 0)
                    m.voices.push_back(h);
                std::fprintf(stderr, "[shrine] line %d's voice %s: %s (death frame %d)\n", i + 1,
                             std::filesystem::u8path(line.voice).filename().string().c_str(),
                             h > 0 ? ("started, sound " + std::to_string(h)).c_str() : err.c_str(),
                             static_cast<int>(cut().death.frames));
            }
        }
    } else if (m.hintTable.ref != 0 && ref == m.hintTable.ref && rd(w) == m.hintTable.texture) {
        shrineSetWords(m.hintTable, kShrineRowBase + row, m.hintLine);
        std::fprintf(stderr, "[shrine] hint %s shown (%.2f s): \"%s\"\n", m.hintName.c_str(), rdf(w + 0x18u),
                     m.hintLine.text[0].c_str());
    }
    return false;
}

inline void shrineHooks() {
    ShrineMod& m = shrineMod();
    const bool on = m.sceneOn || m.hintBusy;
    ::kernel::platform::modHooksSetHost("DisplayCaptionTableChild", m.sceneOn ? &hookShrineCaptionChild : nullptr);
    ::kernel::platform::modHooksSetHost("DisplayCaptionTableBlock", m.hintBusy ? &hookShrineCaptionBlock : nullptr);
    ::kernel::platform::modHooksSetHost("st_dispcaption", on ? &hookShrineLine : nullptr);
}

// The sequence `name` names (AdpcmSeq_<name>, or the whole symbol): its record, 0 when none is loaded.
inline std::uint32_t adpcmSeqRecord(const std::string& name) {
    const std::string sym = name.compare(0, 9, "AdpcmSeq_") == 0 ? name : "AdpcmSeq_" + name;
    const std::uint32_t imp = ::kernel::xff_import::resolveImport(sym.c_str());
    return imp != 0 ? rd(imp) : 0u;
}
// The shrine scenes' stream names the game holds, for the log: the row's own sequence by name when one matches.
inline std::string adpcmSeqName(std::uint32_t rec) {
    if (rec == 0)
        return "none";
    char b[48];
    for (int i = 1; i <= 16; ++i)
        for (int j = 0; j <= 2; ++j) {
            if (j == 0)
                std::snprintf(b, sizeof b, "HOME_BOSS_%02d", i);
            else
                std::snprintf(b, sizeof b, "HOME_BOSS_%02d_%d", i, j);
            if (adpcmSeqRecord(b) == rec)
                return std::string("AdpcmSeq_") + b;
        }
    std::snprintf(b, sizeof b, "record 0x%08x", rec);
    return b;
}

// The copied shrine row's scene stream (+0x9C): the mod's choice. `slotAt` is a free word below the row for the new
// reference's back-slot. Called by shrineSignal before the jump.
inline void shrineApplyVoice(std::uint32_t row, std::uint32_t slotAt) {
    ShrineMod& m = shrineMod();
    const std::uint32_t at = row + static_cast<std::uint32_t>(offsetof(::gamecore::BossStatus, hokoraStageBgm));
    const std::uint32_t c = shrineDeref(at);
    const std::uint32_t own =
        c != 0
            ? rd(c + 0x10u) + ((rd(at) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                  rd(rd(c + 8u) + 0x0Cu)
            : 0u;
    if (!m.armed || m.voiceMode == 0) {
        std::fprintf(stderr, "[shrine] scene stream: the row's own (%s)\n", adpcmSeqName(own).c_str());
        return;
    }
    if (m.voiceMode == 2) {
        wr(at, 0u);
        std::fprintf(stderr, "[shrine] scene stream: none (the row's own was %s)\n", adpcmSeqName(own).c_str());
        return;
    }
    const std::uint32_t rec = adpcmSeqRecord(m.voiceName);
    if (rec == 0) {
        std::fprintf(stderr, "[shrine] scene stream: no AdpcmSeq_%s is loaded; the row's own (%s) plays\n",
                     m.voiceName.c_str(), adpcmSeqName(own).c_str());
        return;
    }
    // A one-record sheet holding the named sequence: header +0x08 type (recordSize 0), +0x10 the record.
    static std::uint32_t sheet = 0;
    if (sheet == 0)
        sheet = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x80, 0x40));
    if (sheet == 0)
        return;
    std::memset(ps2ptr<std::uint8_t>(sheet), 0, 0x80);
    wr(sheet + 0x40u + 0x08u, sheet);
    wr(sheet + 0x40u + 0x0Cu, 1u);
    wr(sheet + 0x40u + 0x10u, rec);
    wr(slotAt, sheet + 0x40u);
    wr(at, at - slotAt);
    std::fprintf(stderr, "[shrine] scene stream: AdpcmSeq_%s in place of the row's own (%s)\n", m.voiceName.c_str(),
                 adpcmSeqName(own).c_str());
}

// shrineWait's bracket: the scene's caption calls are the mod's while it runs. Lines the font cannot draw now are
// left out.
inline void shrineSceneBegin() {
    ShrineMod& m = shrineMod();
    if (!m.armed)
        return;
    m.sceneOn = true;
    m.tables = 0;
    m.spawned = 0;
    m.playing.clear();
    m.voices.clear();
    for (std::size_t i = 0; i < m.lines.size(); ++i) {
        std::string why;
        if (shrineDrawable(m.lines[i].text, false, why)) {
            m.playing.push_back(m.lines[i]);
            continue;
        }
        std::fprintf(stderr, "[shrine] line %d left out, drawn as nothing: %s\n", static_cast<int>(i) + 1, why.c_str());
    }
    shrineHooks();
    std::fprintf(stderr, "[shrine] the mod's %d line(s) armed for the scene (%d of %d drawable)\n",
                 static_cast<int>(m.playing.size()), static_cast<int>(m.playing.size()),
                 static_cast<int>(m.lines.size()));
}
// shrineWait at the stage's fade-in: the mod's camera path takes the scene's cameras.
inline void shrineCameraBegin() {
    ShrineMod& m = shrineMod();
    if (!m.camArmed)
        return;
    Cutscene& k = cut();
    k.keys = m.camKeys;
    k.ease = m.camEase;
    k.camFrame = 0;
    k.keysHit = 0;
    k.cam = 1;
    setCameraHook(true);
    m.camOn = true;
    m.camFrames0 = k.camFrames;
    std::fprintf(stderr, "[shrine] scene camera: the mod's path, %zu key(s) over %.2f s, from death frame %d\n",
                 m.camKeys.size(), m.camKeys.back().t, static_cast<int>(cut().death.frames));
}
inline void shrineSceneEnd() {
    ShrineMod& m = shrineMod();
    if (m.camOn) {
        Cutscene& k = cut();
        std::fprintf(stderr,
                     "[shrine] scene camera: the mod's path held %d frame(s), %d key(s) reached; the game's "
                     "camera back\n",
                     k.camFrames - m.camFrames0, k.keysHit);
        cameraToGame(0.0f);
        m.camOn = false;
    }
    m.camArmed = false;
    if (!m.sceneOn)
        return;
    m.sceneOn = false;
    m.armed = false;
    shrineHooks();
    shrinePutWordsBack();
    int still = 0;
    for (const int h : m.voices)
        if (::kernel::modsound::playing(h)) {
            ::kernel::modsound::stop(h);
            ++still;
        }
    std::fprintf(stderr,
                 "[shrine] scene over: %d caption table(s) taken, %d of the mod's line(s) shown, %d line voice(s) "
                 "started (%d still playing, stopped)\n",
                 m.tables, m.spawned, static_cast<int>(m.voices.size()), still);
    m.voices.clear();
}

// A line voice's file decoded now (the mod's own sound path), so the line's start only mixes it in.
inline bool shrineLoadVoice(const std::string& file, std::string& err) {
    ::kernel::modsound::Mixer& mx = ::kernel::modsound::mixer();
    const std::filesystem::path p = std::filesystem::u8path(file);
    const std::string key = p.string();
    {
        std::lock_guard<std::mutex> lock(mx.mu);
        if (mx.cache.count(key) != 0)
            return true;
    }
    std::shared_ptr<const ::kernel::modsound::Clip> clip = ::kernel::modsound::decode(p, err);
    if (!clip)
        return false;
    std::lock_guard<std::mutex> lock(mx.mu);
    mx.cache[key] = clip;
    return true;
}

// ------------------------------------------------ hints

// The hint's own fiber: waitSheetAndShowCaption on a stand-in event demo slot, the sheet loaded and let go as the
// game's hint does.
inline void hintEntry(void*) {
    ShrineMod& m = shrineMod();
    if (m.hintSlot == 0)
        m.hintSlot = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x60, 0x10));
    if (m.hintSlot != 0) {
        std::memset(ps2ptr<std::uint8_t>(m.hintSlot), 0, 0x60);
        ::gamecore::ScrEventDemoManager* const slot = ps2ptr<::gamecore::ScrEventDemoManager>(m.hintSlot);
        slot->spawnChild = kHintSheet;
        m.hintThread = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
        m.hintPending = true;
        ::waitSheetAndShowCaption(slot);
        m.hintPending = false;
    }
    shrinePutWordsBack();
    m.hintBusy = false;
    shrineHooks();
    std::fprintf(stderr, "[shrine] hint %s over\n", m.hintName.c_str());
}

// False when the font cannot draw the hint now: it is not shown.
inline bool showHint(const std::string& name, const ShrineHint& h) {
    ShrineMod& m = shrineMod();
    std::string why;
    if (!shrineDrawable(h.text, true, why)) {
        std::fprintf(stderr, "[shrine] hint %s left out, drawn as nothing: %s\n", name.c_str(), why.c_str());
        return false;
    }
    m.hintBusy = true;
    m.hintName = name;
    m.hintLine = ShrineLine{};
    for (int k = 0; k < kShrineLangs; ++k)
        m.hintLine.text[k] = h.text[k];
    m.hintLine.start = 0.0f;
    m.hintLine.time = h.time;
    m.hintLine.fadeIn = m.hintLine.fadeOut = 0.25f;
    shrineHooks();
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&hintEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                  0x4000, 0, 8, nullptr);
    return true;
}

// execCondition on a reference cell of a hint set's block, as updateHintWork passes its row's fields.
inline bool hintCondHolds(std::uint32_t obj, std::uint32_t cell) {
    return ::gamecore::execCondition(static_cast<std::uint64_t>(obj),
                                     reinterpret_cast<std::uint64_t>(ps2ptr<std::uint32_t>(cell))) != 0;
}

// On colossus s's own fiber, each tick of a fight: the conditions of its live hints in updateHintWork's order: enable
// (the row is skipped while it fails), then clear, then show once the hint's time has come.
inline void shrineHintConditions(const Slot& s) {
    ShrineMod& m = shrineMod();
    if (s.obj == 0 || s.defeated)
        return;
    for (HintSet& set : m.sets) {
        if (set.handle != s.handle || !set.fighting || set.condMem == 0)
            continue;
        const int live = set.sequence ? shrineSeqRow(set.name) : -1;
        for (std::size_t i = 0; i < set.hints.size(); ++i) {
            ShrineHint& h = set.hints[i];
            if (h.cleared || (live >= 0 && static_cast<int>(i) != live))
                continue;
            h.ok[kHintEnable] = h.cond[kHintEnable] == 0 || hintCondHolds(s.obj, h.cond[kHintEnable]);
            h.ok[kHintClear] = h.ok[kHintEnable] && h.cond[kHintClear] != 0 && hintCondHolds(s.obj, h.cond[kHintClear]);
            if (h.ok[kHintEnable] && !h.ok[kHintClear] && h.due)
                h.ok[kHintShow] = h.cond[kHintShow] == 0 || hintCondHolds(s.obj, h.cond[kHintShow]);
        }
    }
}

// Once a tick: each hint set's tries (a fight beginning counts one; the colossus defeated starts the count again) and
// each live hint's clock (game time while its colossus is in a fight, the game neither paused nor in a cutscene, and
// its enable condition holds), its clear and its showings.
inline void shrineEvents() {
    ShrineMod& m = shrineMod();
    const bool paused = ::gcGlobal()->pauseGame != 0;
    const bool demo = (rd(cell::gamecore::__gameMode) & 1u) != 0 || cut().on;
    const float dt = ::gcGlobal()->gameDelta;
    for (HintSet& set : m.sets) {
        const Slot* const s = slotOf(set.handle);
        const bool fighting = s != nullptr && s->state == State::Ready && s->fight;
        if (s != nullptr && s->defeated && (shrineTries(set.name) != 0 || shrineSeqRow(set.name) != 0)) {
            shrineTries(set.name) = 0;
            shrineSeqRow(set.name) = 0;
            std::fprintf(stderr, "[shrine] hints %s: colossus %d defeated, tries back to 0\n", set.name.c_str(),
                         set.handle);
        }
        if (fighting && !set.fighting) {
            const int t = ++shrineTries(set.name);
            for (ShrineHint& h : set.hints) {
                h.shown = 0;
                h.clock = 0.0f;
                h.nextAt = h.after;
                h.cleared = false;
                h.due = false;
                h.ok[kHintEnable] = h.ok[kHintShow] = true;
                h.ok[kHintClear] = false;
            }
            std::fprintf(stderr, "[shrine] hints %s: fight %d begins (try %d)%s\n", set.name.c_str(), set.handle, t,
                         set.sequence ? (", at hint " + std::to_string(shrineSeqRow(set.name) + 1)).c_str() : "");
        }
        set.fighting = fighting;
        if (!fighting || paused || demo)
            continue;
        const int tries = shrineTries(set.name);
        bool fired = false;
        for (std::size_t i = 0; i < set.hints.size(); ++i) {
            ShrineHint& h = set.hints[i];
            if (h.cleared || (set.sequence && static_cast<int>(i) != shrineSeqRow(set.name)))
                continue;
            if (!h.ok[kHintEnable])
                continue;
            if (h.ok[kHintClear]) {
                h.cleared = true;
                h.ok[kHintClear] = false;
                if (set.sequence) {
                    const int next = ++shrineSeqRow(set.name);
                    if (static_cast<std::size_t>(next) < set.hints.size()) {
                        ShrineHint& n = set.hints[static_cast<std::size_t>(next)];
                        n.clock = 0.0f;
                        n.nextAt = n.after;
                        n.shown = 0;
                    }
                }
                std::fprintf(stderr, "[shrine] hints %s: hint %d cleared at %.1f s of its clock%s\n", set.name.c_str(),
                             static_cast<int>(i) + 1, h.clock, set.sequence ? ", the next is live" : "");
                continue;
            }
            h.clock += dt;
            // A show condition is run on the fiber's next tick once the time has come.
            const bool checked = h.due || h.cond[kHintShow] == 0;
            h.due = tries >= h.tries && (h.times == 0 || h.shown < h.times) && h.clock >= h.nextAt;
            if (!h.due || !checked || !h.ok[kHintShow] || m.hintBusy || fired)
                continue;
            ++h.shown;
            h.nextAt = h.every > 0.0f ? h.clock + h.every : 1e30f;
            h.due = false;
            std::fprintf(stderr, "[shrine] hints %s: hint %d fires at %.1f s of its clock, try %d (shown %d)\n",
                         set.name.c_str(), static_cast<int>(i) + 1, h.clock, tries, h.shown);
            fired = showHint(set.name + "#" + std::to_string(i + 1), h);
        }
    }
}

// One condition list of a hint into its set's block: rows as brainRow lays a table brain's out (listMode 1 all, 2
// any) and their terminator, and a reference cell to the first. Returns the error, or "".
// Each list has a chunk of its own in the set's block (hint * 3 + which), holding its sheet's slot, header, rows and
// reference cell.
inline std::string hintCondList(HintSet& set, int hint, int which, const BNode& list, std::uint32_t& cell) {
    ShrineMod& m = shrineMod();
    const BNode* any = list.get("any");
    const BNode& calls = any != nullptr ? *any : list;
    const std::vector<const BNode*> rows = calls.list();
    if (rows.empty())
        return "a condition list names no condition";
    if (static_cast<int>(rows.size()) > kHintMaxCalls)
        return "at most " + std::to_string(kHintMaxCalls) + " conditions in a list";
    if (hint < 0 || hint >= kHintMaxHints)
        return "at most " + std::to_string(kHintMaxHints) + " hints";
    if (set.condMem == 0)
        set.condMem = takeBlock(m.freeCond, kHintCondBytes);
    if (set.condMem == 0)
        return "no memory for the conditions";
    const std::uint32_t chunk = set.condMem + static_cast<std::uint32_t>(hint * kHintConds + which) * kHintCondChunk;
    std::memset(ps2ptr<std::uint8_t>(chunk), 0, kHintCondChunk);
    BrainBuilder b;
    b.beginAt(chunk, kHintCondChunk, 1);
    const BrainSheet sh = b.sheet("_SCRConditionDef", 80, static_cast<std::uint32_t>(rows.size() + 1));
    const std::uint32_t at = b.take(4, 4);
    if (!b.err.empty())
        return b.err;
    TableBrain tb;
    const std::vector<BrainSheet> none;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        const std::string e =
            brainRow(tb, *rows[r], true, sh.data + static_cast<std::uint32_t>(r) * 80u, any != nullptr ? 2 : 1, none);
        if (!e.empty())
            return e;
    }
    BrainBuilder::ref(sh, 0, at);
    cell = at;
    return "";
}

// ------------------------------------------------ the dispatch (ops "sh_*")

// A line's or hint's words: c.str holds the six languages (en fr de it es ja) split by \x1f; a seventh field, when
// there is one, is the line's voice file.
inline void splitWords(const std::string& s, std::string out[kShrineLangs], std::string* rest = nullptr) {
    std::size_t at = 0;
    for (int k = 0; k < kShrineLangs; ++k) {
        const std::size_t e = s.find('\x1f', at);
        out[k] = s.substr(at, e == std::string::npos ? std::string::npos : e - at);
        at = e == std::string::npos ? s.size() : e + 1;
    }
    if (rest != nullptr)
        *rest = at < s.size() ? s.substr(at) : std::string();
}

inline HintSet* hintSetOf(int handle) {
    for (HintSet& set : shrineMod().sets)
        if (set.handle == handle)
            return &set;
    return nullptr;
}

inline bool shrineOp(ColossusCall& c) {
    ShrineMod& m = shrineMod();
    const std::string& op = c.op;
    if (op == "sh_lines") {  // num 0: voice mode; str: voice name
        if (m.sceneOn) {
            c.err = "a shrine scene with the mod's lines is playing";
            return false;
        }
        m.lines.clear();
        m.voiceMode = static_cast<int>(num(c, 0));
        m.voiceName = c.str;
        m.armed = true;
        return true;
    }
    if (op == "sh_line") {  // nums: start, time, fade in, fade out
        if (m.lines.size() >= static_cast<std::size_t>(kShrineMaxLines)) {
            c.err = "at most " + std::to_string(kShrineMaxLines) + " lines";
            return false;
        }
        ShrineLine l;
        splitWords(c.str, l.text, &l.voice);
        if (!l.voice.empty()) {
            std::string err;
            if (!shrineLoadVoice(l.voice, err)) {
                c.err = "line " + std::to_string(m.lines.size() + 1) + "'s voice: " + err;
                return false;
            }
        }
        l.start = num(c, 0);
        l.time = num(c, 1, 5.0f);
        l.fadeIn = num(c, 2, 1.0f);
        l.fadeOut = num(c, 3, 1.0f);
        m.lines.push_back(l);
        return true;
    }
    if (op == "sh_lines_clear") {
        m.lines.clear();
        m.armed = false;
        m.camArmed = false;
        return true;
    }
    if (op == "sh_camera") {  // the keys as cs_cam takes them
        if (m.camOn) {
            c.err = "a shrine scene with the mod's camera is playing";
            return false;
        }
        std::vector<CamKey> keys;
        if (!camKeysOf(c, 0, keys))
            return false;
        for (const CamKey& key : keys)
            for (const CamPoint* p : {&key.at, &key.look})
                if (p->kind == CamPoint::Node || p->kind == CamPoint::Local || p->kind == CamPoint::GameCamera) {
                    c.err = "a shrine scene's camera stands and looks at world points or the player (the colossi are "
                            "gone by then)";
                    return false;
                }
        m.camKeys = std::move(keys);
        m.camEase = static_cast<int>(num(c, 0, 3.0f));
        m.camArmed = true;
        return true;
    }
    if (op == "sh_hints") {  // handle; str: the set's name; num 0: hints (0: the set removed); num 1: sequence
        for (std::size_t i = 0; i < m.sets.size(); ++i)
            if (m.sets[i].handle == c.handle) {
                if (m.sets[i].condMem != 0)
                    m.freeCond.push_back(m.sets[i].condMem);
                m.sets.erase(m.sets.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        if (static_cast<int>(num(c, 0)) == 0)
            return true;
        if (slotOf(c.handle) == nullptr) {
            c.err = "no colossus " + std::to_string(c.handle);
            return false;
        }
        HintSet set;
        set.handle = c.handle;
        set.name = c.str;
        set.sequence = num(c, 1) != 0.0f;
        m.sets.push_back(set);
        return true;
    }
    if (op == "sh_hint") {  // handle; nums: after, every, tries, time, times
        if (HintSet* set = hintSetOf(c.handle)) {
            ShrineHint h;
            splitWords(c.str, h.text);
            h.after = num(c, 0, 60.0f);
            h.every = num(c, 1, 0.0f);
            h.tries = static_cast<int>(num(c, 2, 1.0f));
            h.time = num(c, 3, 6.0f);
            h.times = static_cast<int>(num(c, 4, 1.0f));
            h.nextAt = h.after;
            set->hints.push_back(h);
            return true;
        }
        c.err = "no hints set for colossus " + std::to_string(c.handle);
        return false;
    }
    if (op == "sh_hint_cond") {  // handle; num 0: the hint (0-based); str: {enable =, show =, clear =} in wire form
        HintSet* set = hintSetOf(c.handle);
        const int i = static_cast<int>(num(c, 0, -1.0f));
        if (set == nullptr || i < 0 || i >= static_cast<int>(set->hints.size())) {
            c.err = "no hint " + std::to_string(i + 1) + " for colossus " + std::to_string(c.handle);
            return false;
        }
        BNode root;
        std::size_t at = 0;
        std::string err;
        if (!bparse(c.str, at, root, err, 0) || root.kind != BNode::Tab) {
            c.err = "the conditions: " + (err.empty() ? std::string("not a table") : err);
            return false;
        }
        static const char* const kNames[kHintConds] = {"enable", "show", "clear"};
        for (int j = 0; j < kHintConds; ++j) {
            const BNode* l = root.get(kNames[j]);
            if (l == nullptr || l->kind != BNode::Tab)
                continue;
            const std::string e = hintCondList(*set, i, j, *l, set->hints[static_cast<std::size_t>(i)].cond[j]);
            if (!e.empty()) {
                c.err = std::string(kNames[j]) + ": " + e;
                return false;
            }
        }
        // The distances and mode times these read are the script data work's, which updateScriptDataSystem fills
        // each frame: only a table brain runs it.
        const Slot* const s = slotOf(c.handle);
        if (s != nullptr && !s->brain)
            std::fprintf(stderr,
                         "[shrine] hints %s: colossus %d has no table brain yet: conditions on its script data "
                         "(distances, mode times) read what that work holds, 0 until a brain runs\n",
                         set->name.c_str(), c.handle);
        return true;
    }
    if (op == "sh_tries") {  // str: name; num 0 >= 0: set
        int& t = shrineTries(c.str);
        if (!c.num.empty() && num(c, 0) >= 0.0f)
            t = static_cast<int>(num(c, 0));
        c.out.push_back(t);
        return true;
    }
    if (op == "sh_state") {
        c.out.push_back(m.armed ? 1 : 0);
        c.out.push_back(m.sceneOn ? 1 : 0);
        c.out.push_back(m.spawned);
        c.out.push_back(m.hintBusy ? 1 : 0);
        c.out.push_back(m.camOn ? 1 : 0);
        return true;
    }
    c.err = "no operation named " + op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore
