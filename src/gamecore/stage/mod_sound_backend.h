#pragma once
// Mods: music and ambient sound, the game side of an ambient look's `music`,
// `fight_music` and `sound` and of the Lua `music` table; in main.cpp's unity build, after
// mod_ambient_backend.h (whose layer choice drives it). No ported body changes.
//
// The game plays its music and ambience through three stream channels (bgmChannels), each started from a 0x50-byte
// AdpcmOrient record by bgmStandbyWithPriority and run by processAnimControlEntities (standby, fade in at the
// record's step, the end test, the fade out). Three tickers fill them: a colossus stage's kind-1 package
// (bgmPackageTickProc: its first list at priority 4, the colossus's voices; its second at priority 3, the fight's
// music, each by its conditions), each square's kind-2 package
// (envBgmAttributeDispatch, priority 1: one ambient stream at a time, picked at random among the records of the
// player's square that match its ground and reverb) and the event packages (soundScriptTickProc, priority 8). A mod's
// track is a record of the host's own in game memory, its voice the named AdpcmSeq record, started and stopped through
// the same calls; a mod's ambient set is a kind-2 package of the host's own, its records copied from the square's
// (mod_sound_tables_backend.h), shown to envBgmAttributeDispatch in place of the game's while the look holds.
//
// A mod's own track ("<mod id>:<track>", a WAV, OGG or MP3 in its music/ folder) is encoded on first use
// (kernel/sound/mod_music_encode_backend.h) into a disc stream held by the host. Its AdpcmSeq record, its
// SH_AdpcmFileDEFAULT row (placed in the host's memory at an index of that sheet: dataAdrs + index * 20) and its
// 'EXST' header live in the host's memory, so the game opens, streams, loops, fades and stops it as a disc track; the
// one difference is where its sectors come from: sheetFsLoadAdpcmInt's request for that index is served from the
// encoded stream instead of the disc.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../kernel/platform/data_location_backend.h"
#include "../../kernel/platform/mod_ambient_lua_backend.h"
#include "../../kernel/platform/mod_sound_tables_backend.h"
#include "../../kernel/sound/iop/iop_ram_backend.h"
#include "../../kernel/sound/mod_music_encode_backend.h"

