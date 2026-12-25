constexpr float STRETCH_RATIO_SCALE_F = 0.00024414063f;  // 1/4096 = 0x39800000

// Exact port of GetMotionStretchRatio (RETAIL MANAGER 0x40238F10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40235020 -- a blend motion steps to its FIRST list entry (resolved inline), not getBlendBaseMotion's flagged one
inline float GetMotionStretchRatio(int32_t motionPtr) {
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto defOf = [undef](uint32_t ref) -> uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        return base == undef ? 0u : base;
    };
    auto entryOf = [undef](uint32_t ref) -> uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0u;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };
    uint32_t node = static_cast<uint32_t>(motionPtr);
    while (true) {
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(defOf(node))->type.addr ==
            ::kernel::xff_import::resolveImport("_AnimObjDef")) {
            const uint32_t entry = entryOf(node);
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            if (objDef->moduleObj == 0)
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
            const uint32_t stretch =
                ps2ptr<::manager::AnimObjResource>(ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource)
                    ->stretchRatioBits >>
                20;
            if (stretch == 0)
                return 1.0f;
            return static_cast<float>(stretch) * STRETCH_RATIO_SCALE_F;
        }
        if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(defOf(node))->type.addr !=
            ::kernel::xff_import::resolveImport("_BlendMotionDef"))
            return 0.0f;
        node = entryOf(entryOf(node)) + 0x50u;
    }
}

extern "C" int32_t decodeAnimKeyframeQuat(float* out, int32_t type, void* motionData, int32_t frameIdx);
inline void unpackPositionData(float* outPos, std::int32_t format, float* track,
                               std::int32_t frameIdx);  // 0x4022f850

// Exact port of GetMotionOptionNodeIntFrame (PREVIEW MANAGER 0x40235540)
// UPGRADED: mods -- GetMotionOptionNodeIntFrame is hookable
inline void GetMotionOptionNodeIntFrame(int32_t outQuat, int32_t outPos, int32_t outScale, int32_t chain, int32_t node,
                                        int32_t frame) {
    AOM_MOD_HOOK(GetMotionOptionNodeIntFrame, outQuat, outPos, outScale, chain, node, frame);
    extern int32_t DldSysUndefSymbol;
    uint32_t animObjDefU = 0;
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_AnimObjDef"), animObjDefU);

    const uint32_t link = static_cast<uint32_t>(chain);
    const uint32_t word = *::kernel::ps2mem::ps2ptr<const uint32_t>(link);  // 0x40085578
    const uint32_t off = word & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t owner = off ? *::kernel::ps2mem::ps2ptr<const uint32_t>(link - off) : 0u;
    const uint32_t valid = (owner == 0 || owner == static_cast<uint32_t>(DldSysUndefSymbol)) ? 0u : owner;
    if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(valid)->type.addr != animObjDefU)
        return;  // 0x400855C0

    const uint32_t entry =
        valid == 0
            ? 0u
            : ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(valid)->dataAdrs +
                  ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(valid)->type->recordSize;  // 0x40085600..18
    const AnimObjDef* const objDef = ::kernel::ps2mem::ps2ptr<const AnimObjDef>(entry);
    if (objDef->moduleObj == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
            reinterpret_cast<const char*>(static_cast<uintptr_t>(objDef->name)));  // 0x40085638
    }
    const uint32_t rec = (static_cast<uint32_t>(node) << 4) +
                         ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(
                             ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjModule>(objDef->moduleObj)->resource)
                             ->optionNodeData;
    const ::manager::AnimTrackDesc* const r = ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(rec);

    const uint32_t posData = static_cast<uint32_t>(r->posData);
    if (posData != 0) {
        float* const pos = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(outPos));
        const float* const d = ::kernel::ps2mem::ps2ptr<const float>(posData);
        const uint8_t posType = r->channelTypeBytes[2];
        pos[3] = 1.0f;  // 0x40085670
        if (posType == 0) {
            pos[0] = d[0];
            pos[1] = d[1];
            pos[2] = d[2];
        } else if (posType == 2) {
            const int16_t* s = ::kernel::ps2mem::ps2ptr<const int16_t>(
                ::kernel::ps2mem::ps2ptr<const ::manager::AnimQuantPosKeys>(posData)->keys +
                static_cast<uint32_t>(frame) * 6u);
            const float k = 0x1.0002p-15f;  // 0x38000100
            pos[0] = static_cast<float>(s[0]) * d[1] * k + d[0];
            pos[1] = static_cast<float>(s[1]) * d[3] * k + d[2];
            pos[2] = static_cast<float>(s[2]) * d[5] * k + d[4];
        } else {
            const float* e = d + frame * 3;
            pos[0] = e[0];
            pos[1] = e[1];
            pos[2] = e[2];
        }
    }
    const uint32_t quatData = static_cast<uint32_t>(r->quatData);
    if (quatData != 0) {  // 0x40085758
        decodeAnimKeyframeQuat(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(outQuat)), r->channelTypeBytes[1],
                               ::kernel::ps2mem::ps2ptr<void>(quatData), frame);
    }
    const uint32_t scaleData = static_cast<uint32_t>(r->scaleData);
    if (scaleData != 0) {  // 0x40085770
        unpackPositionData(
            reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<uint32_t>(outScale))),
            r->channelTypeBytes[0],
            ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int>(scaleData))), frame);
    }
}

