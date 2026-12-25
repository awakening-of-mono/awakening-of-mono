// The sealed text packs opened with a disc's own bytes (gameover_crypt_backend.h, as text_pack_backend.h does), and
// refused with another disc's or when damaged.
//   test_text_pack PACK_DIR DISC_DIR [OUT_DIR]     OUT_DIR gets the plaintext packs
//   exit 0 ok / 1 failed / 3 UNMEASURED
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../src/kernel/io/gameover_crypt_backend.h"

using namespace kernel::gameover;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("UNMEASURED: PACK_DIR and DISC_DIR are needed\n");
        return 3;
    }
    const std::string packs = std::string(argv[1]) + "/", disc = std::string(argv[2]) + "/";
    const auto read = [](const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    const std::vector<uint8_t> index = read(packs + "index.json");
    const std::vector<Entry> entries = parseIndex(std::string(index.begin(), index.end()));
    int bad = entries.size() == 7 ? 0 : 1;
    std::printf("%zu packs\n", entries.size());
    for (const Entry& e : entries) {
        std::vector<uint8_t> span(static_cast<size_t>(e.size));
        std::ifstream part(disc + e.file, std::ios::binary);
        part.seekg(static_cast<std::streamoff>(e.offset));
        if (!part.read(reinterpret_cast<char*>(span.data()), static_cast<std::streamsize>(span.size()))) {
            std::printf("UNMEASURED: no %s in %s\n", e.file.c_str(), argv[2]);
            return 3;
        }
        uint8_t key[32], other[32];
        discKey("aom-text-v1", span.data(), span.size(), key);
        span[0] ^= 1;
        discKey("aom-text-v1", span.data(), span.size(), other);
        std::vector<uint8_t> sealed = read(packs + e.name + ".bin"), plain, none;
        const bool opens = unlock(e, key, sealed, plain) && plain.size() == e.bytes;
        const bool refused = !unlock(e, other, sealed, none);
        if (!sealed.empty())
            sealed[sealed.size() / 2] ^= 1;
        const bool damaged = !unlock(e, key, sealed, none);
        std::printf("%-4s %7zu bytes  %s, another disc %s, a damaged file %s\n", e.name.c_str(), plain.size(),
                    opens ? "opens" : "DOES NOT OPEN", refused ? "refused" : "OPENS", damaged ? "refused" : "OPENS");
        bad += opens && refused && damaged ? 0 : 1;
        if (argc > 3)
            std::ofstream(std::string(argv[3]) + "/" + e.name + ".txt", std::ios::binary)
                .write(reinterpret_cast<const char*>(plain.data()), static_cast<std::streamsize>(plain.size()));
    }
    std::printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad ? 1 : 0;
}
