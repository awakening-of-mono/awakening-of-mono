inline int32_t GetOptionNodePhysicalNodeId(int32_t skelPtr, int32_t motionResPtr,
                                           int32_t nodeParam);  // 0x402473A0

// Exact port of GetMotionMatrixOfChildsFromTarget (PREVIEW MANAGER 0x40238FE8)
// UPGRADED: mods -- GetMotionMatrixOfChildsFromTarget is hookable
// rootPos (t0) is never read: 0x4023903C overwrites it before any use.
inline void GetMotionMatrixOfChildsFromTarget(float* outMatrices, float* outQuats, int32_t skelInfo,
                                              const float* quatArray, const float* rootPos, const float* globalScale,
                                              uint32_t targetNode) {
    AOM_MOD_HOOK(GetMotionMatrixOfChildsFromTarget, outMatrices, outQuats, skelInfo, quatArray, rootPos, globalScale,
                 targetNode);
    if (static_cast<int32_t>(targetNode) > 0 && (targetNode & ::manager::kMotionOptionNode) != 0)
        return;
    namespace lane = ::vu0::detail_vu0;
    const ::manager::SkeletonNode* const skelTable = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(skelInfo))->nodes);
    const float* targetMat = outMatrices + targetNode * 16;
    const float* targetQuat = outQuats + targetNode * 4;
    const ::vu0::vec4f vf0 = ::vu0::VF00;

    int32_t childIdx = skelTable[static_cast<int32_t>(targetNode)].firstChild;
    while (childIdx != -1) {
        const ::manager::SkeletonNode* const childBase = &skelTable[childIdx];
        const float* childQuat = quatArray + childIdx * 4;

        ::vu0::vec4f vf4;
        {
            const ::vu0::vec4f vf5 = ::vu0::load(childBase->localOffset);
            const ::vu0::vec4f vf6 = ::vu0::load(globalScale);
            vf4 = {lane::vuMul(vf5.x, vf6.x), lane::vuMul(vf5.y, vf6.y), lane::vuMul(vf5.z, vf6.z), vf0.w};
        }

        ::vu0::vec4f vf14, vf15, vf16;
        ::vu0::quat_matrix_rows(::vu0::load(childQuat), vf14, vf15, vf16);  // 0x4023906c..90c8

        {
            const ::vu0::vec4f targetRow0 = ::vu0::load(targetMat + 0);
            const ::vu0::vec4f targetRow1 = ::vu0::load(targetMat + 4);
            const ::vu0::vec4f targetRow2 = ::vu0::load(targetMat + 8);
            const ::vu0::vec4f targetRow3 = ::vu0::load(targetMat + 12);
            const ::vu0::vec4f local[4] = {vf14, vf15, vf16, vf4};
            float* outMat = outMatrices + childIdx * 16;
            for (int i = 0; i < 4; i++) {
                ::vu0::vec4f r = ::vu0::vmulabc_x(targetRow0, local[i]);
                r = ::vu0::vmaddabc_y(r, targetRow1, local[i]);
                r = ::vu0::vmaddabc_z(r, targetRow2, local[i]);
                r = ::vu0::vmaddbc_w(r, targetRow3, local[i]);
                ::vu0::store(outMat + i * 4, r);
            }
        }

        {
            const ::vu0::vec4f vf11 = ::vu0::load(targetQuat);
            const ::vu0::vec4f vf12 = ::vu0::load(childQuat);
            ::vu0::store(outQuats + childIdx * 4, ::vu0::quat_mul(vf12, vf11));  // 0x4023916c..9190
        }

        childIdx = childBase->nextSibling;
    }
}

extern "C" int32_t decodeAnimKeyframeQuat(float* out, int32_t type, void* motionData, int32_t frameIdx);

// Exact port of GetMotionGazeDirInfoIntFrame (RETAIL MANAGER 0x4023D660)
// UPGRADED: mods -- GetMotionGazeDirInfoIntFrame is hookable
inline int32_t GetMotionGazeDirInfoIntFrame(float* out, const ::manager::AnimObjResource* res, int32_t frame) {
    AOM_MOD_HOOK(GetMotionGazeDirInfoIntFrame, out, res, frame);
    if (res->version < 9)
        return 0;
    const uint32_t gazeData = res->gazeDirData;
    if (gazeData == 0)
        return 0;
    decodeAnimKeyframeQuat(out, static_cast<int32_t>(res->gazeDirType), ::kernel::ps2mem::ps2ptr<void>(gazeData),
                           frame);
    return 1;
}

// Exact port of GetBlendedMotion (PREVIEW MANAGER 0x402396C0):
// UPGRADED: mods -- GetBlendedMotion is hookable
inline void GetBlendedMotion(float factor, float* out, const float* motionA, const float* motionB, int count) {
    AOM_MOD_HOOK(GetBlendedMotion, factor, out, motionA, motionB, count);
    using namespace vu0;
    float mt = 1.0f - factor;
    for (int i = 0; i < count; i++) {
        vec4f a = load(&motionA[i * 4]);
        vec4f b = load(&motionB[i * 4]);
        // Check dot4 sign — negate b for shortest path if negative
        float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        if (d < 0.0f) {
            b = {-b.x, -b.y, -b.z, -b.w};
        }
        // nlerp: result = a * factor + b * (1 - factor)
        vec4f result = {a.x * factor + b.x * mt, a.y * factor + b.y * mt, a.z * factor + b.z * mt,
                        a.w * factor + b.w * mt};
        store(&out[i * 4], result);
    }
}

// Exact port of CopyMultiQuaternionFromMotionRotElem (PREVIEW MANAGER 0x40239F50)
void CopyMultiQuaternionFromMotionRotElem(float* dst, const float* src, int32_t count);

// Body: animation/anim_quat_decoders.h, later in the TU.
extern "C" void decodeAnimPosQuatEvent(float* out, void* descriptor, int count, float curTime, float prevTime);