// (namespace-scope: extern "C" is illegal at block scope — MSVC C2598)
extern "C" void* getMotionRootDirInfoFloatFrame(void* outBuf, void* motionRes, float f);
inline uint32_t getBlendBaseMotion(const uint32_t* h);
// Exact port of GetMotionRootDirInfo (PREVIEW MANAGER 0x40235990)
// UPGRADED: mods -- GetMotionRootDirInfo is hookable
inline int32_t GetMotionRootDirInfo(float* out, uint8_t* resource, float frame) {
    AOM_MOD_HOOK(GetMotionRootDirInfo, out, resource, frame);
    extern int32_t DldSysUndefSymbol;
    uint32_t animObjDefU = 0, blendMotionDefU = 0;
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_AnimObjDef"), animObjDefU);
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_BlendMotionDef"), blendMotionDefU);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t chain = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(resource));
    for (;;) {
        const uint32_t header = *ps2ptr<uint32_t>(chain);
        const uint32_t off = header & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t c = off ? *ps2ptr<uint32_t>(chain - off) : 0u;
        const uint32_t cls = (c != 0 && c != sentinel) ? c : 0u;
        const uint32_t sectKind = ps2ptr<::kernel::SheetHeader>(cls)->type.addr;
        if (sectKind == animObjDefU) {
            uint32_t entry = 0;
            if (cls != 0)
                entry = ps2ptr<::kernel::SheetHeader>(c)->dataAdrs +
                        ((header >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            ps2ptr<::kernel::SheetHeader>(c)->type->recordSize;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            uint32_t subRes = objDef->moduleObj;
            if (subRes == 0) {
                // iosJumpRecoverPoint("motion address is NULL: %s", entry[0]); string cell 0x403172A0.
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
                subRes = objDef->moduleObj;
            }
            const uint32_t motionRes = ps2ptr<AnimObjModule>(subRes)->resource;
            return static_cast<int32_t>(reinterpret_cast<intptr_t>(getMotionRootDirInfoFloatFrame(
                out, reinterpret_cast<void*>(static_cast<uintptr_t>(motionRes)), frame)));
        }
        if (sectKind == blendMotionDefU) {
            chain = getBlendBaseMotion(reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(chain)));
            continue;
        }
        return 0;
    }
}

std::uint64_t sampleKeyframedQuaternion(std::uint8_t* out, std::uint8_t* descriptor, float frame);

inline uint32_t getBlendBaseMotion(const uint32_t* h);
inline std::uint64_t sampleKeyframedQuaternion(std::uint8_t* out, std::uint8_t* descriptor, float frame);
// Exact port of GetMotionColSphereInfo (PREVIEW MANAGER 0x40235C90)
// UPGRADED: mods -- GetMotionColSphereInfo is hookable
// UNRECOVERABLE: the GPR/FP interleave of the parameters.  PS2 EABI draws the two argument
// pools independently, so (void*, uint32_t*, float) and (void*, float, uint32_t*) compile to
// byte-identical PS2 code and the disassembly cannot decide between them.  CHOICE: the
// (output, chainPtr, float) order; tie-breaker is the only call site
// (character/exec_chara_geometry.h), which the host's non-independent pools force to agree
// with whatever is chosen here.
inline uint64_t GetMotionColSphereInfo(void* output, uint32_t* chainPtr, float radius) {
    AOM_MOD_HOOK(GetMotionColSphereInfo, output, chainPtr, radius);
    extern int32_t DldSysUndefSymbol;
    // Class tests are against the sect=0 runtime-linked imports (relocs: sym 1438
    // _AnimObjDef @0x40235C9C/CF8, sym 302 _BlendMotionDef @0x40235DD4/DDC), not literal 0.
    uint32_t animObjDefU = 0, blendMotionDefU = 0;
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_AnimObjDef"), animObjDefU);
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_BlendMotionDef"), blendMotionDefU);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t chain = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(chainPtr));
    for (;;) {
        const uint32_t header = *ps2ptr<uint32_t>(chain);
        const uint32_t off = header & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t c = off ? *ps2ptr<uint32_t>(chain - off) : 0u;
        const uint32_t cls = (c != 0 && c != sentinel) ? c : 0u;
        const uint32_t sectKind = ps2ptr<::kernel::SheetHeader>(cls)->type.addr;
        if (sectKind == animObjDefU) {
            uint32_t entry = 0;
            if (cls != 0)
                entry = ps2ptr<::kernel::SheetHeader>(c)->dataAdrs +
                        ((header >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            ps2ptr<::kernel::SheetHeader>(c)->type->recordSize;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
            uint32_t subRes = objDef->moduleObj;
            if (subRes == 0) {
                // iosJumpRecoverPoint("motion address is NULL: %s", entry[0]); string cell 0x403172A0.
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
                subRes = objDef->moduleObj;
            }
            const uint32_t motionRes = ps2ptr<AnimObjModule>(subRes)->resource;
            return sampleKeyframedQuaternion(reinterpret_cast<std::uint8_t*>(output),
                                             reinterpret_cast<std::uint8_t*>(static_cast<uintptr_t>(motionRes)),
                                             radius);
        }
        if (sectKind == blendMotionDefU) {
            chain = getBlendBaseMotion(reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(chain)));
            continue;
        }
        return 0;
    }
}

// Exact port of animKeyframeQuatNlerp (PREVIEW MANAGER 0x4022F618)
// Name invented: not in the binary
// UPGRADED: mods -- animKeyframeQuatNlerp is hookable
inline void animKeyframeQuatNlerp(float t, void* outQuat, const uint8_t* animData, int32_t nodeIndex, int32_t frameIdx,
                                  int32_t nextFrameIdx) {
    AOM_MOD_HOOK(animKeyframeQuatNlerp, t, outQuat, animData, nodeIndex, frameIdx, nextFrameIdx);
    using namespace vu0;

    // Per-node compression-type byte and per-node keyframe-data pointer.  The binary re-loads
    // both inside every arm (0x4007F65C/60, 0x4007F690/98, 0x4007F76C plus the 0x4007F690 delay
    // slot that reaches 0x4007F774); every load yields the same value, so they are hoisted.
    const uint8_t type = *::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(
        static_cast<int32_t>(reinterpret_cast<const AnimObjResource*>(animData)->nodeTypes) + nodeIndex));
    void* const nodeData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(
            static_cast<int32_t>(reinterpret_cast<const AnimObjResource*>(animData)->nodeRecs) + nodeIndex * 4)))));

    if (t == 0.0f) {  // 4007F628 c.eq.s / 4007F654 bc1f
        // 4007F670: a0 still holds the incoming outQuat and a3 still holds the incoming
        // frameIdx -- neither is written in this arm.
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(outQuat), type, nodeData, frameIdx);
        return;  // 4007F678
    }

    float q0[4];
    float q1[4];
    float corrected[4];
    if (t < 0.5f) {  // 4007F680/84/88 (0x3F000000) / 4007F68C
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(q0), type, nodeData,
                               frameIdx);  // 4007F6AC -> sp+0   (a3 passed through)
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(q1), type, nodeData,
                               nextFrameIdx);          // 4007F6D0 -> sp+16  (a3 = s4)
        std::memcpy(corrected, q1, sizeof corrected);  // 4007F6E0 lq 16(sp) / 4007F6F0 sq 32(sp)
        const float w = 1.0f - t;                      // 4007F6E8 sub.s f12,f0,f20 (f0 = 1.0f)

        vec4f p = vmul(load(q0), load(corrected));
        p.x = p.x + p.y;
        p.x = p.x + p.z;
        p.x = p.x + p.w;
        int32_t dotBits;
        std::memcpy(&dotBits, &p.x, 4);  // 4007F70C qmfc2 / 14 swc1 / 18 lw
        if (dotBits < 0) {               // 4007F71C bgez -- a SIGN-BIT test
            // 4007F724..4007F73C: vf6.x = 0xBF800000, vmulbc.xyzw.x -> all four lanes * -1.
            store(corrected, vmulbc_x(load(corrected), vec4f{-1.0f, 0.0f, 0.0f, 0.0f}));
        }
        // 4007F740..4007F75C.  vf7.x = w; vf8.w = vf0.w - vf7.x and vf0 IS (0,0,0,1), so
        // vf8.w = 1 - w; ACC = vf5 * vf7.x; vf9 = ACC + vf6 * vf8.w.
        const vec4f vf7{w, 0.0f, 0.0f, 0.0f};         // 4007F740/44 mfc1 t0,f12 / qmtc2
        const vec4f vf8{0.0f, 0.0f, 0.0f, 1.0f - w};  // 4007F750 vsubbc.w vf8,vf0,vf7(x)
        store(outQuat, vmaddbc_w(vmulabc_x(load(q0), vf7), load(corrected), vf8));
    } else {
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(q0), type, nodeData,
                               frameIdx);  // 4007F780 -> sp+0   (a3 passed through)
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(q1), type, nodeData,
                               nextFrameIdx);          // 4007F7A8 -> sp+16  (a3 = s4)
        std::memcpy(corrected, q0, sizeof corrected);  // 4007F7B0 lq 0(sp) / 4007F7B8 sq 32(sp)

        vec4f p = vmul(load(q1), load(corrected));  // 4007F7C4 (vf14 = lq 0(s1) = sp+16)
        p.x = p.x + p.y;                            // 4007F7C8
        p.x = p.x + p.z;                            // 4007F7CC
        p.x = p.x + p.w;                            // 4007F7D0
        int32_t dotBits;
        std::memcpy(&dotBits, &p.x, 4);  // 4007F7D4/D8/DC/E0
        if (dotBits < 0) {               // 4007F7E4 bgez
            store(corrected, vmulbc_x(load(corrected), vec4f{-1.0f, 0.0f, 0.0f, 0.0f}));
        }
        const vec4f vf7{t, 0.0f, 0.0f, 0.0f};         // 4007F808 mfc1 t0,f20 / 0C qmtc2
        const vec4f vf8{0.0f, 0.0f, 0.0f, 1.0f - t};  // 4007F818 vsubbc.w vf8,vf0,vf7(x)
        store(outQuat, vmaddbc_w(vmulabc_x(load(q1), vf7), load(corrected), vf8));
    }
}

