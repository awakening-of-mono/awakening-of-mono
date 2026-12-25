#pragma once
// Host character voice (PC upgrade, player_character; no PS2 equivalent): a byte-range patch over the
// disc's sound/se/com_v.bd (Wander's voice bank), in tools/make_voice_patch.py's AOMVPAT1 format, and
// where that file sits in a group blob. The bank is a sub-file of tex group 0, one copy per disc
// language.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace kernel {
namespace character {

constexpr int kVoiceTex = 0;
constexpr const char* kVoiceFile = "sound/se/com_v.bd";
constexpr const char* kVoicePatch = "assets/voices/mono/com_v.patch";  // beside the exe

// CRC-32, IEEE (zlib.crc32).
inline uint32_t voiceCrc32Update(uint32_t crc, const uint8_t* p, size_t n) {
    static const std::vector<uint32_t> table = [] {
        std::vector<uint32_t> t(256);
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = crc ^ 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i)
        c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
inline uint32_t voiceCrc32(const uint8_t* p, size_t n) {
    return voiceCrc32Update(0, p, n);
}

inline uint32_t voiceU32(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

// The byte range [off, off+size) of the sub-file named `path` in a group blob (count, 16-byte TOC rows
// {type, hash, entry bytes, payload bytes}, the entries, then the payloads: {subs, name length, name,
// subs x {elem, field, path length, data length, pad length, path, pad, data}}). False when absent.
inline bool groupSubFileRange(const uint8_t* blob, size_t n, const std::string& path, size_t& off, size_t& size) {
    if (n < 4)
        return false;
    const uint32_t count = voiceU32(blob);
    if (count > (n - 4) / 16)
        return false;
    uint64_t o = 4 + 16ull * count;
    for (uint32_t i = 0; i < count; ++i)
        o += voiceU32(blob + 4 + 16 * i + 8);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t pay = voiceU32(blob + 4 + 16 * i + 12);
        const uint64_t end = o + pay;
        if (end > n)
            return false;
        if (pay >= 8) {
            const uint32_t subs = voiceU32(blob + o);
            uint64_t p = o + 8 + voiceU32(blob + o + 4);
            for (uint32_t k = 0; k < subs && p + 20 <= end; ++k) {
                const uint32_t pl = voiceU32(blob + p + 8), dl = voiceU32(blob + p + 12),
                               padl = voiceU32(blob + p + 16);
                const uint64_t name = p + 20, data = name + pl + padl;
                if (data + dl > end)
                    return false;
                size_t len = pl;
                while (len && blob[name + len - 1] == 0)
                    --len;
                if (len == path.size() && std::memcmp(blob + name, path.data(), len) == 0) {
                    off = static_cast<size_t>(data);
                    size = dl;
                    return true;
                }
                p = data + dl;
            }
        }
        o = end;
    }
    return false;
}

// AOMVPAT1: magic, source {size, CRC32, SHA-1}, target {size, CRC32, SHA-1}, N, N x {offset, length,
// bytes}. Empty on success with `out` the target, else why not. SHA-1 is not checked: size and CRC32
// already tell another disc revision apart.
inline std::string voicePatchApply(const std::vector<uint8_t>& patch, const uint8_t* src, size_t srcSize,
                                   std::vector<uint8_t>& out) {
    if (patch.size() < 68 || std::memcmp(patch.data(), "AOMVPAT1", 8) != 0)
        return "not a voice patch";
    const uint32_t ssz = voiceU32(&patch[8]), scrc = voiceU32(&patch[12]);
    const uint32_t tsz = voiceU32(&patch[36]), tcrc = voiceU32(&patch[40]), count = voiceU32(&patch[64]);
    if (srcSize != ssz || voiceCrc32(src, srcSize) != scrc)
        return "the disc's " + std::string(kVoiceFile) + " is not the one the patch was made from";
    out.assign(src, src + srcSize);
    out.resize(tsz);
    size_t p = 68;
    uint64_t last = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 8 > patch.size())
            return "the patch is cut short";
        const uint32_t off = voiceU32(&patch[p]), len = voiceU32(&patch[p + 4]);
        p += 8;
        if (off < last || uint64_t{off} + len > tsz || p + len > patch.size())
            return "the patch has a bad range";
        std::memcpy(out.data() + off, &patch[p], len);
        p += len;
        last = uint64_t{off} + len;
    }
    if (p != patch.size())
        return "the patch has trailing bytes";
    if (voiceCrc32(out.data(), out.size()) != tcrc)
        return "the patched bank does not match the patch's target";
    return {};
}

}  // namespace character
}  // namespace kernel
