#pragma once
#include "../script/scr_functions_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../script/character_work_retail_layout.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {
extern int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                                      const float* posParam);
extern void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
}  // namespace manager

namespace gamecore {

inline int getPlayerColCont2(uint32_t obj);
inline std::int32_t ColCont2_IsColStatus(int32_t context, uint64_t mask, uint64_t expected);
inline std::int32_t SCRGetCollision(::manager::GeometryPointer* out, void* start, void* end, void* colData);
// Exact port of SCRFuncKameRockLWSLoad (RETAIL GAMECORE 0x401CA948)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2070 -- scatter radius offset by a2; the probe runs from y 70 to -30; at most 11 misses; each spawn joins group gcGlobalVar+0x304
// UPGRADED: mods -- SCRFuncKameRockLWSLoad is hookable
// a0, a1 = count, a2 = radius offset, t2 = packed reference, f12..f15.
inline void SCRFuncKameRockLWSLoad(void* scrWork, int32_t count, int32_t radiusOffset, float heightBase,
                                   float heightRandom, float scaleBase, float scaleRandom, void* rockDefRef) {
    AOM_MOD_HOOK(SCRFuncKameRockLWSLoad, scrWork, count, radiusOffset, heightBase, heightRandom, scaleBase, scaleRandom,
                 rockDefRef);
    extern int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup,
                                    uint32_t geo, uint32_t mode);

    const auto resolveRef = [](const uint8_t* refAddr) -> uint8_t* {
        const uint32_t raw = *reinterpret_cast<const uint32_t*>(refAddr);
        const uint32_t off = raw & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t container = off != 0 ? *reinterpret_cast<const uint32_t*>(refAddr - off) : 0u;
        if (container == 0 || container == static_cast<uint32_t>(DldSysUndefSymbol))
            return nullptr;
        const uint32_t stride = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(container)->type->recordSize;
        return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(container)->dataAdrs +
            ((raw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride));
    };

    constexpr float ONE = 1.0f;  // f24
    ::gamecore::TortoiseWork* const aiWork =
        static_cast<::gamecore::TortoiseWork*>(::gamecore::GetSCRCharaAIWorkPtr(scrWork));  // s3
    ::gamecore::SCRDataCtrlWork* const dataCtrl = getSCRDataCtrlWork(scrWork);              // s2
    int32_t* const spawned = &aiWork->rockCount;

    uint8_t* const rockDef = resolveRef(static_cast<const uint8_t*>(rockDefRef));  // s0
    const ::gamecore::StageLayout* const rockRec = reinterpret_cast<const ::gamecore::StageLayout*>(rockDef);
    alignas(16) float sp96_const[4];
    std::memcpy(sp96_const, reinterpret_cast<const void*>(&kameRockRefPoint()), 16);

