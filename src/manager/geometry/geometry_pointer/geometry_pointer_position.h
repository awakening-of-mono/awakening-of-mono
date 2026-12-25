inline void GetCollisionDBPositionWithNodeLocalPos(float* outPos, const int32_t* collResult, const float* localPos);

inline void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
inline void GetCollisionDBPositionWithNodeLocalPos(float* outPos, const int32_t* collResult, const float* localPos);
// Exact port of GetGeometryPointerPosition (RETAIL MANAGER 0x402B8F28)
// UPGRADED: mods -- GetGeometryPointerPosition is hookable
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerPosition, out, geo);
    using namespace vu0;
    // Cross-file leaves (all ported; declarations match canonical signatures).
    // GetMatrixFromQuatPos (0x402af648) exists; GetCollisionEdgePositionWithS (0x402a2a98) exists;
    // GetClothPosition (0x402b3310) exists; GetCollisionVariableXZSurfPosition (0x402a2c18) exists.

    const uint32_t type = static_cast<uint32_t>(geo->state);
    if (type >= 11u) {  // sltiu v0,v1,11; beq -> epilogue
        out[3] = 1.0f;
        return;
    }
    const ::manager::GeometryPointer* g = geo;

    switch (type) {
    case ::manager::kGeoPtrGlobal: {  // 0x402abcd0: inline copy
        std::memcpy(out, g->position, 16);
        break;
    }
    case ::manager::kGeoPtrObjectNode: {  // 0x402abeb0: OBJECT-NODE attach
        alignas(16) float qp[8];          // sp+0x80: quat @0, pos @+0x10
        GetMotionNodeQuaternionPosToolCoord(qp, qp + 4,
                                            g->object,        // a2 = parent obj
                                            g->parentNodeId,  // a3 = node id
                                            1);               // t0 = flags 1
        alignas(16) float M[16];                              // sp+0xa0
        GetMatrixFromQuatPos(M, qp);                          // jal 0x402af648
        store(out, mat4_mul_vec4(load(M), load(M + 4), load(M + 8), load(M + 12), load(g->localOffset)));
        break;
    }
    case ::manager::kGeoPtrCollisionNodeLocal: {  // 0x402abe78: node-local collision pos
        GetCollisionDBPositionWithNodeLocalPos(out, reinterpret_cast<const int32_t*>(g), g->position);
        break;
    }
    case ::manager::kGeoPtrCollisionSt:
    case ::manager::kGeoPtrCollisionZNormal: {  // 0x402abe90: ST-interpolated pos
        GetCollisionDBPositionWithST(out, reinterpret_cast<const int32_t*>(g), g->s, g->t);
        break;
    }
    case ::manager::kGeoPtrCollisionEdge: {  // 0x402abf38: edge pos (S, optionally inverted)
        float s = g->t;
        if (g->otherSide != 0) {
            s = ps2_fsub(1.0f, s);  // sub.s f12,f0(1.0),f12
        }
        GetCollisionEdgePositionWithS(out, reinterpret_cast<const int32_t*>(g), s);
        break;
    }
    case ::manager::kGeoPtrGlobalPointer: {  // 0x402abce0: VU0 quat→matrix, offset at geo+0x20
        vec4f r0, r1, r2;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->object))), r0, r1, r2);
        const vec4f r3 = vmove_w(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->parentNodeId))),
                                 VF00);  // vmove.w vf4,vf0
        store(out, mat4_mul_vec4(r0, r1, r2, r3, load(g->localOffset)));
        break;
    }
    case ::manager::kGeoPtrGlobalPosPointer: {  // 0x402abd98: VU0 quat→matrix, offset at geo+0x10
        vec4f r0, r1, r2;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->object))), r0, r1, r2);
        const vec4f r3 = vmove_w(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->parentNodeId))),
                                 VF00);  // vmove.w vf4,vf0
        store(out, mat4_mul_vec4(r0, r1, r2, r3, load(g->position)));
        break;
    }
    case ::manager::kGeoPtrNodePosGlobalRot: {  // 0x402abed8: motion-node attach (variant)
        alignas(16) float qp[8];                // sp+0xe0: quat @0, pos @+0x10
        GetMotionNodeQuaternionPosToolCoord(qp, qp + 4,
                                            g->object,        // a2 = parent obj
                                            g->parentNodeId,  // a3 = node id
                                            1);               // t0 = flags 1
        alignas(16) float M[16];                              // sp+0x100
        GetMatrixFromQuatPos(M, qp);                          // jal 0x402af648
        store(out, mat4_mul_vec4(load(M), load(M + 4), load(M + 8), load(M + 12), load(g->localOffset)));
        break;
    }
    case ::manager::kGeoPtrChainPos: {  // 0x402abe58: cloth chain node
        const int32_t obj = g->object;
        const int32_t chainIdx = g->parentNodeId;
        const float time = g->s;
        GetClothPosition(out, obj, chainIdx, 0, time);
        break;
    }
    case ::manager::kGeoPtrVariableXzSurf: {  // 0x402abf68: variable-XZ-surf position
        GetCollisionVariableXZSurfPosition(out, reinterpret_cast<const int32_t*>(g));
        break;
    }
    default:
        break;  // unreachable (type < 11 handled above)
    }

    // Unconditional epilogue (0x400fbf74-0x400fbf80): ALL arms fall through here.
    out[3] = 1.0f;
}

