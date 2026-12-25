#include "../character/character_class_struct.h"
// Exact port of getAnimObjResource (PREVIEW MANAGER 0x40238418):
// UPGRADED: mods -- getAnimObjResource is hookable
void* getAnimObjResource(uint32_t* chainPtr) {
    AOM_MOD_HOOK(getAnimObjResource, chainPtr);
    extern int32_t DldSysUndefSymbol;  // reloc NAME: DldSysUndefSymbol (KERNEL .data, sym.addr 0x32f94)
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(chainPtr));
    const ::kernel::ps2mem::BackRef<void> encoded = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = encoded.back() != 0 ? *ps2ptr<uint32_t>(ref - encoded.back()) : 0u;
    // 0x40238480: an unresolved ref leaves s0 = 0 and 0x40238484 still reads entry+0xC (page 0).
    const uint32_t entry = (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                     encoded.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                               : 0u;

    AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
    if (objDef->moduleObj == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
            objDef->name);
    }

    return reinterpret_cast<void*>(
        static_cast<uintptr_t>(ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource));
}

// ExchangeLWQuaternion / GAMEUTIL_convert_from_lw_to_game_coord — VU0 quaternion
// / coordinate fix-ups.
extern "C" void GAMEUTIL_convert_from_lw_to_game_coord(float* vec3);

namespace vu0_ports {
inline void interpCharacterMotionQuat(uint8_t* quat_array, int* params, float* input_dir);  // 0x40246eb8
}
inline void unpackPositionData(float* outPos, int32_t format, float* track, int32_t frameIdx);  // 0x4022f850

// GetCollisionDBLastPointOnCurrentPlane (canonical: collision/clip_finder.h
// 0x40256... variant). One of several overloads of this name across files.
void GetCollisionDBLastPointOnCurrentPlane(float* outPoint, uint8_t* collisionDB, const float* refPoint);

// GetDifferencialQuaternionWithNoRegularize (KERNEL 0x4000fec8). Cross-product / quaternion difference helper.

// Exact port of DEBUG_get_latest_motion_name (RETAIL MANAGER 0x40201630)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40201600 -- character class offsets
// UPGRADED: mods -- DEBUG_get_latest_motion_name is hookable
inline int32_t DEBUG_get_latest_motion_name(int32_t objHandle, int32_t defaultName) {
    AOM_MOD_HOOK(DEBUG_get_latest_motion_name, objHandle, defaultName);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    if (charClass != 0) {
        int32_t motionNamePtr = charClass->latestMotion;
        if (motionNamePtr != 0) {
            return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(motionNamePtr));
        }
    }
    return defaultName;
}

// Exact port of GAMEUTIL_get_motion_kind (RETAIL MANAGER 0x40204CF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40204c58 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_motion_kind is hookable
inline int GAMEUTIL_get_motion_kind(int objHandle) {
    AOM_MOD_HOOK(GAMEUTIL_get_motion_kind, objHandle);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    if (charClass == 0)
        return 0;
    return charClass->latestMotion;
}