// Exact port of GetMotionOptionNodeBooleanInfoFloatFrameDirectResource (PREVIEW MANAGER 0x4023a1d8):
// UPGRADED: mods -- GetMotionOptionNodeBooleanInfoFloatFrameDirectResource is hookable
inline void GetMotionOptionNodeBooleanInfoFloatFrameDirectResource(uint8_t* dst, const ::manager::AnimObjResource* res,
                                                                   int nodeIdx, float frameA, float frameB) {
    AOM_MOD_HOOK(GetMotionOptionNodeBooleanInfoFloatFrameDirectResource, dst, res, nodeIdx, frameA, frameB);
    uint8_t stackBuf[64];  // addiu sp,sp,-64

    // lw v0,28(a1): a PS2 32-bit pointer slot. Load FOUR bytes and zero-extend — the previous
    // `*(uint8_t**)(motionRes + 0x1c)` read EIGHT bytes on x64, folding *(motionRes+0x20) into
    // the high half and yielding a garbage pointer.
    const int32_t optionData = static_cast<int32_t>(res->optionNodeData);
    // addu a1,v0,v1 with v1 = sll a2,4
    uint8_t* nodeData =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(optionData))) + (nodeIdx << 4);

    // lh a2,4(a1), widened into the callee's int32 a2 (see cvt.s.w note above).
    const int32_t nodeCount = res->frameCount;

    // jal 0x00230848 — a0=scratch, a1=nodeData, a2=nodeCount, f12=frameA, f13=frameB.
    decodeAnimPosQuatEvent(reinterpret_cast<float*>(stackBuf), nodeData, nodeCount, frameA, frameB);

    // lb sp[0x20..0x22] -> sb dst[0..2]
    dst[0] = stackBuf[0x20];
    dst[1] = stackBuf[0x21];
    dst[2] = stackBuf[0x22];
}

// Exact port of get_temp_parameter_motion_ik_base (RETAIL MANAGER 0x4023E340)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023A228 -- the six angles are scaled by 0x3C8EFA35 (preview *PI then /180)
// UPGRADED: mods -- get_temp_parameter_motion_ik_base is hookable
inline void get_temp_parameter_motion_ik_base(uint8_t* out, ::manager::MotionIkBase* motionResPtr) {
    AOM_MOD_HOOK(get_temp_parameter_motion_ik_base, out, motionResPtr);
    using namespace vu0;

    const ::manager::MotIkCtrlWork* const motionRes =
        ::kernel::ps2mem::ps2ptr<const ::manager::MotIkCtrlWork>(motionResPtr->rec);  // 4008a240 lw a3,0(a1)
    uint8_t* ikData = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(motionRes->typeParameterRef));
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ikData));
    const uint32_t flags = *ps2ptr<uint32_t>(ref);
    const uint32_t offset = flags & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t resource = offset != 0 ? *ps2ptr<uint32_t>(ref - offset) : 0u;
    uint32_t segment = 0;
    if (resource != 0 && resource != static_cast<uint32_t>(DldSysUndefSymbol))
        segment = ps2ptr<::kernel::SheetHeader>(resource)->dataAdrs +
                  ((flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ps2ptr<::kernel::SheetHeader>(resource)->type->recordSize;
    // 0x4008a2a4 lw v0,16(s1) and the +0x18..+0x74 reads go through a zero segment unguarded: page 0.
    const ::manager::MotionIkTypeParameterSegment* const segmentPtr =
        ps2ptr<const ::manager::MotionIkTypeParameterSegment>(segment);

    int nodeIdx = motionRes->nodeIndex;

    // Check if segment has custom quaternion data at offset 0x10
    if (segmentPtr->directQuat == 0) {
        // No custom data - compute quaternion from motion resource data
        uint8_t* nodeQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(motionRes->localQuats));
        uint8_t* quatData1 = nodeQuat + (nodeIdx << 4);  // nodeIdx * 16

        // 0x4008a2c0 vsubw.x vf5,vf0,vf0w; vmulx.xyz vf11,vf11,vf5x: the conjugate.
        vec4f vf11 = load(quatData1);
        vf11.x = -vf11.x;
        vf11.y = -vf11.y;
        vf11.z = -vf11.z;

        // First quaternion multiply
        uint8_t* quatData2 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(motionRes->quats));
        quatData2 = quatData2 + (nodeIdx << 4);
        vec4f vf12 = load(quatData2);
        vec4f vf13 = quat_mul(vf11, vf12);
        store(out + 0x00, vf13);

        // 0x4008a308 lw a0,16(a3); lw v0,8(a0): the matrix table is one level below motionRes+0x10.
        const ::manager::SkeletonNode* const skelNodes = reinterpret_cast<const ::manager::SkeletonNode*>(
            static_cast<uintptr_t>(::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(motionRes->skeleton)->nodes));
        vf11 = load(out + 0x00);
        vf12 = load(skelNodes[nodeIdx].baseQuat);
        // 0x4008a33c vopmula ACC,vf12,vf11: the cross term is vf12 x vf11.
        vf13 = quat_mul(vf12, vf11);
        store(out + 0x00, vf13);
    } else {
        // Use direct quaternion from segment data
        uint8_t* nodeQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(motionRes->quats));
        uint8_t* quatData = nodeQuat + (nodeIdx << 4);
        vec4f q = load(quatData);
        store(out + 0x00, q);
    }

    // Copy position data
    uint8_t* transformData = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(motionRes->matrices));
    transformData = transformData + (nodeIdx << 6);  // nodeIdx * 64
    vec4f pos = load(transformData + 0x30);
    store(out + 0x10, pos);

    // Copy 3 orientation vectors and normalize each
    float* outOffset = (float*)(out + 0x20);
    float* outDirZ = (float*)(out + 0x30);
    float* outDirY = (float*)(out + 0x40);

    outOffset[0] = segmentPtr->offsetPos[0];
    outOffset[1] = segmentPtr->offsetPos[1];
    outOffset[2] = segmentPtr->offsetPos[2];
    outOffset[3] = 1.0f;  // 0x3f80

    outDirZ[0] = segmentPtr->axisDirZ[0];
    outDirZ[1] = segmentPtr->axisDirZ[1];
    outDirZ[2] = segmentPtr->axisDirZ[2];
    *(uint32_t*)(outDirZ + 3) = 0;

    outDirY[0] = segmentPtr->axisDirY[0];
    outDirY[1] = segmentPtr->axisDirY[1];
    outDirY[2] = segmentPtr->axisDirY[2];
    *(uint32_t*)(outDirY + 3) = 0;

    // Normalize all three vectors
    GAMEUTIL_convert_from_lw_to_game_coord(outOffset);
    GAMEUTIL_convert_from_lw_to_game_coord(outDirZ);
    GAMEUTIL_convert_from_lw_to_game_coord(outDirY);

    // Copy 6 angle parameters, degrees to radians
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35 (4023e510)
    float* angles = (float*)(out + 0x50);
    for (int k = 0; k < 6; ++k)
        angles[k] = ps2_fmul(segmentPtr->limitDegrees[k], kDegToRad);  // 4023e520..60 mul.s
}