namespace gamecore {
namespace mod_sound {

using ::kernel::platform::AmbientCall;
using ::kernel::platform::AmbientLook;
using ::kernel::ps2mem::ps2ptr;
namespace kp = ::kernel::platform;

// bgmPackageTickProc's second list (the fight's music, priority 4 - 1) and envBgmAttributeDispatch's priority. A mod's
// music plays at the fight music's.
constexpr std::int32_t kFightPri = 3, kEnvPri = 1;
// adpcmVolumePitchTick moves a channel's volume (0..100) by its step once a tick, 60 ticks a second.
constexpr float kTicksPerSecond = 60.0f;
constexpr float kDefaultFade = 1.0f;

// The host's memory: two record types, two ambient banks (a package, its sheet and 16 records), eight track cells.
constexpr std::uint32_t kType0 = 0x000, kTypeRec = 0x040, kBanks = 0x080, kBankSize = 0x900, kCells = 0x1280,
                        kCellSize = 0x100, kMemSize = 0x1C00;
constexpr int kBankRecs = 16, kCellCount = 8;
// in a bank: the records' voice slots, the sheet's slot, the sheet header, the package, the records, the voice headers
constexpr std::uint32_t kBSlots = 0x000, kBSheetSlot = 0x040, kBSheet = 0x048, kBPkg = 0x080, kBRecs = 0x100,
                        kBVoices = 0x600;
// in a cell: the voice slot, the voice header, the record
constexpr std::uint32_t kCSlot = 0x00, kCVoice = 0x10, kCRec = 0x40;

enum Mode { kGame = 0, kNone = 1, kTrack = 2, kSet = 3 };

struct Want {
    int mode = kGame;
    std::string name;  // the track, or the set's square
    std::uint32_t seq = 0;
    int set = -1;  // kSoundEnvSets index
    float vol = 1, fadeIn = kDefaultFade, fadeOut = kDefaultFade;
    std::string key() const {
        char b[32];
        std::snprintf(b, sizeof b, "%d/%.3f/", mode, vol);
        return b + name;
    }
};

struct Sound {
    std::uint32_t mem = 0;
    Want lookMusic, play, lookFight, lookSound;
    std::string playOwner;
    // music.ambient: the game's ambient channel at ambLevel of its own volume, moving to ambTarget by ambStep a tick
    float ambLevel = 1.0f, ambTarget = 1.0f, ambStep = 0.0f;
    bool ambApplied = true;  // the stream holds the game's own level
    std::string ambOwner;
    // in force
    Want musicOn, soundOn;
    std::uint32_t musicChan = 0, musicRec = 0, soundChan = 0, soundRec = 0;
    bool musicPending = false, soundPending = false;
    int bank = 0;
    bool swapped = false;
    std::uint32_t savedSlots[4] = {0, 0, 0, 0};
    bool hooked = false;
    int tick = 0;
    int nextCell = 0;
    std::unordered_map<std::uint32_t, std::string> names;
};
inline Sound& snd() {
    static Sound s;
    return s;
}
inline bool diag() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_SOUND");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}
inline void wr(std::uint32_t a, std::uint32_t v) {
    *ps2ptr<std::uint32_t>(a) = v;
}
inline void wrf(std::uint32_t a, float v) {
    *ps2ptr<float>(a) = v;
}
// A fade over `seconds` between silence and `vol` (0..1, the track's level) as the per-tick volume step the channel
// tick takes; 0 seconds: at once.
inline float stepOf(float seconds, float vol = 1.0f) {
    return seconds > 0 ? 100.0f * std::clamp(vol, 0.01f, 1.0f) / std::max(1.0f, seconds * kTicksPerSecond) : 100.0f;
}
inline bool ours(std::uint32_t a) {
    const Sound& s = snd();
    return s.mem != 0 && a >= s.mem && a < s.mem + kMemSize;
}

// ------------------------------------------------ names

inline std::string lower(const std::string& s) {
    std::string o;
    for (char ch : s)
        o += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return o;
}
// ------------------------------------------------ mod tracks

namespace mm = ::kernel::modmusic;

// A loaded mod track: its stream and, once it first plays, its records in the host's track memory.
struct ModTrack {
    std::string name;  // "<id>:<track>"
    std::filesystem::path path;
    std::uint32_t gen = 0;
    std::filesystem::file_time_type mtime{};
    std::shared_ptr<const mm::Stream> stream;
    int slot = -1;
};
// One slot of the track memory: the AdpcmSeq record, its name, the 'EXST' header, the AdpcmFile row.
constexpr std::uint32_t kTrackSlot = 0x140, kTSeq = 0x00, kTName = 0x40, kTHeader = 0x80, kTRow = 0x100;
constexpr int kTrackSlots = 32;
struct TrackSlot {
    std::string name;
    std::shared_ptr<const mm::Stream> stream;
    std::uint32_t seq = 0, row = 0, index = 0;
};
struct Tracks {
    std::mutex mu;  // the slots, read by the sheet servicer's reads
    std::uint32_t mem = 0;
    TrackSlot slots[kTrackSlots];
    int used = 0;
    std::map<std::string, ModTrack> byName;
    bool readHooked = false;
};
inline Tracks& tracks() {
    static Tracks t;
    return t;
}
inline bool isModName(const std::string& name) {
    return name.find(':') != std::string::npos;
}

// The converted streams kept in the host's cache (the data folder's cache/mod_music, never a mod's own folder), named
// by the source file's bytes, the loop asked for and the encoder's form (kTrackCacheForm: raise it when
// mod_music_encode_backend.h's output changes), so a later start reads the stream back instead of converting it.
inline constexpr std::uint32_t kTrackCacheForm = 1;
inline constexpr char kTrackCacheMagic[8] = {'A', 'O', 'M', 'T', 'R', 'K', '1', '\0'};
inline std::uint64_t fnv1a(const void* p, std::size_t n, std::uint64_t h = 0xcbf29ce484222325ull) {
    const auto* b = static_cast<const std::uint8_t*>(p);
    for (std::size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 0x100000001b3ull;
    return h;
}
inline std::filesystem::path trackCachePath(const std::filesystem::path& src, const mm::LoopRequest& req) {
    std::ifstream in(src, std::ios::binary);
    if (!in)
        return {};
    std::uint64_t h = fnv1a(&kTrackCacheForm, sizeof kTrackCacheForm);
    std::vector<char> buf(1 << 16);
    while (in) {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        h = fnv1a(buf.data(), static_cast<std::size_t>(in.gcount()), h);
    }
    const double loopKey[3] = {req.set ? 1.0 : 0.0, req.set ? req.start : 0.0, req.set ? req.end : 0.0};
    h = fnv1a(loopKey, sizeof loopKey, h);
    h = fnv1a(&req.loop, sizeof req.loop, h);
    char name[40];
    std::snprintf(name, sizeof name, "%016llx.trk", static_cast<unsigned long long>(h));
    return ::kernel::platform::dataRoot() / "cache" / "mod_music" / name;
}
inline bool readTrackCache(const std::filesystem::path& p, mm::Stream& st) {
    std::ifstream in(p, std::ios::binary);
    char magic[8] = {};
    std::int32_t ints[4] = {};
    double dbl[4] = {};
    std::uint32_t n[3] = {};
    if (!in.read(magic, 8) || std::memcmp(magic, kTrackCacheMagic, 8) != 0 ||
        !in.read(reinterpret_cast<char*>(ints), sizeof ints) || !in.read(reinterpret_cast<char*>(dbl), sizeof dbl) ||
        !in.read(reinterpret_cast<char*>(n), sizeof n) || n[0] > 4096 || n[1] > 4096 ||
        n[2] != static_cast<std::uint32_t>(ints[0]) * 2048u)
        return false;
    st.sectors = ints[0];
    st.loopSector = ints[1];
    st.loop = ints[2] != 0;
    st.rate = ints[3];
    st.seconds = dbl[0];
    st.loopStart = dbl[1];
    st.loopEnd = dbl[2];
    st.snrDb = dbl[3];
    st.from.assign(n[0], '\0');
    st.header.resize(n[1]);
    st.data.resize(n[2]);
    return static_cast<bool>(in.read(st.from.data(), n[0])) &&
           static_cast<bool>(in.read(reinterpret_cast<char*>(st.header.data()), n[1])) &&
           static_cast<bool>(in.read(reinterpret_cast<char*>(st.data.data()), n[2]));
}
inline void writeTrackCache(const std::filesystem::path& p, const mm::Stream& st) {
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    std::filesystem::path tmp = p;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        const std::int32_t ints[4] = {st.sectors, st.loopSector, st.loop ? 1 : 0, st.rate};
        const double dbl[4] = {st.seconds, st.loopStart, st.loopEnd, st.snrDb};
        const std::uint32_t n[3] = {static_cast<std::uint32_t>(st.from.size()),
                                    static_cast<std::uint32_t>(st.header.size()),
                                    static_cast<std::uint32_t>(st.data.size())};
        out.write(kTrackCacheMagic, 8);
        out.write(reinterpret_cast<const char*>(ints), sizeof ints);
        out.write(reinterpret_cast<const char*>(dbl), sizeof dbl);
        out.write(reinterpret_cast<const char*>(n), sizeof n);
        out.write(st.from.data(), static_cast<std::streamsize>(st.from.size()));
        out.write(reinterpret_cast<const char*>(st.header.data()), static_cast<std::streamsize>(st.header.size()));
        out.write(reinterpret_cast<const char*>(st.data.data()), static_cast<std::streamsize>(st.data.size()));
        if (!out)
            return;
    }
    std::filesystem::rename(tmp, p, ec);
    if (ec)
        std::filesystem::remove(tmp, ec);
}

// The track, converted from its file on first use and again when the file or its music.define loop changes (read
// back from the cache when it was converted before); nullptr with err.
inline ModTrack* loadModTrack(const std::string& name, std::string& err) {
    kp::ModMusicFile f;
    if (!kp::modMusicFile(name, f, err))
        return nullptr;
    Tracks& t = tracks();
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(f.path, ec);
    auto it = t.byName.find(name);
    if (it != t.byName.end() && it->second.path == f.path && it->second.gen == f.gen && it->second.mtime == mtime)
        return &it->second;
    mm::LoopRequest req;
    req.set = f.loopSet;
    req.loop = f.loop;
    req.start = f.loopStart;
    req.end = f.loopEnd;
    auto st = std::make_shared<mm::Stream>();
    const auto t0 = std::chrono::steady_clock::now();
    const std::filesystem::path cache = trackCachePath(f.path, req);
    const bool cached = !cache.empty() && readTrackCache(cache, *st);
    if (!cached) {
        *st = mm::Stream{};
        if (!mm::encode(f.path, req, *st, err)) {
            err = "\"" + name + "\": " + err;
            return nullptr;
        }
        if (!cache.empty())
            writeTrackCache(cache, *st);
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::fprintf(stderr,
                 "[sound] mod track %s: %s, %.3f s; %s %.3f s to %.3f s; %d sectors at %d Hz, loop sector %d; "
                 "ADPCM SNR %.1f dB; %s in %.0f ms; stream FNV-1a %016llx (%s)\n",
                 name.c_str(), st->from.c_str(), st->seconds, st->loop ? "loop" : "no loop", st->loopStart, st->loopEnd,
                 st->sectors, st->rate, st->loopSector, st->snrDb, cached ? "read from the cache" : "converted", ms,
                 static_cast<unsigned long long>(
                     fnv1a(st->data.data(), st->data.size(), fnv1a(st->header.data(), st->header.size()))),
                 reinterpret_cast<const char*>(cache.filename().u8string().c_str()));
    ModTrack& m = t.byName[name];
    m.name = name;
    m.path = f.path;
    m.gen = f.gen;
    m.mtime = mtime;
    m.stream = std::move(st);
    m.slot = -1;  // new records on its next start: a channel may still play the old ones
    return &m;
}

// The AdpcmFile row's place: dataAdrs + index * 20 must reach it, so (row - dataAdrs) is a multiple of 20.
inline std::uint32_t adpcmFileSheet() {
    std::uint32_t sh = 0;
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SH_AdpcmFileDEFAULT"), sh);
    return sh == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ? 0u : sh;
}

// The track's AdpcmSeq record, its slot written on first use; 0 when there is no game memory or no slot left.
inline std::uint32_t modTrackSeq(ModTrack& m) {
    Tracks& t = tracks();
    const std::uint32_t sheet = adpcmFileSheet();
    if (sheet == 0)
        return 0;
    const std::uint32_t data = ps2ptr<::kernel::SheetHeader>(sheet)->dataAdrs;
    std::lock_guard<std::mutex> lock(t.mu);
    if (m.slot >= 0 && t.slots[m.slot].stream == m.stream) {
        const TrackSlot& s = t.slots[m.slot];
        if (data + s.index * 20u == s.row)
            return s.seq;
    }
    if (t.mem == 0) {
        t.mem = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(kTrackSlot * kTrackSlots, 0x40));
        if (t.mem == 0)
            return 0;
        std::memset(ps2ptr<std::uint8_t>(t.mem), 0, kTrackSlot * kTrackSlots);
    }
    // a slot no channel plays: none of the three stream channels reads its row
    int pick = -1;
    for (int k = 0; k < kTrackSlots && pick < 0; ++k) {
        const int i = (t.used + k) % kTrackSlots;
        bool busy = false;
        for (int c = 0; c < 3; ++c) {
            const ::manager::AdpcmChannel& a = ::adpcmChannels()[c];
            busy = busy || (a.inUse != 0 && t.slots[i].row != 0 && a.adpcmFile == t.slots[i].row);
        }
        if (!busy)
            pick = i;
    }
    if (pick < 0)
        return 0;
    t.used = (pick + 1) % kTrackSlots;
    const std::uint32_t base = t.mem + static_cast<std::uint32_t>(pick) * kTrackSlot;
    std::memset(ps2ptr<std::uint8_t>(base), 0, kTrackSlot);
    std::uint32_t row = base + kTRow;
    while ((row - data) % 20u != 0)
        row += 4;
    const mm::Stream& st = *m.stream;
    std::memcpy(ps2ptr<std::uint8_t>(base + kTHeader), st.header.data(), st.header.size());
    wr(row + 0x10, base + kTHeader);  // AdpcmFile::header
    const std::size_t n = std::min<std::size_t>(m.name.size(), 0x3F);
    std::memcpy(ps2ptr<char>(base + kTName), m.name.data(), n);
    TrackSlot& s = t.slots[pick];
    s.name = m.name;
    s.stream = m.stream;
    s.row = row;
    s.index = (row - data) / 20u;
    s.seq = base + kTSeq;
    wr(s.seq + 0x0, base + kTName);  // the disc's records point at their name here
    wr(s.seq + 0x8, s.index);        // _adpcmOpenReq: the row of SH_AdpcmFileDEFAULT
    m.slot = pick;
    return s.seq;
}

inline const TrackSlot* slotOfSeq(std::uint32_t seq) {
    Tracks& t = tracks();
    if (t.mem == 0 || seq < t.mem || seq >= t.mem + kTrackSlot * kTrackSlots)
        return nullptr;
    const TrackSlot& s = t.slots[(seq - t.mem) / kTrackSlot];
    return s.seq == seq ? &s : nullptr;
}

// sheetFsLoadAdpcmInt (pre): a read of a mod track's row is served from its stream (past its end: its loop's start
// again, or silence when it does not loop); the disc's rows go on to the disc.
inline bool hookAdpcmRead(::kernel::platform::modhook::Frame& f) {
    Tracks& t = tracks();
    const std::uint32_t index = static_cast<std::uint32_t>(f.args[1].i);
    std::shared_ptr<const mm::Stream> st;
    {
        std::lock_guard<std::mutex> lock(t.mu);
        for (const TrackSlot& s : t.slots)
            if (s.stream && s.index == index && s.row != 0) {
                st = s.stream;
                break;
            }
    }
    if (!st)
        return false;
    const std::int32_t sector = static_cast<std::int32_t>(f.args[2].i);
    const std::int32_t count = static_cast<std::int32_t>(f.args[3].i);
    std::uint32_t dst = static_cast<std::uint32_t>(f.args[4].i);
    static const std::uint8_t kSilence[mm::kSector] = {};
    const std::int32_t body = st->sectors - st->loopSector;
    for (std::int32_t k = 0; k < count; ++k, dst += mm::kSector) {
        std::int32_t at = sector + k;
        // adpcmGetNextReadChunk reads a whole request from the file even where it runs past the end, and only then
        // goes on at loopStart + the overrun: past the end, a looped file holds its loop's start again
        if (at >= st->sectors && st->loop && body > 0)
            at = st->loopSector + (at - st->sectors) % body;
        const std::uint8_t* src =
            at >= 0 && at < st->sectors ? st->data.data() + static_cast<std::size_t>(at) * mm::kSector : kSilence;
        ::kernel::iop::iopWrite(dst, src, mm::kSector);
    }
    return true;
}

// The AdpcmSeq record of a stream, 0 when it is not resident now.
inline std::uint32_t seqRecord(const char* name) {
    if (isModName(name)) {
        std::string err;
        ModTrack* const m = loadModTrack(name, err);
        if (m == nullptr) {
            std::fprintf(stderr, "[sound] %s\n", err.c_str());
            return 0;
        }
        return modTrackSeq(*m);
    }
    const std::string sym = std::string("AdpcmSeq_") + name;
    std::uint32_t cellAddr = 0;
    if (!::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(sym.c_str()), cellAddr) || cellAddr == 0)
        return 0;
    return rd(cellAddr);
}
// The disc's spelling of a stream's name (any case), or nullptr.
inline const char* trackNamed(const std::string& name) {
    const std::string l = lower(name);
    for (const kp::SoundSeqName& q : kp::kSoundSeqNames)
        if (lower(q.name) == l)
            return q.name;
    return nullptr;
}
inline std::string seqName(std::uint32_t rec) {
    if (rec == 0)
        return "";
    if (const TrackSlot* t = slotOfSeq(rec))
        return t->name;
    Sound& s = snd();
    auto it = s.names.find(rec);
    if (it != s.names.end())
        return it->second;
    s.names.clear();
    for (const kp::SoundSeqName& q : kp::kSoundSeqNames)
        if (const std::uint32_t r = seqRecord(q.name))
            s.names[r] = q.name;
    it = s.names.find(rec);
    if (it != s.names.end())
        return it->second;
    char b[24];
    std::snprintf(b, sizeof b, "0x%08x", rec);
    return b;
}
inline const kp::SoundFightList* fightOf(const std::string& colossus) {
    const std::string l = lower(colossus);
    for (const kp::SoundFightList& f : kp::kSoundFights)
        if (l == f.colossus)
            return &f;
    return nullptr;
}
// A fight's own music: its list's first track that is not a death jingle.
inline const char* fightTrack(const kp::SoundFightList& f) {
    for (const char* t : f.tracks)
        if (t != nullptr && std::strstr(t, "DEATH") == nullptr)
            return t;
    return nullptr;
}
inline int envSetOfArea(int area) {
    for (int i = 0; i < static_cast<int>(sizeof kp::kSoundEnvSets / sizeof kp::kSoundEnvSets[0]); ++i)
        if (kp::kSoundEnvSets[i].area == area)
            return i;
    return -1;
}
inline char* squareOf(int area, char out[8]) {
    if (area >= 0 && area < 100)
        std::snprintf(out, 8, "%c%d", 'A' + area % 10, area / 10);
    else
        std::snprintf(out, 8, "--");
    return out;
}

// `music` / `fight_music` (a track, or a colossus's name for its fight's music) into w; false with err.
inline bool resolveMusic(const std::string& name, Want& w, std::string& err, const char* field) {
    if (name.empty()) {
        w.mode = kNone;
        return true;
    }
    if (isModName(name)) {
        if (loadModTrack(name, err) == nullptr) {
            err = std::string("'") + field + "': " + err;
            return false;
        }
        w.mode = kTrack;
        w.name = name;
        return true;
    }
    const char* t = trackNamed(name);
    if (t == nullptr)
        if (const kp::SoundFightList* f = fightOf(name))
            t = fightTrack(*f);
    if (t == nullptr) {
        err = std::string("'") + field + "': no track is named \"" + name +
              "\" (music.tracks() lists them; a colossus's name means its fight's music)";
        return false;
    }
    w.mode = kTrack;
    w.name = t;
    return true;
}
// `sound`: a game area's set (a square, an area number, a colossus's name, "shrine", "here") or one stream.
inline bool resolveSound(const std::string& name, Want& w, std::string& err) {
    if (name.empty()) {
        w.mode = kNone;
        return true;
    }
    if (isModName(name)) {
        if (loadModTrack(name, err) == nullptr) {
            err = "'sound': " + err;
            return false;
        }
        w.mode = kTrack;
        w.name = name;
        return true;
    }
    if (const char* t = trackNamed(name)) {
        w.mode = kTrack;
        w.name = t;
        return true;
    }
    std::string e;
    int area = ::gamecore::mod_ambient::areaOfName(name, e);
    if (area == -2)
        area = ::gamecore::mod_ambient::currentArea();
    const int set = area >= 0 ? envSetOfArea(area) : -1;
    if (set < 0) {
        err = area >= 0 ? "'sound': area " + std::to_string(area) + " has no ambient set (the 49 squares A4..H8 do)"
                        : "'sound': \"" + name +
                              "\" is neither a stream (music.tracks()) nor a game area's set (a square such as \"F4\", "
                              "an area number, a colossus's name or \"here\")";
        return false;
    }
    w.mode = kSet;
    w.set = set;
    w.name = kp::kSoundEnvSets[set].square;
    return true;
}

// ------------------------------------------------ the host's records

inline bool ensureMem() {
    Sound& s = snd();
    if (s.mem != 0)
        return true;
    s.mem = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(kMemSize, 0x40));
    if (s.mem == 0)
        return false;
    std::memset(ps2ptr<std::uint8_t>(s.mem), 0, kMemSize);
    // a type whose stride is 0 (a one-record voice sheet) and one whose stride is an orient record
    wr(s.mem + kTypeRec + offsetof(::kernel::SheetType, recordSize), sizeof(::gamecore::AdpcmOrient));
    return true;
}
// A one-record sheet holding seq, as a record's ref00 resolves it: base + index * 0 = seq.
inline void writeVoice(std::uint32_t header, std::uint32_t seq) {
    std::memset(ps2ptr<std::uint8_t>(header), 0, sizeof(::kernel::SheetHeader));
    ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(header);
    h->type.addr = snd().mem + kType0;
    h->count = 1;
    h->dataAdrs = seq;
}
// An orient record whose ref00 reaches `seq` through `slot` (before it) and `voice`.
inline void writeRecord(std::uint32_t rec, std::uint32_t slot, std::uint32_t voice, std::uint32_t seq, float volRate,
                        float fadeTime) {
    writeVoice(voice, seq);
    wr(slot, voice);
    std::memset(ps2ptr<std::uint8_t>(rec), 0, sizeof(::gamecore::AdpcmOrient));
    wr(rec + offsetof(::gamecore::AdpcmOrient, ref00), (rec - slot) & ::kernel::ps2mem::kBackRefOffsetMask);
    ::gamecore::AdpcmOrient* const o = ps2ptr<::gamecore::AdpcmOrient>(rec);
    o->volRate = volRate;
    o->fadeTime = fadeTime;
}
inline bool chanLive(std::uint32_t chan, std::uint32_t rec) {
    return chan != 0 && rec != 0 && ps2ptr<::gamecore::BgmChannel>(chan)->attr == rec &&
           ps2ptr<::gamecore::BgmChannel>(chan)->state != ::gamecore::kBgmChannelFree;
}
// A cell no live channel plays.
inline std::uint32_t freeCell() {
    Sound& s = snd();
    for (int k = 0; k < kCellCount; ++k) {
        const int i = (s.nextCell + k) % kCellCount;
        const std::uint32_t rec = s.mem + kCells + static_cast<std::uint32_t>(i) * kCellSize + kCRec;
        bool used = false;
        for (int c = 0; c < 3; ++c)
            used = used || (::bgmChannels()[c].state != ::gamecore::kBgmChannelFree && ::bgmChannels()[c].attr == rec);
        if (!used) {
            s.nextCell = (i + 1) % kCellCount;
            return s.mem + kCells + static_cast<std::uint32_t>(i) * kCellSize;
        }
    }
    return 0;
}

// The game's stop of a channel (its records' retry bits and owner cleared, state 5, its callback), the fade-out step
// given (< 0: the one its record set at standby).
inline void stopChan(std::uint32_t chan, float step) {
    ::gamecore::BgmChannel* const c = ps2ptr<::gamecore::BgmChannel>(chan);
    if (c->state == ::gamecore::kBgmChannelFree)
        return;
    if (step >= 0)
        c->fadeTime = step;
    if (static_cast<std::uint32_t>(c->state - ::gamecore::kBgmChannelStop) >= 2u) {
        ps2ptr<::gamecore::AdpcmOrient>(c->attr)->retryFlags &= ~3u;
        c->state = ::gamecore::kBgmChannelStop;
        ps2ptr<::gamecore::AdpcmOrient>(c->attr)->channel = 0;
    }
    if (c->callback != 0)
        aomcc_bgm_execSlotHook(c->callback, static_cast<std::int32_t>(chan));
}

// A track in a free cell on a new channel at `pri`; the channel, or 0 while none can start (the game's scripts own the
// channels, or none is free nor lower).
inline std::uint32_t startTrack(const Want& w, std::int32_t pri, std::uint32_t& recOut) {
    const std::uint32_t seq = seqRecord(w.name.c_str());
    const std::uint32_t cell = seq != 0 ? freeCell() : 0;
    if (cell == 0)
        return 0;
    const std::uint32_t rec = cell + kCRec;
    writeRecord(rec, cell + kCSlot, cell + kCVoice, seq, stepOf(w.fadeIn, w.vol), stepOf(w.fadeOut, w.vol));
    const std::int32_t chan =
        ::gamecore::bgmStandbyWithPriority(static_cast<std::int32_t>(rec), pri, 0, 0, 0, 0, 100.0f * w.vol);
    if (chan == 0)
        return 0;
    recOut = rec;
    return static_cast<std::uint32_t>(chan);
}