// Exact port of GetMotionColSphereInfoIntFrame (PREVIEW MANAGER 0x4022FA08)
// UPGRADED: mods -- GetMotionColSphereInfoIntFrame is hookable
inline int32_t GetMotionColSphereInfoIntFrame(float* out, const int16_t* motionHeader, int32_t frame) {
    AOM_MOD_HOOK(GetMotionColSphereInfoIntFrame, out, motionHeader, frame);
    const uintptr_t hdr = reinterpret_cast<uintptr_t>(motionHeader);
    if (*motionHeader < 4)
        return 0;
    const AnimObjResource* const res = reinterpret_cast<const AnimObjResource*>(hdr);
    if (res->colSphereCenter == 0)
        return 0;

    const uint8_t type = res->colSphereCenterFormat;
    const float* sd = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(res->colSphereCenter));
    const uint32_t flags = res->colSphereFormats;
    out[3] = 1.0f;

    if (type == 0) {
        out[0] = sd[0];
        out[1] = sd[1];
        out[2] = sd[2];
    } else if (type == 2) {
        float k;
        {
            const uint32_t u = 0x38000100u;
            std::memcpy(&k, &u, 4);
        }
        const AnimKeyTrack* const trk = reinterpret_cast<const AnimKeyTrack*>(sd);
        const int16_t* packed = ::kernel::ps2mem::ps2ptr<const int16_t>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(trk->scaled.keys) + frame * 6));
        out[0] = static_cast<float>(packed[0]) * trk->scaled.range[0].scale * k + trk->scaled.range[0].offset;
        out[1] = static_cast<float>(packed[1]) * trk->scaled.range[1].scale * k + trk->scaled.range[1].offset;
        out[2] = static_cast<float>(packed[2]) * trk->scaled.range[2].scale * k + trk->scaled.range[2].offset;
    } else {
        const float* perFrame = sd + frame * 3;
        out[0] = perFrame[0];
        out[1] = perFrame[1];
        out[2] = perFrame[2];
    }

    // 0x4007FB28 `lw a2,8(a1)`: the descriptor is the pointer held at header+0x34.
    alignas(16) float local[4];
    unpackPositionData(local, static_cast<int32_t>(flags & 0xff),
                       ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(res->colSphereRadius)), frame);
    out[3] = local[1] * 0.5f;
    return 1;
}

