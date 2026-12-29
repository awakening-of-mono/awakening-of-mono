// Online co-op invite codes (net_invite_backend.h).
#include "net_invite_backend.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <vector>

#include "net_codec_backend.h"

namespace kernel {
namespace net {

namespace {

// Format 2 is one word of digits and capitals without I, L, O and U: a double click selects all of it, no chat reads
// markup in it, and its case does not matter. Format 1, base64url, is still read.
constexpr const char* kPrefix = "AOM";
constexpr const char* kPrefix1 = "AOM-";
constexpr char kFormat2 = '2';
constexpr const char* kAlphabet2 = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr const char* kIceAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr uint8_t kInviteVersion = 1;
constexpr size_t kMaxCandidates = 24;
constexpr size_t kMaxCodeText = 4096;
constexpr size_t kFingerprintSize = 32;
constexpr const char* kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

enum class Setup : uint8_t { ActPass = 0, Active = 1, Passive = 2 };
constexpr const char* kSetupNames[] = {"actpass", "active", "passive"};
constexpr const char* kTypeNames[] = {"host", "srflx", "prflx", "relay"};

struct Candidate {
    uint8_t type = 0;
    bool v6 = false;
    uint32_t priority = 0;
    std::array<uint8_t, 16> address{};
    uint16_t port = 0;
};

struct Fields {
    Setup setup = Setup::ActPass;
    std::string ufrag, pwd;
    std::array<uint8_t, kFingerprintSize> fingerprint{};
    std::vector<Candidate> candidates;
};

int alphabetIndex(char c) {
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 26;
    if (c >= '0' && c <= '9')
        return c - '0' + 52;
    return c == '-' ? 62 : (c == '_' ? 63 : -1);
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool parseNumber(const std::string& s, uint64_t max, uint64_t& out) {
    if (s.empty() || s.size() > 10)
        return false;
    uint64_t v = 0;
    for (const char c : s) {
        if (c < '0' || c > '9')
            return false;
        v = v * 10 + static_cast<uint64_t>(c - '0');
    }
    out = v;
    return v <= max;
}

bool parseV4(const std::string& s, std::array<uint8_t, 16>& out) {
    std::stringstream ss(s);
    std::string part;
    int n = 0;
    while (std::getline(ss, part, '.')) {
        uint64_t v = 0;
        if (n == 4 || !parseNumber(part, 255, v))
            return false;
        out[n++] = static_cast<uint8_t>(v);
    }
    return n == 4;
}

// Eight groups of up to four hex digits, one run of zero groups as "::". No embedded IPv4 and no zone.
bool parseV6(const std::string& s, std::array<uint8_t, 16>& out) {
    std::vector<uint16_t> head, tail;
    std::vector<uint16_t>* side = &head;
    bool gap = false;
    size_t i = 0;
    if (s.rfind("::", 0) == 0) {
        gap = true;
        side = &tail;
        i = 2;
    }
    while (i < s.size()) {
        uint32_t v = 0;
        int digits = 0;
        for (; i < s.size() && hexDigit(s[i]) >= 0; ++i, ++digits)
            v = v * 16 + static_cast<uint32_t>(hexDigit(s[i]));
        if (digits == 0 || digits > 4)
            return false;
        side->push_back(static_cast<uint16_t>(v));
        if (i == s.size())
            break;
        if (s[i] != ':' || ++i == s.size())
            return false;
        if (s[i] == ':') {
            if (gap)
                return false;
            gap = true;
            side = &tail;
            ++i;
        }
    }
    const size_t n = head.size() + tail.size();
    if (gap ? n > 7 : n != 8)
        return false;
    std::array<uint16_t, 8> groups{};
    std::copy(head.begin(), head.end(), groups.begin());
    std::copy(tail.begin(), tail.end(), groups.end() - static_cast<std::ptrdiff_t>(tail.size()));
    for (int g = 0; g < 8; ++g) {
        out[g * 2] = static_cast<uint8_t>(groups[g] >> 8);
        out[g * 2 + 1] = static_cast<uint8_t>(groups[g]);
    }
    return true;
}

std::string addressText(const Candidate& c) {
    char buf[48];
    const auto& a = c.address;
    if (!c.v6) {
        std::snprintf(buf, sizeof buf, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]);
        return buf;
    }
    std::string s;
    for (int g = 0; g < 8; ++g) {
        std::snprintf(buf, sizeof buf, "%s%x", g ? ":" : "", (a[g * 2] << 8) | a[g * 2 + 1]);
        s += buf;
    }
    return s;
}

// RFC 8839: ufrag 4..256 and pwd 22..256 ice-chars. A str8 holds 255.
bool iceChars(const std::string& s, size_t min) {
    return s.size() >= min && s.size() <= 255 && std::all_of(s.begin(), s.end(), [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' ||
                      c == '/';
           });
}

bool parseFingerprint(const std::string& s, std::array<uint8_t, kFingerprintSize>& out) {
    if (s.size() != kFingerprintSize * 3 - 1)
        return false;
    for (size_t i = 0; i < kFingerprintSize; ++i) {
        const int hi = hexDigit(s[i * 3]), lo = hexDigit(s[i * 3 + 1]);
        if (hi < 0 || lo < 0 || (i + 1 < kFingerprintSize && s[i * 3 + 2] != ':'))
            return false;
        out[i] = static_cast<uint8_t>(hi * 16 + lo);
    }
    return true;
}

// "<foundation> <component> <transport> <priority> <address> <port> typ <type> ...". False for one a code does not
// carry (TCP, a host name).
bool parseCandidate(const std::string& s, Candidate& c) {
    std::stringstream ss(s);
    std::string foundation, component, transport, priority, address, port, typ, type;
    if (!(ss >> foundation >> component >> transport >> priority >> address >> port >> typ >> type) || typ != "typ")
        return false;
    if (transport != "UDP" && transport != "udp")
        return false;
    uint64_t pr = 0, po = 0;
    if (!parseNumber(priority, 0xFFFFFFFFu, pr) || !parseNumber(port, 0xFFFFu, po) || po == 0)
        return false;
    const auto name = std::find(std::begin(kTypeNames), std::end(kTypeNames), type);
    if (name == std::end(kTypeNames))
        return false;
    c.type = static_cast<uint8_t>(name - std::begin(kTypeNames));
    c.v6 = address.find(':') != std::string::npos;
    c.priority = static_cast<uint32_t>(pr);
    c.port = static_cast<uint16_t>(po);
    return c.v6 ? parseV6(address, c.address) : parseV4(address, c.address);
}

bool readDescription(const std::string& description, Fields& f) {
    std::stringstream ss(description);
    std::string line;
    bool print = false;
    auto after = [&line](const char* key, std::string& value) {
        const std::string k(key);
        if (line.compare(0, k.size(), k) != 0)
            return false;
        value = line.substr(k.size());
        return true;
    };
    while (std::getline(ss, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        std::string v;
        if (after("a=ice-ufrag:", v)) {
            f.ufrag = v;
        } else if (after("a=ice-pwd:", v)) {
            f.pwd = v;
        } else if (after("a=fingerprint:sha-256 ", v)) {
            print = parseFingerprint(v, f.fingerprint);
        } else if (after("a=setup:", v)) {
            const auto name = std::find(std::begin(kSetupNames), std::end(kSetupNames), v);
            if (name == std::end(kSetupNames))
                return false;
            f.setup = static_cast<Setup>(name - std::begin(kSetupNames));
        } else if (after("a=candidate:", v)) {
            Candidate c;
            if (parseCandidate(v, c))
                f.candidates.push_back(c);
        }
    }
    // Past the limit the least preferred go, but never one that reaches this end from outside.
    std::stable_sort(f.candidates.begin(), f.candidates.end(), [](const Candidate& a, const Candidate& b) {
        return (a.type != 0) != (b.type != 0) ? a.type != 0 : a.priority > b.priority;
    });
    if (f.candidates.size() > kMaxCandidates)
        f.candidates.resize(kMaxCandidates);
    return print && iceChars(f.ufrag, 4) && iceChars(f.pwd, 22) && !f.candidates.empty();
}

std::string writeDescription(const Fields& f) {
    std::string s = "v=0\r\n"
                    "o=- 1 0 IN IP4 127.0.0.1\r\n"
                    "s=-\r\n"
                    "t=0 0\r\n"
                    "a=group:BUNDLE 0\r\n"
                    "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n"
                    "c=IN IP4 0.0.0.0\r\n"
                    "a=mid:0\r\n"
                    "a=sendrecv\r\n"
                    "a=sctp-port:5000\r\n";
    s += "a=max-message-size:" + std::to_string(kMaxMessage) + "\r\n";
    s += std::string("a=setup:") + kSetupNames[static_cast<int>(f.setup)] + "\r\n";
    s += "a=ice-ufrag:" + f.ufrag + "\r\n";
    s += "a=ice-pwd:" + f.pwd + "\r\n";
    s += "a=fingerprint:sha-256 ";
    for (size_t i = 0; i < f.fingerprint.size(); ++i) {
        char hex[4];
        std::snprintf(hex, sizeof hex, "%s%02X", i ? ":" : "", f.fingerprint[i]);
        s += hex;
    }
    s += "\r\n";
    int foundation = 0;
    for (const Candidate& c : f.candidates)
        s += "a=candidate:" + std::to_string(++foundation) + " 1 UDP " + std::to_string(c.priority) + " " +
             addressText(c) + " " + std::to_string(c.port) + " typ " + kTypeNames[c.type] + "\r\n";
    s += "a=end-of-candidates\r\n";
    return s;
}

uint32_t checksum(const Bytes& b, size_t n) {
    return static_cast<uint32_t>(fnv1a64(b.data(), n));
}

uint32_t tagOf(const Fields& f) {
    const uint32_t tag = static_cast<uint32_t>(fnv1a64(f.ufrag + ":" + f.pwd));
    return tag != 0 ? tag : 1;
}

// The candidates stand in order of preference, so a code need not carry the priorities (RFC 8445's, from the order).
uint32_t priorityOf(uint8_t type, size_t place) {
    static constexpr uint32_t kPreference[] = {126, 100, 110, 0};
    return (kPreference[type] << 24) | (static_cast<uint32_t>(65535 - place) << 8) | 255;
}

char upper(char c) {
    return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
}

bool letterOrDigit(char c) {
    return (c >= '0' && c <= '9') || (upper(c) >= 'A' && upper(c) <= 'Z');
}

void writeIceChars(BitWriter& w, const std::string& s) {
    w.u8(static_cast<uint8_t>(s.size()));
    for (const char c : s)
        w.bits(std::string(kIceAlphabet).find(c), 6);
}

std::string readIceChars(BitReader& r) {
    std::string s;
    for (int n = r.u8(); n > 0 && !r.overflow(); --n)
        s += kIceAlphabet[r.bits(6)];
    return s;
}

std::string encode2(const Invite& invite, const Fields& f) {
    Bytes b;
    {
        BitWriter w(b);
        w.bits(static_cast<uint8_t>(invite.kind), 2);
        w.bits(static_cast<uint8_t>(f.setup), 2);
        w.bits(f.candidates.size(), 5);
        if (invite.kind == InviteKind::Reply)
            w.u32(invite.tag);
        writeIceChars(w, f.ufrag);
        writeIceChars(w, f.pwd);
        for (const uint8_t v : f.fingerprint)
            w.u8(v);
        for (const Candidate& c : f.candidates) {
            w.bits(c.type, 2);
            w.bits(c.v6 ? 1 : 0, 1);
            for (int i = 0; i < (c.v6 ? 16 : 4); ++i)
                w.u8(c.address[i]);
            w.u16(c.port);
        }
    }
    const uint32_t sum = checksum(b, b.size());
    for (int i = 3; i >= 0; --i)
        b.push_back(static_cast<uint8_t>(sum >> (8 * i)));
    std::string text = std::string(kPrefix) + kFormat2;
    uint32_t acc = 0;
    int bits = 0;
    for (const uint8_t v : b) {
        acc = (acc << 8) | v;
        for (bits += 8; bits >= 5; bits -= 5)
            text += kAlphabet2[(acc >> (bits - 5)) & 31];
    }
    if (bits > 0)
        text += kAlphabet2[(acc << (5 - bits)) & 31];
    return text;
}

struct Found {
    InviteError error = InviteError::NotACode;
    uint8_t kind = 0;
    uint32_t tag = 0;
    Fields fields;
    int format = 2;
};

// `at`: the first letter after the format's digit.
Found read2(const std::string& text, size_t at) {
    Found out;
    Bytes b;
    uint32_t acc = 0;
    int bits = 0;
    const size_t end = std::min(text.size(), at + kMaxCodeText);
    for (size_t i = at; i < end; ++i) {
        char c = upper(text[i]);
        if (!letterOrDigit(c))
            continue;
        c = c == 'I' || c == 'L' ? '1' : c == 'O' ? '0' : c;
        const size_t v = std::string(kAlphabet2).find(c);
        if (v == std::string::npos)
            break;
        acc = (acc << 5) | static_cast<uint32_t>(v);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            b.push_back(static_cast<uint8_t>(acc >> bits));
        }
    }
    BitReader r(b.data(), b.size());
    Fields& f = out.fields;
    out.kind = static_cast<uint8_t>(r.bits(2));
    const int setup = static_cast<int>(r.bits(2));
    const size_t count = static_cast<size_t>(r.bits(5));
    size_t size = 9;
    if (out.kind == static_cast<uint8_t>(InviteKind::Reply)) {
        out.tag = r.u32();
        size += 32;
    }
    f.ufrag = readIceChars(r);
    f.pwd = readIceChars(r);
    size += 16 + 6 * (f.ufrag.size() + f.pwd.size());
    for (uint8_t& v : f.fingerprint)
        v = r.u8();
    size += 8 * kFingerprintSize;
    bool sound = (out.kind == 1 || out.kind == 2) && setup <= 2 && iceChars(f.ufrag, 4) && iceChars(f.pwd, 22) &&
                 count > 0 && count <= kMaxCandidates;
    f.setup = static_cast<Setup>(sound ? setup : 0);
    for (size_t i = 0; i < count && !r.overflow(); ++i) {
        Candidate c;
        c.type = static_cast<uint8_t>(r.bits(2));
        c.v6 = r.bits(1) != 0;
        for (int k = 0; k < (c.v6 ? 16 : 4); ++k)
            c.address[k] = r.u8();
        c.port = r.u16();
        c.priority = priorityOf(c.type, i);
        sound = sound && c.port != 0;
        size += 3 + (c.v6 ? 128 : 32) + 16;
        f.candidates.push_back(c);
    }
    const size_t bytes = (size + 7) / 8;
    if (r.overflow() || b.size() < bytes + 4) {
        out.error = InviteError::CutShort;
        return out;
    }
    uint32_t sum = 0;
    for (size_t i = 0; i < 4; ++i)
        sum = (sum << 8) | b[bytes + i];
    out.error = sound && sum == checksum(b, bytes) ? InviteError::None : InviteError::Damaged;
    if (out.kind == static_cast<uint8_t>(InviteKind::Invite))
        out.tag = tagOf(f);
    return out;
}

// `at`: the first letter after the hyphen.
Found read1(const std::string& text, size_t at) {
    Found out;
    out.format = 1;
    out.error = InviteError::Damaged;
    Bytes b;
    uint32_t acc = 0;
    int bits = 0;
    const size_t end = std::min(text.size(), at + kMaxCodeText);
    for (size_t i = at; i < end; ++i) {
        const int v = alphabetIndex(text[i]);
        if (v < 0)
            continue;
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            b.push_back(static_cast<uint8_t>(acc >> bits));
        }
    }

