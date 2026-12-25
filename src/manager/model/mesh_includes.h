#pragma once

#include <cstdint>
#include "../../kernel/kernel.h"

#include "../particle/ptclman.h"  // ptclman* env-packet / frame-init / counters
#include "mesh_work_struct.h"

namespace manager {
struct CameraContext;
}
namespace manager {
CameraContext* iosgluGetCameraContext();
}

namespace manager {

// Concept-split into pure body fragments (bodies land inside this namespace,
// exactly as before). See CLAUDE.md concept-split mechanism.
#include "../render/reflection_refraction.h"  // reflection / refraction render-pass stubs
#include "mesh.h"                             // meshCreate / instance-copy / CreateMeshObj / flip

}  // namespace manager
