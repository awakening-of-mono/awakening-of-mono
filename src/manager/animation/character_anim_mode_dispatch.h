// Exact port of updateTexturePaletteAnimation (RETAIL MANAGER 0x4022F068)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022B950 -- frame rate 25 or 29.97 by displaymode; palette steps only on a frame change and the hold counter keeps its remainder
// UPGRADED: mods -- updateTexturePaletteAnimation is hookable
inline void updateTexturePaletteAnimation(float deltaTime, int32_t texObj) {
    AOM_MOD_HOOK(updateTexturePaletteAnimation, deltaTime, texObj);
    using ::kernel::ps2mem::ps2ptr;
    using ::vu0::ps2_cvt_w_s;
    using ::vu0::ps2_div;
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    if (deltaTime == 0.0f)
        return;

    ::manager::NtoHeader* const hdr =
        ps2ptr<::manager::NtoHeader>(ps2ptr<::manager::TexObject>(static_cast<uint32_t>(texObj))->ntoHeader);
    ::manager::TexClutScrollParam* const sp = &hdr->scroll;
    ::manager::TexClutRecord* const st = ps2ptr<::manager::TexClutRecord>(hdr->clutRecord);
    auto rate = []() -> float {
        return ::kernel::platform::displaymode() == 1 ? 25.0f : __builtin_bit_cast(float, 0x41efc28fu);
    };
    // cvt.w.s with the 2^31 fold of a float -> unsigned conversion
    auto f2u = [](float v) -> uint32_t {
        const float k2_31 = 2147483648.0f;
        if (k2_31 <= v)
            return static_cast<uint32_t>(ps2_cvt_w_s(ps2_fsub(v, k2_31))) | 0x80000000u;
        return static_cast<uint32_t>(ps2_cvt_w_s(v));
    };

    const float old = hdr->animTime;
    const int32_t oldI = ps2_cvt_w_s(old);
    const float now = ps2_fadd(old, ps2_fmul(deltaTime, rate()));
    const int32_t nowI = ps2_cvt_w_s(now);
    hdr->animTime = now;
    const float phase = ps2_fmul(ps2_fadd(now, sp->phaseOffset), sp->phaseScale);
    const float ang = ps2_fmul(ps2_fadd(phase, phase), __builtin_bit_cast(float, 0x40490fdau));
    const int32_t frameStep = nowI - oldI;

    if (sp->waveBaseX == 0) {
        st->strowX = 0;
    } else {
        uint32_t base = sp->waveBaseXHalves[0];
        if (sp->baseSwingX != 0 && sp->baseSwingPeriodX != 0.0f) {
            const float c = ::kernel::iosGetCosf(ps2_div(ang, ps2_fmul(sp->baseSwingPeriodX, rate())));
            base = (base + f2u(ps2_fmul(static_cast<float>(sp->baseSwingX), c))) & 0xffffu;
        }
        float period = ps2_fmul(sp->wavePeriodX, rate());
        if (sp->periodSwingX != 0.0f && sp->periodSwingPeriodX != 0.0f) {
            const float c = ::kernel::iosGetCosf(ps2_div(ang, ps2_fmul(sp->periodSwingPeriodX, rate())));
            period = ps2_fadd(period, ps2_fmul(sp->periodSwingX, c));
        }
        const float c = ::kernel::iosGetCosf(ps2_div(ang, period));
        const float fb = static_cast<float>(static_cast<int32_t>(base));
        st->strowX = static_cast<uint16_t>(f2u(ps2_fadd(ps2_fmul(c, fb), fb)) & ::manager::kTexClutScrollWrapMask);
    }

    if (sp->waveBaseY == 0) {
        st->strowY = 0;
    } else {
        uint32_t base = sp->waveBaseYHalves[0];
        if (sp->baseSwingY != 0 && sp->baseSwingPeriodY != 0.0f) {
            const float s = ::kernel::iosGetSinf(ps2_div(ang, ps2_fmul(sp->baseSwingPeriodY, rate())));
            base = (base + f2u(ps2_fmul(static_cast<float>(sp->baseSwingY), s))) & 0xffffu;
        }
        float period = ps2_fmul(sp->wavePeriodY, rate());
        if (sp->periodSwingY != 0.0f && sp->periodSwingPeriodY != 0.0f) {
            const float s = ::kernel::iosGetSinf(ps2_div(ang, ps2_fmul(sp->periodSwingPeriodY, rate())));
            period = ps2_fadd(period, ps2_fmul(sp->periodSwingY, s));
        }
        const float s = ::kernel::iosGetSinf(ps2_div(ang, period));
        const float fb = static_cast<float>(static_cast<int32_t>(base));
        st->strowY = static_cast<uint16_t>(f2u(ps2_fadd(ps2_fmul(s, fb), fb)) & ::manager::kTexClutScrollWrapMask);
    }

    if (sp->scrollStepX != 0) {
        const uint32_t u =
            f2u(ps2_fmul(static_cast<float>(sp->scrollStepX), phase)) & ::manager::kTexClutScrollWrapMask;
        st->unused_02 = static_cast<uint16_t>(u);
        st->strowX = static_cast<uint16_t>((st->strowX + u) & ::manager::kTexClutScrollWrapMask);
    }
    if (sp->scrollStepY != 0) {
        const uint32_t v =
            f2u(ps2_fmul(static_cast<float>(sp->scrollStepY), phase)) & ::manager::kTexClutScrollWrapMask;
        st->unused_06 = static_cast<uint16_t>(v);
        st->strowY = static_cast<uint16_t>((st->strowY + v) & ::manager::kTexClutScrollWrapMask);
    }

    // RETAIL .data 0x40325BB0 (entry count by psm) and 0x40325CA0 (the CSM1 index remap).
    auto count = [hdr]() -> int32_t { return texClutEntryCount[hdr->format & ::manager::kNtoFormatPsmMask]; };
    if (count() == 0 || sp->indexStep == 0 || frameStep == 0)
        return;

    const int32_t bufId = ::kernel::iosDlGetWorkBufId();
    const uint32_t dst = st->clutBuffers[1 + bufId];
    const uint32_t src = st->clutBuffers[0];
    uint32_t lo = sp->windowEndA;
    if (!(lo < static_cast<uint32_t>(count()))) {
        lo = static_cast<uint32_t>(count() - 1);
        sp->windowEndA = lo;
    }
    uint32_t hi = sp->windowEndB;
    if (!(hi < static_cast<uint32_t>(count()))) {
        hi = static_cast<uint32_t>(count() - 1);
        sp->windowEndB = hi;
    }
    const int32_t first = static_cast<int32_t>(hi < lo ? hi : lo);
    const int32_t last = static_cast<int32_t>(hi < lo ? lo : hi);
    const int32_t span = last - first + 1;

    const uint32_t tick = static_cast<uint32_t>(st->scrollPhase) + static_cast<uint32_t>(frameStep);
    st->scrollPhase = static_cast<uint16_t>(tick);
    const int32_t hold = sp->period;
    float blend;
    if (hold == 0 || hold < static_cast<int32_t>(tick & 0xffffu)) {
        st->scrollPhase = static_cast<uint16_t>(tick - sp->periodHalves[0]);
        blend = 0.0f;
        st->scrollIndex = static_cast<uint16_t>(st->scrollIndex + sp->indexStepHalves[0]);
    } else {
        blend = ps2_div(static_cast<float>(static_cast<int32_t>(tick & 0xffffu)), static_cast<float>(hold));
    }

    auto wrap = [first, last, span](int32_t k) -> int32_t {
        while (k < first)
            k += span;
        while (last < k)
            k -= span;
        return k;
    };
    for (int32_t i = 0; i < count(); ++i) {
        const uint32_t psm = hdr->format & ::manager::kNtoFormatPsmMask;
        const bool remap = psm == 19 || psm == 27;
        if (i < first || last < i) {
            *ps2ptr<uint32_t>(dst + static_cast<uint32_t>(i) * 4u) =
                *ps2ptr<uint32_t>(src + static_cast<uint32_t>(i) * 4u);
        } else if (sp->blend == 0) {
            const int32_t k = wrap(i + static_cast<int16_t>(st->scrollIndex));
            uint8_t* to;
            const uint8_t* from;
            if (remap) {
                to = ps2ptr<uint8_t>(dst + texCsm1IndexTable[i] * 4u);
                from = ps2ptr<uint8_t>(src + texCsm1IndexTable[k] * 4u);
            } else {
                to = ps2ptr<uint8_t>(dst + static_cast<uint32_t>(i) * 4u);
                from = ps2ptr<uint8_t>(src + static_cast<uint32_t>(k) * 4u);
            }
            std::memcpy(to, from, 4);
        } else {
            const int32_t k0 = i + static_cast<int16_t>(st->scrollIndex);
            const int32_t k1 = wrap(k0 + sp->indexStep);
            const int32_t k = wrap(k0);
            const uint8_t* p0;
            const uint8_t* p1;
            uint8_t* to;
            if (remap) {
                p0 = ps2ptr<uint8_t>(src + texCsm1IndexTable[k] * 4u);
                p1 = ps2ptr<uint8_t>(src + texCsm1IndexTable[k1] * 4u);
                to = ps2ptr<uint8_t>(dst + texCsm1IndexTable[i] * 4u);
            } else {
                p0 = ps2ptr<uint8_t>(src + static_cast<uint32_t>(k) * 4u);
                p1 = ps2ptr<uint8_t>(src + static_cast<uint32_t>(k1) * 4u);
                to = ps2ptr<uint8_t>(dst + static_cast<uint32_t>(i) * 4u);
            }
            for (int c = 0; c < 4; ++c)
                to[c] = static_cast<uint8_t>(
                    p0[c] + ps2_cvt_w_s(ps2_fmul(static_cast<float>(static_cast<int32_t>(p1[c]) - p0[c]), blend)));
        }
    }

    uint32_t pos = st->scrollIndex;
    if (static_cast<int32_t>(pos << 16) < 0) {
        do {
            pos += static_cast<uint32_t>(span);
        } while (static_cast<int32_t>(pos << 16) < 0);
        st->scrollIndex = static_cast<uint16_t>(pos);
    }
    if (!(static_cast<int16_t>(pos) < span)) {
        do {
            pos -= static_cast<uint32_t>(span);
        } while (!(static_cast<int16_t>(pos) < span));
        st->scrollIndex = static_cast<uint16_t>(pos);
    }
    st->clutPixels = dst;
}

