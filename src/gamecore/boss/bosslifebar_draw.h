#pragma once
#include "boss_demo_decls.h"

#include "../../manager/render/gl.h"  // MANAGER's GL layer: ::glEnable.., ::manager::glBegin/glVertex2f
namespace manager {
inline int32_t glBegin(int32_t primType);
void glBlendFunc(int32_t srcFactor, int64_t dstFactor);
}