// A square's ambient set as a kind-2 package of the bank's own: its records as the disc holds them, each stream's voice
// the resident AdpcmSeq record, the volumes scaled by `vol`.
inline std::uint32_t buildSet(int set, float vol) {
    Sound& s = snd();
    s.bank ^= 1;
    const std::uint32_t b = s.mem + kBanks + static_cast<std::uint32_t>(s.bank) * kBankSize;
    const kp::SoundEnvSet& e = kp::kSoundEnvSets[set];
    const int n = std::min(e.count, kBankRecs);
    for (int i = 0; i < n; ++i) {
        const kp::SoundEnvRecord& r = kp::kSoundEnvRecords[e.first + i];
        const std::uint32_t rec = b + kBRecs + static_cast<std::uint32_t>(i) * sizeof(::gamecore::AdpcmOrient);
        writeRecord(rec, b + kBSlots + 4u * static_cast<std::uint32_t>(i),
                    b + kBVoices + 0x30u * static_cast<std::uint32_t>(i), seqRecord(r.seq), r.volRate, r.fadeTime);
        ::gamecore::AdpcmOrient* const o = ps2ptr<::gamecore::AdpcmOrient>(rec);
        o->startDelay = r.startDelay;
        o->endType = r.endType;
        o->endFadeTime = r.endValue;
        std::uint8_t* const f = ps2ptr<std::uint8_t>(rec + offsetof(::gamecore::AdpcmOrient, retryFlags));
        f[0] = static_cast<std::uint8_t>(r.flags & ~3u);
        for (int k = 0; k < 4; ++k)
            f[1 + k] = static_cast<std::uint8_t>(std::lround(r.vol[k] * vol));
    }
    std::memset(ps2ptr<std::uint8_t>(b + kBSheet), 0, sizeof(::kernel::SheetHeader));
    ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(b + kBSheet);
    h->type.addr = s.mem + kTypeRec;
    h->count = static_cast<std::uint32_t>(n);
    h->dataAdrs = b + kBRecs;
    wr(b + kBSheetSlot, b + kBSheet);
    ::gamecore::AdpcmPackage* const p = ps2ptr<::gamecore::AdpcmPackage>(b + kBPkg);
    std::memset(ps2ptr<std::uint8_t>(b + kBPkg), 0, sizeof(::gamecore::AdpcmPackage));
    p->kind = 2;
    wr(b + kBPkg + offsetof(::gamecore::AdpcmPackage, orients),
       (b + kBPkg + offsetof(::gamecore::AdpcmPackage, orients) - (b + kBSheetSlot)) &
           ::kernel::ps2mem::kBackRefOffsetMask);
    p->area = -1;
    return b + kBPkg;
}

