#pragma once
// Process environment for host code (no PS2 equivalent). hostGetEnv is std::getenv cached per thread, for the
// reads made every frame (ucrt's getenv locks and compares every variable case-insensitively). Every run-time
// write of the environment goes through hostSetEnv, or calls hostEnvChanged after it, so a cached read sees it.
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace kernel {
namespace platform {

inline std::atomic<std::uint32_t>& hostEnvGeneration() {
    static std::atomic<std::uint32_t> s{0};
    return s;
}

inline void hostEnvChanged() {
    hostEnvGeneration().fetch_add(1, std::memory_order_acq_rel);
}

inline void hostSetEnv(const char* name, const char* value) {
#ifdef _WIN32
    ::_putenv_s(name, value);
#else
    ::setenv(name, value, 1);
#endif
    hostEnvChanged();
}

// std::getenv(name); the pointer stays valid until the next change of the environment.
inline const char* hostGetEnv(const char* name) {
    struct Entry {
        std::string name, value;
        std::uint32_t gen = 0;
        bool read = false, set = false;
    };
    thread_local std::unordered_map<std::string_view, std::unique_ptr<Entry>> t_cache;
    const std::uint32_t gen = hostEnvGeneration().load(std::memory_order_acquire);
    auto it = t_cache.find(std::string_view(name));
    if (it == t_cache.end()) {
        auto e = std::make_unique<Entry>();
        e->name = name;
        const std::string_view key(e->name);
        it = t_cache.emplace(key, std::move(e)).first;
    }
    Entry& e = *it->second;
    if (!e.read || e.gen != gen) {
        const char* v = std::getenv(name);
        e.set = v != nullptr;
        e.value = v ? v : "";
        e.gen = gen;
        e.read = true;
    }
    return e.set ? e.value.c_str() : nullptr;
}

}  // namespace platform
}  // namespace kernel
