#pragma once
// The photo album's Extras tab: the game's 33 Gallery pictures, read
// through the gallery's own loading. The files and their
// order are titleGalleryRecords' file indices; each is loaded as titlemenu's loadWindow loads it
// (sheetFsGetDirectFileSize, iosMallocInGarbagePtn, sheetMgrDirectFileLoad), at most three at a time, made a module
// object as titleGalleryPollLoads makes it, and its 512 x 512 PSMT8 picture and CLUT read as titleGalleryDrawPicture
// reads them. The pixels are decoded to RGBA on the host and the object deleted at once: no game memory is kept.
// Only the records' file indices are read; the gallery's own records are never written.
// Runs from the album's input (photoAlbumInput), inside the menu's frame, where the game's loader may be called.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "photo_album_backend.h"
#include "../../manager/tex/nto_header_struct.h"

namespace gamecore {
namespace photoAlbum {

class GallerySource : public Source {
public:
    GallerySource() : pics_(kGalleryPictures) {}
    ~GallerySource() override {
        for (Slot& l : slots_)
            if (l.obj != 0)
                ::kernel::isysRequestDeleteObj(l.obj);
        for (Pic& p : pics_) {
            destroy(p.thumb);
            destroy(p.full);
        }
        SDL_Log("[photo-album] gallery: %d loads, %d decoded, freed", loads_, decoded_);
    }

    int count() override { return kGalleryPictures; }
    Item item(int i) override {
        Pic& p = pics_[static_cast<std::size_t>(i)];
        p.seen = frame_;
        Item it;
        it.thumb = p.thumb;
        it.aspect = kAspect;
        it.loading = !bgfx::isValid(p.thumb);
        return it;
    }
    bgfx::TextureHandle full(int i) override {
        Pic& p = pics_[static_cast<std::size_t>(i)];
        p.wantFull = frame_;
        lastFull_ = i;
        return bgfx::isValid(p.full) ? p.full : p.thumb;
    }

    void tick(bool shown) override {
        ++frame_;
        poll();
        if (lastFull_ >= 0 && frame_ - pics_[static_cast<std::size_t>(lastFull_)].wantFull <= 2)
            for (int d : {1, -1})
                if (lastFull_ + d >= 0 && lastFull_ + d < kGalleryPictures)
                    pics_[static_cast<std::size_t>(lastFull_ + d)].wantFull = frame_;
        evictFull();
        while (inFlight() < kWindow) {
            const int i = next(shown);
            if (i < 0 || !start(i))
                break;
        }
    }
    bool busy() override {
        poll();
        return inFlight() > 0;
    }

private:
    // HOST CHOICE: the thumbnail's size, 256 x 192 (the slot is 220 x 165 at 1280 x 960); the gallery's loadWindow
    // holds three pictures, and three full pictures are kept for the full view and the slideshow.
    static constexpr int kThumbW = 256, kThumbH = 192, kPic = 512, kWindow = 3, kFullKept = 3;
    static constexpr float kAspect = 4.0f / 3.0f;  // titleGalleryDrawPicture stretches 512 x 512 over the 4:3 screen

    struct Pic {
        bgfx::TextureHandle thumb = BGFX_INVALID_HANDLE, full = BGFX_INVALID_HANDLE;
        std::uint32_t seen = 0, wantFull = 0, fullAt = 0;
        bool loading = false;
    };
    // One load: its picture, its buffer and status word (the word after the file, in the same block), its object.
    struct Slot {
        int pic = -1;
        std::uint32_t buf = 0, status = 0;
        std::int32_t obj = 0;
    };

    static void destroy(bgfx::TextureHandle& t) { destroyLater(t); }
    int inFlight() const { return static_cast<int>(slots_.size()); }
    bool fullWanted(const Pic& p) const { return p.wantFull != 0 && frame_ - p.wantFull <= 2; }

    // The next picture to load: a wanted full picture first, then the thumbnails in view, then (on Extras) the rest.
    int next(bool shown) const {
        int best = -1, bestRank = 4;
        for (int i = 0; i < kGalleryPictures; ++i) {
            const Pic& p = pics_[static_cast<std::size_t>(i)];
            if (p.loading)
                continue;
            int rank = 4;
            if (fullWanted(p) && !bgfx::isValid(p.full))
                rank = i == lastFull_ ? 0 : 2;
            else if (!bgfx::isValid(p.thumb) && p.seen != 0 && frame_ - p.seen <= 2)
                rank = 1;
            else if (!bgfx::isValid(p.thumb) && shown)
                rank = 3;
            if (rank < bestRank) {
                best = i;
                bestRank = rank;
            }
        }
        return best;
    }

