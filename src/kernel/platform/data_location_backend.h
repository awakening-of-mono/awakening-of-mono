#pragma once
// Host data location (PC upgrade): the folder that holds game_data,
// characters and texture_packs. Beside the exe, or the user data folder when that is read-only; in the Android app,
// the app's own storage.
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

namespace kernel {
namespace platform {

inline std::filesystem::path dataPathFromUtf8(const char* s) {
    return std::filesystem::path(std::u8string(s, s + std::strlen(s)));
}

inline std::string dataPathToUtf8(const std::filesystem::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

inline std::FILE* dataOpen(const std::filesystem::path& p, const char* mode) {
#ifdef _WIN32
    const std::wstring wmode(mode, mode + std::strlen(mode));
    return _wfopen(p.c_str(), wmode.c_str());
#else
    return std::fopen(p.c_str(), mode);
#endif
}

// A file can be created in dir and removed again. The name is unique so parallel runs of one exe cannot collide.
inline bool dataFolderWritable(const std::filesystem::path& dir) {
    namespace fs = std::filesystem;
    const fs::path probe = dir / (".aom_write_probe_" + std::to_string(SDL_GetPerformanceCounter()));
    std::FILE* f = nullptr;
#ifdef _WIN32
    f = _wfopen(probe.c_str(), L"wb");
#else
    f = std::fopen(probe.c_str(), "wb");
#endif
    if (!f)
        return false;
    std::fclose(f);
    std::error_code ec;
    fs::remove(probe, ec);
    return true;
}

// Decided once a run. An import already done beside the exe stays there. SDL_GetPrefPath creates its folder, so it is
// only asked for when the exe's folder cannot be used. AOM_DATA_ROOT (the environment only) names another folder.
inline const std::filesystem::path& dataRoot() {
    static const std::filesystem::path root = [] {
        namespace fs = std::filesystem;
        if (const char* env = std::getenv("AOM_DATA_ROOT"); env && *env)
            return fs::path(env);
#if defined(__ANDROID__) && AOM_ANDROID_APK
        // The app's own storage (getFilesDir), also its working directory (android_shell_backend.h).
        if (const char* internal = SDL_AndroidGetInternalStoragePath(); internal && *internal)
            return dataPathFromUtf8(internal);
#endif
        char* base = SDL_GetBasePath();
        const fs::path exeDir = dataPathFromUtf8(base ? base : "");
        SDL_free(base);
        std::error_code ec;
        if (fs::is_directory(exeDir / "game_data", ec) || dataFolderWritable(exeDir))
            return exeDir;
        char* pref = SDL_GetPrefPath("AwakeningOfMono", "data");
        const fs::path user = pref ? dataPathFromUtf8(pref) : exeDir;
        SDL_free(pref);
        std::fprintf(stderr, "[data] the game's folder is read-only: using %s\n",
                     reinterpret_cast<const char*>(user.u8string().c_str()));
        return user;
    }();
    return root;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// Android/data/<package>/files, the app's folder a player can reach; empty when Android gives none. The first call goes
// to Java, which aborts the app on a game fiber (android_lifecycle_backend.h), so main() makes it at boot.
inline const std::string& androidSharedFolder() {
    static const std::string folder = [] {
        const char* const shared = SDL_AndroidGetExternalStoragePath();
        return std::string(shared ? shared : "");
    }();
    return folder;
}
#endif

// dataRoot is not the exe's folder, so the saves live there too instead of under the working folder.
inline bool dataRootMoved() {
    static const bool moved = [] {
        char* base = SDL_GetBasePath();
        const std::filesystem::path exeDir = dataPathFromUtf8(base ? base : "");
        SDL_free(base);
        return dataRoot() != exeDir;
    }();
    return moved;
}

}  // namespace platform
}  // namespace kernel