inline void GetCollisionDBPlaneNormalZQuaternion(float* out, const int32_t* collResult);

inline void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
inline void GetCollisionDBPlaneNormalZQuaternion(float* out, const int32_t* collResult);
// Exact port of GetGeometryPointerQuaternion (PREVIEW MANAGER 0x402ABFA0):
// UPGRADED: mods -- GetGeometryPointerQuaternion is hookable
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerQuaternion, out, geo);
    using namespace vu0;
    const uint32_t type = static_cast<uint32_t>(geo->state);
    if (type >= 11u)
        return;  // sltiu v0,v1,11; beq -> epilogue
    const ::manager::GeometryPointer* g = geo;
    // The Hamilton block (vf11 = first, vf12 = second) is quat_mul(second, first).
    switch (type) {
    case ::manager::kGeoPtrGlobal: {  // 0x402ac000: inline copy
        std::memcpy(out, g->quaternion, 16);
        break;
    }
    case ::manager::kGeoPtrObjectNode: {  // 0x402ac088: OBJECT-NODE attach
        alignas(16) float nodePos[4];
        alignas(16) float nodeQuat[4];
        GetMotionNodeQuaternionPosToolCoord(nodeQuat, nodePos,
                                            g->object,        // a2 = parent obj
                                            g->parentNodeId,  // a3 = node id
                                            1);               // t0 = flags 1
        // vf11 = toolQuat (s0), vf12 = *(geo+0x10) local -> out = qmul(local, tool).
        store(out, quat_mul(load(g->position), load(nodeQuat)));
        break;
    }
    case ::manager::kGeoPtrCollisionNodeLocal:
    case ::manager::kGeoPtrCollisionSt:
    case ::manager::kGeoPtrCollisionEdge: {  // 0x402ac0f8
        GetCollisionDBQuaternion(out, reinterpret_cast<const int32_t*>(g));
        break;
    }
    case ::manager::kGeoPtrCollisionZNormal: {  // 0x402ac070
        GetCollisionDBPlaneNormalZQuaternion(out, reinterpret_cast<const int32_t*>(g));
        break;
    }
    case ::manager::kGeoPtrGlobalPointer: {  // 0x402ac010: pointer-block quat
        std::memcpy(out, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(g->object)), 16);
        store(out, quat_mul(load(g->position), load(out)));
        break;
    }
    case ::manager::kGeoPtrGlobalPosPointer: {  // 0x402ac060
        std::memcpy(out, g->localOffset, 16);
        break;
    }
    case ::manager::kGeoPtrNodePosGlobalRot: {  // 0x402ac0e8
        std::memcpy(out, g->position, 16);
        break;
    }
    case ::manager::kGeoPtrChainPos: {  // 0x402abfe0: cloth chain node
        GetClothQuaternion(out,
                           g->object,        // a1 = obj
                           g->parentNodeId,  // a2 = chain idx
                           0,                // a3 = 0
                           g->s);            // f12 = time
        break;
    }
    case ::manager::kGeoPtrVariableXzSurf: {  // 0x402ac110
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 1.0f;  // sqc2 vf0
        alignas(16) float rot[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, static_cast<int16_t>(0x4000), ::YUnitVector);
        store(out, quat_mul(load(rot), load(out)));
        break;
    }
    default:
        break;
    }
}

