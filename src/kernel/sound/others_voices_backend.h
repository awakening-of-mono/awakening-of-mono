// Online co-op (PC upgrade, setting online): the sound records that play another player's voice. Whether a voice may
// start or must stop another is settled where that player plays, so here these records and this machine's do not see
// each other.
#pragma once
#include <cstdint>

namespace kernel {

struct OthersVoices {
    std::int32_t node[32] = {};  // by sound record: the sound it plays for another player; 0: none
    bool asking = false;         // one of them is being requested
};
inline OthersVoices& othersVoices() {
    static OthersVoices v;
    return v;
}
inline bool isOthersVoice(std::uint32_t record, std::int32_t node) {
    return record < 32u && node != 0 && othersVoices().node[record] == node;
}

}  // namespace kernel
