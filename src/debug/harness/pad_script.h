#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <SDL.h>
#include "../debug_hooks_backend.h"

namespace aom::dbg {

#if AOM_DEBUG_TOOLS
namespace pad_script_detail {

// stick < 0: a button press; otherwise the packet index (RX, RY, LX, LY) set to `value`.
// port: 0 (optionally prefixed "p1."), or 1 for a token named with the prefix "p2." (coop's second pad,
// e.g. 3000:p2.rx=255:60). connect: 0 or 1 for a "disconnect" / "connect" token (the port's connection from
// that tick on), else -1.
struct ScriptPress {
    std::uint32_t tick;
    std::uint32_t hold;
    std::uint16_t bit;
    const char* name;
    int stick;
    std::uint8_t value;
    int port;
    int connect = -1;
};

inline const std::vector<ScriptPress>& script() {
    namespace PadButton = ::kernel::PadButton;
    static const std::vector<ScriptPress> presses = [] {
        std::vector<ScriptPress> out;
        const char* env = std::getenv("AOM_PAD_SCRIPT");
        if (!env)
            return out;
        static const struct {
            const char* name;
            std::uint16_t bit;
        } kNames[] = {{"select", PadButton::SELECT},
                      {"l3", PadButton::L3},
                      {"r3", PadButton::R3},
                      {"start", PadButton::START},
                      {"up", PadButton::UP},
                      {"right", PadButton::RIGHT},
                      {"down", PadButton::DOWN},
                      {"left", PadButton::LEFT},
                      {"l2", PadButton::L2},
                      {"r2", PadButton::R2},
                      {"l1", PadButton::L1},
                      {"r1", PadButton::R1},
                      {"triangle", PadButton::TRIANGLE},
                      {"circle", PadButton::CIRCLE},
                      {"cross", PadButton::CROSS},
                      {"square", PadButton::SQUARE}};
        const char* p = env;
        while (*p) {
            char* end = nullptr;
            const unsigned long tick = std::strtoul(p, &end, 10);
            if (end == p || *end != ':')
                break;
            p = end + 1;
            int port = 0;
            if (std::strncmp(p, "p2.", 3) == 0) {
                port = 1;
                p += 3;
            } else if (std::strncmp(p, "p1.", 3) == 0) {
                p += 3;
            }
            const char* nameEnd = p;
            while (*nameEnd && *nameEnd != ':' && *nameEnd != ',' && *nameEnd != '=')
                ++nameEnd;
            static const char* const kSticks[] = {"rx", "ry", "lx", "ly"};
            int stick = -1;
            unsigned long value = 0;
            const char* next = nameEnd;
            if (*nameEnd == '=') {
                for (int k = 0; k < 4; ++k) {
                    if (nameEnd - p == 2 && std::strncmp(kSticks[k], p, 2) == 0)
                        stick = k;
                }
                value = std::strtoul(nameEnd + 1, &end, 10);
                next = end;
            }
            unsigned long hold = 1;
            if (*next == ':') {
                hold = std::strtoul(next + 1, &end, 10);
                next = end;
            }
            if (stick >= 0) {
                out.push_back({static_cast<std::uint32_t>(tick), static_cast<std::uint32_t>(hold ? hold : 1), 0,
                               kSticks[stick], stick, static_cast<std::uint8_t>(value > 255 ? 255 : value), port});
            }
            for (int c = 0; c < 2 && stick < 0; ++c) {
                static const char* const kConnect[2] = {"disconnect", "connect"};
                if (std::strlen(kConnect[c]) == static_cast<std::size_t>(nameEnd - p) &&
                    std::strncmp(kConnect[c], p, nameEnd - p) == 0)
                    out.push_back({static_cast<std::uint32_t>(tick), 1, 0, kConnect[c], -1, 0, port, c});
            }
            for (const auto& n : kNames) {
                if (stick >= 0)
                    break;
                if (std::strlen(n.name) == static_cast<std::size_t>(nameEnd - p) &&
                    std::strncmp(n.name, p, nameEnd - p) == 0) {
                    out.push_back({static_cast<std::uint32_t>(tick), static_cast<std::uint32_t>(hold ? hold : 1), n.bit,
                                   n.name, -1, 0, port});
                }
            }
            p = (*next == ',') ? next + 1 : next;
            if (*p == '\0')
                break;
        }
        SDL_Log("[pad-script] %u scripted press(es) from AOM_PAD_SCRIPT", static_cast<unsigned>(out.size()));
        return out;
    }();
    return presses;
}

}  // namespace pad_script_detail
#endif

// The script names at least one press for `port`: a hidden run then feeds that port with no controller.
inline bool padScriptUsesPort(int port) {
#if AOM_DEBUG_TOOLS
    for (const auto& s : pad_script_detail::script())
        if (s.port == port && s.connect < 0)
            return true;
#else
    (void)port;
#endif
    return false;
}

// The connection the script sets for `port` at pad tick `tick`: the latest connect / disconnect token at
// or before it (1 / 0), or -1 when none applies.
inline int padScriptConnection(int port, std::uint32_t tick) {
    int c = -1;
#if AOM_DEBUG_TOOLS
    std::uint32_t at = 0;
    for (const auto& s : pad_script_detail::script())
        if (s.connect >= 0 && s.port == port && tick >= s.tick && (c < 0 || s.tick >= at)) {
            c = s.connect;
            at = s.tick;
        }
#else
    (void)port;
    (void)tick;
#endif
    return c;
}

// One host press from the F1 debug UI (player_cheats.h): padInjectBits() is held on pad 0 for
// padInjectTicks() ticks, then released.
inline std::uint16_t& padInjectBits() {
    static std::uint16_t bits = 0;
    return bits;
}
inline std::uint32_t& padInjectTicks() {
    static std::uint32_t ticks = 0;
    return ticks;
}

// True while a host tool (the free-fly camera) owns the keyboard, mouse and pad: pad 0 then
// reaches the game released, with centred sticks.
inline bool& padHeldByHost() {
    static bool held = false;
    return held;
}

inline std::uint32_t& padScriptTick() {
    static std::uint32_t tick = 0;
    return tick;
}

// The buttons the script holds on `port` at the pad's latest tick (a set bit is held), for host menus that
// read SDL instead of the pad packet.
inline std::uint16_t padScriptHeld(int port = 0) {
    std::uint16_t bits = 0;
#if AOM_DEBUG_TOOLS
    if (port == 0 && padInjectTicks() != 0)  // a host press (the F1 UI, a probe) is held on the pad too
        bits = padInjectBits();
    const std::uint32_t tick = padScriptTick();
    for (const auto& s : pad_script_detail::script())
        if (s.stick < 0 && s.port == port && tick >= s.tick && tick < s.tick + s.hold)
            bits = static_cast<std::uint16_t>(bits | s.bit);
#else
    (void)port;
#endif
    return bits;
}

// Clears the bits of every scripted press active at `tick` from `port`'s raw (active-low) buttons.
inline std::uint16_t padScriptApply(std::uint32_t tick, std::uint16_t raw, int port = 0) {
#if AOM_DEBUG_TOOLS
    if (port == 0)
        padScriptTick() = tick;
    if (port == 0 && padHeldByHost())
        return 0xFFFF;
    if (port == 0 && padInjectTicks() != 0) {
        raw = static_cast<std::uint16_t>(raw & ~padInjectBits());
        if (--padInjectTicks() == 0)
            padInjectBits() = 0;
    }
    for (const auto& s : pad_script_detail::script()) {
        if (s.stick >= 0 || s.port != port || s.connect >= 0)
            continue;
        if (tick >= s.tick && tick < s.tick + s.hold) {
            raw = static_cast<std::uint16_t>(raw & ~s.bit);
            if (tick == s.tick)
                SDL_Log("[pad-script] tick=%u press %s%s", tick, port ? "p2." : "", s.name);
        }
    }
#else
    (void)tick;
    (void)port;
#endif
    return raw;
}

// Overrides `port`'s stick bytes (packet order RX, RY, LX, LY) with every scripted stick token
// active at `tick`.
inline void padScriptSticks(std::uint32_t tick, std::uint8_t* sticks, int port = 0) {
#if AOM_DEBUG_TOOLS
    if (port == 0 && padHeldByHost()) {
        std::memset(sticks, 128, 4);
        return;
    }
    for (const auto& s : pad_script_detail::script()) {
        if (s.stick < 0 || s.port != port)
            continue;
        if (tick >= s.tick && tick < s.tick + s.hold) {
            sticks[s.stick] = s.value;
            if (tick == s.tick)
                SDL_Log("[pad-script] tick=%u %s%s=%u", tick, port ? "p2." : "", s.name, s.value);
        }
    }
#else
    (void)tick;
    (void)sticks;
    (void)port;
#endif
}

}  // namespace aom::dbg
