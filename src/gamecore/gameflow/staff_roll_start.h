#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
inline void* texSearchMopByName(const char* name);                       // tex/tex_object.h
inline void drawDemoBar(float alpha, int32_t layer, int32_t barHeight);  // render/screen_overlay_draw.h
}  // namespace manager
namespace gamecore {
inline void scrRun();  // script/scr_condition.h
}
inline uint32_t staffRollProcessText(uint32_t mop);  // staff_roll_text.h
inline int32_t staffRollMeasureHeight();             // staff_roll_text.h
extern "C" void aom_staffRollCreditsBegin();         // link/bridges/draw_dispatch.h
extern "C" void aom_staffRollCreditsEnd();

// Exact port of StaffRollStart (RETAIL GAMECORE 0x401263D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40122920 -- the script object is handed the staffroll_font_256 mop
// UPGRADED: mods -- StaffRollStart is hookable
inline void StaffRollStart() {
    AOM_MOD_HOOK(StaffRollStart);
    using ::kernel::ps2mem::ps2ptr;
    if (staffRollActive() == 0) {
        const uint32_t mop = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::texSearchMopByName(ps2ptr<const char>(cell::gamecore::strStaffrollFont256))));
        ::gamecore::createScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::runFadeTransitionLoop),
            static_cast<int32_t>(mop), ::kernel::rootPtn, 0x2000, 0, 9, 0, 0);
    }
}

// Exact port of runFadeTransitionLoop (RETAIL GAMECORE 0x40126198), unnamed FUN_40126198
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401227E0 -- scroll from the measured height, timed fade-out, demo bar on layer 28
// UPGRADED: font text -- puts the port credits and dedication before the staff roll's closing copyright
// UPGRADED: mods -- runFadeTransitionLoop is hookable
inline void runFadeTransitionLoop(uint32_t mop) {
    AOM_MOD_HOOK(runFadeTransitionLoop, mop);
    using ::kernel::ps2mem::ps2ptr;
    int32_t& active = staffRollActive();
    float& timer = staffRollTimer();
    int32_t* const line = &staffRollLine();
    int32_t* const clip = &staffRollClip();
    int32_t* const rgba = &staffRollRgba();

    staffRollGlyphHeight() = 16;
    staffRollLineHeight() = 16;
    staffRollGlyphWidth() = 16;
    staffRollShadowDy() = 8;
    staffRollShadowEnable() = 1;
    staffRollScrollAlignShift() = 4;
    staffRollFadeTime() = 2.0f;
    timer = 5.0f;
    staffRollScrollRate() = 200.0f;
    staffRollShadowDx() = 8;
    staffRollAlpha() = 1.0f;
    ::staffRollScrollY() = 0;
    aom_staffRollCreditsBegin();
    const float height = static_cast<float>(staffRollMeasureHeight());
    float scroll = 0.0f;
    active = 1;

    do {
        line[0] = 0;
        float dt = gcGlobal()->gameDelta;  // gcGlobalVar+0x180
        const int32_t w = ::kernel::getDrawScreenWidth();
        clip[0] = 0;
        line[1] = w << 4;
        clip[1] = 1024;
        clip[2] = (::kernel::getDrawScreenHeight() - 64) << 4;
        clip[3] = ::kernel::getDrawScreenHeight() << 4;
        rgba[3] = 128;
        rgba[2] = 128;
        rgba[1] = 128;
        rgba[0] = 128;
        if (staffRollProcessText(mop) != 0) {
            const float left = timer - dt;
            dt = 0.0f;
            timer = left;
            if (left < 0.0f) {
                const float fadeLen = staffRollFadeTime();
                if (fadeLen + left < 0.0f)
                    active = 0;
                staffRollAlpha() = (timer + fadeLen) / fadeLen;
            }
        }
        scroll += dt;
        ::staffRollScrollY() = -static_cast<int32_t>(scroll * height / staffRollScrollRate());
        ::manager::drawDemoBar(1.0f, 28, 64);
        ::gamecore::scrRun();
    } while (active != 0);
    aom_staffRollCreditsEnd();
}

namespace gamecore {
extern int32_t DldSysUndefSymbol;  // Null marker
}

#include "../stage/seamless_stage.h"
// === end transitional wrapper ===