// Exact port of constructor_motion_ik_base (PREVIEW MANAGER 0x4023a4b0):
// UPGRADED: mods -- constructor_motion_ik_base is hookable
inline void constructor_motion_ik_base(::manager::MotionIkBase* ikBase) {
    AOM_MOD_HOOK(constructor_motion_ik_base, ikBase);
    ikBase->rec = 0;
}

// Exact port of clearAnimStateWords (PREVIEW MANAGER 0x4023B360), image 0x4008b360, four instructions, unnamed FUN_4023b360:
// Name invented: not in the binary
// UPGRADED: mods -- clearAnimStateWords is hookable
inline void clearAnimStateWords(::manager::MotionIkInterest* ik) {
    AOM_MOD_HOOK(clearAnimStateWords, ik);
    ik->doneFlags[0] = 0;
    ik->doneFlags[2] = 0;
    ik->doneFlags[1] = 0;
}

// Exact port of init_motion_ik_base (PREVIEW MANAGER 0x4023A4B8):
// UPGRADED: mods -- init_motion_ik_base is hookable
inline void init_motion_ik_base(::manager::MotionIkBase* motionIkBase) {
    AOM_MOD_HOOK(init_motion_ik_base, motionIkBase);
    motionIkBase->rec = 0;
}

// Exact port of doit_motion_ik_base (PREVIEW MANAGER 0x4023A4C0):
// UPGRADED: mods -- doit_motion_ik_base is hookable
inline void doit_motion_ik_base(::manager::MotionIkBase* ikBase, int state) {
    AOM_MOD_HOOK(doit_motion_ik_base, ikBase, state);
    ikBase->rec = static_cast<std::uint32_t>(state);
}

inline void convert_from_rotXYZ_to_quater_motion_ik_base(float* quatOut, const float* rotXYZ,
                                                         ::manager::MotionIkBase* nodeRef);
// Exact port of update_node_by_rotXYZ_motion_ik_base (PREVIEW MANAGER 0x4023A650):
// UPGRADED: mods -- update_node_by_rotXYZ_motion_ik_base is hookable
inline void update_node_by_rotXYZ_motion_ik_base(::manager::MotionIkBase* nodeRef, const float* rotXYZ) {
    AOM_MOD_HOOK(update_node_by_rotXYZ_motion_ik_base, nodeRef, rotXYZ);
    using namespace vu0;

    extern int32_t DldSysUndefSymbol;

    float localQuat[4];
    convert_from_rotXYZ_to_quater_motion_ik_base(localQuat, rotXYZ, nodeRef);

    const ::manager::MotIkCtrlWork* const node =
        ::kernel::ps2mem::ps2ptr<const ::manager::MotIkCtrlWork>(nodeRef->rec);  // 4008a66c lw s0,0(s0)
    const uint32_t nodeIndex = static_cast<uint32_t>(node->nodeIndex);
    const uint8_t* motionData =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(node->typeParameterRef);  // 4008a67c lw v1,24(s0)
    const uint32_t header = *reinterpret_cast<const uint32_t*>(motionData);
    const uint32_t offset = header & ::kernel::ps2mem::kBackRefOffsetMask;

    // The resolved handle stays a RAW WORD: both tests below are on it (4008a6a4 beq a0,zero,
    // 4008a6b0 beq a0,v1 against *(0x40032F94)), and ps2ptr maps a PS2 0 into the 0x30000000
    // shadow, which would make the null test unconditionally false.
    uint32_t resolvedAddr = 0;
    if (offset != 0) {
        resolvedAddr = *reinterpret_cast<const uint32_t*>(motionData - offset);  // 4008a698 lw a0,0(v0)
    }

    const uint8_t* entry = nullptr;
    if (resolvedAddr != 0 && resolvedAddr != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const ::kernel::SheetHeader* resolved = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(resolvedAddr);
        const uint32_t groupIndex =
            (header >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        const uint8_t* table = ::kernel::ps2mem::ps2ptr<const uint8_t>(resolved->dataAdrs);  // 4008a6c0 lw a0,16(a0)
        const uint32_t stride = resolved->type->recordSize;                                  // 4008a6b8 lw a1,8(a0)
        entry = table + groupIndex * stride;
    }

    const uint32_t conversionType =
        (entry != nullptr)
            ? static_cast<uint32_t>(reinterpret_cast<const ::manager::MotionIkTypeParameterSegment*>(entry)->directQuat)
            : 0;

    float* loadQuat = nullptr;
    float* storeQuat = nullptr;
    if (conversionType == 0) {
        const ::manager::SkeletonRec* const base =
            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(node->skeleton);  // 4008a6e8 lw a2,16(s0)
        const ::manager::SkeletonNode* const quatBase =
            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(base->nodes);  // 4008a6f8 lw a0,8(a2)
        loadQuat = const_cast<float*>(quatBase[nodeIndex].baseQuat);
        uint8_t* dstBase = ::kernel::ps2mem::ps2ptr<uint8_t>(node->localQuats);  // 4008a6e4 lw v1,4(s0)
        storeQuat = reinterpret_cast<float*>(dstBase + nodeIndex * 0x10u);
    } else {
        uint8_t* quatBase = ::kernel::ps2mem::ps2ptr<uint8_t>(node->localQuats);  // 4008a6f0 lw a1,4(s0)
        loadQuat = storeQuat = reinterpret_cast<float*>(quatBase + nodeIndex * 0x10u);
    }

    const vec4f vf11 = load(loadQuat);
    const vec4f vf12 = load(localQuat);
    store(storeQuat, quat_mul(vf12, vf11));  // 0x4023a710..a734 / a758..a77c
}

// Exact port of get_animation_designer_node_rotXYZ_motion_ik_base (PREVIEW MANAGER 0x4023a860):
inline void convert_from_quater_to_rotXYZ_motion_ik_base(float* rotXYZ, const float* quat,
                                                         ::manager::MotionIkBase* nodeRef);

inline void get_animation_designer_node_rotXYZ_motion_ik_base(uint8_t* out, ::manager::MotionIkBase* ikBase) {
    extern int32_t DldSysUndefSymbol;

    using ::kernel::ps2mem::ps2ptr;
    int32_t base = static_cast<int32_t>(ikBase->rec);
    const ::manager::MotIkCtrlWork* const baseRec = ps2ptr<const ::manager::MotIkCtrlWork>(static_cast<uint32_t>(base));
    const uint32_t ref = baseRec->typeParameterRef;  // 4008a888 lw v1,24(a2)
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t container = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t resolved = 0;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol))
        resolved = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(container)->type->recordSize;
    float quat[4];
    if (ps2ptr<::manager::MotionIkTypeParameterSegment>(resolved)->directQuat ==
        0) {  // 4008a8e4 lw v0,16(v0), no null test
        int32_t nodeIdx = baseRec->nodeIndex;
        ::kernel::DivQuaternion(quat,
                                reinterpret_cast<const float*>(static_cast<uintptr_t>(
                                    baseRec->localQuats + static_cast<uint32_t>(nodeIdx) * 0x10u)),
                                ps2ptr<const ::manager::SkeletonNode>(
                                    ps2ptr<const ::manager::SkeletonRec>(baseRec->skeleton)->nodes)[nodeIdx]
                                    .baseQuat);
    } else {
        std::memcpy(quat, ::IdentityQuaternion, 16);
    }
    convert_from_quater_to_rotXYZ_motion_ik_base(reinterpret_cast<float*>(out), quat, ikBase);
}

