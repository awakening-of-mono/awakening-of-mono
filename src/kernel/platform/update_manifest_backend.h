#pragma once
// update.json, the signed description of a release (no PS2 equivalent): signature, contents and version order.
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace kernel {
namespace platform {
namespace update {

using PublicKey = std::array<unsigned char, 32>;
using PublicKeys = std::vector<PublicKey>;
// update_public_keys.inc: a signature from any one of them will do.
const PublicKeys& releaseKeys();

constexpr std::size_t kSignatureSize = 64, kMaxManifestSize = 64 * 1024;

// All zeros is a small-order point, for which anyone can make signatures: such a key never matches.
bool keyUsable(const PublicKey& key);
bool anyKeyUsable(const PublicKeys& keys);
// Ed25519 over the exact bytes.
bool signatureValid(const PublicKeys& keys, const std::string& bytes, const std::string& signature);

struct Version {
    std::uint64_t part[3] = {};
    std::vector<std::string> pre;
};
// SemVer 2.0.0, with or without a leading "v".
bool parseVersion(const std::string& text, Version& out);
int compareVersions(const Version& a, const Version& b);

struct ManifestFile {
    std::string name, url, sha256;  // sha256: 64 lower case hex digits
    std::uint64_t size = 0;
};
struct Manifest {
    std::string version, tag, date, page, notes;
    bool prerelease = false;
    std::map<std::string, ManifestFile> files;
};
enum class ManifestResult { Ok, Bad, NewerFormat };
ManifestResult parseManifest(const std::string& json, Manifest& out);

// The tags of GitHub's release list that are published releases, the newest version first.
bool parseReleaseTags(const std::string& json, std::vector<std::string>& out);

}  // namespace update
}  // namespace platform
}  // namespace kernel
