#pragma once
// --import-image IMAGE DIR: the first-start import without the screen, into DIR.
// Exit code: 0 imported, 3 the image could not be opened, 10 + Status otherwise.
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "character_cache_backend.h"
#include "disc_import_backend.h"
#include "gameover_pack_backend.h"

namespace kernel {
namespace disc_import {

inline int selfTest(const char* image, const char* outDir) {
    ImageFile file{std::string(image)};
    if (!file.fp) {
        std::fprintf(stdout, "UNMEASURED: cannot open %s\n", image);
        return 3;
    }
    const ReadFn read = [&file](uint64_t off, void* dst, size_t n) { return file.read(off, dst, n); };
    Inspection in = inspect(read);
    std::fprintf(stdout, "import-image: %s\n  checks 1-3: %s\n", image, statusName(in.status));
    if (in.status != Status::Ok) {
        std::fflush(stdout);
        return 10 + static_cast<int>(in.status);
    }
    std::fprintf(stdout, "  %zu root files, %llu bytes\n", in.files.size(),
                 static_cast<unsigned long long>(in.totalBytes));
    const std::filesystem::path root = NicoOverlay::u8p(outDir);
    if (const Status space = checkSpace(in, root); space != Status::Ok) {
        std::fprintf(stdout, "import-image: %s -> %s\n", statusName(space), outDir);
        std::fflush(stdout);
        return 10 + static_cast<int>(space);
    }
    Progress prog;
    const uint64_t t0 = SDL_GetPerformanceCounter();
    const Status st = importImage(read, in, root, prog);
    const double ms = 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                      static_cast<double>(SDL_GetPerformanceFrequency());
    if (st == Status::Ok) {
        const std::string nico = NicoOverlay::u8s(root / kGameDataFolder / "NICO.DAT");
        characterCacheBuildNow(nico, root / "characters");
        gameover::installFromDisc(nico, root / "gameover", [](size_t, size_t) {});
    }
    std::fprintf(stdout, "import-image: %s (%.0f ms) -> %s\n", statusName(st), ms, outDir);
    std::fflush(stdout);
    return st == Status::Ok ? 0 : 10 + static_cast<int>(st);
}

}  // namespace disc_import
}  // namespace kernel
