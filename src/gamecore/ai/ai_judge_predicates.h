#pragma once
#include "entity_judge_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace manager {
float ViewIntervalClip(uint32_t charObj, int32_t targetObj, float v);
}  // namespace manager

namespace gamecore {

// Exact port of AI_JudgeNotCharaObjFunc (PREVIEW GAMECORE 0x4018C448)
// UPGRADED: mods -- AI_JudgeNotCharaObjFunc is hookable
// Returns int, not bool: every caller passes it as ClipCollisionDirectCallBack's int32_t(*)(void*,void*)
// filter, and a bool return leaves the upper bits of EAX undefined.
inline int32_t AI_JudgeNotCharaObjFunc(uint32_t obj) {
    AOM_MOD_HOOK(AI_JudgeNotCharaObjFunc, obj);
    return ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) == 0
               ? 1
               : 0;  // 4018c45c sltiu v0,v0,1
}

// Exact port of AI_PlayerParentFlag (PREVIEW GAMECORE 0x4018BE38):
// UPGRADED: mods -- AI_PlayerParentFlag is hookable
inline std::int32_t AI_PlayerParentFlag(std::uintptr_t parentObj, std::uintptr_t obj) {
    AOM_MOD_HOOK(AI_PlayerParentFlag, parentObj, obj);
    ::manager::LayoutClass* parent = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    std::uintptr_t linked = ::manager::GetGeometryPointerObject(&parent->geometryPointer);
    return static_cast<std::int32_t>(linked == parentObj);
}

// Exact port of AI_JudgeColAttrFunc (RETAIL GAMECORE 0x4019A1A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018C468 -- rejects class 0x380000000, attributes 0x6400..0x7C00, and kind 0x80000000000
// UPGRADED: mods -- AI_JudgeColAttrFunc is hookable
inline uint32_t AI_JudgeColAttrFunc(int32_t collResult) {
    AOM_MOD_HOOK(AI_JudgeColAttrFunc, collResult);
    // GetCollisionDBAttributeAdr returns an address; the 64-bit `ld` through it is at the call site.
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));
    uint64_t kind = flags & ::manager::kCollisionAttrCamOptMask;
    uint64_t high = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t low = flags & ::manager::kCollisionAttrMaterialMask;

    if (high == ::manager::kCollisionEtcHorseOnlyStop || high == ::manager::kCollisionEtcHorseAt ||
        high == ::manager::kCollisionEtcHorseAt2 || high == ::manager::kCollisionEtcHorseStopPasThrough ||
        high == ::manager::kCollisionEtcArrowThrough) {
        return 0;
    }

    if (low == ::manager::kCollisionMaterialWaterLow || low == ::manager::kCollisionMaterialGrassLong ||
        low == ::manager::kCollisionMaterialWater1Top || low == ::manager::kCollisionMaterialWater2Top ||
        low == ::manager::kCollisionMaterialWater3Top || low == ::manager::kCollisionMaterialWater4Top ||
        low == ::manager::kCollisionMaterialWater5Top || low == ::manager::kCollisionMaterialWater6Top ||
        low == ::manager::kCollisionMaterialWater7Top || low == ::manager::kCollisionMaterialWater8Top) {
        return 0;
    }

    return kind != ::manager::kCollisionCamOptLeave ? 1 : 0;
}

// Exact port of updateAreaExistFlag (RETAIL GAMECORE 0x40194838)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40187568 -- character class offsets
// UPGRADED: mods -- updateAreaExistFlag is hookable
//   Gets the current script object, updates it through ExecCharaGeometry,
//   checks whether its parent object's position is in an existing stage area,
//   and stores that byte flag in the class.
inline void updateAreaExistFlag() {
    AOM_MOD_HOOK(updateAreaExistFlag);
    // 40187570/78 + 40187598 + 401875b4: isys stack-swap on 0x40229AB0 (see the note above).

    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::CharacterClass* work =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::ExecCharaGeometry(static_cast<int64_t>(obj),
                                 reinterpret_cast<void*>(&gcGlobal()->frameCameraPos[0]));  // a1 = gcGlobalVar+0x370
    ::manager::LayoutClass* parent_work =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint32_t position = parent_work->posPtr.addr;
    uint32_t exists = StageManagerCheckAreaExist(::kernel::ps2mem::ps2ptr<const float>(position));
    work->areaExist = static_cast<uint8_t>(exists);
}

