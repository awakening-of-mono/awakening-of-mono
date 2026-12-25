#pragma once
// The GitHub pages the game opens: one of the five
// issue forms with the fields the game knows filled in, or a search for a crash signature. Every address is the fixed
// base below plus percent-encoded values, shorter than kMaxUrl.
#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace kernel {
namespace platform {
namespace issue_url {

inline constexpr const char* kRepo = "awakening-of-mono/awakening-of-mono";  // owner/name, only here
inline const std::string kIssues = std::string("https://github.com/") + kRepo + "/issues";
inline constexpr std::size_t kMaxUrl = 8192;

enum class Form { Crash, Bug, Ps2Difference, Performance, Mods };

using Fields = std::map<std::string, std::string>;

// Percent-encoded UTF-8 (RFC 3986's unreserved characters stay). A carriage return is dropped, and a byte that is not
// part of a UTF-8 sequence becomes "?": GitHub refuses a query that does not decode.
inline std::string encode(const std::string& s) {
    static const char* const kHex = "0123456789ABCDEF";
    std::string out;
    auto put = [&](unsigned char c) {
        const bool plain = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                           c == '_' || c == '.' || c == '~';
        if (plain) {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 15];
        }
    };
    for (std::size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const std::size_t n = c < 0x80                 ? 1
                              : c >= 0xC2 && c <= 0xDF ? 2
                              : (c >> 4) == 14         ? 3
                              : c >= 0xF0 && c <= 0xF4 ? 4
                                                       : 0;
        bool ok = n != 0 && i + n <= s.size();
        for (std::size_t k = 1; ok && k < n; ++k)
            ok = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        if (!ok) {
            put('?');
            ++i;
            continue;
        }
        if (c != '\r')
            for (std::size_t k = 0; k < n; ++k)
                put(static_cast<unsigned char>(s[i + k]));
        i += n;
    }
    return out;
}

inline std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> out;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t nl = std::min(text.find('\n', at), text.size());
        out.push_back(text.substr(at, nl - at));
        at = nl + 1;
    }
    while (!out.empty() && out.back().find_first_not_of(" \r\t") == std::string::npos)
        out.pop_back();
    return out;
}

// A line that would read as one of the form's own "### <label>" headings (issue_reports.js splits there) is indented.
inline std::string safeLine(const std::string& line) {
    return line.rfind("###", 0) == 0 ? " " + line : line;
}

// A field while the address is fitted: its lines, and how many were cut from its end (or its start).
struct Cut {
    std::string id;
    std::vector<std::string> lines;
    std::size_t cut = 0;
    bool fromTop = false;

    std::string text() const {
        std::string out;
        const std::size_t first = fromTop ? cut : 0, last = fromTop ? lines.size() : lines.size() - cut;
        for (std::size_t i = first; i < last; ++i)
            out += (out.empty() ? "" : "\n") + safeLine(lines[i]);
        if (cut > 0)
            out += (out.empty() ? "[... " : "\n[... ") + std::to_string(cut) + " lines cut]";
        return out;
    }
};

inline std::string build(const char* form, const std::string& title, const std::vector<Cut>& fields) {
    std::string url = kIssues + "/new?template=" + form;
    if (!title.empty())
        url += "&title=" + encode(title);
    for (const Cut& f : fields)
        if (const std::string t = f.text(); !t.empty())
            url += "&" + f.id + "=" + encode(t);
    return url;
}

// The parts of a canonical string: the crash type, then the frames (the |modded and |debug marks and "none" left out).
inline std::vector<std::string> canonicalParts(const std::string& canonical) {
    std::vector<std::string> out;
    for (std::size_t at = 0; at <= canonical.size();) {
        const std::size_t bar = std::min(canonical.find('|', at), canonical.size());
        const std::string part = canonical.substr(at, bar - at);
        if (out.empty() || (part != "modded" && part != "debug" && part != "none" && !part.empty()))
            out.push_back(part);
        at = bar + 1;
    }
    return out;
}

