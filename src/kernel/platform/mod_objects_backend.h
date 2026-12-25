#pragma once
// The live object list for mods: every isys group and its live
// members, read from the host object manager without isysGroupForFirst/Next, which bump refcounts and open walk
// slots. In main.cpp's unity build because the manager lives in kernel_decls.h; main.cpp registers it.
#include <algorithm>
#include <cstdint>
#include <vector>

#include "../kernel_decls.h"
#include "mod_lua_backend.h"

namespace kernel {
namespace platform {

inline void modObjectGroups(std::vector<ModObjectGroup>& out) {
    auto& mgr = ::kernel::getIsysManager();
    if (!mgr.initialized)
        return;
    for (const auto& kv : mgr.groupKeyMap) {
        const int g = kv.second;
        if (g < 0 || g >= ::kernel::ISYS_MAX_GROUPS)
            continue;
        ModObjectGroup grp;
        grp.key = static_cast<std::uint32_t>(kv.first);
        int guard = ::kernel::ISYS_MAX_NODES;
        for (int idx = mgr.groups[g].firstLink; idx > 0 && idx < ::kernel::ISYS_MAX_NODES && guard-- > 0;
             idx = mgr.nodes[idx].nextLink) {
            const auto& node = mgr.nodes[idx];
            if (node.deleteFlag == 0 && node.objDataPtr != 0)
                grp.objects.push_back(static_cast<std::uint32_t>(node.objDataPtr));
        }
        if (!grp.objects.empty())
            out.push_back(std::move(grp));
    }
    std::sort(out.begin(), out.end(), [](const ModObjectGroup& a, const ModObjectGroup& b) { return a.key < b.key; });
}

}  // namespace platform
}  // namespace kernel
