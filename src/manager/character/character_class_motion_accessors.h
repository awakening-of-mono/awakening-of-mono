#include "character_class_struct.h"
// Exact port of GetCharacterClassCurAnimationCurFrame (RETAIL MANAGER 0x40246E98)
// UPGRADED: mods -- getCurAnimationCurFrame is hookable
inline float getCurAnimationCurFrame(const ::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(getCurAnimationCurFrame, charClass);
    float frame, frameRate;
    std::memcpy(&frame, &charClass->animation.animationFrame, sizeof(float));
    std::memcpy(&frameRate, &charClass->animation.invMotionStretchRatio, sizeof(float));
    return frame * frameRate;
}

// Exact port of CancelCharacterClassMotionChange (RETAIL MANAGER 0x40258150)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402535E0 -- character class offsets
// UPGRADED: mods -- CancelCharacterClassMotionChange is hookable
inline void CancelCharacterClassMotionChange(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(CancelCharacterClassMotionChange, charClass);
    uint32_t zero32 = 0;
    uint8_t zero8 = 0;
    std::memcpy(&charClass->motionChangeParam, &zero32, sizeof(uint32_t));
    std::memcpy(&charClass->motionChangeRequest, &zero8, sizeof(uint8_t));
    std::memcpy(&charClass->motionChangeHasParam, &zero8, sizeof(uint8_t));
}

// Exact port of ContinueMotionCurrentSpeed (RETAIL MANAGER 0x40258738)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253B50 -- character class offsets
// UPGRADED: mods -- ContinueMotionCurrentSpeed is hookable
inline void ContinueMotionCurrentSpeed(int32_t charObj) {
    AOM_MOD_HOOK(ContinueMotionCurrentSpeed, charObj);
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));  // v0 = cc
    const ::manager::CharacterClass* ccp = cc;

    int8_t flag;
    std::memcpy(&flag, &ccp->variablePlayback, sizeof(int8_t));

    // The saved-speed load sits in the branch delay slot; with no store when flag==0 it is
    // unobservable, so it is folded into the branch.
    if (flag != 0) {
        float saved;
        std::memcpy(&saved, &ccp->motionCurrentSpeed, sizeof(float));
        std::memcpy(&cc->animation.motionSpeed, &saved, sizeof(float));
    }
}

// Exact port of CalcCharacterClassBaseGeo (RETAIL MANAGER 0x40246A60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402425B0 -- character class offsets
// UPGRADED: mods -- CalcCharacterClassBaseGeo is hookable
inline int32_t CalcCharacterClassBaseGeo(uint8_t* ccRaw) {
    AOM_MOD_HOOK(CalcCharacterClassBaseGeo, ccRaw);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    if (!cc)
        return 0;
    int32_t prev = static_cast<std::uint8_t>(cc->motionMatrixValid);
    if (prev == 0) {
        int32_t qdata, pdata, motion, param;
        std::memcpy(&qdata, &cc->motionNodeMatrices, 4);
        std::memcpy(&pdata, &cc->motionNodeQuaternions, 4);
        std::memcpy(&motion, &cc->skeleton, 4);
        std::memcpy(&param, &cc->curNodeQuaternions, 4);
        uint8_t* pos = reinterpret_cast<uint8_t*>(&cc->layout.rootPos[0]);
        uint8_t* rot = reinterpret_cast<uint8_t*>(&cc->layout.scale[0]);
        GetMotionMatrix(qdata, pdata, motion, param, pos, rot);
        cc->motionMatrixValid = 1;
    }
    return prev;
}

// Exact port of ResetCharacterClassCtrlRelationInfos (RETAIL MANAGER 0x402464E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242090 -- character class offsets
// UPGRADED: mods -- ResetCharacterClassCtrlRelationInfos is hookable
inline void ResetCharacterClassCtrlRelationInfos(uint8_t* ccRaw) {
    AOM_MOD_HOOK(ResetCharacterClassCtrlRelationInfos, ccRaw);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    ::kernel::isysDeleteGroupAllObj(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(reinterpret_cast<uint8_t*>(&cc->ctrlRelationInfos))));
}

