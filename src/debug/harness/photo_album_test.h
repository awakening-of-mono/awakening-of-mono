#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Photo album step 2 test hook: opens the album before its title and pause
// entries exist. Test only.
//   AOM_PHOTO_ALBUM_TEST=<tick>:<tab>  opens it at that pad tick on tab extras | photos | favourites (or 0 | 1 | 2);
//                  while it is open pad 0 reaches the game released (padHeldByHost).
// My Photos reads the photo index; AOM_PHOTO_DIR points it at a test folder (its photo_album.txt and thumbnails/).
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../gamecore/ui/photo_album_backend.h"
#include "pad_script.h"

namespace aom::dbg {

inline void photoAlbumTestClosed() {
    padHeldByHost() = false;
}

// Once a display frame: opens the album at AOM_PHOTO_ALBUM_TEST's tick.
inline void photoAlbumTestFrame() {
    static int s_tick = -2, s_tab = 0;
    if (s_tick == -2) {
        s_tick = -1;
        if (const char* v = std::getenv("AOM_PHOTO_ALBUM_TEST")) {
            unsigned t = 0;
            char tab[16] = {};
            if (std::sscanf(v, "%u:%15[a-z0-9]", &t, tab) >= 1) {
                s_tick = static_cast<int>(t);
                s_tab = std::strcmp(tab, "photos") == 0 || std::strcmp(tab, "1") == 0       ? 1
                        : std::strcmp(tab, "favourites") == 0 || std::strcmp(tab, "2") == 0 ? 2
                                                                                            : 0;
            }
        }
    }
    if (s_tick < 0 || ::kernel::pad_backend_detail::tickCount() < static_cast<std::uint32_t>(s_tick))
        return;
    s_tick = -1;
    padHeldByHost() = true;
    ::gamecore::photoAlbumOpen(s_tab, nullptr, nullptr, &photoAlbumTestClosed);
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