extern "C" void aomcc_motion_execCallback(uint32_t ps2CodeWord, uint64_t a0, int32_t a1);  // link_bridges.h
// Exact port of DebugCallCharacterObjMotionLeaveFunc (RETAIL MANAGER 0x402580A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253538 -- the leave callbacks sit at motionElem+0xA8
// UPGRADED: mods -- DebugCallCharacterObjMotionLeaveFunc is hookable
// The two slots at motionElem+0xA8/+0xAC hold 4-byte PS2 code words (the bgezl at 0x400A3584
// runs the loop exactly twice); they dispatch through aomcc_motion_execCallback, as the same pair
// does in advanceSubAnimationSlots.
// UNRECOVERABLE: the return type. `j CallMotShiftCallBackElemLeaveFunc` leaves its v0 live and
// the one caller (GAMECORE 0x40100104) overwrites v0 at once. CHOICE: return the callee's value.
inline int32_t DebugCallCharacterObjMotionLeaveFunc(int32_t obj) {
    AOM_MOD_HOOK(DebugCallCharacterObjMotionLeaveFunc, obj);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    int32_t motionElem = static_cast<int32_t>(cc->animation.curAnimation.addr);
    for (int k = 0; k <= 1; k++) {
        int32_t cb = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(motionElem))->leaveCode[k]);
        if (cb != 0)
            aomcc_motion_execCallback(static_cast<uint32_t>(cb), static_cast<uint32_t>(obj), 0);
    }
    return CallMotShiftCallBackElemLeaveFunc(&cc->motShiftCallBackMaxEntry, motionElem, obj);
}