// ------------------------------------------------ the game's state

// A packed record reference as the game resolves it (bgmStandbyWithPriority's voice, envBgmAttributeDispatch's list).
// A channel's record can name a sheet whose stage has gone (music.get read one at 0xFC000073 with every mod enabled at
// the title): a reference that does not lead to a mapped sheet and type reads as none.
inline std::uint32_t resolveRef(std::uint32_t ref, std::uint32_t* count = nullptr) {
    if (!::kernel::ps2mem::isMapped(ref, 4))
        return 0;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base =
        tag.back() != 0 && ::kernel::ps2mem::isMapped(ref - tag.back(), 4) ? rd(ref - tag.back()) : 0u;
    if (base == 0 || base == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ||
        !::kernel::ps2mem::isMapped(base, sizeof(::kernel::SheetHeader)) ||
        !::kernel::ps2mem::isMapped(ps2ptr<::kernel::SheetHeader>(base)->type.addr, sizeof(::kernel::SheetType)))
        return 0;
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(base);
    if (count != nullptr)
        *count = h->count;
    return h->dataAdrs + tag.index() * h->type->recordSize;
}
inline std::string recordTrack(std::uint32_t rec) {
    return rec != 0 ? seqName(resolveRef(rec + offsetof(::gamecore::AdpcmOrient, ref00))) : std::string();
}
inline std::uint32_t addrOfChan(int i) {
    return cell::gamecore::bgmChannels + static_cast<std::uint32_t>(i) * sizeof(::gamecore::BgmChannel);
}
inline bool isGameFight(const ::gamecore::BgmChannel& c) {
    return c.state != ::gamecore::kBgmChannelFree && c.pri == kFightPri && !ours(c.attr);
}

inline void stopGameFight(float step) {
    for (int i = 0; i < 3; ++i) {
        const ::gamecore::BgmChannel& c = ::bgmChannels()[i];
        if (isGameFight(c)) {
            std::fprintf(stderr, "[sound] the game's fight music %s held back\n", recordTrack(c.attr).c_str());
            stopChan(addrOfChan(i), step);
        }
    }
}

// ------------------------------------------------ each pass of the BGM tick

inline const Want& wantMusic() {
    const Sound& s = snd();
    return s.play.mode != kGame ? s.play : s.lookMusic;
}
inline bool fightHeld() {
    return wantMusic().mode != kGame;
}

inline void reconcileMusic() {
    Sound& s = snd();
    const Want& m = wantMusic();
    if (m.key() != s.musicOn.key()) {
        const float out = m.mode == kGame ? s.musicOn.fadeOut : m.fadeOut;
        if (chanLive(s.musicChan, s.musicRec))
            stopChan(s.musicChan, stepOf(out, s.musicOn.vol));
        s.musicChan = s.musicRec = 0;
        if (m.mode != kGame)
            stopGameFight(stepOf(m.fadeOut));
        std::fprintf(stderr, "[sound] music: %s -> %s (fade %.2f s)\n",
                     s.musicOn.mode == kGame   ? "the game's"
                     : s.musicOn.mode == kNone ? "none"
                                               : s.musicOn.name.c_str(),
                     m.mode == kGame   ? "the game's"
                     : m.mode == kNone ? "none"
                                       : m.name.c_str(),
                     m.mode == kTrack ? m.fadeIn : out);
        s.musicOn = m;
        s.musicPending = m.mode == kTrack;
    }
    if (s.musicPending) {
        std::uint32_t rec = 0;
        if (const std::uint32_t chan = startTrack(s.musicOn, kFightPri, rec)) {
            s.musicChan = chan;
            s.musicRec = rec;
            s.musicPending = false;
            std::fprintf(stderr, "[sound] music: %s on a channel (priority %d, volume %.0f)\n", s.musicOn.name.c_str(),
                         kFightPri, 100.0f * s.musicOn.vol);
        }
    } else if (s.musicOn.mode == kTrack && !chanLive(s.musicChan, s.musicRec)) {
        // taken by a higher priority (the game's scripts): start it again once a channel is free
        s.musicPending = true;
    }
}

inline void stopEnvChannel(float step) {
    const std::uint32_t env = ::envBgmChannel();
    if (env != 0) {
        std::fprintf(stderr, "[sound] ambient channel %s stopped\n",
                     recordTrack(ps2ptr<::gamecore::BgmChannel>(env)->attr).c_str());
        stopChan(env, step);
    }
}

