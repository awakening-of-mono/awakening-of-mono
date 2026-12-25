#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A `_ShockFile` record (csv shockfile, 0x10). svdLoadFile stores the voice set it builds at +0xC.
struct ShockFile {
    std::uint8_t pad00[0xC];
    std::int32_t voiceSet;  // the ShockVoiceSet Init_ShockVoiceSet fills  // guess
};
static_assert(offsetof(ShockFile, voiceSet) == 0xC);
static_assert(sizeof(ShockFile) == 0x10);

}  // namespace manager
