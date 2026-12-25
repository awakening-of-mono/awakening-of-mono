#include "../geometry/script_obj_def_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../camera/camera_region_struct.h"
// Exact port of calculateSkeletonBufferSize (RETAIL MANAGER 0x40274A28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026D440 -- retail setup block offsets
// UPGRADED: mods -- calculateSkeletonBufferSize is hookable
inline int32_t calculateSkeletonBufferSize(int32_t createParam) {
    AOM_MOD_HOOK(calculateSkeletonBufferSize, createParam);
    ::manager::LayoutObjCreateParam* const createParamObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<std::uint32_t>(createParam));
    bool hasData = false;

    // Check if any of the data fields are non-zero
    if (createParamObj->useSortObj != 0 || static_cast<int32_t>(createParamObj->clothModel.addr) != 0 ||
        createParamObj->shadowModel != 0 || createParamObj->model != 0) {
        hasData = true;
    }

    int32_t boneCount = createParamObj->nodeCount;
    uint32_t flags = static_cast<uint32_t>(createParamObj->matrixFlags);

    int32_t boneSize = boneCount * 0x40;  // 64 bytes per bone matrix
    int32_t bufferSize = 0;

    // Add buffer for each enabled flag (bone matrices)
    if ((flags & ::manager::kLayoutNodeWorld) != 0)
        bufferSize += boneSize;
    if ((flags & ::manager::kLayoutNodeScaled) != 0)
        bufferSize += boneSize;
    if ((flags & ::manager::kLayoutNodeInverse) != 0)
        bufferSize += boneSize;
    if ((flags & ::manager::kLayoutNodePastInverse) != 0)
        bufferSize += boneSize;
    if ((flags & ::manager::kLayoutNodeSkin) != 0)
        bufferSize += boneSize;
    if ((flags & ::manager::kLayoutNodePastToCurrent) != 0)
        bufferSize += boneSize;
    if ((flags & ::manager::kLayoutNodeCurrentToPast) != 0)
        bufferSize += boneSize;

    // Quaternion buffer (16 bytes per bone)
    if ((flags & ::manager::kLayoutNodeQuats) != 0) {
        bufferSize += boneCount * 0x10;
    }

    // Base size: 0x33 or 0xf6 depending on data presence
    int32_t headerSize = hasData ? 0x123 : 0;
    int32_t baseSize;
    if (createParamObj->useGeoDynamics != 0 || static_cast<int32_t>(createParamObj->clothModel.addr) != 0) {
        baseSize = headerSize + bufferSize + 0xf6;
    } else {
        baseSize = headerSize + bufferSize + 0x33;
    }

    // Check checkHasExtraData result - adds 0x43 if returns 1
    int32_t extraCheck = checkHasExtraData(createParam);
    if (extraCheck == 1) {
        baseSize += 0x43;
    }

    // If has vertex data at offset 0x8, add vertex buffer size
    int32_t vertexData = createParamObj->model;
    if (vertexData != 0) {
        int32_t extraVertexSize = ModelDispGetWorkSize(static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(vertexData))->entry));
        baseSize += (boneCount * 4 + (boneCount >> 6)) * 0x20 + 0x73 + extraVertexSize;
    }

    return baseSize;
}

