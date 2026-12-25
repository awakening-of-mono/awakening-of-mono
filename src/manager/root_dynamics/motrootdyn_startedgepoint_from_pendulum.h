#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
inline int setEdgePointRootQuaternion(uint8_t* charClass, uint8_t* plane);
bool charrootdyn_isParentToEdge(const ::manager::CharacterClass* layoutClass);  // 0x4025EEB0

// Exact port of charrootdyn_debugDispParentGeometryStatus (PREVIEW MANAGER 0x402604e0):
// UPGRADED: mods -- charrootdyn_debugDispParentGeometryStatus is hookable
inline void charrootdyn_debugDispParentGeometryStatus(const ::manager::LayoutClass* layoutClass) {
    AOM_MOD_HOOK(charrootdyn_debugDispParentGeometryStatus, layoutClass);
    uint8_t* geom = const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(&layoutClass->geometryPointer));
    ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(geom));
    alignas(16) float outPoint[4];  // sp+0
    int32_t param;
    std::memcpy(&param, &layoutClass->prevPosPtr, 4);
    GetCollisionDBLastPointOnCurrentPlane(outPoint, geom,
                                          ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(param)));
}

// Exact port of motrootdyn_startedgepoint_from_pendulum_with_edge (RETAIL MANAGER 0x402688A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402631D8 -- class offsets; setEdgePointRootQuaternion takes a1 = 0
// UPGRADED: mods -- motrootdyn_startedgepoint_from_pendulum_with_edge is hookable
inline void motrootdyn_startedgepoint_from_pendulum_with_edge(int32_t obj_id, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startedgepoint_from_pendulum_with_edge, obj_id, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    ::manager::GeometryPointer* geoPtr =
        reinterpret_cast<::manager::GeometryPointer*>(&charClassObj->layout.geometryPointer);  // +192: geometry base
    uint8_t* s3_quat = ::kernel::ps2mem::ps2ptr<uint8_t>(                                      // 400b3210 lw s3,316(s1)
        charClassObj->layout.quatPtr.addr);                                                    // quaternion ptr

    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, &charClassObj->parentLocalOffset[0]);

    const bool v0_result = charrootdyn_isParentToEdge(charClassObj);  // 400b3214

    if (!v0_result) {
        // Alternative path: call ForceUnparentLayoutObj and return (0x40263298-0x402632b0)
        ForceUnparentLayoutObj(obj_id);
        return;
    }

    // Main path: process edge collision (0x40263224-0x40263290)

    // Check flag at charClass+0xb7a (0x40263224-0x40263228)
    int8_t edge_flag = charClassObj->pendulumInFrontOfEdge;
    if (edge_flag != 0) {
        // Copy geometry (jal 0x002acc88 at 0x40263234)
        ExchangeGeometryPointerCollisionEdgeOtherSideInfo(geoPtr, geoPtr);

        // Update matrix from quaternion (jal 0x0026f968 at 0x40263240)
        SetLayoutClassRootQuaternion(charClass, reinterpret_cast<const float*>(s3_quat));
    }

    // Get geometry result (jal 0x002ac758 at 0x40263248)
    const float* result_geom = ::manager::GetGeometryPointerSurfacePlane(geoPtr);

    // Update quaternion (jal 0x0025ce68 at 0x40263258)
    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(s3_quat), result_geom,
                                             reinterpret_cast<const float*>(s3_quat));

    // Update character state (jal 0x00262ad0 at 0x40263260)
    (void)setEdgePointRootQuaternion(charClass, nullptr);

    // Finalize: call charrootdyn_getLocalOffsetFromParentGP (tail call at 0x4026328c)
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* pos_ptr =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charClassObj->layout.posPtr.addr));  // position ptr
    charrootdyn_getLocalOffsetFromParentGP(
        &charClassObj->motionInterpRootOfs[0], reinterpret_cast<const float*>(s3_quat),
        reinterpret_cast<const float*>(pos_ptr), reinterpret_cast<const float*>(geoPtr));
}
