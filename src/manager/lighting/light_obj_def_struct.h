#pragma once

#include <cstddef>
#include <cstdint>
#include "../geometry/script_obj_def_struct.h"

namespace manager {

// A `_LightObjDef` sheet record, initLightObj's second argument; loaded data, no size. No retail NICO.DAT module
// imports `_LightObjDef`, and the light object block its words are copied into has no reader.
struct LightObjDef {
    std::uint8_t pad00[0x4];
    std::int32_t unused_04;
    float unused_08;
    float unused_0C;
    float unused_10;
    float unused_14;
    float unused_18;
    float unused_1C;
    float unused_20;
    float unused_24;
};
static_assert(offsetof(LightObjDef, unused_04) == 0x04);
static_assert(offsetof(LightObjDef, unused_08) == 0x08);
static_assert(offsetof(LightObjDef, unused_0C) == 0x0C);
static_assert(offsetof(LightObjDef, unused_10) == 0x10);
static_assert(offsetof(LightObjDef, unused_14) == 0x14);
static_assert(offsetof(LightObjDef, unused_18) == 0x18);
static_assert(offsetof(LightObjDef, unused_1C) == 0x1C);
static_assert(offsetof(LightObjDef, unused_20) == 0x20);
static_assert(offsetof(LightObjDef, unused_24) == 0x24);

// initLightObj's third argument: the layout init block loadObj hands initLayoutObj, of which it reads +0x14/+0x18/+0x24.
using LightObjInitRec = LayoutObjInitDef;
static_assert(offsetof(LightObjInitRec, focusSkeleton) == 0x14);
static_assert(offsetof(LightObjInitRec, cameraEyeDistance) == 0x18);
static_assert(offsetof(LightObjInitRec, ownerObj) == 0x24);

// What initLightObj builds on its stack and CreateLightObj reads: 0xB0 bytes copied by the ld/sd loop at 0x40286AAC.
struct LightObjCreateParam {  // guess
    LayoutObjCreateParam layout00;
    std::int32_t unused_7C;
    float unused_80[4];
    float unused_90[4];
    float unused_A0;
    float unused_A4;
    std::uint8_t padA8[0x8];
};
static_assert(offsetof(LightObjCreateParam, layout00) == 0x00);
static_assert(offsetof(LightObjCreateParam, unused_7C) == 0x7C);
static_assert(offsetof(LightObjCreateParam, unused_80) == 0x80);
static_assert(offsetof(LightObjCreateParam, unused_90) == 0x90);
static_assert(offsetof(LightObjCreateParam, unused_A0) == 0xA0);
static_assert(offsetof(LightObjCreateParam, unused_A4) == 0xA4);
static_assert(sizeof(LightObjCreateParam) == 0xB0);

}  // namespace manager