inline void texTransRequest(int32_t, int32_t, int32_t);
// The window-state block 0x40313600:
// +0x00 texture handle, +0x10/+0x14 cursor, +0x20 the hit result written below.
// Exact port of checkMenuRegionHit (PREVIEW MANAGER 0x402cc910)
// Name invented: not in the binary
// UPGRADED: mods -- checkMenuRegionHit is hookable
inline void checkMenuRegionHit(int32_t displayModeNot2) {
    AOM_MOD_HOOK(checkMenuRegionHit, displayModeNot2);
    extern float& windowCursorX;  // 0x40313610
    extern float& windowCursorY;  // 0x40313614
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t handle = windowGetCurrentWindowHandle();                                         // 0x4011c91c
    const uint32_t win = (handle != 0) ? ps2ptr<::manager::WindowHandle>(handle)->window.addr : 0;  // 0x4011c92c
    const uint32_t regionBase =
        (win != 0) ? win + static_cast<uint32_t>(offsetof(::manager::WindowClass, frameRect)) : 0;  // movn a1,v0,v1
    menuRegionHit() = 0;                                                                            // 0x4011c948

    if (regionBase != 0 &&
        ((static_cast<int64_t>(ps2ptr<::manager::WindowClass>(win)->flags) << 0x1a) >> 0x20 & 1) != 0 &&
        ps2ptr<::manager::WindowClass>(win)->collapsed == 0) {
        // 0x4011c970..0x4011cca8: eight rectangles at regionBase+off, tested in this order.
        static const uint32_t kRect[8] = {0x80, 0xa0, 0xd0, 0xf0, 0x90, 0xb0, 0xc0, 0xe0};
        static const uint32_t kHit[8] = {3, 4, 4, 3, 1, 2, 2, 1};
        for (int i = 0; i < 8; ++i) {
            const float* const r = ps2ptr<float>(regionBase + kRect[i]);
            if (r[0] <= windowCursorX && r[1] <= windowCursorY && windowCursorX < r[0] + r[2] &&
                windowCursorY < r[1] + r[3]) {
                menuRegionHit() = kHit[i];  // 0x4011ccac
                break;
            }
        }
    }

    if (displayModeNot2 == 0)
        menuRegionHit() = 6;  // 0x4011ccbc

    const int32_t tex = reinterpret_cast<int32_t&>(windowState());  // 0x4011ccc4
    if (tex != 0) {
        texTransRequest(tex, 3, 0);  // j 0x4022c7a8
    }
}

// Exact port of GAMEUTIL_increase_yaw_region (PREVIEW MANAGER 0x40205060)
// UPGRADED: mods -- GAMEUTIL_increase_yaw_region is hookable
//   The region is centreYaw +/- width/2.  incYawWithBoundaryAndRegion takes a0 = out pointer, a1/a2 = the two
//   clip flags and a3 = the cross test; this function passes 0, 1, 1 and its own a1
//   (0x40205168..0x40205178).
inline float GAMEUTIL_increase_yaw_region(float currentYaw,   // f12
                                          float increment,    // f13
                                          float centreYaw,    // f14
                                          float width,        // f15
                                          int32_t allowCross  // a1 -> s0 -> a3
) {
    AOM_MOD_HOOK(GAMEUTIL_increase_yaw_region, currentYaw, increment, centreYaw, width, allowCross);
    const float half = width * 0.5f;  // 0x40205070
    const float absHalf = (half < 0.0f) ? -half : half;
    const bool nearZero = absHalf <= 0.0001f;  // 0x402050C0 / 0x402050D8, 0x38D1B717

    float boundA = centreYaw;
    if (!nearZero)
        boundA = normalizeAngle(centreYaw + half);  // 0x402050FC
    float boundB = centreYaw;
    if (!nearZero)
        boundB = normalizeAngle(centreYaw - half);  // 0x40205150

    return GAMEUTIL_increase_yaw_limit_extend(currentYaw, increment, boundA, boundB,
                                              nullptr,      // a0
                                              1,            // a1
                                              1,            // a2
                                              allowCross);  // a3
}

inline void setRootQuaternionDispatcher(int32_t, const float*);
// Exact port of GAMEUTIL_act_axis_rot_root_quaternion_abs (PREVIEW MANAGER 0x40204e48):
// UPGRADED: mods -- GAMEUTIL_act_axis_rot_root_quaternion_abs is hookable
inline void GAMEUTIL_act_axis_rot_root_quaternion_abs(uint8_t* object, const float* axis, float angleRad) {
    AOM_MOD_HOOK(GAMEUTIL_act_axis_rot_root_quaternion_abs, object, axis, angleRad);
    // Convert angle to PS2 rotation format: (angle * 32768.0f) / PI, truncated to int32,
    // NEGATED as an integer (40054e94 subu), then sign-truncated to int16 (sll/sra 16).
    // 0x47000000 = 32768.0f ; 0x40490FDA = 3.1415925f.
    const int32_t rot32 = static_cast<int32_t>(angleRad * 32768.0f / 3.1415925f);
    const int16_t rotFixed = static_cast<int16_t>(-rot32);

    float tempQuat[4];
    ::kernel::SetQuaternionByAxisRotate(tempQuat, axis[0], axis[1], axis[2], rotFixed);  // jal 0x4000f8b8
    setRootQuaternionDispatcher(static_cast<int32_t>(reinterpret_cast<uintptr_t>(object)), tempQuat);
}

// Exact port of mpegMalloc (PREVIEW MANAGER 0x402e49b8):
// UPGRADED: mods -- mpegMalloc is hookable
inline int32_t mpegMalloc(int32_t size) {
    AOM_MOD_HOOK(mpegMalloc, size);
    void* p = kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 128);
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(p));
}

// Exact port of InitGeometryPointer (PREVIEW MANAGER 0x402ac7b0):
// UPGRADED: mods -- InitGeometryPointer is hookable
inline void InitGeometryPointer(::manager::GeometryPointer* geoPtr) {
    AOM_MOD_HOOK(InitGeometryPointer, geoPtr);
    std::memcpy(geoPtr, InitialGeometryPointer, 0x40);  // 8x ld/sd
}

// Exact port of unpackPositionData (PREVIEW MANAGER 0x4022F850)
// Name invented: not in the binary
// UPGRADED: mods -- unpackPositionData is hookable
inline void unpackPositionData(float* outPos, int32_t format, float* track, int32_t frameIdx) {
    AOM_MOD_HOOK(unpackPositionData, outPos, format, track, frameIdx);
    outPos[3] = 1.0f;

    if (format == 2) {
        // Format 2: 11:11:10 bit packed (total 32 bits)
        // x: bits 21-31 (11 bits), y: bits 10-20 (11 bits), z: bits 0-9 (10 bits)
        // track[6] stores an address as raw float bits (PS2 mixed array layout)
        uint32_t p3_6_bits;
        std::memcpy(&p3_6_bits, &track[6], 4);
        uint32_t* data = ::kernel::ps2mem::ps2ptr<uint32_t>(p3_6_bits + static_cast<uint32_t>(frameIdx) * 4u);
        uint32_t packed = *data;

        outPos[0] = static_cast<float>(packed >> 21) * track[1] * 0.0004885198f + track[0];
        outPos[1] = static_cast<float>((packed >> 10) & 0x7ff) * track[3] * 0.0004885198f + track[2];
        outPos[2] = static_cast<float>(packed & 0x3ff) * track[5] * 0.0009775171f + track[4];
        return;
    }

    if (format < 3) {
        if (format == 0) {
            // Format 0: Direct copy (unindexed full float)
            outPos[0] = track[0];
            outPos[1] = track[1];
            outPos[2] = track[2];
            return;
        }
        // Format 1: Indexed full float (handled below)
    } else if (format == 3) {
        // Format 3: 5:6:5 bit packed (total 16 bits)
        // x: bits 11-15 (5 bits), y: bits 5-10 (6 bits), z: bits 0-4 (5 bits)
        uint32_t p3_6_bits_s;
        std::memcpy(&p3_6_bits_s, &track[6], 4);
        uint16_t* data = ::kernel::ps2mem::ps2ptr<uint16_t>(p3_6_bits_s + static_cast<uint32_t>(frameIdx) * 2u);
        uint16_t packed = *data;

        outPos[0] = static_cast<float>(packed >> 11) * track[1] * 0.032258064f + track[0];
        outPos[1] = static_cast<float>((packed >> 5) & 0x3f) * track[3] * 0.032258064f + track[2];
        outPos[2] = static_cast<float>(packed & 0x1f) * track[5] * 0.032258064f + track[4];
        return;
    }

    // Format 1 (or other): Indexed full float (3 floats per element)
    // The EE forms every row address with addu (0x40233120 / 0x402331b0), so an out-of-range frame
    // wraps inside the 32-bit PS2 space instead of leaving it.
    float* indexed = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(track)) +
                                                     static_cast<uint32_t>(frameIdx) * 12u);
    outPos[0] = indexed[0];
    outPos[1] = indexed[1];
    outPos[2] = indexed[2];
}

// decodeAnimKeyframeQuat (0x4022e1a0), body animation/anim_keyframe_decode.h.
extern "C" std::int32_t decodeAnimKeyframeQuat(float* out, std::int32_t type, void* motionData, std::int32_t frameIdx);

// Exact port of interpolateQuaternionKeyframes (RETAIL MANAGER 0x402329D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022F1B0 -- a one-frame track wraps by its integer part; the body is re-derived from the retail words
// UPGRADED: mods -- interpolateQuaternionKeyframes is hookable
// header: [0] node count, [2] frame count, +56 the keyframe type, +60 the keyframe data.
inline int32_t interpolateQuaternionKeyframes(float frame, void* outQuat, short* resource) {
    AOM_MOD_HOOK(interpolateQuaternionKeyframes, frame, outQuat, resource);
    using namespace vu0;
    const short* const hdr = resource;
    if (hdr[0] < 9)
        return 0;
    const int32_t n = hdr[2];
    const float t0 = frame;
    int32_t m;
    if (n == 1)
        m = ps2_cvt_w_s(frame);
    else
        m = (n - 1) * ps2_cvt_w_s(ps2_div(frame, static_cast<float>(n - 1)));
    float t = ps2_fsub(frame, static_cast<float>(m));
    if (t == 0.0f && 0.0f < t0)
        t = static_cast<float>(n - 1);
    const int32_t i = ps2_cvt_w_s(t);
    const float frac = ps2_fsub(t, static_cast<float>(i));
    const int32_t type = static_cast<int32_t>(reinterpret_cast<const ::manager::AnimObjResource*>(hdr)->gazeDirType);
    void* const data = reinterpret_cast<void*>(
        static_cast<uintptr_t>(reinterpret_cast<const ::manager::AnimObjResource*>(hdr)->gazeDirData));
    float* const out = static_cast<float*>(outQuat);

    if (frac == 0.0f) {
        if (data == nullptr)
            return 0;
        decodeAnimKeyframeQuat(out, type, data, i);
        return 1;
    }
    if (data == nullptr)
        return 0;
    alignas(16) float qa[4], qb[4], qc[4];  // sp+0, sp+16, sp+32
    decodeAnimKeyframeQuat(qa, type, data, i);
    decodeAnimKeyframeQuat(qb, type, data, i + 1);
    // The second key is flipped onto the first's hemisphere: the sign bit of the 4-lane dot.
    auto flipIfOpposite = [](const float* ref, float* q) {
        const vec4f p = vmul(load(ref), load(q));
        const float dot = ((p.x + p.y) + p.z) + p.w;
        if ((__builtin_bit_cast(uint32_t, dot) & 0x80000000u) != 0)
            store(q, vmulbc_x(load(q), qmtc2(-1.0f)));
    };
    if (frac < 0.5f) {
        std::memcpy(qc, qb, 16);
        flipIfOpposite(qa, qc);
        const float w = ps2_fsub(1.0f, frac);
        store(out, vmaddbc_w(vmulabc_x(load(qa), qmtc2(w)), load(qc), vsubbc_x(VF00, qmtc2(w))));
    } else {
        std::memcpy(qc, qa, 16);
        flipIfOpposite(qb, qc);
        store(out, vmaddbc_w(vmulabc_x(load(qb), qmtc2(frac)), load(qc), vsubbc_x(VF00, qmtc2(frac))));
    }
    return 1;
}

