extern int DldSysUndefSymbol;
inline void entrySyncAnim(float timeScale, int32_t parentLink, int32_t charObj, int32_t motionDef, int32_t slotId);
inline void ResetCharacterClassMotionShiftInfo(float dt, uint8_t* cc, int32_t np);
inline void FinishCharacterObjAllAdditionMotion(int32_t charObj);
inline int32_t callEntryFunc(int32_t base, int32_t arg, int32_t elem);  // motion/call_entry_func.h
inline void forceAcceptMotionControlChange(::manager::CharacterClass* charClass, int32_t newCtrl);  // 0x40251AF0
void* getAnimObjResource(uint32_t* chainPtr);
void getMotionFloatFrameWithLimitCaribration(int32_t a, int32_t b, int32_t c, int32_t d);
void GetMotionFloatFrameWithLimitCaribration(int32_t a, int32_t b, int32_t c, int32_t d);
inline int GetScalableTurnQuaternionArray(float* quatBuf, uint8_t* arrayData, void* resRef, uint32_t count, float frame,
                                          float scale);
inline void GetCharacterClassBaseQ(float* outQ, const float* motionNodes, const ::manager::CharacterClass* charClass);
inline void GetMotionFloatFrame(uint32_t out, uint32_t motionRes, uint32_t chainData, float frame);
inline void getMotionFloatFrame(uint8_t* out, void* resource, uint32_t boneCount, float frame);
inline void GetCharacterClassMotionFrontDirection(float* out, int32_t cc);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