// Exact port of walkSkeletonQuatNlerp (PREVIEW MANAGER 0x40239798)
// Name invented: not in the binary
// UPGRADED: mods -- walkSkeletonQuatNlerp is hookable
inline void walkSkeletonQuatNlerp(float t, void* outBase, const uint8_t* animData, const uint8_t* nodeTree,
                                  int32_t nodeIndex, int32_t frameIdx, int32_t nextFrameIdx) {
    AOM_MOD_HOOK(walkSkeletonQuatNlerp, t, outBase, animData, nodeTree, nodeIndex, frameIdx, nextFrameIdx);
    const ::manager::SkeletonNode* const node = &::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        reinterpret_cast<const ::manager::SkeletonRec*>(nodeTree)->nodes)[nodeIndex];  // 400897E0/E8/EC
    const int32_t sibling = node->nextSibling;                                         // 400897F0
    const int32_t child = node->firstChild;                                            // 400897F4

    if (sibling != -1) {  // 400897F8 beq v0,s7 (s7 = -1)
        // 40089800: only a3 changes; a0/a1/a2/t0/t1 and f12 are still the incoming values.
        walkSkeletonQuatNlerp(t, outBase, animData, nodeTree, sibling, frameIdx, nextFrameIdx);
    }
    if (child != -1) {                                                                         // 40089808 beq s0,s7
        walkSkeletonQuatNlerp(t, outBase, animData, nodeTree, child, frameIdx, nextFrameIdx);  // 40089824
    }
    // 4008982C..40089874: tail call, out slot = outBase + nodeIndex*0x10.
    animKeyframeQuatNlerp(t, reinterpret_cast<uint8_t*>(outBase) + (nodeIndex << 4), animData, nodeIndex, frameIdx,
                          nextFrameIdx);
}

inline int32_t GetSkeletonFocusNode(uint32_t* refAddr);

int32_t interpolateQuaternionKeyframes(float time, void* out, short* header);  // game_util/region.h

// Exact port of motionFloatFrameSkeletonFocus (RETAIL MANAGER 0x40239DB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40235E10 -- one-frame wrap, hdr+4 bits 20.. rate scale, root quaternion composed onto the focus node
// UPGRADED: mods -- motionFloatFrameSkeletonFocus is hookable
inline void motionFloatFrameSkeletonFocus(float frame, uint64_t outVec, int32_t entryPtr, uint64_t nodeTreeAddr) {
    AOM_MOD_HOOK(motionFloatFrameSkeletonFocus, frame, outVec, entryPtr, nodeTreeAddr);
    extern int32_t DldSysUndefSymbol;
    const int32_t sentinel = DldSysUndefSymbol;

    const uint32_t linkMask = ::kernel::ps2mem::kBackRefOffsetMask;
    float rate = 1.0f;  // f22
    int32_t loopIndex = 0;
    alignas(16) float rootQuat[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // sp+0

    uint8_t* const outBase = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(outVec));
    uint8_t* const nodeTree = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(nodeTreeAddr));
    uint8_t* link = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entryPtr));  // s8
    const ::manager::SkeletonRec* const skel = reinterpret_cast<const ::manager::SkeletonRec*>(nodeTree);

    auto resolve = [&](uint8_t* ref) -> int32_t {
        const uint32_t word = *reinterpret_cast<uint32_t*>(ref);
        const uint32_t off = word & linkMask;
        const int32_t owner = (off == 0) ? 0 : *reinterpret_cast<int32_t*>(ref - off);
        if (owner == 0 || owner == sentinel)
            return 0;
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner));
        const int32_t stride = static_cast<int32_t>(sheet->type->recordSize);
        return static_cast<int32_t>(sheet->dataAdrs) +
               static_cast<int32_t>((word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                    ::kernel::ps2mem::kBackRefIndexMask) *
                   stride;
    };
    // hdr+4 bits 20..31 as an unsigned x.12 scale; 0 reads as 1.0 (40239fec..4023a02c).
    auto hdrScale = [](uint32_t w) -> float {
        const uint32_t v = w >> 20;
        if (v == 0)
            return 1.0f;
        return ::vu0::ps2_fmul(static_cast<float>(v), 0x1.0p-12f);
    };
    // A one-frame track wraps by its integer part (40239f1c / 4023a0e0).
    auto wrap = [](float x, int32_t frames) -> float {
        if (frames == 1)
            return ::vu0::ps2_fsub(x, static_cast<float>(::vu0::ps2_cvt_w_s(x)));
        const int32_t span = frames - 1;
        return ::vu0::ps2_fsub(
            x, static_cast<float>(span * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(x, static_cast<float>(span)))));
    };

    for (;;) {
        const int32_t entry = resolve(link);
        if (entry == 0)
            break;
        const int32_t resource = resolve(reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(entry + offsetof(::manager::MotionKind, ref50)))));

        const ::manager::AnimObjDef* const resourceDef =
            ::kernel::ps2mem::ps2ptr<::manager::AnimObjDef>(static_cast<uint32_t>(resource));
        int32_t motion = static_cast<int32_t>(resourceDef->moduleObj);
        if (motion == 0) {
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                reinterpret_cast<const char*>(static_cast<uintptr_t>(resourceDef->name)));
            motion = static_cast<int32_t>(resourceDef->moduleObj);
        }
        uint8_t* const hdr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::manager::AnimObjModule>(static_cast<uint32_t>(motion))->resource));
        const ::manager::AnimObjResource* const hdrRes = reinterpret_cast<const ::manager::AnimObjResource*>(hdr);
        const int32_t focus = GetSkeletonFocusNode(
            reinterpret_cast<uint32_t*>(&reinterpret_cast<::manager::BlendMotionDef*>(link)->skelFocusRef));
        const int32_t frames = static_cast<int32_t>(hdrRes->frameCount);

        if (loopIndex == 0) {
            const int32_t nodeCount = skel->nodeCount;
            float t = wrap(frame, frames);
            if (t == 0.0f && 0.0f < frame)
                t = static_cast<float>(frames - 1);
            GetMotionFloatFrameNoCaribration(outBase, hdr, static_cast<int>(nodeCount), t);
            const int32_t rateDen =
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(entry))->frameRate;
            rate = (rateDen == 0) ? 0.0f : ::vu0::ps2_div(1.0f, static_cast<float>(rateDen));
            rate = ::vu0::ps2_div(rate, hdrScale(hdrRes->stretchRatioBits));  // 4023a040
            if (interpolateQuaternionKeyframes(frame, rootQuat, reinterpret_cast<short*>(hdr)) == 0) {
                rootQuat[0] = 0.0f;  // 4023a054 sqc2 vf0
                rootQuat[1] = 0.0f;
                rootQuat[2] = 0.0f;
                rootQuat[3] = 1.0f;
            }
        } else {
            const float scale = hdrScale(hdrRes->stretchRatioBits);
            // 4023a0b0 `lwc1 f0,92(s2)` + `cvt.s.w` reads entry+0x5C as an INTEGER.
            float x = ::vu0::ps2_fmul(
                frame, static_cast<float>(
                           ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(entry))->frameRate));
            x = ::vu0::ps2_fmul(x, rate);
            x = ::vu0::ps2_fmul(x, scale);
            const bool composeRoot = ((reinterpret_cast<const ::manager::BlendMotionDef*>(link)->flags >> 1) & 1u) != 0;
            x = wrap(x, frames);
            const int32_t iFrame = ::vu0::ps2_cvt_w_s(x);
            const int32_t iNext = iFrame + 1;
            const float frac = ::vu0::ps2_fsub(x, static_cast<float>(iFrame));

            uint8_t* const focusOut = outBase + (focus << 4);
            animKeyframeQuatNlerp(frac, focusOut, hdr, focus, iFrame, iNext);

            const ::manager::SkeletonNode* const table = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(skel->nodes);
            if (composeRoot && table[focus].parent < 0) {
                float* const q = reinterpret_cast<float*>(focusOut);
                const ::vu0::vec4f r =
                    ::vu0::quat_mul(::vu0::vec4f{q[0], q[1], q[2], q[3]},
                                    ::vu0::vec4f{rootQuat[0], rootQuat[1], rootQuat[2], rootQuat[3]});  // 4023a18c..bc
                q[0] = r.x;
                q[1] = r.y;
                q[2] = r.z;
                q[3] = r.w;
            }
            const int32_t child = table[focus].firstChild;
            const int32_t childSibling = table[child].nextSibling;
            const int32_t childChild = table[child].firstChild;
            if (childSibling != -1)
                walkSkeletonQuatNlerp(frac, outBase, hdr, nodeTree, childSibling, iFrame, iNext);
            if (childChild != -1)
                walkSkeletonQuatNlerp(frac, outBase, hdr, nodeTree, childChild, iFrame, iNext);
            animKeyframeQuatNlerp(frac, outBase + (child << 4), hdr, child, iFrame, iNext);
        }

        link += 12;
        ++loopIndex;
    }
}
// ---------------------------------------------------------------------------------------------