inline void reconcileSound() {
    Sound& s = snd();
    const Want& w = s.lookSound;
    if (w.key() != s.soundOn.key()) {
        const float out = w.mode == kGame ? s.soundOn.fadeOut : w.fadeOut;
        if (chanLive(s.soundChan, s.soundRec))
            stopChan(s.soundChan, stepOf(out, s.soundOn.vol));
        s.soundChan = s.soundRec = 0;
        stopEnvChannel(stepOf(out));
        std::fprintf(stderr, "[sound] ambient: %s -> %s (fade %.2f s)\n",
                     s.soundOn.mode == kGame   ? "the game's"
                     : s.soundOn.mode == kNone ? "none"
                                               : s.soundOn.name.c_str(),
                     w.mode == kGame   ? "the game's"
                     : w.mode == kNone ? "none"
                                       : w.name.c_str(),
                     out);
        s.soundOn = w;
        if (w.mode == kSet)
            buildSet(w.set, w.vol);
        s.soundPending = w.mode == kTrack;
    }
    if (s.soundOn.mode != kTrack)
        return;
    // one stream: the ambient's priority, and off while the game masks its ambient (bgmEnvTickProckMask)
    if (::bgmEnvTickMaskFlag() != 0) {
        if (chanLive(s.soundChan, s.soundRec)) {
            stopChan(s.soundChan, stepOf(s.soundOn.fadeOut, s.soundOn.vol));
            s.soundChan = s.soundRec = 0;
            s.soundPending = true;
        }
        return;
    }
    if (!s.soundPending && !chanLive(s.soundChan, s.soundRec))
        s.soundPending = true;
    if (s.soundPending) {
        std::uint32_t rec = 0;
        if (const std::uint32_t chan = startTrack(s.soundOn, kEnvPri, rec)) {
            s.soundChan = chan;
            s.soundRec = rec;
            s.soundPending = false;
            std::fprintf(stderr, "[sound] ambient: %s on a channel (priority %d)\n", s.soundOn.name.c_str(), kEnvPri);
        }
    }
}

inline std::string stateLine();

inline bool hookBgmTick(::kernel::platform::modhook::Frame&) {
    Sound& s = snd();
    ++s.tick;
    if (s.mem != 0) {
        reconcileMusic();
        reconcileSound();
    }
    if (s.ambLevel != s.ambTarget)
        s.ambLevel = s.ambLevel < s.ambTarget ? std::min(s.ambTarget, s.ambLevel + s.ambStep)
                                              : std::max(s.ambTarget, s.ambLevel - s.ambStep);
    if (diag() && s.tick % 60 == 0)
        std::fprintf(stderr, "[sound] t%d %s\n", s.tick, stateLine().c_str());
    return false;
}
inline const ::manager::AdpcmChannel* streamOf(std::uint32_t slotAddr);
// The stream of the game's ambient channel (its ambient ticker's), or nullptr.
inline ::manager::AdpcmChannel* ambientStream() {
    const std::uint32_t env = ::envBgmChannel();
    if (env == 0 || ps2ptr<::gamecore::BgmChannel>(env)->state == ::gamecore::kBgmChannelFree)
        return nullptr;
    return const_cast<::manager::AdpcmChannel*>(streamOf(ps2ptr<::gamecore::BgmChannel>(env)->slot));
}
// music.ambient: after the game's volume tick (adpcmVolumePitchTick, which sends a stream's volume only when it moves),
// the ambient channel's stream is sent again at the level's share of the volume the game gave it, its pause dip and
// pan as the game sends them, every tick while the level is not the game's and once more when it is back.
inline bool hookVolumeTickAfter(::kernel::platform::modhook::Frame&) {
    Sound& s = snd();
    if (s.ambApplied && s.ambLevel == 1.0f)
        return false;
    ::manager::AdpcmChannel* const p = ambientStream();
    if (p == nullptr || p->inUse == 0 || ((p->flags >> 33) & 1u) == 0)
        return false;
    const std::int32_t work = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&p->adpcmWork));
    float level = p->volume * ::adpcmPauseFadeScale() * s.ambLevel;
    const float pan = p->pan;
    if (pan == 0.0f) {
        ::kernel::Sg2ExStAdpcmVolumePercent(work, static_cast<std::int32_t>(level));
    } else {
        level = level * 127.0f;
        float right = level;
        if (0.0f < pan)
            level = level * (1.0f - pan);
        if (pan < 0.0f)
            right = right * (pan + 1.0f);
        ::kernel::Sg2ExStAdpcmTrkVolumeDirect(work, 0, static_cast<std::int32_t>(level),
                                              static_cast<std::int32_t>(right));
        ::kernel::Sg2ExStAdpcmTrkVolumeDirect(work, 1, static_cast<std::int32_t>(level),
                                              static_cast<std::int32_t>(right));
    }
    s.ambApplied = s.ambLevel == 1.0f;
    return false;
}
inline bool hook();
inline bool ambient(const std::string& owner, float level, float fade) {
    if (!hook())
        return false;
    Sound& s = snd();
    s.ambTarget = std::clamp(level, 0.0f, 1.0f);
    const float span = std::fabs(s.ambTarget - s.ambLevel);
    s.ambStep = fade > 0 ? span / std::max(1.0f, fade * kTicksPerSecond) : 1.0f;
    s.ambApplied = false;
    s.ambOwner = s.ambTarget == 1.0f ? std::string() : owner;
    std::fprintf(stderr, "[sound] ambient level %.2f -> %.2f over %.2f s\n", s.ambLevel, s.ambTarget,
                 fade > 0 ? fade : 0.0f);
    return true;
}

// The fight's music list held back while a mod's music holds: both condition passes of priority 3.
inline bool hookConditionLoop(::kernel::platform::modhook::Frame& f) {
    return fightHeld() && f.args[2].i == kFightPri;
}
// fight_music: the fight list's tracks (not its death jingles) swapped as the game stands one by.
inline bool hookStandbyWithPri(::kernel::platform::modhook::Frame& f) {
    const Sound& s = snd();
    if (s.lookFight.mode == kGame || f.args[4].i != kFightPri)
        return false;
    const std::uint32_t voice = static_cast<std::uint32_t>(f.args[0].i);
    const std::string was = seqName(voice);
    if (was.find("DEATH") != std::string::npos)
        return false;
    if (s.lookFight.mode == kNone) {
        f.ret.i = 0;
        return true;
    }
    const std::uint32_t seq = seqRecord(s.lookFight.name.c_str());
    if (seq == 0 || seq == voice)
        return false;
    f.args[0].i = static_cast<long long>(seq);
    f.argsChanged = true;
    std::fprintf(stderr, "[sound] fight music: %s in place of the game's %s\n", s.lookFight.name.c_str(), was.c_str());
    return false;
}
// The ambient ticker: off for "none" and one stream; for a set, shown the host's package alone while it runs.
inline bool hookEnvDispatch(::kernel::platform::modhook::Frame&) {
    Sound& s = snd();
    if (s.soundOn.mode == kNone || s.soundOn.mode == kTrack) {
        if (::envBgmChannel() != 0)
            stopEnvChannel(stepOf(s.soundOn.fadeOut));
        return true;
    }
    if (s.soundOn.mode != kSet || s.mem == 0)
        return false;
    const std::uint32_t pkg = s.mem + kBanks + static_cast<std::uint32_t>(s.bank) * kBankSize + kBPkg;
    std::int32_t area = -1;
    const std::uint32_t player = ::gamecore::mod_colossus::playerObj();
    if (const ::manager::LayoutClass* const lc = ::gamecore::mod_colossus::lcOf(player))
        if (lc->posPtr.addr != 0)
            area = ::gamecore::GetStageAreaNumberByPos(ps2ptr<std::uint8_t>(lc->posPtr.addr));
    ps2ptr<::gamecore::AdpcmPackage>(pkg)->area = area;
    std::uint32_t* const slots = ps2ptr<std::uint32_t>(cell::gamecore::adpcmPackageSlots2);
    for (int i = 0; i < 4; ++i) {
        s.savedSlots[i] = slots[i];
        slots[i] = i == 0 ? pkg : 0u;
    }
    s.swapped = true;
    return false;
}
inline bool hookEnvDispatchAfter(::kernel::platform::modhook::Frame&) {
    Sound& s = snd();
    if (!s.swapped)
        return false;
    std::uint32_t* const slots = ps2ptr<std::uint32_t>(cell::gamecore::adpcmPackageSlots2);
    for (int i = 0; i < 4; ++i)
        slots[i] = s.savedSlots[i];
    s.swapped = false;
    return false;
}