// Exact port of character_motchange_adjustrootrot (RETAIL MANAGER 0x40255FE8)
// Retail factors out the root-rotation fix-up that preview inlined in startMotionTransition.
inline void character_motchange_adjustrootrot(float frame, uint8_t* cc, int32_t nextMotion, int32_t curMotion,
                                              const float* baseQ) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    // s8 frame (0x70 bytes) above the alloca'd node array; low-4GB so the callees' 32-bit words hold.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(16 * 0x8000 + 0x70, 0x40);
    uint8_t* const fr = reinterpret_cast<uint8_t*>(s_frame + 16 * 0x8000);
    float* const fr00 = reinterpret_cast<float*>(fr + 0x00);
    float* const fr10 = reinterpret_cast<float*>(fr + 0x10);
    float* const fr20 = reinterpret_cast<float*>(fr + 0x20);
    float* const fr30 = reinterpret_cast<float*>(fr + 0x30);
    float* const fr40 = reinterpret_cast<float*>(fr + 0x40);
    float* const fr50 = reinterpret_cast<float*>(fr + 0x50);
    const uint32_t ccw = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cc));
    const uint32_t res0 = static_cast<uint32_t>(curMotion) + 0x50u;  // s0
    const int32_t kind = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(curMotion))->changeRootTurnDeg;
    const float* const rootQ = ps2ptr<float>(ccObj->layout.quatPtr.addr);

    if (kind == -1000) {
        store(fr00, VF00);
    } else {
        if (kind == 1000 && nextMotion != 0) {
            const uint32_t skel = static_cast<uint32_t>(ccObj->skeleton);  // s1
            int32_t nodes;
            if (skel != 0)
                nodes = ps2ptr<::manager::SkeletonRec>(skel)->nodeCount;
            else
                nodes =
                    ps2ptr<::manager::AnimObjResource>(
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getAnimObjResource(ps2ptr<uint32_t>(res0)))))
                        ->nodeCount;
            uint8_t* const arr = fr - (static_cast<uint32_t>(nodes) << 4);  // s3 = the alloca'd sp
            const int32_t arrW = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(arr)));
            int32_t frameBits;
            std::memcpy(&frameBits, &frame, 4);

            if (ccObj->motInterpRatio < 1.0f || res0 == 0) {
                GetCharacterClassMotionFrontDirection(fr10, static_cast<int32_t>(ccw));
                vec4f vf11 = load(rootQ);
                vf11 = vmulbc_xyz_x(vf11, vsubbc_w(VF00, VF00));
                store(fr30, vf11);
                const vec4f vf8 = load(fr10);
                vec4f vf14, vf15, vf16;
                quat_matrix_rows(load(fr30), vf14, vf15, vf16);
                vec4f acc = vmulabc_x(vf14, vf8);
                acc = vmaddabc_y(acc, vf15, vf8);
                acc = vmaddabc_z(acc, vf16, vf8);
                store(fr10, vmaddbc_w(acc, VF00, vf8));
            } else {
                if (skel != 0) {
                    GetMotionFloatFrameWithLimitCaribration(frameBits, arrW, static_cast<int32_t>(res0),
                                                            static_cast<int32_t>(skel));
                    GetScalableTurnQuaternionArray(fr30, arr, ps2ptr<void>(res0), skel, frame,
                                                   ccObj->rootTurnScaleRatio);
                } else {
                    const uint32_t r =
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getAnimObjResource(ps2ptr<uint32_t>(res0))));
                    getMotionFloatFrameWithLimitCaribration(frameBits, arrW, static_cast<int32_t>(r),
                                                            ps2ptr<AnimObjResource>(r)->nodeCount);
                }
                GetCharacterClassBaseQ(fr40, reinterpret_cast<const float*>(arr), ccObj);
                store(fr10, quat_axis_z(load(fr40)));
            }
            ::kernel::iosGetStabXZVector(fr10, fr10);

            const float nextFrame = ccObj->animation.pastAnimationFrame;
            if (skel != 0) {
                GetMotionFloatFrame(static_cast<uint32_t>(arrW), static_cast<uint32_t>(nextMotion), skel, nextFrame);
                GetScalableTurnQuaternionArray(fr40, arr, ps2ptr<void>(static_cast<uint32_t>(nextMotion)), skel,
                                               nextFrame, ccObj->rootTurnScaleRatio);
            } else {
                const uint32_t r = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                    getAnimObjResource(ps2ptr<uint32_t>(static_cast<uint32_t>(nextMotion)))));
                getMotionFloatFrame(arr, ps2ptr<void>(r), static_cast<uint32_t>(ps2ptr<AnimObjResource>(r)->nodeCount),
                                    nextFrame);
            }
            GetCharacterClassBaseQ(fr50, reinterpret_cast<const float*>(arr), ccObj);
            store(fr20, quat_axis_z(load(fr50)));
            ::kernel::iosGetStabXZVector(fr20, fr20);
            const float fA = -::kernel::iosGetATan2fExact(fr10[0], fr10[2]);
            const float fB = -::kernel::iosGetATan2fExact(fr20[0], fr20[2]);
            const int32_t turn = ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fsub(fB, fA), 32768.0f), 3.1415925f));
            const int16_t ang =
                static_cast<int16_t>(static_cast<int32_t>(0u - (static_cast<uint32_t>(turn) << 16)) >> 16);
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(fr50, ang, ::YUnitVector);
            store(fr00, quat_mul(load(fr50), load(::IdentityQuaternion)));
        } else {
            const int16_t ang = static_cast<int16_t>(
                static_cast<int32_t>(0u - (static_cast<uint32_t>((kind << 15) / 180) << 16)) >> 16);
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(fr10, ang, ::YUnitVector);
            store(fr00, quat_mul(load(fr10), load(::IdentityQuaternion)));
        }
        store(fr10, quat_mul(load(fr00), load(rootQ)));
        SetLayoutClassRootQuaternion(cc, fr10);
    }

    store(fr50, quat_mul(load(fr00), load(baseQ)));
    float* const conjQ = &ccObj->rootShiftBlendQuat[0];
    store(conjQ, vmulbc_xyz_x(load(fr50), vsubbc_w(VF00, VF00)));
    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(conjQ), vf14, vf15, vf16);
    store(fr10, vf14);
    store(fr20, vf15);
    store(fr30, vf16);
    store(fr40, VF00);
    for (const int off : {static_cast<int>(offsetof(::manager::CharacterClass, blendedCollisionSphere)),
                          static_cast<int>(offsetof(::manager::CharacterClass, memoryPosition)),
                          static_cast<int>(offsetof(::manager::CharacterClass, motionInterpRootOfs))}) {
        float* const p = reinterpret_cast<float*>(cc + off);
        const float w = p[3];
        const vec4f vf8 = load(p);
        vec4f acc = vmulabc_x(load(fr10), vf8);
        acc = vmaddabc_y(acc, load(fr20), vf8);
        acc = vmaddabc_z(acc, load(fr30), vf8);
        store(p, vmaddbc_w(acc, load(fr40), vf8));
        if (off == static_cast<int>(offsetof(::manager::CharacterClass, blendedCollisionSphere)))
            p[3] = w;
    }
}

