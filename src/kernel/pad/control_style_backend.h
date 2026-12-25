#pragma once
// Host Control Style presets over the game's ten-button configuration (no PS2 equivalent). Original is
// PlayerControlButtonContext_control_default; Modern moves seven actions to the shoulders and face
// buttons; Custom is the player's own layout, kept in the settings file (control_custom). A layout is
// written to every cell the option menu's store path leaves it in, so a memory-card save holds exactly
// what the original menu would have saved for the same layout. In co-op, player 2's layout (player = 1)
// lives in its option cells (platform/coop_options_backend.h) and the p2_control_style / p2_control_custom
// keys; the memory card holds player 1's only.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "bindings_backend.h"
#include "../isys/xff_import_backend.h"
#include "../memory/ps2_memory.h"
#include "../platform/settings_backend.h"

namespace kernel {
namespace bindings {

enum ControlStyle : int { kStyleOriginal, kStyleModern, kStyleCustom };

// Pad bit indices, as the button context holds them (the byte-swapped pad word the game tests).
namespace PadBit {
inline constexpr std::uint32_t L2 = 0, R2 = 1, L1 = 2, R1 = 3, TRIANGLE = 4, CIRCLE = 5, CROSS = 6, SQUARE = 7,
                               SELECT = 8, L3 = 9, R3 = 10, START = 11, UP = 12, RIGHT = 13, DOWN = 14, LEFT = 15;
}

using PadLayout = std::uint32_t[kPadActionCount];  // one bit index per pad action, in Action order

inline constexpr std::uint32_t kOptionMenuButtons =
    cell::gamecore::optionMenuButtons;                                      // option menu work +0x1C, the menu's copy
inline constexpr std::uint32_t kOptionFlags = cell::gamecore::optionFlags;  // _optionWork, saved on the memory card
// _optionWork index holding each context word (optionMenuParamSetLoadData / optionWorkWriteToSetters).
inline constexpr int kOptionIndexOfWord[10] = {15, 16, 8, 10, 9, 11, 7, 12, 13, 14};
inline constexpr std::uint32_t kBossInterestKey = cell::gamecore::bossInterestKey;  // setBossInterestKey: word 7
inline constexpr std::uint32_t kInterestKey = cell::gamecore::interestKey;          // setInterestKey: word 9
inline constexpr std::uint32_t kZoomKey = cell::gamecore::zoomKey;                  // setZoomKey: word 8

inline std::uint32_t& contextWord(std::uint32_t base, int word) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(base + 4u * static_cast<std::uint32_t>(word));
}

// The live layout (the button context the game reads).
inline void readPadLayout(PadLayout out) {
    for (int a = 0; a < kPadActionCount; ++a)
        out[a] = contextWord(kButtonContext, kContextWord[a]);
}

inline std::uint32_t padSlot(int action) {
    return action >= 0 && action < kPadActionCount ? contextWord(kButtonContext, kContextWord[action]) : 0xFFFFFFFFu;
}

// Writes a layout where optionWorkWriteToSetters leaves the menu's choice: the button context, the
// _optionWork words 7..16, the zoom / interest / boss-interest keys, and the menu's own copy.
inline void writePadLayout(const PadLayout in) {
    for (int a = 0; a < kPadActionCount; ++a) {
        const int w = kContextWord[a];
        contextWord(kButtonContext, w) = in[a];
        contextWord(kOptionMenuButtons, w) = in[a];
        contextWord(kOptionFlags, kOptionIndexOfWord[w]) = in[a];
    }
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(kBossInterestKey) = contextWord(kButtonContext, 7);
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(kInterestKey) = contextWord(kButtonContext, 9);
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(kZoomKey) = contextWord(kButtonContext, 8);
}

// False while the module exporting the default is not loaded.
inline bool originalPadLayout(PadLayout out) {
    const std::uint32_t exp = ::kernel::xff_import::resolveImport("PlayerControlButtonContext_control_default");
    if (exp == 0)
        return false;
    const std::uint32_t src = ::kernel::xff_import::rd32(exp);
    if (src == 0)
        return false;
    for (int a = 0; a < kPadActionCount; ++a)
        out[a] = contextWord(src, kContextWord[a]);
    return true;
}

// Modern (github.com/cylfox/sotc-camera-patches): Original with Action L1, Horse Control R1, Attack L2,
// Grab R2, View Colossus Circle, Center Camera Square, Camera Zoom Cross.
inline bool modernPadLayout(PadLayout out) {
    if (!originalPadLayout(out))
        return false;
    out[kAction] = PadBit::L1;
    out[kHorseControl] = PadBit::R1;
    out[kAttack] = PadBit::L2;
    out[kGrab] = PadBit::R2;
    out[kViewColossus] = PadBit::CIRCLE;
    out[kCenterCamera] = PadBit::SQUARE;
    out[kCameraZoom] = PadBit::CROSS;
    return true;
}

// The option menu offers every pad button but Select and Start.
inline bool isBindablePadBit(std::uint32_t bit) {
    return bit < 16 && bit != PadBit::SELECT && bit != PadBit::START;
}

// control_custom (player 2: p2_control_custom): ten bit indices in Action order, comma separated. False
// when no Custom set exists.
inline bool customPadLayout(PadLayout out, int player = 0) {
    const char* v = player == 1 ? ::kernel::platform::coop::p2Setting("p2_control_custom")
                                : ::kernel::platform::setting("AOM_CONTROL_CUSTOM");
    if (!v)
        return false;
    const char* p = v;
    for (int a = 0; a < kPadActionCount; ++a) {
        char* end = nullptr;
        const std::uint32_t n = std::strtoul(p, &end, 10);
        if (end == p || !isBindablePadBit(static_cast<std::uint32_t>(n)))
            return false;
        out[a] = static_cast<std::uint32_t>(n);
        p = end;
        while (*p == ',' || *p == ' ')
            ++p;
    }
    return true;
}

inline bool hasCustomStyle(int player = 0) {
    PadLayout l;
    return customPadLayout(l, player);
}

inline void saveCustomPadLayout(const PadLayout in, int player = 0) {
    std::string s;
    for (int a = 0; a < kPadActionCount; ++a)
        s += (a ? "," : "") + std::to_string(in[a]);
    ::kernel::platform::SettingsBackend::get().save(player == 1 ? "p2_control_custom" : "control_custom", s);
}

inline const char* styleName(int style) {
    return style == kStyleModern ? "modern" : style == kStyleCustom ? "custom" : "original";
}

inline int savedControlStyle(int player = 0) {
    const char* p2 = player == 1 ? ::kernel::platform::coop::p2Setting("p2_control_style") : nullptr;
    const char* v = p2 ? p2 : ::kernel::platform::setting("AOM_CONTROL_STYLE");
    if (v && std::strcmp(v, "modern") == 0)
        return kStyleModern;
    if (v && std::strcmp(v, "custom") == 0)
        return kStyleCustom;
    return kStyleOriginal;
}

inline bool sameLayout(const PadLayout a, const PadLayout b) {
    for (int i = 0; i < kPadActionCount; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}

inline bool styleLayout(int style, PadLayout out, int player = 0) {
    return style == kStyleModern   ? modernPadLayout(out)
           : style == kStyleCustom ? customPadLayout(out, player)
                                   : originalPadLayout(out);
}

inline const char* const kStyleKeys[2] = {"control_style", "p2_control_style"};

// Player 2's layout from its settings; false when p2_control_style is empty (player 1's layout applies).
inline bool p2SettingsLayout(PadLayout out) {
    PadLayout l;
    if (::kernel::platform::coop::p2Setting("p2_control_style") == nullptr || !styleLayout(savedControlStyle(1), l, 1))
        return false;
    for (int a = 0; a < kPadActionCount; ++a)
        out[a] = l[a];
    return true;
}

// A player's layout: player 1's live one (readPadLayout); player 2's cells once registered, before that its
// settings, else player 1's.
inline void readPlayerLayout(PadLayout out, int player) {
    namespace coop = ::kernel::platform::coop;
    if (player == 0) {
        readPadLayout(out);
        return;
    }
    if (coop::state().playerObj[1] != 0) {
        for (int a = 0; a < kPadActionCount; ++a)
            out[a] = coop::buttonWord(1, kContextWord[a]);
        return;
    }
    readPadLayout(out);
    p2SettingsLayout(out);
}

inline std::uint32_t playerPadSlot(int action, int player) {
    if (player == 0)
        return padSlot(action);
    PadLayout l;
    readPlayerLayout(l, player);
    return action >= 0 && action < kPadActionCount ? l[action] : 0xFFFFFFFFu;
}

// Writes a layout into option cells: the button context and the three camera keys taken from it.
inline void layoutToCells(const PadLayout in, ::kernel::platform::coop::OptionCells& c) {
    for (int a = 0; a < kPadActionCount; ++a)
        c.buttons[kContextWord[a]] = in[a];
    c.keys[0] = c.buttons[7];
    c.keys[2] = c.buttons[9];
    c.keys[3] = c.buttons[8];
}

// Player 1: writePadLayout. Player 2: its cells while registered (its registration reads the settings).
inline void writePlayerLayout(const PadLayout in, int player) {
    namespace coop = ::kernel::platform::coop;
    if (player == 0) {
        writePadLayout(in);
        return;
    }
    if (coop::state().playerObj[1] == 0)
        return;
    if (coop::state().active == 1) {
        coop::OptionCells live;
        coop::captureOptions(live);
        layoutToCells(in, live);
        coop::applyOptions(live);
    } else {
        layoutToCells(in, coop::optionRecords()[1]);
    }
}

// Player `player`'s option cells at its registration: a copy of the live (player 1's) cells, then player
// 2's settings over them.
inline void initCoopPlayerOptions(int player) {
    namespace coop = ::kernel::platform::coop;
    coop::OptionCells& r = coop::optionRecords()[player];
    coop::captureOptions(r);
    if (player != 1)
        return;
    PadLayout l;
    if (p2SettingsLayout(l))
        layoutToCells(l, r);
    coop::overlayP2Camera(r);
    std::fprintf(
        stderr, "[coop-opt] player 2 options: buttons %u %u %u %u %u %u %u %u %u %u camera %d %d %d %d %d %d\n",
        r.buttons[0], r.buttons[1], r.buttons[2], r.buttons[3], r.buttons[4], r.buttons[5], r.buttons[6], r.buttons[7],
        r.buttons[8], r.buttons[9], r.camera[0], r.camera[1], r.camera[2], r.camera[3], r.camera[4], r.camera[5]);
}

// The style a player's layout is: the saved choice when the layout still is that style, else the preset
// it equals, else Custom (a memory card can bring a layout no preset holds).
inline int controlStyle(int player = 0) {
    PadLayout live, l;
    readPlayerLayout(live, player);
    const int saved = savedControlStyle(player);
    if (saved == kStyleCustom && customPadLayout(l, player) && sameLayout(live, l))
        return kStyleCustom;
    if (saved == kStyleModern && modernPadLayout(l) && sameLayout(live, l))
        return kStyleModern;
    if (originalPadLayout(l) && sameLayout(live, l))
        return kStyleOriginal;
    if (modernPadLayout(l) && sameLayout(live, l))
        return kStyleModern;
    return kStyleCustom;
}

// Modern opens and holds the parachute with Action alone: true when a control row that begins with Grab tests the script
// control key `statusBit` and it is the parachute's (ScriptCtrlDef_SCRPlayerParachute), for an object whose player plays
// Modern. Grab in the air then only grips, hangs and mounts. Original and Custom keep both buttons.
// Name invented: not in the binary
inline bool modernGrabSkipsParachute(std::uint32_t obj, std::uint32_t statusBit) {
    if (controlStyle(::kernel::platform::coop::playerOfObject(obj)) != kStyleModern)
        return false;
    return statusBit == ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRPlayerParachute", 4u);
}

// Applies a style's layout and records the choice. Original and Modern also set the four entries that
// go with them (Camera Recentering, Aim Follows Camera, Aim Stick, Back Button; player 2 the first three,
// the Back Button being the shared menus'); Custom leaves them. False, and nothing changes, when the style has no
// layout (Custom before a set exists, or the default unloaded).
inline bool setControlStyle(int style, int player = 0) {
    PadLayout l;
    if (!styleLayout(style, l, player))
        return false;
    writePlayerLayout(l, player);
    ::kernel::platform::SettingsBackend& s = ::kernel::platform::SettingsBackend::get();
    s.save(kStyleKeys[player], styleName(style));
    if (style == kStyleOriginal || style == kStyleModern) {
        const bool modern = style == kStyleModern;
        s.saveFlag(player ? "p2_cam_no_recenter" : "cam_no_recenter", modern);
        s.saveFlag(player ? "p2_cam_aim_turns_player" : "cam_aim_turns_player", modern);
        s.saveFlag(player ? "p2_aim_right_stick" : "aim_right_stick", modern);
        if (player == 0)
            s.save("back_button", modern ? "circle" : "triangle");
    }
    return true;
}

// Gives an action a pad button; the action that held it takes this action's old button (as
// optionButtonConfigSwap). The result becomes the Custom set and the style Custom. False for Select,
// Start or a bit that is not a pad button.
inline bool bindPadSlot(int action, std::uint32_t bit, int player = 0) {
    if (action < 0 || action >= kPadActionCount || !isBindablePadBit(bit))
        return false;
    PadLayout l;
    readPlayerLayout(l, player);
    const std::uint32_t old = l[action];
    for (int a = 0; a < kPadActionCount; ++a)
        if (a != action && l[a] == bit)
            l[a] = old;
    l[action] = bit;
    writePlayerLayout(l, player);
    saveCustomPadLayout(l, player);
    ::kernel::platform::SettingsBackend::get().save(kStyleKeys[player], styleName(kStyleCustom));
    return true;
}

// The Bindings screen's Restore Defaults: the Original pad layout and (player 1's screen) the default
// keys; the Custom set and the three style entries are kept.
inline bool restoreOriginalBindings(int player = 0) {
    PadLayout l;
    if (player == 0)
        restoreDefaultKeys();
    if (!originalPadLayout(l))
        return false;
    writePlayerLayout(l, player);
    ::kernel::platform::SettingsBackend::get().save(kStyleKeys[player], styleName(kStyleOriginal));
    return true;
}

// The pad bit (PadBit) a pressed kernel::PadButton mask names, for the Bindings popup; 0xFFFFFFFF when
// the mask holds no bindable button.
inline std::uint32_t padBitOfButton(std::uint16_t padButton) {
    for (std::uint32_t b = 0; b < 16; ++b)
        if ((padButton & (1u << (b ^ 8u))) != 0 && isBindablePadBit(b))
            return b;
    return 0xFFFFFFFFu;
}

}  // namespace bindings
}  // namespace kernel
