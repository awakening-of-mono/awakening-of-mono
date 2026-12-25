#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"      // vec4f, VF00, vmulbc_x, qmtc2, mat4_mul_vec4, vrsqrt
#include "../../../kernel/kernel.h"                   // iosGetATan2fExact, GetQuaternionByEulerYXZ, iosSinf
#include "../../../kernel/isys/xff_import_backend.h"  // importedRecordField

extern "C" {
// Only pure-C symbols not present in the boss decls / kernel inlines.
float iosGetSinf(float val);  // aliased as iosSinf in some TUs
}

extern float getValueInterp(float p1, float p2, float p3, float p4);
namespace manager {
struct LayoutClass;
}  // namespace manager
inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);

// The three whose bodies are `namespace gamecore` — see the measurement note above.
// Character-identical to worm_decls.h's copies.
namespace gamecore {
extern void _initBaseMoveTmpWork(void* charaObj, uint32_t* tmpWorkWords, uint32_t* baseMoveWork, void* pathWork);
extern void _initMovePathWork(uint8_t* baseMoveWork, ::gamecore::MovePathWork* pathOut, float reachRadius);
extern int32_t forceSetWayFinish(int param);
extern float CalcDistancePointAndLine(const float* point, const float* lineOrigin, const float* lineDir);
extern bool setLockPassageWork(int param3, uint16_t value);
}

namespace gamecore {
extern uint32_t _compPassagePos(uint8_t* work);
}

namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270
}
extern intptr_t getPathInfo(void* work);
namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}
namespace gamecore {}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}
namespace gamecore {
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
}
namespace gamecore {
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
}
// Forward-declare these so the nico_birdBossStart body parses
// even when the boss decls are not yet included.
namespace gamecore {
extern int SCRGetSizeOfBossWork(void* obj);
}
namespace gamecore {
extern void* SCRCharaInitBossWork(void* memory, void* obj);
}
// getPointPosFromEvent: returns long, compatible with scr_chara.h.
inline std::int32_t getPointPosFromEvent(int pathInfo, int16_t eventId, void* outPos);  // 0x401DB708
// analyzeMotionProperty: matches scr_chara.h line 264 signature exactly.
#include "../../path/point_data_from_event.h"

namespace gamecore {

// Bring kernel inline functions into gamecore scope to avoid C3861 on
// unqualified calls within function bodies.
using kernel::iosGetATan2fExact;

extern void setAttainmentPos(intptr_t pathInfo, const void* pos);

}  // namespace gamecore
