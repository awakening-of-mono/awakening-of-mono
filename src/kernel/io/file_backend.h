#pragma once

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include "disc_path_case_backend.h"
#include "nico_overlay_backend.h"
#include "disc_read_ahead_backend.h"

namespace kernel {

constexpr int FILE_MAX_HANDLES = 8;

struct FileSlot {
    FILE* fp = nullptr;
    int32_t size = 0;
    char name[256] = {};
};

struct FileSystem {
    FileSlot slots[FILE_MAX_HANDLES] = {};
    std::string basePath;  // root directory for extracted ISO files
    bool initialized = false;

    void init(const char* path) {
        basePath = path ? path : "";
        for (auto& s : slots) {
            if (s.fp) {
                std::fclose(s.fp);
                s.fp = nullptr;
            }
            s.size = 0;
            s.name[0] = '\0';
        }
        initialized = true;
    }

    // Resolve PS2 path to local path
    // "cdrom0:\DATA\FILE.BIN;1" → "<basePath>/DATA/FILE.BIN"
    std::string resolve(const char* ps2Path) const {
        std::string p = ps2Path;
        // Strip "cdrom0:\" prefix
        auto pos = p.find(":\\");
        if (pos != std::string::npos)
            p = p.substr(pos + 2);
        // Strip ";1" suffix
        pos = p.find(';');
        if (pos != std::string::npos)
            p = p.substr(0, pos);
        // Backslash to forward slash
        for (char& c : p)
            if (c == '\\')
                c = '/';
        // Prepend base
        if (!basePath.empty())
            return basePath + "/" + p;
        return p;
    }

    int findFreeSlot() const {
        for (int i = 0; i < FILE_MAX_HANDLES; i++)
            if (slots[i].fp == nullptr)
                return i;
        return -1;
    }

    int findSlotByName(const char* name) const {
        for (int i = 0; i < FILE_MAX_HANDLES; i++)
            if (slots[i].fp && std::strcmp(slots[i].name, name) == 0)
                return i;
        return -1;
    }
};

inline FileSystem& getFileSystem() {
    static FileSystem fs;
    return fs;
}

// --- Replaces KERNEL file functions ---

// --- CD Streaming (sequential file reading) ---
// PS2 CD streaming reads sectors sequentially via DMA.
// On PC: we use a FILE* for the streaming source.

struct CdStream {
    FILE* fp = nullptr;
    int64_t position = 0;
    int64_t ringStart = -1;    // KERNEL .bss+0x8040: first byte the 16-sector ring holds
    int64_t ringEnd = -1;      // KERNEL .bss+0x8048: one past its last byte
    std::string hostDiscRoot;  // host directory standing in for the disc root ("\NICO.DAT;1")
    bool overlay = false;      // the source is NICO.DAT: no fp, every read goes through nicoOverlay() at position
};

inline CdStream& getCdStream() {
    static CdStream s;
    return s;
}

// Seeks the stream source to a 64-bit byte position. NICO.DAT is larger than 2 GB, and
// std::fseek takes a `long`, which is 32 bits on Windows: a sector past LSN 0xFFFFF truncated
// and the seek failed, leaving the stream wherever the last read left it.
inline void cdStreamSeek(std::FILE* fp, int64_t position) {
#ifdef _WIN32
    _fseeki64(fp, position, SEEK_SET);
#else
    fseeko(fp, static_cast<off_t>(position), SEEK_SET);
#endif
}

inline void iosCdStStart(int32_t sector);
inline void iosCdStStop();
inline int32_t iosCdStRead(void* buffer, int32_t bytes);  // BYTES — see the body
inline void iosCdStSkip(int32_t bytes);                   // BYTES — see the body
inline void iosCdStSectorAlignSkip();
inline void iosCdSetErrorCallback(void* callback1, void* callback2);
inline void iosCdSetMode(int /*mode*/);
inline void iosCdStInit(const char* filename);  // FILENAME — see the body
inline void iosCdInit();
inline void iosLoaderResetEntry();
inline int32_t iosLoaderGetFileSizeName(const char* filename);
inline int32_t iosFileRead(const char* filename, void* buffer, int32_t /*flags*/);
inline int32_t iosLoaderFOpen(const char* filename);
inline void iosLoaderFClose(int32_t handle);
inline int32_t iosLoaderFRead(int32_t handle, void* buffer, int32_t size);
inline int32_t iosLoaderGetFileSize(int32_t fd);  // fd, NOT an index — see the body

// Host equivalent of iosCdStStart (PREVIEW KERNEL 0x40000460)
inline void iosCdStStart(int32_t sector) {
    auto& s = getCdStream();
    s.position = static_cast<int64_t>(sector) * 2048;
    if (s.fp)
        cdStreamSeek(s.fp, s.position);
}

// The reads of the stream and of iosIopRead, off the main thread. Off in headless and frame-locked runs: there a load
// takes the same fields every time. AOM_DISC_READ_AHEAD=0 turns it off anywhere.
inline bool discReadAheadOn() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_DISC_READ_AHEAD");
        return std::getenv("AOM_HEADLESS") == nullptr && std::getenv("AOM_NO_FPS_CAP") == nullptr && !(v && *v == '0');
    }();
    return s_on;
}
inline DiscReadAhead& discReadAhead() {
    nicoDisc();  // made first, so that it outlives the worker that reads it
    static DiscReadAhead s_ahead(
        [](std::uint64_t off, void* dst, std::size_t n) { return nicoDisc().read(off, dst, n); });
    return s_ahead;
}
// The calling EE thread blocks until [off, off+n) of the overlay is in memory; the others run on
// (ee_thread_backend.h). It returns at once where the read has to be made on the spot.
inline void discAwait(uint64_t off, uint64_t n);
// nicoOverlay().read, from memory when discAwait left the bytes there.
inline size_t discTake(uint64_t off, void* dst, size_t n) {
    if (discReadAheadOn() && nicoOverlay().plainDisc(off, n) && discReadAhead().copy(off, dst, n))
        return n;
    return nicoOverlay().read(off, dst, n);
}