// Exact port of advanceMainMotion (RETAIL MANAGER 0x40257180), unnamed FUN_40257180
// Name invented: not in the binary
// UPGRADED: mods -- advanceMainMotion is hookable
inline int32_t advanceMainMotion(float dt, int32_t obj) {
    AOM_MOD_HOOK(advanceMainMotion, dt, obj);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    static std::uintptr_t s_desc = kernel::ps2mem::createPartition(0x40, 0x10);
    int32_t* const desc = reinterpret_cast<int32_t*>(s_desc);
    setupAnimationSlot(dt, desc, static_cast<uint64_t>(static_cast<uint32_t>(obj)));
    cc->motionShifted = 0;
    if (reinterpret_cast<const MotionChangeState*>(desc)->shiftFound != 0) {
        cc->motionShifted = 1;
        if (startMotionTransition(dt, desc, static_cast<uint64_t>(static_cast<uint32_t>(obj))) == 0)
            return 0;
    }

    const int32_t mot = static_cast<int32_t>(cc->animation.curAnimation.addr);
    const float frame = cc->animation.animationFrame;
    const float blendIn = cc->motInterpFrames;
    if ((mot != 0 && ((::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(mot))->motionFlags >> 18) &
                      1u) != 0) ||
        blendIn == 0.0f || cc->motionInterpEnable == 0) {
        cc->motInterpRatio = 1.0f;
    } else if (blendIn <= frame) {
        cc->motInterpFrames = 0.0f;
        cc->motInterpRatio = 1.0f;
    } else {
        cc->motInterpRatio = ::vu0::ps2_div(frame, blendIn);
    }

    const float blendOut = cc->motionBlendOutFrames;
    if (blendOut == 0.0f || blendOut <= frame)
        cc->motionBlendOutRatio = 1.0f;
    else
        cc->motionBlendOutRatio = ::vu0::ps2_div(frame, blendOut);

    float& fade = cc->motionChangeFade;
    if (fade < 1.0f) {
        float add;
        if (cc->motionChangeFadeByFrames != 0 && mot != 0)
            add = dt * ::vu0::ps2_div(
                           static_cast<float>(
                               ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(mot))->frameRate),
                           cc->motInterpFrames);
        else
            add = dt * 3.0f;
        const float next = fade + add;
        fade = (1.0f <= next) ? 1.0f : next;
    }
    return 1;
}

