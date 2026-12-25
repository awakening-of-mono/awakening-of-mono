#pragma once

namespace gamecore {

// Exact port of constructor_expression_change (PREVIEW GAMECORE 0x4014C7D8): one leading word,
// then the 6-word group five times -- 0x4014C7E8 decrements v0 (from 4) BEFORE the 0x4014C804
// `bgez` test, so the loop runs for v0 = 3,2,1,0,-1.  0x7C bytes in all.
// UPGRADED: mods -- constructor_expression_change is hookable
void constructor_expression_change(uint32_t* p) {
    AOM_MOD_HOOK(constructor_expression_change, p);
    *p = 0;
    ++p;
    for (int i = 4; i >= 0; --i) {
        p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = 0;
        p += 6;
    }
}

}  // namespace gamecore