// Exact port of applyCameraScaling (RETAIL GAMECORE 0x401948F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40187628 -- a negative clip interval falls back to gcGlobalVar+0x190
// UPGRADED: mods -- applyCameraScaling is hookable
//   Gets the current script object and main camera, computes a camera scalar
//   with ViewIntervalClip, then passes the scalar and reciprocal to ExecScriptLwsOrientClass.
inline void applyCameraScaling() {
    AOM_MOD_HOOK(applyCameraScaling);
    // The body runs on the isys stack swapped in at 0x4024BCC0 (see the note above).

    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
    float clipDist = gcGlobal()->animeTime;
    float value = ::manager::ViewIntervalClip(static_cast<uint32_t>(obj), static_cast<int32_t>(camera), clipDist);
    if (value < 0.0f)
        value = gcGlobal()->animeDelta;  // 0x40194984 bc1tl
    camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
    // a2 = gcGlobalVar+0x370, the LWS-orient struct
    ::manager::ExecScriptLwsOrientClass(value, static_cast<int32_t>(obj), static_cast<int32_t>(camera),
                                        ::vu0::ps2_div(1.0f, value), &gcGlobal()->frameCameraPos[0]);
}

// Exact port of checkCameraRelation (PREVIEW GAMECORE 0x40187708)
// Name invented: not in the binary
// UPGRADED: mods -- checkCameraRelation is hookable
//   Runs a camera/object relation query. If it returns nonzero, stores that
//   result in the GAMECORE stack global and signals the current object.
inline void checkCameraRelation() {
    AOM_MOD_HOOK(checkCameraRelation);
    // 4018770c/14 + 40187734 + 40187750: isys stack-swap on 0x40229AB0 (see the note above).

    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
    float p12 = gcGlobal()->animeDelta;     // f12 = *0x40209190
    float p13 = gcGlobal()->animeDeltaInv;  // f13 = *0x40209194
    // De-misport (disasm 0x40187764-0x40187778, checkCameraRelation 0x40187708):
    // a0=obj, a1=cam, f12=p12=*(0x40209190), f13=p13=*(0x40209194).  Only the arg ORDER was
    // wrong (f12,f13 were passed first); the global addresses were already correct here.
    std::uintptr_t result = ::manager::ExecObjectAnimation(static_cast<int64_t>(static_cast<uint32_t>(obj)),
                                                           static_cast<uint32_t>(camera), p12, p13);
    cameraRelationResult() = static_cast<uint32_t>(result);  // 4018778c
    if (result != 0) {
        ::kernel::isysRequestDeleteObj(obj);
    }
}

// Exact port of forwardGlobalParams (PREVIEW GAMECORE 0x401877C8)
// Name invented: not in the binary
// UPGRADED: mods -- forwardGlobalParams is hookable
// The binary also loads f12 = *0x40209178; ExecLwsDemoOrientManagerObj never consumes it.
inline void forwardGlobalParams() {
    AOM_MOD_HOOK(forwardGlobalParams);
    // 401877d0/d8 + 401877f0 + 4018780c: isys stack-swap on 0x40229AB0 (see the note above).

    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    float p13 = gcGlobal()->gameDelta;  // f13 = *0x40209180
    ::manager::ExecLwsDemoOrientManagerObj(p13, static_cast<int>(obj));
}

extern int SCRGetGetGeometryPointerLegalParentObj(
    ::manager::GeometryPointer* geometry);  // gamecore/script/scr_get_obj_and_geo.h:123, GAMECORE 0x4013D540

