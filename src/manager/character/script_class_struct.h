#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/isys/isys_link_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../geometry/layout_class_struct.h"
#include "../collision/damage_class_struct.h"
#include "script_class_header_struct.h"

// What the script class getters return, the object +0x20.
namespace manager {

struct CharacterClass;

// The 8 bytes childGroupManager320 / childGroupManager11F0 hold: an active byte and the child group isysInitGroup
// sets up at +2.
struct ChildGroupManager {  // guess
    std::uint8_t active;    // guess
    std::uint8_t pad01[0x1];
    ::kernel::IsysGroupHead group;  // guess
    std::uint8_t pad06[0x2];
};
static_assert(offsetof(ChildGroupManager, active) == 0x0);
static_assert(offsetof(ChildGroupManager, group) == 0x2);
static_assert(sizeof(ChildGroupManager) == 0x8);

// CreateScriptCharObj: _isysCreateObj kind 9, object 0x1230 (a2 at 0x402923B0). GetScriptCharacterClass returns the object +0x20.
struct ScriptCharacterClass {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    ScriptClassHeader header;
    CharacterClass character70;
    std::int32_t cameraTargetLookAtNodeId;
    std::int32_t subjectiveCameraLwsAnimationParam;
    std::int32_t objectCallback;  // guess
    std::int32_t ownedMemory;     // guess
    Ptr32<void> aiWork;
    std::int32_t externalControl;  // guess
    std::int32_t releaseCallback;
    std::int32_t releaseCallbackArg;
};
static_assert(offsetof(ScriptCharacterClass, header) == 0x0);
static_assert(offsetof(ScriptCharacterClass, character70) == 0x70);
static_assert(offsetof(ScriptCharacterClass, cameraTargetLookAtNodeId) == 0x11F0);
static_assert(offsetof(ScriptCharacterClass, subjectiveCameraLwsAnimationParam) == 0x11F4);
static_assert(offsetof(ScriptCharacterClass, objectCallback) == 0x11F8);
static_assert(offsetof(ScriptCharacterClass, ownedMemory) == 0x11FC);
static_assert(offsetof(ScriptCharacterClass, aiWork) == 0x1200);
static_assert(offsetof(ScriptCharacterClass, externalControl) == 0x1204);
static_assert(offsetof(ScriptCharacterClass, releaseCallback) == 0x1208);
static_assert(offsetof(ScriptCharacterClass, releaseCallbackArg) == 0x120C);
static_assert(sizeof(ScriptCharacterClass) == 0x1210);

// CreateScriptLwsOri: _isysCreateObj kind 0x16, object 0x1250 (a2 at 0x40292EE8). GetScrLwsOriClass returns the object +0x20.
struct ScriptLwsOriClass {
    ScriptClassHeader header;
    CharacterClass character70;
    std::uint8_t childGroupManager11F0[8];
    std::int32_t definfo;       // guess
    std::int32_t lwsDef;        // guess
    std::int32_t nodeTrsArray;  // guess
    std::int32_t ownedMemory;   // guess
    std::int32_t unused_1208;   // only zeroed
    std::int32_t releaseCallback;
    std::int32_t releaseCallbackArg;
    std::int32_t motionPassCount;  // guess
    float quatBlend;               // guess
    std::int32_t treeId;           // guess
    std::int32_t unused_1220;      // written, never read
    std::int32_t fruitId;          // guess
    std::uint8_t pad1228[0x8];
};
static_assert(offsetof(ScriptLwsOriClass, header) == 0x0);
static_assert(offsetof(ScriptLwsOriClass, character70) == 0x70);
static_assert(offsetof(ScriptLwsOriClass, childGroupManager11F0) == 0x11F0);
static_assert(offsetof(ScriptLwsOriClass, definfo) == 0x11F8);
static_assert(offsetof(ScriptLwsOriClass, lwsDef) == 0x11FC);
static_assert(offsetof(ScriptLwsOriClass, nodeTrsArray) == 0x1200);
static_assert(offsetof(ScriptLwsOriClass, ownedMemory) == 0x1204);
static_assert(offsetof(ScriptLwsOriClass, unused_1208) == 0x1208);
static_assert(offsetof(ScriptLwsOriClass, releaseCallback) == 0x120C);
static_assert(offsetof(ScriptLwsOriClass, releaseCallbackArg) == 0x1210);
static_assert(offsetof(ScriptLwsOriClass, motionPassCount) == 0x1214);
static_assert(offsetof(ScriptLwsOriClass, quatBlend) == 0x1218);
static_assert(offsetof(ScriptLwsOriClass, treeId) == 0x121C);
static_assert(offsetof(ScriptLwsOriClass, unused_1220) == 0x1220);
static_assert(offsetof(ScriptLwsOriClass, fruitId) == 0x1224);
static_assert(sizeof(ScriptLwsOriClass) == 0x1230);

// CreateScriptLayoutObj: _isysCreateObj kind 0xB, object 0x300 (a2 at 0x40292774). GetScriptLayoutClass also returns kind 0xD, whose class starts with this one (ScriptAnimationClass).
struct ScriptLayoutClass {
    ScriptClassHeader header;
    LayoutClass layout70;
    union {
        std::uint8_t damageClass[160];
        DamageClass damage230;
    };
    std::int32_t letterProcMode;
    std::int32_t workPartition;  // guess
    std::int32_t work;           // guess
    std::int32_t paramRef;       // guess
};
static_assert(offsetof(ScriptLayoutClass, header) == 0x0);
static_assert(offsetof(ScriptLayoutClass, layout70) == 0x70);
static_assert(offsetof(ScriptLayoutClass, damageClass) == 0x230);
static_assert(offsetof(ScriptLayoutClass, damage230) == 0x230);
static_assert(offsetof(ScriptLayoutClass, letterProcMode) == 0x2D0);
static_assert(offsetof(ScriptLayoutClass, workPartition) == 0x2D4);
static_assert(offsetof(ScriptLayoutClass, work) == 0x2D8);
static_assert(offsetof(ScriptLayoutClass, paramRef) == 0x2DC);
static_assert(sizeof(ScriptLayoutClass) == 0x2E0);

// CreateScriptAnimationObj: _isysCreateObj kind 0xD, object 0x390 (a2 at 0x4028C1B8). GetScriptAnimationClass returns the
// object +0x20. The head is the script layout class: GetScriptLayoutClass returns this class for kind 0xD, and
// CreateScriptAnimationObj runs InitScriptLayoutObj on the object (0x4028C2DC).
// One 8-byte entry of ScriptAnimationClass::entryObjs, one per AnimationDefClass element.
struct ScriptAnimationEntry {  // guess
    std::int32_t nodeObj;      // the element's layout object; 0 for a non-object element  // guess
    std::uint32_t resource;    // a non-object element's record (fog, texture bind)  // guess
};
static_assert(offsetof(ScriptAnimationEntry, nodeObj) == 0x0);
static_assert(offsetof(ScriptAnimationEntry, resource) == 0x4);
static_assert(sizeof(ScriptAnimationEntry) == 0x8);

struct ScriptAnimationClass {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    ScriptLayoutClass scriptLayout;
    AnimationClass animation2E0;
    std::uint8_t childGroupManager320[8];
    std::int32_t animDefClass;       // guess
    std::int32_t animDefSegElement;  // guess
    std::int32_t animObjResource;    // guess
    std::int32_t resource;
    std::int32_t entryObjs;  // guess
    Ptr32<JudgeVolumeClass> judgeVolume33C;
    std::int32_t playedFrames;     // guess
    std::int32_t damageRecvGroup;  // guess
    std::int32_t
        notifyPtr;  // gets the synced frame each motion sync, and 1 when the object is deleted mid-play  // guess
    std::int32_t clothCount;  // guess
    std::int32_t motSyncSlotId;
    std::int32_t clothWork;  // guess
    std::int32_t geometryOverrideCallBackFunc;
    std::int32_t geometryOverrideCallBackArg;  // guess
    std::int32_t childEntryGroup;
    std::int8_t playMode;
    std::int8_t followCollisionSurface;  // guess
    std::int8_t startFrame;              // guess
    std::int8_t useCarrierGeometry;      // guess
    std::int8_t useSingleBone;           // guess
    std::int8_t animUpdatedOnce;  // ExecObjectAnimation: with useSingleBone set, the entry pass runs once  // guess
    std::uint8_t pad36A[0x6];
};
static_assert(offsetof(ScriptAnimationClass, scriptLayout) == 0x0);
static_assert(offsetof(ScriptAnimationClass, animation2E0) == 0x2E0);
static_assert(offsetof(ScriptAnimationClass, childGroupManager320) == 0x320);
static_assert(offsetof(ScriptAnimationClass, animDefClass) == 0x328);
static_assert(offsetof(ScriptAnimationClass, animDefSegElement) == 0x32C);
static_assert(offsetof(ScriptAnimationClass, animObjResource) == 0x330);
static_assert(offsetof(ScriptAnimationClass, resource) == 0x334);
static_assert(offsetof(ScriptAnimationClass, entryObjs) == 0x338);
static_assert(offsetof(ScriptAnimationClass, judgeVolume33C) == 0x33C);
static_assert(offsetof(ScriptAnimationClass, playedFrames) == 0x340);
static_assert(offsetof(ScriptAnimationClass, damageRecvGroup) == 0x344);
static_assert(offsetof(ScriptAnimationClass, notifyPtr) == 0x348);
static_assert(offsetof(ScriptAnimationClass, clothCount) == 0x34C);
static_assert(offsetof(ScriptAnimationClass, motSyncSlotId) == 0x350);
static_assert(offsetof(ScriptAnimationClass, clothWork) == 0x354);
static_assert(offsetof(ScriptAnimationClass, geometryOverrideCallBackFunc) == 0x358);
static_assert(offsetof(ScriptAnimationClass, geometryOverrideCallBackArg) == 0x35C);
static_assert(offsetof(ScriptAnimationClass, childEntryGroup) == 0x360);
static_assert(offsetof(ScriptAnimationClass, playMode) == 0x364);
static_assert(offsetof(ScriptAnimationClass, followCollisionSurface) == 0x365);
static_assert(offsetof(ScriptAnimationClass, startFrame) == 0x366);
static_assert(offsetof(ScriptAnimationClass, useCarrierGeometry) == 0x367);
static_assert(offsetof(ScriptAnimationClass, useSingleBone) == 0x368);
static_assert(offsetof(ScriptAnimationClass, animUpdatedOnce) == 0x369);
static_assert(sizeof(ScriptAnimationClass) == 0x370);

// The script objects by kind: the isys header, then the class at +0x20.
struct ScriptCharObj {
    ::kernel::IsysObj header;
    std::uint32_t letterPost;
    ScriptCharacterClass scriptCharacter20;
};
static_assert(offsetof(ScriptCharObj, header) == 0x0);
static_assert(offsetof(ScriptCharObj, letterPost) == 0x1C);
static_assert(offsetof(ScriptCharObj, scriptCharacter20) == 0x20);
static_assert(sizeof(ScriptCharObj) == 0x1230);

struct ScriptLwsOrientObj {
    ::kernel::IsysObj header;
    std::uint32_t letterPost;
    ScriptLwsOriClass scriptLwsOri20;
};
static_assert(offsetof(ScriptLwsOrientObj, header) == 0x0);
static_assert(offsetof(ScriptLwsOrientObj, letterPost) == 0x1C);
static_assert(offsetof(ScriptLwsOrientObj, scriptLwsOri20) == 0x20);
static_assert(sizeof(ScriptLwsOrientObj) == 0x1250);
// Code shared by kinds 9 and 0x16 forms the CharacterClass at +0x90 through ScriptCharObj.
static_assert(offsetof(ScriptCharObj, scriptCharacter20) + offsetof(ScriptCharacterClass, character70) ==
              offsetof(ScriptLwsOrientObj, scriptLwsOri20) + offsetof(ScriptLwsOriClass, character70));

struct ScriptAnimationObj {
    ::kernel::IsysObj header;
    std::uint32_t letterPost;
    ScriptAnimationClass scriptAnimation20;
};
static_assert(offsetof(ScriptAnimationObj, header) == 0x0);
static_assert(offsetof(ScriptAnimationObj, letterPost) == 0x1C);
static_assert(offsetof(ScriptAnimationObj, scriptAnimation20) == 0x20);
static_assert(sizeof(ScriptAnimationObj) == 0x390);
struct ScriptLayoutObj {
    ::kernel::IsysObj header;
    std::uint32_t letterPost;
    ScriptLayoutClass scriptLayout20;
};
static_assert(offsetof(ScriptLayoutObj, header) == 0x0);
static_assert(offsetof(ScriptLayoutObj, letterPost) == 0x1C);
static_assert(offsetof(ScriptLayoutObj, scriptLayout20) == 0x20);
static_assert(sizeof(ScriptLayoutObj) == 0x300);

// Code shared by kinds 9, 0xD and 0x16 forms the LayoutClass at +0x90 (GetLayoutClass) through ScriptCharObj.
static_assert(offsetof(ScriptAnimationObj, scriptAnimation20) + offsetof(ScriptAnimationClass, scriptLayout) +
                  offsetof(ScriptLayoutClass, layout70) ==
              offsetof(ScriptCharObj, scriptCharacter20) + offsetof(ScriptCharacterClass, character70) +
                  offsetof(CharacterClass, layout));

}  // namespace manager
