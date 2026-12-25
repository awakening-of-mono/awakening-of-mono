#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <malloc.h>  // alloca
#include "../../../kernel/math/vu0_intrinsics.h"

// Forward declarations for extern symbols (PS2 RAM globals, cross-module functions)

extern float gcAnimeDelta;

// PS2 RAM globals accessed as absolute addresses in worm routines
inline uint8_t* wormGenealogicalNodeIndex =
    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::wormGenealogicalNodeIndex));
inline uint8_t* wormDownHeadClearedWord =
    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::wormDownHeadClearedWord));
inline uint64_t* kWormTailNegZPoint =
    ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::wormTailNegZPoint));
// KERNEL unitvec constants (GAMECORE import, stale operands in names):
// g_defaultVec_0x00033040: stale 0x33040 → TRUE 0x40033030 = ZeroVector (0,0,0,0)
// g_defaultVec_0x00033060: stale 0x33060 → TRUE 0x40033050 = YUnitVector (0,1,0,0)

// getHorseInterpSpeed is gamecore::getHorseInterpSpeed(void*) (horse/horse.h)
namespace gamecore {
extern float getHorseInterpSpeed(void* obj);
}

inline void analyzeTargetRelativeDirection(uint8_t* tmpRaw);
#include "worm_reset_attain_limit_seeds.h"

inline int32_t buildRotationMatrixAccumulator(uint8_t* outPos, uint8_t* tmpRaw);
inline void iterativeCollisionStep(uint8_t* attainPos, uint8_t* dir, int32_t a2_flag, uint8_t* tmpWork);

#include "worm_ctrl_work_integrate.h"

// _compPassagePos GAMECORE 0x401DF4C0 — returns 0/1
namespace gamecore {
extern uint32_t _compPassagePos(uint8_t* work);

inline void attackTargetingCalc(uint8_t* obj, const uint8_t* inputPos);

extern void _initBaseMoveTmpWork(void* charaObj, uint32_t* tmpWorkWords, uint32_t* baseMoveWork, void* pathWork);
extern void _initMovePathWork(uint8_t* baseMoveWork, ::gamecore::MovePathWork* pathOut, float reachRadius);
extern int32_t forceSetWayFinish(int param);
extern float CalcDistancePointAndLine(const float* point, const float* lineOrigin, const float* lineDir);
extern void CalcFootVec(float* outVec, const float* point, const float* refPoint, const float* dir);
// setLockPassageWork GAMECORE 0x401D9C70 — retyped to match binary: (int, uint16_t) → bool
extern bool setLockPassageWork(int param3, uint16_t value);
}

// link/bridges/aomcc_dispatch.h
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);

namespace manager {
struct LayoutClass;
}  // namespace manager
inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);
inline int32_t chkAttainExecColumn(int32_t pathWork, float* passagePoint, int32_t layoutClassAddr, int32_t charaClass);

extern float getValueInterp(float p1, float p2, float p3, float p4);

namespace gamecore {}

namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270
}
// `getPlayerObject` was fabricated; both call sites are GetLayoutClass per R_MIPS_26

namespace gamecore {
extern SCRDataCtrlWork* getSCRDataCtrlWork(void* scriptCtx);
}

#include "worm_node_ground_slide.h"

namespace gamecore {
inline void nico_calcWormGenealogicalNodeHeadBase(uint8_t* obj);
inline void nico_calcWormGenealogicalNodeTailBase(uint8_t* obj);
inline void nico_calcWormGenealogicalNodeNextBase(uint8_t* params);
}
inline void interpSplinePosition(uint8_t* outPos, uint8_t* workObj, uint8_t* fromPos, uint8_t* toPos, uint8_t* quatPtr,
                                 uint8_t* refVec, float angleScale, uint8_t* axisRef);

namespace gamecore {

// Forward declaration for normalizeRingBufferTailTangents
struct WormIKRing;
inline void normalizeRingBufferTailTangents(WormIKRing* obj);
}  // namespace gamecore
