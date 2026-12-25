#pragma once

// Exact port of getOutSideVectorXYZSquare (PREVIEW MANAGER 0x4026B678):
//   Returns the squared length of max(|x|,|y|,|z|) broadcast to xyz, i.e. 3*max²
//   Assembly: finds max of 3 floats at +0x30/+0x34/+0x38, broadcasts, vmul+horizontal sum
float getOutSideVectorXYZSquare(
    const uint8_t*
        obj);  // re-emit collapsed -> canonical in src/manager/lighting/fog_col_man.h (disasm-RE PICK_FAITHFUL)
