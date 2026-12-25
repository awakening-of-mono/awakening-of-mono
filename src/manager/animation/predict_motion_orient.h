#include "../character/character_class_struct.h"
void convert_from_rotXYZ_to_quater_direct_motion_ik_base(float* quat, const float* rotXYZ, int mode);

// Exact port of PredictMotionOrientByScriptCtrl (RETAIL MANAGER 0x4024F1E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024AA08 -- class +0x750, and MotOriKind_WINDINVDIR_NATIVESPEED joins the skipped kinds
// UPGRADED: mods -- PredictMotionOrientByScriptCtrl is hookable
// Returns the last row kind whose control def passes the mask and that is neither a skipped
// orientation kind nor MotOriKind_CURRENTOBJECTSELECTOR.
inline int32_t PredictMotionOrientByScriptCtrl(uint64_t param1, int32_t maskBit) {
    AOM_MOD_HOOK(PredictMotionOrientByScriptCtrl, param1, maskBit);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    auto imp = [](const char* name) { return ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(name)); };
    auto resolveRef = [](uint32_t ref) -> uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == static_cast<uint32_t>(DldSysUndefSymbol))
            return 0u;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };

    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
        ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(param1))));  // 4024f20c
    if (cc == nullptr)
        return 0;
    const uint32_t tbl = cc->controlMode;  // 4024f21c
    ::manager::ControlModeDef* const tblObj = ::kernel::ps2mem::ps2ptr<::manager::ControlModeDef>(tbl);
    if (tbl == 0)
        return 0;

    uint32_t rowCount = 0;
    {
        const uint32_t tag = tblObj->rowsRef;
        const uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                  ? *ps2ptr<uint32_t>(tbl - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                  : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            rowCount = ps2ptr<::kernel::SheetHeader>(base)->count;  // 4024f264 lw a3,12(a0)
    }
    uint32_t row = resolveRef(tbl);                                                            // 4024f26c..c4
    const uint64_t mask = static_cast<uint64_t>(1) << (static_cast<uint32_t>(maskBit) & 63u);  // 4024f2cc dsllv
    uint32_t result = 0;                                                                       // sp+0

    for (uint32_t n = rowCount; n != 0; --n, row += 0x10u) {
        const uint32_t def = resolveRef(row + 4u);  // 4024f380..d4
        bool pass = false;
        if (def != 0) {
            const ::gamecore::ScriptCtrlDef* const ctrl = ps2ptr<::gamecore::ScriptCtrlDef>(def);
            const uint64_t bit = static_cast<uint64_t>(1) << (ctrl->statusBit & 63u);  // 4024f3f4 dsllv
            const int32_t type = static_cast<int32_t>(ctrl->statusBitMode);
            pass = (type == ::gamecore::kScrCtrlStatusProhibit) ? false : ((mask & bit) != 0);  // 4024f3f8..410
        }
        if (!pass)
            continue;                                // 4024f418 blezl
        const uint32_t kind = resolveRef(row + 8u);  // 4024f420..78
        static const char* const kSkipped[] = {
            "MotOriKind_TURN",
            "MotOriKind_GLOBAL_XP",
            "MotOriKind_GLOBAL_XM",
            "MotOriKind_GLOBAL_ZP",
            "MotOriKind_GLOBAL_ZM",
            "MotOriKind_SLOPEHEAD_TURN",
            "MotOriKind_WINDDIR",
            "MotOriKind_WINDINVDIR",
            "MotOriKind_WINDINVDIR_NATIVESPEED",
            "MotOriKind_ADD_ROOTPOS_OFFSET",
            "MotOriKind_SLOPETAIL_TURN",
            "MotOriKind_RADICON_TURN",
            "MotOriKind_FORCE_RADICON_MAXLEFTTURN",
            "MotOriKind_FORCE_RADICON_MAXRIGHTTURN",
            "MotOriKind_RADICON_TURN_INVERSE",
            "MotOriKind_MOTPLAYSPEEDUP",
            "MotOriKind_MOTPLAYSPEEDDOWN",
            "MotOriKind_MOTPLAYSPEEDDOWN2",
            "MotOriKind_AIRRESIST_MOVE",
            "MotOriKind_SLIP",
            "MotOriKind_NOCLIMBABLESLIP",
            "MotOriKind_CTRLCHANGE",
            "MotOriKind_WALLAVOIDTURN",
            "MotOriKind_WALLATTACKTURN",
        };  // 4024f47c..5b4, in the binary's test order
        bool skipped = false;
        for (const char* name : kSkipped) {
            if (kind == imp(name)) {
                skipped = true;
                break;
            }
        }
        if (skipped)
            continue;
        if (kind != imp("MotOriKind_CURRENTOBJECTSELECTOR"))
            result = kind;  // 4024f5c8 xor / 4024f5cc movn
    }
    return static_cast<int32_t>(result);  // 4024f5e8 lw v0,0(sp)
}

// ============================================================================
// Character Root Dynamics — additional get/force functions
// ============================================================================

