// The PCSX2 replacement key (src/manager/tex/texture_pack_key_backend.h) of every NTO2 header in raw
// archives, one "<archive>@<hex offset> <key name>" line each, for comparison with
// tools/hash_pcsx2_texture.py (the key of level 0 with the 64 / 1024 CLUT bytes after the pixels, as
// its --scan mode reads them).
//   test_texpack_key NICO.DAT XAB XAC XAD XAE > keys.txt
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "../src/manager/tex/texture_pack_key_backend.h"

int main(int argc, char** argv) {
    using namespace manager;
    size_t total = 0;
    for (int a = 1; a < argc; ++a) {
        std::ifstream f(argv[a], std::ios::binary);
        if (!f) {
            std::fprintf(stderr, "cannot open %s\n", argv[a]);
            return 1;
        }
        std::string base = argv[a];
        const size_t slash = base.find_last_of("/\\");
        if (slash != std::string::npos)
            base = base.substr(slash + 1);
        f.seekg(0, std::ios::end);
        const uint64_t fileLen = static_cast<uint64_t>(f.tellg());
        const size_t kChunk = 64u << 20;
        std::vector<uint8_t> buf(kChunk + 3);
        std::vector<uint8_t> blob;
        for (uint64_t at = 0; at < fileLen; at += kChunk) {
            const size_t n = static_cast<size_t>(std::min<uint64_t>(kChunk + 3, fileLen - at));
            f.clear();
            f.seekg(static_cast<std::streamoff>(at));
            f.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(n));
            for (size_t i = 0; i + 4 <= n && i < kChunk; ++i) {
                if (buf[i] != 'N' || std::memcmp(&buf[i], "NTO2", 4) != 0)
                    continue;
                const uint64_t pos = at + i;
                if (pos + 0x98 > fileLen)
                    continue;
                uint8_t hdr[0x20];
                f.clear();
                f.seekg(static_cast<std::streamoff>(pos));
                f.read(reinterpret_cast<char*>(hdr), sizeof(hdr));
                const uint32_t clutOff = readU32(hdr + 0x14), pixOff = readU32(hdr + 0x18), gs = readU32(hdr + 0x1C);
                const uint32_t psm = gs & 0xFF, tw = (gs >> 16) & 0xF, th = (gs >> 20) & 0xF;
                if ((psm != 0x00 && psm != 0x13 && psm != 0x14) || tw > 10 || th > 10 ||
                    !(0 < clutOff && clutOff < pixOff && pixOff < (8u << 20)))
                    continue;
                const uint32_t full = psm == 0x14 ? 64 : (psm == 0x13 ? 1024 : 0);
                if (pos + pixOff + full > fileLen)
                    continue;
                const uint64_t bytes = (1ull << tw) * (1ull << th) * (psm == 0x14 ? 4 : (psm == 0x13 ? 8 : 32)) / 8;
                if (pixOff - clutOff < bytes)
                    continue;
                blob.resize(pixOff + full);
                f.clear();
                f.seekg(static_cast<std::streamoff>(pos));
                f.read(reinterpret_cast<char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
                texpack::Key k;
                if (!texpack::ntoKey(blob.data(), blob.size(), blob.data() + pixOff, full, k))
                    continue;
                std::printf("%s@%llx %s\n", base.c_str(), static_cast<unsigned long long>(pos),
                            texpack::keyName(k).c_str());
                ++total;
            }
        }
    }
    std::fprintf(stderr, "%zu headers\n", total);
    return 0;
}
