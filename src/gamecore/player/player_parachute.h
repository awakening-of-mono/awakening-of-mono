#pragma once
#include "../nico/nico_common_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL
#include "../script/character_work_struct.h"
// DATA imports nico_CreatePlayerGetItemObject binds by
// NAME (their decoded addresses are +0x30 stale in
// retail; see that function's banner).
#include "../stage/stage_layout_struct.h"

namespace kernel {
namespace ps2mem {
std::uintptr_t createPartition(std::size_t size, std::size_t align);
}
}

namespace manager {
inline void ResetCharacterObjGeoDynamics(int32_t obj);
}

namespace gamecore {

void getStageLayoutGeometryPointer(uint32_t outPs2, uint32_t geoId, uint32_t configPs2);

inline void getStageLayoutGeometryPointer(uint32_t outPs2, uint32_t geoId, uint32_t configPs2);
// Exact port of nico_createPlayerParachute (RETAIL GAMECORE 0x40176520)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016E630 -- ResetCharacterObjGeoDynamics added; init info and character work offsets
// UPGRADED: mods -- nico_createPlayerParachute is hookable
inline void nico_createPlayerParachute(std::int32_t param1) {
    AOM_MOD_HOOK(nico_createPlayerParachute, param1);
    ::gamecore::PlayerWork* aiWork1 =
        reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(param1))))));
    ::gamecore::PlayerWork* aiWork2 =
        reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(param1))))));

    if (static_cast<int>(aiWork2->parachuteObj.addr) != 0) {
        extern void unloadObj(int objHandle);
        unloadObj(static_cast<int>(aiWork2->parachuteObj.addr));
        aiWork2->parachuteObj.addr = 0;
    }

    nico_ResetCharacterObjFallDownInfo(param1);

    // 4016E684/88 `lw s2,0(v0)`: R_MIPS_HI16/LO16 name the import StageLayout_PLAYER_PARACHUTE.
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t configAddr = static_cast<uint32_t>(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_PLAYER_PARACHUTE")));
    const StageLayout* const config = ps2ptr<const StageLayout>(configAddr);

    static thread_local std::uintptr_t s_stageGeoScr = ::kernel::ps2mem::createPartition(0x40, 0x10);
    getStageLayoutGeometryPointer(static_cast<uint32_t>(s_stageGeoScr & 0xffffffffu), static_cast<uint32_t>(param1),
                                  configAddr + static_cast<uint32_t>(offsetof(StageLayout, parentAttachRef)));

    // The loadObj block's +4/+8/+0xC words are the 32-bit addresses of the sp+0x80/0x90/0xA0 quads.
    static thread_local std::uintptr_t s_rotScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_quatScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_posScr = ::kernel::ps2mem::createPartition(0x10, 0x10);

    float* const posMatrix = reinterpret_cast<float*>(s_posScr);
    posMatrix[0] = config->scaleX;
    posMatrix[1] = config->scaleY;
    posMatrix[2] = config->scaleZ;
    posMatrix[3] = 1.0f;

    float* const rotMatrix = reinterpret_cast<float*>(s_rotScr);
    rotMatrix[0] = -config->posX;
    rotMatrix[1] = config->posY;
    rotMatrix[2] = -config->posZ;
    rotMatrix[3] = 1.0f;

    // lwc1 f12,36(cfg) / lwc1 f13,40(cfg)+neg.s / lwc1 f14,44(cfg) -- all three are FLOAT
    // loads, and a0 is the out quaternion.
    ::kernel::GetQuaternionByDegEulerYXZ(reinterpret_cast<float*>(s_quatScr), config->rotXDeg, -config->rotYDeg,
                                         config->rotZDeg);

    // The loadObj block at sp+0x00, 32-bit words as loadObj reads them; +0x3C is not written.
    uint32_t params[15] = {};
    params[0] = 0;
    params[1] = static_cast<uint32_t>(s_rotScr & 0xffffffffu);
    params[2] = static_cast<uint32_t>(s_quatScr & 0xffffffffu);
    params[3] = static_cast<uint32_t>(s_posScr & 0xffffffffu);
    params[4] = config->useCameraTarget;
    params[5] = 0;
    params[6] = reinterpret_cast<const uint32_t&>(config->cameraEyeDistance);
    params[7] = config->unused_44;
    params[8] = static_cast<uint32_t>(s_stageGeoScr & 0xffffffffu);

    const uint32_t linkAddr = configAddr + static_cast<uint32_t>(offsetof(StageLayout, gameObjectRef));
    uint32_t linkRef = 0;
    if (config->gameObjectRef.back() != 0) {
        const uint32_t base = *ps2ptr<uint32_t>(linkAddr - config->gameObjectRef.back());
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {  // lw DldSysUndefSymbol
            const ::kernel::SheetHeader* const sheet = ps2ptr<const ::kernel::SheetHeader>(base);
            linkRef = sheet->dataAdrs + config->gameObjectRef.index() * sheet->type->recordSize;
        }
    }

    params[9] = linkRef;
    params[10] = 0;
    params[11] = 1;
    params[12] = config->initialMotionStartTime;
    params[13] = 0;
    params[14] = 0;

    extern int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup,
                                    uint32_t geo, uint32_t mode);
    uint32_t handle = static_cast<uint32_t>(loadObj_linkimpl(linkAddr, params, ::kernel::rootPtn, 0u, 0u, 4u));
    aiWork1->parachuteObj.addr = handle;

    nico_ResetCharacterObjFallDownInfo(param1);
    ::manager::ResetCharacterObjGeoDynamics(static_cast<int32_t>(param1));
}

}  // namespace gamecore