// Exact port of SetCharacterObjDemoMotionMode (RETAIL MANAGER 0x40242C00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023E9F8 -- character class offsets; retail starts the sync anims through entrySyncAnim + callEntryFunc and, with no demo entry, re-roots the motion (adjustrootrot, shift reset, control change)
inline int32_t SetCharacterObjDemoMotionMode(float scale, int32_t obj, int32_t demoMotionEntry, int32_t quatPtr) {
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto classOf = [](int32_t o) -> ::manager::CharacterClass* {
        const uint8_t t = ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(o))->type;
        return (t == ::kernel::kScriptCharObj || t == ::kernel::kScriptLwsOrientObj)
                   ? &ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(o))->scriptCharacter20.character70
                   : nullptr;
    };

    ::manager::CharacterClass* const cObj = classOf(obj);
    if (cObj == nullptr)
        return 0;
    uint8_t* const c = reinterpret_cast<uint8_t*>(cObj);

    const int32_t mr = SetDemoMotionOrientInfo(
        reinterpret_cast<int32_t*>(&cObj->demoOrientPos[0]), demoMotionEntry,
        reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(quatPtr))));
    ReleaseCharacterClassMotSyncAnim(reinterpret_cast<char*>(ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));

    if (mr == 0) {
        const int32_t mot = static_cast<int32_t>(cObj->animation.curAnimation.addr);
        if (mot != 0)
            character_motchange_adjustrootrot(cObj->animation.animationFrame, c, cObj->defaultMotion + 0x50, mot,
                                              ::IdentityQuaternion);
        ::manager::CharacterClass* const cc2Obj = classOf(obj);
        if (cc2Obj != nullptr) {
            ::manager::CharacterClass* const c2 = cc2Obj;
            c2->demoMotionMode = 0;
            const uint32_t skel = static_cast<uint32_t>(c2->skeleton);
            std::memcpy(c2->motionInterpRootOfs, ::ZeroPoint, 16);
            if (skel)
                std::memcpy(&c2->motionInterpRootOfs[1], ps2ptr<uint8_t>(skel) + 0x14, 4);
        }
        ResetCharacterClassMotionShiftInfo(scale, c, cObj->defaultMotion);
        forceAcceptMotionControlChange(cObj, cObj->defaultControlMode);
        cObj->latestMotion = 0;
        return 0;
    }

    int32_t np = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(mr);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            np = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }
    if (np) {
        entrySyncAnim(0.0f, static_cast<int32_t>(reinterpret_cast<uintptr_t>(&cObj->motSyncAnimGroup)), obj, np, -1);
        callEntryFunc(static_cast<int32_t>(reinterpret_cast<uintptr_t>(cObj)), obj, np);
    }

    ResetCharacterClassMotionShiftInfo(scale, c, np);

    const uint32_t gp = cObj->classDef + offsetof(::manager::CharacterClassDef, gazeAddChannelDefs);
    int32_t ch = cObj->gazeAddChannelDefs;
    const ::kernel::ps2mem::BackRef<void> gtag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(gp);
    uint32_t gbase = gtag.back() != 0 ? *ps2ptr<uint32_t>(gp - gtag.back()) : 0u;
    const int32_t gCnt =
        (gbase != 0 && gbase != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(gbase)->count) : 0;
    if (gCnt) {
        gbase = gtag.back() != 0 ? *ps2ptr<uint32_t>(gp - gtag.back()) : 0u;
        int32_t gn = 0;
        if (gbase != 0 && gbase != undef)
            gn = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(gbase)->dataAdrs +
                                      gtag.index() * ps2ptr<::kernel::SheetHeader>(gbase)->type->recordSize);
        for (int32_t i = gCnt - 1; i != -1; --i) {
            InitGazeAddChannelDef(reinterpret_cast<uint32_t*>(ps2ptr<uint8_t>(static_cast<uint32_t>(ch))),
                                  static_cast<intptr_t>(gn));
            ch += 0x10;
            gn += 0x14;
        }
    }

    FinishCharacterObjAllAdditionMotion(obj);
    cObj->demoMotionMode = 1;
    cObj->motionShifted = 0;
    return 0;
}

void* CreateScriptAnimationSequence(uint8_t* seqParams);
inline void EntryScriptAnimationObjJudgeVolumeGroup(int32_t obj, uint8_t* volumeGroup);
int32_t PlayScriptAnimationSequence(int32_t animContext, int32_t cleanupObj, int32_t startFrame, int32_t mode);
inline void SetScariptAnimationObjMotSyncSlotId(int objPtr, int slotId);
inline void SetScriptAnimationObjChildEntryGroup(int objPtr, int group);

