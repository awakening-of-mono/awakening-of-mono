#pragma once
// Putting a downloaded package in place of the installed one (no PS2 equivalent), so that whatever stops it (a full disk, a
// locked file, the power) leaves a game that starts. Everything happens in a staging folder beside the package's files:
//   package   the download
//   new/      it, unpacked; `files` lists it, the program last
//   plan      `files` under its new name, with what the new version no longer has: the swap has begun
//   old/      what the swap has moved out of the way; a swap begins without it
//   left-<n>  an old program that still runs
//   failed    the last swap was taken back
// Only files the new package holds are replaced, and files that an earlier update installed (`.aom_files` beside the
// package's) are removed when it has them no more. A package that names one of the player's folders is refused.
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace kernel {
namespace platform {
namespace update {

enum class Layout { None, WindowsZip, LinuxTree, AppImage, Android };

struct Place {
    Layout layout = Layout::None;
    std::filesystem::path root;      // the folder the package's files are in; Android: the app's storage
    std::filesystem::path appImage;  // the file to replace
    bool extracted = false;  // the AppImage runs from a copy of its files, not mounted (no FUSE): so must the new one
    std::filesystem::path staging() const { return root / ".aom_update"; }
    std::filesystem::path package() const { return staging() / "package"; }
};
// What makes an AppImage run extracted.
inline constexpr const char* kExtractAndRun = "APPIMAGE_EXTRACT_AND_RUN";
// Where this process was started from.
Place findPlace();
// The package's name in update.json.
const char* packageKey(const Place& place);

enum class InstallResult { Ok, NotWritable, NoSpace, BadPackage, Busy, Failed, Cancelled };

// Makes the staging folder. False: it cannot be made, or what is there may be somebody else's.
bool openStaging(const Place& place);

// One process at a time uses the staging folder. Held until destroyed.
class StagingLock {
public:
    explicit StagingLock(const Place& place);
    ~StagingLock();
    StagingLock(const StagingLock&) = delete;
    StagingLock& operator=(const StagingLock&) = delete;
    bool held() const;

private:
    std::intptr_t file_ = -1;
};

// The free space an update with a download of this size needs.
std::uint64_t roomNeeded(const Place& place, std::uint64_t packageSize);
// An empty staging folder with room for the download and what it unpacks to.
InstallResult prepareStaging(const Place& place, std::uint64_t packageSize);
void clearStaging(const Place& place);

// `package`'s SHA-256 as lower case hex, "" when it cannot be read or `cancel` is set.
std::string fileSha256(const std::filesystem::path& file, const std::atomic<bool>& cancel);
// Whether all of `f` has reached the disk.
bool flushFile(std::FILE* f);

InstallResult unpackPackage(const Place& place, const std::atomic<bool>& cancel);
// Runs the unpacked program with --list, which ends at once: a version that cannot start here (a missing library, a
// newer system needed) must not replace one that can.
InstallResult tryProgram(const Place& place, const std::atomic<bool>& cancel, int ms = 60000);

// Replaces the installed files; anything but Ok has put the old ones back. `sha256` is the package's: an AppImage is
// compared with it once more. `moved` is a test's, called after each file.
InstallResult swapFiles(const Place& place, const std::string& sha256, const std::function<void(int)>& moved = {});

// At the start, before any other file of the package is opened: ends what an earlier run began. False: an update did not
// go in and the old version is back.
bool recoverInstall(const Place& place);

}  // namespace update
}  // namespace platform
}  // namespace kernel
