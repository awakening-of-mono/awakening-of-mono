#pragma once
// What the player did with crash reports: the reports not to be offered again and the signatures a report was opened
// for, in aom_crash_reports.txt in the data location ("dismissed <report file name> <its write time>",
// "opened <signature>"; the newest kKeep of each).
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "data_location_backend.h"

namespace kernel {
namespace platform {
namespace crash_state {

inline constexpr std::size_t kKeep = 50;

struct State {
    std::vector<std::string> dismissed, opened;
};

inline std::filesystem::path file() {
    return dataRoot() / "aom_crash_reports.txt";
}

inline State& state() {
    static State s = [] {
        State out;
        std::ifstream in(file(), std::ios::binary);
        for (std::string line; std::getline(in, line);) {
            while (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.rfind("dismissed ", 0) == 0)
                out.dismissed.push_back(line.substr(10));
            else if (line.rfind("opened ", 0) == 0)
                out.opened.push_back(line.substr(7));
        }
        return out;
    }();
    return s;
}

inline bool has(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

inline void add(std::vector<std::string>& v, const std::string& s) {
    if (s.empty() || has(v, s))
        return;
    v.push_back(s);
    if (v.size() > kKeep)
        v.erase(v.begin(), v.end() - static_cast<std::ptrdiff_t>(kKeep));
    const std::filesystem::path path = file(), tmp = dataRoot() / "aom_crash_reports.txt.tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        for (const std::string& d : state().dismissed)
            out << "dismissed " << d << "\n";
        for (const std::string& o : state().opened)
            out << "opened " << o << "\n";
        if (!out.flush())
            return;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

inline void dismiss(const std::string& report) {
    add(state().dismissed, report);
}
inline void opened(const std::string& signature) {
    add(state().opened, signature);
}
inline bool isDismissed(const std::string& report) {
    return has(state().dismissed, report);
}
inline bool wasOpened(const std::string& signature) {
    return has(state().opened, signature);
}

}  // namespace crash_state
}  // namespace platform
}  // namespace kernel
