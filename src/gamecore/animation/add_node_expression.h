#pragma once

namespace gamecore {

// Exact port of add_node_expression (PREVIEW GAMECORE 0x4014C650)
// UPGRADED: mods -- add_node_expression is hookable
void add_node_expression(void* expressionWork, unsigned int nodePayload) {
    AOM_MOD_HOOK(add_node_expression, expressionWork, nodePayload);
    unsigned int* base = static_cast<unsigned int*>(expressionWork);
    int count = static_cast<int>(base[0x27]);
    if (count >= 30)
        return;
    unsigned int* slot = base + (count * 0x38) / sizeof(unsigned int);
    unsigned int* node = slot + 0xa0 / sizeof(unsigned int);
    node[3] = 0;
    node[0] = 0;
    node[2] = 0;
    node[1] = 0;
    ::manager::GAMEUTIL_reset_interp_value_cntrl(reinterpret_cast<uint8_t*>(slot + 0xb0 / sizeof(unsigned int)), 0.0f);
    ::manager::GAMEUTIL_reset_interp_value_cntrl(reinterpret_cast<uint8_t*>(slot + 0xbc / sizeof(unsigned int)), 0.0f);
    ::manager::GAMEUTIL_reset_interp_value_cntrl(reinterpret_cast<uint8_t*>(slot + 0xc8 / sizeof(unsigned int)), 0.0f);
    node[0x34 / sizeof(unsigned int)] = 0;
    node[0] = nodePayload;
    base[0x27] = static_cast<unsigned int>(count + 1);
}

}  // namespace gamecore