// Exact port of convert_from_quater_to_rotXYZ_direct_motion_ik_base (PREVIEW MANAGER 0x4023A9D0):
// UPGRADED: mods -- convert_from_quater_to_rotXYZ_direct_motion_ik_base is hookable
inline void convert_from_quater_to_rotXYZ_direct_motion_ik_base(float* rotXYZ, const float* quat, int mode) {
    AOM_MOD_HOOK(convert_from_quater_to_rotXYZ_direct_motion_ik_base, rotXYZ, quat, mode);
    if (mode == 0) {                                        // beq a2,zero @0x4008a9d4
        ::kernel::GetEulerYXZFromQuaternion(rotXYZ, quat);  // j 0x0000e3e0 @0x4008a9fc
        return;
    }
    if (mode == 1) {                                        // beq a2,v0(=1) @0x4008a9e0
        ::kernel::GetEulerZXYFromQuaternion(rotXYZ, quat);  // j 0x0000e6f0 @0x4008aa08
        return;
    }
    __debugbreak();  // break @0x4008a9e8
}

// Exact port of convert_from_rotXYZ_to_quater_direct_motion_ik_base (PREVIEW MANAGER 0x4023AA90)
// UPGRADED: mods -- convert_from_rotXYZ_to_quater_direct_motion_ik_base is hookable
inline void convert_from_rotXYZ_to_quater_direct_motion_ik_base(float* quat, const float* rotXYZ, int mode) {
    AOM_MOD_HOOK(convert_from_rotXYZ_to_quater_direct_motion_ik_base, quat, rotXYZ, mode);
    if (mode == 0) {
        ::kernel::GetQuaternionByEulerYXZ(quat, rotXYZ[0], rotXYZ[1], rotXYZ[2]);
        return;
    }
    if (mode == 1) {
        ::kernel::GetQuaternionByEulerZXY(quat, rotXYZ[0], rotXYZ[1], rotXYZ[2]);
        return;
    }
    __debugbreak();  // break @0x4008aaa8
}

// Defined below at 0x4023B370; forward-declared so this call sees it.
inline void clampIkInterestAngles(::manager::MotionIkInterest* ik, float* constrainedRot, float* designerRot,
                                  uint8_t* s1Param);

inline void motionIkDirectionConstraint(uint8_t* outRotation, ::manager::MotionIkInterest* constraintParams,
                                        ::manager::MotionIkBase* motionResPtr, uint8_t* targetDirection,
                                        uint8_t* refQuaternion);                     // 0x4023ADC8
inline bool GAMEUTIL_is_between_value(float value, float min, float max, int mode);  // 0x40204F30
inline int GAMEUTIL_is_diff_nearly_equal_zero(float a, float b, float epsilon);      // 0x40203968
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, const float* src);  // 0x40209350
extern "C" void doit_double_spring_interp_cntrl3D(uint8_t* ctx, uint8_t* valVec, int mode, float springK);

void set_param_double_spring_interp_common(float, float, float, float, float*);

