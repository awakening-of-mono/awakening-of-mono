#include "update_install_backend.h"

#include <mbedtls/sha256.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <set>
#include <system_error>
#include <thread>
#include <vector>

#include "data_location_backend.h"
#include "zip_unpack_backend.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
#endif

namespace kernel {
namespace platform {
namespace update {

namespace fs = std::filesystem;

namespace {

constexpr std::uint64_t kMaxUnpacked = 4ull << 30;
constexpr std::uint64_t kSpareSpace = 64ull << 20;
constexpr std::size_t kMaxFiles = 20000;
constexpr const char* kWindowsProgram = "awakening_of_mono.exe";
constexpr const char* kLinuxProgram = "usr/bin/awakening_of_mono";

using File = std::unique_ptr<std::FILE, int (*)(std::FILE*)>;
File openFile(const fs::path& p, const char* mode) {
    return File(dataOpen(p, mode), std::fclose);
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
    return s;
}

std::vector<std::string> split(const std::string& name) {
    std::vector<std::string> parts;
    for (std::size_t from = 0; from <= name.size();) {
        const std::size_t slash = std::min(name.find('/', from), name.size());
        parts.push_back(name.substr(from, slash - from));
        from = slash + 1;
    }
    return parts;
}

// A relative path every system stores as it is written: printable ASCII, no "..", and nothing Windows gives a meaning of
// its own (a drive, a stream, a device, a dropped trailing dot, the "~" of a short name, which is another file's).
bool safeName(const std::string& name) {
    if (name.empty() || name.size() > 400)
        return false;
    for (const char c : name)
        if (c < ' ' || c > '~' || std::strchr("\\:*?\"<>|~", c))
            return false;
    for (const std::string& part : split(name)) {
        if (part.empty() || part.back() == '.' || part.back() == ' ')
            return false;
        const std::string stem = lower(part.substr(0, part.find('.')));
        for (const char* device : {"con", "prn", "aux", "nul"})
            if (stem == device)
                return false;
        if (stem.size() == 4 && (stem.rfind("com", 0) == 0 || stem.rfind("lpt", 0) == 0) && stem[3] >= '0' &&
            stem[3] <= '9')
            return false;
    }
    return true;
}

// The names the game or the player makes beside the program (dataRoot() and the working folder).
bool playerName(const std::string& name) {
    std::vector<std::string> parts = split(lower(name));
    if (parts.size() > 2 && parts[0] == "usr" && parts[1] == "bin")
        parts.erase(parts.begin(), parts.begin() + 2);
    static const char* const kNames[] = {"saves",       "game_data",     "characters", "mods",  "texture_packs",
                                         "screenshots", "reports",       "fonts",      "cache", "gameover",
                                         "skins",       "crash_reports", "crash_logs"};
    for (const char* n : kNames)
        if (parts[0] == n)
            return true;
    return parts[0].rfind("aom_", 0) == 0 || parts[0].rfind(".aom_", 0) == 0;
}

// Whether a file an update installed may go when the next version lacks it. `.aom_files` is only a file beside the player's
// own ones, a disc image among them, so its names count only where nothing but the package puts files.
bool droppable(const std::string& name) {
    const std::string n = lower(name);
    for (const char* folder : {"assets/", "usr/bin/assets/", "usr/lib/", "usr/share/"})
        if (n.rfind(folder, 0) == 0)
            return true;
    for (const char* file :
         {"awakening_of_mono.pdb", "readme.txt", ".diricon", "awakening-of-mono.desktop", "awakening-of-mono.png"})
        if (n == file)
            return true;
    return false;
}

// Whether a link at `name` stays inside the package's folder.
bool linkInside(const std::string& name, const std::string& target) {
    if (target.empty() || target[0] == '/' || target.size() > 400)
        return false;
    std::size_t depth = split(name).size() - 1;
    for (const std::string& part : split(target)) {
        if (part == "..") {
            if (depth-- == 0)
                return false;
        } else if (part == ".") {
            continue;
        } else if (!safeName(part)) {
            return false;
        } else {
            ++depth;
        }
    }
    return true;
}

const char* programOf(const Place& place) {
    return place.layout == Layout::WindowsZip ? kWindowsProgram : kLinuxProgram;
}

bool present(const fs::path& p) {
    std::error_code ec;
    return fs::exists(fs::symlink_status(p, ec));
}

bool writeNames(const fs::path& list, const std::vector<std::string>& names) {
    const File f = openFile(list, "wb");
    if (!f)
        return false;
    for (const std::string& n : names)
        std::fprintf(f.get(), "%s\n", n.c_str());
    return flushFile(f.get());
}

// Writes the files of a package into new/, without the one folder it holds them in.
class Unpacker {
public:
    Unpacker(const Place& place, const std::atomic<bool>& cancel) : place_(place), cancel_(cancel) {}

