#pragma once
// The game's updater (no PS2 equivalent): looks for a newer release, downloads it and puts it in place. Every call
// returns at once and may come from any thread or game fiber; the work is on a thread of its own. The menu asks for
// status() once a frame and shows it. The texts are the menu's.
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "update_install_backend.h"
#include "update_manifest_backend.h"

namespace kernel {
namespace platform {
namespace update {

enum class Channel { Stable, PreRelease };

enum class State {
    Idle,
    Checking,
    UpToDate,              // also when the newest release has no update.json
    Available,             // startDownload(), or the page when release->inGame is false
    Downloading,           // done and total; cancel() leads back to Available
    Verifying,             // checks and unpacks; cancel() as above
    Ready,                 // installAndRestart()
    WaitingForPermission,  // Android, before Downloading: the system's page that lets the game install apps is open
    WaitingForInstaller,   // Android: the system asks the player; its No, or cancel(), leads back to Ready
    Failed,                // `fail` says why; what `release` and `downloaded` allow can be tried again
};

enum class Fail {
    None,
    Offline,      // no connection, or it broke off
    Untrusted,    // the server's certificate does not hold (a wrong clock does that too)
    Server,       // an answer that is no release
    Signature,    // the release is not signed with the game's key
    NewerFormat,  // only a newer version of the game can read it: the page
    Damaged,      // the download is not what was signed
    NoSpace,
    NotWritable,  // the game's folder cannot be changed: the page
    NoPackage,    // nothing in the release fits this copy of the game: the page
    Busy,         // another running copy of the game is updating
    NotAllowed,   // Android: the player did not let the game install apps
    Install,      // could not be put in place; the installed version is unchanged
};

struct Release {
    std::string version, date, notes, page;  // notes: Markdown
    std::uint64_t size = 0, room = 0;        // bytes: the download, and the free space an update needs
    bool prerelease = false;
    bool inGame = false;  // false: only the page can help, `why` says why
    Fail why = Fail::None;
};

struct Status {
    State state = State::Idle;
    Fail fail = Fail::None;
    std::shared_ptr<const Release> release;  // from Available on
    std::uint64_t done = 0, total = 0;
    bool automatic = false;   // the check was not asked for by the player
    bool downloaded = false;  // installAndRestart() may be called, also after a failure
    bool mustAllow = false;   // Android: startDownload() opens the page that lets the game install apps first
};

// False: this build has no updates (a developer's build, or no real key in the list) and never sends anything.
bool enabled();
// The version that runs, as releases are named: "1.0.0".
std::string runningVersion();
Status status();
// False: not now. An automatic check runs only in an official release that a person started.
bool startCheck(bool automatic, Channel channel);
bool startDownload();
void cancel();
// Desktop: the game closes, and main() swaps the files and starts it again. Android: the system's installer opens.
bool installAndRestart();
// Where every release can be downloaded by hand.
const char* releasesPage();

// --- main() ---
void boot();
bool restartRequested();
void shutdown();
// After the whole shutdown and a restartRequested(). False: the old version is back in place.
bool swapNow();
// What starts the game: AppRun or the AppImage on Linux.
std::filesystem::path programToStart();

// What boot() works out by itself; a test gives its own.
struct Config {
    bool on = false, automatic = false, loopbackHttp = false;
    std::string stable, tagged, list;  // folder of the newest release, of a tag's ("<tagged><tag>/"), GitHub's list
    PublicKeys keys;
    std::string version;
    Place place;
};
void bootWith(const Config& config);

}  // namespace update
}  // namespace platform
}  // namespace kernel