// Exact port of removeNodeFromActiveList (RETAIL MANAGER 0x40230C70), unnamed FUN_40230c70
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022D2A0 -- the node pool is the retail cell 0x4031FA04
// UPGRADED: mods -- removeNodeFromActiveList is hookable
inline void removeNodeFromActiveList(int32_t* node) {
    AOM_MOD_HOOK(removeNodeFromActiveList, node);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t n = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
    VramNode* const nObj = ps2ptr<VramNode>(n);
    VramArea* const p = &nObj->area;      // 4007d2a0 a3
    p->state = ::manager::kVramAreaFree;  // 4007d2ac
    VramNodeList* const alloc = &p->block->usedList;
    VramNodeList* const freeL = &p->block->freeList;
    const uint32_t next = p->next.addr, prev = p->prev.addr;  // 4007d2bc / 4007d2c4
    VramArea* const nextObj = ps2ptr<VramArea>(next);
    VramArea* const prevObj = ps2ptr<VramArea>(prev);
    if (alloc->head.addr == n)
        alloc->head.addr = nObj->next.addr;  // 4007d2c0..cc
    if (nObj->prev.addr != 0)
        nObj->prev->next.addr = nObj->next.addr;  // 4007d2d0..e0
    if (nObj->next.addr != 0)
        nObj->next->prev.addr = nObj->prev.addr;  // 4007d2e8..f4
    alloc->count -= 1;                            // 4007d2fc
    if (freeL->head.addr != 0)
        freeL->head->prev.addr = n;  // 4007d304 bnel
    nObj->prev.addr = 0;
    nObj->next.addr = freeL->head.addr;
    freeL->head.addr = n;
    freeL->count += 1;                                              // 4007d320..2c
    if (next != 0 && nextObj->state == ::manager::kVramAreaFree) {  // 4007d328..44
        // 4007d34c..84
        p->pageSpan = (p->pageSpan & ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanCountShift)) |
                      ((((p->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask) +
                        ((nextObj->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask)) &
                       ::manager::kVramSpanFieldMask)
                          << ::manager::kVramSpanCountShift;
        VramArea* const nx = p->next.get();
        if (nx->prev.addr != 0)
            nx->prev->next.addr = nx->next.addr;
        if (nx->next.addr != 0)
            nx->next->prev.addr = nx->prev.addr;
        {  // the merged node leaves its block's free list for the pool (4007d3b8 / 4007d4bc)
            const uint32_t m = nextObj->node.addr;
            VramNode* const mObj = ps2ptr<VramNode>(m);
            VramNodeList* const fl = &p->block->freeList;
            mObj->area.state = ::manager::kVramAreaUnused;
            if (fl->head.addr == m)
                fl->head.addr = mObj->next.addr;
            if (mObj->prev.addr != 0)
                mObj->prev->next.addr = mObj->next.addr;
            if (mObj->next.addr != 0)
                mObj->next->prev.addr = mObj->prev.addr;
            fl->count -= 1;
            if (vramFreeNodeHead() != 0)
                ps2ptr<VramNode>(vramFreeNodeHead())->prev.addr = m;
            mObj->prev.addr = 0;
            mObj->next.addr = vramFreeNodeHead();
            vramFreeNodeHead() = m;
            vramFreeNodeCount() += 1;
        }
    }
    if (prev != 0 && prevObj->state == ::manager::kVramAreaFree) {  // 4007d438..4c
        // 4007d454..88
        prevObj->pageSpan = (prevObj->pageSpan & ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanCountShift)) |
                            ((((prevObj->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask) +
                              ((p->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask)) &
                             ::manager::kVramSpanFieldMask)
                                << ::manager::kVramSpanCountShift;
        if (p->prev.addr != 0)
            p->prev->next.addr = p->next.addr;
        if (p->next.addr != 0)
            p->next->prev.addr = p->prev.addr;
        {  // the merged node leaves its block's free list for the pool (4007d3b8 / 4007d4bc)
            const uint32_t m = p->node.addr;
            VramNode* const mObj = ps2ptr<VramNode>(m);
            VramNodeList* const fl = &p->block->freeList;
            mObj->area.state = ::manager::kVramAreaUnused;
            if (fl->head.addr == m)
                fl->head.addr = mObj->next.addr;
            if (mObj->prev.addr != 0)
                mObj->prev->next.addr = mObj->next.addr;
            if (mObj->next.addr != 0)
                mObj->next->prev.addr = mObj->prev.addr;
            fl->count -= 1;
            if (vramFreeNodeHead() != 0)
                ps2ptr<VramNode>(vramFreeNodeHead())->prev.addr = m;
            mObj->prev.addr = 0;
            mObj->next.addr = vramFreeNodeHead();
            vramFreeNodeHead() = m;
            vramFreeNodeCount() += 1;
        }
    }
}

// Exact port of SetScriptCharDefaultScriptFunc (PREVIEW MANAGER 0x4028A068)
// UPGRADED: mods -- SetScriptCharDefaultScriptFunc is hookable
//   4028a068 lui v0,0x4031 / jr ra / 4028a070 sw a0,2320(v0) -> 0x40310910
//   (0x40320320 was the RETAIL cell).
//   Sets default script function pointer in global state at 0x40320320 (retail; preview was 0x40310910).
inline void SetScriptCharDefaultScriptFunc(int32_t funcPtr) {
    AOM_MOD_HOOK(SetScriptCharDefaultScriptFunc, funcPtr);
    ::scriptCharDefaultScriptFunc() = funcPtr;
}

// Exact port of get_aspect_ratio (RETAIL MANAGER 0x402EB428)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DCDD8 -- retail divides by a second global (0x40323190) after the scale
// UPGRADED: mods -- get_aspect_ratio is hookable
inline float get_aspect_ratio(uint8_t* param) {
    AOM_MOD_HOOK(get_aspect_ratio, param);
    float val = reinterpret_cast<ClipScreen*>(param)->aspectRatio;
    float scale = ::wideRatio();
    float divisor = screenSizeRatio();
    return ::vu0::ps2_div(val * scale, divisor);
}

// Exact port of ResetCollisionDebug (PREVIEW MANAGER 0x4029EE08)
// UPGRADED: mods -- ResetCollisionDebug is hookable
inline void ResetCollisionDebug() {
    AOM_MOD_HOOK(ResetCollisionDebug);
    collisionDebugIterationCount() = 0;
}

// Exact port of GetAmbientLightObjGroup (PREVIEW MANAGER 0x4027EF88)
//   4027ef88 lui v1,0x4031 / 4027ef8c lw v0,1712(v1) / jr ra / 4027ef94 addiu v0,v0,20
//   => return *(int**)0x403106B0 + 0x14 bytes.  The retail cell was the one the old banner
//   named; the canonical body is in sprite/sprite_object.h.
int* GetAmbientLightObjGroup();  // re-emit collapsed -> canonical in src/manager/sprite/sprite_object.h (disasm-RE PICK_FAITHFUL)

// Exact port of is_parent_obj_boss_camera_region (RETAIL MANAGER 0x402EA690)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC298 -- retail null-tests the region and its parent and reads the type at parent +0x8
// UPGRADED: mods -- is_parent_obj_boss_camera_region is hookable
inline bool is_parent_obj_boss_camera_region(int region) {
    AOM_MOD_HOOK(is_parent_obj_boss_camera_region, region);
    if (region == 0) {
        return false;
    }
    const int parent =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<uint32_t>(region))->resource);
    if (parent == 0) {
        return false;
    }
    return static_cast<unsigned int>(
               ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(static_cast<uint32_t>(parent))->resourceKind -
               1) < 2;
}

