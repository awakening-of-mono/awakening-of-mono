#pragma once
// The binding rows of mod_bindings_backend.h, which is generated: for each hookable function its Lua name, id,
// argument names and flags. The argument and result kinds and the game.call thunk come from the function's own hook line (g_reg, mod_hook_backend.h); a row whose
// hook line was not compiled is left out when the table is registered.
#include <cstddef>
#include <cstdint>

#include "mod_hook_backend.h"

namespace kernel {
namespace platform {
namespace modhook {

inline constexpr unsigned kFlagYields = 1u;  // may reach a fiber switch: game.call refuses it
inline constexpr unsigned kFlagHot = 2u;     // hook.add refuses it: rules and observers only
// Above this many calls a frame, measured (tools/mod_hot_list.txt), a function is hot.
inline constexpr int kHotCallsPerFrame = 10;

struct BindingRow {
    const char* name;
    int id;
    const char* argNames;  // comma-separated, in order
    unsigned flags;
};

// A registered row: the generated one plus what its hook line registered.
struct Binding {
    const char* name;
    int id;
    int nargs;
    const ArgInfo* args;
    ArgInfo ret;
    const char* argNames;
    unsigned flags;
    Thunk call;
    const Registration* reg;
};

// Once, before mods load: the generated table (main.cpp) or a test's own. Rows with no registered hook line are
// dropped; view slots must be set before.
void registerBindings(const BindingRow* table, std::size_t count);

}  // namespace modhook
}  // namespace platform
}  // namespace kernel

#define AOM_MOD_BINDING(id, argNames, flags)                                                                           \
    ::kernel::platform::modhook::BindingRow {                                                                          \
        #id, ::aom_mod_id::id, argNames, flags                                                                         \
    }
