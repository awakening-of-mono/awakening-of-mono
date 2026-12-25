#pragma once
#include "demo_flow_decls.h"
#include "../animation/expression_work_struct.h"

inline void arrowProjectileUpdateLoop();

// Exact port of set_root_node_data_expression (PREVIEW GAMECORE 0x4014C718):
// UPGRADED: mods -- set_root_node_data_expression is hookable
inline void set_root_node_data_expression(float heading, float pitch, float bank, float posX, float posY, float posZ,
                                          ::gamecore::ExpressionWork* nodeData) {
    AOM_MOD_HOOK(set_root_node_data_expression, heading, pitch, bank, posX, posY, posZ, nodeData);
    nodeData->rootZ = posZ;
    nodeData->rootHeading = heading;
    nodeData->rootPitch = pitch;
    nodeData->rootBank = bank;
    nodeData->rootX = posX;
    nodeData->rootY = posY;
    nodeData->unused_68 = 0;
}

// Exact port of set_node_data_expression (PREVIEW GAMECORE 0x4014C740):
// UPGRADED: mods -- set_node_data_expression is hookable
inline void set_node_data_expression(float heading, float pitch, float bank, ::gamecore::ExpressionWork* base,
                                     int nodeID, int convMode) {
    AOM_MOD_HOOK(set_node_data_expression, heading, pitch, bank, base, nodeID, convMode);
    if (nodeID != 0) {
        int count = base->nodeCount;
        ::gamecore::ExpressionNode* nodePtr = base->nodeA0;
        for (int i = 0; i < count; i++, nodePtr++) {
            if (nodePtr->node == static_cast<std::uint32_t>(nodeID)) {
                nodePtr->convMode = convMode;
                nodePtr->heading = heading;
                nodePtr->pitch = pitch;
                nodePtr->bank = bank;
                return;
            }
        }
    }
}
