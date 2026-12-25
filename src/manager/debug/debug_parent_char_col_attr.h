#include "../character/character_class_struct.h"
#include "../character/script_class_struct.h"
#include "../geometry/layout_class_struct.h"
extern void UpdateOutRangeLightGeo(::manager::LayoutClass* layoutClass, uint8_t* lightData, void* globalLight);

extern int32_t UnparentLayoutObj(int32_t obj, int32_t posOffsetWorld, int32_t posOffsetLocal);

// SubCallDeleteFuncNonISysObjTypeRes: ported in game_util.h (0x40288E70), jump table dispatch.
extern void SubCallDeleteFuncNonISysObjTypeRes(std::int32_t obj, std::int32_t type);  // 0x40288E70

// SetTRS_Onake_From_ObjectAnimation: ported in game_util.h (0x40237300), animation TRS setter.
//   Signature: void SetTRS_Onake_From_ObjectAnimation(int32_t animPtr, const float* trs);

// ==========================================
// Batch: Calc/Call/Cancel/Change/Check Functions
// ==========================================

#if 0   // relocated — kept disabled through the first build for verification, then removable
inline int CheckEllipticalSphereVolumeShape_relocated_(const float* mtx, const float* point,
                                             const float* ellipsoid, const float* sphere) {
    using namespace vu0;

    float invMtx[16];
    iosInverseMatrix(invMtx, mtx);

    float scaleX = ::vu0::ps2_div(1.0f, ellipsoid[0]);
    float scaleY = ::vu0::ps2_div(1.0f, ellipsoid[1]);
    float scaleZ = ::vu0::ps2_div(1.0f, ellipsoid[2]);

    vec4f vf8 = load(point);

    // 402b0678-684: Load inverse matrix rows
    vec4f vf14 = load(invMtx + 0);
    vec4f vf15 = load(invMtx + 4);
    vec4f vf16 = load(invMtx + 8);
    vec4f vf17 = load(invMtx + 12);

    // 402b0688-694: Transform point: vf10 = invMtx × vf8
    vec4f ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10 = vmaddbc_w(ACC, vf17, vf8);

    float tempVec[4];
    store(tempVec, vf10);

    vec4f vf5 = load(tempVec);
    vec4f vf6 = { scaleX, scaleY, scaleZ, 1.0f };
    vf5.x *= vf6.x;
    vf5.y *= vf6.y;
    vf5.z *= vf6.z;

    store(tempVec, vf5);

    vec4f vf7;
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    vf7.x = vf7.x + vf7.y;
    vf7.x = vf7.x + vf7.z;

    // 402b06c0-6cc: Extract magnitude squared to f1
    float magSq = vf7.x;

    if (magSq > 1.0f) {
        return 0;
    }

    float sphereRadiusSq = sphere[1] * sphere[1];
    if (sphereRadiusSq > magSq) {
        return 0;
    }

    float halfAngle = sphere[0] * 0.5f;
    float cosHalf = ::kernel::iosGetCosf(halfAngle);

    vf5 = load(tempVec);

    // 402b0704-710: Compute magnitude squared again for normalization
    // 402b0704: vmul.xyz vf7,vf5,vf5
    // 402b0708-710: Sum components
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    vf7.w = vf7.x + vf7.y + vf7.z;

    float invLen = ::vu0::vrsqrt(1.0f, vf7.w);
    vf5.x *= invLen;
    vf5.y *= invLen;
    vf5.z *= invLen;

    vec4f zAxis = load(::ZUnitVector);

    vec4f vf6;
    vf6.x = vf5.x * zAxis.x;
    vf6.y = vf5.y * zAxis.y;
    vf6.z = vf5.z * zAxis.z;

    float dot = vf6.x + vf6.y + vf6.z;

    if (cosHalf < dot) {
        return 1;
    }

    return 0;
}
#endif

// ClipCollisionVariableXZSurfaceCB (0x4029F3C0) and ClipCollisionVariableXZSurfaceNoBottomCheck
// (0x402A1C60), ClipCollisionVariableXZSurface (0x402A1A68).

// ============================================================================
// RETAIL-ONLY DEBUG FUNCTIONS
// ============================================================================

// Forward declarations for retail-only helper functions (no symbols)

bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);  // CheckLegalCollisionGP 0x402ACC60

