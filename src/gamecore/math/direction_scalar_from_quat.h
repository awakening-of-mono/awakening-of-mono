#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"

namespace kernel {
int32_t isysGetThisSubThread();
}

namespace gamecore {

float AI_GetInterRatio(float a, float b, float c, float d, float e);

// Exact port of computeDirectionScalarFromQuat (RETAIL GAMECORE 0x401A2C20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401936D0 -- kite work quaternion +0x250, init-data threshold +0x14
// UPGRADED: mods -- computeDirectionScalarFromQuat is hookable
inline float computeDirectionScalarFromQuat(::gamecore::KiteWork* self, float clampMax) {
    AOM_MOD_HOOK(computeDirectionScalarFromQuat, self, clampMax);
    using namespace vu0;

    // Stack layout (matches original 64-byte frame):
    // sp+0: diff vector (pos, then rotation-transformed, 16 bytes) + w set later
    alignas(16) float stack[4];  // sp+0 to sp+15

    // --- Early exit checks ---
    if (static_cast<uint32_t>(self->isLeader) != 0)
        return 0.0f;
    if (static_cast<uint32_t>(self->playerParented) != 0)
        return 0.0f;

    uint32_t objId2 = static_cast<uint32_t>(self->leaderObj);
    uint32_t guard2c = self->leaderWork.addr;

    if (objId2 == 0)
        return 0.0f;
    if (guard2c == 0)
        return 0.0f;

    // --- Get player and secondary object ---
    uint32_t playerId = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* playerObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerId)));
    ::manager::LayoutClass* obj2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId2)));

    uint8_t* playerPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(playerObj->posPtr.addr));
    uint8_t* obj2PosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj2->posPtr.addr));

    vec4f playerPos = load(playerPosPtr);
    vec4f obj2Pos = load(obj2PosPtr);
    vec4f diff = vsub(obj2Pos, playerPos);
    store(stack, diff);

    // the quaternion at self+0x250 as a matrix, times diff
    // Each op is dest-masked, so the lanes it does not write are kept.
    {
        const vec4f vf8 = diff;
        vec4f vf11 = load(self->invQuat);
        const vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
        vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f}, vf15 = vf14, vf16 = vf14;
        vec4f ACC = vopmula(vf11, vf12);
        vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
        vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
        const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
        ACC = vopmula(vf11, vf10);
        vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
        vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
        ACC = vopmula(vf13, vf12);
        vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
        ACC = vopmula(vf15, vf12);
        vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        ACC = vmulabc_x(vf14, vf8);
        ACC = vmaddabc_y(ACC, vf15, vf8);
        ACC = vmaddabc_z(ACC, vf16, vf8);
        store(stack, vmaddbc_w(ACC, VF00, vf8));
    }

    stack[1] = 0.0f;

    // --- Compute XZ length of transformed vector ---
    // Standard vsqrt length pattern
    vec4f projected = load(stack);
    float projLen = vsqrt((projected.x * projected.x + projected.y * projected.y) + projected.z * projected.z);

    // --- Load threshold from self+0x20 ---
    ::gamecore::KiteEditWorkInitData* threshData = self->editWorkInitData.get();
    float threshold = threshData->groupArea;

    // --- Call external angle/scale function ---
    // AI_GetInterRatio(len, threshold, 2*threshold, 0.0, clampMax)
    float result = AI_GetInterRatio(projLen, threshold, 2.0f * threshold, 0.0f, clampMax);

    // --- Clamp result to [0, clampMax] ---
    if (clampMax < result) {
        result = clampMax;
    }
    if (result < 0.0f) {
        result = 0.0f;
    }

    // --- Negate if projected Z is negative ---
    if (projected.z < 0.0f) {
        result = -result;
    }

    return result;
}

}  // namespace gamecore