inline void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
inline void GetCollisionDBPositionWithNodeLocalPos(float* outPos, const int32_t* collResult, const float* localPos);
inline void GetCollisionDBPlaneNormalZQuaternion(float* out, const int32_t* collResult);
// Exact port of GetGeometryPointerQuatPos (PREVIEW MANAGER 0x402AC178):
// UPGRADED: mods -- GetGeometryPointerQuatPos is hookable
inline void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerQuatPos, out, geo);
    using namespace vu0;
    float* const outQ = out;      // a0 + 0x00
    float* const outP = out + 4;  // a0 + 0x10
    // Cross-file leaves (all ported; block-scope decls match the canonical
    // signatures — resolved from the same TU's inline COMDATs).

    const uint32_t type = static_cast<uint32_t>(geo->state);
    if (type >= 11u) {  // sltiu v0,a1,11 ; beq -> default
        // jal 0x40006c28 (a0=&msg 0x40319360) — error print; host-equiv log.
        debugLog("GetGeometryPointerQuatPos: bad geometry-pointer type %u (geo=0x%08x)", type,
                 static_cast<uint32_t>(reinterpret_cast<uintptr_t>(geo)));
        return;
    }
    const ::manager::GeometryPointer* g = geo;

    // The Hamilton block (vf11 = first, vf12 = second) is quat_mul(second, first).
    switch (type) {
    case ::manager::kGeoPtrGlobal: {  // 0x402ac1f8: inline copy
        std::memcpy(outQ, g->quaternion, 16);
        std::memcpy(outP, g->position, 16);
        break;
    }
    case ::manager::kGeoPtrObjectNode: {  // 0x402ac3d8: OBJECT-NODE attach
        alignas(16) float qp[8];          // sp+0x80: quat @0, pos @+0x10
        GetMotionNodeQuaternionPosToolCoord(qp, qp + 4,
                                            g->object,        // a2 = parent obj
                                            g->parentNodeId,  // a3 = node id
                                            1);               // t0 = flags 1
        alignas(16) float M[16];                              // sp+0xa0
        GetMatrixFromQuatPos(M, qp);                          // jal 0x402af648
        store(outP, mat4_mul_vec4(load(M), load(M + 4), load(M + 8), load(M + 12), load(g->localOffset)));
        store(outQ, quat_mul(load(g->position), load(qp)));
        break;
    }
    case ::manager::kGeoPtrGlobalPointer: {  // 0x402ac210: pointer-block node
        vec4f r0, r1, r2;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->object))), r0, r1, r2);
        const vec4f r3 = vmove_w(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->parentNodeId))),
                                 VF00);  // vmove.w vf4,vf0
        store(outP, mat4_mul_vec4(r0, r1, r2, r3, load(g->localOffset)));
        std::memcpy(outQ, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(g->object)),
                    16);  // lw v1,0(s2) re-read @0x402ac2c0
        store(outQ, quat_mul(load(g->position), load(outQ)));
        break;
    }
    case ::manager::kGeoPtrGlobalPosPointer: {  // 0x402ac310: precomputed-quat node
        vec4f r0, r1, r2;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->object))), r0, r1, r2);
        const vec4f r3 = vmove_w(load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(g->parentNodeId))),
                                 VF00);  // vmove.w vf4,vf0
        store(outP, mat4_mul_vec4(r0, r1, r2, r3, load(g->position)));
        std::memcpy(outQ, g->localOffset, 16);  // lq v0,32(s2); sq 0(s3)
        break;
    }
    case ::manager::kGeoPtrCollisionNodeLocal: {  // 0x402ac478: node-local collision pos
        GetCollisionDBPositionWithNodeLocalPos(outP, reinterpret_cast<const int32_t*>(g), g->position);
        GetCollisionDBQuaternion(outQ, reinterpret_cast<const int32_t*>(g));  // 0x402ac500
        break;
    }
    case ::manager::kGeoPtrCollisionSt: {  // 0x402ac490: ST-interpolated pos
        GetCollisionDBPositionWithST(outP, reinterpret_cast<const int32_t*>(g), g->s, g->t);
        GetCollisionDBQuaternion(outQ, reinterpret_cast<const int32_t*>(g));  // 0x402ac500
        break;
    }
    case ::manager::kGeoPtrCollisionEdge: {  // 0x402ac4d8: edge pos (S, optionally inverted)
        float s = g->t;
        if (g->otherSide != 0) {
            s = ps2_fsub(1.0f, s);  // sub.s f12,f0(1.0),f12
        }
        GetCollisionEdgePositionWithS(outP, reinterpret_cast<const int32_t*>(g), s);
        GetCollisionDBQuaternion(outQ, reinterpret_cast<const int32_t*>(g));  // 0x402ac500
        break;
    }
    case ::manager::kGeoPtrCollisionZNormal: {  // 0x402ac4b0: ST pos + planeZ quat
        GetCollisionDBPositionWithST(outP, reinterpret_cast<const int32_t*>(g), g->s, g->t);
        GetCollisionDBPlaneNormalZQuaternion(outQ, reinterpret_cast<const int32_t*>(g));
        break;
    }
    case ::manager::kGeoPtrChainPos: {  // 0x402ac1c0: cloth chain node
        const int32_t obj = g->object;
        const int32_t chainIdx = g->parentNodeId;
        const float time = g->s;
        GetClothQuaternion(outQ, obj, chainIdx, 0, time);
        GetClothPosition(outP, obj, chainIdx, 0, time);
        break;
    }
    case ::manager::kGeoPtrNodePosGlobalRot:
    case ::manager::kGeoPtrVariableXzSurf: {  // 0x402ac510: generic delegate
        GetGeometryPointerPosition(outP, geo);
        GetGeometryPointerQuaternion(outQ, geo);
        break;
    }
    default:
        break;  // unreachable (type < 11 handled above)
    }
}

uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);

// KERNEL YUnitVector (the reloc names it; decoded 0x40033060 is the +0x10 import skew), placed by
// ps2mem::reserve with the KERNEL data image, so the pointer also fits the 4-byte cells it is stored in.
inline constexpr uint32_t kYUnitVectorPS2Addr = cell::kernel::YUnitVector;

inline float GetPlaneSlopeDegree(const float* p);
// Exact port of GetGeometryPointerSurfaceSlopeDegree (PREVIEW MANAGER 0x402AC700):
// UPGRADED: mods -- GetGeometryPointerSurfaceSlopeDegree is hookable
inline float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerSurfaceSlopeDegree, geo);
    // Its own copy of the 0x402AC758 body (table 0x401693E0), not a call to it.
    const int32_t type = geo->state;
    uint8_t* collGp = nullptr;
    if (static_cast<uint32_t>(type) < 9u && type >= 2 && type <= 5)
        collGp = reinterpret_cast<uint8_t*>(geo);
    const float* plane = ::kernel::ps2mem::ps2ptr<const float>(kYUnitVectorPS2Addr);
    if (collGp != nullptr)
        plane = reinterpret_cast<const float*>(GetCollisionDBPlane(collGp));
    return GetPlaneSlopeDegree(plane);
}

// Exact port of GetGeometryPointerSurfacePlane (RETAIL MANAGER 0x402B99F8)
// UPGRADED: mods -- GetGeometryPointerSurfacePlane is hookable
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerSurfacePlane, geo);
    const int32_t type = geo->state;

    // 0x400fc764-0x400fc788: unsigned range test + jump table, both arms
    // converging on the a0 value tested at 0x400fc790.
    uint8_t* collGp = reinterpret_cast<uint8_t*>(geo);
    if (static_cast<uint32_t>(type) >= 9u) {
        collGp = nullptr;  // 0x400fc76c, branch-likely TAKEN delay slot
    } else {
        switch (type) {
        case ::manager::kGeoPtrCollisionNodeLocal:
        case ::manager::kGeoPtrCollisionSt:
        case ::manager::kGeoPtrCollisionEdge:
        case ::manager::kGeoPtrCollisionZNormal:
            break;             // -> 0x402ac78c handler B, a0 stays = geo
        default:               // 0, 1, 6, 7, 8
            collGp = nullptr;  // -> 0x402ac788 handler A, then falls into B
            break;
        }
    }

    // 0x400fc790: if (a0 == 0) the jal is skipped and v0 keeps the value the
    // delay slot at 0x400fc794 put there -- &YUnitVector.
    if (collGp == nullptr)
        return ::kernel::ps2mem::ps2ptr<const float>(kYUnitVectorPS2Addr);

    return reinterpret_cast<const float*>(GetCollisionDBPlane(collGp));
}

