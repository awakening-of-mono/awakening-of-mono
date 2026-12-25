// The module data built from a disc's own KERNEL.XFF, GAMECORE.XFF and MANAGER.XFF (module_data_backend.h): the bytes
// have the release's hash and come back whole through the file, and a cut or changed module is refused.
//   test_module_data DISC_DIR [OUT_FILE]     exit 0 ok / 1 failed / 3 UNMEASURED
#include <cstdio>
#include <string>
#include <vector>

#include "../src/kernel/memory/module_data_backend.h"

namespace md = kernel::module_data;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("UNMEASURED: no disc folder given\n");
        return 3;
    }
    std::vector<std::uint8_t> xff[md::kModuleCount];
    for (std::size_t i = 0; i < md::kModuleCount; ++i)
        if (!md::readAll(md::fs::path(argv[1]) / md::kModules[i].file, xff[i])) {
            std::printf("UNMEASURED: no %s in %s\n", md::kModules[i].file, argv[1]);
            return 3;
        }
    int bad = 0;
    const auto check = [&bad](bool ok, const char* what) {
        std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
        bad += ok ? 0 : 1;
    };
    // Empty when a module is refused.
    const auto build = [&xff] {
        md::Image image;
        for (std::size_t i = 0; i < md::kModuleCount; ++i)
            if (!md::addModule(md::kModules[i], xff[i], image))
                return std::vector<std::uint8_t>{};
        return md::serialize(image);
    };
    const std::vector<std::uint8_t> file = build();
    check(md::isExpected(file), "the release's hash");
    md::Image back;
    check(md::parse(file, back) && md::serialize(back) == file, "the file read back");
    for (std::size_t cut = 0; cut < file.size(); cut += 1 + file.size() / 997)
        if (md::Image part; md::parse({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(cut)}, part)) {
            check(false, "a cut file is refused");
            break;
        }

    // Every module with single bytes flipped and with its end cut off: no crash. The hash refuses what still builds,
    // unless the change is in bytes the data does not depend on (code).
    std::size_t refused = 0, same = 0, other = 0;
    for (std::vector<std::uint8_t>& x : xff) {
        const std::vector<std::uint8_t> whole = x;
        for (std::size_t n = 0; n < 60; ++n) {
            const std::size_t at = n < 30 ? n * 4 : whole.size() / 30 * (n - 30);
            x[at] ^= 0xFF;
            const std::vector<std::uint8_t> f = build();
            ++(f.empty() ? refused : f == file ? same : other);
            if (f != file && md::isExpected(f))
                check(false, "a changed module gives another hash");
            x = whole;
            if (n % 6 == 0) {
                x.resize(at);
                if (build() == file)
                    check(false, "a cut module is refused");
                x = whole;
            }
        }
    }
    std::printf("changed modules: %zu refused, %zu another hash, %zu the same data\n", refused, other, same);
    if (argc > 2)
        check(md::writeAll(argv[2], file), "the file written");
    std::printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad ? 1 : 0;
}
