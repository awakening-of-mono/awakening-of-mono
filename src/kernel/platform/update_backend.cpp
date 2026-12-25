#include "update_backend.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

#include "data_location_backend.h"
#include "detached_worker_backend.h"
#include "update_http_backend.h"
#include "version_backend.h"

#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <SDL.h>
#include <jni.h>

#include "android_shell_backend.h"
#endif

// 1 in an official release (AOM_BUILD_KIND=release): nothing in the environment changes where it looks or what it trusts.
#ifndef AOM_OFFICIAL_RELEASE
#define AOM_OFFICIAL_RELEASE 0
#endif

namespace kernel {
namespace platform {
namespace update {

namespace fs = std::filesystem;

namespace {

#define AOM_RELEASES "https://github.com/awakening-of-mono/awakening-of-mono/releases"
constexpr const char* kReleaseList =
    "https://api.github.com/repos/awakening-of-mono/awakening-of-mono/releases?per_page=30";
constexpr std::uint64_t kMaxList = 8 * 1024 * 1024;
constexpr int kMaxTags = 5;
constexpr int kAnswerMs = 60000;  // for all of update.json, its signature or the list; a package may take hours

struct Core {
    std::mutex m;
    std::condition_variable ended;
    Config config;
    Version running;
    Status status;
    ManifestFile file;
    std::atomic<bool> cancel{false};
    bool working = false, restart = false;
    std::unique_ptr<StagingLock> lock;
};
// Never freed: a worker may outlive main().
Core& core() {
    static Core* const c = new Core;
    return *c;
}

void set(State state, Fail fail = Fail::None) {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    c.status.state = state;
    c.status.fail = fail;
}

// With c.m held and no worker running.
void work(Core& c, State state, void (*job)()) {
    c.working = true;
    c.cancel = false;
    c.status.state = state;
    c.status.fail = Fail::None;
    ++detachedWorkers();
    std::thread([job] {
        job();
        Core& k = core();
        {
            const std::lock_guard<std::mutex> hold(k.m);
            k.working = false;
            k.ended.notify_all();
        }
        --detachedWorkers();
    }).detach();
}

Fail failOf(HttpResult r) {
    switch (r) {
    case HttpResult::Untrusted:
        return Fail::Untrusted;
    case HttpResult::Status:
    case HttpResult::TooLarge:
    case HttpResult::Refused:
        return Fail::Server;
    default:
        return Fail::Offline;
    }
}
Fail failOf(InstallResult r) {
    switch (r) {
    case InstallResult::NotWritable:
        return Fail::NotWritable;
    case InstallResult::NoSpace:
        return Fail::NoSpace;
    case InstallResult::BadPackage:
        return Fail::Damaged;
    case InstallResult::Busy:
        return Fail::Busy;
    default:
        return Fail::Install;
    }
}

HttpResult fetch(const std::string& url, std::uint64_t max, std::string& out, int& status) {
    Core& c = core();
    out.clear();
    HttpRequest r;
    r.url = url;
    r.maxBytes = max;
    r.totalMs = kAnswerMs;
    r.loopbackHttp = c.config.loopbackHttp;
    r.write = [&out](const void* data, std::size_t n) {
        out.append(static_cast<const char*>(data), n);
        return true;
    };
    const HttpResult result = httpGet(r, c.cancel, status);
    if (result != HttpResult::Ok && result != HttpResult::Cancelled)
        std::fprintf(stderr, "[update] %s: failed (%d, status %d)\n", url.c_str(), static_cast<int>(result), status);
    return result;
}

struct Fetched {
    HttpResult http = HttpResult::Offline;
    int status = 0;
    Fail fail = Fail::None;
    bool none = false;  // the release has no update.json, as 1.0.0
    Manifest manifest;
};

// update.json of one release, its signature checked before a byte of it is read. `tag`: the release that was asked for, ""
// for the newest one.
Fetched fetchManifest(const std::string& folder, const std::string& tag) {
    Fetched f;
    // A release published between the two requests gives the parts of two different ones: once more settles it.
    for (int i = 0; i < 2; ++i) {
        std::string json, signature;
        f.http = fetch(folder + "update.json", kMaxManifestSize, json, f.status);
        f.none = f.http == HttpResult::Status && f.status == 404;
        if (f.http == HttpResult::Ok)
            f.http = fetch(folder + "update.json.sig", kSignatureSize, signature, f.status);
        if (f.http != HttpResult::Ok) {
            f.fail = failOf(f.http);
            return f;
        }
        if (!signatureValid(core().config.keys, json, signature)) {
            f.fail = Fail::Signature;
            continue;
        }
        const ManifestResult r = parseManifest(json, f.manifest);
        f.fail = r == ManifestResult::Ok            ? Fail::None
                 : r == ManifestResult::NewerFormat ? Fail::NewerFormat
                                                    : Fail::Server;
        // An old manifest has a good signature too.
        if (f.fail == Fail::None && !tag.empty() && f.manifest.tag != tag)
            f.fail = Fail::Server;
        return f;
    }
    std::fprintf(stderr, "[update] the signature of update.json does not hold\n");
    return f;
}

Fetched fetchNewest(Channel channel) {
    Core& c = core();
    if (channel == Channel::PreRelease) {
        std::string list;
        std::vector<std::string> tags;
        int status = 0;
        const HttpResult r = fetch(c.config.list, kMaxList, list, status);
        // GitHub answers a limited number of these an hour for one address; the newest full release has no such limit.
        if (r == HttpResult::Ok && parseReleaseTags(list, tags)) {
            for (std::size_t i = 0; i < tags.size() && i < kMaxTags; ++i) {
                Version v;
                if (!parseVersion(tags[i], v) || compareVersions(v, c.running) <= 0)
                    break;
                Fetched f = fetchManifest(c.config.tagged + tags[i] + "/", tags[i]);
                if (!f.none)
                    return f;
            }
            Fetched f;
            f.none = true;
            return f;
        }
        if (r != HttpResult::Status) {
            Fetched f;
            f.http = r;
            f.fail = r == HttpResult::Ok ? Fail::Server : failOf(r);
            return f;
        }
    }
    return fetchManifest(c.config.stable, "");
}

std::shared_ptr<const Release> describe(const Manifest& m, ManifestFile& file) {
    const Core& c = core();
    auto r = std::make_shared<Release>();
    r->version = m.version;
    r->date = m.date;
    r->notes = m.notes;
    r->page = urlAllowed(m.page, false) ? m.page : releasesPage();
    r->prerelease = m.prerelease;
    const auto at = m.files.find(packageKey(c.config.place));
    if (at == m.files.end() || !urlAllowed(at->second.url, c.config.loopbackHttp)) {
        r->why = Fail::NoPackage;
        return r;
    }
    file = at->second;
    r->size = file.size;
    r->room = roomNeeded(c.config.place, file.size);
    if (!dataFolderWritable(c.config.place.root))
        r->why = Fail::NotWritable;
    r->inGame = r->why == Fail::None;
    return r;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
bool installsAllowed();
#else
bool installsAllowed() {
    return true;
}
#endif

template <Channel channel> void check() {
    Core& c = core();
    const Fetched f = fetchNewest(channel);
    if (c.cancel)
        return set(State::Idle);
    if (!f.none && f.fail != Fail::None)
        return set(State::Failed, f.fail);
    Version v;
    const bool newer = !f.none && parseVersion(f.manifest.version, v) && compareVersions(v, c.running) > 0 &&
                       (channel == Channel::PreRelease || !f.manifest.prerelease);
    if (!newer)
        return set(State::UpToDate);
    ManifestFile file;
    auto release = describe(f.manifest, file);
    std::fprintf(stderr, "[update] %s is available (%s)\n", release->version.c_str(),
                 release->inGame ? "in the game" : "on its page only");
    const bool mustAllow = release->inGame && !installsAllowed();
    const std::lock_guard<std::mutex> hold(c.m);
    c.status.mustAllow = mustAllow;
    c.status.release = std::move(release);
    c.status.total = file.size;
    c.file = std::move(file);
    c.status.state = State::Available;
}

fs::path versionFile(const Place& place) {
    return place.staging() / "version";
}

HttpResult downloadPackage(const ManifestFile& file, const fs::path& to, Fail& fail) {
    Core& c = core();
    std::FILE* const f = dataOpen(to, "wb");
    if (!f) {
        fail = Fail::NotWritable;
        return HttpResult::Stopped;
    }
    HttpRequest r;
    r.url = file.url;
    r.maxBytes = file.size;
    r.loopbackHttp = c.config.loopbackHttp;
    r.write = [&](const void* data, std::size_t n) {
        if (std::fwrite(data, 1, n, f) != n)
            return false;
        const std::lock_guard<std::mutex> hold(c.m);
        c.status.done += n;
        return true;
    };
    int status = 0;
    const HttpResult result = httpGet(r, c.cancel, status);
    const bool flushed = flushFile(f);
    std::fclose(f);
    if (result == HttpResult::TooLarge)
        fail = Fail::Damaged;
    else if (result == HttpResult::Stopped || (result == HttpResult::Ok && !flushed))
        fail = Fail::NoSpace;
    else if (result != HttpResult::Ok)
        fail = failOf(result);
    if (fail != Fail::None && result != HttpResult::Cancelled)
        std::fprintf(stderr, "[update] the download failed (%d, status %d)\n", static_cast<int>(result), status);
    return result;
}

// The staging folder is empty again unless the download is complete and right.
Fail getPackage(const ManifestFile& file, const std::string& version) {
    Core& c = core();
    const Place& place = c.config.place;
    std::error_code ec;
    c.lock.reset();
    if (!openStaging(place))
        return Fail::NotWritable;
    c.lock = std::make_unique<StagingLock>(place);
    if (!c.lock->held())
        return dataFolderWritable(place.staging()) ? Fail::Busy : Fail::NotWritable;
    // Android may have ended the app after the download, when the player let it install apps.
    const bool kept = place.layout == Layout::Android && fs::file_size(place.package(), ec) == file.size && !ec &&
                      fileSha256(place.package(), c.cancel) == file.sha256;
    if (!kept) {
        if (c.cancel)
            return Fail::None;
        if (const InstallResult r = prepareStaging(place, file.size); r != InstallResult::Ok)
            return failOf(r);
        Fail fail = Fail::None;
        downloadPackage(file, place.package(), fail);
        if (c.cancel || fail != Fail::None)
            return fail;
        set(State::Verifying);
        const std::uint64_t size = fs::file_size(place.package(), ec);
        if (ec || size < file.size)
            return Fail::Offline;
        if (size != file.size || fileSha256(place.package(), c.cancel) != file.sha256)
            return Fail::Damaged;
    }
    set(State::Verifying);
    if (const InstallResult r = unpackPackage(place, c.cancel); r != InstallResult::Ok)
        return failOf(r);
    if (place.layout == Layout::Android)
        if (std::FILE* const f = dataOpen(versionFile(place), "wb")) {
            std::fputs(version.c_str(), f);
            std::fclose(f);
        }
    if (place.layout != Layout::Android)
        if (const InstallResult r = tryProgram(place, c.cancel); r != InstallResult::Ok)
            return failOf(r);
    return Fail::None;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// AomActivity's static methods, from the worker thread: Java on a game fiber aborts the app.
struct Java {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jclass cls = nullptr;
    Java() {
        jobject const activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
        if (activity)
            cls = env->GetObjectClass(activity);
    }
    // -1 when the call itself fails.
    int call(const char* name, const char* argument = nullptr) {
        if (cls == nullptr)
            return -1;
        jmethodID const id = env->GetStaticMethodID(cls, name, argument ? "(Ljava/lang/String;)I" : "()I");
        jint r = -1;
        if (id != nullptr) {
            jstring const s = argument ? env->NewStringUTF(argument) : nullptr;
            r = argument ? env->CallStaticIntMethod(cls, id, s) : env->CallStaticIntMethod(cls, id);
            if (s)
                env->DeleteLocalRef(s);
        }
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
            return -1;
        }
        return r;
    }
};

// Each of these answers 0 while the player has not decided, then one of Updater.java's results.
enum JavaResult { kWaiting = 0, kDone = 1, kRefused = 2, kNoSpace = 3 };

int waitFor(Java& java, const char* question) {
    int r = kWaiting;
    while (!core().cancel && (r = java.call(question)) == kWaiting)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return r;
}

bool installsAllowed() {
    return Java().call("updateAllowed") != kRefused;
}

// None: the game may install apps, or cancel() was called.
Fail askPermission(Java& java) {
    int r = java.call("updateAskPermission");
    if (r == kWaiting)
        r = waitFor(java, "updatePermission");
    {
        const std::lock_guard<std::mutex> hold(core().m);
        core().status.mustAllow = r != kDone;
    }
    return core().cancel || r == kDone ? Fail::None : r == kRefused ? Fail::NotAllowed : Fail::Install;
}
#endif

void download() {
    Core& c = core();
    ManifestFile file;
    std::string version;
    {
        const std::lock_guard<std::mutex> hold(c.m);
        file = c.file;
        version = c.status.release->version;
    }
    Fail fail = Fail::None;
#if defined(__ANDROID__) && AOM_ANDROID_APK
    {
        Java java;
        fail = askPermission(java);
    }
    if (!c.cancel && fail == Fail::None)
        set(State::Downloading);
#endif
    if (!c.cancel && fail == Fail::None)
        fail = getPackage(file, version);
    if (c.cancel || fail != Fail::None) {
        if (c.lock && c.lock->held())
            clearStaging(c.config.place);
        c.lock.reset();
        return c.cancel ? set(State::Available) : set(State::Failed, fail);
    }
    std::fprintf(stderr, "[update] %s is ready to install\n", version.c_str());
    const std::lock_guard<std::mutex> hold(c.m);
    c.status.downloaded = true;
    c.status.state = State::Ready;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
void install() {
    Core& c = core();
    Java java;
    const Fail fail = askPermission(java);
    if (c.cancel || fail != Fail::None)
        return c.cancel ? set(State::Ready) : set(State::Failed, fail);
    set(State::WaitingForInstaller);
    int r = java.call("updateInstall", c.config.place.package().c_str());
    // Android ends the game to replace it. The system's question only covers the game, which gets no background event
    // from it, and the next start would take the end for a crash.
    std::fprintf(stderr, "%s\n", kAndroidLogBackground);
    while (!c.cancel && r == kWaiting) {
        ::kernel::debug::noteRunBackground(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        r = java.call("updateInstalled");
    }
    ::kernel::debug::noteRunBackground(false);
    std::fprintf(stderr, "%s\n", kAndroidLogForeground);
    if (c.cancel) {
        java.call("updateAbandon");
        return set(State::Ready);
    }
    // On success Android ends this process before an answer comes.
    if (r == kDone || r == kRefused)
        return set(State::Ready);
    set(State::Failed, r == kNoSpace ? Fail::NoSpace : Fail::Install);
}
#endif

#if !AOM_OFFICIAL_RELEASE
bool parseKey(const char* hex, PublicKey& key) {
    if (!hex || std::strlen(hex) != 64)
        return false;
    for (int i = 0; i < 32; ++i) {
        unsigned v = 0;
        if (std::sscanf(hex + 2 * i, "%2x", &v) != 1)
            return false;
        key[static_cast<std::size_t>(i)] = static_cast<unsigned char>(v);
    }
    return true;
}

// AOM_UPDATE_AUTORUN=check, download or install: a run without a menu goes that far by itself and logs each state.
void autorun(const std::string& upTo, Channel channel) {
    startCheck(false, channel);
    State last = State::Idle;
    for (;; std::this_thread::sleep_for(std::chrono::milliseconds(20))) {
        const Status s = status();
        if (s.state == last)
            continue;
        last = s.state;
        std::fprintf(stderr, "[update] autorun: state %d fail %d version %s\n", static_cast<int>(s.state),
                     static_cast<int>(s.fail), s.release ? s.release->version.c_str() : "-");
        if (s.state == State::Available && s.release->inGame && upTo != "check")
            startDownload();
        else if (s.state == State::Ready && upTo == "install" && !installAndRestart())
            return;
    }
}
#endif

}  // namespace

const char* releasesPage() {
    return AOM_RELEASES "/latest";
}

void bootWith(const Config& config) {
    Core& c = core();
    const bool recovered = config.place.layout == Layout::Android || recoverInstall(config.place);
    const std::lock_guard<std::mutex> hold(c.m);
    c.config = config;
    c.status = {};
    c.restart = false;
    c.config.on = config.on && anyKeyUsable(config.keys) && parseVersion(config.version, c.running);
    if (!recovered) {
        c.status.state = State::Failed;
        c.status.fail = Fail::Install;
    }
    if (config.place.layout == Layout::Android) {
        // A finished download is kept until its version, or a newer one, runs.
        std::error_code ec;
        std::string text;
        if (std::FILE* const f = dataOpen(versionFile(config.place), "rb")) {
            char buffer[160] = {};
            text.assign(buffer, std::fread(buffer, 1, sizeof buffer, f));
            std::fclose(f);
        }
        Version v;
        if (!c.config.on || !parseVersion(text, v) || compareVersions(v, c.running) <= 0)
            fs::remove_all(config.place.staging(), ec);
    }
}

void boot() {
    Config c;
    c.stable = AOM_RELEASES "/latest/download/";
    c.tagged = AOM_RELEASES "/download/";
    c.list = kReleaseList;
    c.keys = releaseKeys();
    c.version = AOM_VERSION_STRING;
    c.version.erase(0, c.version.rfind(' ') + 1);
    if (c.version.rfind('v', 0) == 0)
        c.version.erase(0, 1);
    c.place = findPlace();
#if AOM_OFFICIAL_RELEASE
    c.on = true;
    c.automatic = !std::getenv("AOM_HEADLESS") && !std::getenv("AOM_HIDDEN_WINDOW");
    bootWith(c);
#else
    // AOM_UPDATE_URL: a folder laid out as the releases are. AOM_UPDATE_KEY: its public key in hex. AOM_UPDATE_VERSION:
    // the version this build says it is. The environment only.
    PublicKey key{};
    const char* const url = std::getenv("AOM_UPDATE_URL");
    if (url && *url && parseKey(std::getenv("AOM_UPDATE_KEY"), key)) {
        c.keys = {key};
        const std::string base = url;
        c.on = c.automatic = c.loopbackHttp = true;
        c.stable = base + "/latest/download/";
        c.tagged = base + "/download/";
        c.list = base + "/api/releases";
        if (const char* const v = std::getenv("AOM_UPDATE_VERSION"); v && *v)
            c.version = v;
    }
    bootWith(c);
    if (const char* const upTo = std::getenv("AOM_UPDATE_AUTORUN"); upTo && *upTo && enabled()) {
        const bool pre = std::getenv("AOM_UPDATE_PRERELEASE") != nullptr;
        ++detachedWorkers();
        std::thread(autorun, std::string(upTo), pre ? Channel::PreRelease : Channel::Stable).detach();
        // Once: the version it starts has the same environment.
#ifdef _WIN32
        _putenv_s("AOM_UPDATE_AUTORUN", "");
#else
        unsetenv("AOM_UPDATE_AUTORUN");
#endif
    }
#endif
}

bool enabled() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    return c.config.on;
}

std::string runningVersion() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    return c.config.version;
}

Status status() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    return c.status;
}

bool startCheck(bool automatic, Channel channel) {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    if (!c.config.on || (automatic && !c.config.automatic) || c.working || c.status.downloaded)
        return false;
    c.status = {};
    c.status.automatic = automatic;
    work(c, State::Checking, channel == Channel::PreRelease ? &check<Channel::PreRelease> : &check<Channel::Stable>);
    return true;
}

bool startDownload() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    if (c.working || !c.status.release || !c.status.release->inGame || c.status.downloaded)
        return false;
    c.status.done = 0;
#if defined(__ANDROID__) && AOM_ANDROID_APK
    work(c, State::WaitingForPermission, &download);
#else
    work(c, State::Downloading, &download);
#endif
    return true;
}

void cancel() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    if (c.working)
        c.cancel = true;
}

bool installAndRestart() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    if (c.working || !c.status.downloaded)
        return false;
#if defined(__ANDROID__) && AOM_ANDROID_APK
    work(c, State::WaitingForPermission, &install);
#else
    c.restart = true;
#endif
    return true;
}

