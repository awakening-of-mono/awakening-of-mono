// Photo mode's colossus check (PC feature, photo_mode and achievements; no PS2 equivalent): at Save Photo, the active
// colossus's skeleton nodes projected through the photo camera into the saved crop. A photo counts for it when enough
// of its nodes are in the frame and their box fills enough of the picture; each colossus counted sets its row's bit,
// and all 16 earn Traveller's Diary.
#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../../gamecore/ui/achievements_backend.h"
#include "../../gamecore/ui/boss_rush_backend.h"
#include "../../gamecore/ui/photo_panel_backend.h"
#include "../../kernel/render/photo_image_backend.h"

namespace gamecore {
namespace photoTrophy {

// CHOICE, from sample shots: the share of the colossus's nodes inside
// the saved crop and the share of the crop their box covers; a close-up whose box fills kCloseUpShare counts with
// parts of it cut off.
inline constexpr float kMinPartsInFrame = 0.55f;
inline constexpr float kMinImageShare = 0.045f;
inline constexpr float kCloseUpShare = 0.4f;

struct Measure {
    int row = -1;
    int objects = 0, drawn = 0;
    int nodes = 0, inFront = 0, inFrame = 0;
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // the in-front nodes' box in display pixels, x0, y0, x1, y1
    float parts = 0.0f, share = 0.0f;
    bool counts = false;
};

// A world point to display pixels of the shown picture (the image pass's roll applied); false behind the eye.
inline bool toPicture(const ::manager::CameraContext& ctx, const float* p, float& x, float& y) {
    const float* const m = ctx.matrix660;
    float v[4];
    for (int i = 0; i < 4; ++i)
        v[i] = m[i] * p[0] + m[4 + i] * p[1] + m[8 + i] * p[2] + m[12 + i];
    if (v[3] <= 0.0f || ctx.screenWidth <= 0 || ctx.screenHeight <= 0)
        return false;
    const ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
    const float w = static_cast<float>(vram.dispW), h = static_cast<float>(vram.dispH);
    float qx = (v[0] / v[3] - 2048.0f) * vram.frame43W() / static_cast<float>(ctx.screenWidth);
    float qy = (v[1] / v[3] - 2048.0f) * h / static_cast<float>(ctx.screenHeight);
    // fs_photoimage.sc samples the source at R(p) / zoom for picture pixel p; a source point lands at zoom R^T q.
    const ::kernel::PhotoImage& pi = ::kernel::photoImage();
    if (pi.rollDeg != 0.0f) {
        const float a = pi.rollDeg * 0.017453292f, ca = std::cos(a), sa = std::sin(a);
        const float shownW = w - 2.0f * vram.cropX();
        const float cw = (pi.crop[2] - pi.crop[0]) * shownW, ch = (pi.crop[3] - pi.crop[1]) * h;
        const float zoom = std::max(
            {1.0f, (cw * std::fabs(ca) + ch * std::fabs(sa)) / w, (cw * std::fabs(sa) + ch * std::fabs(ca)) / h});
        const float rx = zoom * (ca * qx - sa * qy), ry = zoom * (sa * qx + ca * qy);
        qx = rx;
        qy = ry;
    }
    x = w * 0.5f + qx;
    y = h * 0.5f + qy;
    return true;
}

inline Measure measure() {
    Measure r;
    r.row = bossRush::activeRow();
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    const ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
    if (r.row < 0 || ctx == nullptr || vram.dispW == 0 || vram.dispH == 0)
        return r;
    // The saved crop in display pixels.
    const float* const c = ::kernel::photoImage().crop;
    const float shownW = static_cast<float>(vram.dispW) - 2.0f * vram.cropX(), h = static_cast<float>(vram.dispH);
    const float fx0 = vram.cropX() + c[0] * shownW, fx1 = vram.cropX() + c[2] * shownW;
    const float fy0 = c[1] * h, fy1 = c[3] * h;
    float bx0 = 1e30f, by0 = 1e30f, bx1 = -1e30f, by1 = -1e30f;
    std::int32_t last = 0;
    const std::int32_t group =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        ++r.objects;
        std::uint8_t* const obj = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o));
        const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(obj);
        if (lc == nullptr || lc->collisionEnable == 0 || lc->sortObj == 0xDEADFACEu)
            continue;
        ++r.drawn;
        if (::manager::GetCharacterClass(obj) == nullptr)
            continue;
        for (std::int32_t n = 0; n < lc->nbNodes; ++n) {
            alignas(16) float quat[4], pos[4];
            ::manager::GetMotionNodeQuaternionPos(quat, pos, obj, n, 1);
            ++r.nodes;
            float x = 0.0f, y = 0.0f;
            if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) || !std::isfinite(pos[2]) ||
                !toPicture(*ctx, pos, x, y))
                continue;
            ++r.inFront;
            if (x >= fx0 && x < fx1 && y >= fy0 && y < fy1)
                ++r.inFrame;
            bx0 = std::min(bx0, x);
            by0 = std::min(by0, y);
            bx1 = std::max(bx1, x);
            by1 = std::max(by1, y);
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    if (r.nodes == 0)
        return r;
    r.parts = static_cast<float>(r.inFrame) / static_cast<float>(r.nodes);
    if (r.inFront > 0) {
        r.box[0] = bx0, r.box[1] = by0, r.box[2] = bx1, r.box[3] = by1;
        const float iw = std::max(0.0f, std::min(bx1, fx1) - std::max(bx0, fx0));
        const float ih = std::max(0.0f, std::min(by1, fy1) - std::max(by0, fy0));
        const float area = (fx1 - fx0) * (fy1 - fy0);
        r.share = area > 0.0f ? iw * ih / area : 0.0f;
    }
    r.counts = (r.parts >= kMinPartsInFrame && r.share >= kMinImageShare) || r.share >= kCloseUpShare;
    return r;
}

}  // namespace photoTrophy

// Save Photo's frame, once the photo is taken (aom_photoPanelDraw): inside the photo frame, so the context holds the
// photo camera and the Colossus toggle's access switches are still off.
// Name invented: not in the binary
inline void aom_photoTrophyCheck() {
    const photoTrophy::Measure m = photoTrophy::measure();
#if AOM_DEBUG_TOOLS
    SDL_Log("[photo-trophy] row %d: objects %d drawn %d, nodes %d in front %d in frame %d (%.3f), box %.1f %.1f %.1f "
            "%.1f, share %.4f, colossus toggle %d -> %s",
            m.row, m.objects, m.drawn, m.nodes, m.inFront, m.inFrame, static_cast<double>(m.parts),
            static_cast<double>(m.box[0]), static_cast<double>(m.box[1]), static_cast<double>(m.box[2]),
            static_cast<double>(m.box[3]), static_cast<double>(m.share), photoPanel::values()[photoPanel::kColossus],
            m.counts ? "counts" : "does not count");
#endif
    if (m.counts)
        achievements::notePhotoColossus(m.row);
}

}  // namespace gamecore
