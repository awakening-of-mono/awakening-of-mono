#pragma once
// Online co-op stable ids (docs/online_protocol.md, Stable ids): what names an object or a motion on the wire.
// PS2 addresses never cross the network; each machine maps a stable id to its own object here.
#include <cstdint>
#include <unordered_map>

namespace kernel {
namespace net {

struct StableId {
    uint16_t stage = 0xFFFF;
    uint16_t index = 0xFFFF;

    static constexpr StableId none() { return {}; }
    constexpr bool valid() const { return stage != 0xFFFF || index != 0xFFFF; }
    constexpr uint32_t packed() const { return static_cast<uint32_t>(stage) | (static_cast<uint32_t>(index) << 16); }
    static constexpr StableId unpack(uint32_t v) {
        return {static_cast<uint16_t>(v & 0xFFFF), static_cast<uint16_t>(v >> 16)};
    }
    friend constexpr bool operator==(StableId a, StableId b) { return a.stage == b.stage && a.index == b.index; }
    friend constexpr bool operator!=(StableId a, StableId b) { return !(a == b); }
};

// A motion's index in its character's motion table; kNoMotion when none.
using MotionId = uint16_t;
inline constexpr MotionId kNoMotion = 0xFFFF;

// One machine's map between stable ids and its own objects. An object is this machine's PS2-memory address of
// the object; 0 is "no object". Not wired to the game yet: the stage loader binds and unbinds in step 3.
class StableIdTable {
public:
    void bind(StableId id, uint32_t object) {
        if (!id.valid() || object == 0)
            return;
        unbindId(id);
        unbindObject(object);
        toObject_[id.packed()] = object;
        toId_[object] = id.packed();
    }
    void unbindId(StableId id) {
        const auto it = toObject_.find(id.packed());
        if (it == toObject_.end())
            return;
        toId_.erase(it->second);
        toObject_.erase(it);
    }
    void unbindObject(uint32_t object) {
        const auto it = toId_.find(object);
        if (it == toId_.end())
            return;
        toObject_.erase(it->second);
        toId_.erase(it);
    }
    // Every id of one stage, when that stage unloads.
    void unbindStage(uint16_t stage) {
        for (auto it = toObject_.begin(); it != toObject_.end();) {
            if (StableId::unpack(it->first).stage == stage) {
                toId_.erase(it->second);
                it = toObject_.erase(it);
            } else {
                ++it;
            }
        }
    }
    void clear() {
        toObject_.clear();
        toId_.clear();
    }
    uint32_t object(StableId id) const {
        const auto it = toObject_.find(id.packed());
        return it == toObject_.end() ? 0 : it->second;
    }
    StableId id(uint32_t object) const {
        const auto it = toId_.find(object);
        return it == toId_.end() ? StableId::none() : StableId::unpack(it->second);
    }
    size_t size() const { return toObject_.size(); }

private:
    std::unordered_map<uint32_t, uint32_t> toObject_;
    std::unordered_map<uint32_t, uint32_t> toId_;
};

}  // namespace net
}  // namespace kernel
