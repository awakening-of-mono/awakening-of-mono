namespace manager {
void* initScriptCharObj(uint32_t, uint32_t*, uint32_t*, int, void*, uint32_t, uint32_t, uint32_t);  // 0x40283E50
void* initAliasLayoutObj(uint32_t, uint32_t*, uint32_t*, uint32_t, uint32_t, uint32_t, uint32_t);   // 0x40283B18
void isysAddGroupWithLinkParam(int32_t, int32_t, int, int32_t);  // isys_backend.h:170 (0x40018AD0)
inline int GetScriptPriorityGroup(int index);  // nico/exec_script.h (0x40280240): 0x40310800 + index*4

inline std::int32_t initScriptLayoutObj(uint8_t*, uint32_t*, uint32_t*, uint32_t, uint32_t, uint32_t, uint32_t);
void setLayoutClassInitParam(uint64_t* out, uint32_t p2, const uint32_t* def, const uint32_t* charDef);
// initAmbientLightObj (0x4027EDF0) — render/obj_resource_init.h.
inline int32_t initAmbientLightObj(int32_t pool, int32_t sd);
int8_t CheckLayoutObjChainExist(int32_t obj);
// InitLayoutObj (0x4026E3F0)
int InitLayoutObj(int32_t obj, int32_t params);
extern int32_t objectManagerResourceInfo;  // disp/layout group base (link_globals.cpp)

// DldSysUndefSymbol sentinel (link_globals.cpp).
}
namespace gamecore {
extern int DldSysUndefSymbol;
}
namespace manager {

uint32_t CalcLightLayoutObj =
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CalcLightLayoutObj);
}  // namespace manager

namespace manager {
inline int32_t initLayoutObj(int32_t word0, int32_t partition, int32_t defRefs, const uint32_t* layoutDef);
}  // namespace manager

#include "../../manager/animation/create_script_animation_obj.h"
#include <cstdint>