inline void doit_motion_ik_base(::manager::MotionIkBase*, int);
inline int32_t get_type_parameter_segment_motion_ik_base(::manager::MotionIkBase*);
inline void set_param_double_spring_interp_common(float, float, float, float, float*);
inline void update_node_by_rotXYZ_motion_ik_base(::manager::MotionIkBase*, const float*);
// Exact port of doit_motion_ik_interest (RETAIL MANAGER 0x4023EBB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023AAE8 -- the spring angle is x * (pi/180) as one constant, not x * pi / 180
// UPGRADED: mods -- doit_motion_ik_interest is hookable
// UNRECOVERABLE: PS2 EABI independent pools — a0/a2/f12 read; a1 unused but present.
//   ⚠ GAMECORE call sites cite 4 args; signature order settled by consistency.
inline void doit_motion_ik_interest(::manager::MotionIkInterest* ik, uint8_t* a1State, uint8_t* param3,
                                    float threshold) {
    AOM_MOD_HOOK(doit_motion_ik_interest, ik, a1State, param3, threshold);
    using namespace vu0;

    // UNRECOVERABLE: the pointer's POSITION in the C signature.  PS2 EABI draws GPR and FP
    // argument registers from independent pools, so `(ptr, f,f,f,f)` and `(f,f,f,f, ptr)`
    // compile to byte-identical PS2 code -- 0x4008AC68's `jal 0x402091b8` passes a0=s0 and
    // f12/f13/f14/f15 either way, and no disassembly can separate them.  The pools are NOT
    // independent on x64, so the choice is load-bearing.
    // CHOICE: pointer LAST, tie-broken on call-site consistency -- it is the only position
    // with a definition behind it anywhere in this build.

    // Early exit if not active (ikInterest+4 != 1)
    if (ik->doing != 1) {
        return;
    }

    doit_motion_ik_base(&ik->ikBase, static_cast<int>(reinterpret_cast<uintptr_t>(a1State)));
    uint8_t* motionSeg = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(get_type_parameter_segment_motion_ik_base(&ik->ikBase))));

    // Decode motion resource reference
    uint32_t packed = *reinterpret_cast<uint32_t*>(motionSeg);
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    uint8_t* resourceBase = nullptr;
    if (offset != 0) {
        uint8_t* slotPtr = motionSeg - offset;
        resourceBase = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(slotPtr)));  // 4008ab5c lw
    }

    // Check for DldSysUndefSymbol sentinel
    extern int32_t DldSysUndefSymbol;
    uint8_t* s1Param = nullptr;
    if (resourceBase != nullptr &&
        resourceBase != reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(DldSysUndefSymbol))) {
        s1Param = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
            reinterpret_cast<const ::kernel::SheetHeader*>(resourceBase)->dataAdrs));  // 0x4023ec44 lw s1,16(a3)
    }

    // Stack locals
    alignas(16) float constrainedRot[4];   // sp+0
    alignas(16) float designerRot[4];      // sp+16 (s5)
    alignas(16) float prevTarget[4];       // sp+32
    alignas(16) float extrapolatedRot[4];  // sp+48
    alignas(16) float sp40[4];

    // Get animation designer node rotation XYZ into designerRot
    get_animation_designer_node_rotXYZ_motion_ik_base(reinterpret_cast<uint8_t*>(designerRot), &ik->ikBase);

    // 0x4008aba0 daddu a2,s3,zero: a2 is the interest's own motion_ik_base, at +0.
    motionIkDirectionConstraint(reinterpret_cast<uint8_t*>(constrainedRot), ik, &ik->ikBase, param3,
                                reinterpret_cast<uint8_t*>(designerRot));

    // Check ikInterest+12 == 1
    if (ik->springResetPending == 1) {
        // 0x4008abbc `daddu a1,s5,zero` (s5 = sp+16) then 0x4008abc4 `daddu a0,s0,zero`
        // (s0 = ikInterest+16): TWO GPR arguments, and 0x40059368 `addu v1,v0,a1` reads a1.
        reset_double_spring_interp_cntrl3D(ik->spring, designerRot);
        ik->springResetPending = 0;

        // Copy designerRot quad to ikInterest+112 and ikInterest+80
        vu0::vec4f designerRotVec = vu0::load(designerRot);
        store(ik->prevDesignerRot, designerRotVec);
        vu0::store(ik->targetRot, designerRotVec);
    }

    // Call another helper
    clampIkInterestAngles(ik, constrainedRot, designerRot, s1Param);

    // Check ikInterest+8 == 1
    if (ik->endRequested == 1) {
        // Loop through 3 components
        for (int i = 0; i < 3; i++) {
            if (ik->doneFlags[i] == 0) {
                float* designerRotComponent = &designerRot[i];
                ik->spring.midValue[i] = *designerRotComponent;
                ik->spring.value[i] = *designerRotComponent;
            }
        }
    }

    const float degToRad = __builtin_bit_cast(float, 0x3c8efa35u);  // pi/180 as one constant
    constexpr float c3 = -1.0f;                                     // 0xBF800000

    // Calculate spring params from s1Param
    float maxSpeedA =
        (s1Param != nullptr) ? reinterpret_cast<const SMotIKInterestParam*>(s1Param)->maxSpeed * degToRad : 0.0f;
    float springKB = (s1Param != nullptr) ? reinterpret_cast<const SMotIKInterestParam*>(s1Param)->springB : 0.0f;
    float springKA = (s1Param != nullptr) ? reinterpret_cast<const SMotIKInterestParam*>(s1Param)->springA : 0.0f;
    float maxSpeedB = c3;

    set_param_double_spring_interp_common(springKA, maxSpeedA, springKB, maxSpeedB,
                                          reinterpret_cast<float*>(&ik->spring));
    // 0x4008ac70/74/78 a0=ikInterest+16, a1=ikInterest+80, f12=f20 (still the incoming
    // threshold here); 0x4008ac80 `daddu a2,zero,zero` in the delay slot is the int mode.
    doit_double_spring_interp_cntrl3D(reinterpret_cast<uint8_t*>(&ik->spring),
                                      reinterpret_cast<uint8_t*>(ik->targetRot), 0, threshold);

    // Check ikInterest+8 == 1 again
    if (ik->endRequested == 1) {
        const float endThreshold = ik->spring.threshold * 5.0f;

        // Load designerRot vector
        vec4f designerRotLoad = load(designerRot);

        vec4f targetDelta;
        vec4f currentTarget = load(ik->prevDesignerRot);
        targetDelta.x = designerRotLoad.x - currentTarget.x;
        targetDelta.y = designerRotLoad.y - currentTarget.y;
        targetDelta.z = designerRotLoad.z - currentTarget.z;
        targetDelta.w = designerRotLoad.w;  // w unchanged
        store(sp40, targetDelta);

        vec4f extrapolated;
        extrapolated.x = designerRotLoad.x + targetDelta.x;
        extrapolated.y = designerRotLoad.y + targetDelta.y;
        extrapolated.z = designerRotLoad.z + targetDelta.z;
        extrapolated.w = designerRotLoad.w;  // w unchanged
        store(extrapolatedRot, extrapolated);

        // Validate bounds for each component

        // Copy ikInterest+112 quad to prevTarget
        store(prevTarget, load(ik->prevDesignerRot));

        for (int i = 0; i < 3; i++) {
            uint32_t* flagPtr = &ik->doneFlags[i];

            if (*flagPtr == 0) {
                float designerRotVal = designerRot[i];
                float nodeVal = ik->spring.value[i];

                // 0x4008acfc/ad00/ad04: f13 = designerRot[i], f14 = f20, f12 = *(s1) = nodeVal.
                int32_t result = GAMEUTIL_is_diff_nearly_equal_zero(nodeVal, designerRotVal, endThreshold);
                if (result != 1) {
                    float prevTargetVal = prevTarget[i];
                    float extrapolatedVal = extrapolatedRot[i];
                    result =
                        static_cast<int32_t>(GAMEUTIL_is_between_value(nodeVal, prevTargetVal, extrapolatedVal, 0));
                }

                if (result == 1) {
                    *flagPtr = 1;
                }
            }
        }

        // Check completion condition
        uint64_t val128 = *reinterpret_cast<uint64_t*>(ik->doneFlags);
        if (val128 == 0x100000001ULL) {
            uint32_t val136 = ik->doneFlags[2];
            if (val136 == 1) {
                ik->doing = 0;
            }
        }
    } else {  // 0x4023ed40 bnel: the done flags clear only when +8 != 1
        ik->doneFlags[2] = 0;
        ik->doneFlags[1] = 0;
        ik->doneFlags[0] = 0;
    }

    // Update node with final rotation
    vec4f finalRot = load(designerRot);
    store(ik->prevDesignerRot, finalRot);
    update_node_by_rotXYZ_motion_ik_base(&ik->ikBase, ik->spring.value);
}

