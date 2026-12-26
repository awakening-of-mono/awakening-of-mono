#pragma once
// macOS only, force-included first into every C++ file of the game: the step between an address and a pointer.
// The game keeps PS2 addresses in 32-bit words and turns them into pointers with reinterpret_cast. macOS maps nothing
// below 4 GB (its kernel stops an arm64 program whose __PAGEZERO is smaller), so there PS2 memory is mapped at kWindow
// + address. Integers always hold the unmoved address and pointers the moved one; a pointer cut to 32 bits is still the
// PS2 address, since kWindow's low 32 bits are zero. A C-style cast, a union or a memcpy between the two skips this step.
#ifdef __APPLE__

// The headers a macro named after a keyword must not reach.
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace kernel {
namespace platform {
namespace hostaddr {

inline constexpr std::uint64_t kWindow = 1ull << 44;

template <class To, class From> [[gnu::always_inline]] inline To cast(From&& from) {
    using F = std::decay_t<From>;
    if constexpr (std::is_pointer_v<To> && (std::is_integral_v<F> || std::is_enum_v<F>)) {
        const std::uint64_t a = static_cast<std::uint64_t>(from);
        return reinterpret_cast<To>(a - 1 < 0xFFFFFFFFull ? a | kWindow : a);  // null stays null
    } else if constexpr (std::is_integral_v<To> && std::is_pointer_v<F>) {
        static_assert(sizeof(To) == sizeof(F));
        const std::uint64_t p = reinterpret_cast<std::uint64_t>(static_cast<F>(from));
        return static_cast<To>(p >> 32 == kWindow >> 32 ? p & 0xFFFFFFFFull : p);
    } else {
        return reinterpret_cast<To>(from);
    }
}

// Where p really is, for the system calls that take an address as a number.
inline std::uint64_t real(const void* p) {
    return reinterpret_cast<std::uint64_t>(p);
}

}  // namespace hostaddr
}  // namespace platform
}  // namespace kernel

#define reinterpret_cast ::kernel::platform::hostaddr::cast

#endif