    bool begin(const std::string& entry, unsigned mode) {
        fs::path to;
        if (!accept(entry, to))
            return false;
        file_ = openFile(to, "wbx");
        path_ = to;
        mode_ = mode;
        return file_ || fail(InstallResult::Failed);
    }
    bool write(const void* data, std::size_t n) {
        if (cancel_)
            return fail(InstallResult::Cancelled);
        if (std::fwrite(data, 1, n, file_.get()) != n)
            return fail(InstallResult::NoSpace);
        return true;
    }
    bool end() {
        if (!flushFile(file_.get()))
            return fail(InstallResult::NoSpace);
        file_.reset();
#ifndef _WIN32
        if (chmod(path_.c_str(), (mode_ & 0755u) | 0644u) != 0)
            return fail(InstallResult::Failed);
#endif
        return true;
    }
    bool link(const std::string& entry, const std::string& target) {
        fs::path to;
        if (!accept(entry, to))
            return false;
        if (!linkInside(names_.back(), target))
            return fail(InstallResult::BadPackage);
        links_.insert(lower(names_.back()));
        std::error_code ec;
        fs::create_symlink(target, to, ec);
        return !ec || fail(InstallResult::Failed);
    }
    // The list the swap works from, once all is written.
    InstallResult finish() {
        const auto program = std::find(names_.begin(), names_.end(), programOf(place_));
        if (program == names_.end() || links_.count(lower(*program)) != 0 ||
            (place_.layout == Layout::LinuxTree && std::find(names_.begin(), names_.end(), "AppRun") == names_.end()))
            return InstallResult::BadPackage;
        std::rotate(program, program + 1, names_.end());
        return writeNames(place_.staging() / "files", names_) ? InstallResult::Ok : InstallResult::NoSpace;
    }
    InstallResult result() const { return result_; }

private:
    bool fail(InstallResult r) {
        if (result_ == InstallResult::Ok)
            result_ = r;
        return false;
    }
    bool accept(const std::string& entry, fs::path& to) {
        const std::size_t slash = entry.find('/');
        if (slash == std::string::npos || slash == 0 || (!top_.empty() && entry.compare(0, slash, top_) != 0))
            return fail(InstallResult::BadPackage);
        top_ = entry.substr(0, slash);
        const std::string name = entry.substr(slash + 1);
        if (!safeName(name) || playerName(name) || !seen_.insert(lower(name)).second || names_.size() >= kMaxFiles)
            return fail(InstallResult::BadPackage);
        for (std::size_t at = name.find('/'); at != std::string::npos; at = name.find('/', at + 1))
            if (links_.count(lower(name.substr(0, at))) != 0)
                return fail(InstallResult::BadPackage);
        names_.push_back(name);
        to = place_.staging() / "new" / dataPathFromUtf8(name.c_str());
        std::error_code ec;
        fs::create_directories(to.parent_path(), ec);
        return !ec || fail(InstallResult::Failed);
    }

    const Place& place_;
    const std::atomic<bool>& cancel_;
    std::string top_;
    std::vector<std::string> names_;
    std::set<std::string> seen_, links_;
    File file_{nullptr, std::fclose};
    fs::path path_;
    unsigned mode_ = 0;
    InstallResult result_ = InstallResult::Ok;
};

InstallResult unpackZip(const ZipSource& source, Unpacker& to, const std::atomic<bool>& cancel,
                        const fs::path& staging) {
    std::vector<ZipEntry> entries;
    const auto all = [](const std::string&) { return true; };
    if (const ZipStatus s = zipList(source, all, entries, &cancel); s != ZipStatus::Ok)
        return s == ZipStatus::Cancelled ? InstallResult::Cancelled : InstallResult::BadPackage;
    std::uint64_t total = 0;
    for (const ZipEntry& e : entries)
        if ((e.method != 0 && e.method != 8) || e.unpacked > kMaxUnpacked || (total += e.unpacked) > kMaxUnpacked)
            return InstallResult::BadPackage;
    std::error_code ec;
    if (const fs::space_info s = fs::space(staging, ec); !ec && s.available < total + kSpareSpace)
        return InstallResult::NoSpace;
    for (const ZipEntry& e : entries) {
        if (!to.begin(e.name, 0644))
            return to.result();
        const ZipStatus s =
            zipUnpackEntry(source, e, [&](const void* data, std::size_t n) { return to.write(data, n); });
        if (s != ZipStatus::Ok)
            return to.result() != InstallResult::Ok ? to.result() : InstallResult::BadPackage;
        if (!to.end())
            return to.result();
    }
    return to.finish();
}

// A tar as GNU tar writes it, in pieces of any size: files, folders and symbolic links, long names in either form.
class TarReader {
public:
    explicit TarReader(Unpacker& to) : to_(to) {}