bool restartRequested() {
    Core& c = core();
    const std::lock_guard<std::mutex> hold(c.m);
    return c.restart;
}

bool swapNow() {
    Core& c = core();
    const InstallResult r = swapFiles(c.config.place, c.file.sha256);
    std::fprintf(stderr, "[update] %s\n", r == InstallResult::Ok ? "the new version is in place" : "not installed");
    // The run this one starts wants it.
    c.lock.reset();
#ifdef __linux__
    if (c.config.place.extracted)
        setenv(kExtractAndRun, "1", 1);
#endif
    return r == InstallResult::Ok;
}

fs::path programToStart() {
    const Place& p = core().config.place;
    return p.layout == Layout::AppImage    ? p.appImage
           : p.layout == Layout::LinuxTree ? p.root / "AppRun"
                                           : p.root / "awakening_of_mono.exe";
}

void shutdown() {
    Core& c = core();
    std::unique_lock<std::mutex> hold(c.m);
    c.cancel = true;
    // Long enough to take a half-made download away; the next start does it otherwise.
    c.ended.wait_for(hold, std::chrono::milliseconds(1000), [&] { return !c.working; });
    // This process may stay, waiting for a run without the update (modsRestart). Android keeps the download.
    if (c.working || c.restart || !c.lock || c.config.place.layout == Layout::Android)
        return;
    clearStaging(c.config.place);
    c.status.downloaded = false;
    c.lock.reset();
}

}  // namespace update
}  // namespace platform
}  // namespace kernel