// Exact port of ConvertGeometryPointerZNormalMode (PREVIEW MANAGER 0x402ac928)
// UPGRADED: mods -- ConvertGeometryPointerZNormalMode is hookable
inline void ConvertGeometryPointerZNormalMode(::manager::GeometryPointer* dst, const ::manager::GeometryPointer* src) {
    AOM_MOD_HOOK(ConvertGeometryPointerZNormalMode, dst, src);
    std::memcpy(dst, src, 64);

    const int32_t type = src->state;
    switch (type) {
    case ::manager::kGeoPtrCollisionNodeLocal:
    case ::manager::kGeoPtrCollisionSt:
        break;
    case ::manager::kGeoPtrCollisionEdge: {
        alignas(16) float stackBuf[12];
        GetGeometryPointerPosition(stackBuf, const_cast<::manager::GeometryPointer*>(src));
        GetGeometryPointerWithCollisionDBDataGlobalPoint(dst, reinterpret_cast<const int32_t*>(src), stackBuf);
        break;
    }
    case ::manager::kGeoPtrCollisionZNormal:
    case ::manager::kGeoPtrVariableXzSurf:
        return;
    default:
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                          static_cast<std::uint32_t>(cell::manager::errGeoptrNotCollisionTarget)),
                                      type);
        return;
    }
    dst->state = ::manager::kGeoPtrCollisionZNormal;
}

void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);

// Exact port of GetGeometryPointerSurfaceZTopYPlaneCoordQuaternion (PREVIEW MANAGER 0x402ACA50)
// UPGRADED: mods -- GetGeometryPointerSurfaceZTopYPlaneCoordQuaternion is hookable
inline void GetGeometryPointerSurfaceZTopYPlaneCoordQuaternion(float* out, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerSurfaceZTopYPlaneCoordQuaternion, out, geo);
    // 0x400FCA5C: type = *(int32_t*)(geo + 0x30)
    const int32_t type = geo->state;

    // 0x400FCA60..0x400FCA90: unsigned range test + the two-way table, both arms converging
    // on the a0 value tested at 0x400FCA98.
    uint8_t* collGp = nullptr;
    if (static_cast<uint32_t>(type) < 9u) {
        switch (type) {
        case ::manager::kGeoPtrCollisionNodeLocal:
        case ::manager::kGeoPtrCollisionSt:
        case ::manager::kGeoPtrCollisionEdge:
        case ::manager::kGeoPtrCollisionZNormal:
            collGp = reinterpret_cast<uint8_t*>(geo);  // table -> 0x402ACA88, `daddu a0,a1,zero`
            break;
        default:               // 0, 1, 6, 7, 8
            collGp = nullptr;  // table -> 0x402ACA90, `daddu a0,zero,zero`
            break;
        }
    }

    // 0x400FCA98: with a0 == 0 the jal is skipped and v0 keeps what the delay slot at
    // 0x400FCA9C put there -- &YUnitVector.
    const float* plane = ::kernel::ps2mem::ps2ptr<const float>(kYUnitVectorPS2Addr);
    if (collGp != nullptr)
        plane = reinterpret_cast<const float*>(GetCollisionDBPlane(collGp));

    // 0x400FCAB4 / 0x400FCAB8: a1 = plane, then the tail jump.
    GetPlaneZTopYPlaneCoordQuaternion(out, plane);
}
