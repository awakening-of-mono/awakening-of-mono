#pragma once

#include <cstddef>
#include "../../kernel/kernel_decls.h"

namespace gamecore {

// nico_execHorseCloth's 396-byte frame, which updateParticleWithFrustumClip gets as clothParams: three clip volumes,
// each a node frame, its inverse and the squared radius points are pushed out to.
struct HorseClothClipFrame {
    ::kernel::Mat4 frame0;
    ::kernel::Mat4 frame0Inv;
    ::kernel::Mat4 frame1;
    ::kernel::Mat4 frame1Inv;
    ::kernel::Mat4 frame2;
    ::kernel::Mat4 frame2Inv;
    float radiusSq[3];
};
static_assert(offsetof(HorseClothClipFrame, frame0) == 0x0);
static_assert(offsetof(HorseClothClipFrame, frame0Inv) == 0x40);
static_assert(offsetof(HorseClothClipFrame, frame1) == 0x80);
static_assert(offsetof(HorseClothClipFrame, frame1Inv) == 0xC0);
static_assert(offsetof(HorseClothClipFrame, frame2) == 0x100);
static_assert(offsetof(HorseClothClipFrame, frame2Inv) == 0x140);
static_assert(offsetof(HorseClothClipFrame, radiusSq) == 0x180);
static_assert(sizeof(HorseClothClipFrame) == 396);

}  // namespace gamecore