// Exact port of handleMainAnimationMode0 (RETAIL MANAGER 0x40257358)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40252740 -- one time step; the slot advance is advanceMainMotion
// UPGRADED: mods -- handleMainAnimationMode0 is hookable
inline int64_t handleMainAnimationMode0(int32_t charId, float dt) {
    AOM_MOD_HOOK(handleMainAnimationMode0, charId, dt);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    bool updated = false;
    uint8_t* const cc = ps2ptr<uint8_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    const int32_t ccw = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cc));
    const uint8_t animMode = *(reinterpret_cast<uint8_t*>(&ccObj->syncMode));

    if (animMode == ::manager::kSyncModeNormal) {
        updated = resolveAndCopyMotionSlot(reinterpret_cast<int32_t*>(&ccObj->animation.curAnimation), ccw) != 0;
        ::manager::CharacterClass* const comp =
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ccObj->syncPartner)));
        reinterpret_cast<int32_t&>(ccObj->turnSpeed) = 0;
        reinterpret_cast<int32_t&>(ccObj->targetTurnSpeed) = 0;
        reinterpret_cast<int32_t&>(ccObj->motInterpRatio) = reinterpret_cast<int32_t&>(comp->motInterpRatio);
        reinterpret_cast<int32_t&>(ccObj->motInterpFrames) = reinterpret_cast<int32_t&>(comp->motInterpFrames);
        *(reinterpret_cast<uint8_t*>(&ccObj->motionShifted)) = *(reinterpret_cast<uint8_t*>(&comp->motionShifted));
        reinterpret_cast<int32_t&>(ccObj->motionBlendOutRatio) = reinterpret_cast<int32_t&>(comp->motionBlendOutRatio);
        ccObj->motionBlendOutFrames = comp->motionBlendOutFrames;
        *(reinterpret_cast<uint8_t*>(&ccObj->motionChangeRequest)) =
            *(reinterpret_cast<uint8_t*>(&comp->motionChangeRequest));
        ccObj->requestedMotion = comp->requestedMotion;
        ccObj->requestedMotionParam = comp->requestedMotionParam;
    } else if (animMode == ::manager::kSyncModeNone || animMode == ::manager::kSyncModeAdd) {
        updateBlendOut(dt, ccw);
        const int32_t advanced = advanceMainMotion(dt, charId);
        updateBlendIn(dt, static_cast<uint64_t>(static_cast<uint32_t>(ccw)));
        updated = advanced != 0;
        if (animMode == ::manager::kSyncModeAdd) {
            int32_t* const compSlot = reinterpret_cast<int32_t*>(&ccObj->syncAddAnimation.curAnimation);
            const int32_t rec = resolveAndCopyMotionSlot(compSlot, ccw);
            const uint8_t restart =
                rec != 0 ? ps2ptr<const ::manager::MotSyncDefSlot>(static_cast<uint32_t>(rec))->restartCrossfade : 0;
            updated = rec != 0;
            *(reinterpret_cast<uint8_t*>(&ccObj->syncMotionShifted)) =
                *(reinterpret_cast<uint8_t*>(&ccObj->motionShifted));
            if (compSlot[1] != compSlot[0] || restart != 0) {
                reinterpret_cast<int32_t&>(ccObj->syncCrossfadeRatio) = 0;
                ccObj->syncCrossfadeTimer = ccObj->syncAddAnimation.motionStretchRatio * 10.0f;
            }
            const float xfTimer = ccObj->syncCrossfadeTimer;
            if (xfTimer <= 0.0f) {
                ccObj->syncCrossfadeRatio = 1.0f;
            } else {
                const float xfRatio = ccObj->syncCrossfadeRatio + ::vu0::ps2_div(dt * 30.0f, xfTimer);
                ccObj->syncCrossfadeRatio = xfRatio;
                if (1.0f < xfRatio) {
                    ccObj->syncCrossfadeRatio = 1.0f;
                    ccObj->syncCrossfadeTimer = -1.0f;
                }
            }
        }
    }

    if (ccObj->syncMotionShifted != 0 && *(reinterpret_cast<uint8_t*>(&ccObj->syncMode)) == ::manager::kSyncModeAdd) {
        const int32_t companionSlot = static_cast<int32_t>(ccObj->syncAddAnimation.curAnimation.addr);
        if (companionSlot != 0) {
            auto resolveRef = [](uint32_t ref) -> int32_t {
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base == 0 || base == static_cast<uint32_t>(DldSysUndefSymbol))
                    return 0;
                return static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
            };
            const int32_t resA = resolveRef(static_cast<uint32_t>(companionSlot) + 0x48u);
            const int32_t resB = resolveRef(static_cast<uint32_t>(companionSlot) + 0x4cu);
            ResetAnimeFrameTableInfo(
                reinterpret_cast<int32_t*>(&ccObj->syncAddAnimation.animeFrameTableInfo.eventTableA), resA, resB);
        }
    }
    return updated;
}