// Exact port of GetMotionResourceFrames (PREVIEW MANAGER 0x40237528):
// UPGRADED: mods -- GetMotionResourceFrames is hookable
inline int32_t GetMotionResourceFrames(int32_t motionPtr) {
    AOM_MOD_HOOK(GetMotionResourceFrames, motionPtr);
    return GetMotionResourceOriginalFrames(motionPtr) - 1;
}

// Exact port of GetMotionNodeQuaternionPosToolCoord (PREVIEW MANAGER 0x40237548):
// UPGRADED: mods -- GetMotionNodeQuaternionPosToolCoord is hookable
inline void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags) {
    AOM_MOD_HOOK(GetMotionNodeQuaternionPosToolCoord, outQuat, outPos, obj, nodeSel, flags);
    GetMotionNodeQuaternionPosWithFlags(outQuat, outPos, nullptr, obj, nodeSel, flags);
}

// Exact port of GetMotionNodeQuaternionPos (PREVIEW MANAGER 0x40237578):
// UPGRADED: mods -- GetMotionNodeQuaternionPos is hookable

inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags) {
    AOM_MOD_HOOK(GetMotionNodeQuaternionPos, outQuat, outPos, obj, nodeId, flags);
    GetMotionNodeQuaternionPosWithFlags(outQuat, outPos, nullptr,
                                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), nodeId, flags);

    // Call 2: in-place quaternion fix-up (VU0). Takes (dst, src) quaternion pair.
    ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(outQuat), reinterpret_cast<const uint8_t*>(outQuat));
}

// Exact port of GetMotionFrame (PREVIEW MANAGER 0x40237ce0):
// UPGRADED: mods -- GetMotionFrame is hookable
inline int GetMotionFrame(float speed, float deltaTime, float* curFrame, float* totalFrame, int motionResourceAddr) {
    AOM_MOD_HOOK(GetMotionFrame, speed, deltaTime, curFrame, totalFrame, motionResourceAddr);
    int frameCount = GetMotionResourceFrames(motionResourceAddr);
    float maxFrame = static_cast<float>(frameCount);
    *curFrame += deltaTime * speed;
    *totalFrame += deltaTime * speed;
    float f = *curFrame;
    if (f >= maxFrame) {
        if (frameCount == 0) {
            *curFrame = 0.0f;
        } else if (frameCount < 0) {
            *curFrame = 0.0f;
        } else if (f > maxFrame) {
            while (f > maxFrame) {
                f -= maxFrame;
            }
            *curFrame = f;
        }
        return 1;
    }
    return 0;
}

// Exact port of GetMotionFrameWithOutsideLimit (PREVIEW MANAGER 0x40237dc8):
// UPGRADED: mods -- GetMotionFrameWithOutsideLimit is hookable
inline int GetMotionFrameWithOutsideLimit(float speed, float deltaTime, float* curFrame, float* totalFrame,
                                          int frameCount) {
    AOM_MOD_HOOK(GetMotionFrameWithOutsideLimit, speed, deltaTime, curFrame, totalFrame, frameCount);
    float maxFrame = static_cast<float>(frameCount);
    *curFrame += deltaTime * speed;
    *totalFrame += deltaTime * speed;
    float f = *curFrame;
    if (f >= maxFrame) {
        if (frameCount == 0) {
            *curFrame = 0.0f;
        } else if (frameCount < 0) {
            *curFrame = 0.0f;
        } else {
            if (f <= maxFrame)
                return 1;
            while (f > maxFrame) {
                f -= maxFrame;
            }
            *curFrame = f;
        }
        return 1;
    }
    return 0;
}

// Exact port of GetMotionBasePos (PREVIEW MANAGER 0x40238078):
// UPGRADED: mods -- GetMotionBasePos is hookable
inline void GetMotionBasePos(float* outPos, const float* parentMat, const uint8_t* skelData, const float* rootQuat) {
    AOM_MOD_HOOK(GetMotionBasePos, outPos, parentMat, skelData, rootQuat);
    using namespace vu0;

    // Build root rotation matrix from quaternion
    float q[4] = {rootQuat[0], rootQuat[1], rootQuat[2], rootQuat[3]};
    float xx = q[0] * q[0], yy = q[1] * q[1], zz = q[2] * q[2];
    float xy = q[0] * q[1], xz = q[0] * q[2], yz = q[1] * q[2];
    float wx = q[3] * q[0], wy = q[3] * q[1], wz = q[3] * q[2];

    float rotMat[16] = {1 - 2 * (yy + zz),
                        2 * (xy + wz),
                        2 * (xz - wy),
                        0,
                        2 * (xy - wz),
                        1 - 2 * (xx + zz),
                        2 * (yz + wx),
                        0,
                        2 * (xz + wy),
                        2 * (yz - wx),
                        1 - 2 * (xx + yy),
                        0,
                        0,
                        0,
                        0,
                        1};

    // Get bone position from skeleton data
    const float* bonePos = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
                               reinterpret_cast<const ::manager::SkeletonRec*>(skelData)->nodes)
                               ->localOffset;

    // Transform: outPos = parentMat * (rotMat * bonePos)
    // First: rotated = rotMat * bonePos
    float rx = rotMat[0] * bonePos[0] + rotMat[4] * bonePos[1] + rotMat[8] * bonePos[2];
    float ry = rotMat[1] * bonePos[0] + rotMat[5] * bonePos[1] + rotMat[9] * bonePos[2];
    float rz = rotMat[2] * bonePos[0] + rotMat[6] * bonePos[1] + rotMat[10] * bonePos[2];

    // Then: outPos = parentMat * rotated (affine)
    outPos[0] = parentMat[0] * rx + parentMat[4] * ry + parentMat[8] * rz + parentMat[12];
    outPos[1] = parentMat[1] * rx + parentMat[5] * ry + parentMat[9] * rz + parentMat[13];
    outPos[2] = parentMat[2] * rx + parentMat[6] * ry + parentMat[10] * rz + parentMat[14];
    outPos[3] = 1.0f;
}

