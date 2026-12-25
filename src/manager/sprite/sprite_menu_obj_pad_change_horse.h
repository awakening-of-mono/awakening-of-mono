#pragma once

inline void mcGetCompleteTimeAttack(int* out1, int* out2);  // save/mc_get_complete_time_attack.h

// Exact port of spriteMenuObjPadChangeHorse (RETAIL MANAGER 0x40299520)
// UPGRADED: mods -- spriteMenuObjPadChangeHorse is hookable
//   0x40320328 is the pad button context, 0x40320C20 padManagerData's held mask.
inline int spriteMenuObjPadChangeHorse() {
    AOM_MOD_HOOK(spriteMenuObjPadChangeHorse);
    int val0 = 0, val1 = 0;
    mcGetCompleteTimeAttack(&val0, &val1);

    if (val1 != 0) {
        if (val0 != 0) {
            const MenuControlButtonContext* const buttons =
                ::kernel::ps2mem::ps2ptr<const MenuControlButtonContext>(menuControlButtonMap());
            int padFlags =
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::IosPadData>(cell::manager::padManagerData)->held);
            signed char btn11 = buttons->horseChange1;
            if ((padFlags & (1 << btn11)) != 0) {
                return 1;
            }
        }
        if (val1 != 0 || val0 != 0) {
            const MenuControlButtonContext* const buttons =
                ::kernel::ps2mem::ps2ptr<const MenuControlButtonContext>(menuControlButtonMap());
            int padFlags =
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::IosPadData>(cell::manager::padManagerData)->held);
            signed char btn12 = buttons->horseChange2;
            if ((padFlags & (1 << btn12)) != 0) {
                return 2;
            }
        }
    } else if (val0 != 0) {
        const MenuControlButtonContext* const buttons =
            ::kernel::ps2mem::ps2ptr<const MenuControlButtonContext>(menuControlButtonMap());
        int padFlags =
            static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::IosPadData>(cell::manager::padManagerData)->held);
        signed char btn12 = buttons->horseChange2;
        if ((padFlags & (1 << btn12)) != 0) {
            return 2;
        }
    }
    return 0;
}