// Exact port of GetMotionMatrix (RETAIL MANAGER 0x40237030)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402333E8 -- normalizes the local quat in place
// UPGRADED: mods -- GetMotionMatrix is hookable
inline void GetMotionMatrix(int32_t outMatrices, int32_t outQuats, int32_t skeleton, int32_t localQuats,
                            uint8_t* rootTrans, uint8_t* scale) {
    AOM_MOD_HOOK(GetMotionMatrix, outMatrices, outQuats, skeleton, localQuats, rootTrans, scale);
    kernel::SetCurrentQuaternion(::IdentityQuaternion);
    kernel::iosUnitCurrentMatrix();
    kernel::iosTransCurrentMatrix(*reinterpret_cast<const kernel::Mat4*>(rootTrans));

    const SkeletonNode* node = ::kernel::ps2mem::ps2ptr<const SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<const SkeletonRec>(static_cast<std::uint32_t>(skeleton))->nodes);
    const float* localQuat = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(localQuats));
    const int32_t rightChild = node->nextSibling;
    if (outQuats != 0) {
        kernel::PushQuaternion();
        kernel::iosPushCurrentMatrix();
        const int32_t leftChild = node->firstChild;
        kernel::MultiCurrentQuaternion(localQuat);

        namespace lane = ::vu0::detail_vu0;
        const ::vu0::vec4f vf0 = ::vu0::VF00;
        {
            const ::vu0::vec4f raw = ::vu0::load(localQuat);
            ::vu0::vec4f sq = ::vu0::vmul(raw, raw);
            sq.x = lane::vuAdd(sq.x, sq.y);
            sq.x = lane::vuAdd(sq.x, sq.z);
            sq.x = lane::vuAdd(sq.x, sq.w);
            ::vu0::store(const_cast<float*>(localQuat), ::vu0::vmulq(raw, ::vu0::vrsqrt(vf0.w, sq.x)));
        }
        ::vu0::vec4f vf14, vf15, vf16;
        ::vu0::quat_matrix_rows(::vu0::load(localQuat), vf14, vf15, vf16);
        kernel::Mat4 rot;
        ::vu0::store(&rot.m[0][0], vf14);
        ::vu0::store(&rot.m[1][0], vf15);
        ::vu0::store(&rot.m[2][0], vf16);
        ::vu0::store(&rot.m[3][0], vf0);

        kernel::Mat4 trans{};
        {
            const ::vu0::vec4f vf5 = ::vu0::load(node->localOffset);
            const ::vu0::vec4f vf6 = ::vu0::load(scale);
            trans.m[0][0] = lane::vuMul(vf5.x, vf6.x);
            trans.m[0][1] = lane::vuMul(vf5.y, vf6.y);
            trans.m[0][2] = lane::vuMul(vf5.z, vf6.z);
            trans.m[0][3] = 1.0f;
        }
        kernel::iosTransCurrentMatrix(trans);
        kernel::iosMulCurrentMatrixR(rot);
        kernel::iosGetCurrentMatrix(*::kernel::ps2mem::ps2ptr<kernel::Mat4>(static_cast<std::uint32_t>(outMatrices)));
        {
            const ::vu0::vec4f cur = ::vu0::load(kernel::GetCurrentQuaternion());
            ::vu0::vec4f sq = ::vu0::vmul(cur, cur);
            sq.x = lane::vuAdd(sq.x, sq.y);
            sq.x = lane::vuAdd(sq.x, sq.z);
            sq.x = lane::vuAdd(sq.x, sq.w);
            const float q = ::vu0::vrsqrt(vf0.w, sq.x);
            ::vu0::store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(outQuats)), ::vu0::vmulq(cur, q));
        }

        if (leftChild != -1) {
            GetMotionMatrixWalkWithQuat(leftChild, outMatrices, outQuats, skeleton, localQuats, scale);
        }
        kernel::iosPopCurrentMatrix();
        kernel::PopQuaternion();
        if (rightChild != -1) {
            GetMotionMatrixWalkWithQuat(rightChild, outMatrices, outQuats, skeleton, localQuats, scale);
        }
    } else {
        kernel::iosPushCurrentMatrix();
        const int32_t leftChild = node->firstChild;
        kernel::MultiCurrentQuaternion(localQuat);

        namespace lane = ::vu0::detail_vu0;
        const ::vu0::vec4f vf0 = ::vu0::VF00;
        {
            const ::vu0::vec4f raw = ::vu0::load(localQuat);
            ::vu0::vec4f sq = ::vu0::vmul(raw, raw);
            sq.x = lane::vuAdd(sq.x, sq.y);
            sq.x = lane::vuAdd(sq.x, sq.z);
            sq.x = lane::vuAdd(sq.x, sq.w);
            ::vu0::store(const_cast<float*>(localQuat), ::vu0::vmulq(raw, ::vu0::vrsqrt(vf0.w, sq.x)));
        }
        ::vu0::vec4f vf14, vf15, vf16;
        ::vu0::quat_matrix_rows(::vu0::load(localQuat), vf14, vf15, vf16);
        kernel::Mat4 rot;
        ::vu0::store(&rot.m[0][0], vf14);
        ::vu0::store(&rot.m[1][0], vf15);
        ::vu0::store(&rot.m[2][0], vf16);
        ::vu0::store(&rot.m[3][0], vf0);

        kernel::Mat4 trans{};
        {
            const ::vu0::vec4f vf5 = ::vu0::load(node->localOffset);
            const ::vu0::vec4f vf6 = ::vu0::load(scale);
            trans.m[0][0] = lane::vuMul(vf5.x, vf6.x);
            trans.m[0][1] = lane::vuMul(vf5.y, vf6.y);
            trans.m[0][2] = lane::vuMul(vf5.z, vf6.z);
            trans.m[0][3] = 1.0f;
        }
        kernel::iosTransCurrentMatrix(trans);
        kernel::iosMulCurrentMatrixR(rot);
        kernel::iosGetCurrentMatrix(*::kernel::ps2mem::ps2ptr<kernel::Mat4>(static_cast<std::uint32_t>(outMatrices)));

        if (leftChild != -1) {
            GetMotionMatrixWalk(leftChild, outMatrices, skeleton, localQuats, scale);
        }
        kernel::iosPopCurrentMatrix();
        if (rightChild != -1) {
            GetMotionMatrixWalk(rightChild, outMatrices, skeleton, localQuats, scale);
        }
    }
}