// Exact port of GetMotionNodeBasePos (PREVIEW MANAGER 0x402381E0):
// UPGRADED: mods -- GetMotionNodeBasePos is hookable
inline void GetMotionNodeBasePos(float* outPos, const uint8_t* skelData, const float* quatArray, int32_t nodeIdx) {
    AOM_MOD_HOOK(GetMotionNodeBasePos, outPos, skelData, quatArray, nodeIdx);
    using namespace vu0;
    vec4f pos = {0.0f, 0.0f, 0.0f, 1.0f};
    const ::manager::SkeletonNode* const skelTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        reinterpret_cast<const ::manager::SkeletonRec*>(skelData)->nodes);
    while (nodeIdx != -1) {
        // 0x40088210..0x4008827C: the rows of R(q) combined by pos's lanes (R^T pos), w = pos.w.
        vec4f vf11 = load(&quatArray[nodeIdx * 4]);
        vec4f vf10{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
        vf12.x = VF00.x + VF00.w;
        vf12.y = VF00.y + VF00.w;
        vf12.z = VF00.z + VF00.w;
        vec4f acc = vopmula(vf11, vf12);
        {
            const vec4f t = vmadd(acc, VF00, VF00);
            vf11.x = t.x;
            vf11.y = t.y;
            vf11.z = t.z;
        }
        {
            const vec4f t = vmadd(acc, vf11, vf12);
            vf10.x = t.x;
            vf10.y = t.y;
            vf10.z = t.z;
        }
        {
            const vec4f t = vmul(vf11, vf10);
            vf13.x = t.x;
            vf13.y = t.y;
            vf13.z = t.z;
        }
        acc = vopmula(vf11, vf10);
        {
            const vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }
        {
            const vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16.x = t.x;
            vf16.y = t.y;
            vf16.z = t.z;
        }
        acc = vopmula(vf13, vf12);
        {
            const vec4f t = vmadd(acc, vf13, vf12);
            vf17.x = t.x;
            vf17.y = t.y;
            vf17.z = t.z;
        }
        acc = vopmula(vf15, vf12);
        {
            const vec4f t = vmadd(acc, VF00, VF00);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }
        {
            const vec4f t = vsub(vf12, vf17);
            vf14.x = t.x;
            vf14.y = t.y;
            vf14.z = t.z;
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        acc = vmulabc_x(vf14, pos);
        acc = vmaddabc_y(acc, vf15, pos);
        acc = vmaddabc_z(acc, vf16, pos);
        pos = vmaddbc_w(acc, VF00, pos);
        const vec4f off = load(skelTable[nodeIdx].localOffset);
        pos.x = pos.x + off.x;
        pos.y = pos.y + off.y;
        pos.z = pos.z + off.z;  // vadd.xyz
        nodeIdx = skelTable[nodeIdx].parent;
    }
    store(outPos, pos);
}

// Exact port of GetMotionNodeBaseQuaternion (PREVIEW MANAGER 0x402382C0):
// UPGRADED: mods -- GetMotionNodeBaseQuaternion is hookable
inline void GetMotionNodeBaseQuaternion(float* outQuat, const uint8_t* skelData, const float* quatArray,
                                        int32_t nodeIdx) {
    AOM_MOD_HOOK(GetMotionNodeBaseQuaternion, outQuat, skelData, quatArray, nodeIdx);
    outQuat[0] = 0.0f;
    outQuat[1] = 0.0f;
    outQuat[2] = 0.0f;
    outQuat[3] = 1.0f;
    if (nodeIdx == -1)
        return;  // 400882c8 beq a3,v0(-1)
    const ::manager::SkeletonNode* const skelTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        reinterpret_cast<const ::manager::SkeletonRec*>(skelData)->nodes);
    while (nodeIdx != -1) {
        const float* nodeQuat = &quatArray[nodeIdx * 4];  // 400882d8 addu v0,v0,a2 (idx<<4)
        // Hamilton product, accumulator (vf12) ⊗ node (vf11) -- NOT node ⊗ accumulator.
        float ax = nodeQuat[0], ay = nodeQuat[1], az = nodeQuat[2], aw = nodeQuat[3];  // vf11
        float bx = outQuat[0], by = outQuat[1], bz = outQuat[2], bw = outQuat[3];      // vf12
        // 400882fc `vopmula.xyz ACC,vf12,vf11` gives ACC.x = vf12.y*vf11.z = b.y*a.z, and
        // 40088300 `vopmsub.xyz vf16,vf11,vf12` gives vf16.x = ACC.x - vf11.y*vf12.z
        //   = b.y*a.z - a.y*b.z, i.e. cross = b x a  (accumulated x node).
        float cx = by * az - ay * bz;
        float cy = bz * ax - az * bx;
        float cz = bx * ay - ax * by;
        // 400882f4 `vmulbc.xyz.w vf14,vf12,vf11` = b.xyz*a.w ; 400882f8 `vmulbc.xyz.w
        // vf15,vf11,vf12` = a.xyz*b.w ; 40088304/40088308 vadd.xyz fold in vf16.
        outQuat[0] = aw * bx + bw * ax + cx;
        outQuat[1] = aw * by + bw * ay + cy;
        outQuat[2] = aw * bz + bw * az + cz;
        outQuat[3] = aw * bw - (ax * bx + ay * by + az * bz);
        nodeIdx = skelTable[nodeIdx].parent;
    }
}

// Exact port of GetMotionNodeParentBaseQuaternion (PREVIEW MANAGER 0x40238330):
// UPGRADED: mods -- GetMotionNodeParentBaseQuaternion is hookable
inline void GetMotionNodeParentBaseQuaternion(float* outQuat, const uint8_t* skelData, const float* quatArray,
                                              int32_t nodeIdx) {
    AOM_MOD_HOOK(GetMotionNodeParentBaseQuaternion, outQuat, skelData, quatArray, nodeIdx);
    // Get parent first, then delegate
    if (nodeIdx == -1) {
        outQuat[0] = 0.0f;
        outQuat[1] = 0.0f;
        outQuat[2] = 0.0f;
        outQuat[3] = 1.0f;
        return;
    }
    int32_t parentIdx = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
                            reinterpret_cast<const ::manager::SkeletonRec*>(skelData)->nodes)[nodeIdx]
                            .parent;
    GetMotionNodeBaseQuaternion(outQuat, skelData, quatArray, parentIdx);
}

int64_t GetCharacterClassMotionPhysicalNodeID(const ::manager::CharacterClass* charClass, int64_t nodeParam);

// Exact port of GetMotionNodeExistNodeAnimationData (PREVIEW MANAGER 0x402383b0):
// UPGRADED: mods -- GetMotionNodeExistNodeAnimationData is hookable
inline uint32_t GetMotionNodeExistNodeAnimationData(int charClassPtrRaw, int nodeId) {
    AOM_MOD_HOOK(GetMotionNodeExistNodeAnimationData, charClassPtrRaw, nodeId);
    ::manager::CharacterClass* const charClassPtr =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClassPtrRaw));
    if (nodeId < 1)
        return 1;
    if ((nodeId & ::manager::kMotionOptionNode) == 0)
        return 1;
    // Has special flag bit 16 set - check character class motion physical node ID
    const ::manager::CharacterClass* cc = charClassPtr;
    int64_t physId =
        GetCharacterClassMotionPhysicalNodeID(cc, nodeId & ~static_cast<int>(::manager::kMotionOptionNode));
    return (physId == -1) ? 1 : 0;
}