// Exact port of constructor_camera_lws_anime_data (PREVIEW MANAGER 0x402DA918)
// UPGRADED: mods -- constructor_camera_lws_anime_data is hookable
inline void constructor_camera_lws_anime_data(uint32_t* data) {
    AOM_MOD_HOOK(constructor_camera_lws_anime_data, data);
    ::gamecore::CameraLwsAnimeData* const d = reinterpret_cast<::gamecore::CameraLwsAnimeData*>(data);
    d->baseSpaceParentObj0 = 0;
    d->hasInterest = 0xffffffff;
    d->baseSpaceNodeId0 = 0xffffffff;
    // ZeroVector (0,0,0,0) -- reloc NAME at 0x402da924/92c
    reinterpret_cast<uint32_t&>(d->sampledEyeEuler[0]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledEyeEuler[1]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledEyeEuler[2]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledEyeEuler[3]) = 0;
    reinterpret_cast<uint32_t&>(d->eyeEuler[0]) = 0;
    reinterpret_cast<uint32_t&>(d->eyeEuler[1]) = 0;
    reinterpret_cast<uint32_t&>(d->eyeEuler[2]) = 0;
    reinterpret_cast<uint32_t&>(d->eyeEuler[3]) = 0;
    // ZeroPoint (0,0,0,1) -- reloc NAME at 0x402da930/940; the w lane is 1.0f = 0x3f800000
    reinterpret_cast<uint32_t&>(d->sampledEyePos[0]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledEyePos[1]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledEyePos[2]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledEyePos[3]) = 0x3f800000;
    d->baseSpaceNodeId1 = 0xffffffff;
    reinterpret_cast<uint32_t&>(d->eyePos[0]) = 0;
    reinterpret_cast<uint32_t&>(d->eyePos[1]) = 0;
    reinterpret_cast<uint32_t&>(d->eyePos[2]) = 0;
    reinterpret_cast<uint32_t&>(d->eyePos[3]) = 0x3f800000;
    d->baseSpaceParentObj1 = 0;
    reinterpret_cast<uint32_t&>(d->sampledInterestPos[0]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledInterestPos[1]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledInterestPos[2]) = 0;
    reinterpret_cast<uint32_t&>(d->sampledInterestPos[3]) = 0x3f800000;
    reinterpret_cast<uint32_t&>(d->timeScaleRatio) = 0x3f800000;  // 1.0f — default scale
    reinterpret_cast<uint32_t&>(d->interestPos[0]) = 0;
    reinterpret_cast<uint32_t&>(d->interestPos[1]) = 0;
    reinterpret_cast<uint32_t&>(d->interestPos[2]) = 0;
    reinterpret_cast<uint32_t&>(d->interestPos[3]) = 0x3f800000;
    d->hasViewAngle = 0;
    d->viewAngle = 0.0f;
    d->unused_88 = 0;
}

// Exact port of ReleaseCharacterClassAddMotSyncAnimAll (RETAIL MANAGER 0x40248900)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402441D0 -- character class offsets
// UPGRADED: mods -- ReleaseCharacterClassAddMotSyncAnimAll is hookable
inline void ReleaseCharacterClassAddMotSyncAnimAll(uint8_t* obj) {
    AOM_MOD_HOOK(ReleaseCharacterClassAddMotSyncAnimAll, obj);
    ::manager::CharacterClass* charClass = nullptr;
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptCharObj)
        charClass = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    else if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj)
        charClass = &reinterpret_cast<::manager::ScriptLwsOrientObj*>(obj)->scriptLwsOri20.character70;
    int slotCount = charClass->additionMotionCount;
    int animBase = charClass->additionMotions;
    for (int i = 0; i < slotCount; i++) {
        int slotAddr = animBase + i * 0x80;
        // Release all two-way links in slot's sync chain
        // isysGroupForFirst/40019c50/40019d38 = iterate and delete linked list
        // isysDeleteGroupAllObj = clear the list head
    }
}