    BitReader r(b.data(), b.size());
    const uint8_t version = r.u8();
    if (r.overflow())
        return out;
    if (version != kInviteVersion) {
        out.error = InviteError::WrongVersion;
        return out;
    }
    const uint8_t kind = r.u8();
    const uint32_t tag = r.u32();
    const uint8_t setup = r.u8();
    Fields& f = out.fields;
    f.ufrag = r.str8();
    f.pwd = r.str8();
    for (uint8_t& v : f.fingerprint)
        v = r.u8();
    const uint8_t count = r.u8();
    if (r.overflow() || (kind != 1 && kind != 2) || setup > 2 || !iceChars(f.ufrag, 4) || !iceChars(f.pwd, 22) ||
        count == 0 || count > kMaxCandidates)
        return out;
    size_t size = 1 + 1 + 4 + 1 + 1 + f.ufrag.size() + 1 + f.pwd.size() + kFingerprintSize + 1;
    f.setup = static_cast<Setup>(setup);
    for (int i = 0; i < count; ++i) {
        Candidate c;
        const uint8_t flags = r.u8();
        c.type = flags & 3;
        c.v6 = (flags & 4) != 0;
        c.priority = r.u32();
        for (int k = 0; k < (c.v6 ? 16 : 4); ++k)
            c.address[k] = r.u8();
        c.port = r.u16();
        if (r.overflow() || flags > 7 || c.port == 0)
            return out;
        size += 1 + 4 + (c.v6 ? 16 : 4) + 2;
        f.candidates.push_back(c);
    }
    const uint32_t sum = r.u32();
    if (r.overflow() || sum != checksum(b, size))
        return out;
    out.kind = kind;
    out.tag = tag;
    out.error = InviteError::None;
    return out;
}

}  // namespace

uint32_t inviteTagOf(const std::string& description) {
    Fields f;
    if (!readDescription(description, f))
        return 0;
    return tagOf(f);
}

std::string encodeInvite(const Invite& invite) {
    Fields f;
    if (!readDescription(invite.description, f))
        return {};
    if (invite.format == 2)
        return encode2(invite, f);
    Bytes b;
    BitWriter w(b);
    w.u8(kInviteVersion);
    w.u8(static_cast<uint8_t>(invite.kind));
    w.u32(invite.tag);
    w.u8(static_cast<uint8_t>(f.setup));
    w.str8(f.ufrag);
    w.str8(f.pwd);
    for (const uint8_t v : f.fingerprint)
        w.u8(v);
    w.u8(static_cast<uint8_t>(f.candidates.size()));
    for (const Candidate& c : f.candidates) {
        w.u8(static_cast<uint8_t>(c.type | (c.v6 ? 4 : 0)));
        w.u32(c.priority);
        for (int i = 0; i < (c.v6 ? 16 : 4); ++i)
            w.u8(c.address[i]);
        w.u16(c.port);
    }
    w.u32(checksum(b, b.size()));

    std::string text = kPrefix1;
    uint32_t acc = 0;
    int bits = 0;
    for (const uint8_t v : b) {
        acc = (acc << 8) | v;
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            text += kAlphabet[(acc >> bits) & 63];
        }
    }
    if (bits > 0)
        text += kAlphabet[(acc << (6 - bits)) & 63];
    return text;
}

