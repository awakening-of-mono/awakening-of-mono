#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "model_clip_skin_retail.h"  // modelClipDistanceFade, model_clip_project_and_distance
#include "disp_model_class_struct.h"
#include "nmo_model_header_struct.h"

namespace manager {

uint32_t clipByMinMaxCube(const float* minCorner, const float* maxCorner, const float* clipMatrix);

// Exact port of modelClipSkin (RETAIL MANAGER 0x4021D320)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021C130 -- near cull gated on the near-clipping switch, radius scale from the LOD def, LOD skipped at +0x244 >= 0.99, distance fade, frustum box test
// UPGRADED: mods -- modelClipSkin is hookable
// Returns the skinned-model LOD level, -1 for none, or -2 when culled.
inline float modelClipSkin(int32_t dispModelAddr, int32_t posMtxAddr) {
    AOM_MOD_HOOK(modelClipSkin, dispModelAddr, posMtxAddr);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* const obj = ps2ptr<uint8_t>(static_cast<uint32_t>(dispModelAddr));
    ::manager::DispModelClass* const objCls = reinterpret_cast<::manager::DispModelClass*>(obj);
    uint8_t* const posMtx = ps2ptr<uint8_t>(static_cast<uint32_t>(posMtxAddr));
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    const uint32_t resW = ps2ptr<::kernel::IsysModuleObj>(objCls->model.addr)->entry;
    ::manager::NmoModelHeader* const res = ps2ptr<::manager::NmoModelHeader>(resW);

    const uint32_t lodDefW = res->data;
    float radiusScale = __builtin_bit_cast(float, 0x3f999999u);
    if (lodDefW != 0)
        radiusScale = ps2ptr<::manager::NmoModelData>(lodDefW)->radiusScale;

    if (((res->flags << 8) >> 32 & 1) != 0)
        return -2.0f;
    // RETAIL .bss 0x4031F574, the near-clipping switch (SetDisplayModelNearClippingSwitch).
    if (modelNearClippingSwitch() != 0) {
        const float nearDist = ps2ptr<::manager::NmoModelData>(lodDefW)->nearClipDistance;
        if (0.0f < nearDist) {
            const vec4f d = vsub(load(posMtx + 0x30), load(ctx->position));
            if (vsqrt(dot3(d, d)) < nearDist)
                return -2.0f;
        }
    }

    alignas(16) float sortPos[4];
    alignas(16) float boundSphere[4];
    alignas(16) float camPosXZ[4];
    store(boundSphere, load(res->boundSphere));
    boundSphere[3] *= objCls->scale * radiusScale;
    const float sortDepth = model_clip_project_and_distance(
        reinterpret_cast<vec4f*>(sortPos), dispModelAddr, reinterpret_cast<const vec4f*>(boundSphere), posMtxAddr, ctx);
    if ((res->flagsLo & 1) != 0 && boundSphere[3] <= sortDepth)
        return -2.0f;

    float lod = -1.0f;
    if (!(__builtin_bit_cast(float, 0x3f7d70a3u) <= objCls->transparency)) {
        const ::manager::NmoModelData* lodDef = ps2ptr<::manager::NmoModelData>(res->data);
        float dist;
        switch (lodDef->lodDistanceMode) {
        case ::manager::kNmoLodDistanceSlot1:
            dist = objCls->lodDistances[1];
            break;
        case ::manager::kNmoLodDistanceSlot2:
            dist = objCls->lodDistances[2];
            break;
        case ::manager::kNmoLodDistanceSlot0:
            dist = objCls->lodDistances[0];
            break;
        case ::manager::kNmoLodDistanceCameraXZ: {
            const ::manager::CameraContext* const c = ::manager::iosgluGetCameraContext();
            store(camPosXZ, load(reinterpret_cast<const uint8_t*>(c->position)));
            *reinterpret_cast<int32_t*>(&sortPos[1]) = 0;
            *reinterpret_cast<int32_t*>(&camPosXZ[1]) = 0;
            const vec4f d = vsub(load(sortPos), load(camPosXZ));
            dist = vsqrt(dot3(d, d));
            lodDef = ps2ptr<::manager::NmoModelData>(res->data);
            break;
        }
        case ::manager::kNmoLodDistanceCamera: {
            const ::manager::CameraContext* const c = ::manager::iosgluGetCameraContext();
            const vec4f d = vsub(load(sortPos), load(reinterpret_cast<const uint8_t*>(c->position)));
            dist = vsqrt(dot3(d, d));
            lodDef = ps2ptr<::manager::NmoModelData>(res->data);
            break;
        }
        default:
            dist = 0.0f;
            break;
        }

        const float* const thr = lodDef->lodThresholds;
        const float hyst = lodDef->lodHysteresis;
        float tier;
        if (thr[2] < dist)
            tier = 3.0f;
        else if (thr[1] < dist)
            tier = 2.0f;
        else if (thr[0] < dist)
            tier = 1.0f;
        else
            tier = 0.0f;
        if (0.0f < hyst && 0.0f <= tier) {
            const float prev =
                static_cast<float>(static_cast<int64_t>(reinterpret_cast<uint64_t&>(objCls->scale) << 21) >> 61);
            if (prev < tier) {
                if (thr[2] + hyst < dist)
                    tier = 3.0f;
                else if (thr[1] + hyst < dist)
                    tier = 2.0f;
                else if (thr[0] + hyst < dist)
                    tier = 1.0f;
            } else if (tier < prev) {
                if (dist < thr[0] - hyst)
                    tier = 0.0f;
                else if (dist < thr[1] - hyst)
                    tier = 1.0f;
                else if (dist < thr[2] - hyst)
                    tier = 2.0f;
            }
        }

        const uint32_t lodCount = static_cast<uint32_t>(res->lodCount);
        bool haveTier = static_cast<uint32_t>(::vu0::ps2_cvt_w_s(tier)) < lodCount;
        if (!haveTier && lodDef->cullPastLastLod == 0) {
            tier = static_cast<float>(lodCount - 1u);
            haveTier = true;
        }
        if (haveTier) {
            if (res->distanceFade != 0)
                tier = modelClipDistanceFade(static_cast<int32_t>(resW), dispModelAddr, posMtxAddr, tier);
            lod = tier;
        }
    }

    if (lod < 0.0f)
        return -1.0f;
    if (!(0.0f <= sortDepth))
        return lod;
    if (static_cast<int32_t>(resW) == -0x30)
        return lod;

    const uint8_t* const box = ps2ptr<uint8_t>(res->lodBoxes[::vu0::ps2_cvt_w_s(lod)]);
    const vec4f c0 = load(ctx->matrix5A0), c1 = load(ctx->matrix5A0 + 4), c2 = load(ctx->matrix5A0 + 8),
                c3 = load(ctx->matrix5A0 + 12);
    alignas(16) uint8_t clipMtx[64];
    for (int r = 0; r < 4; ++r)
        store(clipMtx + r * 16, mat4_mul_vec4(c0, c1, c2, c3, load(posMtx + r * 16)));
    if (clipByMinMaxCube(reinterpret_cast<const float*>(box), reinterpret_cast<const float*>(box + 0x10),
                         reinterpret_cast<const float*>(clipMtx)) != 0)
        return -2.0f;
    return lod;
}

}  // namespace manager

// Exact port of transmitAllDisplayLayers (RETAIL MANAGER 0x4021DCA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021C960 -- retail layer set and microcode ids
// UPGRADED: mods -- transmitAllDisplayLayers is hookable
extern "C" void transmitAllDisplayLayers(void) {
    AOM_MOD_HOOK(transmitAllDisplayLayers);
    ::kernel::iosDlPushLayer(2);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(3);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(5);
    ::manager::transMicroCode(5);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(6);
    ::manager::transMicroCode(5);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(10);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(8);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(18);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(22);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(1);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(9);
    ::manager::transMicroCode(2);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(17);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(12);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(13);
    ::manager::transMicroCode(0);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(15);
    ::manager::transMicroCode(1);
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(14);
    ::manager::transMicroCode(1);
    ::kernel::iosDlPopLayer();
}
