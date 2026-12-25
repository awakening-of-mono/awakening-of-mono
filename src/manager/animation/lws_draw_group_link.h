#pragma once

#include <cstdint>
#include "../../kernel/isys/isys_backend.h"   // kernel::isysAddGroupWithLinkParam (real body)
#include "exec_object_animation_apply.h"  // ExecObjectAnimationApplyEntry

namespace manager {

inline void gsDrawVolumeDispatcher(void* workPtr /*(a0->s3)*/, int32_t activeEntry /*(a1->s6)*/, void* obj_a2 /*(a2)*/,
                                   void* obj_a3 /*(a3->s4)*/, int32_t nodeSel /*(a4=t0->s1)*/,
                                   void* buffer /*(a5=t1->s2)*/, int32_t param2 /*(a6=t2->s8)*/,
                                   void* entryArrayPtr /*(a7=t3->s0)*/, float arg_f12, float arg_f13,
                                   int32_t actP1 /*(stk0->s5)*/) {
    ::manager::ExecObjectAnimationApplyEntry(workPtr, activeEntry, obj_a2, obj_a3, nodeSel, buffer, param2,
                                                entryArrayPtr, arg_f12, arg_f13, actP1);
}

}  // namespace manager
