#pragma once
// What the Options entries with Add from File and Remove share (PC upgrade): Texture Pack
// (texture_pack_ui_backend.h) and Subtitle Font (subtitle_font_ui_backend.h).
#include <SDL.h>
#ifdef _WIN32
#include "../../kernel/platform/sdl_syswm_backend.h"
#endif

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>

#include "../../kernel/platform/file_picker_backend.h"
#include "../../kernel/platform/window_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"

namespace gamecore {
namespace optionsUi {

namespace mui = ::manager::menuui;

inline std::string tr(const char* key);                                              // options_ui_backend.h
inline std::string fill(std::string s, const char* name, const std::string& value);  // same

// name, cut with "..." where it is wider than `room` at `line`.
inline std::string shortName(const std::string& name, float room, float line) {
    if (mui::textWidth(name, line) <= room)
        return name;
    std::string s = name;
    while (!s.empty() && mui::textWidth(s + "...", line) > room) {
        std::size_t at = s.size() - 1;
        while (at > 0 && (static_cast<unsigned char>(s[at]) & 0xC0) == 0x80)
            --at;
        s.erase(at);
    }
    return s.erase(s.find_last_not_of(' ') + 1) + "...";
}

class FileChoiceFlow {
public:
    virtual ~FileChoiceFlow() = default;
    virtual bool active() const = 0;
    // The buttons do something in the popup on screen, so its legend shows.
    virtual bool answerable() const = 0;
    // The choice in force is one the game may remove.
    virtual bool canRemove() const = 0;
    virtual void add() = 0;
    virtual void askRemove() = 0;
    virtual void update(const mui::MenuInput& in) = 0;
    virtual void draw(const mui::DrawCtx& c, std::uint32_t ink, float bottom) = 0;

protected:
    struct Pick {
        ::kernel::platform::PickResult result;
        std::atomic<bool> done{false};
    };
    static constexpr Uint32 kQuietMs = 300;  // a file read this fast shows no "Adding" before the next popup

    // The system's file picker on a thread of its own. testEnv, in the environment, stands in for it in tests: paths
    // apart by ';', one for each Add.
    std::shared_ptr<Pick> startPick(const char* testEnv, const char* titleKey,
                                    ::kernel::platform::PickResult (*picker)(const char*, void*)) {
        auto pick = std::make_shared<Pick>();
        if (const std::string f = testFile(testEnv); !f.empty()) {
            pick->result = ::kernel::platform::openPickedFile(f);
            pick->done = true;
            return pick;
        }
        void* owner = nullptr;
#ifdef _WIN32
        SDL_SysWMinfo wmi;
        SDL_VERSION(&wmi.version);
        if (SDL_Window* w = ::kernel::platform::HostWindowBackend::get().window; w && SDL_GetWindowWMInfo(w, &wmi))
            owner = wmi.info.win.window;
#endif
        std::thread([pick, picker, title = tr(titleKey), owner] {
            pick->result = picker(title.c_str(), owner);
            pick->done = true;
        }).detach();
        return pick;
    }

    static std::string shown(const std::string& name) { return shortName(name, 330.0f, mui::kPopupBodyLine); }

    // Confirm, Back or a click on the only row, Cancel.
    static bool cancelPressed(const mui::MenuInput& in, const mui::PopupLaid& laid) {
        if (in.mousePressed && !laid.rows.empty()) {
            const mui::PopupLaid::Rect& r = laid.rows[0];
            if (in.mouseX >= r.x0 && in.mouseX < r.x1 && in.mouseY >= r.y0 && in.mouseY < r.y1)
                return true;
        }
        return in.confirm || in.back;
    }

private:
    std::string testFile(const char* env) {
        const char* const v = std::getenv(env);
        const std::string all = v ? v : "";
        if (testAt_ >= all.size())
            return {};
        const std::size_t end = std::min(all.find(';', testAt_), all.size());
        const std::string one = all.substr(testAt_, end - testAt_);
        testAt_ = end + 1;
        return one;
    }
    std::size_t testAt_ = 0;
};

}  // namespace optionsUi
}  // namespace gamecore
