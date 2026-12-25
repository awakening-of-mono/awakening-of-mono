#pragma once

// Exact port of GAMEUTIL_get_node_quaternion_posi_by_id (PREVIEW MANAGER 0x40204428):
// UPGRADED: mods -- GAMEUTIL_get_node_quaternion_posi_by_id is hookable
inline int32_t GAMEUTIL_get_node_quaternion_posi_by_id(float* outQuat, float* outPos, int32_t obj, int64_t nodeId) {
    AOM_MOD_HOOK(GAMEUTIL_get_node_quaternion_posi_by_id, outQuat, outPos, obj, nodeId);
    return GAMEUTIL_get_node_quaternion_posi_by_id_extend(outQuat, outPos, obj, nodeId, 0, 0);
}