void getMotionNodeQuatIntFrame(uintptr_t out, uint32_t motionRes, int32_t frame, uint32_t count);

// Exact port of GetMotionNS_RootInfo (PREVIEW MANAGER 0x40238560)
// UPGRADED: mods -- GetMotionNS_RootInfo is hookable
inline void GetMotionNS_RootInfo(void* param1, float* out, uint8_t* nodeData, int32_t nodeIdx, float startFrame,
                                 float endFrame, float scale) {
    AOM_MOD_HOOK(GetMotionNS_RootInfo, param1, out, nodeData, nodeIdx, startFrame, endFrame, scale);
    // Resolve node entry
    const ::manager::AnimObjResource* const res = reinterpret_cast<const ::manager::AnimObjResource*>(nodeData);
    int16_t totalFrames = res->frameCount;
    const ::manager::AnimObjResourceNode* const nodeArray = reinterpret_cast<const ::manager::AnimObjResourceNode*>(
        static_cast<uintptr_t>(res->nodeRecs));  // 400885a4 lw v1,16(a2)
    int* dataPtr = reinterpret_cast<int*>(static_cast<uintptr_t>(nodeArray[nodeIdx].nodeData));  // 400885b0 lw s1,8(v1)
    float* refVec4 = reinterpret_cast<float*>(param1);

    // @0x400885b4: overwrites *param1 with the interpolated position at startFrame.
    lerpAnimPositionFromKeyframeDesc(startFrame, refVec4, dataPtr);
    // @0x400885d0: writes the delta result into *out.
    computeAnimPositionDelta(startFrame, endFrame, out, refVec4, dataPtr, totalFrames);

    // VU0 operations: scale output by scale.x component, zero w
    using namespace vu0;
    vec4f vf5 = load(out);                     // lqc2 vf5,0(s0)
    vec4f vf6 = {scale, scale, scale, scale};  // qmtc2 from f20
    vf5 = vmulbc_x(vf5, vf6);                  // vmulbc.x vf5,vf5,vf6 (broadcast x)
    store(out, vf5);                           // sqc2 vf5,0(s0)
    out[3] = 0.0f;                             // sw zero,12(s0)
}

// Exact port of GetMotionNS_RootShiftInfo (PREVIEW MANAGER 0x40238618)
// UPGRADED: mods -- GetMotionNS_RootShiftInfo is hookable
inline void GetMotionNS_RootShiftInfo(void* param1, float* out, uint8_t* nodeDataA, uint8_t* nodeDataB, int32_t nodeIdx,
                                      float startFrameA, float startFrameB, float endFrameA, float endFrameB,
                                      float scale) {
    AOM_MOD_HOOK(GetMotionNS_RootShiftInfo, param1, out, nodeDataA, nodeDataB, nodeIdx, startFrameA, startFrameB,
                 endFrameA, endFrameB, scale);
    // Resolve node entries for both sources
    const ::manager::AnimObjResource* const resA = reinterpret_cast<const ::manager::AnimObjResource*>(nodeDataA);
    const ::manager::AnimObjResource* const resB = reinterpret_cast<const ::manager::AnimObjResource*>(nodeDataB);
    int16_t totalFramesA = resA->frameCount;
    int16_t totalFramesB = resB->frameCount;
    const ::manager::AnimObjResourceNode* const nodeArrayA =
        reinterpret_cast<const ::manager::AnimObjResourceNode*>(static_cast<uintptr_t>(resA->nodeRecs));  // 40088674 lw
    const ::manager::AnimObjResourceNode* const nodeArrayB =
        reinterpret_cast<const ::manager::AnimObjResourceNode*>(static_cast<uintptr_t>(resB->nodeRecs));  // 40088678 lw
    int* dataPtrA = ::kernel::ps2mem::ps2ptr<int>(nodeArrayA[nodeIdx].nodeData);  // 40088684 lw s2,8(v0)
    int* dataPtrB = ::kernel::ps2mem::ps2ptr<int>(nodeArrayB[nodeIdx].nodeData);  // 4008868c lw s3,8(v1)
    float* refVec4 = reinterpret_cast<float*>(param1);

    // @0x40088694 / @0x400886b0: node A -- overwrites *param1 with pos-at-startFrameA,
    // then writes the node-A delta into *out.
    lerpAnimPositionFromKeyframeDesc(startFrameA, refVec4, dataPtrA);
    computeAnimPositionDelta(startFrameA, startFrameB, out, refVec4, dataPtrA, totalFramesA);

    // @0x400886c0 / @0x400886dc: node B -- interpolate into a local scratch (tempPos,
    // "sp+0"), then write the node-B delta into a second local scratch (tempBuf, "sp+16").
    float tempPos[4];
    lerpAnimPositionFromKeyframeDesc(endFrameA, tempPos, dataPtrB);
    float tempBuf[4];  // sp+16 in assembly
    computeAnimPositionDelta(endFrameA, endFrameB, tempBuf, tempPos, dataPtrB, totalFramesB);

    // VU0 operations: add nodeB result to out, scale by scale.x, zero w
    using namespace vu0;
    vec4f vf5 = load(out);
    vec4f vf6 = load(tempBuf);
    vf5 = vadd_xyz(vf5, vf6);
    store(out, vf5);
    vf5 = load(out);
    vf6 = {scale, scale, scale, scale};  // qmtc2 from f23
    vf5 = vmulbc_x(vf5, vf6);            // vmulbc.x vf5,vf5,vf6 (broadcast x)
    store(out, vf5);                     // sqc2 vf5,0(s0)
    out[3] = 0.0f;                       // sw zero,12(s0)
}

void animResourceLookupHelper(float* out, const uint8_t* desc, int32_t frameFloor, int32_t frameCeil, float frac);

// Exact port of GetMotionNS_RootDirInfo (RETAIL MANAGER 0x4023C6F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40238748 -- a one-frame motion takes the fraction instead of dividing by zero
// UPGRADED: mods -- GetMotionNS_RootDirInfo is hookable
inline void GetMotionNS_RootDirInfo(float* out, int32_t motionRes, float frame, int32_t nodeIdx) {
    AOM_MOD_HOOK(GetMotionNS_RootDirInfo, out, motionRes, frame, nodeIdx);
    const ::manager::AnimObjResource* const res =
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(motionRes));
    const int32_t frameCount = res->frameCount;  // 4023c710
    const ::manager::AnimObjResourceNode* const nodeEntry =
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResourceNode>(res->nodeRecs) + nodeIdx;  // 4023c714/1c

    int32_t whole = static_cast<int32_t>(frame);  // 4023c720 cvt.w.s / 4023c724 mfc1
    if (frameCount != 1) {                        // 4023c728 beq a2,a1(=1)
        const int32_t maxFrame = frameCount - 1;  // 4023c72c (delay slot)
        whole = maxFrame * static_cast<int32_t>(::vu0::ps2_div(frame, static_cast<float>(maxFrame)));  // 4023c740..4c
    }
    const float wrapped = frame - static_cast<float>(whole);  // 4023c750..58
    const int32_t frameIdx = static_cast<int32_t>(wrapped);   // 4023c75c/60
    const uint32_t desc = nodeEntry->nodeData;                // 4023c764
    animResourceLookupHelper(out,                             // 4023c77c j
                             reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(desc)), frameIdx, frameIdx + 1,
                             wrapped - static_cast<float>(frameIdx));
}

