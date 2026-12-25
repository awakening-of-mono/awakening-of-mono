#include "update_manifest_backend.h"

#include <monocypher-ed25519.h>

#include <algorithm>
#include <cstdlib>
#include <set>
#include <utility>

namespace kernel {
namespace platform {
namespace update {

namespace {

struct Json {
    enum class Kind { Null, Bool, Number, String, Array, Object };
    Kind kind = Kind::Null;
    bool flag = false;
    std::string text;  // a string's value, or a number as written
    std::vector<Json> items;
    std::vector<std::string> names;  // of an object, one for each of `items`

    const Json* get(const char* name, Kind want) const {
        for (std::size_t i = 0; i < names.size(); ++i)
            if (names[i] == name)
                return items[i].kind == want ? &items[i] : nullptr;
        return nullptr;
    }
    std::string str(const char* name) const {
        const Json* const v = get(name, Kind::String);
        return v ? v->text : std::string();
    }
    bool is(const char* name) const {
        const Json* const v = get(name, Kind::Bool);
        return v && v->flag;
    }
};

struct Parser {
    const char* p;
    const char* end;

    void space() {
        while (p != end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
            ++p;
    }
    bool take(char c) {
        space();
        if (p == end || *p != c)
            return false;
        ++p;
        return true;
    }
    bool word(const char* w) {
        for (; *w; ++w, ++p)
            if (p == end || *p != *w)
                return false;
        return true;
    }
    bool hex4(std::uint32_t& v) {
        v = 0;
        for (int i = 0; i < 4; ++i, ++p) {
            if (p == end)
                return false;
            const char c = *p;
            const int d = c >= '0' && c <= '9'   ? c - '0'
                          : c >= 'a' && c <= 'f' ? c - 'a' + 10
                          : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                 : -1;
            if (d < 0)
                return false;
            v = v * 16 + static_cast<std::uint32_t>(d);
        }
        return true;
    }
    static void utf8(std::string& s, std::uint32_t c) {
        if (c < 0x80) {
            s += static_cast<char>(c);
        } else if (c < 0x800) {
            s += static_cast<char>(0xC0 | (c >> 6));
            s += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            s += static_cast<char>(0xE0 | (c >> 12));
            s += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            s += static_cast<char>(0xF0 | (c >> 18));
            s += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            s += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    bool string(std::string& s) {
        if (!take('"'))
            return false;
        while (p != end && *p != '"') {
            if (static_cast<unsigned char>(*p) < 0x20)
                return false;
            if (*p != '\\') {
                s += *p++;
                continue;
            }
            if (++p == end)
                return false;
            const char c = *p++;
            if (c == 'u') {
                std::uint32_t v = 0, low = 0;
                if (!hex4(v))
                    return false;
                if (v >= 0xD800 && v < 0xDC00) {
                    if (!word("\\u") || !hex4(low) || low < 0xDC00 || low > 0xDFFF)
                        return false;
                    v = 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00);
                } else if (v == 0 || (v >= 0xDC00 && v < 0xE000)) {
                    return false;
                }
                utf8(s, v);
                continue;
            }
            static const char kFrom[] = "\"\\/bfnrt", kTo[] = "\"\\/\b\f\n\r\t";
            const std::size_t at = std::string(kFrom).find(c);
            if (at == std::string::npos)
                return false;
            s += kTo[at];
        }
        return p != end && *p++ == '"';
    }
    bool value(Json& v, int depth) {
        space();
        if (p == end || depth > 32)
            return false;
        switch (*p) {
        case '{':
            v.kind = Json::Kind::Object;
            ++p;
            if (take('}'))
                return true;
            for (std::set<std::string> seen;;) {
                std::string name;
                space();
                if (!string(name) || !seen.insert(name).second)
                    return false;
                v.names.push_back(std::move(name));
                v.items.emplace_back();
                if (!take(':') || !value(v.items.back(), depth + 1))
                    return false;
                if (!take(','))
                    return take('}');
            }
        case '[':
            v.kind = Json::Kind::Array;
            ++p;
            if (take(']'))
                return true;
            do {
                v.items.emplace_back();
                if (!value(v.items.back(), depth + 1))
                    return false;
            } while (take(','));
            return take(']');
        case '"':
            v.kind = Json::Kind::String;
            return string(v.text);
        case 't':
            v.kind = Json::Kind::Bool;
            v.flag = true;
            return word("true");
        case 'f':
            v.kind = Json::Kind::Bool;
            return word("false");
        case 'n':
            return word("null");
        default:
            v.kind = Json::Kind::Number;
            while (p != end &&
                   ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E'))
                v.text += *p++;
            return !v.text.empty();
        }
    }
};

bool parseJson(const std::string& text, Json& out) {
    Parser p{text.data(), text.data() + text.size()};
    if (!p.value(out, 0))
        return false;
    p.space();
    return p.p == p.end;
}

bool digits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}
// A whole number without a sign or a leading zero, small enough to hold exactly.
bool wholeNumber(const std::string& s, std::uint64_t& v) {
    if (!digits(s) || s.size() > 18 || (s.size() > 1 && s[0] == '0'))
        return false;
    v = std::strtoull(s.c_str(), nullptr, 10);
    return true;
}

// The dot-separated parts of a pre-release or of build metadata.
bool identifiers(const std::string& s, bool numbers, std::vector<std::string>* out) {
    for (std::size_t from = 0; from <= s.size();) {
        const std::size_t dot = std::min(s.find('.', from), s.size());
        const std::string id = s.substr(from, dot - from);
        for (const char c : id)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-'))
                return false;
        if (id.empty() || (numbers && digits(id) && id.size() > 1 && id[0] == '0'))
            return false;
        if (out)
            out->push_back(id);
        from = dot + 1;
    }
    return true;
}

}  // namespace

const PublicKeys& releaseKeys() {
    static const PublicKeys keys = {
#include "update_public_keys.inc"
    };
    return keys;
}

bool keyUsable(const PublicKey& key) {
    return std::any_of(key.begin(), key.end(), [](unsigned char c) { return c != 0; });
}
bool anyKeyUsable(const PublicKeys& keys) {
    return std::any_of(keys.begin(), keys.end(), keyUsable);
}

bool signatureValid(const PublicKeys& keys, const std::string& bytes, const std::string& signature) {
    return signature.size() == kSignatureSize && std::any_of(keys.begin(), keys.end(), [&](const PublicKey& key) {
               return keyUsable(key) &&
                      crypto_ed25519_check(reinterpret_cast<const std::uint8_t*>(signature.data()), key.data(),
                                           reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()) == 0;
           });
}

bool parseVersion(const std::string& text, Version& out) {
    out = {};
    std::string s = !text.empty() && text[0] == 'v' ? text.substr(1) : text;
    if (s.size() > 128)
        return false;
    if (const std::size_t plus = s.find('+'); plus != std::string::npos) {
        if (!identifiers(s.substr(plus + 1), false, nullptr))
            return false;
        s.erase(plus);
    }
    if (const std::size_t dash = s.find('-'); dash != std::string::npos) {
        if (!identifiers(s.substr(dash + 1), true, &out.pre))
            return false;
        s.erase(dash);
    }
    std::size_t from = 0;
    for (int i = 0; i < 3; ++i) {
        const std::size_t dot = i < 2 ? s.find('.', from) : s.size();
        if (dot == std::string::npos || !wholeNumber(s.substr(from, dot - from), out.part[i]))
            return false;
        from = dot + 1;
    }
    return true;
}

int compareVersions(const Version& a, const Version& b) {
    for (int i = 0; i < 3; ++i)
        if (a.part[i] != b.part[i])
            return a.part[i] < b.part[i] ? -1 : 1;
    if (a.pre.empty() || b.pre.empty())
        return a.pre.empty() == b.pre.empty() ? 0 : a.pre.empty() ? 1 : -1;
    for (std::size_t i = 0; i < a.pre.size() && i < b.pre.size(); ++i) {
        const std::string &x = a.pre[i], &y = b.pre[i];
        if (x == y)
            continue;
        const bool nx = digits(x), ny = digits(y);
        if (nx != ny)
            return nx ? -1 : 1;
        if (nx && x.size() != y.size())
            return x.size() < y.size() ? -1 : 1;
        return x < y ? -1 : 1;
    }
    return a.pre.size() == b.pre.size() ? 0 : a.pre.size() < b.pre.size() ? -1 : 1;
}

ManifestResult parseManifest(const std::string& json, Manifest& out) {
    out = {};
    Json root;
    std::uint64_t format = 0;
    if (!parseJson(json, root) || root.kind != Json::Kind::Object)
        return ManifestResult::Bad;
    const Json* const f = root.get("format", Json::Kind::Number);
    if (!f || !wholeNumber(f->text, format) || format == 0)
        return ManifestResult::Bad;
    if (format > 1)
        return ManifestResult::NewerFormat;
    Version version;
    out.version = root.str("version");
    out.tag = root.str("tag");
    out.date = root.str("date");
    out.page = root.str("page");
    out.notes = root.str("notes");
    const Json* const files = root.get("files", Json::Kind::Object);
    if (!parseVersion(out.version, version) || out.tag != "v" + out.version || !files)
        return ManifestResult::Bad;
    out.prerelease = root.is("prerelease") || !version.pre.empty();
    for (std::size_t i = 0; i < files->names.size(); ++i) {
        const Json& j = files->items[i];
        ManifestFile file;
        file.name = j.str("name");
        file.url = j.str("url");
        file.sha256 = j.str("sha256");
        const Json* const size = j.get("size", Json::Kind::Number);
        if (!size || !wholeNumber(size->text, file.size) || file.size == 0 || file.url.empty() ||
            file.sha256.size() != 64 || file.sha256.find_first_not_of("0123456789abcdef") != std::string::npos)
            return ManifestResult::Bad;
        out.files.emplace(files->names[i], std::move(file));
    }
    return ManifestResult::Ok;
}

bool parseReleaseTags(const std::string& json, std::vector<std::string>& out) {
    out.clear();
    Json root;
    if (!parseJson(json, root) || root.kind != Json::Kind::Array)
        return false;
    std::vector<std::pair<Version, std::string>> found;
    for (const Json& r : root.items) {
        // parseVersion lets no character through that could change the address the tag goes into, but for a '+'.
        const std::string tag = r.str("tag_name");
        Version v;
        if (!r.is("draft") && tag.find('+') == std::string::npos && parseVersion(tag, v))
            found.emplace_back(std::move(v), tag);
    }
    std::stable_sort(found.begin(), found.end(),
                     [](const auto& a, const auto& b) { return compareVersions(a.first, b.first) > 0; });
    for (auto& f : found)
        out.push_back(std::move(f.second));
    return true;
}

}  // namespace update
}  // namespace platform
}  // namespace kernel