struct DoubleSpringInterpCntrl3D;
inline void constructor_double_spring_interp_cntrl3D(float threshold, float param2, DoubleSpringInterpCntrl3D& ctrl);

// Exact port of constructor_motion_ik_interest (PREVIEW MANAGER 0x4023B238):
// UPGRADED: mods -- constructor_motion_ik_interest is hookable
inline void constructor_motion_ik_interest(::manager::MotionIkInterest* ik) {
    AOM_MOD_HOOK(constructor_motion_ik_interest, ik);
    constructor_motion_ik_base(&ik->ikBase);  // jal 0x4023a4b0, a0=obj

    ik->doing = 0;
    ik->endRequested = 0;
    ik->springResetPending = 0;

    constructor_double_spring_interp_cntrl3D(1.0e-4f, 0.0f, ik->spring);

    // ZeroVector quad (0,0,0,0) -> +0x50 and +0x70; *(+0x60) = 0.0f (swc1 f20)
    std::memset(ik->targetRot, 0, 16);
    ik->lastMoveYaw = 0.0f;
    std::memset(ik->prevDesignerRot, 0, 16);

    clearAnimStateWords(ik);  // tail j 0x4023b360
}

struct DoubleSpringInterpCntrl3D;
inline void constructor_double_spring_interp_cntrl3D(float threshold, float param2, DoubleSpringInterpCntrl3D& ctrl);

// Exact port of begin_motion_ik_interest (PREVIEW MANAGER 0x4023B2B0)
// UPGRADED: mods -- begin_motion_ik_interest is hookable
inline void begin_motion_ik_interest(::manager::MotionIkInterest* ik) {
    AOM_MOD_HOOK(begin_motion_ik_interest, ik);
    if (ik->doing != 0) {
        ik->endRequested = 0;  // bnel delay slot (taken-only)
        return;
    }
    constructor_motion_ik_base(&ik->ikBase);
    ik->doing = 0;
    ik->endRequested = 0;
    ik->springResetPending = 0;  // jal delay slot
    constructor_double_spring_interp_cntrl3D(1.0e-4f, 0.0f, ik->spring);
    ik->lastMoveYaw = 0.0f;
    std::memset(ik->targetRot, 0, 16);        // sq ZeroVector
    std::memset(ik->prevDesignerRot, 0, 16);  // sq ZeroVector (jal delay slot)
    clearAnimStateWords(ik);
    init_motion_ik_base(&ik->ikBase);
    ik->springResetPending = 1;
    ik->doing = 1;
}

// Exact port of request_end_motion_ik_interest (PREVIEW MANAGER 0x4023b340):
// UPGRADED: mods -- request_end_motion_ik_interest is hookable
inline void request_end_motion_ik_interest(int ikInterestPtr) {
    AOM_MOD_HOOK(request_end_motion_ik_interest, ikInterestPtr);
    ::manager::MotionIkInterest* const ik =
        ::kernel::ps2mem::ps2ptr<::manager::MotionIkInterest>(static_cast<std::uint32_t>(ikInterestPtr));
    int state = ik->doing;
    ik->endRequested = (state == 1) ? 1 : 0;
}

// Exact port of is_doing_motion_ik_interest (PREVIEW MANAGER 0x4023b358):
// UPGRADED: mods -- is_doing_motion_ik_interest is hookable
inline int32_t is_doing_motion_ik_interest(const int32_t* work) {
    AOM_MOD_HOOK(is_doing_motion_ik_interest, work);
    return reinterpret_cast<const ::manager::MotionIkInterest*>(work)->doing;
}

// Exact port of clampIkInterestAngles (RETAIL MANAGER 0x4023F420)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023B370 -- the limits are scaled by the one constant 0x3C8EFA35 (preview *PI then /180)
// UPGRADED: mods -- clampIkInterestAngles is hookable
//   If ikInterest+8 == 1, copies the designerRot quad to ikInterest+80. Otherwise each of the 3
//   components of constrainedRot is clamped to its degree limit (+4 when >= 0, +8 below), stride 24.
inline void clampIkInterestAngles(::manager::MotionIkInterest* ik, float* constrainedRot, float* designerRot,
                                  uint8_t* s1Param) {
    AOM_MOD_HOOK(clampIkInterestAngles, ik, constrainedRot, designerRot, s1Param);
    if (ik->endRequested == 1) {
        vu0::store(ik->targetRot, vu0::load(designerRot));
        return;
    }
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    float* outPtr = ik->targetRot;
    for (int i = 0; i < 3; i++) {
        float value = constrainedRot[i];
        const SMotIKInterestParam* limitPtr = reinterpret_cast<const SMotIKInterestParam*>(s1Param) + i;
        const float upper = ::vu0::ps2_fmul(limitPtr->limitPos, kDegToRad);  // 4023f474
        const float lower = ::vu0::ps2_fmul(limitPtr->limitNeg, kDegToRad);  // 4023f480 (delay slot)
        if (0.0f <= value) {
            if (upper < value)
                value = upper;
        } else if (value < lower) {
            value = lower;
        }
        outPtr[i] = value;  // 4023f4a8
    }
}