extern "C" uint32_t iosgluCreateObject(uint32_t partition);
extern "C" void iosgluAddCylinderObject(uint32_t obj, int32_t a1, int32_t a2, float f12, float f13, float f14);
extern "C" void iosgluAddLineCylinderObject(uint32_t obj, int32_t a1, int32_t a2, float f12, float f13, float f14);

// Exact port of InitDebugMotion (PREVIEW MANAGER 0x40233AD8)
// UPGRADED: mods -- InitDebugMotion is hookable
inline void InitDebugMotion(uint32_t partition) {
    AOM_MOD_HOOK(InitDebugMotion, partition);
    uint32_t* const dbgObjs = &debugMotionObjs();  // sect13 + 0x1688
    const float thin = 0.00999999977648258f;       // 0x3C23D70A
    const float len = 1.0f;                        // 0x3F800000

    dbgObjs[0] = iosgluCreateObject(partition);                  // jal @0x40233af8
    iosgluAddCylinderObject(dbgObjs[0], 3, 1, thin, thin, len);  // jal @0x40233b2c

    dbgObjs[1] = iosgluCreateObject(partition);                  // jal @0x40233b34
    iosgluAddCylinderObject(dbgObjs[1], 4, 1, thin, thin, len);  // jal @0x40233b54

    dbgObjs[2] = iosgluCreateObject(partition);                      // jal @0x40233b5c
    iosgluAddLineCylinderObject(dbgObjs[2], 4, 1, thin, thin, len);  // j   @0x40233b94 (tail)
}

// Exact port of GetMotionDirectResourceNodeQuaternionPosFloatFrame (RETAIL MANAGER 0x40237CF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40233E30 -- keyframes indexed by the found slot, a one-frame motion wraps to the fraction
// UPGRADED: mods -- GetMotionDirectResourceNodeQuaternionPosFloatFrame is hookable
inline int
GetMotionDirectResourceNodeQuaternionPosFloatFrame(uint8_t* outQuat,     // a0 (s5): output final quaternion (16 bytes)
                                                   uint8_t* outPos,      // a1 (s4): output final position (16 bytes)
                                                   uint8_t* motionRes,   // a2 (s1): motion resource structure
                                                   uint8_t* nodeStruct,  // a3 (s0): node data structure
                                                   uint32_t flags,       // stack+0xa0 (t0): control flags
                                                   float frame)          // f12 (f20): floating-point frame number
{
    AOM_MOD_HOOK(GetMotionDirectResourceNodeQuaternionPosFloatFrame, outQuat, outPos, motionRes, nodeStruct, flags,
                 frame);
    using namespace vu0;

    // Stack frame (160 bytes)
    uint8_t stackLocal[160];
    uint8_t* s8_stackPtr = stackLocal;

    // Validate flags: must be positive and have bit 16 set
    if ((int32_t)flags <= 0) {
        return 0;
    }
    if ((flags & ::manager::kMotionOptionNode) == 0) {
        return 0;
    }

    // Extract node ID (clear bit 16)
    uint32_t nodeId = flags & ~::manager::kMotionOptionNode;

    // Load motion resource pointers
    const SkeletonRec* const skel = reinterpret_cast<const SkeletonRec*>(motionRes);
    const AnimObjResource* const res = reinterpret_cast<const AnimObjResource*>(nodeStruct);
    uint8_t* nodeDataTable = ::kernel::ps2mem::ps2ptr<uint8_t>(skel->ikNodes);  // 40083e8c lw v1,36(s1)
    int32_t nodeCount = res->optionNodeCount;
    uint8_t* nodeIndexMap = ::kernel::ps2mem::ps2ptr<uint8_t>(res->optionNodeIds);              // 40083e9c lw a0,40(s0)
    const SkeletonNode* parentChainData = ::kernel::ps2mem::ps2ptr<SkeletonNode>(skel->nodes);  // 40083fd0 lw v1,8(s1)

    // Find node index in node map
    int32_t foundIdx = -1;
    for (int32_t i = 0; i < nodeCount; i++) {
        if (nodeIndexMap[i] == (uint8_t)nodeId) {
            foundIdx = i;
            break;
        }
    }

    if (foundIdx < 0) {
        return 0;
    }

    // Get parent chain start index
    uint32_t nodeTableOffset = nodeId << 6;  // * 64
    uint8_t* nodeTableEntry = nodeDataTable + nodeTableOffset;
    int32_t parentChainIdx = reinterpret_cast<const SkeletonOptionNode*>(nodeTableEntry)->parentId;

    // Get node flags pointer
    uint32_t nodeFlagsOffset = static_cast<uint32_t>(foundIdx) << 4;  // 40237da4: the FOUND slot (preview: nodeId)
    uint8_t* nodeFlagsBase = ::kernel::ps2mem::ps2ptr<uint8_t>(res->optionNodeData);  // 40083ee8 lw v0,28(s0)
    uint8_t* nodeFlagsEntry = nodeFlagsBase + nodeFlagsOffset;
    int16_t nodeFlags = res->frameCount;

    interpAnimKeyframe(frame,  // 0x40083f00 jal 0x4022fb70
                       reinterpret_cast<uint32_t*>(outQuat), reinterpret_cast<uint32_t*>(outPos),
                       reinterpret_cast<uint32_t*>(s8_stackPtr),
                       static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeFlagsEntry))), nodeFlags);

    // Early exit if no parent chain
    if (parentChainIdx < 0) {
        return 1;
    }

    int16_t maxFrame = res->frameCount;
    int32_t totalNodes = res->nodeCount;

    int32_t whole;
    if (maxFrame == 1) {             // 40237df4 bne a1,v1(=1)
        whole = ps2_cvt_w_s(frame);  // 40237dfc cvt.w.s / 40237e00 mfc1
    } else {
        const int32_t lastFrame = maxFrame - 1;                                          // 40237e10
        whole = lastFrame * ps2_cvt_w_s(ps2_div(frame, static_cast<float>(lastFrame)));  // 40237e24..30
    }
    float adjustedFrame = ps2_fsub(frame, static_cast<float>(whole));  // 40237e34..3c
    if (adjustedFrame == 0.0f && 0.0f < frame)
        adjustedFrame = static_cast<float>(static_cast<int32_t>(maxFrame) - 1);  // 40237e58..68

    uint8_t* quatArrayStack = static_cast<uint8_t*>(alloca(static_cast<size_t>(totalNodes) << 4));  // 0x40233f30
    GetMotionFloatFrameNoCaribration(quatArrayStack, nodeStruct, totalNodes, adjustedFrame);

    uint8_t* localQuatAccum = s8_stackPtr + 0x10;
    store(localQuatAccum, VF00);
    for (int32_t idx = parentChainIdx; idx != -1; idx = parentChainData[idx].parent)
        store(localQuatAccum, quat_mul(load(localQuatAccum), load(quatArrayStack + (idx << 4))));  // 0x40233fa4

    uint8_t* localPosAccum = s8_stackPtr + 0x20;
    store(localPosAccum, load(::ZeroPoint));  // 0x40233fe8 reloc ZeroPoint
    for (int32_t idx = parentChainIdx; idx != -1; idx = parentChainData[idx].parent) {
        const vec4f vf8 = load(localPosAccum);
        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(quatArrayStack + (idx << 4)), vf14, vf15, vf16);  // 0x40234018..4074
        vec4f acc = vmulabc_x(vf14, vf8);
        acc = vmaddabc_y(acc, vf15, vf8);
        acc = vmaddabc_z(acc, vf16, vf8);
        store(localPosAccum, vmaddbc_w(acc, VF00, vf8));
        store(localPosAccum, vadd_xyz(load(localPosAccum), load(parentChainData[idx].localOffset)));
    }

    {
        const vec4f vf8 = load(outPos);
        const vec4f vf18 = vmove_w(load(localPosAccum), VF00);
        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(localQuatAccum), vf14, vf15, vf16);  // 0x402340d0..412c
        vec4f acc = vmulabc_x(vf14, vf8);
        acc = vmaddabc_y(acc, vf15, vf8);
        acc = vmaddabc_z(acc, vf16, vf8);
        store(outPos, vmaddbc_w(acc, vf18, vf8));
    }

    store(outQuat, quat_mul(load(outQuat), load(localQuatAccum)));  // 0x40234150..4174

    return 1;
}

// Exact port of GetMotionOptionNodeNextSwitchFrameDirectResource (PREVIEW MANAGER 0x402344A0)
// UPGRADED: mods -- GetMotionOptionNodeNextSwitchFrameDirectResource is hookable
// a0 is never read here; GetMotionOptionNodeNextSwitchFrame forwards its own a0 into it unchanged.
inline float GetMotionOptionNodeNextSwitchFrameDirectResource(uint32_t motion, uint32_t optionData, int32_t nodeId,
                                                              int32_t useStartFrame, float frame) {
    AOM_MOD_HOOK(GetMotionOptionNodeNextSwitchFrameDirectResource, motion, optionData, nodeId, useStartFrame, frame);
    using ::kernel::ps2mem::ps2ptr;
    // cvt.s.w of the halved word, then add.s - an unsigned convert; folds the identical copies at
    // 0x4023466C, 0x402346C0, 0x402346F4 and 0x4023471C.
    auto u32ToFloat = [](uint32_t v) -> float {
        if (static_cast<int32_t>(v) >= 0)
            return static_cast<float>(static_cast<int32_t>(v));
        const float h = static_cast<float>(static_cast<int32_t>((v >> 1) | (v & 1u)));
        return h + h;
    };

    const int32_t count = ps2ptr<AnimObjResource>(optionData)->optionNodeCount;
    const uint32_t list = ps2ptr<AnimObjResource>(optionData)->optionNodeIds;
    int32_t index = -1;
    for (int32_t i = 0; i < count; i++) {
        if (static_cast<int32_t>(*ps2ptr<uint8_t>(list + static_cast<uint32_t>(i))) == nodeId) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return -1.0f;

    const uint32_t entry = ps2ptr<AnimObjResource>(optionData)->optionNodeData + (static_cast<uint32_t>(index) << 4);
    if (entry + 0xCu == 0)  // 0x402344FC tests the ADDRESS entry+12, not the word at it
        return -1.0f;

    const uint8_t kind = ps2ptr<AnimTrackDesc>(entry)->channelTypeBytes[0];
    if (kind == 0) {
        const uint32_t keys = static_cast<uint32_t>(ps2ptr<AnimTrackDesc>(entry)->scaleData);
        for (uint32_t p = keys; *ps2ptr<uint8_t>(p + 1u) != 0; p += 2u) {
            uint32_t v = *ps2ptr<uint8_t>(p);
            if (useStartFrame == 0)
                v += *ps2ptr<uint8_t>(p + 1u);
            const float f = static_cast<float>(static_cast<int32_t>(v));
            if (frame < f)
                return f;
        }
        uint32_t v = *ps2ptr<uint8_t>(keys);
        if (useStartFrame == 0)
            v += *ps2ptr<uint8_t>(keys + 1u);
        return static_cast<float>(static_cast<int32_t>(v));
    }
    if (kind == 1) {
        const uint32_t keys = static_cast<uint32_t>(ps2ptr<AnimTrackDesc>(entry)->scaleData);
        for (uint32_t p = keys; *ps2ptr<uint16_t>(p + 2u) != 0; p += 4u) {
            uint32_t v = *ps2ptr<uint16_t>(p);
            if (useStartFrame == 0)
                v += *ps2ptr<uint16_t>(p + 2u);
            const float f = static_cast<float>(static_cast<int32_t>(v));
            if (frame < f)
                return f;
        }
        uint32_t v = *ps2ptr<uint16_t>(keys);
        if (useStartFrame == 0)
            v += *ps2ptr<uint16_t>(keys + 2u);
        return static_cast<float>(static_cast<int32_t>(v));
    }
    if (kind == 2) {
        const uint32_t keys = static_cast<uint32_t>(ps2ptr<AnimTrackDesc>(entry)->scaleData);
        for (uint32_t p = keys; *ps2ptr<uint32_t>(p + 4u) != 0; p += 8u) {
            const uint32_t start = *ps2ptr<uint32_t>(p);
            if (useStartFrame == 0) {
                // 0x40234638: the in-loop sum converts SIGNED; the fallback below converts unsigned.
                const float f = static_cast<float>(static_cast<int32_t>(start + *ps2ptr<uint32_t>(p + 4u)));
                if (frame < f)
                    return f;
            } else {
                const float f = u32ToFloat(start);
                if (frame < f)
                    return f;
            }
        }
        uint32_t v = *ps2ptr<uint32_t>(keys);
        if (useStartFrame == 0)
            v += *ps2ptr<uint32_t>(keys + 4u);
        return u32ToFloat(v);
    }
    return -1.0f;
}

// Exact port of GetMotionOptionNodeNextSwitchFrame (PREVIEW MANAGER 0x40234740)
// UPGRADED: mods -- GetMotionOptionNodeNextSwitchFrame is hookable
inline float GetMotionOptionNodeNextSwitchFrame(uint32_t motion, const uint32_t* motionRef, int32_t nodeId,
                                                int32_t useStartFrame, float frame) {
    AOM_MOD_HOOK(GetMotionOptionNodeNextSwitchFrame, motion, motionRef, nodeId, useStartFrame, frame);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t node = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(motionRef));
    while (true) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
        uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(node - tag.back()) : 0u;
        if (base == undef)
            base = 0;
        if (ps2ptr<::kernel::SheetHeader>(base)->type.addr == ::kernel::xff_import::resolveImport("_AnimObjDef")) {
            uint32_t entry = 0;
            if (base != 0)
                entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            if (objDef->moduleObj == 0)  // 0x4023481C
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
            return GetMotionOptionNodeNextSwitchFrameDirectResource(
                motion, ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource, nodeId, useStartFrame, frame);
        }
        if (ps2ptr<::kernel::SheetHeader>(base)->type.addr != ::kernel::xff_import::resolveImport("_BlendMotionDef"))
            return 0.0f;                                                                             // 0x402348C8
        node = getBlendBaseMotion(reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(node)));  // jal 0x40233BA0
    }
}

inline uint32_t getBlendBaseMotion(const uint32_t* h);
// Exact port of GetMotionResourceOriginalFrames (PREVIEW MANAGER 0x40234ED8):
inline int32_t GetMotionResourceOriginalFrames(int32_t motionPtr) {
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t node = static_cast<uint32_t>(motionPtr);
    while (true) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
        uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(node - tag.back()) : 0u;
        if (base == undef)
            base = 0;
        if (ps2ptr<::kernel::SheetHeader>(base)->type.addr == ::kernel::xff_import::resolveImport("_AnimObjDef")) {
            uint32_t entry = 0;
            if (base != 0)
                entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            if (objDef->moduleObj == 0)  // 0x40234F90
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
            return ps2ptr<::manager::AnimObjResource>(ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource)
                ->frameCount;
        }
        if (ps2ptr<::kernel::SheetHeader>(base)->type.addr != ::kernel::xff_import::resolveImport("_BlendMotionDef"))
            return 0;                                                                                // 0x40234FF8
        node = getBlendBaseMotion(reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(node)));  // jal 0x40233BA0
    }
}
