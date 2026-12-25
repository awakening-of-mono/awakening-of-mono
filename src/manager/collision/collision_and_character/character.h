#include "../../geometry/layout_class_struct.h"
#include <cstdint>
void GetPlaneTopDir(float* outVec, const float* inputVec);

// GetCollisionEdgePointerVertexPoint3 — extracts 3 vertex points from edge collision pointer
void GetCollisionEdgePointerVertexPoint3(uint32_t* outPts, uint32_t* edgePtr);

void GetMotionNodeGeoToolCoord(float* outQuat, float* outPos, float* outOptional, int32_t nameOrId, int nodeIdx,
                               int flags);

//   UNRECOVERABLE: the C position of the f12 argument — PS2 EABI draws GPR and FP argument
//   registers from independent pools and BOTH are non-empty here (a0..t0 and f12), so
//   f12-leading and f12-trailing compile to byte-identical PS2 code.  CHOICE: the TRAILING
//   slot, i.e. whatever the body that actually exists already uses; the tie-breaker is that
//   every call site must agree with one spelling and only one of the two candidates has a body.
//   The other candidate, an f12-leading bodyless capture with no definition in src/, was removed
//   2026-09-11; its text is in git.
namespace dynclose_re_xz_adapters_detail {
inline std::uint32_t checkStateAndCopyVector(std::uint8_t* hitBuf, std::uint8_t* keepBuf, const float* endPos,
                                             const std::uint8_t* bestVec, const std::uint8_t* entry, float limit);
}  // namespace dynclose_re_xz_adapters_detail

void GetQuaternionFromDir(float* outQuat, const float* fromDir, const float* toDir, int useAcos);

std::int32_t CreateScriptSpriteObj(uint64_t partition, int32_t extraDataSize, uint64_t createParam);

int32_t charrootdyn_slidecollisionCB(uint8_t* outBuf, const uint8_t* startPos, const uint8_t* endPos,
                                     const float* offset, uint8_t* collParams, uint8_t* collFinder, void* callback,
                                     int32_t callbackParam, float radius, float slideThreshold);

// GetLightClass — gets light class pointer from object handle
::manager::LayoutClass* GetLightClass(uint8_t* obj);

void GAMEUTIL_act_pitch_rot(float* out, const float* basis, int flag, float x, float y, float z);

int32_t CheckClothChainDetect(float radius, int32_t outGeo, int32_t clothObj, int32_t testPos);  // 0x402B2968

// GetPlaneSlopeDegree — gets slope degree from plane vector.  a0 is a float plane
// normal; the body reads only plane[1] (`lwc1 f12,4(a0)` at relocated2 0x400FE3DC).
float GetPlaneSlopeDegree(const float* plane);

int GetTwoWayLinkNext(int linkNode);

int GetTwoWayLinkData(int linkNode);  // 0x402C1440

int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h

void GetPlaneFittingVector(float* out, const float* surfacePtr, const float* vec);

// testCollisionIntersection — tests segment for collision intersection
int32_t testCollisionIntersection(uint32_t param1, uint32_t param2, uint8_t* param3, uint8_t* param4, int32_t param5,
                                  float* posStart, float* posEnd, int32_t* collDB);

extern SubLinkClass* GetSubLinkClass(int objPtr);

// PREVIEW offsets, used only by the uncalled preview copies in view_interval_clip.h and
// charrootdyn_col_find_status.h.
namespace CharRootDyn {
constexpr int EDGE_UPPER_FLAG = 0x020;
constexpr int LIMIT_ANGLE = 0x3f0;
constexpr int LIMIT_MODE_FLAG = 0x51a;
constexpr int PARAM_FLOAT = 0xb80;
}  // namespace CharRootDyn

// --- Concept body fragments (bodies land here, inside namespace manager) ---
#include "../view_interval_clip.h"
#include "../../character/character_class_motion_accessors.h"
#include "../collision_resource_attribute.h"
#include "../../character/chara_ctrl_outside_script_ctrl_status.h"

void AddCharacterClassOptionNodeSubGeometry(void* outQuat, void* outDelta, ::manager::CharacterClass* cc,
                                            int nodeRefPtr, int idx);
