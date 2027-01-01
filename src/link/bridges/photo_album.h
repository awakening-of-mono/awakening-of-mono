// The photo album's frame (PC feature): its input, and its draw on a view
// of its own over the presented frame, as photo mode's panel draws (photo_mode.h aom_photoPanelDraw). Opened from a
// menu (Bonus Material's Gallery, the pause menu's Photos) through kernel/platform/photo_album_entry_backend.h, the
// menu's frame runs its input and its draw stays here; opened on its own (the AOM_PHOTO_ALBUM_TEST hook), both run
// here.
#pragma once
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <cstdint>
#include <functional>
#include <vector>
#include "../../gamecore/ui/photo_album_backend.h"
#include "../../gamecore/ui/photo_album_gallery_backend.h"
#include "../../kernel/platform/photo_album_entry_backend.h"
#include "photo_mode.h"

namespace gamecore {

// The frame's alpha set everywhere first, the window blending by it ((Cs - Cd) * Ad + Cd) as photo_mode.h explains.
inline void aom_photoAlbumAlpha(bgfx::ProgramHandle program) {
    if (!bgfx::isValid(program) || bgfx::getAvailTransientVertexBuffer(6, ::render::Vertex::layout) < 6)
        return;
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, ::render::Vertex::layout);
    ::render::Vertex* const v = reinterpret_cast<::render::Vertex*>(tvb.data);
    const float xy[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    for (int i = 0; i < 6; ++i)
        v[i] = {xy[i][0], xy[i][1], 0.0f,
                0.0f,     0.0f,     1.0f,
                0.0f,     0.0f,     static_cast<std::uint32_t>(photoAlbum::kWindowAlpha) << 24};
    float identity[16];
    bx::mtxIdentity(identity);
    bgfx::setTransform(identity);
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_A);
    bgfx::submit(kPanelView, program);
}

inline float aom_photoAlbumDt() {
    const float d = gcGlobal()->systemDelta;
    return d > 0.0f && d < 0.5f ? d : 1.0f / 60.0f;
}

// The album opened from a menu: its close returns to that menu.
inline void aom_photoAlbumEntryClosed() {
    ::kernel::platform::photoAlbumEntry::albumClosed();
}

// The album as the menus' entry opens it: Extras from Bonus Material, My Photos from the pause menu; the menu's frame
// runs its input (albumFrame), so Extras may load the gallery's pictures there.
inline const bool kPhotoAlbumEntryRegistered = [] {
    namespace pa = ::kernel::platform::photoAlbumEntry;
    pa::setAlbumOpener([](pa::AlbumTab tab, pa::AlbumReturn) {
        photoAlbumOpen(tab == pa::AlbumTab::Extras ? 0 : 1, std::make_shared<photoAlbum::GallerySource>(), nullptr,
                       &aom_photoAlbumEntryClosed);
    });
    pa::setAlbumFrame([] { photoAlbumInput(aom_photoAlbumDt()); });
    return true;
}();

// The album's draw as the last GP pass submitted it. A display frame that runs no GP pass (frame_interpolation above
// 62 Hz: every other frame at 120 Hz) shows the held tick again (runtime::presentAgain), and the album draws over the
// window outside that tick, so without these it showed in one display frame of two and the pause map in the other.
// The submissions hold texture handles: the album's own outlive them (photoAlbum::destroyLater), and the text cache's
// destroy count at the draw tells whether any of its has died since.
struct AlbumDrawn {
    std::vector<std::function<void()>> submits;
    std::uint32_t textTextures = 0;
};
inline AlbumDrawn& aom_photoAlbumDrawn() {
    static AlbumDrawn s;
    return s;
}

inline void aom_photoAlbumView() {
    const ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
    float identity[16];
    bx::mtxIdentity(identity);
    bgfx::setViewFrameBuffer(kPanelView, BGFX_INVALID_HANDLE);
    std::uint16_t x = 0, y = 0, w = 0, h = 0;
    gv.overlayRect(x, y, w, h);
    bgfx::setViewRect(kPanelView, x, y, w, h);
    bgfx::setViewClear(kPanelView, BGFX_CLEAR_NONE);
    bgfx::setViewMode(kPanelView, bgfx::ViewMode::Sequential);
    bgfx::setViewTransform(kPanelView, identity, identity);
    aom_photoAlbumAlpha(::manager::getSpriteBackend().colorProgram);
}

// main loop, after the GP pass's tick and before frameEnd: the open album's draw, and its input unless a menu opened
// it (that menu's frame runs it).
inline void aom_photoAlbumFrame() {
    aom_photoAlbumDrawn().submits.clear();
    photoAlbum::destroyPending();
    if (!photoAlbumIsOpen())
        return;
    if (!::kernel::platform::photoAlbumEntry::albumOpen())
        photoAlbumInput(aom_photoAlbumDt());
    if (!photoAlbumIsOpen())
        return;
    aom_photoAlbumView();
    ::manager::SpriteBackend& sb = ::manager::getSpriteBackend();
    ::kernel::GsReglist* const rec = ::kernel::ps2mem::ps2ptr<::kernel::GsReglist>(::gsRegListState());
    const std::uint32_t kept = rec->packetPtr;
    const bgfx::ViewId view = sb.viewId;
    rec->packetPtr = 0;
    sb.viewId = kPanelView;
    sb.markHostPacket = true;
    AlbumDrawn& drawn = aom_photoAlbumDrawn();
    drawn.textTextures = ::manager::textTexturesDestroyed();
    sb.recordTo = &drawn.submits;
    photoAlbumDraw();
    sb.recordTo = nullptr;
    sb.markHostPacket = false;
    sb.viewId = view;
    rec->packetPtr = kept;
}

// runtime::presentAgain: the album as the last GP pass drew it, nothing of the game run; not once it has closed or a
// text texture it drew has been destroyed.
inline void aom_photoAlbumDrawAgain() {
    AlbumDrawn& drawn = aom_photoAlbumDrawn();
    if (!photoAlbumIsOpen() || drawn.textTextures != ::manager::textTexturesDestroyed()) {
        drawn.submits.clear();
        return;
    }
    if (drawn.submits.empty())
        return;
    aom_photoAlbumView();
    for (const std::function<void()>& submit : drawn.submits)
        submit();
}

}  // namespace gamecore