    bool feed(const unsigned char* data, std::size_t n) {
        while (n != 0) {
            if (left_ != 0) {
                const std::size_t part = static_cast<std::size_t>(std::min<std::uint64_t>(n, left_));
                if (kind_ == Kind::File ? !to_.write(data, part) : !collect(data, part))
                    return false;
                left_ -= part;
                data += part;
                n -= part;
                if (left_ == 0 && !entryDone())
                    return false;
                continue;
            }
            const std::size_t want = pad_ != 0 ? pad_ : sizeof head_ - have_, part = std::min(n, want);
            if (pad_ != 0) {
                pad_ -= part;
            } else {
                std::memcpy(head_ + have_, data, part);
                have_ += part;
            }
            data += part;
            n -= part;
            if (have_ == sizeof head_) {
                have_ = 0;
                if (!header())
                    return false;
            }
        }
        return true;
    }
    bool whole() const { return ended_ && left_ == 0; }

private:
    enum class Kind { File, LongName, LongLink, Pax, Skip };

    std::string field(std::size_t at, std::size_t n) const {
        const char* const p = reinterpret_cast<const char*>(head_) + at;
        return std::string(p, std::find(p, p + n, '\0'));
    }
    bool octal(std::size_t at, std::size_t n, std::uint64_t& v) const {
        v = 0;
        std::string s = field(at, n);
        s.erase(0, std::min(s.find_first_not_of(' '), s.size()));
        s.erase(s.find_last_not_of(' ') + 1);
        for (const char c : s) {
            if (c < '0' || c > '7')
                return false;
            v = v * 8 + static_cast<std::uint64_t>(c - '0');
        }
        return true;
    }
    bool collect(const unsigned char* data, std::size_t n) {
        if (kind_ != Kind::Skip)
            text_.append(reinterpret_cast<const char*>(data), n);
        return true;
    }
    bool header() {
        if (ended_ || std::all_of(head_, head_ + sizeof head_, [](unsigned char c) { return c == 0; })) {
            ended_ = true;
            return true;
        }
        std::uint64_t size = 0, mode = 0, sum = 0, made = 0;
        for (std::size_t i = 0; i < sizeof head_; ++i)
            made += i >= 148 && i < 156 ? ' ' : head_[i];
        if (!octal(148, 8, sum) || sum != made || !octal(124, 12, size) || !octal(100, 8, mode))
            return false;
        const char type = static_cast<char>(head_[156]);
        std::string name = field(0, 100), target = field(157, 100);
        if (field(257, 6) == "ustar" && head_[345] != 0)
            name = field(345, 155) + "/" + name;
        text_.clear();
        left_ = size;
        pad_ = static_cast<std::size_t>((512 - size % 512) % 512);
        if (type == 'L' || type == 'K' || type == 'x' || type == 'g') {
            kind_ = type == 'L' ? Kind::LongName : type == 'K' ? Kind::LongLink : type == 'x' ? Kind::Pax : Kind::Skip;
            return size <= 64 * 1024 && (size != 0 || entryDone());
        }
        if (!name_.empty())
            name = std::move(name_);
        if (!target_.empty())
            target = std::move(target_);
        name_.clear();
        target_.clear();
        while (name.rfind("./", 0) == 0)
            name.erase(0, 2);
        if (type == '5')
            return size == 0;
        if (type == '2')
            return size == 0 && to_.link(name, target);
        kind_ = Kind::File;
        return (type == '0' || type == 0) && to_.begin(name, static_cast<unsigned>(mode)) && (size != 0 || entryDone());
    }
    bool entryDone() {
        switch (kind_) {
        case Kind::File:
            return to_.end();
        case Kind::LongName:
            name_ = text_.c_str();
            return true;
        case Kind::LongLink:
            target_ = text_.c_str();
            return true;
        case Kind::Pax:
            return pax();
        case Kind::Skip:
            break;
        }
        return true;
    }
    // "<length> <key>=<value>\n", the length counting itself. A size given here has no place in a package this small.
    bool pax() {
        for (std::size_t at = 0; at < text_.size();) {
            const std::size_t space = text_.find(' ', at);
            const std::size_t n = static_cast<std::size_t>(std::strtoul(text_.c_str() + at, nullptr, 10));
            if (space == std::string::npos || n > text_.size() - at || at + n <= space + 1 || text_[at + n - 1] != '\n')
                return false;
            const std::string record = text_.substr(space + 1, at + n - 1 - (space + 1));
            const std::size_t equals = record.find('=');
            const std::string key = record.substr(0, equals);
            if (equals == std::string::npos || key == "size")
                return false;
            if (key == "path")
                name_ = record.substr(equals + 1);
            else if (key == "linkpath")
                target_ = record.substr(equals + 1);
            at += n;
        }
        return true;
    }

