#include "file_picker_backend.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <commdlg.h>
#include "../debug/freeze_watch.h"
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#endif
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <SDL.h>
#include <fcntl.h>
#include <jni.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include "mod_lua_backend.h"
#endif
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__APPLE__)
#include <unistd.h>
#include <cerrno>
#endif
#include "data_location_backend.h"

namespace kernel {
namespace platform {

static std::shared_ptr<std::FILE> sharedFile(std::FILE* f) {
    return {f, [](std::FILE* p) {
                if (p)
                    std::fclose(p);
            }};
}

PickResult openPickedFile(const std::string& path) {
    PickResult r;
    const std::filesystem::path p = dataPathFromUtf8(path.c_str());
    r.file = sharedFile(dataOpen(p, "rb"));
    r.kind = r.file ? PickKind::Picked : PickKind::Refused;
    r.path = path;
    r.name = dataPathToUtf8(p.filename());
    return r;
}

#if defined(_WIN32)

static PickResult pickWin(const char* title, void* owner, const wchar_t* filter) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    wchar_t wtitle[256] = {};
    MultiByteToWideChar(CP_UTF8, 0, title, -1, wtitle, 255);
    static wchar_t file[32768];
    file[0] = 0;
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof(o);
    o.hwndOwner = static_cast<HWND>(owner);
    o.lpstrFilter = filter;
    o.nFilterIndex = 1;
    o.lpstrFile = file;
    o.nMaxFile = sizeof(file) / sizeof(file[0]);
    o.lpstrTitle = wtitle;
    // OFN_NOCHANGEDIR: the game resolves a relative disc_dir and writes its logs from the working directory.
    o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    PickResult r;
    const ::kernel::debug::FreezePause pause;
    if (GetOpenFileNameW(&o)) {
        static char utf8[3 * 32768];
        if (WideCharToMultiByte(CP_UTF8, 0, file, -1, utf8, static_cast<int>(sizeof(utf8)), nullptr, nullptr) > 0) {
            r.kind = PickKind::Picked;
            r.path = utf8;
        }
    } else if (const DWORD err = CommDlgExtendedError()) {
        std::fprintf(stderr, "[import] the open dialog failed: %lu\n", static_cast<unsigned long>(err));
    }
    if (SUCCEEDED(com))
        CoUninitialize();
    return r;
}

PickResult pickGameImage(const char* title, void* owner) {
    return pickWin(title, owner, L"*.iso\0*.iso\0*.*\0*.*\0");
}

PickResult pickModFile(const char* title, void* owner) {
    return pickWin(title, owner, L"*.zip; mod.json\0*.zip;mod.json\0*.*\0*.*\0");
}

PickResult pickTexturePack(const char* title, void* owner) {
    const PickResult r = pickWin(title, owner, L"*.zip\0*.zip\0*.*\0*.*\0");
    return r.kind == PickKind::Picked ? openPickedFile(r.path) : r;
}

PickResult pickFontFile(const char* title, void* owner) {
    const PickResult r = pickWin(title, owner, L"*.ttf; *.otf; *.ttc\0*.ttf;*.otf;*.ttc\0*.*\0*.*\0");
    return r.kind == PickKind::Picked ? openPickedFile(r.path) : r;
}

#elif defined(__ANDROID__) && AOM_ANDROID_APK

// The system picker (ACTION_OPEN_DOCUMENT, AomActivity.pickDocument): no storage permission, and the chosen document
// comes back as a file descriptor, which the import reads through /proc/self/fd/N. It stays open until the next pick.
// unreadable: a document was chosen and could not be opened.
static int s_fd = -1;

static PickResult pickAndroid(bool* unreadable = nullptr) {
    if (s_fd >= 0) {
        close(s_fd);
        s_fd = -1;
    }
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (env == nullptr || activity == nullptr)
        return {PickKind::TypePath, {}};
    // The activity's class: FindClass on a thread SDL attached sees only the system's classes.
    jclass cls = env->GetObjectClass(activity);
    jmethodID pick = env->GetStaticMethodID(cls, "pickDocument", "()I");
    PickResult r;
    if (pick != nullptr) {
        const jint fd = env->CallStaticIntMethod(cls, pick);
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
        } else if (fd >= 0) {
            s_fd = fd;
            r.kind = PickKind::Picked;
            r.path = "/proc/self/fd/" + std::to_string(fd);
        } else if (unreadable != nullptr) {
            *unreadable = fd == -2;
        }
    } else {
        env->ExceptionClear();
        r.kind = PickKind::TypePath;
    }
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return r;
}

