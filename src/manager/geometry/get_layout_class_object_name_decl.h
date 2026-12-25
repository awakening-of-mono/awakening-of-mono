#pragma once

// Exact port of GetLayoutClassObjectName (PREVIEW MANAGER 0x4026FBA0):
const char* GetLayoutClassObjectName(
    uint8_t*
        layoutClass);  // re-emit collapsed -> canonical in src/manager/geometry/layout_obj_child_links.h (disasm-RE PICK_FAITHFUL)