// Exact port of GetCharacterClassBaseQ (RETAIL MANAGER 0x40246060)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241C08 -- character class offsets
// out = b * a with b = *(cc+p_370) first: 40091c90 `vopmula ACC,vf12,vf11` takes vf12 = b.
// UPGRADED: mods -- GetCharacterClassBaseQ is hookable
inline void GetCharacterClassBaseQ(float* outQ, const float* motionNodes, const ::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(GetCharacterClassBaseQ, outQ, motionNodes, charClass);
    const int32_t skelRes = charClass->skeleton;
    const int32_t nodeIdx = charClass->baseNode;
    float nodeQ[4];
    const float* a = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(motionNodes) + (nodeIdx << 4));
    if (skelRes != 0) {
        const int32_t entry =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const SkeletonRec>(static_cast<uint32_t>(skelRes))->nodes) +
            (nodeIdx << 6);
        if (::kernel::ps2mem::ps2ptr<const SkeletonNode>(static_cast<uint32_t>(entry))->parent != -1) {
            GetMotionNodeBaseQuaternion(nodeQ, ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(skelRes)),
                                        motionNodes, nodeIdx);  // 40091c64
            a = nodeQ;
        }
    }
    ::vu0::store(outQ, ::vu0::quat_mul(::vu0::load(charClass->baseNodeDiffQuat),
                                       ::vu0::load(a)));  // 40091c70..40091ca0
}

// Exact port of GetCharacterClassControlDirection (PREVIEW MANAGER 0x40241f00):
// UPGRADED: mods -- GetCharacterClassControlDirection is hookable
inline void GetCharacterClassControlDirection(float* outDir, int32_t charClassRaw, const float* inputDir) {
    AOM_MOD_HOOK(GetCharacterClassControlDirection, outDir, charClassRaw, inputDir);
    ::manager::CharacterClass* const charClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClassRaw));
    const float* q = ::kernel::ps2mem::ps2ptr<const float>(  // 40091f00 lw v0,316(a1)
        charClass->layout.quatPtr.addr);
    // Build rotation matrix from quaternion then multiply by inputDir
    float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    float x2 = 2.0f * qx, y2 = 2.0f * qy, z2 = 2.0f * qz;
    float xx = qx * x2, xy = qx * y2, xz = qx * z2;
    float yy = qy * y2, yz = qy * z2, zz = qz * z2;
    float wx = qw * x2, wy = qw * y2, wz = qw * z2;
    // Matrix * inputDir
    outDir[0] = (1.0f - (yy + zz)) * inputDir[0] + (xy - wz) * inputDir[1] + (xz + wy) * inputDir[2];
    outDir[1] = (xy + wz) * inputDir[0] + (1.0f - (xx + zz)) * inputDir[1] + (yz - wx) * inputDir[2];
    outDir[2] = (xz - wy) * inputDir[0] + (yz + wx) * inputDir[1] + (1.0f - (xx + yy)) * inputDir[2];
    outDir[3] = inputDir[3];
}

void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass);  // MANAGER 0x40270260

// Exact port of UpdateCharacterClassPastGeometry (RETAIL MANAGER 0x40246910)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242460 -- character class offsets
// UPGRADED: mods -- UpdateCharacterClassPastGeometry is hookable
// The callee is HARD-WIRED, not a parameter: 0x40092478 `jal 0x40270260` is a direct call to
// UpdateLayoutClassPastGeometry (exact symbol-table entry) and a0 still holds charClass.
inline void UpdateCharacterClassPastGeometry(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(UpdateCharacterClassPastGeometry, charClass);
    // Copy current matrix (at charClass+0x138 pointer) to past position (0x4f0)
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    int32_t* srcMtx = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(charClass->layout.prevPosPtr.addr));
    std::memcpy(charClass->prevPrevPos, srcMtx, 16);

    UpdateLayoutClassPastGeometry((&charClass->layout));

    // Copy past velocity to past-past velocity
    std::memcpy(charClass->prevCollisionFinderPos, charClass->collisionFinderPos, 16);
}

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

