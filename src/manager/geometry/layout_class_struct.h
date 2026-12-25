#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "geometry_pointer_struct.h"
#include "../model/disp_model_class_struct.h"
#include "../animation/script_animation_info_struct.h"
#include "geo_dynamics_struct.h"

// The layout class GetLayoutClass returns (RETAIL): obj+0x20 in a layout (10), camera (0x11) or light (0x13)
// object, obj+0x90 in a character (9/0xD/0x16) or script layout (0xB) object. A character class starts
// with one. Size: CreateLayoutObj allocates a 0x1E0 type-10 object with the class at +0x20, and the
// camera object's position (get_camera_position) sits at +0x1E0, right after its class at +0x20.
namespace kernel {
struct Mat4;
}

namespace manager {

struct ClothWork;

enum MotionNodeIdFlags : std::uint32_t {
    kMotionOptionNode = 0x10000u,  // guess
};

enum LayoutMatrixFlags : std::uint8_t {  // guess
    kLayoutNodeQuats = 0x01u,            // guess
    kLayoutNodeWorld = 0x02u,            // guess
    kLayoutNodeScaled = 0x04u,           // guess
    kLayoutNodeSkin = 0x08u,             // guess
    kLayoutNodeInverse = 0x10u,          // guess
    kLayoutNodePastInverse = 0x20u,      // guess
    kLayoutNodePastToCurrent = 0x40u,    // guess
    kLayoutNodeCurrentToPast = 0x80u,    // guess
};

// LayoutClass::collisionWork bit 31: the word holds the retry script's handle while the work is pending.
inline constexpr std::uint32_t kLayoutCollisionWorkPending = 0x80000000u;

// Embedded sub-objects (geometry pointer, two-way links) are opaque blocks until their own unit.
struct LayoutClass {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    float basePos[4];  // setup block +0x28; pos is set to it plus +0x2C  // guess
    float pos[4];
    float prevPos[4];
    float velocity[4];
    float rootPos[4];  // guess
    float quat[4];
    float parentLocalQuat[4];  // UpdateLayoutClassParentGeometry: quat = this * the parent's // guess
    float parentLocalPos[4];   // guess
    float rootQuat[4];         // guess
    float scale[4];            // w = the largest of x, y, z
    float invScale[4];
    float prevInvScale[4];  // guess
    GeometryPointer geometryPointer;
    std::uint8_t parentLink[0x0C];  // a two-way link node, owner = the object // guess
    std::uint8_t childLinks[0x0C];  // the children's parentLink chain
    std::uint8_t vColLinks[0x0C];   // guess
    std::int32_t hasGeometryPointer;
    std::uint8_t pad128[0x08];
    Ptr32<const char> name;  // setup block +0x00 (DebugIsPlayer strcmps it)
    Ptr32<float> posPtr;
    Ptr32<float> prevPosPtr;
    Ptr32<float> quatPtr;
    std::uint32_t sortObj;  // a 0xF0 sort entry, or 0xDEADFACE when the object has nothing to draw
    Ptr32<DispModelClass> dispBlock;
    std::int32_t collisionWorkSize;  // guess
    std::int32_t debugResetFunc;     // a GAMECORE code address (Set/CallLayoutObjDebugResetFunc)
    std::uint8_t debugMoveMode;
    std::uint8_t immediateFlushed;
    std::uint8_t pad152[0x02];
    // 0x154..0x170: per-node arrays from allocInitTransformMatrices (one 0x40 matrix per node), suffix = the
    // matrixFlags bit.
    Ptr32<float> nodeQuats;  // bit 0x01
    Ptr32<::kernel::Mat4> nodeMatrices2;
    Ptr32<::kernel::Mat4> nodeMatrices4;
    Ptr32<::kernel::Mat4> nodeMatrices8;
    Ptr32<::kernel::Mat4> nodeMatrices10;
    Ptr32<::kernel::Mat4> nodeMatrices20;
    Ptr32<::kernel::Mat4> nodeMatrices40;
    Ptr32<::kernel::Mat4> nodeMatrices80;
    std::uint32_t collisionWork;  // bit 31 set: the retry script's handle while the work is pending
    Ptr32<ClothWork> clothWork;
    Ptr32<void> collisionEntry;  // setup block +0x14; script-animation objects reuse it for their first child // guess
    Ptr32<void> clothDefs;       // alias objects: the aliased cloth link // guess
    Ptr32<void> collisionData;
    std::uint32_t unused_188;  // written, never read: a copy of ScriptObjDef::unused_5C
    std::uint32_t
        parentFunc;  // a PS2 code word (setup block +0x70); GetCharaRootDynamics calls it when parented // guess
    std::uint32_t saveGeoFunc;           // a PS2 code word (setup block +0x74), called by SaveLayoutObjGeo // guess
    Ptr32<void> aliasTarget;             // guess
    std::uint32_t lightParent;           // _CalcLightLayoutObj // guess
    Ptr32<GeoDynamics> geoDynamics;      // guess
    std::uint32_t unused_groupSheetRec;  // written, never read: a copy of ScriptObjDef::groupSheetRec
    Ptr32<void> ownerObj;                // setup block +0x54
    Ptr32<void> cameraTargetParams;      // 0x10 bytes (setup block +0x44..+0x50); camera place segments // guess
    std::uint32_t cameraCondMode;        // per-boss camera and state flags // guess
    std::uint8_t pad1B0[0x04];
    std::int16_t nbNodes;           // setup block +0x04 (halfword), read signed
    std::uint8_t billboard;         // guess
    std::uint8_t cameraAttachMode;  // guess
    std::int8_t collisionEnable;    // lb
    std::uint8_t pad1B9[0x01];
    std::uint8_t flushed;
    std::uint8_t collisionActive;  // guess
    std::uint8_t matrixFlags;      // the flags word allocInitTransformMatrices stores as a byte
    std::uint8_t pad1BD[0x03];
};
static_assert(offsetof(LayoutClass, basePos) == 0x00);
static_assert(offsetof(LayoutClass, pos) == 0x10);
static_assert(offsetof(LayoutClass, prevPos) == 0x20);
static_assert(offsetof(LayoutClass, velocity) == 0x30);
static_assert(offsetof(LayoutClass, rootPos) == 0x40);
static_assert(offsetof(LayoutClass, quat) == 0x50);
static_assert(offsetof(LayoutClass, parentLocalQuat) == 0x60);
static_assert(offsetof(LayoutClass, parentLocalPos) == 0x70);
static_assert(offsetof(LayoutClass, rootQuat) == 0x80);
static_assert(offsetof(LayoutClass, scale) == 0x90);
static_assert(offsetof(LayoutClass, invScale) == 0xA0);
static_assert(offsetof(LayoutClass, prevInvScale) == 0xB0);
static_assert(offsetof(LayoutClass, geometryPointer) == 0xC0);
static_assert(offsetof(LayoutClass, parentLink) == 0x100);
static_assert(offsetof(LayoutClass, childLinks) == 0x10C);
static_assert(offsetof(LayoutClass, vColLinks) == 0x118);
static_assert(offsetof(LayoutClass, hasGeometryPointer) == 0x124);
static_assert(offsetof(LayoutClass, name) == 0x130);
static_assert(offsetof(LayoutClass, posPtr) == 0x134);
static_assert(offsetof(LayoutClass, prevPosPtr) == 0x138);
static_assert(offsetof(LayoutClass, quatPtr) == 0x13C);
static_assert(offsetof(LayoutClass, sortObj) == 0x140);
static_assert(offsetof(LayoutClass, dispBlock) == 0x144);
static_assert(offsetof(LayoutClass, collisionWorkSize) == 0x148);
static_assert(offsetof(LayoutClass, debugResetFunc) == 0x14C);
static_assert(offsetof(LayoutClass, debugMoveMode) == 0x150);
static_assert(offsetof(LayoutClass, immediateFlushed) == 0x151);
static_assert(offsetof(LayoutClass, nodeQuats) == 0x154);
static_assert(offsetof(LayoutClass, nodeMatrices2) == 0x158);
static_assert(offsetof(LayoutClass, nodeMatrices4) == 0x15C);
static_assert(offsetof(LayoutClass, nodeMatrices8) == 0x160);
static_assert(offsetof(LayoutClass, nodeMatrices10) == 0x164);
static_assert(offsetof(LayoutClass, nodeMatrices20) == 0x168);
static_assert(offsetof(LayoutClass, nodeMatrices40) == 0x16C);
static_assert(offsetof(LayoutClass, nodeMatrices80) == 0x170);
static_assert(offsetof(LayoutClass, collisionWork) == 0x174);
static_assert(offsetof(LayoutClass, clothWork) == 0x178);
static_assert(offsetof(LayoutClass, collisionEntry) == 0x17C);
static_assert(offsetof(LayoutClass, clothDefs) == 0x180);
static_assert(offsetof(LayoutClass, collisionData) == 0x184);
static_assert(offsetof(LayoutClass, unused_188) == 0x188);
static_assert(offsetof(LayoutClass, parentFunc) == 0x18C);
static_assert(offsetof(LayoutClass, saveGeoFunc) == 0x190);
static_assert(offsetof(LayoutClass, aliasTarget) == 0x194);
static_assert(offsetof(LayoutClass, lightParent) == 0x198);
static_assert(offsetof(LayoutClass, geoDynamics) == 0x19C);
static_assert(offsetof(LayoutClass, unused_groupSheetRec) == 0x1A0);
static_assert(offsetof(LayoutClass, ownerObj) == 0x1A4);
static_assert(offsetof(LayoutClass, cameraTargetParams) == 0x1A8);
static_assert(offsetof(LayoutClass, cameraCondMode) == 0x1AC);
static_assert(offsetof(LayoutClass, nbNodes) == 0x1B4);
static_assert(offsetof(LayoutClass, billboard) == 0x1B6);
static_assert(offsetof(LayoutClass, cameraAttachMode) == 0x1B7);
static_assert(offsetof(LayoutClass, collisionEnable) == 0x1B8);
static_assert(offsetof(LayoutClass, flushed) == 0x1BA);
static_assert(offsetof(LayoutClass, collisionActive) == 0x1BB);
static_assert(offsetof(LayoutClass, matrixFlags) == 0x1BC);
static_assert(sizeof(LayoutClass) == 0x1C0);

// Kind 0xA: CreateLayoutObj, CreateLayoutObjVU0Secure and CreateAliasLayoutObj make 0x1E0 bytes; GetLayoutClass
// returns +0x20 (0x40276F84).
struct LayoutObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    LayoutClass layout20;
};
static_assert(offsetof(LayoutObj, header) == 0x0);
static_assert(offsetof(LayoutObj, pad1C) == 0x1C);
static_assert(offsetof(LayoutObj, layout20) == 0x20);
static_assert(sizeof(LayoutObj) == 0x1E0);

