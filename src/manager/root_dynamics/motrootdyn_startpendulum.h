// Body fragment included by motion/motion_includes.h inside its namespace+prelude; not standalone.

void* GetLayoutDispObjGroup();
inline int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass*, const float*, const float*);

inline ::manager::CameraObj* dynamic_cast_to_camera_obj(uint8_t* objPtr);
inline float GetShadowLength(const uint8_t* obj);
inline void modelSetMatrixTransTag(int32_t matBlockId, uint64_t* packet, intptr_t nodeCount, intptr_t hasCharClass);
int32_t charrootdyn_slidecollisionCB(uint8_t* outBuf, const uint8_t* startPos, const uint8_t* endPos,
                                     const float* offset, uint8_t* collParams, uint8_t* collFinder, void* callback,
                                     int32_t callbackParam, float radius, float slideThreshold);

inline void motrootdyn_setupPendulumWork(int32_t obj, uint8_t* charClass, const float* params);

// Exact port of motrootdyn_startpendulum (RETAIL MANAGER 0x4026BED8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402664C0 -- the pendulum work setup moved into motrootdyn_setupPendulumWork
// UPGRADED: mods -- motrootdyn_startpendulum is hookable
inline void motrootdyn_startpendulum(int32_t obj, uint8_t* state, uint8_t* thresholdObj) {
    AOM_MOD_HOOK(motrootdyn_startpendulum, obj, state, thresholdObj);
    const float* const params = reinterpret_cast<const float*>(thresholdObj);
    motrootdyn_startparentpointxzfit(obj, state, params);
    motrootdyn_setupPendulumWork(obj, state, params);
}

// Exact port of extractMotionPositionVec3 (PREVIEW MANAGER 0x4022EB20)
// Name invented: not in the binary
// UPGRADED: mods -- extractMotionPositionVec3 is hookable
inline void extractMotionPositionVec3(float* outPos, int16_t* track, int frameIdx) {
    AOM_MOD_HOOK(extractMotionPositionVec3, outPos, track, frameIdx);
    // NULL-DESCRIPTOR GUARD (1:1 model): when the motion resource chain is unresolved the
    // sampler passes a null/low descriptor (e.g. an idle char with no root-motion data).  The
    // binary always has a valid descriptor; deref'ing null crashes.  No data -> zero position.
    if (reinterpret_cast<uintptr_t>(track) < 0x10000u) {
        outPos[0] = 0.0f;
        outPos[1] = 0.0f;
        outPos[2] = 0.0f;
        outPos[3] = 1.0f;
        return;
    }
    const ::manager::AnimObjResource* const res = reinterpret_cast<const ::manager::AnimObjResource*>(track);
    if (res->version < 6) {
        // Each entry is 12 bytes (3 floats)
        uint8_t* dataPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(res->rootPosData);
        float* frameData = reinterpret_cast<float*>(dataPtr + frameIdx * 12);

        outPos[0] = frameData[0];
        outPos[1] = frameData[1];
        outPos[2] = frameData[2];
        outPos[3] = 1.0f;
    } else {
        uint16_t flags = res->rootPosFormat;
        float* dataBase = ::kernel::ps2mem::ps2ptr<float>(res->rootPosData);

        outPos[3] = 1.0f;

        if (reinterpret_cast<uintptr_t>(dataBase) < 0x10000u) {
            outPos[0] = 0.0f;
            outPos[1] = 0.0f;
            outPos[2] = 0.0f;
            return;
        }

        if ((flags & ::manager::kAnimRootPosFormatMask) == ::manager::kAnimRootPosConstant) {
            // Uncompressed format: direct vec3 copy from base
            outPos[0] = dataBase[0];
            outPos[1] = dataBase[1];
            outPos[2] = dataBase[2];
        } else if ((flags & ::manager::kAnimRootPosFormatMask) == ::manager::kAnimRootPosQuantized16) {
            // Compressed format: 16-bit shorts with scale/offset
            uint8_t* shortArray =
                ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::AnimQuantPosKeys*>(dataBase)->keys);
            // Same low-RAM-faithful guard for the packed-stream pointer: an unbound
            // (descriptor+0xc -> block whose +0x18 short-array ptr is null/low) root
            // track reads zeroed low-RAM on PS2 -> zero position; guard the host AV.
            if (reinterpret_cast<uintptr_t>(shortArray) < 0x10000u) {
                outPos[0] = 0.0f;
                outPos[1] = 0.0f;
                outPos[2] = 0.0f;
                return;
            }
            int16_t* frameShorts = reinterpret_cast<int16_t*>(shortArray + frameIdx * 6);

            // Scale constant: 1.0 / 32768.0 = 3.051851e-05
            constexpr float SCALE_FACTOR = 3.051851e-05f;

            outPos[0] = static_cast<float>(frameShorts[0]) * dataBase[1] * SCALE_FACTOR + dataBase[0];
            outPos[1] = static_cast<float>(frameShorts[1]) * dataBase[3] * SCALE_FACTOR + dataBase[2];
            outPos[2] = static_cast<float>(frameShorts[2]) * dataBase[5] * SCALE_FACTOR + dataBase[4];
        } else {
            // Other format: float array indexed by frame
            // Each frame is 12 bytes (3 floats)
            float* frameData = dataBase + frameIdx * 3;
            outPos[0] = frameData[0];
            outPos[1] = frameData[1];
            outPos[2] = frameData[2];
        }
    }
}