    Unpacker& to_;
    unsigned char head_[512] = {};
    std::size_t have_ = 0, pad_ = 0;
    std::uint64_t left_ = 0;
    Kind kind_ = Kind::Skip;
    bool ended_ = false;
    std::string text_, name_, target_;
};

InstallResult unpackTar(const ZipSource& source, Unpacker& to, const fs::path& staging) {
    unsigned char size[4] = {};
    if (source.size < 18 || source.read(source.size - 4, size, 4) != 4)
        return InstallResult::BadPackage;
    const std::uint64_t total = size[0] | size[1] << 8 | size[2] << 16 | static_cast<std::uint64_t>(size[3]) << 24;
    std::error_code ec;
    if (const fs::space_info s = fs::space(staging, ec); !ec && s.available < total + kSpareSpace)
        return InstallResult::NoSpace;
    TarReader tar(to);
    const ZipStatus s = gzipUnpack(source, kMaxUnpacked, [&](const void* data, std::size_t n) {
        return tar.feed(static_cast<const unsigned char*>(data), n);
    });
    if (to.result() != InstallResult::Ok)
        return to.result();
    return s == ZipStatus::Ok && tar.whole() ? to.finish() : InstallResult::BadPackage;
}

// A rename that replaces what is at `to`. On Windows a scanner may hold a file that was just written, for a moment.
bool moveFile(const fs::path& from, const fs::path& to) {
#ifdef _WIN32
    for (int i = 0;; ++i) {
        if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        const DWORD e = GetLastError();
        if (i == 50 || (e != ERROR_SHARING_VIOLATION && e != ERROR_ACCESS_DENIED))
            return false;
        Sleep(100);
    }
#else
    return std::rename(from.c_str(), to.c_str()) == 0;
#endif
}

// `file` under a second name too, so that its first one is never missing: a file with two can be replaced on Windows even
// while it runs. Where there are no hard links it is moved there instead, and a read-only file cannot be replaced.
bool setAside(const fs::path& file, const fs::path& to) {
#ifdef _WIN32
    if (!(GetFileAttributesW(file.c_str()) & FILE_ATTRIBUTE_READONLY) &&
        CreateHardLinkW(to.c_str(), file.c_str(), nullptr))
        return true;
#else
    if (::link(file.c_str(), to.c_str()) == 0)
        return true;
#endif
    return moveFile(file, to);
}

bool sameFile(const fs::path& a, const fs::path& b) {
#ifdef _WIN32
    std::error_code ec;
    return fs::equivalent(a, b, ec) && !ec;
#else
    struct stat x, y;
    return lstat(a.c_str(), &x) == 0 && lstat(b.c_str(), &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
#endif
}

// One line of the plan: a file of the new version, or, with this before its name, one that only the old version has.
constexpr char kDropped = '*';

struct Spot {
    fs::path target, fresh, old;
    bool dropped;
    Spot(const Place& place, const std::string& line) : dropped(line[0] == kDropped) {
        const fs::path p = dataPathFromUtf8(line.c_str() + (dropped ? 1 : 0));
        target = place.root / p;
        fresh = place.staging() / "new" / p;
        old = place.staging() / "old" / p;
    }
};

// Whether nothing holds the file back. The old one leaves its place only when the new one can follow.
bool movable([[maybe_unused]] const fs::path& file) {
#ifdef _WIN32
    const HANDLE h = CreateFileW(file.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(h);
#endif
    return true;
}

bool moveIn(const Spot& s) {
    std::error_code ec;
    if (fs::is_directory(fs::symlink_status(s.target, ec)))
        return false;
    fs::create_directories(s.target.parent_path(), ec);
    if (ec)
        return false;
    if (present(s.target)) {
        fs::create_directories(s.old.parent_path(), ec);
        if (ec || !(s.dropped ? moveFile(s.target, s.old) : setAside(s.target, s.old)))
            return false;
    }
    if (s.dropped || moveFile(s.fresh, s.target))
        return true;
    // Some disks, and a file another program has open, allow the link but not the replacing: away with it, as without links.
    return present(s.old) && present(s.target) && movable(s.fresh) && fs::remove(s.old, ec) &&
           moveFile(s.target, s.old) && moveFile(s.fresh, s.target);
}

// A file is in place when it is gone from new/. Each step leaves a state this can start from again.
bool moveBack(const Spot& s) {
    const bool hadOld = present(s.old);
    if (s.dropped)
        return !hadOld || moveFile(s.old, s.target);
    if (!present(s.fresh) && present(s.target) && !setAside(s.target, s.fresh))
        return false;
    std::error_code ec;
    // A file the old version did not have still has its first name.
    if (!hadOld)
        return !sameFile(s.fresh, s.target) || fs::remove(s.target, ec);
    // The new one never came: only the second name goes, now or when the folder is emptied.
    if (sameFile(s.old, s.target)) {
        fs::remove(s.old, ec);
        return true;
    }
    // As in moveIn(); what is at the target has its second name in new/.
    return moveFile(s.old, s.target) || (present(s.fresh) && fs::remove(s.target, ec) && moveFile(s.old, s.target));
}

bool readNames(const fs::path& list, std::vector<std::string>& names) {
    const File f = openFile(list, "rb");
    if (!f)
        return false;
    std::string text;
    char buffer[4096];
    for (std::size_t n; (n = std::fread(buffer, 1, sizeof buffer, f.get())) > 0;)
        text.append(buffer, n);
    for (std::size_t from = 0; from < text.size();) {
        const std::size_t end = text.find('\n', from);
        if (end == std::string::npos)
            return false;
        names.push_back(text.substr(from, end - from));
        const std::string name = names.back().substr(names.back()[0] == kDropped ? 1 : 0);
        if (!safeName(name) || playerName(name))
            return false;
        from = end + 1;
    }
    return !names.empty();
}

// What the last update installed, for the next one: a version does not say what the one before it had.
fs::path installedList(const Place& place) {
    return place.root / ".aom_files";
}

// `files` with what the new version no longer has before the program, its last line.
bool makePlan(const Place& place, std::vector<std::string>& plan) {
    if (!readNames(place.staging() / "files", plan))
        return false;
    std::set<std::string> stays;
    for (const std::string& n : plan)
        stays.insert(lower(n));
    std::vector<std::string> before, dropped;
    if (readNames(installedList(place), before))
        for (const std::string& n : before) {
            std::error_code ec;
            const fs::file_status s = fs::symlink_status(Spot(place, n).target, ec);
            if (droppable(n) && (fs::is_regular_file(s) || fs::is_symlink(s)) && stays.insert(lower(n)).second)
                dropped.push_back(kDropped + n);
        }
    plan.insert(plan.end() - 1, dropped.begin(), dropped.end());
    return writeNames(place.staging() / "files", plan) && moveFile(place.staging() / "files", place.staging() / "plan");
}

// The new version is in place. What fails here costs nothing but a file left over.
void finishPlan(const Place& place, const std::vector<std::string>& plan) {
    std::vector<std::string> names;
    std::error_code ec;
    for (const std::string& line : plan)
        if (line[0] != kDropped)
            names.push_back(line);
        else
            for (fs::path p = Spot(place, line).target.parent_path(); p != place.root && fs::remove(p, ec);)
                p = p.parent_path();
    if (writeNames(place.staging() / "installed", names))
        moveFile(place.staging() / "installed", installedList(place));
}

bool rollBack(const Place& place, const std::vector<std::string>& names) {
    bool ok = true;
    for (auto n = names.rbegin(); n != names.rend(); ++n)
        if (!moveBack(Spot(place, *n))) {
            std::fprintf(stderr, "[update] %s could not be put back\n", n->c_str());
            ok = false;
        }
    return ok;
}

// Everything but the lock, the plan first: without it the rest is only waste. On Windows the old program stays while the
// process that waits for the new one runs it. It leaves old/ even so: a later swap would take it for what it moved there
// itself, and put it back.
void emptyStaging(const Place& place) {
    std::error_code ec;
    fs::remove(place.staging() / "plan", ec);
    std::vector<fs::path> all;
    for (fs::directory_iterator it(place.staging(), ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename() != "lock")
            all.push_back(it->path());
    for (const fs::path& p : all)
        fs::remove_all(p, ec);
    const fs::path old = place.staging() / "old";
    if (!present(old))
        return;
    std::vector<fs::path> running;
    for (fs::recursive_directory_iterator it(old, ec), end; !ec && it != end; it.increment(ec))
        if (!it->is_directory(ec))
            running.push_back(it->path());
    int n = 0;
    for (const fs::path& p : running) {
        fs::path to;
        do
            to = place.staging() / ("left-" + std::to_string(n++));
        while (present(to));
        fs::rename(p, to, ec);
    }
    fs::remove_all(old, ec);
}

bool makeRunnable(const Place& place) {
    std::error_code ec;
    const fs::perms was = fs::status(place.appImage, ec).permissions();
    fs::permissions(place.package(), ec ? fs::perms(0755) : was | fs::perms::owner_exec | fs::perms::owner_read, ec);
    return !ec;
}

// Whether `program --list` ends with 0 before `until`. No window and no question of Windows' own, as about a missing DLL.
bool runList([[maybe_unused]] const fs::path& program, [[maybe_unused]] bool extracted, const std::atomic<bool>& cancel,
             std::chrono::steady_clock::time_point until) {
    [[maybe_unused]] const auto wait = [&] { return !cancel && std::chrono::steady_clock::now() < until; };
#ifdef _WIN32
    std::wstring command = L"\"" + program.wstring() + L"\" --list";
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    const UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    const BOOL started = CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                                        nullptr, nullptr, &si, &pi);
    SetErrorMode(mode);
    if (!started)
        return false;
    DWORD code = 1;
    while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT && wait())
        ;
    if (WaitForSingleObject(pi.hProcess, 0) != WAIT_OBJECT_0) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
    }
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
#elif defined(__ANDROID__)
    return true;
#else
    posix_spawn_file_actions_t files;
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_init(&files);
    posix_spawnattr_init(&attributes);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&files, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0);
    // A group of its own: an AppImage is more than one process.
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
    std::string path = program.string(), list = "--list";
    char* argv[] = {path.data(), list.data(), nullptr};
    std::string extract = std::string(kExtractAndRun) + "=1";
    std::vector<char*> env;
    for (char** e = environ; *e; ++e)
        env.push_back(*e);
    if (extracted)
        env.push_back(extract.data());
    env.push_back(nullptr);
    pid_t child = -1;
    const int error = posix_spawn(&child, path.c_str(), &files, &attributes, argv, env.data());
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&attributes);
    if (error != 0)
        return false;
    int status = 0;
    pid_t ended = 0;
    while ((ended = waitpid(child, &status, WNOHANG)) == 0 && wait())
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    if (ended == 0) {
        kill(-child, SIGKILL);
        waitpid(child, &status, 0);
        return false;
    }
    return ended == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

bool swapAppImage(const Place& place) {
    return makeRunnable(place) && moveFile(place.package(), place.appImage);
}

}  // namespace

// A folder somebody else made, or can write to where the game's own is closed to him, may hold a plan of his. A link may
// lead anywhere.
static bool ownStaging(const Place& place) {
#ifdef _WIN32
    const DWORD a = GetFileAttributesW(place.staging().c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat own, root;
    if (lstat(place.staging().c_str(), &own) != 0 || !S_ISDIR(own.st_mode) || own.st_uid != geteuid() ||
        stat(place.root.c_str(), &root) != 0)
        return false;
    // Some disks (exFAT, NTFS) have no modes: there everybody can write everything, the game too.
    const mode_t others = own.st_mode & (S_IWGRP | S_IWOTH);
    return others == 0 || (!(root.st_mode & S_ISVTX) && (root.st_mode & others) == others);
#endif
}

bool openStaging(const Place& place) {
#ifdef _WIN32
    CreateDirectoryW(place.staging().c_str(), nullptr);
#else
    mkdir(place.staging().c_str(), 0700);
#endif
    return ownStaging(place);
}

bool flushFile(std::FILE* f) {
    if (std::fflush(f) != 0)
        return false;
#ifdef _WIN32
    return FlushFileBuffers(reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(f)))) != 0;
#else
    return fsync(fileno(f)) == 0;
#endif
}

Place findPlace() {
    Place place;
#if defined(_WIN32)
    wchar_t exe[32768];
    const DWORD n = GetModuleFileNameW(nullptr, exe, 32768);
    if (n == 0 || n >= 32768)
        return place;
    const fs::path program(exe);
    if (lower(dataPathToUtf8(program.filename())) != kWindowsProgram)
        return place;
    place.layout = Layout::WindowsZip;
    place.root = program.parent_path();
#elif defined(__ANDROID__)
#if AOM_ANDROID_APK
    if (const char* const storage = SDL_AndroidGetInternalStoragePath(); storage && *storage) {
        place.layout = Layout::Android;
        place.root = storage;
    }
#endif
#elif defined(__linux__)
    std::error_code ec;
    const fs::path program = fs::read_symlink("/proc/self/exe", ec);
    if (ec || program.filename() != "awakening_of_mono")
        return place;
    // An AppImage started from another one inherits that one's variables, so the program has to be inside $APPDIR.
    const char *const image = std::getenv("APPIMAGE"), *const dir = std::getenv("APPDIR");
    if (image && *image && dir && *dir) {
        const fs::path mount = fs::canonical(dir, ec);
        const auto differ = std::mismatch(mount.begin(), mount.end(), program.begin(), program.end());
        if (!ec && differ.first == mount.end()) {
            const fs::path file = fs::canonical(image, ec);
            if (!ec && fs::is_regular_file(file, ec)) {
                place.layout = Layout::AppImage;
                place.appImage = file;
                place.root = file.parent_path();
                struct stat own, above;
                place.extracted = stat(mount.c_str(), &own) == 0 && stat(mount.parent_path().c_str(), &above) == 0 &&
                                  own.st_dev == above.st_dev;
            }
            return place;
        }
    }
    const fs::path bin = program.parent_path(), root = bin.parent_path().parent_path();
    if (root / kLinuxProgram == program && fs::is_regular_file(root / "AppRun", ec)) {
        place.layout = Layout::LinuxTree;
        place.root = root;
    }
#endif
    return place;
}

const char* packageKey(const Place& place) {
#if defined(__aarch64__) || defined(_M_ARM64)
    constexpr bool kArm = true;
#else
    constexpr bool kArm = false;
#endif
    switch (place.layout) {
    case Layout::WindowsZip:
        return "windows-x86_64-zip";
    case Layout::LinuxTree:
        return kArm ? "linux-aarch64-targz" : "linux-x86_64-targz";
    case Layout::AppImage:
        return kArm ? "linux-aarch64-appimage" : "linux-x86_64-appimage";
    case Layout::Android:
        return "android-arm64-apk";
    case Layout::None:
        break;
    }
    return "";
}

StagingLock::StagingLock(const Place& place) {
    const fs::path p = place.staging() / "lock";
#ifdef _WIN32
    const HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h != INVALID_HANDLE_VALUE)
        file_ = reinterpret_cast<std::intptr_t>(h);
#else
    const int fd = ::open(p.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    // recoverInstall() may have removed the file between the two calls: a lock on it would hold nobody off.
    struct stat own, named;
    if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0 && fstat(fd, &own) == 0 && lstat(p.c_str(), &named) == 0 &&
        own.st_ino == named.st_ino)
        file_ = fd;
    else if (fd >= 0)
        close(fd);
#endif
}

