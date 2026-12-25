#pragma once
#include "../../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>

#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp (low-RAM 0x30000000 shadow)
#include "../coop_player_backend.h"

namespace manager {
inline void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
inline std::int32_t initScriptLayoutObj(uint8_t* pool, uint32_t* scriptDef, uint32_t* layoutDef, uint32_t param4,
                                        uint32_t param5, uint32_t param6, uint32_t param7);
}
namespace kernel {
inline int32_t isysAddGroupWithLinkParam(int32_t objPtr, int32_t groupId, int /*caller*/,
                                         int32_t linkParam);  // KERNEL 0x40018AD0
}

namespace gamecore {

// --- established gamecore globals (canonical homes elsewhere) ---
extern std::int32_t DldSysUndefSymbol;  // runtime "null object" marker
extern "C" std::uint32_t SH_WeaponListDEFAULT[8];

namespace weaponfx_re {

extern void player_setWeaponScriptSwitch(std::int32_t playerObj, int weaponList);

// Exact port of SCRSetupWeaponPlayer (RETAIL GAMECORE 0x401CD938)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4390 -- initScriptLayoutObj takes seven arguments (rootPtn first); an unresolved SH_WeaponListDEFAULT reads its table from page 0
// UPGRADED: coop -- the weapon runs in its player's context
// UPGRADED: mods -- SCRSetupWeaponPlayer is hookable
inline std::int32_t SCRSetupWeaponPlayer(std::int32_t playerObj, std::uint32_t weaponId) {
    AOM_MOD_HOOK(SCRSetupWeaponPlayer, playerObj, weaponId);
    using ::kernel::ps2mem::ps2ptr;
    // sp+0 node block, sp+96 layout block: both leave this frame as 32-bit addresses.
    static const std::uintptr_t s_nodeGeo = ::kernel::ps2mem::createPartition(0x40, 0x10);
    std::uint8_t* nodeBuf = reinterpret_cast<std::uint8_t*>(s_nodeGeo);
    const std::uint32_t nodePs2 = static_cast<std::uint32_t>(s_nodeGeo & 0xffffffffu);
    // layoutParam[1]/[2] point at ps2-arena copies of ZeroPoint / IdentityQuaternion.
    static const std::uintptr_t s_zeroPointScr = []() {
        std::uintptr_t p = ::kernel::ps2mem::createPartition(0x10, 0x10);
        std::memcpy(reinterpret_cast<void*>(p), ::ZeroPoint, 16);
        return p;
    }();
    static const std::uintptr_t s_identQuatScr = []() {
        std::uintptr_t p = ::kernel::ps2mem::createPartition(0x10, 0x10);
        std::memcpy(reinterpret_cast<void*>(p), ::IdentityQuaternion, 16);
        return p;
    }();
    std::uint8_t quatBuf[16];       // sp+64
    std::uint8_t posBuf[16];        // sp+80
    std::uint32_t layoutParam[15];  // sp+96

    const int weaponIdx = static_cast<int>(weaponId);

    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(nodeBuf), static_cast<std::int32_t>(playerObj), 0x10000,
        const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
    ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(quatBuf), reinterpret_cast<float*>(posBuf),
                                                   static_cast<int>(playerObj), 0x10000, 0);

    // The import is host storage, so &sym is a host address; the sentinel test at 0x401CD9B8 is kept.
    const bool unlinked = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(DldSysUndefSymbol)) ==
                          reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT[0]);
    const int tableBase = static_cast<int>(unlinked ? *ps2ptr<std::uint32_t>(16u) : SH_WeaponListDEFAULT[4]);  // s2
    const std::uint32_t ref = static_cast<std::uint32_t>(weaponIdx * 0x1c + tableBase + 0x10);

    auto resolve = [ref]() -> std::uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol))
            return 0;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };

    std::int32_t result = 0;
    if (resolve() != 0) {
        std::memset(layoutParam, 0, sizeof(layoutParam));
        layoutParam[1] = static_cast<std::uint32_t>(s_zeroPointScr & 0xffffffffu);
        layoutParam[2] = static_cast<std::uint32_t>(s_identQuatScr & 0xffffffffu);
        layoutParam[7] = 1;
        layoutParam[8] = nodePs2;
        layoutParam[11] = 1;

        const std::uint32_t scriptDefObj = resolve();
        result =
            ::manager::initScriptLayoutObj(::kernel::ps2mem::ps2ptr<std::uint8_t>(::kernel::rootPtn),
                                           reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(scriptDefObj)),
                                           layoutParam, weaponId, 4, static_cast<std::uint32_t>(playerObj), 0);

        if (result != 0) {
            ::kernel::isysAddGroupWithLinkParam(
                static_cast<std::int32_t>(result),
                static_cast<int>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 0,
                0);  // gcGlobalVar+0x280
            ::manager::FlushCollisionWork(result);
            if (const int p = ::kernel::platform::coop::playerOfObject(static_cast<std::uint32_t>(playerObj)); p != 0)
                coopTagObject(static_cast<std::uint32_t>(result), p);
        }
    }

    player_setWeaponScriptSwitch(playerObj, tableBase + weaponIdx * 0x1c);
    return result;
}

}  // namespace weaponfx_re
}  // namespace gamecore
