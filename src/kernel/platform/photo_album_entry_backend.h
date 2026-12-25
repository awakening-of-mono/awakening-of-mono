#pragma once
// The photo album's entry hook (setting photo_album). The menus that open the
// album (Bonus Material's Gallery, the pause menu's Photos) and the album page meet only here: the page registers
// its opener and its per-frame step, the menus call openAlbum and resume in the onClosed they pass, which the page's
// albumClosed runs when Back leaves it.
#include <SDL.h>

#include <functional>
#include <utility>

namespace kernel {
namespace platform {
namespace photoAlbumEntry {

enum class AlbumTab { Extras, MyPhotos };
enum class AlbumReturn { BonusMaterial, PauseMenu };

inline const char* albumTabName(AlbumTab t) {
    return t == AlbumTab::Extras ? "Extras" : "MyPhotos";
}
inline const char* albumReturnName(AlbumReturn r) {
    return r == AlbumReturn::BonusMaterial ? "BonusMaterial" : "PauseMenu";
}

struct AlbumEntry {
    std::function<void(AlbumTab, AlbumReturn)> opener;  // the page: opens itself on the tab
    std::function<void()> frame;                        // the page: its input, once a frame while open
    std::function<void()> onClosed;                     // the menu that opened it: resumes
    bool open = false;
    AlbumReturn returnTo = AlbumReturn::BonusMaterial;
};
inline AlbumEntry& albumEntry() {
    static AlbumEntry e;
    return e;
}

inline void setAlbumOpener(std::function<void(AlbumTab, AlbumReturn)> opener) {
    albumEntry().opener = std::move(opener);
}
inline void setAlbumFrame(std::function<void()> frame) {
    albumEntry().frame = std::move(frame);
}

// Opens the album on `tab`; false (and nothing opened) when no page is registered or it is already open.
inline bool openAlbum(AlbumTab tab, AlbumReturn returnTo, std::function<void()> onClosed = {}) {
    AlbumEntry& e = albumEntry();
    if (!e.opener) {
        SDL_Log("[photo-album] openAlbum(%s, %s): no album page registered", albumTabName(tab),
                albumReturnName(returnTo));
        return false;
    }
    if (e.open)
        return false;
    SDL_Log("[photo-album] openAlbum(%s, %s)", albumTabName(tab), albumReturnName(returnTo));
    e.open = true;
    e.returnTo = returnTo;
    e.onClosed = std::move(onClosed);
    e.opener(tab, returnTo);
    return true;
}

inline bool albumOpen() {
    return albumEntry().open;
}
inline bool albumOpenFrom(AlbumReturn r) {
    return albumEntry().open && albumEntry().returnTo == r;
}

// The page, once a frame, while it is open from `r`.
inline void albumFrame(AlbumReturn r) {
    AlbumEntry& e = albumEntry();
    if (albumOpenFrom(r) && e.frame)
        e.frame();
}

// The page has closed (Back): the menu that opened it resumes.
inline void albumClosed() {
    AlbumEntry& e = albumEntry();
    if (!e.open)
        return;
    SDL_Log("[photo-album] closed, back to %s", albumReturnName(e.returnTo));
    e.open = false;
    std::function<void()> resume = std::move(e.onClosed);
    e.onClosed = nullptr;
    if (resume)
        resume();
}

}  // namespace photoAlbumEntry
}  // namespace platform
}  // namespace kernel
