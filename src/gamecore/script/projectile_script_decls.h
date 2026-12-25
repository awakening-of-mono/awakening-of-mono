#pragma once
#include "../ios/isys_accessors.h"
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

namespace gamecore {
void SCRExecBossPreProcess(uint32_t boss_id);
}
extern "C" void SCRExecBossPostProcess(uint32_t boss_id);
namespace gamecore {
void updateScriptDataSystem(uint64_t work);
}
namespace gamecore {
void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
}
namespace gamecore {
inline std::int32_t _gameFlagChk(uint32_t id);
}  // GAMECORE 0x40112F60
extern void _gameFlagSet(int bit_index);
extern "C" int64_t GAMEUTIL_is_player_obj(uint32_t object);
extern "C" void SetCharacterObjDemoMotionMode(uint32_t scaleBits, uint64_t object, uint32_t demoMotionEntry,
                                              uint32_t quatPtr);
namespace gamecore {
void SCRSetDispFlag(int32_t object, int32_t flag);
}
extern "C" void demoManEnd(uint32_t object);
extern "C" void opflowOp1End();
void opflowOp2End(uint32_t param);
namespace manager {
inline void* spriteCreateObject(void* allocator, void* texData);                          // 0x40224E30
inline void spriteSetPosition(void* spriteObj, float x, float y);                         // 0x40227338
inline void spriteSetScale(void* spriteObj, float scaleX, float scaleY);                  // 0x40227488
inline void spriteSetRotation(void* spriteObj, float rotation);                           // 0x40227498
inline void spriteSetColor(void* spriteObj, uint8_t r, uint8_t g, uint8_t b, uint8_t a);  // 0x40227470
inline void spriteSetBlendMode(void* spriteObj, int32_t mode, int32_t srcFactor,
                               int32_t dstFactor);  // 0x402274A0
}
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT
// pools, so the textual interleaving of the 4 GPR-typed and 6 FPR-typed params
// is not recoverable from the disassembly -- any interleaving preserving each
// pool's internal order compiles to identical PS2 code. Tie-broken to the shape of
// the one definition, manager::spriteDrawSprite, which this
// declaration binds to (2026-09-09; it was an extern "C" phantom with no body before).
namespace manager {
void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                      float angle, uint32_t layerIndex, uint32_t cornerSelector);
}  // the one definition: manager/sprite/sprite_draw_sprite.h
namespace manager {
inline void GetCharacterClassControlFrontDirection(float* outDir, const ::manager::CharacterClass* cc);
}  // 0x40241DB8
extern uint32_t gcGameDelta;
extern uint32_t gcPauseFlags;

namespace manager {
inline float GAMEUTIL_get_interp_value(float a, float b, float t);
}
namespace manager {
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);
}  // 0x4026FDE0

// ScriptAnimationObjDef imports for projectileUpdateCoroutine
// These are runtime-linked (sect=0) imports from XFF relocations.
extern "C" {}

namespace gamecore {
extern std::uint8_t* const gcGlobalVar;
}

inline uint32_t arrowFilter(int32_t collResult);

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager
