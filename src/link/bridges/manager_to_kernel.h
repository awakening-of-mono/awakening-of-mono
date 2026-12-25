#include <cstdint>
namespace manager {

// The boot ELF's strcmp. A name read through a null cell is the zero-filled page 0 on the PS2.
int32_t strcmp(const char* a, const char* b) {
    using ::kernel::ps2mem::ps2ptr;
    return ::strcmp(ps2ptr<const char>(reinterpret_cast<std::uintptr_t>(a)),
                    ps2ptr<const char>(reinterpret_cast<std::uintptr_t>(b)));
}
// a2 is a POINTER to light data.  AddGlLightMan's caller passes its own EE-stack scratch, which
// on the host is a host-stack buffer wider than 32 bits, so it stays a pointer the whole way.
// Name invented: not in the binary
int32_t managerToKernelBridge(int32_t lightClass, int32_t* param1, uint8_t* lightData) {
    return ::manager::matchLight(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(lightClass))),
                                 param1, lightData);
}

// createScriptObj (MANAGER 0x4027FEE8), body in manager/nico/create_script_obj.h. `inline` is load-bearing:
// a namespace-scope NON-inline declaration makes MSVC emit the COMDAT eagerly instead of on use.
inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);
inline void scriptObjDestructor(int32_t obj);                       // manager/nico/create_script_obj.h
inline void lwsDemoOrientMgrDestructor(int32_t obj);                // manager/demo/lws_demo_orient_manager_obj.h
inline void scriptAnimationObjDestructor(int32_t obj);              // manager/geometry/script_layout.h
inline void scriptSpriteMenuObjImmediateDelete(int32_t obj);        // manager/nico/exec_script.h
inline void scriptSpriteMenuObjImmediateDeleteRetail(int32_t obj);  // manager/sprite/sprite_menu_retail_engine.h
inline void scriptSpriteObjImmediateDelete(int32_t obj);            // manager/nico/exec_script.h
inline void DeleteScriptSpriteObj(int32_t scriptSpriteObj);
inline void scriptObjImmediateDelete(int32_t obj);             // manager/nico/exec_script.h
inline void lwsDemoOrientMgrImmediateDelete(int32_t obj);      // manager/demo/lws_demo_orient_manager_obj.h
inline void scriptAnimationObjImmediateDelete(int32_t obj);    // manager/animation/delete_script_seg_obj.h
inline void layoutObjImmediateDeleteType10(int32_t obj);       // manager/geometry/layout_obj_child_links.h
inline void layoutObjDestructorType10(int32_t obj);            // manager/geometry/layout_obj_child_links.h
inline void DeleteScriptSpriteMenuObj(int32_t spriteMenuObj);  // manager/sprite/sprite_menu_class_accessors.h
inline void scriptCharObjImmediateDelete(int32_t obj);         // manager/model/reparent_child_objects.h
inline void scriptCharObjDestructor(int32_t obj);              // manager/model/reparent_child_objects.h
inline void scriptLayoutObjDestructor(int32_t obj);            // manager/geometry/script_layout.h
inline void scriptLayoutObjImmediateDelete(int32_t obj);       // manager/geometry/script_layout.h
inline void scriptLwsOriImmediateDelete(int32_t obj);          // manager/geometry/script_layout.h
inline void scriptLwsOriDestructor(int32_t obj);               // manager/geometry/script_layout.h
inline void animationDefObjDestructorNop(int32_t obj);         // manager/animation/script_animation.h
inline void subLinkObjDelete(int32_t obj);                     // manager/geometry/update_layout_class_geometry.h
inline void geoDispObjDestructorNop(int32_t obj);              // manager/geometry/create_geo_disp_obj.h
inline void geoDispObjImmediateDelete(int32_t obj);            // manager/geometry/create_geo_disp_obj.h
inline void meshInitNop(int32_t obj);                          // manager/model/mesh.h
inline void meshDeleteNop(int32_t obj);                        // manager/model/mesh.h
inline void scriptLwsOrientDefObjDestructorNop(int32_t obj);   // manager/game_util/near_to_aim_pitch.h
inline void ambientLightObjDestructorNop(int32_t obj);         // manager/game_util/interp_cntrl.h

}  // namespace manager

namespace kernel {
inline void isysModuleObjDestroyCallback(int32_t obj);
}  // kernel/isys/isys_backend.h
namespace gamecore {
inline void backStageGobjSave(int32_t objPtr);
}  // gamecore/stage/back_stage.h
namespace gamecore {
inline void searchAndNotify(uint32_t handle);
}  // gamecore/script/hint_work_start.h
namespace gamecore {
inline void eventScriptObjImmediateDelete(uint64_t scriptObj);
}  // gamecore/script/script_tasks/event_script_obj.h
namespace gamecore {
inline void eventScriptObjDestructor(uint64_t scriptObj);
}  // same file
namespace gamecore {
inline void delISysPathObj(void);
}
// rule 4(b): the object code addresses (header +0x14 / +0x18) kernel::isysCallObjCodeAddr can run.
static const bool s_isysHostObjFuncsRegistered = [] {
    namespace fn = ::kernel::name_registry::fn;
    ::kernel::isysHostObjFuncs()[fn::kernel::isysModuleObjDestroyCallback] =
        &::kernel::isysModuleObjDestroyCallback;  // isysCreateModuleObjExisted t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptObjDestructor] =
        &::manager::scriptObjDestructor;  // createScriptObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::lwsDemoOrientMgrDestructor] =
        &::manager::lwsDemoOrientMgrDestructor;  // CreateLwsDemoOrientManagerObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptAnimationObjDestructor] =
        &::manager::scriptAnimationObjDestructor;  // CreateScriptAnimationObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptSpriteMenuObjImmediateDelete] =
        &::manager::scriptSpriteMenuObjImmediateDelete;  // CreateScriptSpriteMenuObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptSpriteMenuObjImmediateDeleteRetail] =
        &::manager::scriptSpriteMenuObjImmediateDeleteRetail;  // RETAIL CreateScriptSpriteMenuObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptObjImmediateDelete] =
        &::manager::scriptObjImmediateDelete;  // createScriptObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::lwsDemoOrientMgrImmediateDelete] =
        &::manager::lwsDemoOrientMgrImmediateDelete;  // CreateLwsDemoOrientManagerObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptAnimationObjImmediateDelete] =
        &::manager::scriptAnimationObjImmediateDelete;  // RETAIL CreateScriptAnimationObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::DeleteScriptSpriteMenuObj] =
        &::manager::DeleteScriptSpriteMenuObj;  // CreateScriptSpriteMenuObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptSpriteObjImmediateDelete] =
        &::manager::scriptSpriteObjImmediateDelete;  // CreateScriptSpriteObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::DeleteScriptSpriteObj] =
        &::manager::DeleteScriptSpriteObj;  // CreateScriptSpriteObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::layoutObjImmediateDeleteType10] =
        &::manager::layoutObjImmediateDeleteType10;  // CreateLayoutObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::layoutObjDestructorType10] =
        &::manager::layoutObjDestructorType10;  // CreateLayoutObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptCharObjDestructor] =
        &::manager::scriptCharObjDestructor;  // CreateScriptCharObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptCharObjImmediateDelete] =
        &::manager::scriptCharObjImmediateDelete;  // CreateScriptCharObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptLayoutObjDestructor] =
        &::manager::scriptLayoutObjDestructor;  // CreateScriptLayoutObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::scriptLayoutObjImmediateDelete] =
        &::manager::scriptLayoutObjImmediateDelete;  // CreateScriptLayoutObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptLwsOriImmediateDelete] =
        &::manager::scriptLwsOriImmediateDelete;  // CreateScriptLwsOri +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptLwsOriDestructor] =
        &::manager::scriptLwsOriDestructor;  // CreateScriptLwsOri t0
    ::kernel::isysHostObjFuncs()[fn::manager::animationDefObjDestructorNop] =
        &::manager::animationDefObjDestructorNop;  // CreateAnimationDefObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::subLinkObjDelete] =
        &::manager::subLinkObjDelete;  // CreateSubLinkObj* +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::geoDispObjDestructorNop] =
        &::manager::geoDispObjDestructorNop;                                           // CreateGeoDispObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::meshInitNop] = &::manager::meshInitNop;  // meshCreate, CreateMeshObj t0
    ::kernel::isysHostObjFuncs()[fn::manager::meshDeleteNop] =
        &::manager::meshDeleteNop;  // meshCreate, CreateMeshObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::geoDispObjImmediateDelete] =
        &::manager::geoDispObjImmediateDelete;  // CreateGeoDispObj +0x18
    ::kernel::isysHostObjFuncs()[fn::manager::scriptLwsOrientDefObjDestructorNop] =
        &::manager::scriptLwsOrientDefObjDestructorNop;  // CreateScriptLwsOrientDefObj t0
    ::kernel::isysHostObjFuncs()[fn::gamecore::backStageGobjSave] =
        &::gamecore::backStageGobjSave;  // layout release lc+0x190 (loadStageObjectVisible setup+0x2c)
    ::kernel::isysHostObjFuncs()[fn::gamecore::searchAndNotify] =
        [](int32_t obj) {  // createScrEventDemoManager +0x18 (0x401FF130)
            ::gamecore::searchAndNotify(static_cast<uint32_t>(obj));
        };
    ::kernel::isysHostObjFuncs()[fn::manager::ambientLightObjDestructorNop] =
        &::manager::ambientLightObjDestructorNop;  // CreateAmbientLightObj t0
    ::kernel::isysHostObjFuncs()[fn::gamecore::eventScriptObjImmediateDelete] =
        [](int32_t obj) {  // createEventScriptObj +0x18
            ::gamecore::eventScriptObjImmediateDelete(static_cast<uint32_t>(obj));
        };
    ::kernel::isysHostObjFuncs()[fn::gamecore::eventScriptObjDestructor] = [](int32_t obj) {  // createEventScriptObj t0
        ::gamecore::eventScriptObjDestructor(static_cast<uint32_t>(obj));
    };
    ::kernel::isysHostObjFuncs()[fn::gamecore::delISysPathObj] = [](int32_t) {  // loadObj _PathObject t0
        ::gamecore::delISysPathObj();
    };
    return true;
}();