// Exact port of SetCharacterClassRootQuaternion (RETAIL MANAGER 0x40247B40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243638 -- character class offsets
// UPGRADED: mods -- SetCharacterClassRootQuaternion is hookable
inline void SetCharacterClassRootQuaternion(uint8_t* charClass, const float* quat) {
    AOM_MOD_HOOK(SetCharacterClassRootQuaternion, charClass, quat);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    SetLayoutClassRootQuaternion(charClass,
                                 quat);  // 40093644, a0 and a1 forwarded
    ::manager::CharacterClass* const cc = charClassObj;
    // `lw` is a 4-byte load: read the PS2 pointer field as int32_t, then widen through the
    // 1:1 memory model.  An 8-byte host read here would carry +0x140 in its upper word.
    const float* matQ =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(static_cast<int32_t>(cc->layout.quatPtr.addr)));
    const float* offsetQ = &cc->rootQuatOffset[0];
    float* outQ = &cc->rootQuaternion[0];
    ::vu0::store(outQ, ::vu0::quat_mul(::vu0::load(offsetQ), ::vu0::load(matQ)));  // vf13 = vf12 (X) vf11
}

// Exact port of GetCharacterClassInitParamNbOptionNodes (RETAIL MANAGER 0x40246040)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241BE8 -- the init-param pointer is at +0x84 (preview +0x8C)
// UPGRADED: mods -- GetCharacterClassInitParamNbOptionNodes is hookable
inline int GetCharacterClassInitParamNbOptionNodes(int objPtr) {
    AOM_MOD_HOOK(GetCharacterClassInitParamNbOptionNodes, objPtr);
    int initParam = ::kernel::ps2mem::ps2ptr<::manager::CharacterObjDef>(static_cast<std::uint32_t>(objPtr))
                        ->charClassRec;  // 40246040 lw v1,132(a0)
    if (initParam == 0)
        return -1;
    return ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(
               static_cast<std::uint32_t>(
                   ::kernel::ps2mem::ps2ptr<::manager::CharClassRecord>(static_cast<std::uint32_t>(initParam))
                       ->skeleton))
        ->ikCount;
}