inline int32_t CallMotShiftCallBackElemEntryFunc(const int32_t* cbArray, int32_t motionId, int64_t param3);

// Exact port of handleMainAnimationMode1 (RETAIL MANAGER 0x40257668)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40252B98 -- one time step in f12; leave/entry motion callbacks around a motion switch; blend-in gated on n_52B; fade-in step from the motion length when n_538 is set
// UPGRADED: mods -- handleMainAnimationMode1 is hookable
inline int32_t handleMainAnimationMode1(int32_t charId, float dt) {
    AOM_MOD_HOOK(handleMainAnimationMode1, charId, dt);
    using ::kernel::ps2mem::ps2ptr;
    using ::vu0::ps2_div;
    using ::vu0::ps2_fmul;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto resolveRef = [undef](uint32_t ref) -> int32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    };

    uint8_t* const cc = ps2ptr<uint8_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    int32_t* const animSlotPtr = reinterpret_cast<int32_t*>(&ccObj->animation.curAnimation);
    float* const curFrame = &ccObj->animation.animationFrame;

    const int32_t animPtr = *animSlotPtr;
    if (animPtr != 0 && ccObj->animation.motionEnd == 0) {
        const uint32_t anim = static_cast<uint32_t>(animPtr);
        float loopScale = 1.0f;
        if (ccObj->waterIn != 0 && ps2ptr<::manager::MotionKind>(anim)->waterDepthLimit < ccObj->waterIntrusion)
            loopScale = ps2ptr<::manager::MotionKind>(anim)->waterSpeedScale;
        float rate = static_cast<float>(ps2ptr<::manager::MotionKind>(anim)->frameRate);
        rate = ps2_fmul(rate, ccObj->motionSpeedScale);
        rate = ps2_fmul(rate, ccObj->animation.motionSpeed);
        rate = ps2_fmul(rate, ccObj->motionPlaySpeedRatio);
        rate = ps2_fmul(rate, loopScale);
        rate = ps2_fmul(rate, ccObj->animation.motionStretchRatio);
        ccObj->motionFrameStep = ps2_fmul(rate, __builtin_bit_cast(float, 0x3d088888u));
        reinterpret_cast<uint32_t&>(ccObj->animation.pastAnimationFrame) = *reinterpret_cast<uint32_t*>(curFrame);
        const int32_t wrapped =
            GetMotionFrame(rate, dt, curFrame, &ccObj->animation.play, static_cast<int32_t>(anim + 0x50u));
        ccObj->animation.motionEnd = wrapped;
        if (wrapped != 0) {
            const float endFrame = static_cast<float>(::manager::GetMotionResourceFrames(*animSlotPtr + 0x50));
            *curFrame = endFrame;
            ccObj->animation.pastAnimationFrame = endFrame;
        }
    }

    const uint32_t entry = ccObj->demoOrientEntry;
    const int32_t durI = ::vu0::ps2_cvt_w_s(ps2ptr<::manager::DemoMotionOrient>(entry)->duration);
    const int32_t limit =
        durI < 0 ? durI : ::vu0::ps2_cvt_w_s(ps2_fmul(static_cast<float>(durI), ccObj->animation.motionStretchRatio));

    bool advance;
    if (ccObj->demoCutFinishFlag != 0) {
        if (limit != -2 && entry != 0) {
            while (GetDemoOrientNext(reinterpret_cast<uint8_t*>(&ccObj->demoOrientPos[0])) != nullptr) {
            }
        }
        advance = true;
    } else if (ccObj->animation.motionEnd != 0) {
        advance = limit != -2;
    } else {
        advance = limit > 0 && *animSlotPtr != 0 && static_cast<float>(limit) < *curFrame;
    }

    if (advance) {
        uint32_t* const next =
            reinterpret_cast<uint32_t*>(GetDemoOrientNext(reinterpret_cast<uint8_t*>(&ccObj->demoOrientPos)));
        const int32_t oldRes = *animSlotPtr;
        if (oldRes != 0) {
            for (int k = 0; k <= 1; ++k) {
                const uint32_t fn = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(oldRes))->leaveCode[k];
                if (fn != 0)
                    aomcc_motion_execCallback(fn, static_cast<uint32_t>(charId), 0);
            }
            CallMotShiftCallBackElemLeaveFunc(&ccObj->motShiftCallBackMaxEntry, oldRes, charId);
        }
        ReleaseCharacterClassMotSyncAnim(
            reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(charId))));

        if (next == nullptr) {
            ForceAcceptMotion(0.0f, cc, 0);
            InitAnimationClass(animSlotPtr, 0);
            ResetCharacterClassAnimeFrameTableInfo(ccObj);
            reinterpret_cast<int32_t&>(ccObj->animation.pastAnimationFrame) = 0;
        } else {
            const int32_t nextRes = resolveRef(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(next)));
            ccObj->animation.motionEnd = 0;
            if (nextRes != 0) {
                for (int k = 0; k <= 4; ++k) {
                    const uint32_t fn = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(nextRes))->entryCode[k];
                    if (fn != 0)
                        aomcc_motion_execCallback(fn, static_cast<uint32_t>(charId), 0);
                }
                CallMotShiftCallBackElemEntryFunc(&ccObj->motShiftCallBackMaxEntry, nextRes, charId);
                const float syncDt = 0.0f;
                *(reinterpret_cast<uint8_t*>(&ccObj->clothResetSteps)) = 5;
                for (int k = 0; k <= 1; ++k) {
                    const int32_t seq = resolveRef(static_cast<uint32_t>(nextRes) + 0x54u + 4u * k);
                    if (seq == 0)
                        continue;
                    ::manager::CharacterClass* const seqCC = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId))))));
                    // sp+0, in the low-4GB arena: args[2] carries it as a 4-byte word.
                    static thread_local const std::uintptr_t s_posState = ::kernel::ps2mem::createPartition(64, 0x10);
                    uint8_t* const posState = reinterpret_cast<uint8_t*>(s_posState);
                    SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(posState), charId, -1,
                                                   const_cast<float*>(::IdentityQuaternion),
                                                   const_cast<float*>(::ZeroPoint));
                    int32_t args[11];
                    args[0] = seq;
                    args[1] = ::kernel::rootPtn;
                    args[2] = static_cast<int32_t>(reinterpret_cast<intptr_t>(posState));
                    args[3] = 0;
                    args[4] = 0;
                    args[5] = 0;
                    args[6] = charId;
                    args[7] = seqCC->animSequenceThreadEntry;
                    args[8] = 0;
                    args[9] = 0;
                    args[10] = -1;
                    const int32_t obj = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                        ::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(args))));
                    if (obj == 0)
                        continue;
                    SetScariptAnimationObjMotSyncSlotId(obj, -1);
                    PlayScriptAnimationSequence(obj, 0, -1, 2);
                    SetScriptAnimationObjChildEntryGroup(
                        obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ccObj->motSyncAnimGroup)));
                    ExecMotionSyncAnimation(reinterpret_cast<void*>(static_cast<intptr_t>(obj)), nullptr, 0.0f,
                                            ps2_div(1.0f, syncDt));
                    EntryScriptAnimationObjJudgeVolumeGroup(obj, seqCC->judgeVolumeClass);
                    isysAddGroupWithLinkParam(
                        obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ccObj->motSyncAnimGroup)), 0, 0);
                }
            }
            ForceAcceptMotion(*reinterpret_cast<const float*>(&next[2]), cc, nextRes);
            InitAnimationClass(animSlotPtr, nextRes);
            ResetCharacterClassAnimeFrameTableInfo(ccObj);
            reinterpret_cast<int32_t&>(ccObj->animation.pastAnimationFrame) = 0;
        }
        reinterpret_cast<int32_t&>(ccObj->animation.animationFrame) = 0;
    }

    const int32_t anim = *animSlotPtr;
    const float frame = *curFrame;
    float* const blendIn = &ccObj->motInterpFrames;
    float* const blendInRatio = &ccObj->motInterpRatio;
    if ((anim == 0 || ((ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(anim))->motionFlags >> 18) & 1u) == 0) &&
        *blendIn != 0.0f && ccObj->motionInterpEnable != 0) {
        if (*blendIn <= frame) {
            *blendIn = 0.0f;
            *blendInRatio = 1.0f;
        } else {
            *blendInRatio = ps2_div(frame, *blendIn);
        }
    } else {
        *blendInRatio = 1.0f;
    }

    const float blendOut = ccObj->motionBlendOutFrames;
    ccObj->motionBlendOutRatio = (blendOut == 0.0f || blendOut <= frame) ? 1.0f : ps2_div(frame, blendOut);

    float* const fade = &ccObj->motionChangeFade;
    if (*fade < 1.0f) {
        float step;
        if (ccObj->motionChangeFadeByFrames != 0 && anim != 0)
            step = ps2_fmul(
                dt, ps2_div(static_cast<float>(ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(anim))->frameRate),
                            *blendIn));
        else
            step = ps2_fmul(dt, 3.0f);
        const float sum = *fade + step;
        *fade = (1.0f <= sum) ? 1.0f : sum;
    }
    return 1;
}

}  // namespace manager

#include "../../debug/debug_hooks_backend.h"
#include "../collision/clip_finder.h"
#include "../geometry/geometry_pointer.h"
#include "../character/character_class_struct.h"
// === end transitional wrapper ===
