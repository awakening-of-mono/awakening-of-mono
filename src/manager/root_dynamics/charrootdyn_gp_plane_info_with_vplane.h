#include "../character/character_class_struct.h"
void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const int32_t* collResult,
                                                      const float* targetPoint);

inline float GetPlaneSlopeDegree(const float*);
inline float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
// Exact port of charrootdyn_getGPPlaneInfoWithVPlane (RETAIL MANAGER 0x40261818)
// UPGRADED: mods -- charrootdyn_getGPPlaneInfoWithVPlane is hookable
inline void charrootdyn_getGPPlaneInfoWithVPlane(::manager::CharacterClass* obj, ::manager::GeometryPointer* geo,
                                                 void* plane) {
    AOM_MOD_HOOK(charrootdyn_getGPPlaneInfoWithVPlane, obj, geo, plane);
    using namespace vu0;
    uint8_t* planeB = reinterpret_cast<uint8_t*>(plane);

    // Block-scope helper declarations matching this routine's pointer typing.
    extern void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
    void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);

    // Stack buffers
    alignas(16) uint8_t planeInfoBuffer[16];
    alignas(16) uint8_t rotMatBuffer[16];
    alignas(16) uint8_t quatBuffer[16];

    // Get plane info
    GetGeometryPointerSurfaceAttribute(reinterpret_cast<uint64_t*>(planeInfoBuffer), geo);

    // Load 8-byte result
    uint64_t planeInfo = *reinterpret_cast<uint64_t*>(planeInfoBuffer);

    // Store to obj+0x698 and obj+0x690
    obj->lastParentColAttr = planeInfo;
    obj->parentColAttr = planeInfo;

    // Calculate float value from plane
    float val1 = GetPlaneSlopeDegree(reinterpret_cast<const float*>(planeB));

    // Store to obj+0x6b4
    obj->parentPlaneSlopeDegree = val1;

    // Load vec4 from plane and store to obj+0x6a0
    vec4f planeVec = load(planeB);
    store(obj->parentPlane, planeVec);

    // Get plane vector (2-arg faithful form: out quat, plane)
    GetPlaneZTopYPlaneCoordQuaternion(reinterpret_cast<float*>(rotMatBuffer), reinterpret_cast<const float*>(planeB));

    // Load quaternion from obj+0x13c
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj->layout.quatPtr.addr));
    vec4f quat = load(quatPtr);

    // VU0: Convert quaternion to rotation matrix (quat to matrix)
    // This is the standard quaternion to matrix conversion
    vec4f vf5 = vmul(quat, quat);  // q * q (component-wise)
    vec4f vf6 = vmr32(quat);       // rotate components
    vec4f vf7 = vmul(vf6, quat);   // rotated * q
    vf6 = vmr32(vf6);              // rotate again
    vec4f vf8 = vmul(vf6, quat);   // rotated * q

    // Build the rotated Z-axis, PER-LANE. Disasm-confirmed byte-identical to the fixed
    // getGPPlaneInfoByCollisionDBData builder (0x400aef4c-0x400aef68). vf0 = {0,0,0,1};
    // vsub.w clears ONLY lane w (not the whole vector). Whole-vector form stored {1,1,1,1}.
    vf6.z = VF00.z - vf5.x;   // vsubbc.z.x vf6,vf0,vf5
    vf6.z = vf6.z - vf5.y;    // vsubbc.z.y vf6,vf6,vf5
    vf6.y = vf7.y + vf7.w;    // vaddbc.y.w vf6,vf7,vf7
    vf6.x = vf8.x - vf8.y;    // vsubbc.x.y vf6,vf8,vf8
    vf6.w = VF00.w - VF00.w;  // vsub.w vf6,vf0,vf0  (= 0)
    vf5.w = VF00.w + VF00.w;  // vadd.w vf5,vf0,vf0  (= 2)
    vf6.x = vf6.x * vf5.w;    // vmulbc.xyz.w vf6,vf6,vf5
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.z = vf6.z + VF00.w;  // vaddbc.z.w vf6,vf6,vf0  (+1 diagonal)

    // Store result quaternion (2(xz-wy), 2(yz+wx), 1-2x^2-2y^2, 0) to stack
    store(quatBuffer, vf6);

    // Calculate angle/distance
    float val2 = GetTurnYAngleFromGlobalDir(reinterpret_cast<const float*>(rotMatBuffer),
                                            reinterpret_cast<const float*>(quatBuffer));

    // Store to obj+0x6bc
    obj->parentPlaneTurnYAngle = val2;
}

// Exact port of charrootdyn_checkHangableEdgeWall (RETAIL MANAGER 0x402618D8)
// UPGRADED: mods -- charrootdyn_checkHangableEdgeWall is hookable
inline int charrootdyn_checkHangableEdgeWall(void* obj) {
    AOM_MOD_HOOK(charrootdyn_checkHangableEdgeWall, obj);
    const std::uint64_t attr = *::kernel::ps2mem::ps2ptr<std::uint64_t>(
        static_cast<std::uint32_t>(::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(obj))));
    if ((attr & ::manager::kCollisionAttrActionMask) == ::manager::kCollisionActEdgeNoHang)
        return 0;
    return (attr & (0xFE00ULL << 38)) != (0x9E00ULL << 38) ? 1 : 0;
}

bool ExchangeGeometryPointerCollisionEdgeOtherSideInfo(::manager::GeometryPointer* outInfo,
                                                       const ::manager::GeometryPointer* srcInfo);

void motrootdyn_setupedgepoint(uint8_t* charClass);

// Exact port of charrootdyn_exchangeEdgePointOtherSideSurface (RETAIL MANAGER 0x40264BB0)
// UPGRADED: mods -- charrootdyn_exchangeEdgePointOtherSideSurface is hookable
inline void charrootdyn_exchangeEdgePointOtherSideSurface(int32_t obj) {
    AOM_MOD_HOOK(charrootdyn_exchangeEdgePointOtherSideSurface, obj);
    const uintptr_t ccBase = reinterpret_cast<uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::CharacterClass* const ccBaseObj = reinterpret_cast<::manager::CharacterClass*>(ccBase);

    // Check conditions
    bool doExchange = false;

    int parentFlag = ccBaseObj->layout.hasGeometryPointer;

    if (parentFlag != 0) {
        int val = ccBaseObj->layout.geometryPointer.state;

        // If val == 4, set doExchange = 1
        if (val == 4) {
            doExchange = true;
        }
    }

    if (doExchange) {
        ::manager::GeometryPointer* layoutObj = &ccBaseObj->layout.geometryPointer;

        ExchangeGeometryPointerCollisionEdgeOtherSideInfo(layoutObj, layoutObj);

        motrootdyn_setupedgepoint(reinterpret_cast<uint8_t*>(ccBase));
    }
}