inline int32_t sceCdSync(int32_t mode);
// Host equivalent of iosCdStRead (PREVIEW KERNEL 0x40000498): read from stream
inline int32_t iosCdStRead(void* buffer, int32_t bytes) {
    auto& s = getCdStream();
    if (!s.fp && !s.overlay)
        return 0;
    int32_t total = 0;
    for (int64_t left = bytes; left > 0;) {                         // 400004c4 blez s1 / 40000574 bgtzl s1
        if (s.position < s.ringStart || s.position >= s.ringEnd) {  // 400004ec / 40000500
            s.ringStart = (s.position / 2048) * 2048;               // 40000558..68, 40000078
            s.ringEnd = s.ringStart + 16 * 2048;                    // 40000234..68
            sceCdSync(0);
            if (s.overlay)
                discAwait(static_cast<uint64_t>(s.ringStart), 16 * 2048);
            continue;
        }
        const int64_t n = (s.ringEnd - s.position) < left ? (s.ringEnd - s.position) : left;
        char* dst = static_cast<char*>(buffer) + total;
        int32_t read;
        if (s.overlay) {
            read = static_cast<int32_t>(discTake(static_cast<uint64_t>(s.position), dst, static_cast<size_t>(n)));
        } else {
            read = static_cast<int32_t>(std::fread(dst, 1, static_cast<size_t>(n), s.fp));
        }
        s.position += read;  // 40000548 / 40000550
        total += read;
        if (read != n)
            break;
        left -= n;
    }
    return total;
}

// Host equivalent of iosCdStSkip (PREVIEW KERNEL 0x400005A8)
inline void iosCdStSkip(int32_t bytes) {
    auto& s = getCdStream();
    s.position += static_cast<int64_t>(static_cast<uint32_t>(bytes));  // 400005b4 dsrl32
    if (s.fp)
        cdStreamSeek(s.fp, s.position);
}

// Host equivalent of iosCdStSectorAlignSkip (PREVIEW KERNEL 0x400005C8)
inline void iosCdStSectorAlignSkip() {
    auto& s = getCdStream();
    const int64_t remainder = s.position % 2048;  // 400005d4..400005ec: trunc-toward-zero %
    if (remainder != 0) {                         // 400005f8 beq v1,zero -> store nothing
        s.position += 2048 - remainder;           // 400005fc..40000610
        if (s.fp)
            cdStreamSeek(s.fp, s.position);
    }
}

// Host equivalent of iosCdStInit (PREVIEW KERNEL 0x40000668): OPEN the merge-data file the CD stream reads from.
inline void iosCdStInit(const char* filename) {
    auto& s = getCdStream();
    if (s.fp) {
        std::fclose(s.fp);
        s.fp = nullptr;
    }
    s.overlay = false;
    s.position = -1;   // 400006ac sd v1(-1),-32688(a3)
    s.ringEnd = -1;    // 400006c0
    s.ringStart = -1;  // 400006c8
    if (filename && *filename) {
        std::string p = FileSystem{}.resolve(filename);
        while (!p.empty() && p.front() == '/')
            p.erase(0, 1);
        if (!s.hostDiscRoot.empty())
            p = s.hostDiscRoot + "/" + p;
        p = discHostPath(p);
        s.overlay = nicoOverlay().covers(p);
        if (!s.overlay)
            s.fp = nicoOpenRead(p);
    }
}