    bool start(int i) {
        const std::int32_t fileIndex = titleGalleryRecords()[i].fileIndex;
        const std::int32_t size = ::manager::sheetFsGetDirectFileSize(fileIndex);
        if (size <= 0)
            return false;
        const std::int32_t statusAt = (size + 15) & ~15;
        void* const buf = ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(statusAt + 16), 16);
        if (buf == nullptr)
            return false;  // the partition is full: tried again next frame
        Slot l;
        l.pic = i;
        l.buf = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buf));
        l.status = l.buf + static_cast<std::uint32_t>(statusAt);
        ::manager::sheetMgrDirectFileLoad(fileIndex, 0, buf, size, static_cast<std::int32_t>(l.status));
        pics_[static_cast<std::size_t>(i)].loading = true;
        slots_.push_back(l);
        ++loads_;
        if (loads_ <= kGalleryPictures)
            SDL_Log("[photo-album] gallery %d: file %d, %d bytes", i + 1, fileIndex, size);
        return true;
    }

    // Landed loads made module objects (titleGalleryPollLoads' arguments), decoded and deleted.
    void poll() {
        for (std::size_t k = 0; k < slots_.size();) {
            Slot& l = slots_[k];
            const std::uint32_t st = *::kernel::ps2mem::ps2ptr<std::uint32_t>(l.status);
            if (st - 0xDEAFu >= 2u) {
                ++k;
                continue;
            }
            l.obj = ::kernel::isysCreateModuleObjExisted(static_cast<std::int32_t>(l.buf), 0,
                                                         static_cast<std::int32_t>(::kernel::rootPtn), 1, 0, 1,
                                                         static_cast<std::int32_t>(::kernel::rootPtn));
            Pic& p = pics_[static_cast<std::size_t>(l.pic)];
            if (l.obj != 0) {
                decode(l.obj, p);
                ::kernel::isysRequestDeleteObj(l.obj);
            } else {
                ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(l.buf));
            }
            p.loading = false;
            slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(k));
        }
    }

    // The module object's texture (+32): the PSMT8 pixels (+20) and the 16 x 16 PSMCT32 CLUT in CSM1 order (+24), as
    // titleGalleryDrawPicture uploads them; PS2 alpha 0..0x80.
    void decode(std::int32_t obj, Pic& p) {
        namespace pm = ::kernel::ps2mem;
        const std::uint32_t tex = pm::ps2ptr<const ::manager::TexObject>(static_cast<std::uint32_t>(obj))->ntoHeader;
        if (tex == 0)
            return;
        const ::manager::NtoHeader* const nh = pm::ps2ptr<const ::manager::NtoHeader>(tex);
        const std::uint8_t* const pix = pm::ps2ptr<const std::uint8_t>(tex + nh->pixelOffset);
        const std::uint32_t* const clut =
            pm::ps2ptr<const std::uint32_t>(tex + static_cast<std::uint32_t>(nh->clutOffset));
        std::uint32_t pal[256];
        for (int i = 0; i < 256; ++i) {
            const int at = (i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1);
            const std::uint32_t c = clut[at];
            const std::uint32_t a = std::min<std::uint32_t>(255u, ((c >> 24) * 255u + 64u) / 128u);
            pal[i] = (c & 0x00FFFFFFu) | (a << 24);
        }
        std::vector<std::uint32_t> rgba(static_cast<std::size_t>(kPic) * kPic);
        for (std::size_t i = 0; i < rgba.size(); ++i)
            rgba[i] = pal[pix[i]];
        ++decoded_;
        if (!bgfx::isValid(p.thumb))
            p.thumb = thumbnail(rgba);
        if (fullWanted(p) && !bgfx::isValid(p.full)) {
            p.full = bgfx::createTexture2D(kPic, kPic, false, 1, bgfx::TextureFormat::RGBA8,
                                           BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                           bgfx::copy(rgba.data(), static_cast<std::uint32_t>(rgba.size() * 4)));
            p.fullAt = frame_;
        }
    }

    // The picture averaged down to kThumbW x kThumbH (each thumbnail pixel the mean of the source pixels it covers).
    static bgfx::TextureHandle thumbnail(const std::vector<std::uint32_t>& src) {
        std::vector<std::uint8_t> out(static_cast<std::size_t>(kThumbW) * kThumbH * 4);
        for (int y = 0; y < kThumbH; ++y) {
            const int y0 = y * kPic / kThumbH, y1 = std::max(y0 + 1, (y + 1) * kPic / kThumbH);
            for (int x = 0; x < kThumbW; ++x) {
                const int x0 = x * kPic / kThumbW, x1 = std::max(x0 + 1, (x + 1) * kPic / kThumbW);
                std::uint32_t sum[4] = {0, 0, 0, 0};
                for (int sy = y0; sy < y1; ++sy)
                    for (int sx = x0; sx < x1; ++sx) {
                        const std::uint32_t c = src[static_cast<std::size_t>(sy) * kPic + sx];
                        for (int ch = 0; ch < 4; ++ch)
                            sum[ch] += (c >> (8 * ch)) & 0xFFu;
                    }
                const std::uint32_t n = static_cast<std::uint32_t>((y1 - y0) * (x1 - x0));
                std::uint8_t* const o = &out[(static_cast<std::size_t>(y) * kThumbW + x) * 4];
                for (int ch = 0; ch < 4; ++ch)
                    o[ch] = static_cast<std::uint8_t>((sum[ch] + n / 2) / n);
            }
        }
        return upload(out, kThumbW, kThumbH);
    }

    // The full pictures no longer wanted, oldest first, past kFullKept.
    void evictFull() {
        for (;;) {
            int n = 0, oldest = -1;
            for (int i = 0; i < kGalleryPictures; ++i) {
                const Pic& p = pics_[static_cast<std::size_t>(i)];
                if (!bgfx::isValid(p.full))
                    continue;
                ++n;
                if (!fullWanted(p) && (oldest < 0 || p.fullAt < pics_[static_cast<std::size_t>(oldest)].fullAt))
                    oldest = i;
            }
            if (n <= kFullKept || oldest < 0)
                return;
            destroy(pics_[static_cast<std::size_t>(oldest)].full);
        }
    }

    std::vector<Pic> pics_;
    std::vector<Slot> slots_;
    std::uint32_t frame_ = 1;
    int lastFull_ = -1, loads_ = 0, decoded_ = 0;
};

}  // namespace photoAlbum
}  // namespace gamecore