// Exact port of GetMotionRootFloatFrame (PREVIEW MANAGER 0x402357a0)
// UPGRADED: mods -- GetMotionRootFloatFrame is hookable
inline void GetMotionRootFloatFrame(float frame, uint64_t outAddr, uint64_t motionRef) {
    AOM_MOD_HOOK(GetMotionRootFloatFrame, frame, outAddr, motionRef);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t ref = static_cast<uint32_t>(motionRef);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);

    uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t def = (base != 0 && base != undef) ? base : 0u;
    const uint32_t kind = ps2ptr<::kernel::SheetHeader>(def)->type.addr;

    if (kind == static_cast<uint32_t>(::kernel::xff_import::resolveImport("_AnimObjDef"))) {
        base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        const uint32_t entry = (base != 0 && base != undef)
                                   ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                   : 0u;
        const ::manager::AnimObjDef* const animEntry = ps2ptr<::manager::AnimObjDef>(entry);

        if (animEntry->moduleObj == 0) {
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                animEntry->name);
        }

        uint32_t descAddr = ps2ptr<::manager::AnimObjModule>(animEntry->moduleObj)->resource;
        const int32_t iFrame = ::vu0::ps2_cvt_w_s(frame);
        float frac = frame - (float)iFrame;
        int16_t* descriptor = reinterpret_cast<int16_t*>(static_cast<uintptr_t>(descAddr));
        float* outVec = reinterpret_cast<float*>(static_cast<uintptr_t>(outAddr));

        if (frac == 0.0f) {
            extractMotionPositionVec3(outVec, descriptor, iFrame);
        } else {
            alignas(16) float curPos[4];
            alignas(16) float nextPos[4];
            extractMotionPositionVec3(curPos, descriptor, iFrame);
            extractMotionPositionVec3(nextPos, descriptor, static_cast<int32_t>(static_cast<uint32_t>(iFrame) + 1u));

            using namespace vu0;
            vec4f t = {frac, frac, frac, frac};
            float omt = 1.0f - frac;
            vec4f omtv = {omt, omt, omt, omt};
            vec4f vNext = load(nextPos);
            vec4f vCur = load(curPos);
            vec4f acc = vmulabc_x(vNext, t);
            acc = vmaddabc_x(acc, vCur, omtv);
            store(outVec, acc);
        }

        *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(outAddr) + 0xc) = 0x3f800000;

    } else {
        base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        def = (base != 0 && base != undef) ? base : 0u;
        if (ps2ptr<::kernel::SheetHeader>(def)->type.addr ==
            static_cast<uint32_t>(::kernel::xff_import::resolveImport("_BlendMotionDef"))) {
            uint64_t baseMotion = static_cast<uint64_t>(
                static_cast<uint32_t>(getBlendBaseMotion(reinterpret_cast<uint32_t*>(motionRef))));
            GetMotionRootFloatFrame(frame, outAddr, baseMotion);
        }
    }
}