// Handed over open: another app's document may refuse to be opened again through /proc/self/fd.
static void takePickedFile(PickResult& r) {
    r.file = sharedFile(fdopen(s_fd, "rb"));
    if (!r.file) {
        close(s_fd);
        r.kind = PickKind::Refused;
    }
    s_fd = -1;
}

PickResult pickGameImage(const char*, void*) {
    bool unreadable = false;
    PickResult r = pickAndroid(&unreadable);
    if (unreadable)
        r.kind = PickKind::Refused;
    if (r.kind == PickKind::Picked) {
        r.path.clear();
        takePickedFile(r);
    }
    return r;
}

// The chosen document into `to`, by reading the descriptor in order: another app's document may be a pipe, or a file
// this app may read but not open again. "" or the mods_why_* key.
static const char* copyModZip(int fd, const std::filesystem::path& to) {
    constexpr int kStallMs = 60000;  // a provider that sends nothing for this long
    std::FILE* out = nullptr;
    const char* why = "";
    char head[4];
    std::size_t headLen = 0;
    std::uint64_t total = 0;
    static char buf[1 << 16];
    for (;;) {
        pollfd p = {fd, POLLIN, 0};
        const int ready = poll(&p, 1, kStallMs);
        const ssize_t n = ready > 0 ? read(fd, buf, sizeof buf) : ready;
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 || ready == 0) {
            std::fprintf(stderr, "[mods] add from file: reading the document failed after %llu bytes: %s\n",
                         static_cast<unsigned long long>(total), ready == 0 ? "timed out" : std::strerror(errno));
            why = "mods_why_unreadable";
            break;
        }
        if (n == 0)
            break;
        const char* data = buf;
        std::size_t left = static_cast<std::size_t>(n);
        total += left;
        if (total > kModInstallMaxBytes) {
            why = "mods_why_too_large";
            break;
        }
        while (headLen < sizeof head && left > 0) {
            head[headLen++] = *data++;
            --left;
        }
        if (headLen < sizeof head)
            continue;
        if (out == nullptr) {
            if (std::memcmp(head, "PK\3\4", 4) != 0 && std::memcmp(head, "PK\5\6", 4) != 0)
                break;
            out = dataOpen(to, "wb");
            if (out == nullptr || std::fwrite(head, 1, sizeof head, out) != sizeof head) {
                why = "mods_why_store";
                break;
            }
        }
        if (std::fwrite(data, 1, left, out) != left) {
            why = "mods_why_store";
            break;
        }
    }
    if (out == nullptr)
        return *why ? why : "mods_why_not_zip";
    if (std::fclose(out) != 0 && !*why)
        why = "mods_why_store";
    return why;
}

PickResult pickModFile(const char*, void*) {
    bool unreadable = false;
    PickResult r = pickAndroid(&unreadable);
    if (unreadable)
        r.reasonKey = "mods_why_unreadable";
    if (r.kind == PickKind::Picked) {
        const std::filesystem::path copy = dataRoot() / "mod_pick_tmp.zip";
        r.reasonKey = copyModZip(s_fd, copy);
        close(s_fd);
        s_fd = -1;
        r.path = dataPathToUtf8(copy);
        r.temporary = true;
        if (!r.reasonKey.empty()) {
            std::error_code ec;
            std::filesystem::remove(copy, ec);
        }
    }
    if (!r.reasonKey.empty())
        r.kind = PickKind::Refused;
    return r;
}

// The document's name and size, "<size>/<name>" from AomActivity.pickedInfo; the size 0 where its provider tells none.
static PickResult pickNamedDocument() {
    bool unreadable = false;
    PickResult r = pickAndroid(&unreadable);
    if (unreadable)
        r.kind = PickKind::Refused;
    if (r.kind != PickKind::Picked)
        return r;
    takePickedFile(r);
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (env == nullptr || activity == nullptr)
        return r;
    jclass cls = env->GetObjectClass(activity);
    if (jmethodID info = env->GetStaticMethodID(cls, "pickedInfo", "()[B"); info != nullptr) {
        if (jbyteArray a = static_cast<jbyteArray>(env->CallStaticObjectMethod(cls, info)); a != nullptr) {
            std::string s(static_cast<std::size_t>(env->GetArrayLength(a)), '\0');
            env->GetByteArrayRegion(a, 0, static_cast<jsize>(s.size()), reinterpret_cast<jbyte*>(s.data()));
            env->DeleteLocalRef(a);
            const std::size_t slash = s.find('/');
            if (slash != std::string::npos) {
                r.size = std::strtoull(s.c_str(), nullptr, 10);
                r.name = s.substr(slash + 1);
            }
        }
    }
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return r;
}