// Exact port of get_clip_screen (PREVIEW MANAGER 0x402dba58):
// UPGRADED: mods -- get_clip_screen is hookable
//   Loads int32 from offset +592.
inline int32_t get_clip_screen(uint8_t* base) {
    AOM_MOD_HOOK(get_clip_screen, base);
    return static_cast<int32_t>(reinterpret_cast<::manager::CameraObj*>(base)->clipScreen);
}

// Exact port of mcReqSetWaitFunc (PREVIEW MANAGER 0x402c2b20):
// UPGRADED: mods -- mcReqSetWaitFunc is hookable
inline void mcReqSetWaitFunc(int32_t value) {
    AOM_MOD_HOOK(mcReqSetWaitFunc, value);
    reinterpret_cast<int32_t&>(mcWaitFunc()) = value;  // sect13+0x67f4
}

// Exact port of get_region_type_camera_region (RETAIL MANAGER 0x402EA790)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC320 -- a region whose word +0x14 is 0 also answers -1
// UPGRADED: mods -- get_region_type_camera_region is hookable
inline int32_t get_region_type_camera_region(int32_t* ptr) {
    AOM_MOD_HOOK(get_region_type_camera_region, ptr);
    if (ptr == nullptr || ptr[5] == 0)
        return -1;
    return *ptr;
}