InviteError decodeInvite(const std::string& text, InviteKind expected, uint32_t expectedTag, Invite& out) {
    const auto judge = [&](const Found& f) {
        if (f.error != InviteError::None)
            return f.error;
        if (f.kind != static_cast<uint8_t>(expected))
            return expected == InviteKind::Invite ? InviteError::NotAnInvite
                   : f.tag == expectedTag         ? InviteError::OwnInvite
                                                  : InviteError::OtherHost;
        return expected == InviteKind::Reply && f.tag != expectedTag ? InviteError::OtherInvite : InviteError::None;
    };
    InviteError result = InviteError::NotACode;
    const std::string prefix = kPrefix;
    for (size_t at = 0; at + prefix.size() < text.size(); ++at) {
        if (upper(text[at]) != prefix[0] || upper(text[at + 1]) != prefix[1] || upper(text[at + 2]) != prefix[2])
            continue;
        size_t next = at + prefix.size();
        while (next < text.size() && !letterOrDigit(text[next]))
            ++next;
        if (next >= text.size())
            break;
        // format 1's first letter after the hyphen is an A
        const Found f = text[next] == kFormat2      ? read2(text, next + 1)
                        : next > at + prefix.size() ? read1(text, next)
                                                    : Found{};
        const bool later = next == at + prefix.size() && text[next] > kFormat2 && text[next] <= '9';
        const InviteError e = later ? InviteError::WrongVersion : judge(f);
        if (e == InviteError::None) {
            out.kind = expected;
            out.tag = f.tag;
            out.format = f.format;
            out.description = writeDescription(f.fields);
            result = e;
        } else if (result != InviteError::None && e != InviteError::NotACode) {
            result = e;
        }
    }
    return result;
}

}  // namespace net
}  // namespace kernel