// Exact port of execCharaGeometryGate (RETAIL GAMECORE 0x401940E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186D38 -- a negative ViewIntervalClip scale becomes gcGlobalVar +0x190
// UPGRADED: mods -- execCharaGeometryGate is hookable
inline void execCharaGeometryGate() {
    AOM_MOD_HOOK(execCharaGeometryGate);
    int32_t obj = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    void* camera = ::gamecore::get_main_cameraman_camera_obj();
    float scale = ::manager::ViewIntervalClip(
        static_cast<uint32_t>(obj), static_cast<int32_t>(reinterpret_cast<intptr_t>(camera)), gcGlobal()->animeTime);
    if (scale < 0.0f) {
        scale = gcGlobal()->animeDelta;
    }

    if (charClass->visible == 0) {
        return;
    }

    ::manager::CharacterClass* charClass2 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (charClass2->checkAreaExist != 0) {
        // Same cell and same callee as updateAreaExistFlag above: the +0x134 word is 0 for a
        // layout class with no placed geometry, and 40127ea8/eb0 read through it unguarded.
        uint32_t layoutPos =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->posPtr.addr;
        uint32_t areaExists = StageManagerCheckAreaExist(::kernel::ps2mem::ps2ptr<const float>(layoutPos));

        if (areaExists == 0 && charClass->characterType != ::manager::kCharacterTypeColossus) {
            ::manager::LayoutClass* parentLayout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
            bool legalParentIsTracked = false;
            if (parentLayout != 0 && parentLayout->hasGeometryPointer != 0) {
                int32_t legalParent = SCRGetGetGeometryPointerLegalParentObj(&parentLayout->geometryPointer);
                if (legalParent != 0) {
                    uint8_t objType =
                        ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(legalParent))
                            ->type;
                    legalParentIsTracked = (objType == 9 || objType == 0xd || objType == 0x16);
                }
            }
            if (!legalParentIsTracked && charClass->syncMode != ::manager::kSyncModeNormal &&
                charClass->demoMotionMode != 1 && charClass->characterType != 0xb) {
                return;
            }
        }
    }

    ::manager::ExecCharaGeometryPreprocess(gcGlobal()->gameTime, scale, ::vu0::ps2_div(1.0f, scale),
                                           static_cast<intptr_t>(obj));
}

// Exact port of simpleExecCharaGeometry (RETAIL GAMECORE 0x40194C90)
inline void simpleExecCharaGeometry(int32_t obj) {
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    void* camera = ::gamecore::get_main_cameraman_camera_obj();
    float scale = ::manager::ViewIntervalClip(
        static_cast<uint32_t>(obj), static_cast<int32_t>(reinterpret_cast<intptr_t>(camera)), gcGlobal()->animeTime);
    if (scale < 0.0f) {
        scale = gcGlobal()->animeDelta;
    }

    int64_t processed = 0;
    if (cc->visible != 0) {
        bool run = true;
        ::manager::CharacterClass* const cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (cc2->checkAreaExist != 0) {
            uint32_t layoutPos =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->posPtr.addr;
            if (StageManagerCheckAreaExist(::kernel::ps2mem::ps2ptr<const float>(layoutPos)) == 0 &&
                cc->characterType != ::manager::kCharacterTypeColossus) {
                ::manager::LayoutClass* parentLayout =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
                bool legalParentIsTracked = false;
                if (parentLayout != 0 && parentLayout->hasGeometryPointer != 0) {
                    int32_t legalParent = SCRGetGetGeometryPointerLegalParentObj(&parentLayout->geometryPointer);
                    if (legalParent != 0) {
                        uint8_t objType =
                            ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(legalParent))
                                ->type;
                        legalParentIsTracked = (objType == 9 || objType == 0xd || objType == 0x16);
                    }
                }
                run = legalParentIsTracked || cc->syncMode == ::manager::kSyncModeNormal || cc->demoMotionMode == 1 ||
                      cc->characterType == 0xb;
            }
        }
        if (run) {
            processed = ::manager::ExecCharaGeometryPreprocess(gcGlobal()->gameTime, scale, ::vu0::ps2_div(1.0f, scale),
                                                               static_cast<intptr_t>(obj));
        }
    }

    if (processed != 0) {
        ::manager::CharacterClass* const cc3 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        ::manager::ExecCharaGeometry(static_cast<int64_t>(obj),
                                     reinterpret_cast<void*>(&gcGlobal()->frameCameraPos[0]));
        uint32_t layoutPos =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->posPtr.addr;
        cc3->areaExist =
            static_cast<uint8_t>(StageManagerCheckAreaExist(::kernel::ps2mem::ps2ptr<const float>(layoutPos)));
    }
    ::manager::ExecCharaGeometryPostprocess(static_cast<int64_t>(obj));
}

}  // namespace gamecore