// Exact port of PredictMotionGeometryPotential (PREVIEW MANAGER 0x40243008)
// UPGRADED: mods -- PredictMotionGeometryPotential is hookable
// UNRECOVERABLE: the ARGUMENT ORDER between the three pointers and the two floats.  PS2 EABI
// draws GPR and FP argument registers from independent pools, so (ptr,ptr,ptr,float,float) and
// any interleaving compile to identical PS2 code.  CHOICE: pointers first, then frameA, frameB —
// identical to the WithScaleElem twin's already-settled spelling, so the two stay comparable.
inline void PredictMotionGeometryPotential(uint8_t* outQuat, uint8_t* outPos, uint8_t* motionData, float frameA,
                                           float frameB) {
    AOM_MOD_HOOK(PredictMotionGeometryPotential, outQuat, outPos, motionData, frameA, frameB);
    using namespace vu0;

    uint8_t* motionRes = motionData + 0x50;

    alignas(16) float sp0[4];            // root float-frame @ frameA
    alignas(16) float sp10[4];           // root float-frame @ frameB
    alignas(16) float rootDirInfo32[4];  // root dir-info @ frameA
    alignas(16) float rootDirInfo48[4];  // root dir-info @ frameB

    float f22 = frameA;  // 40093028 mov.s f22,f12
    float f21 = frameB;  // 40093030 mov.s f21,f13

    // 40093044: count, then 4009305C/40093070 mtc1 v0,f20 ; cvt.s.w f20,f20.
    const int32_t count =
        ::manager::GetMotionResourceFrames(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(motionRes)));
    const float frameCount = static_cast<float>(count);

    bool constantStore = false;
    if (f22 < 0.0f) {
        f22 = 0.0f;  // 40093068 (delay of the unconditional beq)
    } else if (frameCount < f22) {
        constantStore = true;  // 4009307C bc1t -> 0x40093114
    }

    if (!constantStore) {
        // 40093084 / 400930A0: sample the frameA end.
        GetMotionRootFloatFrame(f22, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(sp0)),
                                static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(motionRes)));
        if (GetMotionRootDirInfo(rootDirInfo32, motionRes, f22) == 0) {
            store(rootDirInfo32, VF00);  // 400930B0 sqc2 vf0,0(sp+32)
        }

        // 400930BC-400930D4: clamp frameB (the sole branch-likely, see the banner).
        if (f21 < 0.0f) {
            f21 = frameCount;  // taken: the delay slot mov.s f21,f20 executes
        } else if (frameCount <= f21) {
            f21 = frameCount;  // 400930D0, reached when bc1f is NOT taken
        }

        // 400930E0 / 400930F4: sample the frameB end.
        GetMotionRootFloatFrame(f21, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(sp10)),
                                static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(motionRes)));
        if (GetMotionRootDirInfo(rootDirInfo48, motionRes, f21) == 0) {
            store(rootDirInfo48, VF00);  // 40093104 sqc2 vf0,0(sp+48)
        }

        // 40093108: frameB < frameA falls into the constant store.
        if (f21 < f22) {
            constantStore = true;
        } else {
            vec4f vf5 = load(sp10);
            vec4f vf6 = load(sp0);
            vf5.x = vf5.x - vf6.x;
            vf5.y = vf5.y - vf6.y;
            vf5.z = vf5.z - vf6.z;
            store(outPos, vf5);
            reinterpret_cast<float*>(outPos)[3] = 0.0f;  // 40093140 sw zero,12(s2)
            // 4009314C: DivQuaternion(outQuat, dir@frameA, dir@frameB)
            ::kernel::DivQuaternion(reinterpret_cast<float*>(outQuat), rootDirInfo32, rootDirInfo48);
        }
    }

    if (constantStore) {
        // 40093114-4009311C: the ZeroVector quad (reloc NAME, not the +0x10 stale 0x40033040).
        store(outPos, vec4f{0.0f, 0.0f, 0.0f, 0.0f});
        store(outQuat, VF00);
    }
}

// Exact port of GetMotionNodeGeoToolCoord (PREVIEW MANAGER 0x402375f8):
// UPGRADED: mods -- GetMotionNodeGeoToolCoord is hookable
inline void GetMotionNodeGeoToolCoord(float* outQuat, float* outPos, float* outOptional, int32_t nameOrId, int nodeIdx,
                                      int flags) {
    AOM_MOD_HOOK(GetMotionNodeGeoToolCoord, outQuat, outPos, outOptional, nameOrId, nodeIdx, flags);
    GetMotionNodeQuaternionPosWithFlags(outQuat, outPos, outOptional, nameOrId, nodeIdx, flags);
}