inline bool hook() {
    Sound& s = snd();
    if (s.hooked)
        return true;
    s.hooked = ::kernel::platform::modHooksSetHost("bgmScriptTickProc", &hookBgmTick) &&
               ::kernel::platform::modHooksSetHost("execConditionSlotLoop", &hookConditionLoop) &&
               ::kernel::platform::modHooksSetHost("execConditionSlotLoopCurrent", &hookConditionLoop) &&
               ::kernel::platform::modHooksSetHost("bgmStandbyWithPri", &hookStandbyWithPri) &&
               ::kernel::platform::modHooksSetHost("envBgmAttributeDispatch", &hookEnvDispatch) &&
               ::kernel::platform::modHooksSetHostAfter("envBgmAttributeDispatch", &hookEnvDispatchAfter) &&
               ::kernel::platform::modHooksSetHostAfter("adpcmVolumePitchTick", &hookVolumeTickAfter) &&
               ::kernel::platform::modHooksSetHost("sheetFsLoadAdpcmInt", &hookAdpcmRead);
    if (!s.hooked)
        std::fprintf(stderr, "[sound] the BGM functions are not hookable in this exe\n");
    return s.hooked;
}

// ------------------------------------------------ the state, for music.get and AOM_DIAG_SOUND

inline std::string fmt(const char* f, double v) {
    char b[32];
    std::snprintf(b, sizeof b, f, v);
    return b;
}
inline const char* byOf(const ::gamecore::BgmChannel& c) {
    if (ours(c.attr))
        return "mod";
    switch (c.pri) {
    case kEnvPri:
        return "ambient";
    case kFightPri:
        return "fight";
    case 4:
        return "voice";
    case 8:
        return "event";
    default:
        return "game";
    }
}
inline const ::manager::AdpcmChannel* streamOf(std::uint32_t slotAddr) {
    if (slotAddr == 0)
        return nullptr;
    const ::gamecore::BgmSlot* const sl = ps2ptr<::gamecore::BgmSlot>(slotAddr);
    if (sl->state < 2 || sl->adpcm < 0 || sl->adpcm > 2)
        return nullptr;
    return &::adpcmChannels()[sl->adpcm];
}
// The volume a stream sounds at: 0 until adpcmPlay (flag bit 33), while its record still holds the open's 100.
inline float volumeOf(const ::manager::AdpcmChannel* a) {
    return a != nullptr && ((a->flags >> 33) & 1u) != 0 ? a->volume : 0.0f;
}
// A package's list `which` (its orient refs at +4, +8): the record tracks, comma-separated.
inline std::string packageTracks(std::uint32_t pkg, int which) {
    std::uint32_t n = 0;
    const std::uint32_t recs = resolveRef(pkg + 4u + 4u * static_cast<std::uint32_t>(which), &n);
    std::string o;
    for (std::uint32_t i = 0; recs != 0 && i < n && i < 32; ++i) {
        if (!o.empty())
            o += ",";
        o += recordTrack(recs + i * sizeof(::gamecore::AdpcmOrient));
    }
    return o;
}
inline std::string packageLines() {
    std::string o;
    char sq[8];
    auto add = [&](const char* kind, const std::string& name, int area, const std::string& tracks) {
        o += std::string("\npkg\x1f") + kind + "\x1f" + name + "\x1f" + (area >= 0 ? squareOf(area, sq) : "") + "\x1f" +
             tracks;
    };
    if (const std::uint32_t one = ::adpcmPackageSingle()) {
        const std::string first = packageTracks(one, 1);
        std::string name;
        for (const kp::SoundFightList& f : kp::kSoundFights) {
            std::string l;
            for (const char* t : f.tracks)
                if (t != nullptr)
                    l += (l.empty() ? "" : ",") + std::string(t);
            if (l == first)
                name = f.colossus;
        }
        add("fight", name, -1, first);
        add("fight_voices", name, -1, packageTracks(one, 0));
    }
    const std::uint32_t* const env = ps2ptr<std::uint32_t>(cell::gamecore::adpcmPackageSlots2);
    for (int i = 0; i < 4; ++i)
        if (env[i] != 0) {
            const int area = ps2ptr<::gamecore::AdpcmPackage>(env[i])->area;
            add("ambient", ours(env[i]) ? "mod" : "game", area, packageTracks(env[i], 0));
        }
    const std::uint32_t* const ev = ps2ptr<std::uint32_t>(cell::gamecore::adpcmPackageSlots3);
    for (int i = 0; i < 5; ++i)
        if (ev[i] != 0)
            add("event", "", -1, packageTracks(ev[i], 0));
    const std::uint32_t* const k0 = ps2ptr<std::uint32_t>(cell::gamecore::adpcmPackageSlots0);
    for (int i = 0; i < 4; ++i)
        if (k0[i] != 0)
            add("kind0", "", -1, packageTracks(k0[i], 0));
    return o;
}
inline std::string layerLine() {
    const Sound& s = snd();
    const Want& m = wantMusic();
    auto nm = [](const Want& w) { return w.mode == kGame ? std::string() : w.mode == kNone ? "none" : w.name; };
    return std::string("layer\x1f") +
           (s.play.mode != kGame ? "play"
            : m.mode != kGame    ? "mod"
                                 : "game") +
           "\x1f" + nm(m) + "\x1f" + (s.lookSound.mode != kGame ? "mod" : "game") + "\x1f" + nm(s.lookSound) + "\x1f" +
           (s.lookFight.mode == kGame ? "game" : nm(s.lookFight)) + "\x1f" + nm(s.play);
}
inline std::string channelLines() {
    std::string o;
    for (int i = 0; i < 3; ++i) {
        const ::gamecore::BgmChannel& c = ::bgmChannels()[i];
        const ::manager::AdpcmChannel* const a = c.state != ::gamecore::kBgmChannelFree ? streamOf(c.slot) : nullptr;
        const std::uint32_t chan = addrOfChan(i);
        o += std::string("\nchan\x1f") + std::to_string(c.state) + "\x1f" + std::to_string(c.pri) + "\x1f" +
             (c.state != ::gamecore::kBgmChannelFree ? recordTrack(c.attr) : std::string()) + "\x1f" +
             (c.state != ::gamecore::kBgmChannelFree ? byOf(c) : "") + "\x1f" + fmt("%.2f", volumeOf(a)) + "\x1f" +
             fmt("%.2f", a ? a->volumeTarget : 0) + "\x1f" + fmt("%.3f", a ? a->volumeStep : 0) + "\x1f" +
             std::to_string(c.slot != 0 && c.state != ::gamecore::kBgmChannelFree
                                ? ps2ptr<::gamecore::BgmSlot>(c.slot)->state
                                : 0) +
             "\x1f" + (c.state != ::gamecore::kBgmChannelFree && ::envBgmChannel() == chan ? "1" : "0") + "\x1f" +
             fmt("%.3f", c.state != ::gamecore::kBgmChannelFree && ::envBgmChannel() == chan ? snd().ambLevel : 1.0);
    }
    for (int i = 0; i < 3; ++i) {
        const ::gamecore::BgmSlot& sl = ::bgmSlots()[i];
        const ::manager::AdpcmChannel* const a =
            streamOf(cell::gamecore::bgmSlots + static_cast<std::uint32_t>(i) * sizeof(::gamecore::BgmSlot));
        o += std::string("\nslot\x1f") + std::to_string(sl.state) + "\x1f" +
             (sl.state != 0 ? seqName(sl.voiceSetup) : std::string()) + "\x1f" + fmt("%.2f", volumeOf(a)) + "\x1f" +
             fmt("%.2f", a ? a->volumeTarget : 0);
    }
    return o;
}
// One line for the log: each channel state/priority/track/by/volume, the ambient channel, the packages.
inline std::string stateLine() {
    std::string o;
    for (int i = 0; i < 3; ++i) {
        const ::gamecore::BgmChannel& c = ::bgmChannels()[i];
        if (c.state == ::gamecore::kBgmChannelFree) {
            o += "[ch" + std::to_string(i) + " free] ";
            continue;
        }
        const ::manager::AdpcmChannel* const a = streamOf(c.slot);
        o += "[ch" + std::to_string(i) + " st" + std::to_string(c.state) + " p" + std::to_string(c.pri) + " " +
             recordTrack(c.attr) + " " + byOf(c) + " vol " + fmt("%.1f", a ? a->volume : -1) + "->" +
             fmt("%.0f", a ? a->volumeTarget : -1) + (::envBgmChannel() == addrOfChan(i) ? " env" : "") + "] ";
    }
    std::string p = packageLines();
    for (char& ch : p)
        if (ch == '\x1f')
            ch = ' ';
        else if (ch == '\n')
            ch = ';';
    char sq[8];
    return o + "area " + squareOf(::gamecore::mod_ambient::currentArea(), sq) + " min-pri " +
           std::to_string(::bgmMinPriority()) + " script " + std::to_string(::bgmScriptStatus()) + " envmask " +
           std::to_string(::bgmEnvTickMaskFlag()) + " |" + p;
}

