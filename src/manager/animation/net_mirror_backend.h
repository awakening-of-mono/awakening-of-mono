#pragma once
// Online co-op (setting online; no PS2 equivalent): what a character another machine controls takes from it inside the
// animation step. Bodies in link/bridges/net_colossus.h and net_puppet.h; all do nothing for any other character.
#include <cstdint>

namespace manager {
struct AnimationClass;
struct MotionChangeState;
}  // namespace manager

namespace gamecore {
bool aom_netColossusShift(std::uint32_t obj, ::manager::AnimationClass* snapshot, ::manager::MotionChangeState* change);
std::uint32_t aom_netPuppetRootDynamics(std::uint32_t obj, std::uint32_t kind);
bool aom_netUnseen(std::uint32_t obj);
}  // namespace gamecore