// Exact port of GAMEUTIL_is_yaw_dir_sandwich (PREVIEW MANAGER 0x40206A70)
// UPGRADED: mods -- GAMEUTIL_is_yaw_dir_sandwich is hookable
// The tests read lane y (sp+0x04/0x14/0x24) of cross(dir2,dir1), cross(dir2,dir3), cross(dir1,dir3).
inline int GAMEUTIL_is_yaw_dir_sandwich(const float* dir1, const float* dir2, const float* dir3) {
    AOM_MOD_HOOK(GAMEUTIL_is_yaw_dir_sandwich, dir1, dir2, dir3);
    float c21 = dir2[2] * dir1[0] - dir2[0] * dir1[2];
    float c23 = dir2[2] * dir3[0] - dir2[0] * dir3[2];
    float product = c21 * c23;
    if (!(product > 0.0f))
        return 0;
    float c13 = dir1[2] * dir3[0] - dir1[0] * dir3[2];
    product = c23 * c13;
    return (product > 0.0f) ? 1 : 0;
}

// Exact port of GAMEUTIL_is_pitch_dir_sandwich (PREVIEW MANAGER 0x40206B00)
// UPGRADED: mods -- GAMEUTIL_is_pitch_dir_sandwich is hookable
// Each direction is first projected to (d.y, 0, d.z, 0); the tests read lane y (sp+0x44/0x54/0x64)
// of cross(P2,P1), cross(P2,P3) and cross(P1,P3).
inline int GAMEUTIL_is_pitch_dir_sandwich(const float* dir1, const float* dir2, const float* dir3) {
    AOM_MOD_HOOK(GAMEUTIL_is_pitch_dir_sandwich, dir1, dir2, dir3);
    float c21 = dir2[2] * dir1[1] - dir1[2] * dir2[1];
    float c23 = dir2[2] * dir3[1] - dir3[2] * dir2[1];
    if (!(0.0f < c21 * c23))
        return 0;
    float c13 = dir1[2] * dir3[1] - dir3[2] * dir1[1];
    return (0.0f < c23 * c13) ? 1 : 0;
}

