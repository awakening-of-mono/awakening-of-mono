#pragma once
// Photo mode's image pass (PC feature, photo mode; no PS2 equivalent):
// the colour controls, filter, vignette, grain, roll and aspect-ratio bars over the photo frame, drawn into
// the display once the game's draws are done and before the panel's (GsVramBackend::drawPhotoImageAt), and the
// strength of the game's own bloom and fog, and the depth of
// field from the display's depth. Only photo
// frames run any of it; with every value neutral nothing is drawn or scaled.
#include <SDL.h>

#include <cstdint>

namespace kernel {

struct GsVramBackend;

struct PhotoImage {
    float exposureEv = 0.0f;                   // -2..2
    float contrast = 1.0f, saturation = 1.0f;  // 0..2
    float temperature = 0.0f, tint = 0.0f;     // -1..1
    int filter = 0;                            // 0 none, 1 black and white, 2 sepia, 3 high contrast, 4 warm, 5 cold
    float bloom = 1.0f, fog = 1.0f;            // 0..2 of the game's
    float vignette = 0.0f, grain = 0.0f;       // 0..1
    float rollDeg = 0.0f;                      // -90..90, positive turns the image clockwise
    float aspect = 0.0f;                       // the crop's width / height; 0: the screen
    bool dof = false;                          // depth of field
    float focusInv = 1.0f / 12.0f;             // 1 / the focus distance in world units; 0: infinity
    std::uint32_t seed = 0;                    // the grain's, new each time photo mode opens
    bool frame = false;                        // a photo frame is being drawn
    bool forcePass = false;                    // test harness (AOM_PHOTO_IMG force): run the pass although neutral
    // The crop of the last photo frame: fractions of the shown display, x0, y0, x1, y1 from the top left. Saving
    // (step 8) cuts the picture to it.
    float crop[4] = {0.0f, 0.0f, 1.0f, 1.0f};

    bool passNeutral() const {
        return exposureEv == 0.0f && contrast == 1.0f && saturation == 1.0f && temperature == 0.0f && tint == 0.0f &&
               filter == 0 && vignette == 0.0f && grain == 0.0f && rollDeg == 0.0f && aspect == 0.0f && !dof;
    }
};

inline PhotoImage& photoImage() {
    static PhotoImage p;
    return p;
}

// Photo mode opened: every control neutral and a new grain seed.
inline void photoImageReset() {
    PhotoImage& p = photoImage();
    p = PhotoImage{};
    p.seed = static_cast<std::uint32_t>(SDL_GetPerformanceCounter() & 0x3FFu);
}
// A photo frame starts / ends (runtime::presentPhotoFrame): the crop for this frame and whether the pass runs.
// photo_image_draw_backend.h.
inline void photoImageBeginFrame();
inline void photoImageEndFrame();

}  // namespace kernel