inline int32_t GetCollisionDBAttributeAdr(const uint8_t*);
// Exact port of DebugGetParentCharColAttr (RETAIL MANAGER 0x40247458)
// UPGRADED: mods -- DebugGetParentCharColAttr is hookable
// Gets parent character collision attribute for debug display
// Returns 1 if valid attribute found, 0 otherwise
// Output written to *outAttr (8 bytes)
inline int DebugGetParentCharColAttr(void* outAttr, int32_t obj) {
    AOM_MOD_HOOK(DebugGetParentCharColAttr, outAttr, obj);
    // Check object type at +0x08
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;

    ::manager::CharacterClass* const charClassObj =
        (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
                   ->scriptCharacter20.character70
            : nullptr;

    // Initialize output to zero
    *reinterpret_cast<uint64_t*>(outAttr) = 0;

    if (charClassObj == nullptr) {
        return 0;
    }

    // Check parent flag at +0x124
    int parentFlag = charClassObj->layout.hasGeometryPointer;
    if (parentFlag == 0) {
        return 0;
    }

    // Get the 8-byte value at p_680
    uint64_t val = charClassObj->parentColAttr;
    *reinterpret_cast<uint64_t*>(outAttr) = val;

    // Load global MotRootDyn_XZFIT and compare with the value at p_428
    // lui v1,0x0000 / lw a0,0(v1) - relocation HI16/LO16 @ 0x402474a0/0x402474ac
    // resolves to sym_idx=2263 'MotRootDyn_XZFIT' (runtime-linked import)
    extern std::uint32_t MotRootDyn_XZFIT;  // sym_idx=2263, boot-linked import
    int globalVal = static_cast<int>(MotRootDyn_XZFIT);
    int val438 = charClassObj->motRootDyn;
    if (val438 != globalVal) {
        return 1;
    }

    // The parent record at n_AC0
    const int32_t struct_ac0 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&charClassObj->xzFitSecureParent));

    // Its owner word
    int val4c = charClassObj->xzFitSecureParent.linked;
    if (val4c == 0) {
        return 1;
    }

    if (!CheckLegalCollisionGP(
            ::kernel::ps2mem::ps2ptr<const ::manager::GeometryPointer>(static_cast<std::uint32_t>(struct_ac0)))) {
        return 1;
    }

    // Call get function and read 8 bytes from result (canonical: int32_t GetCollisionDBAttributeAdr(const uint8_t*))
    int32_t getResult =
        GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(struct_ac0)));
    uint64_t finalVal = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(getResult));
    *reinterpret_cast<uint64_t*>(outAttr) = finalVal;

    return 1;
}

inline int GetLayoutParentObj(uint8_t*);
// Exact port of DEBUG_disp_collision_name (RETAIL MANAGER 0x40201BC0)
// UPGRADED: mods -- DEBUG_disp_collision_name is hookable
// Displays collision name for debug visualization
// Returns adjusted Y position for next debug text line
inline float DEBUG_disp_collision_name(int32_t obj1, void* obj2, float x, float y, float yOffset) {
    AOM_MOD_HOOK(DEBUG_disp_collision_name, obj1, obj2, x, y, yOffset);
    // Stack buffer for DebugGetParentCharColAttr output
    uint64_t attrBuffer = 0;

    // Get parent char collision attribute
    int hasAttr = DebugGetParentCharColAttr(&attrBuffer, obj1);

    if (hasAttr == 1) {
        uint8_t* objData =
            reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj1))));

        // Get layout parent (GetLayoutParentObj @ 0x40278948, canonical: int(int))
        int parentObj = GetLayoutParentObj(objData);

        const char* nameStr = ::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::colNameNoneStr));  // "name" string constant
        if (parentObj != 0) {
            // Get another object reference
            ::manager::LayoutClass* objData2 =
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));
            // Load string pointer from +0x130
            nameStr = reinterpret_cast<const char*>(static_cast<uintptr_t>(  // retail 40201c48 lw a2,304(v0)
                objData2->name.addr));
        }

        // Adjust Y position by 1.2 * yOffset
        y += 1.2f * yOffset;
    }

    return y;
}

// Exact port of charrootdyn_getSlideCollisionJudgeCBArg (RETAIL MANAGER 0x40261D78)
// UPGRADED: mods -- charrootdyn_getSlideCollisionJudgeCBArg is hookable
inline void* charrootdyn_getSlideCollisionJudgeCBArg(void* out, int32_t obj, int flag) {
    AOM_MOD_HOOK(charrootdyn_getSlideCollisionJudgeCBArg, out, obj, flag);
    const uint32_t* const flags =
        &::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(obj))->motionFlags;
    bool first = flag != 0;
    if (((*flags >> 11) & 1u) == 0)
        first = false;
    reinterpret_cast<uint32_t*>(out)[0] = first;
    reinterpret_cast<uint32_t*>(out)[1] = (*flags >> 15) & 1u;
    return out;
}

int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