// Exact port of InitMotionBoolInfo (PREVIEW MANAGER 0x40238928)
// UPGRADED: mods -- InitMotionBoolInfo is hookable
inline void InitMotionBoolInfo(uint8_t* dest) {
    AOM_MOD_HOOK(InitMotionBoolInfo, dest);
    // MANAGER .data 0x40310080 (sect-6 HI16/LO16 pair, already applied in the image).
    const uint8_t* const defaults = reinterpret_cast<const uint8_t*>(&motionBoolInfoDefaults());
    const uint8_t b0 = defaults[0], b1 = defaults[1], b2 = defaults[2];
    dest[0] = b0;
    dest[1] = b1;
    dest[2] = b2;
}

// Exact port of SetMotionDynamicCallFunc (RETAIL MANAGER 0x4023C910)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40238950 -- the call pair is at +0xCC/+0xD0 (preview +0xDC/+0xE0)
// UPGRADED: mods -- SetMotionDynamicCallFunc is hookable
inline void SetMotionDynamicCallFunc(uint8_t* motionPtr, uint32_t funcPtr, uint32_t param) {
    AOM_MOD_HOOK(SetMotionDynamicCallFunc, motionPtr, funcPtr, param);
    reinterpret_cast<::manager::MotionKind*>(motionPtr)->dynamicCallParam = param;
    reinterpret_cast<::manager::MotionKind*>(motionPtr)->dynamicCallFunc = funcPtr;
}

// Exact port of GetMotionMatrixOfTargetFromRoot (RETAIL MANAGER 0x4023CA80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40238AA8 -- the resident root matrix is the retail .data cell 0x4031FA30
// UPGRADED: mods -- GetMotionMatrixOfTargetFromRoot is hookable
inline void GetMotionMatrixOfTargetFromRoot(float* outMatrices, float* outQuats, int32_t skelInfo,
                                            const float* quatArray, const float* rootPos, const float* globalScale,
                                            uint32_t targetNode) {
    AOM_MOD_HOOK(GetMotionMatrixOfTargetFromRoot, outMatrices, outQuats, skelInfo, quatArray, rootPos, globalScale,
                 targetNode);
    const int32_t target = static_cast<int32_t>(targetNode);
    if (target > 0 && (target & ::manager::kMotionOptionNode) != 0)
        return;  // blez s2 is a signed test

    namespace lane = ::vu0::detail_vu0;
    const ::vu0::vec4f vf0 = ::vu0::VF00;
    ::vu0::vec4f accum = vf0;
    kernel::Mat4 chain;
    kernel::iosUnitMatrix(chain);

    const ::manager::SkeletonNode* const skelTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skelInfo))->nodes);
    for (int32_t node = target; node != -1;) {
        const ::manager::SkeletonNode* entry = &skelTable[node];
        const float* localQuat = quatArray + node * 4;

        kernel::Mat4 local;
        {
            const ::vu0::vec4f vf12 = ::vu0::vaddbc_xyz_w(vf0, vf0);
            ::vu0::vec4f vf11 = ::vu0::load(localQuat);
            ::vu0::vec4f acc = ::vu0::vopmula(vf11, vf12);
            vf11 = ::vu0::vmove_xyz(vf11, ::vu0::vmadd_xyz(acc, vf0, vf0));
            const ::vu0::vec4f vf10 = ::vu0::vmadd_xyz(acc, vf11, vf12);
            const ::vu0::vec4f vf13 = {lane::vuMul(vf11.x, vf10.x), lane::vuMul(vf11.y, vf10.y),
                                       lane::vuMul(vf11.z, vf10.z), 0.0f};
            acc = ::vu0::vopmula(vf11, vf10);
            ::vu0::vec4f vf15 = ::vu0::vmaddbc_xyz_w(acc, vf10, vf11);
            ::vu0::vec4f vf16 = ::vu0::vmsubbc_xyz_w(acc, vf10, vf11);
            acc = ::vu0::vopmula(vf13, vf12);
            ::vu0::vec4f vf17 = ::vu0::vmadd_xyz(acc, vf13, vf12);
            acc = ::vu0::vopmula(vf15, vf12);
            vf15 = ::vu0::vmove_xyz(vf15, ::vu0::vmadd_xyz(acc, vf0, vf0));
            ::vu0::vec4f vf14 = {lane::vuSub(vf12.x, vf17.x), lane::vuSub(vf12.y, vf17.y), lane::vuSub(vf12.z, vf17.z),
                                 0.0f};
            vf17 = ::vu0::vmove_yz(vf17, vf14);
            vf14 = ::vu0::vmove_y(vf14, vf16);
            vf16 = ::vu0::vmove_y(vf16, vf15);
            vf15 = ::vu0::vmove_y(vf15, vf17);
            vf14 = ::vu0::vmove_z(vf14, vf15);
            vf15 = ::vu0::vmove_z(vf15, vf16);
            vf16 = ::vu0::vmove_z(vf16, vf17);
            ::vu0::store(&local.m[0][0], vf14);
            ::vu0::store(&local.m[1][0], vf15);
            ::vu0::store(&local.m[2][0], vf16);

            const ::vu0::vec4f vf5 = ::vu0::load(entry->localOffset);
            const ::vu0::vec4f vf6 = ::vu0::load(globalScale);
            local.m[3][0] = lane::vuMul(vf5.x, vf6.x);
            local.m[3][1] = lane::vuMul(vf5.y, vf6.y);
            local.m[3][2] = lane::vuMul(vf5.z, vf6.z);
            local.m[3][3] = vf0.w;
        }
        {  // chain := chain x local, the ACC chain at 0x40238C10
            kernel::Mat4 result;
            for (int i = 0; i < 4; i++)
                ::vu0::store(result.m[i], ::vu0::mat4_mul_vec4(::vu0::load(local.m[0]), ::vu0::load(local.m[1]),
                                                               ::vu0::load(local.m[2]), ::vu0::load(local.m[3]),
                                                               ::vu0::load(chain.m[i])));
            chain = result;
        }

        {
            const ::vu0::vec4f vf11 = ::vu0::load(localQuat);
            const ::vu0::vec4f vf12 = accum;
            ::vu0::vec4f vf13 = ::vu0::vmul(vf11, vf12);
            vf13.x = lane::vuAdd(vf13.x, vf13.y);
            vf13.x = lane::vuAdd(vf13.x, vf13.z);
            vf13.w = lane::vuSub(vf13.w, vf13.x);
            const ::vu0::vec4f vf14 = ::vu0::vmulbc_xyz_w(vf12, vf11);
            const ::vu0::vec4f vf15 = ::vu0::vmulbc_xyz_w(vf11, vf12);
            const ::vu0::vec4f vf16 = ::vu0::vopmsub(::vu0::vopmula(vf12, vf11), vf11, vf12);
            vf13 = ::vu0::vmove_xyz(vf13, ::vu0::vadd_xyz(vf14, vf15));
            vf13 = ::vu0::vadd_xyz(vf13, vf16);
            accum = vf13;
        }

        node = entry->parent;
    }

    // MANAGER .data 0x4031FA30: resident identity rows; row 3 is overwritten with rootPos.
    kernel::Mat4* const rootMatrix = motionRootMatrix();
    std::memcpy(&rootMatrix->m[3][0], rootPos, 16);
    {  // chain := chain x *rootMatrix, the ACC chain at 0x40238CD4
        kernel::Mat4 result;
        for (int i = 0; i < 4; i++)
            ::vu0::store(result.m[i], ::vu0::mat4_mul_vec4(::vu0::load(rootMatrix->m[0]), ::vu0::load(rootMatrix->m[1]),
                                                           ::vu0::load(rootMatrix->m[2]), ::vu0::load(rootMatrix->m[3]),
                                                           ::vu0::load(chain.m[i])));
        chain = result;
    }

    ::vu0::vec4f sq = ::vu0::vmul(accum, accum);
    sq.x = lane::vuAdd(sq.x, sq.y);
    sq.x = lane::vuAdd(sq.x, sq.z);
    sq.x = lane::vuAdd(sq.x, sq.w);
    accum = ::vu0::vmulq(accum, ::vu0::vrsqrt(vf0.w, sq.x));

    kernel::iosCopyMatrix(*reinterpret_cast<kernel::Mat4*>(outMatrices + target * 16), chain);
    ::vu0::store(outQuats + target * 4, accum);
}