// Exact port of flushCharacterTwoWayLink (RETAIL MANAGER 0x402489E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402442B8 -- character class offsets; the mode is a byte and retail clears n_D91
// FlushCharacterObjImmediate hands it to DeleteAllTwoWayLink.
inline void flushCharacterTwoWayLink(int32_t obj) {
    const uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;
    ::manager::CharacterClass* const ccObj =
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
                   ->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    const int32_t cc = (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                           ? static_cast<int32_t>(reinterpret_cast<uintptr_t>(ccObj))
                           : 0;
    if (ccObj->syncPartner != 0) {
        DeleteTwoWayLink(cc + static_cast<int32_t>(offsetof(::manager::CharacterClass, syncPartnerLink)));
        ccObj->syncPartnerDemoMotionMode = 0;
        ccObj->syncMode = ::manager::kSyncModeNone;
        ccObj->syncPartner = 0;
    }
}

// Exact port of FlushCharacterObjImmediate (RETAIL MANAGER 0x40244908)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402405B0 -- character class offsets; retail unlinks the parent record n_AC0 and clears the sync byte n_D91
// UPGRADED: mods -- FlushCharacterObjImmediate is hookable
inline void FlushCharacterObjImmediate(int32_t charObj) {
    AOM_MOD_HOOK(FlushCharacterObjImmediate, charObj);
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
    ::manager::CharacterClass* ccObj =
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                   ->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    int32_t cc = (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                     ? static_cast<int32_t>(reinterpret_cast<uintptr_t>(ccObj))
                     : 0;

    if (ccObj->controlTarget != charObj) {
        ::manager::CharacterClass* const cc2 =
            (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                       ->scriptCharacter20.character70
                : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
        ::manager::CharacterClass* const cc3 =
            (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                       ->scriptCharacter20.character70
                : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
        int32_t parentObj = cc2->controlTarget;
        ::manager::CharacterClass* parentCC =
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(parentObj))
                 ->scriptCharacter20.character70;
        uint8_t parentType =
            ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(parentObj))->type;
        if (parentType != ::kernel::kScriptCharObj && parentType != ::kernel::kScriptLwsOrientObj)
            parentCC = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        parentCC->controlledTarget = parentObj;
        ChangeCharacterObjControlTarget(charObj, charObj);  // unlink operation
        cc3->controlledTarget = charObj;
    }

    int32_t prevObj = ccObj->controlledTarget;
    if (prevObj != charObj) {
        uint8_t prevType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(prevObj))->type;
        ::manager::CharacterClass* prevCC =
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(prevObj))
                 ->scriptCharacter20.character70;
        if (prevType != ::kernel::kScriptCharObj && prevType != ::kernel::kScriptLwsOrientObj)
            prevCC = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        ::manager::CharacterClass* prevCC2 =
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(prevObj))
                 ->scriptCharacter20.character70;
        if (prevType != ::kernel::kScriptCharObj && prevType != ::kernel::kScriptLwsOrientObj)
            prevCC2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        int32_t prevParent = prevCC->controlTarget;
        ::manager::CharacterClass* prevParentCC =
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(prevParent))
                 ->scriptCharacter20.character70;
        uint8_t prevParentType =
            ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(prevParent))->type;
        if (prevParentType != ::kernel::kScriptCharObj && prevParentType != ::kernel::kScriptLwsOrientObj)
            prevParentCC = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        prevParentCC->controlledTarget = prevParent;
        ChangeCharacterObjControlTarget(prevObj, prevObj);
        prevCC2->controlledTarget = prevObj;
    }

    ResetCharacterClassPositionMemoryInfo(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cc)));

    if (ccObj->xzFitSecureParent.linked != 0) {
        ccObj->xzFitSecureParent.linked = 0;
        DeleteTwoWayLink(cc + static_cast<int32_t>(offsetof(::manager::CharacterClass, xzFitSecureParent.link)));
    }

    if (ccObj->motShiftCallBackEntries != 0) {
        kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<const uint32_t>(ccObj->motShiftCallBackEntries)));
        ccObj->motShiftCallBackMaxEntry = 0;
        ccObj->motShiftCallBackEntries = 0;
    }

    if (ccObj->syncPartner != 0) {
        DeleteTwoWayLink(cc + static_cast<int32_t>(offsetof(::manager::CharacterClass, syncPartnerLink)));
        ccObj->syncMode = ::manager::kSyncModeNone;
        ccObj->syncPartner = 0;
        ccObj->syncPartnerDemoMotionMode = 0;
    }

    DeleteAllTwoWayLink(ccObj->syncModeLinks, &flushCharacterTwoWayLink);
    FlushCollisionFinder(&ccObj->collisionFinderCount);  // cleanup
    ReleaseCharacterClassMotSyncAnim(::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(charObj)));

    type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
    ccObj = (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                       ->scriptCharacter20.character70
                : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);

    int32_t count = ccObj->additionMotionCount;
    if (count > 0) {
        int32_t listBase = ccObj->additionMotions;
        for (int32_t i = 0; i < count; i++) {
            int32_t listAddr = listBase + i * 0x80;
            int32_t last = 0;
            for (int32_t o = ::kernel::isysGroupForFirst(listAddr); o != 0;
                 o = ::kernel::isysGroupForNext(o)) {  // 400907a8 / 400907cc
                last = o;
                ::kernel::isysRequestDeleteObj(o);  // 400907c0
            }
            if (last != 0)
                ::kernel::isysGroupForExit(last);       // 400907e8
            ::kernel::isysDeleteGroupAllObj(listAddr);  // 400907f4
        }
    }

    type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
    ccObj = (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                       ->scriptCharacter20.character70
                : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    cc = (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
             ? static_cast<int32_t>(reinterpret_cast<uintptr_t>(ccObj))
             : 0;
    ::kernel::isysDeleteGroupAllObj(
        cc + static_cast<int32_t>(offsetof(::manager::CharacterClass, ctrlRelationInfos)));  // 40090830

    FlushLayoutObjImmediate(charObj);       // final cleanup
    FlushJudgeVolumeObjImmediate(charObj);  // final cleanup
}

extern "C" void aomcc_motShift_execElemFunc(uint32_t ps2CodeWord, uint32_t objAddr, int32_t motionId, int32_t index,
                                            uint32_t argAddr);  // link_bridges.h

// Exact port of CallMotShiftCallBackElemLeaveFunc (PREVIEW MANAGER 0x402439B8)
// UPGRADED: mods -- CallMotShiftCallBackElemLeaveFunc is hookable
inline int32_t CallMotShiftCallBackElemLeaveFunc(const int32_t* cbArray, int32_t motionId, int32_t param3) {
    AOM_MOD_HOOK(CallMotShiftCallBackElemLeaveFunc, cbArray, motionId, param3);
    int32_t count = cbArray[0];
    const int32_t* entries = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(cbArray[1]));
    for (int32_t i = 0; i < count; i++) {
        const int32_t* entry = entries + i * 4;
        if (entry[0] == motionId && entry[2] != 0) {
            aomcc_motShift_execElemFunc(static_cast<uint32_t>(entry[2]), static_cast<uint32_t>(param3), motionId, i,
                                        static_cast<uint32_t>(entry[3]));
            return 0;
        }
    }
    return -1;
}

// Exact port of CallMotShiftCallBackElemEntryFunc (PREVIEW MANAGER 0x40243A28):
// UPGRADED: mods -- CallMotShiftCallBackElemEntryFunc is hookable
inline int32_t CallMotShiftCallBackElemEntryFunc(const int32_t* cbArray, int32_t motionId, int64_t param3) {
    AOM_MOD_HOOK(CallMotShiftCallBackElemEntryFunc, cbArray, motionId, param3);
    int32_t count = cbArray[0];
    const int32_t* entries = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(cbArray[1]));
    for (int32_t i = 0; i < count; i++) {
        const int32_t* entry = entries + i * 4;
        if (entry[0] == motionId && entry[1] != 0) {
            aomcc_motShift_execElemFunc(static_cast<uint32_t>(entry[1]), static_cast<uint32_t>(param3), motionId, i,
                                        static_cast<uint32_t>(entry[3]));
            return 0;
        }
    }
    return -1;
}

inline void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat,
                                                int32_t skelInfo);  // 0x402389A0
// INLINE forward decl of the canonical 0x40235990 port (defined later in the TU via
// motion/motion_frame_info.h) — must be inline-matching, not a block-scope extern
// (the msvc-blockscope-extern-inline trap suppresses the COMDAT).
inline int32_t GetMotionRootDirInfo(float* out, uint8_t* motionRes, float frame);

// Exact port of GetScalableTurnQuaternionArray (PREVIEW MANAGER 0x40242840):
// UPGRADED: mods -- GetScalableTurnQuaternionArray is hookable
inline int GetScalableTurnQuaternionArray(float* quatBuf, uint8_t* arrayData, void* resRef, uint32_t count, float frame,
                                          float scale) {
    AOM_MOD_HOOK(GetScalableTurnQuaternionArray, quatBuf, arrayData, resRef, count, frame, scale);
    // 1. Root direction quaternion -> quatBuf.
    if (GetMotionRootDirInfo(quatBuf, static_cast<uint8_t*>(resRef), frame) == 0) {
        quatBuf[0] = 0.0f;
        quatBuf[1] = 0.0f;
        quatBuf[2] = 0.0f;
        quatBuf[3] = 1.0f;  // identity (vf0)
        return 0;
    }

    // 2. No scaling needed.
    if (scale == 1.0f) {
        return 1;
    }

    // 3. Build the scaled-angle rotation quaternion.
    float axis[4];
    float angle =
        ::kernel::GetQuaternionAxisRotInfo(reinterpret_cast<float*>(axis), reinterpret_cast<const float*>(quatBuf));
    float angleF = angle * (scale - 1.0f) * 32768.0f / 0x1.921fb4p+1f;  // PI = 0x40490FDA
    int16_t angleQ16 = static_cast<int16_t>(static_cast<int>(angleF));

    float rotQuat[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rotQuat, static_cast<std::int16_t>(angleQ16),
                                                         reinterpret_cast<const float*>(axis));

    // Apply to the bone array.
    MultiGlobalQuaternionToRootSkeleton(reinterpret_cast<float*>(arrayData), rotQuat, static_cast<int32_t>(count));

    // Apply to quatBuf itself (Hamilton product quatBuf * rotQuat).
    const float q1x = quatBuf[0], q1y = quatBuf[1], q1z = quatBuf[2], q1w = quatBuf[3];
    const float q2x = rotQuat[0], q2y = rotQuat[1], q2z = rotQuat[2], q2w = rotQuat[3];
    quatBuf[0] = q1w * q2x + q2w * q1x + (q2y * q1z - q2z * q1y);
    quatBuf[1] = q1w * q2y + q2w * q1y + (q2z * q1x - q2x * q1z);
    quatBuf[2] = q1w * q2z + q2w * q1z + (q2x * q1y - q2y * q1x);
    float dot = q1x * q2x;  // vmul.xyzw vf13 / vaddbc.x.y / .x.z
    dot = dot + q1y * q2y;
    dot = dot + q1z * q2z;
    quatBuf[3] = q1w * q2w - dot;  // vsubbc.w.x vf13,vf13,vf13

    return 1;
}