// Exact port of charrootdyn_resetRootForXZ (RETAIL MANAGER 0x4025E5A0)
// Name invented: not in the binary
// UPGRADED: mods -- charrootdyn_resetRootForXZ is hookable
inline void charrootdyn_resetRootForXZ(int32_t obj) {
    AOM_MOD_HOOK(charrootdyn_resetRootForXZ, obj);
    using namespace vu0;

    ::manager::CharacterClass* const ccObj =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    if (ccObj->layout.hasGeometryPointer != 0) {
        alignas(16) float newQuat[4];
        alignas(16) float axisY[4];
        alignas(16) float axisZ[4];
        alignas(16) float diffQuat[4];
        alignas(16) float geoPos[4];

        const float* const quatPtr = ::kernel::ps2mem::ps2ptr<float>(ccObj->layout.quatPtr.addr);
        store(axisY, quat_axis_y(load(quatPtr)));
        store(axisZ, quat_axis_z(load(quatPtr)));
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, ::YUnitVector, axisY, axisZ);

        const vec4f vf14 = quat_mul(load(quatPtr), load(diffQuat));
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(newQuat, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));

        const float* const posPtr = ::kernel::ps2mem::ps2ptr<float>(ccObj->layout.posPtr.addr);
        GetGeometryPointerPosition(geoPos, &ccObj->layout.geometryPointer);

        vec4f r0, r1, r2;
        quat_matrix_rows(load(newQuat), r0, r1, r2);
        vec4f vf24 = load(geoPos);
        vf24.w = VF00.w;
        vec4f vf25 = VF00;
        vf25.x = vsubbc_w(VF00, VF00).x;
        vec4f vf28 = vmulbc_xyz_x(vf24, vf25);
        vf28.w = 0.0f;
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        vec4i t0, t1, t2;
        std::memcpy(&t0, &r0, 16);
        std::memcpy(&t1, &r1, 16);
        std::memcpy(&t2, &r2, 16);
        const vec4i t4 = pextlw(t1, t0);
        const vec4i t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2);
        const vec4i t7 = pextuw(t3, t2);
        const vec4i i0 = pcpyld(t6, t4);
        const vec4i i1 = pcpyud(t4, t6);
        const vec4i i2 = pcpyld(t7, t5);
        vec4f inv0, inv1, inv2;
        std::memcpy(&inv0, &i0, 16);
        std::memcpy(&inv1, &i1, 16);
        std::memcpy(&inv2, &i2, 16);
        vec4f acc = vmulabc_x(inv0, vf28);
        acc = vmaddabc_y(acc, inv1, vf28);
        acc = vmaddabc_z(acc, inv2, vf28);
        vec4f inv3 = vmaddbc_w(acc, VF00, vf28);
        inv3.w = VF00.w;

        store(ccObj->motionInterpRootOfs, mat4_mul_vec4(inv0, inv1, inv2, inv3, load(posPtr)));
        SetLayoutClassRootQuaternion(cc, newQuat);
    }
    const int32_t parented = ccObj->layout.hasGeometryPointer;
    ccClass->rootDynKindReset = 1;
    if (parented != 0) {
        GetGeometryPointerPosition(ccObj->layout.geoDynamics->geometryPointPos, &ccObj->layout.geometryPointer);
        GetGeometryPointerQuaternion(&ccObj->parentGeometryQuat[0], &ccObj->layout.geometryPointer);
    }
}

inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);
// Exact port of charrootdyn_resetRootDynamicsWithLowerCollisionForXZ (RETAIL MANAGER 0x402653F0)
// UPGRADED: mods -- charrootdyn_resetRootDynamicsWithLowerCollisionForXZ is hookable
// Resets root dynamics with lower collision detection for XZ plane
inline void charrootdyn_resetRootDynamicsWithLowerCollisionForXZ(int32_t arg) {
    AOM_MOD_HOOK(charrootdyn_resetRootDynamicsWithLowerCollisionForXZ, arg);
    ::manager::CharacterClass* obj = GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(arg)));

    // Load position pointer from obj+0x134
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    void* posPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj->layout.posPtr.addr));

    // Get pointer at obj+0xe20
    void* arg1 = reinterpret_cast<void*>(&obj->collisionFinderCount);

    // Load position vec4 (VU0 load - needs namespace if not in using directive scope)
    vu0::vec4f pos = vu0::load(posPtr);

    // Adjust Y coordinate: pos.y -= 1.0f
    float* posArray = reinterpret_cast<float*>(&pos);
    posArray[1] -= 1.0f;

    // sp+0x00: ClipCollisionFinderCallBack's 80-byte hit record (retail 0x4026541c a0 = sp).
    static thread_local const std::uintptr_t s_resultBuffer = ::kernel::ps2mem::createPartition(0x50, 0x10);
    uint8_t* const resultBuffer = reinterpret_cast<uint8_t*>(s_resultBuffer);

    int32_t* collisionResult = ClipCollisionFinderCallBack(
        resultBuffer,                                                   // a0: output
        static_cast<const float*>(posPtr),                              // a1: raw position ptr
        reinterpret_cast<const int32_t*>(&pos),                         // a2: adjusted position
        reinterpret_cast<int32_t*>(arg1),                               // a3: collision arg1
        reinterpret_cast<void*>(&::charrootdyn_slideExceptionJudgeCB),  // t0: called as a host pointer
        0                                                               // t1: flag
    );

    // If collision found, update from result (jal @ 0x4026544c)
    if (collisionResult != nullptr) {
        ::manager::ParentLayoutObj(arg, reinterpret_cast<::manager::GeometryPointer*>(resultBuffer));
    }
    charrootdyn_resetRootForXZ(arg);
}

// External function declaration for cloth