#include "../../kernel/math/ios_math_constants.h"
#include "../character/character_class_motion_direction.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

inline int32_t DeleteTwoWayLink(int32_t nodeAddr);
inline int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);
// Exact port of SetCharacterClassMotionAddSyncMode (RETAIL MANAGER 0x402414A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402426D8 -- character class offsets; the mode is a byte and retail adds the byte n_D91 (the partner's p_FA0 byte)
// UPGRADED: mods -- SetCharacterClassMotionAddSyncMode is hookable
inline void SetCharacterClassMotionAddSyncMode(::manager::CharacterClass* charClass, uint8_t* param) {
    AOM_MOD_HOOK(SetCharacterClassMotionAddSyncMode, charClass, param);
    // In-TU canonical leaves.

    const int32_t linkDst = static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass->syncPartnerLink));

    if (charClass->syncPartner != 0) {
        DeleteTwoWayLink(linkDst);
        charClass->syncMode = ::manager::kSyncModeNone;
        charClass->syncPartner = 0;
        charClass->syncPartnerDemoMotionMode = 0;
    }

    const uint8_t type = param[8];
    ::manager::CharacterClass* const listSrc = reinterpret_cast<::manager::CharacterClass*>(
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
            ? (reinterpret_cast<uintptr_t>(param) + 0x90)
            : 0u);
    ::manager::AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&listSrc->syncModeLinks)), linkDst);

    charClass->syncMode = ::manager::kSyncModeAdd;
    charClass->syncPartner = static_cast<int32_t>(reinterpret_cast<uintptr_t>(param));
    if (param != nullptr) {
        const uint8_t t = param[8];
        const uintptr_t pc = (t == ::kernel::kScriptCharObj || t == ::kernel::kScriptLwsOrientObj)
                                 ? (reinterpret_cast<uintptr_t>(param) + 0x90)
                                 : 0u;
        charClass->syncPartnerDemoMotionMode = *::kernel::ps2mem::ps2ptr<uint8_t>(
            pc + static_cast<int>(offsetof(::manager::CharacterClass, demoMotionMode)));
    } else {
        charClass->syncPartnerDemoMotionMode = 0;
    }
    reinterpret_cast<uint32_t&>(charClass->syncCrossfadeTimer) = 0;

    const int32_t count =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(charClass->skeleton))->nodeCount;
    if (count > 0) {
        uint8_t* dst = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charClass->syncAddNodeQuaternions));
        for (int32_t i = 0; i < count; ++i) {
            std::memcpy(dst, ::IdentityQuaternion, 16);
            dst += 16;
        }
    }

    std::memcpy(charClass->syncAddRootPosDelta, ::ZeroVector, 16);
    std::memcpy(charClass->syncAddRootFrameDelta, ::ZeroVector, 16);
}