StagingLock::~StagingLock() {
    if (!held())
        return;
#ifdef _WIN32
    CloseHandle(reinterpret_cast<HANDLE>(file_));
#else
    close(static_cast<int>(file_));
#endif
}

bool StagingLock::held() const {
    return file_ != -1;
}

std::uint64_t roomNeeded(const Place& place, std::uint64_t packageSize) {
    // 1.0.0's archives unpack to twice their size; Android's installer makes a copy of its own.
    return packageSize * (place.layout == Layout::AppImage ? 1 : 3) + kSpareSpace;
}

InstallResult prepareStaging(const Place& place, std::uint64_t packageSize) {
    std::error_code ec;
    // On another system the folder may be there, and be readable only.
    if (!openStaging(place) || !dataFolderWritable(place.root) || !dataFolderWritable(place.staging()))
        return InstallResult::NotWritable;
#ifdef _WIN32
    SetFileAttributesW(place.staging().c_str(), FILE_ATTRIBUTE_HIDDEN);
#endif
    emptyStaging(place);
    if (present(place.staging() / "old"))
        return InstallResult::Busy;
    const fs::space_info s = fs::space(place.staging(), ec);
    return !ec && s.available < roomNeeded(place, packageSize) ? InstallResult::NoSpace : InstallResult::Ok;
}