// ------------------------------------------------ from mod_ambient and the Lua `music` table

// The names a look's music, fight_music and sound hold: false with err when one names nothing.
inline bool check(const AmbientLook& k, std::string& err) {
    Want w;
    if ((k.soundMask & AmbientLook::kMusic) && !resolveMusic(k.music, w, err, "music"))
        return false;
    if ((k.soundMask & AmbientLook::kFightMusic) && !resolveMusic(k.fightMusic, w, err, "fight_music"))
        return false;
    if ((k.soundMask & AmbientLook::kSound) && !resolveSound(k.sound, w, err))
        return false;
    return true;
}

// The layer in force changed (mod_ambient's transition), over `blend` seconds.
inline void lookChanged(const AmbientLook& k, float blend) {
    Sound& s = snd();
    std::string err;
    auto fill = [&](std::uint32_t bit, const std::string& name, float vol, Want& out, bool sound) {
        Want w;
        if (k.soundMask & bit) {
            if (!(sound ? resolveSound(name, w, err) : resolveMusic(name, w, err, "music")))
                w = Want{};
            w.vol = vol;
            w.fadeIn = w.fadeOut = blend;
        }
        out = w;
    };
    fill(AmbientLook::kMusic, k.music, k.musicVolume, s.lookMusic, false);
    fill(AmbientLook::kFightMusic, k.fightMusic, 1.0f, s.lookFight, false);
    fill(AmbientLook::kSound, k.sound, k.soundVolume, s.lookSound, true);
    if (k.soundMask != 0) {
        ensureMem();
        hook();
    }
}

inline bool play(const std::string& owner, const std::string& name, float vol, float fade, std::string& err) {
    Want w;
    if (!resolveMusic(name, w, err, "music.play"))
        return false;
    if (seqRecord(w.name.c_str()) == 0) {
        err = isModName(w.name) ? "the track " + w.name + " has no room in game memory now"
                                : "the track " + w.name + " is not resident now (it loads with its colossus's stage)";
        return false;
    }
    if (!ensureMem() || !hook()) {
        err = "no game memory or no hooks for the music";
        return false;
    }
    Sound& s = snd();
    w.vol = vol;
    w.fadeIn = w.fadeOut = fade < 0 ? kDefaultFade : fade;
    s.play = w;
    s.playOwner = owner;
    return true;
}
inline void stop(float fade) {
    Sound& s = snd();
    if (s.play.mode == kGame)
        return;
    s.play = Want{};
    s.musicOn.fadeOut = fade < 0 ? kDefaultFade : fade;
    s.playOwner.clear();
}

inline void forget(const std::string& owner) {
    Sound& s = snd();
    if (s.play.mode != kGame && s.playOwner == owner)
        stop(0);
    if (!s.ambOwner.empty() && s.ambOwner == owner)
        ambient(owner, 1.0f, 0.0f);
}

inline bool dispatch(AmbientCall& c) {
    if (c.op == "music_define")
        return loadModTrack(c.track, c.err) != nullptr;
    if (c.op == "music_play")
        return play(c.owner, c.track, static_cast<float>(c.volume), static_cast<float>(c.fade), c.err);
    if (c.op == "music_stop") {
        stop(static_cast<float>(c.fade));
        return true;
    }
    if (c.op == "music_ambient") {
        if (!ambient(c.owner, static_cast<float>(c.volume), static_cast<float>(c.fade < 0 ? kDefaultFade : c.fade))) {
            c.err = "no hooks for the ambient sound";
            return false;
        }
        return true;
    }
    if (c.op == "music_get") {
        ensureMem();
        hook();
        c.outStr = layerLine() + channelLines() + packageLines();
        // the game's colossus, where its fight's conditions are measured from
        float p[3];
        if (::gamecore::mod_colossus::posOf(::gamecore::mod_colossus::bossGroupFirst(), p))
            c.outStr += "\ncolossus\x1f" + fmt("%.2f", p[0]) + "\x1f" + fmt("%.2f", p[1]) + "\x1f" + fmt("%.2f", p[2]);
        return true;
    }
    c.err = "unknown operation " + c.op;
    return false;
}

}  // namespace mod_sound
}  // namespace gamecore