extern "C" int32_t motionExecCallback;
extern "C" int32_t motionExecCallbackArg;

// Exact port of SetCharacterObjMotionJumpSpeedLimit (RETAIL MANAGER 0x40258C20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254038 -- the same body; the callback word is the retail hook
// UPGRADED: mods -- SetCharacterObjMotionJumpSpeedLimit is hookable
inline void SetCharacterObjMotionJumpSpeedLimit(int32_t a0 /*obj — a0, never read by the binary*/, int32_t limit) {
    AOM_MOD_HOOK(SetCharacterObjMotionJumpSpeedLimit, a0, limit);
    // The cells' one host home is motionExecCallback/b8; never a raw 0x403105b4 dereference.
    // Arm the callback slot with applyMotionJumpSpeedLimitHook below, reached through the motion seam.
    motionExecCallback = static_cast<int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::applyMotionJumpSpeedLimitHook));  // 40258c28
    // The delay slot stores the limit, which comes from a1.
    motionExecCallbackArg = limit;
}

// Exact port of applyMotionJumpSpeedLimitHook (RETAIL MANAGER 0x40255D80), unnamed FUN_40255d80
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402512F8 -- the angle limit converts by one multiply by 0x3C8EFA35
// UPGRADED: mods -- applyMotionJumpSpeedLimitHook is hookable
// The hook SetCharacterObjMotionJumpSpeedLimit arms; a1 addresses a packed reference to the
// six-float limit record.
inline void applyMotionJumpSpeedLimitHook(int32_t obj, uint32_t refWord) {
    AOM_MOD_HOOK(applyMotionJumpSpeedLimitHook, obj, refWord);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t w = *ps2ptr<uint32_t>(refWord);
    const uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t node = off != 0 ? *ps2ptr<uint32_t>(refWord - off) : 0u;
    if (node == 0 || node == static_cast<uint32_t>(DldSysUndefSymbol))
        return;
    const uint32_t p = ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                       ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                           ps2ptr<::kernel::SheetHeader>(node)->type->recordSize;
    if (p == 0)
        return;  // 0x40251364 beql
    const MotionJumpSpeedLimit* const lim = ps2ptr<const MotionJumpSpeedLimit>(p);

    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));  // 0x4025136C
    const std::uintptr_t v = reinterpret_cast<uintptr_t>(&cc->layout.velocity);

    const int32_t n = static_cast<int32_t>(lim->softSpeed);  // cvt.w.s
    if (n >= 0) {
        const float nn = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(n) * static_cast<uint32_t>(n)));
        ::vu0::vec4f sq = ::vu0::load(ps2ptr<float>(v));
        sq = ::vu0::vmul(sq, sq);          // vmul.xyz
        sq.x = ::vu0::vaddbc_y(sq, sq).x;  // vaddbc.x.y
        sq.x = ::vu0::vaddbc_z(sq, sq).x;  // vaddbc.x.z
        float l2 = sq.x;
        if (nn < l2) {
            const float s = lim->speedScale;
            const float inv = ::vu0::ps2_div(1.0f, s);
            float scale = s;
            if (!(::vu0::ps2_fmul(nn, ::vu0::ps2_fmul(inv, inv)) < l2)) {
                const float fn = static_cast<float>(n);
                const float t = ::vu0::ps2_div(::vu0::ps2_fsub(::vu0::ps2_sqrt(l2), fn),
                                               ::vu0::ps2_fsub(::vu0::ps2_fmul(fn, inv), fn));
                scale = ::vu0::ps2_fadd(::vu0::ps2_fsub(1.0f, t), ::vu0::ps2_fmul(s, t));
            }
            ::vu0::vec4f vf6{};
            vf6.x = scale;  // qmtc2 v0,vf6
            ::vu0::vec4f vf5 = ::vu0::load(ps2ptr<float>(v));
            const float w = vf5.w;
            vf5 = ::vu0::vmulbc_x(vf5, vf6);  // 0x400a1420 vmulbc.xyz.x
            vf5.w = w;
            ::vu0::store(ps2ptr<float>(v), vf5);
        }
    }

    const float maxLen = lim->maxSpeed;
    {
        ::vu0::vec4f sq = ::vu0::load(ps2ptr<float>(v));
        sq = ::vu0::vmul(sq, sq);          // vmul.xyz
        sq.x = ::vu0::vaddbc_y(sq, sq).x;  // vaddbc.x.y
        sq.x = ::vu0::vaddbc_z(sq, sq).x;  // vaddbc.x.z
        const float l2 = sq.x;
        if (0.0f <= maxLen && ::vu0::ps2_fmul(maxLen, maxLen) < l2) {
            using namespace ::vu0;
            vec4f vf5 = load(ps2ptr<float>(v));  // 0x400a1464
            const float w = vf5.w;
            vec4f vf7 = vmul(vf5, vf5);  // vmul.xyz
            vec4f acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7 = vmaddbc_z(acc, VF00, vf7);
            vf5 = vmulq(vf5, vrsqrt(VF00.w, vf7.w));  // vrsqrt Q,vf0w,vf7w ; vmulq.xyz
            vf5.w = w;
            store(ps2ptr<float>(v), vf5);
            vec4f vf6{};
            vf6.x = maxLen;                                                  // qmtc2 v0,vf6
            store(ps2ptr<float>(v), vmulbc_x(load(ps2ptr<float>(v)), vf6));  // 0x400a1494 vmulbc.xyzw.x
        }
    }

    const float a = ::vu0::ps2_fmul(lim->softRotDeg, 0x1.1df46ap-6f);  // 0x3C8EFA35, 40255f3c
    ::manager::GeoDynamics* q = cc->layout.geoDynamics.get();
    if (cc->rootRotDynamicsEnable != 0 && 0.0f <= a) {
        const float cur = q->groundRotSpeed[0];
        if (a < cur) {
            const float s = lim->rotScale;
            float scale = s;
            const float r = ::vu0::ps2_fmul(a, ::vu0::ps2_div(1.0f, s));
            if (!(r < cur)) {
                const float u = ::vu0::ps2_div(::vu0::ps2_fsub(cur, a), ::vu0::ps2_fsub(r, a));
                scale = ::vu0::ps2_fadd(::vu0::ps2_fsub(1.0f, u), ::vu0::ps2_fmul(s, u));
            }
            q->groundRotSpeed[0] = ::vu0::ps2_fmul(q->groundRotSpeed[0], scale);
            q = cc->layout.geoDynamics.get();
        }
    }

    const float cap = lim->maxRot;
    if (0.0f <= cap && cap < q->groundRotSpeed[0])  // bc1tl
        q->groundRotSpeed[0] = cap;
}

// Exact port of DisableCharacterObjAdditionMotion (RETAIL MANAGER 0x40248870)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40244140 -- character class offsets
// UPGRADED: mods -- DisableCharacterObjAdditionMotion is hookable
inline void DisableCharacterObjAdditionMotion(uint8_t* obj) {
    AOM_MOD_HOOK(DisableCharacterObjAdditionMotion, obj);
    uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;
    ::manager::CharacterClass* cc = nullptr;
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
        cc = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    if (cc) {
        cc->additionMotionEnable = 0;
    }
}

// Exact port of SetCharacterObjForceNoExpressionInterp (RETAIL MANAGER 0x402677B0)
// UPGRADED: mods -- SetCharacterObjForceNoExpressionInterp is hookable
//   Gets character class and sets flag byte at +0x528 to 1.
inline void SetCharacterObjForceNoExpressionInterp(int32_t charObj) {
    AOM_MOD_HOOK(SetCharacterObjForceNoExpressionInterp, charObj);
    ::manager::CharacterClass* charClass =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));
    charClass->forceNoExpressionInterp = 1;
}