// The block after a light object's layout class (layout class +0x1C0): CreateLightObj and InitLightObj copy
// LightObjCreateParam +0x7C..+0xA7 into it, which initLightObj fills from LightObjDef +0x4..+0x27. No retail
// function reads it, and no NICO.DAT module creates a light object.
struct LightObjParams {  // guess
    std::int32_t unused_00;
    std::uint8_t pad04[0xC];
    float unused_10[4];
    float unused_20[4];
    float unused_30;
    float unused_34;
    std::uint8_t pad38[0x8];
};
static_assert(offsetof(LightObjParams, unused_00) == 0x00);
static_assert(offsetof(LightObjParams, unused_10) == 0x10);
static_assert(offsetof(LightObjParams, unused_20) == 0x20);
static_assert(offsetof(LightObjParams, unused_30) == 0x30);
static_assert(offsetof(LightObjParams, unused_34) == 0x34);
static_assert(sizeof(LightObjParams) == 0x40);

// Kind 0x13: CreateLightObj makes 0x220 bytes; GetLightClass returns +0x20 as a LayoutClass (0x4027ECBC).
struct LightObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    LayoutClass layout20;
    LightObjParams params1E0;  // guess
};
static_assert(offsetof(LightObj, header) == 0x0);
static_assert(offsetof(LightObj, pad1C) == 0x1C);
static_assert(offsetof(LightObj, layout20) == 0x20);
static_assert(offsetof(LightObj, params1E0) == 0x1E0);
static_assert(sizeof(LightObj) == 0x220);

}  // namespace manager

#include "../collision/collision_db_header_struct.h"
#include "../effects/wind_emitter_struct.h"
#include "script_obj_def_struct.h"
#include "../lighting/light_obj_def_struct.h"
