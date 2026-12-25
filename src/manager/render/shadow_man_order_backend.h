#pragma once
// shadow_man_over_circle (PC upgrade, on by default; debug menu Render options, Effects; no PS2 equivalent). The
// ending's rising shadow men (smoleman_A.nmo) and the dark circle at each one's feet (smokeman_zone.nmo) draw into
// the one shadow-effect mask in DispDispObjGroupModel's far-first order, keyed by the far side of each bounding
// sphere, so a man draws before his circle and the circle's see-through corners (TEST 0x5140b, AFAIL FB_ONLY, alpha
// 0) wipe him out of the mask inside its square. With the setting on, each circle sorts just before its man and he
// is drawn whole over it. No other entry's key changes.
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/settings_backend.h"
#include "../geometry/layout_class_struct.h"
#include "../model/disp_model_class_struct.h"
#include "../model/nmo_model_header_struct.h"
#include "../particle/particle_effect_struct.h"

namespace manager {
inline int32_t GetFirstSortObj(int32_t list);
inline int32_t GetNextSortObj(int32_t listAddr, int32_t currentEntry);
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
}  // namespace manager

namespace manager::shadow_man_order {

enum class Kind { Other, Man, Circle };

inline Kind kindOf(const LayoutClass* lc) {
    using ::kernel::ps2mem::isMapped;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t block = lc->dispBlock.addr;
    if (block < 0x10000u || !isMapped(block, sizeof(DispModelClass)))
        return Kind::Other;
    const uint32_t model = ps2ptr<DispModelClass>(block)->model.addr;
    if (model < 0x10000u || !isMapped(model, sizeof(::kernel::IsysModuleObj)))
        return Kind::Other;
    const uint32_t res = ps2ptr<::kernel::IsysModuleObj>(model)->entry;
    if (res < 0x10000u || !isMapped(res, sizeof(NmoModelHeader)))
        return Kind::Other;
    const uint32_t name = static_cast<uint32_t>(ps2ptr<NmoModelHeader>(res)->name);
    if (name < 0x10000u || !isMapped(name, 18))
        return Kind::Other;
    const char* const n = ps2ptr<const char>(name);
    if (std::strcmp(n, "smoleman_A.nmo") == 0)
        return Kind::Man;
    if (std::strcmp(n, "smokeman_zone.nmo") == 0)
        return Kind::Circle;
    return Kind::Other;
}

// Between DispDispObjGroupModel's first sort list and its second: AddSortObj sorts every entry again by its key on
// the way across, so a circle keyed just past its man's lands just before him.
inline void circlesBeforeTheirMen(int32_t sortList) {
    if (!::kernel::platform::shadowManOverCircleOn())
        return;
    struct Item {
        GeoDispClass* gd;
        float x, z;
    };
    Item men[8], circles[8];
    int nMen = 0, nCircles = 0;
    for (int32_t e = GetFirstSortObj(sortList); e != 0; e = GetNextSortObj(sortList, e)) {
        const uint32_t obj = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(e)));
        const LayoutClass* const lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        if (lc == nullptr)
            continue;
        const Kind k = kindOf(lc);
        if (k == Kind::Other)
            continue;
        const Item it{::kernel::ps2mem::ps2ptr<GeoDispClass>(static_cast<uint32_t>(e)), lc->pos[0], lc->pos[2]};
        if (k == Kind::Man && nMen < 8)
            men[nMen++] = it;
        else if (k == Kind::Circle && nCircles < 8)
            circles[nCircles++] = it;
    }
    // A circle and a man pair when each is the other's nearest across the floor: a circle whose man is not drawn
    // this frame keeps its place.
    auto nearest = [](const Item& a, const Item* set, int n) {
        int k = -1;
        float best = 0.0f;
        for (int j = 0; j < n; ++j) {
            const float dx = set[j].x - a.x, dz = set[j].z - a.z;
            const float d = dx * dx + dz * dz;
            if (k < 0 || d < best) {
                k = j;
                best = d;
            }
        }
        return k;
    };
    for (int i = 0; i < nCircles; ++i) {
        const int m = nearest(circles[i], men, nMen);
        if (m < 0 || nearest(men[m], circles, nCircles) != i)
            continue;
        if (circles[i].gd->sortKey <= men[m].gd->sortKey)
            circles[i].gd->sortKey = std::nextafter(men[m].gd->sortKey, HUGE_VALF);
    }
}

}  // namespace manager::shadow_man_order