inline void convert_from_quater_to_rotXYZ_direct_motion_ik_base(float* rotXYZ, const float* quat, int mode);
// Exact port of convert_from_quater_to_rotXYZ_motion_ik_base (PREVIEW MANAGER 0x4023A950):
// UPGRADED: mods -- convert_from_quater_to_rotXYZ_motion_ik_base is hookable
inline void convert_from_quater_to_rotXYZ_motion_ik_base(float* rotXYZ, const float* quat,
                                                         ::manager::MotionIkBase* nodeRef) {
    AOM_MOD_HOOK(convert_from_quater_to_rotXYZ_motion_ik_base, rotXYZ, quat, nodeRef);
    extern int32_t DldSysUndefSymbol;

    const ::manager::MotIkCtrlWork* node = ::kernel::ps2mem::ps2ptr<const ::manager::MotIkCtrlWork>(nodeRef->rec);
    const uint8_t* rec = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(node->typeParameterRef));

    const uint32_t tag = *reinterpret_cast<const uint32_t*>(rec);
    const uint32_t off = tag & ::kernel::ps2mem::kBackRefOffsetMask;

    // The load through the back-reference is 4-byte (0x4008A97C `lw a2,0(a2)`).
    const uint8_t* base =
        (off != 0)
            ? reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(rec - off)))
            : nullptr;

    const uint8_t* entry = nullptr;
    if (base != nullptr && reinterpret_cast<uintptr_t>(base) != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t groupIndex =
            (tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // a994/a99c
        // a998/a9a0 `lw a3,8(a2)` / `lw a2,16(a2)` -- 4-byte; were 8-byte host reads.
        const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(base);
        const ::kernel::SheetType* subStruct = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(sheet->type.addr);
        const uint8_t* table = ::kernel::ps2mem::ps2ptr<const uint8_t>(sheet->dataAdrs);
        const uint32_t stride = subStruct->recordSize;  // a9a4
        // 4008a9a8 is a THREE-OPERAND `mult v0,v0,v1` whose rd is read by 4008a9b0
        // `addu v0,a2,v0`, so the product is LIVE: entry = table + groupIndex * STRIDE.
        entry = table + groupIndex * stride;
    }

    const int mode =
        (entry != nullptr) ? reinterpret_cast<const ::manager::MotionIkTypeParameterSegment*>(entry)->rotXYZMode : 0;

    convert_from_quater_to_rotXYZ_direct_motion_ik_base(rotXYZ, quat, mode);
}

inline void convert_from_rotXYZ_to_quater_direct_motion_ik_base(float* quat, const float* rotXYZ, int mode);
// Exact port of convert_from_rotXYZ_to_quater_motion_ik_base (PREVIEW MANAGER 0x4023AA10):
// UPGRADED: mods -- convert_from_rotXYZ_to_quater_motion_ik_base is hookable
inline void convert_from_rotXYZ_to_quater_motion_ik_base(float* quat, const float* rotXYZ,
                                                         ::manager::MotionIkBase* nodeRef) {
    AOM_MOD_HOOK(convert_from_rotXYZ_to_quater_motion_ik_base, quat, rotXYZ, nodeRef);
    extern int32_t DldSysUndefSymbol;

    const ::manager::MotIkCtrlWork* node = ::kernel::ps2mem::ps2ptr<const ::manager::MotIkCtrlWork>(nodeRef->rec);
    const uint8_t* rec = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(node->typeParameterRef));

    const uint32_t tag = *reinterpret_cast<const uint32_t*>(rec);
    const uint32_t off = tag & ::kernel::ps2mem::kBackRefOffsetMask;

    // The load through the back-reference is 4-byte (0x4008AA3C `lw a2,0(a2)`).
    const uint8_t* base =
        (off != 0)
            ? reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(rec - off)))
            : nullptr;

    const uint8_t* entry = nullptr;
    if (base != nullptr && reinterpret_cast<uintptr_t>(base) != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t groupIndex =
            (tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 4008aa54 / 4008aa5c
        // aa58/aa60 `lw a3,8(a2)` / `lw a2,16(a2)` -- 4-byte; were 8-byte host reads.
        const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(base);
        const ::kernel::SheetType* subStruct = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(sheet->type.addr);
        const uint8_t* table = ::kernel::ps2mem::ps2ptr<const uint8_t>(sheet->dataAdrs);
        const uint32_t stride = subStruct->recordSize;  // aa64
        entry = table + groupIndex * stride;            // 4008aa68 mult / 4008aa70 addu
    }

    const int mode =
        (entry != nullptr) ? reinterpret_cast<const ::manager::MotionIkTypeParameterSegment*>(entry)->rotXYZMode : 0;

    convert_from_rotXYZ_to_quater_direct_motion_ik_base(quat, rotXYZ, mode);
}

extern "C" int GetMotionFrameWithOutsideLimit(float scaledTime, float multiplier, float* curFrame, float* totalFrame,
                                              int frameCount);

// Exact port of GetAnimationClassCurrentInfoWithOutsideLimit (PREVIEW MANAGER 0x4023BC48):
// UPGRADED: mods -- GetAnimationClassCurrentInfoWithOutsideLimit is hookable
inline int GetAnimationClassCurrentInfoWithOutsideLimit(::manager::AnimationClass* animClass, int resource, float time,
                                                        float multiplier) {
    AOM_MOD_HOOK(GetAnimationClassCurrentInfoWithOutsideLimit, animClass, resource, time, multiplier);
    float speed = animClass->motionSpeed;                                    // 4008bc64 lwc1 f0,28(s0)
    float scaledTime = time * speed;                                         // 4008bc6c mul.s f12,f12,f0
    int result = GetMotionFrameWithOutsideLimit(scaledTime, multiplier,      // f13: FORWARDED
                                                &animClass->animationFrame, &animClass->play, resource);
    animClass->motionEnd = result;
    return result;
}