    int32_t misses = 0;  // s7
    if (*spawned >= count || rockDef == nullptr)
        return;
    uint8_t* const lwsDef = resolveRef(rockDef + offsetof(::gamecore::StageLayout, gameObjectRef));  // s4
    if (lwsDef == nullptr)
        return;

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x120, 0x10);
    float* const rockPos = reinterpret_cast<float*>(s_frame + 64);  // sp+64 (working), sp+80 (centre)
    int32_t radius;                                                 // s2
    {
        const int32_t colCont2 = getPlayerColCont2(dataCtrl->playerObj.addr);
        if (ColCont2_IsColStatus(colCont2, ::manager::kCollisionAttrEventMask, 0x00200000ULL) != 0) {
            ::manager::LayoutClass* const obj = dataCtrl->playerLayout.get();
            std::memcpy(rockPos, ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(obj->posPtr.addr)),
                        16);
            radius = radiusOffset + 1;
        } else {
            std::memcpy(rockPos, sp96_const, 16);
            radius = radiusOffset + 5;
        }
        std::memcpy(rockPos + 4, rockPos, 16);
    }

    int32_t spawnIdx = *spawned;
    if (spawnIdx >= count)
        return;

    uint8_t* const sp0_result = reinterpret_cast<uint8_t*>(s_frame);  // sp+0
    alignas(16) float sp112_pre[4];
    alignas(16) float sp128_post[4];
    alignas(16) uint32_t sp144_param[15];  // sp+144..sp+203
    float* const sp208_scale = reinterpret_cast<float*>(s_frame + 208);
    float* const sp224_vec = reinterpret_cast<float*>(s_frame + 224);
    float* const sp240_quat = reinterpret_cast<float*>(s_frame + 240);  // s5
    float* const sp256_vec = reinterpret_cast<float*>(s_frame + 256);

    do {
        // a1 % 4 by movn/sra, truncating (negative for a negative counter).
        int32_t v1 = spawnIdx < 0 ? spawnIdx + 3 : spawnIdx;
        v1 >>= 2;
        const int32_t caseVal = spawnIdx - (v1 << 2);
        const float ringRadius = static_cast<float>(spawnIdx) * 3.5f;  // 0x40600000
        float f20;
        switch (caseVal) {
        case 0:
            f20 = ringRadius + static_cast<float>(radius);
            rockPos[0] = rockPos[4] - f20 * ::kernel::iosGetRandom();
            f20 *= ::kernel::iosGetRandom();
            rockPos[2] = rockPos[6] - f20;
            break;
        case 1:
            f20 = ringRadius + static_cast<float>(radius);
            rockPos[0] = rockPos[4] - f20 * ::kernel::iosGetRandom();
            f20 *= ::kernel::iosGetRandom();
            rockPos[2] = rockPos[6] + f20;
            break;
        case 2:
            f20 = ringRadius + static_cast<float>(radius);
            rockPos[0] = rockPos[4] + f20 * ::kernel::iosGetRandom();
            f20 *= ::kernel::iosGetRandom();
            rockPos[2] = rockPos[6] - f20;
            break;
        case 3:
            f20 = ringRadius + static_cast<float>(radius);
            rockPos[0] = rockPos[4] + f20 * ::kernel::iosGetRandom();
            f20 *= ::kernel::iosGetRandom();
            rockPos[2] = rockPos[6] + f20;
            break;
        default:
            break;
        }

        std::memcpy(sp112_pre, rockPos, 16);
        std::memcpy(sp128_post, rockPos, 16);
        sp112_pre[1] = 70.0f;    // 0x428C0000
        sp128_post[1] = -30.0f;  // 0xC1F00000
        if (SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(sp0_result), sp112_pre, sp128_post,
                            reinterpret_cast<void*>(&gcGlobal()->terrainColiGroup)) == 0) {
            ++misses;
            std::memcpy(rockPos + 4, sp96_const, 16);
            std::memcpy(rockPos, sp96_const, 16);
            if (misses >= 11)
                return;
        } else {
            rockPos[1] = heightBase + (rockPos[5] + heightRandom * ::kernel::iosGetRandom());

            sp208_scale[0] = scaleBase;
            sp208_scale[1] = scaleBase;
            sp208_scale[2] = scaleBase;
            sp208_scale[3] = ONE;

            sp256_vec[0] = rockRec->scaleX;
            sp256_vec[1] = rockRec->scaleY;
            sp256_vec[2] = rockRec->scaleZ;
            sp256_vec[3] = ONE;

            sp224_vec[0] = -rockRec->posX;
            sp224_vec[1] = rockRec->posY;
            sp224_vec[2] = -rockRec->posZ;
            sp224_vec[3] = ONE;

            ::kernel::GetQuaternionByDegEulerYXZ(sp240_quat, rockRec->rotXDeg, -rockRec->rotYDeg, rockRec->rotZDeg);

            sp144_param[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp224_vec));
            sp144_param[3] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp256_vec));
            sp144_param[0] = 0;
            sp144_param[2] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp240_quat));
            sp144_param[8] = 0;
            sp144_param[4] = rockRec->useCameraTarget;
            sp144_param[5] = static_cast<uint32_t>(
                reinterpret_cast<uintptr_t>(resolveRef(rockDef + offsetof(::gamecore::StageLayout, focusSkeletonRef))));
            *reinterpret_cast<float*>(&sp144_param[6]) = rockRec->cameraEyeDistance;
            sp144_param[7] = rockRec->unused_44;
            sp144_param[9] = 0;
            sp144_param[10] = 0;
            sp144_param[11] = 1;
            sp144_param[12] = rockRec->initialMotionStartTime;
            sp144_param[13] = 0;
            sp144_param[14] = 0;

            sp208_scale[0] += scaleRandom * ::kernel::iosGetRandom();
            sp208_scale[1] += scaleRandom * ::kernel::iosGetRandom();
            sp208_scale[2] += scaleRandom * ::kernel::iosGetRandom();
            sp144_param[3] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp208_scale));
            sp144_param[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rockPos));
            sp144_param[0] = cell::kernel::
                ZeroPoint;  // ZeroPoint (retail KERNEL); the reloc names it, its addend is not the address

            const int32_t rock = loadObj_linkimpl(
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lwsDef)), sp144_param, ::kernel::rootPtn,
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 1u, 4u);
            if (rock != 0) {
                *spawned += 1;
                ::kernel::isysAddGroupWithLinkParam(
                    rock, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossRockGroup)), 0,
                    0);  // 401cae88
            }
        }
        spawnIdx = *spawned;
    } while (spawnIdx < count);
}

}  // namespace gamecore
