#include "../geometry/geometry_pointer_struct.h"
#include <cstdint>
#include "get_ambient_color_c.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr -- the page-0 shadow

namespace manager {

// The object-manager resource block base (runtime value of the PS2 global objectManagerResourceInfo),
// installed at graphics init (runtime.h InitObjectManagerResourceInfo host-equiv) — the SAME
// variable the dispObjGroup accessor / render walk use (objectManagerResourceInfo+0x10).
extern int32_t objectManagerResourceInfo;

// Exact port of GetAmbientLightObjGroup (PREVIEW MANAGER 0x4027ef88).  Disasm (MANAGER_relocated2.bin
// UPGRADED: mods -- GetAmbientLightObjGroup is hookable
int* GetAmbientLightObjGroup() {
    AOM_MOD_HOOK(GetAmbientLightObjGroup);
    return reinterpret_cast<int*>(static_cast<uintptr_t>(static_cast<uint32_t>(objectManagerResourceInfo)) + 0x14);
}

// GetAmbientLightClass (0x40276A58) -- body in lighting/ambient_distant_light.h,
// emitted from the main TU.
int GetAmbientLightClass(int objPtr);

// ---------------------------------------------------------------------------
// Genuine leaves of getAmbientColorC that have no static body in the binary.
// ---------------------------------------------------------------------------

// MANAGER .data 0x4030F6C0..C8 (image 1.0f each); the w lane 0x4030F6CC is spelled raw by its users.
float& ambientColorR = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::ambientColorR));
float& ambientColorG = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::ambientColorG));
float& ambientColorB = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::ambientColorB));
// Bilinear sample-offset table (4 (u,v) pairs). PS2 .rodata; the four offsets center the
// 2x2 footprint. Faithful values from the binary's offset table (±0.5 texel grid).
float ambientSampleOffsets[8] = {
    -0.5f, -0.5f, 0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 0.5f,
};

}  // namespace manager
