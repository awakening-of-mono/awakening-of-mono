#pragma once
// Fonts added from a file and removed from inside the game (PC upgrade, no PS2 equivalent): the work behind the
// Subtitle Font option (gamecore/ui/subtitle_font_ui_backend.h), on threads of its own. The file is read and checked in
// memory; only a font that loads is written, to kPartName, which the font list passes over, and renamed into place at
// the end. A failure or a killed run never leaves half a font, and a font being replaced stays whole until then.
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include "../../kernel/platform/added_file_backend.h"
#include "../../kernel/platform/data_location_backend.h"

namespace manager {
namespace fontinstall {

namespace fs = std::filesystem;
namespace kp = ::kernel::platform;
namespace af = ::kernel::platform::addedfile;

inline constexpr const char* kPartName = ".adding";
constexpr std::size_t kMaxMb = 64;

enum class Why { None, Cancelled, NotFont, Unreadable, TooLarge, Damaged, Store };

// One Add: check(), then store() on the same job. The atomics are for the menu while a thread works; the rest is the
// thread's until `finished`.
struct Job {
    std::atomic<bool> cancel{false}, finished{false};
    Why why = Why::None;
    std::string name;       // the file name the font gets
    std::string installed;  // the font file in the game that name would replace; empty: none

    std::shared_ptr<std::FILE> file;  // may be a pipe
    std::string fileName;
    std::vector<std::string> folders;  // textPlayerFontFolders(): the font goes into the first
    bool (*loads)(const std::vector<unsigned char>&) = nullptr;  // textFontLoads
    std::vector<unsigned char> data;
};

// One piece of work on the font folders at a time.
inline std::mutex& workMutex() {
    static std::mutex m;
    return m;
}

inline fs::path pathIn(const std::string& folder, const std::string& name) {
    return kp::dataPathFromUtf8(folder.c_str()) / kp::dataPathFromUtf8(name.c_str());
}

inline bool fontExtension(const std::string& name) {
    const std::string s = af::lower(name);
    const std::string ext = s.size() < 4 ? std::string() : s.substr(s.size() - 4);
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc";
}

// The name to store a chosen file by; empty when it has no font's extension. A document whose provider tells no name
// is a .ttf: the list reads all three alike.
inline std::string storedName(const std::string& fileName) {
    const std::string leaf = fileName.empty() ? "Font.ttf" : fileName.substr(fileName.find_last_of("/\\") + 1);
    if (!fontExtension(leaf))
        return {};
    std::string stem = af::withoutCopyNumber(leaf.substr(0, leaf.size() - 4));
    stem.erase(0, stem.find_first_not_of(". "));
    stem = af::safePart(stem, 48);
    return (stem.empty() ? "Font" : stem) + leaf.substr(leaf.size() - 4);
}

// The font file `name` would replace: that name, else the same one in another case, which fs::equivalent finds where
// the letters are not ASCII and the volume ignores case.
inline std::string installedAs(const std::vector<std::string>& folders, const std::string& name) {
    std::string found;
    for (const std::string& dir : folders) {
        std::error_code ec;
        for (fs::directory_iterator it(kp::dataPathFromUtf8(dir.c_str()), ec), end; !ec && it != end;
             it.increment(ec)) {
            const std::string n = kp::dataPathToUtf8(it->path().filename());
            if (n == name)
                return n;
            std::error_code e;
            if (found.empty() && (af::lower(n) == af::lower(name) || fs::equivalent(it->path(), pathIn(dir, name), e)))
                found = n;
        }
    }
    return found;
}

// A font file the game may remove: one in the font folders, by its name alone.
inline bool removable(const std::vector<std::string>& folders, const std::string& name) {
    if (!fontExtension(name) || name.find_first_of("/\\:") != std::string::npos)
        return false;
    return std::any_of(folders.begin(), folders.end(), [&](const std::string& dir) {
        std::error_code ec;
        return fs::is_regular_file(pathIn(dir, name), ec);
    });
}

// Windows refuses to delete a file another program has open, such as a virus scanner.
inline bool deleteFile(const fs::path& p) {
    std::error_code ec;
    for (int k = 0; k < 30; ++k) {
        ec.clear();
        fs::remove(p, ec);
        if (!ec)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::fprintf(stderr, "[font] cannot delete %s: %s\n", kp::dataPathToUtf8(p).c_str(), ec.message().c_str());
    return false;
}

// The whole file into j.data, in order: an Android document may be a pipe.
inline Why readAll(Job& j) {
    constexpr std::size_t kStep = 1 << 18, kMax = kMaxMb * 1000 * 1000;
    for (;;) {
        if (j.cancel.load())
            return Why::Cancelled;
        const std::size_t at = j.data.size();
        j.data.resize(at + kStep);
#ifdef _WIN32
        const std::size_t n = std::fread(j.data.data() + at, 1, kStep, j.file.get());
        if (n == 0 && std::ferror(j.file.get()))
            return Why::Unreadable;
#else
        constexpr int kStallMs = 60000;  // a provider that sends nothing for this long
        const int fd = fileno(j.file.get());
        ssize_t n = -1;
        for (int waited = 0; n < 0;) {
            const int ready = af::waitForData(fd, 200);
            if (j.cancel.load())
                return Why::Cancelled;
            if (ready == 0 && (waited += 200) >= kStallMs)
                return Why::Unreadable;
            if (ready == 0)
                continue;
            n = ready > 0 ? read(fd, j.data.data() + at, kStep) : -1;
            if (n < 0 && errno != EINTR && errno != EAGAIN)
                return Why::Unreadable;
        }
#endif
        j.data.resize(at + static_cast<std::size_t>(n));
        if (n == 0)
            return Why::None;
        if (j.data.size() > kMax)
            return Why::TooLarge;
    }
}

inline const char* whyText(Why w) {
    static const char* const kText[] = {"done",      "cancelled",     "not a font's name",  "unreadable",
                                        "too large", "does not load", "could not be stored"};
    return kText[static_cast<int>(w)];
}

// Reads the chosen file, checks that it is a font that loads, and looks for one of its name. Writes nothing.
inline void check(Job& j) {
    j.why = [&] {
        j.name = storedName(j.fileName);
        if (j.name.empty())
            return Why::NotFont;
        if (!j.file)
            return Why::Unreadable;
        if (const Why w = readAll(j); w != Why::None)
            return w;
        if (!j.loads(j.data))
            return Why::Damaged;
        j.installed = installedAs(j.folders, j.name);
        return j.cancel.exchange(true) ? Why::Cancelled : Why::None;  // a later cancel finds it taken
    }();
    j.file.reset();  // the chosen file may be the very one to replace
    std::fprintf(stderr, "[font] %s: %s, %zu bytes%s%s\n", j.fileName.c_str(),
                 j.why == Why::None ? j.name.c_str() : whyText(j.why), j.data.size(),
                 j.installed.empty() ? "" : ", would replace ", j.installed.c_str());
}

inline bool writeWhole(const fs::path& to, const std::vector<unsigned char>& data) {
    std::FILE* const f = kp::dataOpen(to, "wb");
    if (f == nullptr)
        return false;
    bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size() && std::fflush(f) == 0;
    // The data before the new name, so a power cut cannot leave a font of zeros.
#ifdef _WIN32
    ok = ok && _commit(_fileno(f)) == 0;
#else
    ok = ok && fsync(fileno(f)) == 0;
#endif
    return std::fclose(f) == 0 && ok;
}

// Puts what check() read into the first font folder as j.name, over j.installed when there is one, in whichever folder
// that is.
inline void store(Job& j) {
    const std::lock_guard<std::mutex> lock(workMutex());
    std::error_code ec;
    const fs::path part = pathIn(j.folders[0], kPartName), to = pathIn(j.folders[0], j.name);
    fs::create_directories(part.parent_path(), ec);
    if (writeWhole(part, j.data) && af::moveInto(part, to)) {
        if (!j.installed.empty())
            for (const std::string& dir : j.folders) {
                const fs::path old = pathIn(dir, j.installed);
                std::error_code e;
                if (fs::exists(old, e) && !fs::equivalent(old, to, e))
                    deleteFile(old);
#ifdef __APPLE__
                else  // a rename over the same name in other letters kept the old letters
                    fs::rename(old, to, e);
#endif
            }
        j.why = Why::None;
    } else {
        fs::remove(part, ec);
        j.why = Why::Store;
    }
    j.data = {};
    std::fprintf(stderr, "[font] adding %s: %s\n", j.name.c_str(), whyText(j.why));
}

// Deletes the font file from every font folder: a copy left in a later one would take its place in the list.
inline bool removeFont(const std::vector<std::string>& folders, const std::string& name) {
    const std::lock_guard<std::mutex> lock(workMutex());
    bool ok = removable(folders, name);
    for (const std::string& dir : folders) {
        const fs::path p = pathIn(dir, name);
        std::error_code ec;
        if (ok && fs::is_regular_file(p, ec))
            ok = deleteFile(p);
    }
    std::fprintf(stderr, "[font] %s %s\n", name.c_str(), ok ? "removed" : "could not be removed");
    return ok;
}

}  // namespace fontinstall
}  // namespace manager
