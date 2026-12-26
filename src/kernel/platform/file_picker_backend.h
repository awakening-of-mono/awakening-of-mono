#pragma once
// Host file picker for the first-start import (PC upgrade), per
// platform: Windows' system open dialog; Linux's zenity or kdialog, else the screen asks for a typed path; the
// Android app's system document picker. SDL2 has no file dialog. Its own translation unit: commdlg.h and
// objbase.h do not compile after the headers main.cpp's unity build has already pulled in.
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

namespace kernel {
namespace platform {

enum class PickKind { Picked, Cancelled, TypePath, Refused };
struct PickResult {
    PickKind kind = PickKind::Cancelled;
    std::string path;        // UTF-8, with Picked
    std::string reasonKey;   // with Refused (pickModFile only): the player's mods_why_* text
    bool temporary = false;  // path is a copy made for this pick; the caller deletes it
    // With Picked, from pickTexturePack and pickFontFile, and from pickGameImage in the Android app (then without a path).
    std::shared_ptr<std::FILE> file;  // open for reading; may be a pipe
    // pickTexturePack and pickFontFile only, with Picked.
    std::string name;                 // the file's name as the player knows it
    std::uint64_t size = 0;           // 0: not known
};

// Blocks until the player answers, so it runs on its own thread. title: UTF-8; owner: the game window's HWND on
// Windows, so the dialog stays in front of it, and ignored elsewhere. Refused: chosen, but it cannot be opened.
PickResult pickGameImage(const char* title, void* owner);
// The same for the Mods page's Add from file: a mod's .zip or its mod.json; in the Android app a .zip only, copied into
// the app's storage, since a document there has no path and no reachable neighbours.
PickResult pickModFile(const char* title, void* owner);
// The same for a texture pack's .zip, handed over open: in the Android app a document has no path, and one that cannot
// be opened is Refused. openPickedFile is its answer for a path.
PickResult pickTexturePack(const char* title, void* owner);
PickResult openPickedFile(const std::string& path);
// The same for a font: a .ttf, .otf or .ttc.
PickResult pickFontFile(const char* title, void* owner);

}  // namespace platform
}  // namespace kernel