void clearStaging(const Place& place) {
    emptyStaging(place);
}

std::string fileSha256(const fs::path& file, const std::atomic<bool>& cancel) {
    const File f = openFile(file, "rb");
    if (!f)
        return {};
    mbedtls_sha256_context c;
    mbedtls_sha256_init(&c);
    mbedtls_sha256_starts(&c, 0);
    std::vector<unsigned char> buffer(1024 * 1024);
    for (std::size_t n; !cancel && (n = std::fread(buffer.data(), 1, buffer.size(), f.get())) > 0;)
        mbedtls_sha256_update(&c, buffer.data(), n);
    unsigned char hash[32];
    mbedtls_sha256_finish(&c, hash);
    mbedtls_sha256_free(&c);
    if (cancel || std::ferror(f.get()))
        return {};
    std::string hex;
    for (const unsigned char b : hash) {
        hex += "0123456789abcdef"[b >> 4];
        hex += "0123456789abcdef"[b & 15];
    }
    return hex;
}

InstallResult unpackPackage(const Place& place, const std::atomic<bool>& cancel) {
    if (place.layout == Layout::Android)
        return InstallResult::Ok;
    std::shared_ptr<std::FILE> f(dataOpen(place.package(), "rb"), [](std::FILE* p) {
        if (p)
            std::fclose(p);
    });
    if (!f)
        return InstallResult::Failed;
    if (place.layout == Layout::AppImage) {
        static const unsigned char kElf[4] = {0x7F, 'E', 'L', 'F'}, kType2[3] = {'A', 'I', 2};
        unsigned char head[11] = {};
        const bool image = std::fread(head, 1, sizeof head, f.get()) == sizeof head &&
                           std::memcmp(head, kElf, sizeof kElf) == 0 &&
                           std::memcmp(head + 8, kType2, sizeof kType2) == 0;
        return image ? InstallResult::Ok : InstallResult::BadPackage;
    }
    std::error_code ec;
    fs::remove_all(place.staging() / "new", ec);
    fs::create_directory(place.staging() / "new", ec);
    if (ec)
        return InstallResult::Failed;
    const ZipSource source = zipFileSource(f);
    if (!source.read)
        return InstallResult::Failed;
    Unpacker to(place, cancel);
    return place.layout == Layout::WindowsZip ? unpackZip(source, to, cancel, place.staging())
                                              : unpackTar(source, to, place.staging());
}