extern "C" void aomcc_motionShift_exec(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h

// Exact port of acceptMotionShiftFunc (RETAIL MANAGER 0x40246F08)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242B10 -- character class offsets
// UPGRADED: mods -- acceptMotionShiftFunc is hookable
inline void acceptMotionShiftFunc(int32_t obj) {
    AOM_MOD_HOOK(acceptMotionShiftFunc, obj);
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    ::manager::CharacterClass* charClass =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
             ->scriptCharacter20.character70;
    if (objType != ::kernel::kScriptCharObj) {
        charClass = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        if (objType == ::kernel::kScriptLwsOrientObj)
            charClass = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
                             ->scriptCharacter20.character70;
    }
    int8_t count = charClass->motionShiftFuncCount;
    if (count < 1) {
        charClass->motionShiftFuncCount = 0;
        return;
    }
    int32_t* queue = charClass->motionShiftFuncs;
    for (int32_t i = 0; i < count; i++) {
        if (queue[i] != 0) {
            aomcc_motionShift_exec(static_cast<uint32_t>(queue[i]), obj);  // 40092b74 jalr, a0 = obj
            queue[i] = 0;
        }
    }
    charClass->motionShiftFuncCount = 0;
}

inline void GetMotionRootFloatFrame(float frame, uint64_t out, uint64_t motionRes);
inline int32_t GetMotionRootDirInfo(float* out, uint8_t* motionRes, float frame);
// Exact port of PredictMotionGeometryPotentialWithScaleElem (PREVIEW MANAGER 0x40243180)
// UPGRADED: mods -- PredictMotionGeometryPotentialWithScaleElem is hookable
inline void PredictMotionGeometryPotentialWithScaleElem(uint8_t* outQuat, uint8_t* outPos, uint8_t* obj,
                                                        uint8_t* motionData, float frameA, float frameB) {
    AOM_MOD_HOOK(PredictMotionGeometryPotentialWithScaleElem, outQuat, outPos, obj, motionData, frameA, frameB);
    using namespace vu0;

    // 0x00237528 GetMotionResourceFrames(motionRes) -> frame count
    // 0x002357a0 GetMotionRootFloatFrame(frame, out, motionRes)
    // 0x00235990 GetMotionRootDirInfo(out, motionRes, frame) -> nonzero = hit
    // 0x0026f1a0 GetLayoutClass(obj) -> layout-class pointer

    // addiu s1,a3,80 — motion resource handle lives at motionData+0x50
    uint8_t* motionRes = reinterpret_cast<::manager::MotionKind*>(motionData)->resource50;

    alignas(16) float rootPosA[4];       // sp+0, float-frame @ frameA
    alignas(16) float rootPosB[4];       // sp+16, float-frame @ frameB
    alignas(16) float rootDirInfo32[4];  // dir-info @ frameA
    alignas(16) float rootDirInfo48[4];  // dir-info @ frameB

    // f21 = frameA ; f23 = f22 = frameB (mov.s f23,f13 ; mov.s f22,f23 ; mov.s f21,f12)
    float sampleFrameA = frameA;
    float frameBIn = frameB;
    float sampleFrameB = frameB;

    // jal 0x00237528 ; mtc1 v0,f20 ; cvt.s.w f20,f20  ->  f20 = (float)count
    int32_t count =
        ::manager::GetMotionResourceFrames(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(motionRes)));
    float frameCount = static_cast<float>(count);

    // 0x400931cc: clamp frameA and early-exit test.
    //   c.olt.s f21,f0(=0) ; bc1f 0x400931f0 (plain — delay nop)
    bool constantStore = false;
    if (sampleFrameA < 0.0f) {
        // 0x400931dc: f21 = 0.0 (delay of the unconditional beq), fall to sampling.
        sampleFrameA = 0.0f;
    } else {
        if (frameCount < sampleFrameA) {
            // frame count < frameA -> emit the constant (XUnitVector) result.
            constantStore = true;
        }
    }

    if (!constantStore) {
        // 0x40093204: GetMotionRootFloatFrame(f21, rootPosA, motionRes)
        GetMotionRootFloatFrame(sampleFrameA, reinterpret_cast<uint64_t>(rootPosA),
                                reinterpret_cast<uint64_t>(motionRes));
        // 0x40093218: GetMotionRootDirInfo(rootDirInfo32, motionRes, f21)
        //   bne v0,zero,... (plain) ; if miss (==0) store vf0=(0,0,0,1)
        if (GetMotionRootDirInfo(rootDirInfo32, motionRes, sampleFrameA) == 0) {
            store(rootDirInfo32, VF00);  // sqc2 vf0,0(sp+32)
        }

        // 0x40093230: clamp frameB into f22.
        //   c.olt.s f23,f0(=0) ; BC1TL 0x40093250 (LIKELY: delay mov.s f22,f20 runs only if taken)
        if (frameBIn < 0.0f) {
            // taken: f22 = f20
            sampleFrameB = frameCount;
        } else {
            // not taken: delay nullified (f22 stays frameB); c.ole.s f20,f23 ; bc1f (plain)
            sampleFrameB = (frameCount <= frameBIn) ? frameCount : frameBIn;
        }

        // 0x40093258: GetMotionRootFloatFrame(f22, rootPosB, motionRes)
        GetMotionRootFloatFrame(sampleFrameB, reinterpret_cast<uint64_t>(rootPosB),
                                reinterpret_cast<uint64_t>(motionRes));
        // 0x40093260: GetMotionRootDirInfo(rootDirInfo48, motionRes, f22) ; miss -> vf0
        if (GetMotionRootDirInfo(rootDirInfo48, motionRes, sampleFrameB) == 0) {
            store(rootDirInfo48, VF00);  // sqc2 vf0,0(sp+48)
        }

        if (sampleFrameB < sampleFrameA) {
            // frameB < frameA -> constant result path (fall to 0x40093288)
            constantStore = true;
        } else {
            // 0x400932a8: main path — delta = floatFrame(f22) - floatFrame(f21)
            vec4f vf5 = load(rootPosB);
            vec4f vf6 = load(rootPosA);
            // vsub.xyz vf5,vf5,vf6 (w preserved)
            vf5.x = vf5.x - vf6.x;
            vf5.y = vf5.y - vf6.y;
            vf5.z = vf5.z - vf6.z;
            store(outPos, vf5);
            // sw zero,12(s0) — outPos.w = 0
            reinterpret_cast<float*>(outPos)[3] = 0.0f;
            // jal 0x0000fa40 DivQuaternion(outQuat, dir@f21, dir@f22)
            ::kernel::DivQuaternion(reinterpret_cast<float*>(outQuat), reinterpret_cast<const float*>(rootDirInfo32),
                                    reinterpret_cast<const float*>(rootDirInfo48));
        }
    }

    if (constantStore) {
        store(outPos, vec4f{0.0f, 0.0f, 0.0f, 0.0f});  // lq/sq 128-bit copy of ZeroVector
        // sqc2 vf0,0(s2) — outQuat = (0,0,0,1)
        store(outQuat, VF00);
    }

    ::manager::LayoutClass* lc = ::manager::GetLayoutClass(obj);
    vec4f vf5 = load(outPos);
    vec4f vf6 = load(lc->scale);
    vf5.x = vf5.x * vf6.x;
    vf5.y = vf5.y * vf6.y;
    vf5.z = vf5.z * vf6.z;
    store(outPos, vf5);
}

// Exact port of GetCharacterClassMotionPhysicalNodeID (RETAIL MANAGER 0x40247AF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402435F0 -- character class offsets
// UPGRADED: mods -- GetCharacterClassMotionPhysicalNodeID is hookable
inline int64_t GetCharacterClassMotionPhysicalNodeID(const ::manager::CharacterClass* charClass, int64_t nodeParam) {
    AOM_MOD_HOOK(GetCharacterClassMotionPhysicalNodeID, charClass, nodeParam);
    uint32_t animPtr;
    std::memcpy(&animPtr, &charClass->animation.curAnimation, 4);
    if (animPtr == 0)
        return -1;
    int32_t motionResPtr =
        static_cast<int32_t>(animPtr + static_cast<uint32_t>(offsetof(::manager::MotionKind, resource50)));
    uint32_t skelPtr;
    std::memcpy(&skelPtr, &charClass->skeleton, 4);
    return GetOptionNodePhysicalNodeId(static_cast<int32_t>(skelPtr), motionResPtr, static_cast<int32_t>(nodeParam));
}

// Exact port of GetCharacterClassGazeAddMotions (RETAIL MANAGER 0x4024C078)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247910 -- character class offsets
// UPGRADED: mods -- GetCharacterClassGazeAddMotions is hookable
inline void GetCharacterClassGazeAddMotions(uint8_t* quat_array, ::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(GetCharacterClassGazeAddMotions, quat_array, charClass);
    int count = charClass->gazeAddChannelCount;
    if (count != 0) {
        uint32_t param = static_cast<uint32_t>(charClass->skeleton);
        int ptr = charClass->gazeAddChannelDefs;
        do {
            count--;
            vu0_ports::interpCharacterMotionQuat(quat_array,
                                                 ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(param)),
                                                 ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(ptr)));
            ptr += 0x10;
        } while (count != 0);
    }
}