namespace gamecore {
inline void SCRReleaseBossWork(void* bossWork);
inline void checkGeometryForProcessing2(std::int32_t param1);
}
extern "C" void aomcc_scriptChar_execReleaseCallback(std::uint32_t ps2CodeWord, std::int32_t a0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::SCRReleaseBossWork:  // SCRReleaseBossWork, every boss start; a0 = the boss work
        ::gamecore::SCRReleaseBossWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::checkGeometryForProcessing2:  // the player's state init (0x4016E994); a0 = the player object
        ::gamecore::checkGeometryForProcessing2(static_cast<std::int32_t>(a0));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("script-char release callback", ps2CodeWord, "(a0=0x%08x)",
                                             static_cast<unsigned>(a0));
}

namespace gamecore {
inline uintptr_t BatInitFunc(float (*posInOut)[4], uintptr_t quat, uintptr_t geoOut, uintptr_t layoutPointAddr,
                             uintptr_t loadedCount);
inline void* KiteGroundInitFunc(uint32_t* outPos, uintptr_t outQuat, uintptr_t outGeometry, uintptr_t layoutPoint,
                                uintptr_t loadedCount);
inline std::uintptr_t KiteInitFunc(float* posInOut, std::uintptr_t quat, std::uintptr_t geoOut,
                                   std::uintptr_t layoutPointAddr,
                                   std::uintptr_t loadedCount);  // ai/kite_ai.h
inline std::uint8_t* GexInitFunc(uintptr_t dbPlaneOut, uintptr_t quat, uintptr_t wallOut, uintptr_t obj,
                                 uintptr_t loadedCount);  // nico/ai_util/damage_checks_...h
inline std::uint8_t* GexCeilInitFunc(uintptr_t dbPlaneOut, uintptr_t quat, uintptr_t wallOut, uintptr_t obj,
                                     uintptr_t loadedCount);  // same file
inline std::uint8_t* GexWallInitFunc(float scale, uintptr_t dbPlaneOut, uintptr_t quat, uintptr_t wallOut,
                                     uintptr_t obj, uintptr_t loadedCount);  // same file
inline uintptr_t NamazuInitFunc(float (*posInOut)[4], uintptr_t quat, uintptr_t geoOut, uintptr_t layoutPointAddr,
                                uintptr_t loadedCount);  // wildlife/small_animals.h
}
// rule 4(b): the SH_SmallAnimalTypeDEFAULT record's +0x18 word is a PS2 code address;
// searchObjectsInRangeVU0 `jalr`s it at 0x401A13EC with a0 = pos, a1 = quat, a2 = geometry out,
// a3 = the point record, t0 = flag, and keeps v0. Any other word is a miss and returns 0.
extern "C" std::uint32_t aomcc_smallAnimal_execInitFunc(std::uint32_t ps2CodeWord, float* pos, float* quat,
                                                        std::uint8_t* geoOut, std::uint32_t pointRec,
                                                        std::int32_t flag) {
    const uintptr_t a0 = reinterpret_cast<uintptr_t>(pos);
    const uintptr_t a1 = reinterpret_cast<uintptr_t>(quat);
    const uintptr_t a2 = reinterpret_cast<uintptr_t>(geoOut);
    const uintptr_t a3 = pointRec;
    const uintptr_t t0 = static_cast<uintptr_t>(static_cast<intptr_t>(flag));
    auto retWord = [](const void* p) { return static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(p)); };
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::BatInitFunc:
        return static_cast<std::uint32_t>(::gamecore::BatInitFunc(reinterpret_cast<float (*)[4]>(pos), a1, a2, a3, t0));
    case fn::gamecore::KiteGroundInitFunc:
        return retWord(::gamecore::KiteGroundInitFunc(reinterpret_cast<uint32_t*>(pos), a1, a2, a3, t0));
    case fn::gamecore::KiteInitFunc:
        return static_cast<std::uint32_t>(::gamecore::KiteInitFunc(pos, a1, a2, a3, t0));
    case fn::gamecore::GexInitFunc:
        return retWord(::gamecore::GexInitFunc(a0, a1, a2, a3, t0));
    case fn::gamecore::GexCeilInitFunc:
        return retWord(::gamecore::GexCeilInitFunc(a0, a1, a2, a3, t0));
    case fn::gamecore::GexWallInitFunc:
        // UNRECOVERABLE: GexWallInitFunc never writes f12 and GetInitWallFunc reads it
        // (0x4019F654 `mul.s f12,f12,f14`), so the value is whatever the caller's loop left in
        // f12 -- the last FP callee of the previous iteration's loadObj, or of the code before
        // the loop. Choice: 1.0f. Tie-breaker: 0.0f makes AI_GetRandomRectOfsXY divide by a
        // zero inner width and push the gecko to the float limit; 1.0 is the identity scale.
        return retWord(::gamecore::GexWallInitFunc(1.0f, a0, a1, a2, a3, t0));
    case fn::gamecore::NamazuInitFunc:
        return static_cast<std::uint32_t>(
            ::gamecore::NamazuInitFunc(reinterpret_cast<float (*)[4]>(pos), a1, a2, a3, t0));
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("small-animal init", ps2CodeWord);
    return 0;
}