// Exact port of GetPointDistanceSquareFromUnnormalizedPlane (PREVIEW MANAGER 0x402ae048):
// UPGRADED: mods -- GetPointDistanceSquareFromUnnormalizedPlane is hookable
//   Returns (dot3(a, b) + a.w)^2 / lensq3(a).
inline float GetPointDistanceSquareFromUnnormalizedPlane(const float* a, const float* b) {
    AOM_MOD_HOOK(GetPointDistanceSquareFromUnnormalizedPlane, a, b);
    using namespace vu0;
    // The GetPointDistanceFromPlane (0x402AE0A0) chain at 0x400fe054..0x400fe064, VU0-rounded.
    const float sum =
        ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(a[0], b[0]), ps2_fmul(a[1], b[1])), ps2_fmul(a[2], b[2])), a[3]);
    // vmul.xyz / vaddbc.x.y / vaddbc.x.z at 0x400fe074..0x400fe07c.
    const float dotA = ps2_fadd(ps2_fadd(ps2_fmul(a[0], a[0]), ps2_fmul(a[1], a[1])), ps2_fmul(a[2], a[2]));
    return ::vu0::ps2_div(ps2_fmul(sum, sum), dotA);  // mul.s f0,f0,f0 ; div.s f0,f0,f1
}

// Exact port of GetPlaneFittingDiffVector (PREVIEW MANAGER 0x402ae298):
// UPGRADED: mods -- GetPlaneFittingDiffVector is hookable
//   Computes out.xyz = a * -(dot3(a, b) + a.w), then zeroes out.w.
inline void GetPlaneFittingDiffVector(float* output, const float* a, const float* b) {
    AOM_MOD_HOOK(GetPlaneFittingDiffVector, output, a, b);
    using namespace vu0;
    // The GetPointDistanceFromPlane (0x402AE0A0) chain at 0x400fe2a4..0x400fe2b4, VU0-rounded,
    // then neg.s and vmulbc.xyz.x, so a + out lands where the binary puts it.
    const float negSum =
        -ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(a[0], b[0]), ps2_fmul(a[1], b[1])), ps2_fmul(a[2], b[2])), a[3]);
    const float x = ps2_fmul(a[0], negSum);
    const float y = ps2_fmul(a[1], negSum);
    const float z = ps2_fmul(a[2], negSum);
    output[0] = x;
    output[1] = y;
    output[2] = z;
    *reinterpret_cast<uint32_t*>(output + 3) = 0;  // sw zero,12(a0) in the jr delay slot
}

// Exact port of GetPlaneFittingVector (PREVIEW MANAGER 0x402ae550):
// UPGRADED: mods -- GetPlaneFittingVector is hookable
//   Computes dot product of (a * b), negates it, then returns b + a * -dot.
//   vmul vf6, vf5, vf6 → sum components → negate → scaled add
inline void GetPlaneFittingVector(float* out, const float* a, const float* b) {
    AOM_MOD_HOOK(GetPlaneFittingVector, out, a, b);
    using namespace vu0;
    vec4f vf5 = load(::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<std::uintptr_t>(a)));
    vec4f vf6 = load(::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<std::uintptr_t>(b)));
    vec4f vf7 = vaddbc_w(VF00, VF00);  // {1,1,1,1}
    vf6 = vmul(vf5, vf6);              // component-wise multiply
    // Sum x+y+z components
    vec4f acc = vaddbc_x(VF00, vf6);  // ACC = vf6.x
    acc = vmaddabc_y(acc, vf7, vf6);  // ACC += vf7 * vf6.y
    vf6 = vmaddbc_z(acc, vf7, vf6);   // vf6 = ACC + vf7 * vf6.z = sum
    // Extract scalar, negate
    float negDot = -vf6.x;
    // Scaled add: out = b + a * -dot
    vec4f vf30;
    vf30.x = negDot;
    vec4f vf29 =
        load(::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<std::uintptr_t>(a)));  // 400fe580 lqc2 vf29,0(a1)
    vec4f vf31 = vmulbc_x(vf29, vf30);  // 400fe584 vmulbc.xyzw.x vf31,vf29,vf30 -> a * -dot
    vf29 = load(::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<std::uintptr_t>(b)));
    vf30 = vf31;
    vf31 = vf29;                  // vf31.w = b.w
    vf31 = vadd_xyz(vf29, vf30);  // w untouched
    store(out, vf31);
}

// GAMEUTIL_get_parent_object(void*) — duplicate of (0x40203da0); canonical int32_t overload at line ~9210