PickResult pickTexturePack(const char*, void*) {
    return pickNamedDocument();
}

PickResult pickFontFile(const char*, void*) {
    return pickNamedDocument();
}

#elif defined(__linux__) || defined(__APPLE__)

static std::string shellQuoted(const char* title) {
    std::string out = "'";
    for (const char* p = title; *p; ++p) {
        if (*p == '\'')
            out += "'\\''";
        else
            out += *p;
    }
    return out + "'";
}

// The path a dialog's command prints; nothing when it is cancelled.
static PickResult pickByCommand(const std::string& command) {
    PickResult r;
    if (std::FILE* p = popen(command.c_str(), "r")) {
        std::string path;
        char buf[4096];
        // Not fgets: it holds the stream's lock while the dialog is open, and exit() waits for that lock.
        for (ssize_t n; (n = ::read(fileno(p), buf, sizeof(buf))) > 0 || (n < 0 && errno == EINTR);)
            if (n > 0)
                path.append(buf, static_cast<std::size_t>(n));
        while (!path.empty() && (path.back() == '\n' || path.back() == '\r'))
            path.pop_back();
        pclose(p);
        if (!path.empty()) {
            r.kind = PickKind::Picked;
            r.path = path;
        }
    }
    return r;
}

#ifdef __APPLE__

// types: an AppleScript list of file extensions. The title goes in as an argument, so none of it is read as script.
static PickResult pickMac(const char* title, const char* types) {
    const std::string script = std::string("on run a\nactivate\nreturn POSIX path of (choose file with prompt "
                                           "(item 1 of a) of type ") +
                               types + ")\nend run";
    return pickByCommand("osascript -e " + shellQuoted(script.c_str()) + " " + shellQuoted(title) + " 2>/dev/null");
}

PickResult pickGameImage(const char* title, void*) {
    return pickMac(title, "{\"iso\"}");
}

PickResult pickModFile(const char* title, void*) {
    return pickMac(title, "{\"zip\", \"json\"}");
}

PickResult pickTexturePack(const char* title, void*) {
    const PickResult r = pickMac(title, "{\"zip\"}");
    return r.kind == PickKind::Picked ? openPickedFile(r.path) : r;
}

PickResult pickFontFile(const char* title, void*) {
    const PickResult r = pickMac(title, "{\"ttf\", \"otf\", \"ttc\"}");
    return r.kind == PickKind::Picked ? openPickedFile(r.path) : r;
}

#else

static bool commandAvailable(const char* name) {
    const std::string test = std::string("command -v ") + name + " >/dev/null 2>&1";
    return std::system(test.c_str()) == 0;
}

// filter: the zenity --file-filter and kdialog filter text, such as "*.iso".
static PickResult pickLinux(const char* title, const char* filter) {
    std::string command;
    if (commandAvailable("zenity"))
        command = "zenity --file-selection --title=" + shellQuoted(title) + " --file-filter=" + shellQuoted(filter) +
                  " --file-filter='*' 2>/dev/null";
    else if (commandAvailable("kdialog"))
        command =
            "kdialog --title " + shellQuoted(title) + " --getopenfilename . " + shellQuoted(filter) + " 2>/dev/null";
    else
        return {PickKind::TypePath, {}};
    return pickByCommand(command);
}

PickResult pickGameImage(const char* title, void*) {
    return pickLinux(title, "*.iso");
}

PickResult pickModFile(const char* title, void*) {
    return pickLinux(title, "*.zip mod.json");
}

PickResult pickTexturePack(const char* title, void*) {
    const PickResult r = pickLinux(title, "*.zip");
    return r.kind == PickKind::Picked ? openPickedFile(r.path) : r;
}

PickResult pickFontFile(const char* title, void*) {
    const PickResult r = pickLinux(title, "*.ttf *.otf *.ttc *.TTF *.OTF *.TTC");
    return r.kind == PickKind::Picked ? openPickedFile(r.path) : r;
}

#endif

#else

PickResult pickGameImage(const char*, void*) {
    return {PickKind::TypePath, {}};
}

PickResult pickModFile(const char*, void*) {
    return {PickKind::TypePath, {}};
}

PickResult pickTexturePack(const char*, void*) {
    return {PickKind::TypePath, {}};
}

PickResult pickFontFile(const char*, void*) {
    return {PickKind::TypePath, {}};
}

#endif

}  // namespace platform
}  // namespace kernel