InstallResult tryProgram(const Place& place, const std::atomic<bool>& cancel, int ms) {
    const fs::path fresh = place.staging() / "new";
    const fs::path program = place.layout == Layout::AppImage    ? place.package()
                             : place.layout == Layout::LinuxTree ? fresh / "AppRun"
                                                                 : fresh / kWindowsProgram;
    if (place.layout == Layout::AppImage && !makeRunnable(place))
        return InstallResult::Failed;
    const bool runs =
        runList(program, place.extracted, cancel, std::chrono::steady_clock::now() + std::chrono::milliseconds(ms));
    if (!runs && !cancel)
        std::fprintf(stderr, "[update] the new version does not run on this system\n");
    return cancel ? InstallResult::Cancelled : runs ? InstallResult::Ok : InstallResult::Failed;
}

InstallResult swapFiles(const Place& place, const std::string& sha256, const std::function<void(int)>& moved) {
    if (!ownStaging(place))
        return InstallResult::Failed;
    if (place.layout == Layout::AppImage) {
        if (fileSha256(place.package(), std::atomic<bool>(false)) != sha256 || !swapAppImage(place)) {
            emptyStaging(place);
            openFile(place.staging() / "failed", "wb");
            return InstallResult::Failed;
        }
        emptyStaging(place);
        return InstallResult::Ok;
    }
    std::vector<std::string> names;
    if ((place.layout != Layout::WindowsZip && place.layout != Layout::LinuxTree))
        return InstallResult::Failed;
    if (present(place.staging() / "old") || !makePlan(place, names)) {
        emptyStaging(place);
        openFile(place.staging() / "failed", "wb");
        return InstallResult::Failed;
    }
    bool ok = true;
    for (std::size_t i = 0; ok && i < names.size(); ++i) {
        ok = moveIn(Spot(place, names[i]));
        if (!ok)
            std::fprintf(stderr, "[update] %s could not be replaced\n", names[i].c_str());
        else if (moved)
            moved(static_cast<int>(i));
    }
    if (!ok) {
        // With a file that will not go back, the plan stays and the next start tries again.
        if (rollBack(place, names))
            emptyStaging(place);
        openFile(place.staging() / "failed", "wb");
        return InstallResult::Failed;
    }
    finishPlan(place, names);
    emptyStaging(place);
    return InstallResult::Ok;
}

bool recoverInstall(const Place& place) {
    std::error_code ec;
    if (place.layout == Layout::None || !ownStaging(place))
        return true;
    bool ok = true;
    {
        const StagingLock lock(place);
        if (!lock.held())
            return true;
        ok = !present(place.staging() / "failed");
        std::vector<std::string> names;
        // One rename puts an AppImage in place, so there is never anything to take back.
        if (place.layout != Layout::AppImage && present(place.staging() / "plan")) {
            if (!readNames(place.staging() / "plan", names)) {
                std::fprintf(stderr, "[update] the plan of an interrupted update is unreadable\n");
                return false;
            }
            if (std::any_of(names.begin(), names.end(),
                            [&](const std::string& n) { return present(Spot(place, n).fresh); })) {
                std::fprintf(stderr, "[update] an interrupted update is taken back\n");
                ok = false;
                if (!rollBack(place, names))
                    return false;
            } else {
                finishPlan(place, names);
            }
        }
        emptyStaging(place);
#ifndef _WIN32
        // While it is held; Windows removes it when it is let go.
        unlink((place.staging() / "lock").c_str());
#endif
    }
    fs::remove(place.staging(), ec);
    return ok;
}

}  // namespace update
}  // namespace platform
}  // namespace kernel