// Canonical definition is in lighting.h; duplicate here causes C2084 because lighting.h
// is included before character_obj.h in some TU chains.

// Exact port of DebugDispCharacterStatus (PREVIEW MANAGER 0x402438E0)
// UPGRADED: mods -- DebugDispCharacterStatus is hookable
inline int32_t DebugDispCharacterStatus(int32_t charObj, int32_t nameStr) {
    AOM_MOD_HOOK(DebugDispCharacterStatus, charObj, nameStr);

    const uint8_t type =
        ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;  // lbu v1,8(a0)
    ::manager::CharacterClass* cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));  // s0 default 0
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
        cc = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                  ->scriptCharacter20.character70;  // movz s0,a2 (a0+0x90)

    if (std::strcmp(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(static_cast<int32_t>(cc->layout.name.addr))),
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(nameStr))) != 0)
        return 0;  // bnel v0,zero -> v0=0

    // 0x40247E88..0x40247F08 build two quaternion Z-rows into sp+0 and sp+16; nothing reads them.
    return 1;  // addiu v0,zero,1
}

// Exact port of GetCharacterClassCurrentAnimationPositionInfo (PREVIEW MANAGER 0x40242960):
// UPGRADED: mods -- GetCharacterClassCurrentAnimationPositionInfo is hookable
inline void GetCharacterClassCurrentAnimationPositionInfo(float* outPos, int32_t ccObj, int32_t mode) {
    AOM_MOD_HOOK(GetCharacterClassCurrentAnimationPositionInfo, outPos, ccObj, mode);
    // Exact port: reads animation position based on mode (0=int frame, 1=float frame, 2=end frame)
    const CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<CharacterClass>(static_cast<std::uint32_t>(ccObj));
    int32_t animPtr = static_cast<int32_t>(cc->animation.curAnimation.addr) + 0x50;
    if (mode == 0) {
        GetMotionRootIntFrame(reinterpret_cast<uintptr_t>(outPos), static_cast<uint32_t>(animPtr), 0);
    } else if (mode == 1) {
        float frameSpeed = cc->animation.animationFrame;
        GetMotionRootFloatFrame(frameSpeed, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(outPos)),
                                static_cast<uint64_t>(static_cast<uint32_t>(animPtr)));
    } else if (mode == 2) {
        int32_t totalFrames = ::manager::GetMotionResourceFrames(animPtr);
        GetMotionRootIntFrame(reinterpret_cast<uintptr_t>(outPos), static_cast<uint32_t>(animPtr), totalFrames);
    }
}

// Exact port of regularizeMatAry (PREVIEW MANAGER 0x40242AB8):
// UPGRADED: mods -- regularizeMatAry is hookable
//   VU0: normalizes each vec4 in an array unconditionally (no zero-length check).
//   Pattern: vmul.xyzw vf, vf, vf → vaddbc chain (x+y+z+w) → vrsqrt → vmulq
inline void regularizeMatAry(float* vecArray, int32_t count) {
    AOM_MOD_HOOK(regularizeMatAry, vecArray, count);
    using namespace vu0;
    for (int32_t i = 0; i < count; i++) {
        vec4f vf14 = load(&vecArray[i * 4]);

        // vmul.xyzw vf15, vf14, vf14 → squared components
        vec4f vf15 = vmul(vf14, vf14);

        // vaddbc chain: sum all 4 components
        vf15.x = vaddbc_y(vf15, vf15).x;  // vaddbc.x.y
        vf15.x = vaddbc_z(vf15, vf15).x;  // vaddbc.x.z
        vf15.x = vaddbc_w(vf15, vf15).x;  // vaddbc.x.w → lenSq in vf15.x

        float Q = vrsqrt(1.0f, vf15.x);

        // vmulq.xyzw vf15, vf14, Q → normalized vector
        vf15 = {vf14.x * Q, vf14.y * Q, vf14.z * Q, vf14.w * Q};

        store(&vecArray[i * 4], vf15);
    }
}

}  // namespace manager

#include "../../game_util.h"

#include "../../animation/animation.h"
#include "../../collision/collision_db.h"
#include "../../geometry/layout_class_geometry_includes.h"
#include "../../motion/motion_includes.h"
#include "../character_class_struct.h"
// === end transitional wrapper ===