// Exact port of GetMotionMatrixOfTargetFromParent (RETAIL MANAGER 0x4023CD70)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40238D98 -- the resident root matrix is the retail .data cell 0x4031FA30
// UPGRADED: mods -- GetMotionMatrixOfTargetFromParent is hookable
inline void GetMotionMatrixOfTargetFromParent(float* outMatrices, float* outQuats, int32_t skelInfo,
                                              const float* quatArray, const float* rootPos, const float* globalScale,
                                              uint32_t targetNode) {
    AOM_MOD_HOOK(GetMotionMatrixOfTargetFromParent, outMatrices, outQuats, skelInfo, quatArray, rootPos, globalScale,
                 targetNode);
    const int32_t idx = static_cast<int32_t>(targetNode);
    const ::manager::SkeletonNode* const node = &::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skelInfo))->nodes)[idx];
    const float* localQuat = quatArray + idx * 4;
    float* outMat = outMatrices + idx * 16;
    float* outQuat = outQuats + idx * 4;
    if (idx > 0 && (idx & ::manager::kMotionOptionNode) != 0)
        return;

    namespace lane = ::vu0::detail_vu0;
    const ::vu0::vec4f vf0 = ::vu0::VF00;
    alignas(16) float local[16];
    ::vu0::vec4f vf4;
    {
        const ::vu0::vec4f vf5 = ::vu0::load(node->localOffset);
        const ::vu0::vec4f vf6 = ::vu0::load(globalScale);
        vf4 = {lane::vuMul(vf5.x, vf6.x), lane::vuMul(vf5.y, vf6.y), lane::vuMul(vf5.z, vf6.z), vf0.w};
    }

    const ::vu0::vec4f vf12 = ::vu0::vaddbc_xyz_w(vf0, vf0);
    ::vu0::vec4f vf11 = ::vu0::load(localQuat);
    ::vu0::vec4f acc = ::vu0::vopmula(vf11, vf12);
    vf11 = ::vu0::vmove_xyz(vf11, ::vu0::vmadd_xyz(acc, vf0, vf0));
    const ::vu0::vec4f vf10 = ::vu0::vmadd_xyz(acc, vf11, vf12);
    const ::vu0::vec4f vf13 = {lane::vuMul(vf11.x, vf10.x), lane::vuMul(vf11.y, vf10.y), lane::vuMul(vf11.z, vf10.z),
                               0.0f};
    acc = ::vu0::vopmula(vf11, vf10);
    ::vu0::vec4f vf15 = ::vu0::vmaddbc_xyz_w(acc, vf10, vf11);
    ::vu0::vec4f vf16 = ::vu0::vmsubbc_xyz_w(acc, vf10, vf11);
    acc = ::vu0::vopmula(vf13, vf12);
    ::vu0::vec4f vf17 = ::vu0::vmadd_xyz(acc, vf13, vf12);
    acc = ::vu0::vopmula(vf15, vf12);
    vf15 = ::vu0::vmove_xyz(vf15, ::vu0::vmadd_xyz(acc, vf0, vf0));
    ::vu0::vec4f vf14 = {lane::vuSub(vf12.x, vf17.x), lane::vuSub(vf12.y, vf17.y), lane::vuSub(vf12.z, vf17.z), 0.0f};
    vf17 = ::vu0::vmove_yz(vf17, vf14);
    vf14 = ::vu0::vmove_y(vf14, vf16);
    vf16 = ::vu0::vmove_y(vf16, vf15);
    vf15 = ::vu0::vmove_y(vf15, vf17);
    vf14 = ::vu0::vmove_z(vf14, vf15);
    vf15 = ::vu0::vmove_z(vf15, vf16);
    vf16 = ::vu0::vmove_z(vf16, vf17);
    ::vu0::store(&local[0], vf14);
    ::vu0::store(&local[4], vf15);
    ::vu0::store(&local[8], vf16);
    ::vu0::store(&local[12], vf4);

    const int32_t parent = node->parent;
    const float* m;
    if (parent < 0) {
        // MANAGER .data 0x4031FA30: identity rows 0..2, row 3 overwritten here.
        float* rootMat = &motionRootMatrix()->m[0][0];
        std::memcpy(rootMat + 12, rootPos, 16);
        m = rootMat;
    } else {
        m = outMatrices + parent * 16;
    }
    alignas(16) float result[16];
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            float a = lane::vuMul(m[0 * 4 + j], local[i * 4 + 0]);
            a = lane::vuMadd(a, m[1 * 4 + j], local[i * 4 + 1]);
            a = lane::vuMadd(a, m[2 * 4 + j], local[i * 4 + 2]);
            result[i * 4 + j] = lane::vuMadd(a, m[3 * 4 + j], local[i * 4 + 3]);
        }
    }
    std::memcpy(outMat, result, sizeof(result));

    if (parent < 0) {
        std::memcpy(outQuat, localQuat, 16);
    } else {
        const ::vu0::vec4f qa = ::vu0::load(outQuats + parent * 4);
        const ::vu0::vec4f qb = ::vu0::load(localQuat);
        ::vu0::vec4f q = ::vu0::vmul(qa, qb);
        q.x = lane::vuAdd(q.x, q.y);
        q.x = lane::vuAdd(q.x, q.z);
        q.w = lane::vuSub(q.w, q.x);
        const ::vu0::vec4f bw = ::vu0::vmulbc_xyz_w(qb, qa);
        const ::vu0::vec4f aw = ::vu0::vmulbc_xyz_w(qa, qb);
        const ::vu0::vec4f cr = ::vu0::vopmsub(::vu0::vopmula(qb, qa), qa, qb);
        q = ::vu0::vmove_xyz(q, ::vu0::vadd_xyz(bw, aw));
        q = ::vu0::vadd_xyz(q, cr);
        ::vu0::store(outQuat, q);
    }
    {
        const ::vu0::vec4f cur = ::vu0::load(outQuat);
        ::vu0::vec4f sq = ::vu0::vmul(cur, cur);
        sq.x = lane::vuAdd(sq.x, sq.y);
        sq.x = lane::vuAdd(sq.x, sq.z);
        sq.x = lane::vuAdd(sq.x, sq.w);
        const float rq = ::vu0::vrsqrt(vf0.w, sq.x);
        ::vu0::store(outQuat, ::vu0::vmulq(cur, rq));
    }
}
