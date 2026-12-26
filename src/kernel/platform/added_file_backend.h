#pragma once
// What the texture packs and the fonts a player adds from inside the game share (PC upgrade, no PS2 equivalent): names
// that come from outside made safe to store, the wait for a picked pipe's data, and the rename that puts a finished file
// or folder in place.
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <thread>
#ifdef __APPLE__
#include <sys/select.h>
#elif !defined(_WIN32)
#include <poll.h>
#endif

#include "data_location_backend.h"

namespace kernel {
namespace platform {
namespace addedfile {

inline std::string lower(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// One part of a path that every platform stores as given: valid UTF-8, none of the characters Windows refuses, no
// device name, no dot or space at its end. {} go too, for the menu reads them as a button's picture.
inline std::string safePart(const std::string& s, std::size_t maxChars) {
    std::string out;
    std::size_t chars = 0;
    for (std::size_t i = 0; i < s.size() && chars < maxChars; ++chars) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const std::size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c < 0xF5 ? 4 : 0;
        bool good = n == 1 ? c >= 0x20 && c != 0x7F && std::string("<>:\"/\\|?*{}").find(s[i]) == std::string::npos
                           : n != 0 && c >= 0xC2 && i + n <= s.size();
        for (std::size_t k = 1; good && k < n; ++k)
            good = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        if (good && n == 3) {  // no surrogates and no overlong forms, which a path conversion throws on
            const unsigned char d = static_cast<unsigned char>(s[i + 1]);
            good = !(c == 0xE0 && d < 0xA0) && !(c == 0xED && d >= 0xA0);
        } else if (good && n == 4) {
            const unsigned char d = static_cast<unsigned char>(s[i + 1]);
            good = !(c == 0xF0 && d < 0x90) && !(c == 0xF4 && d >= 0x90);
        }
        if (good)
            out.append(s, i, n);
        else
            out += '_';
        i += good ? n : 1;
    }
    out.erase(out.find_last_not_of(". ") + 1);
    const std::string stem = lower(out.substr(0, out.find('.')));
    const bool numbered = stem.size() == 4 && stem[3] >= '0' && stem[3] <= '9';
    if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul" ||
        (numbered && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0)))
        out.insert(0, "_");
    return out;
}

// A file name's stem without the " (1)" a browser gives a second download.
inline std::string withoutCopyNumber(std::string stem) {
    if (const std::size_t open = stem.rfind(" ("); open != std::string::npos && open > 0 && stem.back() == ')') {
        const std::string n = stem.substr(open + 2, stem.size() - open - 3);
        if (!n.empty() && n.size() <= 2 && n.find_first_not_of("0123456789") == std::string::npos)
            stem.erase(open);
    }
    return stem;
}

#ifndef _WIN32
// As poll(): above 0 when fd can be read, 0 after ms without data, -1 with errno.
inline int waitForData(int fd, int ms) {
#ifdef __APPLE__  // poll() misses the data of a macOS FIFO
    fd_set one;
    FD_ZERO(&one);
    FD_SET(fd, &one);
    timeval wait = {ms / 1000, ms % 1000 * 1000};
    return select(fd + 1, &one, nullptr, nullptr, &wait);
#else
    pollfd p = {fd, POLLIN, 0};
    return poll(&p, 1, ms);
#endif
}
#endif

// Renames a file (over one of that name) or a folder. Windows refuses to move a folder while a file in it is open: the
// pack in force may be loading one, and a virus scanner reads what was just written.
inline bool moveInto(const std::filesystem::path& from, const std::filesystem::path& to) {
    std::error_code ec;
    for (int k = 0; k < 30; ++k) {
        ec.clear();
        std::filesystem::rename(from, to, ec);
        if (!ec)
            return true;
        if (ec == std::errc::no_such_file_or_directory)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::fprintf(stderr, "[add-file] cannot move %s: %s\n", dataPathToUtf8(from).c_str(), ec.message().c_str());
    return false;
}

}  // namespace addedfile
}  // namespace platform
}  // namespace kernel