// The lines of a stack that hold the frames its signature was taken from: up to the last of them, each looked for
// below the one before it. All of them missing (a stack without names): as many lines as there are frames.
inline std::size_t signatureLines(const std::vector<std::string>& stack, const std::vector<std::string>& parts) {
    std::size_t at = 0, keep = 0;
    for (std::size_t p = 1; p < parts.size(); ++p)
        for (std::size_t i = at; i < stack.size(); ++i)
            if (stack[i].find(parts[p]) != std::string::npos) {
                at = keep = i + 1;
                break;
            }
    return std::min(stack.size(), std::max<std::size_t>(keep, std::max<std::size_t>(1, parts.size() - 1)));
}

// Cuts field `id` a line at a time until the address fits or only `floor` lines are left.
inline bool shrink(std::vector<Cut>& fields, const char* id, std::size_t floor, const char* form,
                   const std::string& title, std::size_t limit) {
    for (Cut& f : fields)
        if (f.id == id)
            while (build(form, title, fields).size() >= limit && f.lines.size() - f.cut > floor)
                ++f.cut;
    return build(form, title, fields).size() < limit;
}

// `fields` in the order of `ids`, fitted by cutting `steps` (id, fewest lines) in turn. A single line too long for all
// that takes its whole field out, last of `ids` first; version and signature stay.
inline std::string fit(const char* form, const std::string& title, const Fields& fields,
                       const std::vector<const char*>& ids,
                       const std::vector<std::pair<const char*, std::size_t>>& steps, std::size_t limit) {
    std::vector<Cut> f;
    for (const char* id : ids)
        if (const auto it = fields.find(id); it != fields.end())
            if (Cut c{id, linesOf(it->second), 0, std::string(id) == "log_tail"}; !c.lines.empty())
                f.push_back(std::move(c));
    for (const auto& [id, floor] : steps)
        if (shrink(f, id, floor, form, title, limit))
            return build(form, title, f);
    while (build(form, title, f).size() >= limit && !f.empty() && f.back().id != "signature" &&
           f.back().id != "version")
        f.pop_back();
    const std::string url = build(form, title, f);
    return url.size() < limit ? url : kIssues + "/new?template=" + form;
}

inline std::string crashTitle(const std::string& canonical, const std::string& signature) {
    const std::vector<std::string> parts = canonicalParts(canonical);
    return "[Crash] " + parts[0] + (parts.size() > 1 ? " in " + parts[1] : "") + " [sig:" + signature + "]";
}

// The crash form, from a report's fields.
inline std::string crash(const Fields& fields, const std::string& canonical, const std::string& signature,
                         std::size_t limit = kMaxUrl) {
    std::size_t keep = 1;
    if (const auto it = fields.find("stack"); it != fields.end())
        keep = signatureLines(linesOf(it->second), canonicalParts(canonical));
    return fit("crash.yml", crashTitle(canonical, signature), fields,
               {"version", "signature", "hardware", "game_state", "mod_list", "debug_used", "stack", "log_tail"},
               {{"log_tail", 0}, {"stack", keep}, {"game_state", 1}, {"mod_list", 1}, {"debug_used", 1}}, limit);
}

// A hand-filed form with what the game knows of it. Its title is the form's own.
inline std::string report(Form form, const Fields& fields, std::size_t limit = kMaxUrl) {
    switch (form) {
    case Form::Ps2Difference:
        return fit("ps2-difference.yml", "", fields, {"version", "hardware"}, {{"hardware", 1}}, limit);
    case Form::Performance:
        return fit("performance.yml", "", fields, {"version", "hardware", "settings"},
                   {{"settings", 1}, {"hardware", 1}}, limit);
    case Form::Mods:
        return fit("mods.yml", "", fields, {"version", "mod_api_version", "mod_list"}, {{"mod_list", 1}}, limit);
    default:
        return fit("bug.yml", "", fields, {"version", "hardware"}, {{"hardware", 1}}, limit);
    }
}

// The issues that name a signature; empty when it is not eight hex digits.
inline std::string search(const std::string& signature) {
    if (signature.size() != 8 || signature.find_first_not_of("0123456789abcdef") != std::string::npos)
        return {};
    return kIssues + "?q=" + encode("is:issue " + signature);
}

}  // namespace issue_url
}  // namespace platform
}  // namespace kernel