// Host equivalent of iosCdInit (PREVIEW KERNEL 0x40000748): init CDVD subsystem
// PS2: initializes CDVD driver, spins up disc, reads TOC.
// PC: marks filesystem as ready. Base path set separately.
inline void iosCdInit() {
    auto& fs = getFileSystem();
    if (!fs.initialized) {
        fs.initialized = true;
    }
}

// Host equivalent of iosLoaderResetEntry (PREVIEW KERNEL 0x40000E20): reset loader state
inline void iosLoaderResetEntry() {
    auto& fs = getFileSystem();
    for (auto& s : fs.slots) {
        if (s.fp) {
            std::fclose(s.fp);
            s.fp = nullptr;
        }
        s.size = 0;
        s.name[0] = '\0';
    }
}

// Host equivalent of iosLoaderGetFileSizeName (PREVIEW KERNEL 0x4000A8E8):
//   Returns file size by filename (opens, gets size, doesn't keep open).
inline int32_t iosLoaderGetFileSizeName(const char* filename) {
    auto& fs = getFileSystem();
    std::string path = discHostPath(fs.resolve(filename));
    FILE* fp = nicoOpenRead(path);
    if (!fp)
        return 0;
    std::fseek(fp, 0, SEEK_END);
    int32_t size = static_cast<int32_t>(std::ftell(fp));
    std::fclose(fp);
    return size;
}

// Host equivalent of iosFileRead (PREVIEW KERNEL 0x4000AA40):
//   High-level: open file, read entire contents into buffer, close.
//   PS2: calls iosLoaderGetFileSizeName, iosLoaderFOpen, iosLoaderFRead, iosLoaderFClose.
inline int32_t iosFileRead(const char* filename, void* buffer, int32_t /*flags*/) {
    int32_t size = iosLoaderGetFileSizeName(filename);
    if (size <= 0)
        return 0;
    int32_t handle = iosLoaderFOpen(filename);
    if (handle < 0)
        return 0;
    int32_t read = iosLoaderFRead(handle, buffer, size);
    iosLoaderFClose(handle);
    return read;
}

// Host equivalent of iosLoaderFOpen (PREVIEW KERNEL 0x4000ABA0):
//   Opens file, returns handle (0-7) or -1 on failure.
//   PS2: searches 8-slot table, calls CDVD open.
inline int32_t iosLoaderFOpen(const char* filename) {
    auto& fs = getFileSystem();
    int slot = fs.findFreeSlot();
    if (slot < 0)
        return -1;
    std::string path = discHostPath(fs.resolve(filename));
    FILE* fp = nicoOpenRead(path);
    if (!fp)
        return -1;
    // Get size
    std::fseek(fp, 0, SEEK_END);
    int32_t size = static_cast<int32_t>(std::ftell(fp));
    std::fseek(fp, 0, SEEK_SET);
    fs.slots[slot].fp = fp;
    fs.slots[slot].size = size;
    std::strncpy(fs.slots[slot].name, filename, 255);
    fs.slots[slot].name[255] = '\0';
    return slot;
}

// Host equivalent of iosLoaderFClose (PREVIEW KERNEL 0x4000AC40):
//   Closes file handle. PS2: searches 8-slot table, calls CDVD close.
inline void iosLoaderFClose(int32_t handle) {
    auto& fs = getFileSystem();
    if (handle < 0 || handle >= FILE_MAX_HANDLES)
        return;
    if (fs.slots[handle].fp) {
        std::fclose(fs.slots[handle].fp);
        fs.slots[handle].fp = nullptr;
        fs.slots[handle].size = 0;
        fs.slots[handle].name[0] = '\0';
    }
}

// Host equivalent of iosLoaderFRead (PREVIEW KERNEL 0x4000ACB8):
//   Reads bytes from file handle. PS2: trampoline to internal DMA read.
inline int32_t iosLoaderFRead(int32_t handle, void* buffer, int32_t size) {
    auto& fs = getFileSystem();
    if (handle < 0 || handle >= FILE_MAX_HANDLES || !fs.slots[handle].fp)
        return 0;
    return static_cast<int32_t>(std::fread(buffer, 1, size, fs.slots[handle].fp));
}

// Host equivalent of iosLoaderGetFileSize (PREVIEW KERNEL 0x4000ACD0)
inline int32_t iosLoaderGetFileSize(int32_t fd) {
    auto& fs = getFileSystem();
    // 4000ace0..4000ad00: 8 slots, matched on the stored fd (host: the slot index).
    if (fd < 0 || fd >= FILE_MAX_HANDLES)
        return 0;              // 4000ad04/0c: no match -> v0 = 0
    return fs.slots[fd].size;  // 4000ad10 lw v0,4(v1): word1
}

}  // namespace kernel

#include "ios_cd.h"
