#include "../character/character_class_struct.h"
#include "../character/script_class_struct.h"
#include "damage_class_struct.h"
#include "damage_def_struct.h"
#include "../geometry/script_obj_def_struct.h"

enum DamageDefFlags : std::int32_t {
    kDamageDefLineOfSight = 0x10000,  // guess
};

inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const uint32_t* quat,
                                          const uint32_t* pos);

// Exact port of GetDamageClass (PREVIEW MANAGER 0x402DF4A0)
// UPGRADED: mods -- GetDamageClass is hookable
inline ::manager::DamageClass* GetDamageClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetDamageClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    const uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(o)->type;  // 0x402DF4B0: lbu a1,8(a2)
    if (type == ::kernel::kScriptLayoutObj) {                                  // 0x402DF4B4, tested FIRST
        return &::manager::GetScriptLayoutClass(o)->damage230;                 // 0x402DF500 / 0x402DF50C
    } else if (type < 0x0C) {                                                  // 0x402DF4B8: slti v0,a1,12
        if (type == ::kernel::kScriptCharObj) {                                // 0x402DF4C8
            return &::manager::GetCharacterClass(o)->damage;                   // 0x402DF4F0 / 0x402DF4FC
        }
        return nullptr;                                              // 0x402DF4CC: daddu v0,zero,zero
    } else if (type == ::kernel::kScriptAnimationObj) {              // 0x402DF4D8
        return &GetScriptAnimationClass(o)->scriptLayout.damage230;  // 0x402DF510 / 0x402DF518
    } else {
        if (type == ::kernel::kScriptLwsOrientObj)
            return &reinterpret_cast<::manager::ScriptLwsOrientObj*>(o)
                        ->scriptLwsOri20.character70.damage;  // 0x402DF4E4: addiu v0,a2,656
        return nullptr;                                       // 0x402DF4EC
    }
}

// Exact port of SendDamageLetter (PREVIEW MANAGER 0x402DECA8)
// UPGRADED: mods -- SendDamageLetter is hookable
inline void SendDamageLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, const float* posData) {
    AOM_MOD_HOOK(SendDamageLetter, ownerObj, targetObj, damageDef, posData);
    int32_t headerPtr = 0;  // sp+0xa0
    int32_t bodyPtr = 0;    // sp+0xa4
    int32_t letter = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::create_letter(&headerPtr, &bodyPtr, ::damageLetterTypeB(), 0, targetObj))));  // 4012ece8
    // header staging (0x18): {ownerObj, pos[0..3], damageDef}    // 4012ed10..4012ed28
    ::manager::DamageSphereLetter header;
    header.ownerObj = static_cast<std::uint32_t>(ownerObj);
    std::memcpy(header.sphere, posData, 16);
    header.damageDef = static_cast<std::uint32_t>(damageDef);
    // body staging (0x60): +0 = 0, +0x10 = ownerObj, +0x14 = damageDef,
    // +0x20 = geometry-pointer global state; +4..+0xF stay uninitialized (binary).
    ::manager::DamageLetterBody body;
    body.isDirect = 0;                          // 4012ed60 (delay)
    std::memset(&body.ownerObj, 0, 0x50);       // 4012ed5c memset
    body.ownerObj = ownerObj;                   // 4012ed88
    body.damageDef = damageDef;                 // 4012ed8c
    float posQuad[4];                           // sp+0x20 (re-staged)
    std::memcpy(posQuad, posData, 16);          // 4012ed84 sq
    posQuad[3] = 1.0f;                          // 4012ed94 swc1 +0x2c (w)
    SetGeometryPointerGlobalState(&body.geo20,  // 4012ed90 (reloc-named)
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(IdentityQuaternion)),
                                  reinterpret_cast<uint32_t*>(posQuad));
    ::manager::DamageLetterRegionA* const h =
        ::kernel::ps2mem::ps2ptr<::manager::DamageLetterRegionA>(static_cast<std::uint32_t>(headerPtr));
    h->filterFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::damageLetterFilterSphere);  // 4012eda8 header callback
    std::memcpy(h->bytes10, &header, 0x18);                               // 4012edb0 memcpy
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(bodyPtr)), &body,
                0x60);  // 4012edc0
    ::kernel::init_letter(::kernel::ps2mem::ps2ptr<::kernel::Letter>(static_cast<uint32_t>(letter)), &headerPtr,
                          &bodyPtr);  // 4012edd0
    ::kernel::send_letter(&letter);   // 4012edd8
}

// Exact port of SendDamageCylinderLetter (PREVIEW MANAGER 0x402DEE00)
// UPGRADED: mods -- SendDamageCylinderLetter is hookable
inline void SendDamageCylinderLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, const float* posData,
                                     const float* quatData, const float* radiusData) {
    AOM_MOD_HOOK(SendDamageCylinderLetter, ownerObj, targetObj, damageDef, posData, quatData, radiusData);
    int32_t headerPtr = 0;  // sp+0xc0
    int32_t bodyPtr = 0;    // sp+0xc4
    int32_t letter = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::create_letter(&headerPtr, &bodyPtr, ::damageLetterTypeB(), 0, targetObj))));  // 4012ee50
    // header staging (0x2c bytes)                                     // 4012ee88..4012ef0c
    ::manager::DamageCylinderLetter header;
    header.ownerObj = static_cast<std::uint32_t>(ownerObj);    // +0x00
    std::memcpy(header.pos, posData, 12);                      // +0x04 pos[0..2]
    std::memcpy(header.quat, quatData, 16);                    // +0x10 quat[0..3]
    std::memcpy(header.radiusHeight, radiusData, 8);           // +0x20 radius[0..1]
    header.damageDef = static_cast<std::uint32_t>(damageDef);  // +0x28
    // body staging (0x60): +0 = 0, +0x10 = ownerObj, +0x14 = damageDef,
    // +0x20 = geometry-pointer global state; +4..+0xF stay uninitialized (binary).
    ::manager::DamageLetterBody body;
    body.isDirect = 0;                          // 4012ef14 (delay)
    std::memset(&body.ownerObj, 0, 0x50);       // 4012ef10 memset
    body.ownerObj = ownerObj;                   // 4012ef24
    body.damageDef = damageDef;                 // 4012ef30 (delay)
    SetGeometryPointerGlobalState(&body.geo20,  // 4012ef2c (reloc-named)
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(quatData)),
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(posData)));
    ::manager::DamageLetterRegionA* const h =
        ::kernel::ps2mem::ps2ptr<::manager::DamageLetterRegionA>(static_cast<std::uint32_t>(headerPtr));
    h->filterFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::damageLetterFilterCylinder);  // 4012ef48 header callback
    std::memcpy(h->bytes10, &header, 0x2c);                                 // 4012ef4c memcpy
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(bodyPtr)), &body,
                0x60);  // 4012ef5c
    ::kernel::init_letter(::kernel::ps2mem::ps2ptr<::kernel::Letter>(static_cast<uint32_t>(letter)), &headerPtr,
                          &bodyPtr);  // 4012ef6c
    ::kernel::send_letter(&letter);   // 4012ef74
}

// Exact port of SendDamageBoxLetter (PREVIEW MANAGER 0x402DEFA0)
// UPGRADED: mods -- SendDamageBoxLetter is hookable
inline void SendDamageBoxLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, const float* posData,
                                const float* quatData, const float* extentData) {
    AOM_MOD_HOOK(SendDamageBoxLetter, ownerObj, targetObj, damageDef, posData, quatData, extentData);
    int32_t headerPtr = 0;  // sp+0xc0
    int32_t bodyPtr = 0;    // sp+0xc4
    int32_t letter = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::create_letter(&headerPtr, &bodyPtr, ::damageLetterTypeB(), 0, targetObj))));  // 4012eff0
    // header staging (0x30 bytes; sp+0x30, ldl/ldr-copied to sp+0)   // 4012f02c..4012f0bc
    ::manager::DamageBoxLetter header;
    header.ownerObj = static_cast<std::uint32_t>(ownerObj);    // +0x00 sw s3,48(sp)
    std::memcpy(header.pos, posData, 12);                      // +0x04 pos[0..2]
    std::memcpy(header.quat, quatData, 16);                    // +0x10 quat[0..3]
    std::memcpy(header.extent, extentData, 12);                // +0x20 extent[0..2]
    header.damageDef = static_cast<std::uint32_t>(damageDef);  // +0x2C sw s4,92(sp)
    // body staging (0x60): +0 = 0, +0x10 = ownerObj, +0x14 = damageDef,
    // +0x20 = geometry-pointer global state; +4..+0xF stay uninitialized (binary).
    ::manager::DamageLetterBody body;
    body.isDirect = 0;                          // 4012f0c4 (delay)
    std::memset(&body.ownerObj, 0, 0x50);       // 4012f0c0 memset
    body.ownerObj = ownerObj;                   // 4012f0d8
    body.damageDef = damageDef;                 // 4012f0e0 (delay)
    SetGeometryPointerGlobalState(&body.geo20,  // 4012f0dc (reloc-named)
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(quatData)),
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(posData)));
    ::manager::DamageLetterRegionA* const h =
        ::kernel::ps2mem::ps2ptr<::manager::DamageLetterRegionA>(static_cast<std::uint32_t>(headerPtr));
    h->filterFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::damageLetterFilterBox);  // 4012f0f4 header callback
    std::memcpy(h->bytes10, &header, 0x30);                            // 4012f0fc memcpy
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(bodyPtr)), &body,
                0x60);  // 4012f10c
    ::kernel::init_letter(::kernel::ps2mem::ps2ptr<::kernel::Letter>(static_cast<uint32_t>(letter)), &headerPtr,
                          &bodyPtr);  // 4012f11c
    ::kernel::send_letter(&letter);   // 4012f124
}

// Exact port of SendDirectDamageLetter (PREVIEW MANAGER 0x402DF150)
//   UNRECOVERABLE: f12's position among the GPR arguments.  PS2 EABI draws GPR and FP argument
//     registers from independent pools, so f12 could be declared at any index and the PS2 code
//     is byte-identical.  CHOICE: placed LAST, tie-broken by the same choice already made and
//     recorded for ClipEdgeLinkDBFinder in clip_finder/collision_object_judge_callbacks.h.  There
//     are no call sites tree-wide to constrain it.
// Namespace scope, so this IS manager::CopyGeometryPointer (body: link_bridges.h).  It must not go back inside the function body -- see :311.
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

inline void SendDirectDamageLetter(int32_t ownerObj, int32_t param2, ::manager::GeometryPointer* geoPtr,
                                   int32_t damageAmount, float damageDef) {
    int32_t headerPtr = 0;  // sp+0x60
    int32_t bodyPtr = 0;    // sp+0x64
    int32_t letter = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::create_letter(&headerPtr, &bodyPtr, ::damageLetterTypeA(), param2, 0))));  // 402df194
    // body staging (0x60 at sp+0)
    // Low-4GB arena: body goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_body = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 0x60, 0x10);
    ::manager::DamageLetterBody* const body = reinterpret_cast<::manager::DamageLetterBody*>(s_body);
    body->isDirect = 1;                                     // 402df1b4 (delay slot)
    std::memset(&body->ownerObj, 0, 0x50);                  // 402df1b0 memset
    body->ownerObj = ownerObj;                              // 402df1c8 sw s2,16(sp)
    reinterpret_cast<float&>(body->damageDef) = damageDef;  // 402df1cc swc1 f20,20(sp)
    body->damageAmount =                                    // 402df1d4 (delay slot)
        static_cast<float>(damageAmount);                   // 402df1b8/bc mtc1+cvt.s.w
    ::manager::CopyGeometryPointer(&body->geo20,
                                   geoPtr);  // 402df1d0 (reloc-named)
    ::manager::DamageLetterRegionA* const h =
        ::kernel::ps2mem::ps2ptr<::manager::DamageLetterRegionA>(static_cast<std::uint32_t>(headerPtr));
    h->filterFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::damageLetterFilterDirect);  // 402df1e8 header callback
    std::memcpy(h->bytes10, nullptr, 0);                                  // 402df1f0 (a1=0, a2=0)
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(bodyPtr)), body,
                0x60);  // 402df200
    ::kernel::init_letter(::kernel::ps2mem::ps2ptr<::kernel::Letter>(static_cast<uint32_t>(letter)), &headerPtr,
                          &bodyPtr);  // 402df210
    ::kernel::send_letter(&letter);   // 402df218
}

// Exact port of SendVolumeShapeDamageLetter (PREVIEW MANAGER 0x402DF240)
// UPGRADED: mods -- SendVolumeShapeDamageLetter is hookable
inline void SendVolumeShapeDamageLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, int32_t shapeType,
                                        const float* posData, const float* quatData, const float* extentData,
                                        const float* scaleData) {
    AOM_MOD_HOOK(SendVolumeShapeDamageLetter, ownerObj, targetObj, damageDef, shapeType, posData, quatData, extentData,
                 scaleData);
    int32_t headerPtr = 0;  // sp+0xe0
    int32_t bodyPtr = 0;    // sp+0xe4
    int32_t letter = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::create_letter(&headerPtr, &bodyPtr, ::damageLetterTypeB(), 0, targetObj))));  // 4012f2a0
    // header staging (0x3C bytes; sp+0x40, ldl/ldr-copied to sp+0)   // 4012f2e4..4012f398
    ::manager::DamageVolumeShapeLetter header;
    header.ownerObj = static_cast<std::uint32_t>(ownerObj);    // +0x00 sw s4,64(sp)
    std::memcpy(header.pos, posData, 12);                      // +0x04 pos[0..2] (t0)
    std::memcpy(header.quat, quatData, 16);                    // +0x10 quat[0..3] (t1)
    std::memcpy(header.extent, extentData, 12);                // +0x20 extent[0..2] (t2)
    header.shapeParam0 = scaleData[1];
    header.shapeParam1 = scaleData[0];
    header.damageDef = static_cast<std::uint32_t>(damageDef);
    header.shapeType = shapeType;
    // body staging (0x60): +0 = 0, +0x10 = ownerObj, +0x14 = damageDef,
    // +0x20 = geometry-pointer global state; +4..+0xF stay uninitialized (binary).
    ::manager::DamageLetterBody body;
    body.isDirect = 0;                          // 4012f3a0 (delay)
    std::memset(&body.ownerObj, 0, 0x50);       // 4012f39c memset
    body.ownerObj = ownerObj;                   // 4012f3b4
    body.damageDef = damageDef;                 // 4012f3bc (delay)
    SetGeometryPointerGlobalState(&body.geo20,  // 4012f3b8 (reloc-named)
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(quatData)),
                                  reinterpret_cast<uint32_t*>(const_cast<float*>(posData)));
    ::manager::DamageLetterRegionA* const h =
        ::kernel::ps2mem::ps2ptr<::manager::DamageLetterRegionA>(static_cast<std::uint32_t>(headerPtr));
    h->filterFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::damageLetterFilterVolumeShape);  // 4012f3d0 header callback
    std::memcpy(h->bytes10, &header, 0x3c);                                    // 4012f3d8 memcpy
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(bodyPtr)), &body,
                0x60);  // 4012f3e8
    ::kernel::init_letter(::kernel::ps2mem::ps2ptr<::kernel::Letter>(static_cast<uint32_t>(letter)), &headerPtr,
                          &bodyPtr);  // 4012f3f8
    ::kernel::send_letter(&letter);   // 4012f400
}

// Exact port of SetDamageClassJudgeExternalFunc (RETAIL MANAGER 0x402EDE60)
// UPGRADED: mods -- SetDamageClassJudgeExternalFunc is hookable
inline int SetDamageClassJudgeExternalFunc(int damageClassPtrRaw, uint32_t funcPtr) {
    AOM_MOD_HOOK(SetDamageClassJudgeExternalFunc, damageClassPtrRaw, funcPtr);
    ::manager::DamageClass* const damageClassPtr =
        ::kernel::ps2mem::ps2ptr<::manager::DamageClass>(static_cast<std::uint32_t>(damageClassPtrRaw));
    damageClassPtr->judgeExternalFunc = funcPtr;
    return 1;
}

// Exact port of SetDamageClassDamageTableType (PREVIEW MANAGER 0x402DF748)
// UPGRADED: mods -- SetDamageClassDamageTableType is hookable
inline int32_t SetDamageClassDamageTableType(int32_t type) {
    AOM_MOD_HOOK(SetDamageClassDamageTableType, type);
    // sect 6 base 0x40309A80 + 0x9F4C.
    damageTableTypeCell() = type;
    return type;
}

// Inline-latent namespace-scope forward declarations for geometric test functions (symtab-absent,
// 0x402DD970/0x402DDD38/0x402DE660/0x402DE210) — ported by a follow-up agent. Call-site-true
// signatures derived from filter callback disasm: a0=letter, a1=judgeBlock, a2=filterClass, a3=obj.
inline int32_t testDamageLetterSphere(uint8_t* letter, uint8_t* judgeBlock, uint8_t* filterClass, uint8_t* obj);
inline int32_t testDamageLetterCylinder(uint8_t* letter, uint8_t* judgeBlock, uint8_t* filterClass, uint8_t* obj);
inline int32_t testDamageLetterBox(uint8_t* letter, uint8_t* judgeBlock, uint8_t* filterClass, uint8_t* obj);
inline int32_t testDamageLetterVolumeShape(uint8_t* letter, uint8_t* judgeBlock, uint8_t* filterClass, uint8_t* obj);

extern "C" int32_t aomcc_damage_execFilterCallback(uint32_t ps2CodeAddr, int32_t obj);

int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);  // 0x402A7D28
extern "C" int32_t (*aomcc_clip_ccdRecFn(uint32_t ps2CodeWord))(void*, void*);

inline int32_t CheckCubeVolume(const kernel::Mat4& matrix, const vu0::vec4f& point,
                               const float* aabb_min_max);  // 0x402B01F8
inline int32_t CheckCylinderVolume(const kernel::Mat4& matrix, const vu0::vec4f& point,
                                   const float* params);  // 0x402B0B90
inline int32_t CheckPositionInsideOfJudgeVolumeInfo(uint8_t* volumeInfo,
                                                    const float* position);  // 0x4026B8A8

// Exact port of testDamageLetterSphere (RETAIL MANAGER 0x402EC100)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD970 -- character class offsets
// UPGRADED: mods -- testDamageLetterSphere is hookable
inline int32_t testDamageLetterSphere(uint8_t* letterRaw, uint8_t* judgeBlockRaw, uint8_t* filterClassRaw,
                                      uint8_t* obj) {
    AOM_MOD_HOOK(testDamageLetterSphere, letterRaw, judgeBlockRaw, filterClassRaw, obj);
    ::manager::DamageSphereLetter* const letter = reinterpret_cast<::manager::DamageSphereLetter*>(letterRaw);
    ::manager::LayoutClass* const filterClass = reinterpret_cast<::manager::LayoutClass*>(filterClassRaw);
    ::manager::DamageClass* const judgeBlock = reinterpret_cast<::manager::DamageClass*>(judgeBlockRaw);
    // 4012d990..4012d9c8: stage letter pos quad {+4,+8,+0xC, 1.0f(lui 0x3f80)} at sp+0x20,
    // ld/sd-copy it to sp+0x10 before sp+0x20 is overwritten by the transformed judge center.
    alignas(16) float centerQuad[4];    // sp+0x20 (s1/t2)
    centerQuad[0] = letter->sphere[0];  // lwc1 f0,4(t1)
    centerQuad[1] = letter->sphere[1];
    centerQuad[2] = letter->sphere[2];
    centerQuad[3] = 1.0f;
    alignas(16) float letterPos[4];          // sp+0x10 (s0)
    std::memcpy(letterPos, centerQuad, 16);  // 4012d9c0/4012d9c8 sd

    // Judge-center resolution, 4 paths on *(jB+0x6C) boneIdx (4012d9c4 bltz) and *(jB+0x70).
    const int32_t boneIdx = static_cast<int32_t>(judgeBlock->offsetNode);  // 4012d9b8
    const float* center = centerQuad;                                      // s1 = sp+0x20
    if (boneIdx >= 0) {
        // both arms load the bone-matrix array *(fc+0x158) (4012d9d8 / 4012da18);
        // sll v1,a0,6 (4012d9d4, delay slot — executes on both arms).
        const ::kernel::Mat4* mat = reinterpret_cast<const ::kernel::Mat4*>(static_cast<uintptr_t>(
                                        static_cast<uint32_t>(filterClass->nodeMatrices2.addr))) +
                                    boneIdx;
        if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012d9d0 beq
            // 4012d9e4..4012da08: center(sp+0x20) = boneMat * *(jB+0x80)
            // (vmulabc.xyzw.x / vmaddabc.y / vmaddabc.z / vmaddbc.w — rows vf14..vf17)
            const float* r0 = mat->m[0];
            const float* r1 = mat->m[1];
            const float* r2 = mat->m[2];
            const float* r3 = mat->m[3];
            const float* off = &judgeBlock->offset[0];  // vf8
            for (int i = 0; i < 4; ++i)
                centerQuad[i] = r0[i] * off[0] + r1[i] * off[1] + r2[i] * off[2] + r3[i] * off[3];
        } else {
            center = mat->m[3];  // 4012da24 s1=v0+48
        }
    } else if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012da28/4012da2c
        // 4012da34..4012dab0: quat *(fc+0x13C) -> rotation matrix rows at sp+0x30
        // (vopmula/vmadd/vmr32/vmove block), row3 = *(fc+0x134) with w forced 1 (vmove.w vf4,vf0).
        const float* q =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->quatPtr.addr));  // 4012da38
        const float* pos =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->posPtr.addr));  // 4012da34
        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];                                      // lqc2 vf11
        const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;  // vf10 = ACC+vf11*(1,1,1)
        alignas(16) float m[16];                               // sp+0x30 rows
        m[0] = 1.0f - (qz * z2 + qy * y2);                     // vsub.xyz vf14,vf12,vf17
        m[1] = qx * y2 - z2 * qw;                              // vmsubbc.xyz.w vf16 .y
        m[2] = qz * x2 + y2 * qw;                              // vmaddbc.xyz.w vf15 .x
        m[3] = 0.0f;                                           // vmr32.w vf14,vf0
        m[4] = qx * y2 + z2 * qw;                              // vmaddbc .y (rotated)
        m[5] = 1.0f - (qx * x2 + qz * z2);
        m[6] = qy * z2 - x2 * qw;  // vmsubbc .z
        m[7] = 0.0f;
        m[8] = qz * x2 - y2 * qw;  // vmsubbc .x
        m[9] = qy * z2 + x2 * qw;  // vmaddbc .z (rotated)
        m[10] = 1.0f - (qy * y2 + qx * x2);
        m[11] = 0.0f;
        m[12] = pos[0];
        m[13] = pos[1];
        m[14] = pos[2];  // lqc2 vf4,0(a1)
        m[15] = 1.0f;    // vmove.w vf4,vf0
        // 4012dab4..4012dae0: center(sp+0x20) = m * *(jB+0x80)
        const float* off = &judgeBlock->offset[0];  // vf8
        for (int i = 0; i < 4; ++i)
            centerQuad[i] = m[i] * off[0] + m[4 + i] * off[1] + m[8 + i] * off[2] + m[12 + i] * off[3];
    } else {
        center = reinterpret_cast<const float*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(filterClass->posPtr.addr)));  // 4012daf0
    }

    // 4012daf8..4012db2c: distSq(xyz) vs (letterR + judgeR)^2; bc1fl 4012db30 -> miss = 0.
    const float judgeR = judgeBlock->judgeRadius;   // lwc1 f0,144(t0)
    const float sumR = letter->sphere[3] + judgeR;  // 4012db04 add.s
    const float dx = letterPos[0] - center[0];      // vsub.xyzw vf7
    const float dy = letterPos[1] - center[1];
    const float dz = letterPos[2] - center[2];
    const float distSq = dx * dx + dy * dy + dz * dz;  // vmul.xyz + vaddbc.x.y/.x.z
    if (!(distSq < sumR * sumR))
        return 0;  // c.olt.s f2,f1 ; bc1fl

    // 4012db38..4012db48: if (!(*(*(letter+0x14)+8) & 0x10000)) return 1  (beql, lui 0x0001).
    const ::manager::DamageDef* const def =
        ::kernel::ps2mem::ps2ptr<const ::manager::DamageDef>(static_cast<uint32_t>(letter->damageDef));
    if ((def->lockWord & kDamageDefLineOfSight) == 0)
        return 1;
    ::manager::CharacterClass* const cc =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012db50 jal (reloc-NAMED)
    if (cc == 0)
        return 1;  // 4012db5c beq
    ::manager::CharacterClass* ccp = cc;
    uint8_t* sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(ccp->classDef)));
    if (((static_cast<int32_t>(reinterpret_cast<const ::manager::CharacterClassDef*>(sub)->charFlags) >> 2) & 1) == 0)
        return 1;                                                                                    // 4012db68..74
    const int32_t params = ccp->characterTypeGroups + static_cast<int32_t>(ccp->characterType) * 4;  // lh/sll 2/addu
    alignas(16) uint8_t out[0x50];
    const int64_t hit = ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(out), letterPos, const_cast<float*>(center), params, nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionRejectListLong)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(0u));  // 4012dba8 jal ; sw zero,0(sp)
    return (hit != 0) ? 0 : 1;                   // 4012dbb0 bne ; sltu
}

// Exact port of testDamageLetterCylinder (RETAIL MANAGER 0x402EC4C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DDD38 -- character class offsets
// UPGRADED: mods -- testDamageLetterCylinder is hookable
inline int32_t testDamageLetterCylinder(uint8_t* letterRaw, uint8_t* judgeBlockRaw, uint8_t* filterClassRaw,
                                        uint8_t* obj) {
    AOM_MOD_HOOK(testDamageLetterCylinder, letterRaw, judgeBlockRaw, filterClassRaw, obj);
    ::manager::DamageCylinderLetter* const letter = reinterpret_cast<::manager::DamageCylinderLetter*>(letterRaw);
    ::manager::LayoutClass* const filterClass = reinterpret_cast<::manager::LayoutClass*>(filterClassRaw);
    ::manager::DamageClass* const judgeBlock = reinterpret_cast<::manager::DamageClass*>(judgeBlockRaw);
    // 4012dd74..4012dda4: letter pos quad {+4,+8,+0xC, 1.0f} at sp+0x20, ld/sd-copy to sp+0x10.
    alignas(16) float centerQuad[4];  // sp+0x20 (s2)
    centerQuad[0] = letter->pos[0];   // lwc1 f0,4(s0)
    centerQuad[1] = letter->pos[1];
    centerQuad[2] = letter->pos[2];
    centerQuad[3] = 1.0f;                    // lui 0x3f80
    alignas(16) float letterPos[4];          // sp+0x10 (s1)
    std::memcpy(letterPos, centerQuad, 16);  // 4012dd9c/4012dda4 sd

    // Judge-center resolution (4012dd94 lw / 4012dda0 bltz / 4012dda8 lw) — 4 paths as sphere.
    const int32_t boneIdx = static_cast<int32_t>(judgeBlock->offsetNode);
    const float* center = centerQuad;  // s2 = sp+0x20
    if (boneIdx >= 0) {
        const ::kernel::Mat4* mat = reinterpret_cast<const ::kernel::Mat4*>(static_cast<uintptr_t>(
                                        static_cast<uint32_t>(filterClass->nodeMatrices2.addr))) +
                                    boneIdx;                     // 4012ddb0 sll / 4012ddbc addu
        if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012ddac beq
            // 4012ddc0..4012dde4: center(sp+0x20) = boneMat * *(jB+0x80)
            const float* r0 = mat->m[0];
            const float* r1 = mat->m[1];
            const float* r2 = mat->m[2];
            const float* r3 = mat->m[3];
            const float* off = &judgeBlock->offset[0];  // vf8
            for (int i = 0; i < 4; ++i)
                centerQuad[i] = r0[i] * off[0] + r1[i] * off[1] + r2[i] * off[2] + r3[i] * off[3];
        } else {
            center = mat->m[3];  // 4012ddfc s2=v0+48
        }
    } else if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012de00/4012de04
        // 4012de0c..4012de88: quat *(fc+0x13C) -> rotation rows at sp+0x30, row3 = *(fc+0x134) w=1.
        const float* q =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->quatPtr.addr));  // 4012de10
        const float* pos =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->posPtr.addr));  // 4012de0c
        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];                                      // lqc2 vf11
        const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
        alignas(16) float m[16];  // sp+0x30
        m[0] = 1.0f - (qz * z2 + qy * y2);
        m[1] = qx * y2 - z2 * qw;
        m[2] = qz * x2 + y2 * qw;
        m[3] = 0.0f;
        m[4] = qx * y2 + z2 * qw;
        m[5] = 1.0f - (qx * x2 + qz * z2);
        m[6] = qy * z2 - x2 * qw;
        m[7] = 0.0f;
        m[8] = qz * x2 - y2 * qw;
        m[9] = qy * z2 + x2 * qw;
        m[10] = 1.0f - (qy * y2 + qx * x2);
        m[11] = 0.0f;
        m[12] = pos[0];
        m[13] = pos[1];
        m[14] = pos[2];  // lqc2 vf4,0(a1)
        m[15] = 1.0f;    // vmove.w vf4,vf0
        // 4012de8c..4012deb8: center(sp+0x20) = m * *(jB+0x80)
        const float* off = &judgeBlock->offset[0];
        for (int i = 0; i < 4; ++i)
            centerQuad[i] = m[i] * off[0] + m[4 + i] * off[1] + m[8 + i] * off[2] + m[12 + i] * off[3];
    } else {
        center = reinterpret_cast<const float*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(filterClass->posPtr.addr)));  // 4012dec8
    }

    // 4012ded0..4012df1c: radius sums + XZ-plane broad test.
    const float judgeR = judgeBlock->judgeRadius;             // lwc1 f0,144(t0)
    const float reachR = letter->radiusHeight[0] + judgeR;    // 4012dedc add.s f6
    const float reachH = letter->radiusHeight[1] + judgeR;    // 4012dee0 add.s f5
    const float maxR = (reachH <= reachR) ? reachR : reachH;  // c.ole.s ; bc1t ; mov.s
    const float dx = letterPos[0] - center[0];                // vsub.xyzw vf7
    const float dz = letterPos[2] - center[2];
    const float distXZSq = dx * dx + dz * dz;  // vmul.xz + vaddbc.x.z
    if (!(distXZSq < maxR * maxR))
        return 0;  // c.olt.s ; bc1f 4012e090 (v0=s3=0)

    // 4012df24..4012df70: letter quat (+0x10..0x1C) staged sp+0x80, ld/sd-copied to sp+0x70,
    // then sp+0x80 rewritten with the cylinder params {f6, -f5(neg.s), f5, 0}.
    alignas(16) float q2[4];  // sp+0x70
    q2[0] = letter->quat[0];
    q2[1] = letter->quat[1];
    q2[2] = letter->quat[2];
    q2[3] = letter->quat[3];
    alignas(16) float cylParams[4] = {reachR, -reachH, reachH, 0.0f};  // sp+0x80 {radius,yMin,yMax,0}
    // 4012df74..4012dfe8: quat->matrix from the LETTER quat, row3 = letterPos (a2=s1) w=1, at sp+0x30.
    alignas(16) float m2[16];
    {
        const float qx = q2[0], qy = q2[1], qz = q2[2], qw = q2[3];  // lqc2 vf11,0(a1)
        const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
        m2[0] = 1.0f - (qz * z2 + qy * y2);
        m2[1] = qx * y2 - z2 * qw;
        m2[2] = qz * x2 + y2 * qw;
        m2[3] = 0.0f;
        m2[4] = qx * y2 + z2 * qw;
        m2[5] = 1.0f - (qx * x2 + qz * z2);
        m2[6] = qy * z2 - x2 * qw;
        m2[7] = 0.0f;
        m2[8] = qz * x2 - y2 * qw;
        m2[9] = qy * z2 + x2 * qw;
        m2[10] = 1.0f - (qy * y2 + qx * x2);
        m2[11] = 0.0f;
        m2[12] = letterPos[0];
        m2[13] = letterPos[1];
        m2[14] = letterPos[2];  // lqc2 vf4,0(a2)
        m2[15] = 1.0f;          // vmove.w vf4,vf0
    }
    if (CheckCylinderVolume(*reinterpret_cast<const ::kernel::Mat4*>(m2),
                            *reinterpret_cast<const ::vu0::vec4f*>(center), cylParams) == 0)
        return 0;  // 4012e000 beq (s3=0)

    // 4012e008..4012e014: if (!(*(*(letter+0x28)+8) & 0x10000)) return 1  (beql, lui 0x0001).
    const ::manager::DamageDef* const def =
        ::kernel::ps2mem::ps2ptr<const ::manager::DamageDef>(static_cast<uint32_t>(letter->damageDef));
    if ((def->lockWord & kDamageDefLineOfSight) == 0)
        return 1;
    ::manager::CharacterClass* const cc =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012e01c jal (reloc-NAMED)
    if (cc == 0)
        return 1;  // 4012e028 beq
    ::manager::CharacterClass* ccp = cc;
    uint8_t* sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(ccp->classDef)));
    if (((static_cast<int32_t>(reinterpret_cast<const ::manager::CharacterClassDef*>(sub)->charFlags) >> 2) & 1) == 0)
        return 1;                                                                                    // 4012e034..40
    const int32_t params = ccp->characterTypeGroups + static_cast<int32_t>(ccp->characterType) * 4;  // lh/sll 2/addu
    alignas(16) uint8_t out[0x50];
    const int64_t hit = ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(out), letterPos, const_cast<float*>(center), params, nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionRejectListLong)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(0u));  // 4012e074 jal ; sw zero,0(sp)
    return (hit != 0) ? 0 : 1;                   // 4012e07c bne ; 4012e088 sltu
}

// Exact port of testDamageLetterVolumeShape (RETAIL MANAGER 0x402EC9A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DE210 -- character class offsets
// UPGRADED: mods -- testDamageLetterVolumeShape is hookable
inline int32_t testDamageLetterVolumeShape(uint8_t* letterRaw, uint8_t* judgeBlockRaw, uint8_t* filterClassRaw,
                                           uint8_t* obj) {
    AOM_MOD_HOOK(testDamageLetterVolumeShape, letterRaw, judgeBlockRaw, filterClassRaw, obj);
    ::manager::DamageVolumeShapeLetter* const letter = reinterpret_cast<::manager::DamageVolumeShapeLetter*>(letterRaw);
    ::manager::LayoutClass* const filterClass = reinterpret_cast<::manager::LayoutClass*>(filterClassRaw);
    ::manager::DamageClass* const judgeBlock = reinterpret_cast<::manager::DamageClass*>(judgeBlockRaw);
    // Judge-center resolution (4012e23c lw / 4012e240 bltz) — 4 paths as the siblings; the
    // center quad lands at sp+0x10 (s2/a3), the B1 quat matrix at sp+0x20.
    const int32_t boneIdx = static_cast<int32_t>(judgeBlock->offsetNode);
    alignas(16) float centerQuad[4];  // sp+0x10 (s2)
    const float* center = centerQuad;
    if (boneIdx >= 0) {
        const ::kernel::Mat4* mat = reinterpret_cast<const ::kernel::Mat4*>(static_cast<uintptr_t>(
                                        static_cast<uint32_t>(filterClass->nodeMatrices2.addr))) +
                                    boneIdx;                     // 4012e258/4012e294 sll 6
        if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012e24c beq
            // 4012e260..4012e284: center(sp+0x10) = boneMat * *(jB+0x80)
            const float* r0 = mat->m[0];
            const float* r1 = mat->m[1];
            const float* r2 = mat->m[2];
            const float* r3 = mat->m[3];
            const float* off = &judgeBlock->offset[0];  // vf8
            for (int i = 0; i < 4; ++i)
                centerQuad[i] = r0[i] * off[0] + r1[i] * off[1] + r2[i] * off[2] + r3[i] * off[3];
        } else {
            center = mat->m[3];  // 4012e2a0 s2=v0+48
        }
    } else if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012e2a8/4012e2ac
        // 4012e2b4..4012e330: quat *(fc+0x13C) -> rotation rows at sp+0x20, row3 = *(fc+0x134) w=1.
        const float* q =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->quatPtr.addr));  // 4012e2b8
        const float* pos =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->posPtr.addr));  // 4012e2b4
        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];                                      // lqc2 vf11
        const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
        alignas(16) float m[16];  // sp+0x20
        m[0] = 1.0f - (qz * z2 + qy * y2);
        m[1] = qx * y2 - z2 * qw;
        m[2] = qz * x2 + y2 * qw;
        m[3] = 0.0f;
        m[4] = qx * y2 + z2 * qw;
        m[5] = 1.0f - (qx * x2 + qz * z2);
        m[6] = qy * z2 - x2 * qw;
        m[7] = 0.0f;
        m[8] = qz * x2 - y2 * qw;
        m[9] = qy * z2 + x2 * qw;
        m[10] = 1.0f - (qy * y2 + qx * x2);
        m[11] = 0.0f;
        m[12] = pos[0];
        m[13] = pos[1];
        m[14] = pos[2];  // lqc2 vf4,0(a1)
        m[15] = 1.0f;    // vmove.w vf4,vf0
        // 4012e334..4012e360: center(sp+0x10) = m * *(jB+0x80)
        const float* off = &judgeBlock->offset[0];  // 4012e334
        for (int i = 0; i < 4; ++i)
            centerQuad[i] = m[i] * off[0] + m[4 + i] * off[1] + m[8 + i] * off[2] + m[12 + i] * off[3];
    } else {
        center = reinterpret_cast<const float*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(filterClass->posPtr.addr)));  // 4012e370
    }

    // 4012e378..4012e424: stage the 0x60-byte JudgeVolumeInfo at sp+0xC0 (volSrc; this exact
    // block is REUSED later as the ClipCollisionDirectCallBack out sink — frame gap
    // sp+0xC0..0x11F, saves at sp+0x120), then ld/sd-copy it to sp+0x60 (4012e428..4012e458).
    alignas(16) uint8_t volSrc[0x60];  // sp+0xC0
    float* vsf = reinterpret_cast<float*>(volSrc);
    vsf[0x0] = letter->pos[0];  // +0x00 pos (lwc1 f6)
    vsf[0x1] = letter->pos[1];  // f4 (delay-slot loads 4012e28c/e368)
    vsf[0x2] = letter->pos[2];
    vsf[0x3] = 1.0f;             // f20 = 0x3f800000
    vsf[0x4] = letter->quat[0];  // +0x10 quat
    vsf[0x5] = letter->quat[1];
    vsf[0x6] = letter->quat[2];
    vsf[0x7] = letter->quat[3];
    std::memset(volSrc + 0x20, 0, 16);  // 4012e3c0 jal memset (reloc-NAMED)
    vsf[0xB] = 1.0f;                    // +0x2C (2nd jal delay slot)
    std::memset(volSrc + 0x30, 0, 16);  // 4012e3d4 jal memset
    vsf[0xF] = 1.0f;                    // +0x3C (4012e404 swc1 f20)
    vsf[0x10] = letter->extent[0];      // +0x40 dims
    vsf[0x11] = letter->extent[1];
    vsf[0x12] = letter->extent[2];
    vsf[0x13] = 1.0f;                                                // +0x4C
    *reinterpret_cast<int32_t*>(volSrc + 0x50) = letter->shapeType;  // shape type (sw v0)
    vsf[0x15] = letter->shapeParam0;                                 // +0x54
    vsf[0x16] = letter->shapeParam1;                                 // +0x58
    *reinterpret_cast<int32_t*>(volSrc + 0x5C) = 0;                  // sw zero,284(sp)
    alignas(16) uint8_t volInfo[0x60];                               // sp+0x60
    std::memcpy(volInfo, volSrc, 0x60);                              // 4012e428..4012e458 ld/sd loop

    if (CheckPositionInsideOfJudgeVolumeInfo(volInfo, center) == 0)
        return 0;  // 4012e468 beq (s1=0)

    // 4012e470..4012e47c: if (!(*(*(letter+0x34)+8) & 0x10000)) return 1  (beq, lui 0x0001);
    // delay slot 4012e480 addiu s0,s0,4 — letter pos ptr (letter+4) for the clip call.
    const ::manager::DamageDef* const def =
        ::kernel::ps2mem::ps2ptr<const ::manager::DamageDef>(static_cast<uint32_t>(letter->damageDef));
    if ((def->lockWord & kDamageDefLineOfSight) == 0)
        return 1;
    ::manager::CharacterClass* const cc =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012e484 jal (reloc-NAMED)
    if (cc == 0)
        return 1;  // 4012e490 beq
    ::manager::CharacterClass* ccp = cc;
    uint8_t* sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(ccp->classDef)));
    if (((static_cast<int32_t>(reinterpret_cast<const ::manager::CharacterClassDef*>(sub)->charFlags) >> 2) & 1) == 0)
        return 1;                                                                                    // 4012e49c..a8
    const int32_t params = ccp->characterTypeGroups + static_cast<int32_t>(ccp->characterType) * 4;  // lh/sll 2/addu
    const int64_t hit =
        ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(volSrc),
                                    letter->pos,  // a1 = s0 = letter+4
                                    const_cast<float*>(center), params, nullptr, nullptr, nullptr,
                                    aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                                        ::kernel::name_registry::fn::manager::collisionRejectListLong)),
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(0u));  // 4012e4dc jal ; sw zero,0(sp)
    return (hit != 0) ? 0 : 1;                                               // 4012e4e4 bne ; 4012e4f0 sltu
}

// Exact port of testDamageLetterBox (RETAIL MANAGER 0x402ECDF0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DE660 -- character class offsets
// UPGRADED: mods -- testDamageLetterBox is hookable
inline int32_t testDamageLetterBox(uint8_t* letterRaw, uint8_t* judgeBlockRaw, uint8_t* filterClassRaw, uint8_t* obj) {
    AOM_MOD_HOOK(testDamageLetterBox, letterRaw, judgeBlockRaw, filterClassRaw, obj);
    ::manager::DamageBoxLetter* const letter = reinterpret_cast<::manager::DamageBoxLetter*>(letterRaw);
    ::manager::LayoutClass* const filterClass = reinterpret_cast<::manager::LayoutClass*>(filterClassRaw);
    ::manager::DamageClass* const judgeBlock = reinterpret_cast<::manager::DamageClass*>(judgeBlockRaw);
    // 4012e69c..4012e6cc: letter pos quad {+4,+8,+0xC, 1.0f} at sp+0x20, ld/sd-copy to sp+0x10.
    alignas(16) float centerQuad[4];  // sp+0x20 (s2)
    centerQuad[0] = letter->pos[0];   // lwc1 f0,4(s0)
    centerQuad[1] = letter->pos[1];
    centerQuad[2] = letter->pos[2];
    centerQuad[3] = 1.0f;                    // lui 0x3f80
    alignas(16) float letterPos[4];          // sp+0x10 (s1)
    std::memcpy(letterPos, centerQuad, 16);  // 4012e6c4/4012e6cc sd

    // Judge-center resolution (4012e6bc lw / 4012e6c8 bltz) — 4 paths as the siblings.
    const int32_t boneIdx = static_cast<int32_t>(judgeBlock->offsetNode);
    const float* center = centerQuad;  // s2 = sp+0x20
    if (boneIdx >= 0) {
        const ::kernel::Mat4* mat = reinterpret_cast<const ::kernel::Mat4*>(static_cast<uintptr_t>(
                                        static_cast<uint32_t>(filterClass->nodeMatrices2.addr))) +
                                    boneIdx;                     // 4012e6d8 sll / 4012e6e4 addu
        if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012e6d4 beq
            // 4012e6e8..4012e70c: center(sp+0x20) = boneMat * *(jB+0x80)
            const float* r0 = mat->m[0];
            const float* r1 = mat->m[1];
            const float* r2 = mat->m[2];
            const float* r3 = mat->m[3];
            const float* off = &judgeBlock->offset[0];  // vf8
            for (int i = 0; i < 4; ++i)
                centerQuad[i] = r0[i] * off[0] + r1[i] * off[1] + r2[i] * off[2] + r3[i] * off[3];
        } else {
            center = mat->m[3];  // 4012e724 s2=v0+48
        }
    } else if (static_cast<int32_t>(judgeBlock->hasOffset) != 0) {  // 4012e728/4012e72c
        // 4012e734..4012e7b0: quat *(fc+0x13C) -> rotation rows at sp+0x30, row3 = *(fc+0x134) w=1.
        const float* q =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->quatPtr.addr));  // 4012e738
        const float* pos =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(filterClass->posPtr.addr));  // 4012e734
        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];                                      // lqc2 vf11
        const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
        alignas(16) float m[16];  // sp+0x30
        m[0] = 1.0f - (qz * z2 + qy * y2);
        m[1] = qx * y2 - z2 * qw;
        m[2] = qz * x2 + y2 * qw;
        m[3] = 0.0f;
        m[4] = qx * y2 + z2 * qw;
        m[5] = 1.0f - (qx * x2 + qz * z2);
        m[6] = qy * z2 - x2 * qw;
        m[7] = 0.0f;
        m[8] = qz * x2 - y2 * qw;
        m[9] = qy * z2 + x2 * qw;
        m[10] = 1.0f - (qy * y2 + qx * x2);
        m[11] = 0.0f;
        m[12] = pos[0];
        m[13] = pos[1];
        m[14] = pos[2];  // lqc2 vf4,0(a1)
        m[15] = 1.0f;    // vmove.w vf4,vf0
        // 4012e7b4..4012e7e0: center(sp+0x20) = m * *(jB+0x80)
        const float* off = &judgeBlock->offset[0];
        for (int i = 0; i < 4; ++i)
            centerQuad[i] = m[i] * off[0] + m[4 + i] * off[1] + m[8 + i] * off[2] + m[12 + i] * off[3];
    } else {
        center = reinterpret_cast<const float*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(filterClass->posPtr.addr)));  // 4012e7f0
    }

    // 4012e7f8..4012e868: three extent sums + max-of-3 branch tree + XZ broad test.
    const float judgeR = judgeBlock->judgeRadius;
    const float reachX = letter->extent[0] + judgeR;
    const float reachY = letter->extent[1] + judgeR;
    const float reachZ = letter->extent[2] + judgeR;
    float maxR;                                       // f0
    if (reachY < reachX) {                            // c.olt.s f5,f6 ; bc1f 4012e830
        maxR = (reachZ < reachX) ? reachX : reachZ;   // c.olt.s f4,f6 ; bc1f ; mov.s
    } else {
        maxR = (reachZ < reachY) ? reachY : reachZ;  // 4012e830 c.olt.s f4,f5 ; bc1t
    }
    const float dx = letterPos[0] - center[0];  // vsub.xyzw vf7
    const float dz = letterPos[2] - center[2];
    const float distXZSq = dx * dx + dz * dz;  // vmul.xz + vaddbc.x.z
    if (!(distXZSq < maxR * maxR))
        return 0;  // c.olt.s ; bc1f 4012e9d8 (v0=s3=0)

    // 4012e870..4012e8b8: letter quat (+0x10..0x1C) staged sp+0x80, ld/sd-copied to sp+0x70,
    // then sp+0x80 rewritten with the box extents {f6, f5, f4, 0}.
    alignas(16) float q2[4];  // sp+0x70
    q2[0] = letter->quat[0];
    q2[1] = letter->quat[1];
    q2[2] = letter->quat[2];
    q2[3] = letter->quat[3];
    alignas(16) float extents[4] = {reachX, reachY, reachZ, 0.0f};  // sp+0x80
    // 4012e8bc..4012e930: quat->matrix from the LETTER quat, row3 = letterPos (a2=s1) w=1, at sp+0x30.
    alignas(16) float m2[16];
    {
        const float qx = q2[0], qy = q2[1], qz = q2[2], qw = q2[3];  // lqc2 vf11,0(a1)
        const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
        m2[0] = 1.0f - (qz * z2 + qy * y2);
        m2[1] = qx * y2 - z2 * qw;
        m2[2] = qz * x2 + y2 * qw;
        m2[3] = 0.0f;
        m2[4] = qx * y2 + z2 * qw;
        m2[5] = 1.0f - (qx * x2 + qz * z2);
        m2[6] = qy * z2 - x2 * qw;
        m2[7] = 0.0f;
        m2[8] = qz * x2 - y2 * qw;
        m2[9] = qy * z2 + x2 * qw;
        m2[10] = 1.0f - (qy * y2 + qx * x2);
        m2[11] = 0.0f;
        m2[12] = letterPos[0];
        m2[13] = letterPos[1];
        m2[14] = letterPos[2];  // lqc2 vf4,0(a2)
        m2[15] = 1.0f;          // vmove.w vf4,vf0
    }
    if (CheckCubeVolume(*reinterpret_cast<const ::kernel::Mat4*>(m2), *reinterpret_cast<const ::vu0::vec4f*>(center),
                        extents) == 0)
        return 0;  // 4012e948 beq (s3=0)

    // 4012e950..4012e95c: if (!(*(*(letter+0x2C)+8) & 0x10000)) return 1  (beql, lui 0x0001).
    const ::manager::DamageDef* const def =
        ::kernel::ps2mem::ps2ptr<const ::manager::DamageDef>(static_cast<uint32_t>(letter->damageDef));
    if ((def->lockWord & kDamageDefLineOfSight) == 0)
        return 1;
    ::manager::CharacterClass* const cc =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012e964 jal (reloc-NAMED)
    if (cc == 0)
        return 1;  // 4012e970 beq
    ::manager::CharacterClass* ccp = cc;
    uint8_t* sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(ccp->classDef)));
    if (((static_cast<int32_t>(reinterpret_cast<const ::manager::CharacterClassDef*>(sub)->charFlags) >> 2) & 1) == 0)
        return 1;                                                                                    // 4012e97c..88
    const int32_t params = ccp->characterTypeGroups + static_cast<int32_t>(ccp->characterType) * 4;  // lh/sll 2/addu
    alignas(16) uint8_t out[0x50];
    const int64_t hit = ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(out), letterPos, const_cast<float*>(center), params, nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionRejectListLong)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(0u));  // 4012e9bc jal ; sw zero,0(sp)
    return (hit != 0) ? 0 : 1;                   // 4012e9c4 bne ; 4012e9d0 sltu
}

// Exact port of damageLetterFilterSphere (RETAIL MANAGER 0x402EC368)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DDBD8 -- character class offsets
// UPGRADED: mods -- damageLetterFilterSphere is hookable
inline int32_t damageLetterFilterSphere(uint8_t* obj, uint8_t* letterRaw) {
    AOM_MOD_HOOK(damageLetterFilterSphere, obj, letterRaw);
    ::manager::DamageSphereLetter* const letter = reinterpret_cast<::manager::DamageSphereLetter*>(letterRaw);
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;  // 4012dbf8 lbu v1,8(s1)
    uint8_t* judgeBlock = nullptr;

    if (objType == ::kernel::kScriptLayoutObj) {
        ScriptLayoutClass* const slc = GetScriptLayoutClass(obj);
        judgeBlock = slc->damageClass;
    } else if (objType < 0x0C) {
        if (objType == ::kernel::kScriptCharObj) {
            ::manager::CharacterClass* const ccObj =
                GetCharacterClass(reinterpret_cast<uint8_t*>(obj));        // 4012dc40 jal 0x402419e0
            judgeBlock = reinterpret_cast<uint8_t*>(&ccObj->damageClass);  // 4012dc4c addiu s0,v0,512
        } else {
            judgeBlock = nullptr;  // 4012dc18 daddu s0,zero,zero
        }
    } else if (objType == ::kernel::kScriptAnimationObj) {
        ::manager::ScriptAnimationClass* sac = GetScriptAnimationClass(obj);
        judgeBlock = reinterpret_cast<uint8_t*>(&sac->scriptLayout.damageClass);
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        judgeBlock = obj + 0x290;
    } else {
        judgeBlock = nullptr;  // 4012dc3c daddu s0,zero,zero
    }

    // Self-hit check: if obj == *(letter+0) return 0 (4012dc6c-4012dc74: beql s1,v0,0x4012dd18)
    uint8_t* letterOwner =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(letter->ownerObj));  // 4012dc6c lw v0,0(s3)
    if (obj == letterOwner)
        return 0;  // 4012dc70 beql / 4012dc74 daddu v0,zero,zero

    // Null judge block check (4012dc78-4012dc7c: beql s0,zero,0x4012dd18)
    if (judgeBlock == nullptr)
        return 0;  // 4012dc78 beql / 4012dc7c daddu v0,zero,zero

    uint8_t* filterClass = nullptr;  // 4012dc88 daddu s2,zero,zero
    ::manager::CharacterClass* const ccObj =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012dc84 jal 0x402419e0
    uint8_t* cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc != 0) {  // 4012dc90 beq v1,zero,0x4012dca4
        int8_t enableFlag = ccObj->damageEnable;
        // movz s2,zero,v0: s2 = (v0==0) ? 0 : v1  → filterClass = (flag!=0) ? cc : nullptr
        filterClass = (enableFlag != 0) ? reinterpret_cast<uint8_t*>(cc) : nullptr;  // 4012dca0 movz
    }

    if (filterClass == nullptr) {                                              // 4012dca4 bne s2,zero,0x4012dcd0
        uint8_t* slc = reinterpret_cast<uint8_t*>(GetScriptLayoutClass(obj));  // 4012dcac jal 0x4028a458
        ::manager::ScriptLayoutClass* const slcObj = reinterpret_cast<::manager::ScriptLayoutClass*>(slc);
        if (slc != 0) {                                   // 4012dcb4 beq v0,zero,0x4012dcc8
            int32_t layoutFlag = slcObj->letterProcMode;  // 4012dcbc lw v1,720(v0)
            // movn s2,v0,v1: s2 = (v1!=0) ? (v0+112) : s2
            if (layoutFlag != 0) {                                            // 4012dcc4 movn
                filterClass = reinterpret_cast<uint8_t*>(&slcObj->layout70);  // 4012dcc0 addiu v0,v0,112
            }
        }
    }

    if (filterClass == nullptr)
        return 0;  // 4012dcc8 beq s2,zero,0x4012dd14 / 4012dd14 daddu v0,zero,zero

    // Call geometric test (4012dcd0-4012dce0: a4=letter, a5=judgeBlock, a6=filterClass, a7=obj)
    int32_t testResult = testDamageLetterSphere(letterRaw, judgeBlock, filterClass, obj);  // 4012dcd8 jal 0x402dd970
    if (testResult == 0)
        return 0;  // 4012dce0 beq v0,zero,0x4012dd18 / 4012dce4 daddu v0,zero,zero

    // Check optional callback at *(letter+0x14)+4 (4012dce8-4012dd10)
    const ::manager::DamageDef* const letterHeader = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(
        static_cast<std::uint32_t>(letter->damageDef));    // 4012dce8 lw v0,20(s3)
    uint32_t callbackAddr = letterHeader->filterCallback;  // 4012dcec lw v0,4(v0)

    if (callbackAddr != 0) {  // 4012dcf0 beq v0,zero,0x4012dd0c
        // Stored PS2 callback dispatch (4012dcf8 jalr ra,v0 / 4012dcfc daddu a0,s1,zero).
        int32_t cbResult =
            aomcc_damage_execFilterCallback(callbackAddr, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));
        if (cbResult == 0)
            return 0;
        return 1;
    }

    return 1;  // 4012dd10 daddu v0,zero,zero / 4012dd18 epilogue
}

// Exact port of damageLetterFilterCylinder (RETAIL MANAGER 0x402EC840)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DE0B0 -- character class offsets
// UPGRADED: mods -- damageLetterFilterCylinder is hookable
inline int32_t damageLetterFilterCylinder(uint8_t* obj, uint8_t* letterRaw) {
    AOM_MOD_HOOK(damageLetterFilterCylinder, obj, letterRaw);
    ::manager::DamageCylinderLetter* const letter = reinterpret_cast<::manager::DamageCylinderLetter*>(letterRaw);
    // Resolve judge block by object type byte *(obj+8) (4012e0d0-4012e144: type dispatch, identical to damageLetterFilterSphere)
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;  // 4012e0d0 lbu v1,8(s1)
    uint8_t* judgeBlock = nullptr;

    if (objType == ::kernel::kScriptLayoutObj) {
        ScriptLayoutClass* const slc = GetScriptLayoutClass(obj);
        judgeBlock = slc->damageClass;
    } else if (objType < 0x0C) {
        if (objType == ::kernel::kScriptCharObj) {
            ::manager::CharacterClass* const ccObj =
                GetCharacterClass(reinterpret_cast<uint8_t*>(obj));        // 4012e118 jal 0x402419e0
            judgeBlock = reinterpret_cast<uint8_t*>(&ccObj->damageClass);  // 4012e124 addiu s0,v0,512
        } else {
            judgeBlock = nullptr;  // 4012e0f0 daddu s0,zero,zero
        }
    } else if (objType == ::kernel::kScriptAnimationObj) {
        ::manager::ScriptAnimationClass* sac = GetScriptAnimationClass(obj);
        judgeBlock = reinterpret_cast<uint8_t*>(&sac->scriptLayout.damageClass);
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        judgeBlock = obj + 0x290;
    } else {
        judgeBlock = nullptr;  // 4012e114 daddu s0,zero,zero
    }

    // Self-hit check (4012e144-4012e14c)
    uint8_t* letterOwner =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(letter->ownerObj));  // 4012e144 lw v0,0(s3)
    if (obj == letterOwner)
        return 0;  // 4012e148 beql / 4012e14c daddu v0,zero,zero

    // Null judge block check (4012e150-4012e154)
    if (judgeBlock == nullptr)
        return 0;  // 4012e150 beql / 4012e154 daddu v0,zero,zero

    // Resolve filter class s2 (4012e158-4012e1a4, identical to damageLetterFilterSphere)
    uint8_t* filterClass = nullptr;  // 4012e160 daddu s2,zero,zero
    ::manager::CharacterClass* const ccObj =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012e15c jal 0x402419e0
    uint8_t* cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc != 0) {  // 4012e168 beq v1,zero,0x4012e17c
        int8_t enableFlag = ccObj->damageEnable;
        filterClass = (enableFlag != 0) ? reinterpret_cast<uint8_t*>(cc) : nullptr;  // 4012e178 movz
    }

    if (filterClass == nullptr) {                                              // 4012e17c bne s2,zero,0x4012e1a8
        uint8_t* slc = reinterpret_cast<uint8_t*>(GetScriptLayoutClass(obj));  // 4012e184 jal 0x4028a458
        ::manager::ScriptLayoutClass* const slcObj = reinterpret_cast<::manager::ScriptLayoutClass*>(slc);
        if (slc != 0) {                                                       // 4012e18c beq v0,zero,0x4012e1a0
            int32_t layoutFlag = slcObj->letterProcMode;                      // 4012e194 lw v1,720(v0)
            if (layoutFlag != 0) {                                            // 4012e19c movn
                filterClass = reinterpret_cast<uint8_t*>(&slcObj->layout70);  // 4012e198 addiu v0,v0,112
            }
        }
    }

    if (filterClass == nullptr)
        return 0;  // 4012e1a0 beq s2,zero,0x4012e1ec / 4012e1ec daddu v0,zero,zero

    // DIFFERS: Call testDamageLetterCylinder (4012e1a8-4012e1b8)
    int32_t testResult = testDamageLetterCylinder(letterRaw, judgeBlock, filterClass, obj);  // 4012e1b0 jal 0x402ddd38
    if (testResult == 0)
        return 0;  // 4012e1b8 beq v0,zero,0x4012e1f0 / 4012e1bc daddu v0,zero,zero

    // DIFFERS: Check optional callback at *(letter+0x28) (4012e1c0-4012e1e8)
    uint32_t letterStruct = letter->damageDef;  // 4012e1c0 lw v0,40(s3)
    uint32_t callbackAddr = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(static_cast<std::uint32_t>(letterStruct))
                                ->filterCallback;  // 4012e1c4 lw v0,4(v0)

    if (callbackAddr != 0) {  // 4012e1c8 beq v0,zero,0x4012e1e4
        // Stored PS2 callback dispatch (4012e1d0 jalr ra,v0 / 4012e1d4 daddu a0,s1,zero).
        int32_t cbResult =
            aomcc_damage_execFilterCallback(callbackAddr, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));
        if (cbResult == 0)
            return 0;
        return 1;
    }

    return 1;  // 4012e1e8 daddu v0,zero,zero / 4012e1f0 epilogue
}

// Exact port of damageLetterFilterBox (RETAIL MANAGER 0x402ED188)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DE9F8 -- character class offsets
// UPGRADED: mods -- damageLetterFilterBox is hookable
inline int32_t damageLetterFilterBox(uint8_t* obj, uint8_t* letterRaw) {
    AOM_MOD_HOOK(damageLetterFilterBox, obj, letterRaw);
    ::manager::DamageBoxLetter* const letter = reinterpret_cast<::manager::DamageBoxLetter*>(letterRaw);
    // Resolve judge block by object type byte *(obj+8) (4012ea18-4012ea8c: type dispatch, identical to siblings)
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;  // 4012ea18 lbu v1,8(s1)
    uint8_t* judgeBlock = nullptr;

    if (objType == ::kernel::kScriptLayoutObj) {
        ScriptLayoutClass* const slc = GetScriptLayoutClass(obj);
        judgeBlock = slc->damageClass;
    } else if (objType < 0x0C) {
        if (objType == ::kernel::kScriptCharObj) {
            ::manager::CharacterClass* const ccObj =
                GetCharacterClass(reinterpret_cast<uint8_t*>(obj));        // 4012ea60 jal 0x402419e0
            judgeBlock = reinterpret_cast<uint8_t*>(&ccObj->damageClass);  // 4012ea6c addiu s0,v0,512
        } else {
            judgeBlock = nullptr;  // 4012ea38 daddu s0,zero,zero
        }
    } else if (objType == ::kernel::kScriptAnimationObj) {
        ::manager::ScriptAnimationClass* sac = GetScriptAnimationClass(obj);
        judgeBlock = reinterpret_cast<uint8_t*>(&sac->scriptLayout.damageClass);
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        judgeBlock = obj + 0x290;
    } else {
        judgeBlock = nullptr;  // 4012ea5c daddu s0,zero,zero
    }

    // Self-hit check (4012ea8c-4012ea94)
    uint8_t* letterOwner =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(letter->ownerObj));  // 4012ea8c lw v0,0(s3)
    if (obj == letterOwner)
        return 0;  // 4012ea90 beql / 4012ea94 daddu v0,zero,zero

    // Null judge block check (4012ea98-4012ea9c)
    if (judgeBlock == nullptr)
        return 0;  // 4012ea98 beql / 4012ea9c daddu v0,zero,zero

    // Resolve filter class s2 (4012eaa0-4012eaec, identical to siblings)
    uint8_t* filterClass = nullptr;  // 4012eaa8 daddu s2,zero,zero
    ::manager::CharacterClass* const ccObj =
        GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4012eaa4 jal 0x402419e0
    uint8_t* cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc != 0) {  // 4012eab0 beq v1,zero,0x4012eac4
        int8_t enableFlag = ccObj->damageEnable;
        filterClass = (enableFlag != 0) ? reinterpret_cast<uint8_t*>(cc) : nullptr;  // 4012eac0 movz
    }

    if (filterClass == nullptr) {                                              // 4012eac4 bne s2,zero,0x4012eaf0
        uint8_t* slc = reinterpret_cast<uint8_t*>(GetScriptLayoutClass(obj));  // 4012eacc jal 0x4028a458
        ::manager::ScriptLayoutClass* const slcObj = reinterpret_cast<::manager::ScriptLayoutClass*>(slc);
        if (slc != 0) {                                                       // 4012ead4 beq v0,zero,0x4012eae8
            int32_t layoutFlag = slcObj->letterProcMode;                      // 4012eadc lw v1,720(v0)
            if (layoutFlag != 0) {                                            // 4012eae4 movn
                filterClass = reinterpret_cast<uint8_t*>(&slcObj->layout70);  // 4012eae0 addiu v0,v0,112
            }
        }
    }

    if (filterClass == nullptr)
        return 0;  // 4012eae8 beq s2,zero,0x4012eb34 / 4012eb34 daddu v0,zero,zero

    // DIFFERS: Call testDamageLetterBox (4012eaf0-4012eb00)
    int32_t testResult = testDamageLetterBox(letterRaw, judgeBlock, filterClass, obj);  // 4012eaf8 jal 0x402de660
    if (testResult == 0)
        return 0;  // 4012eb00 beq v0,zero,0x4012eb38 / 4012eb04 daddu v0,zero,zero

    // DIFFERS: Check optional callback at *(letter+0x2C) (4012eb08-4012eb30)
    uint32_t letterStruct = letter->damageDef;  // 4012eb08 lw v0,44(s3)
    uint32_t callbackAddr = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(static_cast<std::uint32_t>(letterStruct))
                                ->filterCallback;  // 4012eb0c lw v0,4(v0)

    if (callbackAddr != 0) {  // 4012eb10 beq v0,zero,0x4012eb2c
        // Stored PS2 callback dispatch (4012eb18 jalr ra,v0 / 4012eb1c daddu a0,s1,zero).
        int32_t cbResult =
            aomcc_damage_execFilterCallback(callbackAddr, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));
        if (cbResult == 0)
            return 0;
        return 1;
    }

    return 1;  // 4012eb30 daddu v0,zero,zero / 4012eb38 epilogue
}

// Exact port of damageLetterFilterVolumeShape (RETAIL MANAGER 0x402ECCA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DE518 -- no logic change; the body was re-read against retail
// UPGRADED: mods -- damageLetterFilterVolumeShape is hookable
inline int32_t damageLetterFilterVolumeShape(uint8_t* obj, uint8_t* letterRaw) {
    AOM_MOD_HOOK(damageLetterFilterVolumeShape, obj, letterRaw);
    ::manager::DamageVolumeShapeLetter* const letter = reinterpret_cast<::manager::DamageVolumeShapeLetter*>(letterRaw);
    // Resolve judge block by object type byte *(obj+8) (4012e538-4012e5ac: type dispatch, identical to siblings)
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;  // 4012e538 lbu v1,8(s2)
    uint8_t* judgeBlock = nullptr;

    if (objType == ::kernel::kScriptLayoutObj) {
        ScriptLayoutClass* const slc = GetScriptLayoutClass(obj);
        judgeBlock = slc->damageClass;
    } else if (objType < 0x0C) {
        if (objType == ::kernel::kScriptCharObj) {
            ::manager::CharacterClass* const ccObj =
                GetCharacterClass(reinterpret_cast<uint8_t*>(obj));        // 4012e580 jal 0x402419e0
            judgeBlock = reinterpret_cast<uint8_t*>(&ccObj->damageClass);  // 4012e58c addiu s1,v0,512
        } else {
            judgeBlock = nullptr;  // 4012e558 daddu s1,zero,zero
        }
    } else if (objType == ::kernel::kScriptAnimationObj) {
        ::manager::ScriptAnimationClass* sac = GetScriptAnimationClass(obj);
        judgeBlock = reinterpret_cast<uint8_t*>(&sac->scriptLayout.damageClass);
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        judgeBlock = obj + 0x290;
    } else {
        judgeBlock = nullptr;  // 4012e57c daddu s1,zero,zero
    }

    // Self-hit check (4012e5ac-4012e5b4)
    uint8_t* letterOwner =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(letter->ownerObj));  // 4012e5ac lw v0,0(s3)
    if (obj == letterOwner)
        return 0;  // 4012e5b0 beql / 4012e5b4 daddu v0,zero,zero

    // Null judge block check (4012e5b8-4012e5bc)
    if (judgeBlock == nullptr)
        return 0;  // 4012e5b8 beql / 4012e5bc daddu v0,zero,zero

    // Resolve filter class s0 (4012e5c0-4012e5f4, identical logic to siblings)
    uint8_t* filterClass = nullptr;  // s0 starts at zero
    uint8_t* cc =
        reinterpret_cast<uint8_t*>(GetCharacterClass(reinterpret_cast<uint8_t*>(obj)));  // 4012e5c0 jal 0x402419e0
    if (cc != 0) {  // retail 402ecd5c bne s0,zero,0x402ecd88
        // Retail has no +0x532 enable test here, unlike the three sibling filters.
        filterClass = reinterpret_cast<uint8_t*>(cc);
    }

    if (filterClass == nullptr) {                                              // 4012e5cc bne s0,zero,0x4012e5f8
        uint8_t* slc = reinterpret_cast<uint8_t*>(GetScriptLayoutClass(obj));  // 4012e5d4 jal 0x4028a458
        ::manager::ScriptLayoutClass* const slcObj = reinterpret_cast<::manager::ScriptLayoutClass*>(slc);
        if (slc != 0) {                                                       // 4012e5dc beq v0,zero,0x4012e5f0
            int32_t layoutFlag = slcObj->letterProcMode;                      // 4012e5e4 lw v1,720(v0)
            if (layoutFlag != 0) {                                            // 4012e5ec movn
                filterClass = reinterpret_cast<uint8_t*>(&slcObj->layout70);  // 4012e5e8 addiu v0,v0,112
            }
        }
    }

    if (filterClass == nullptr)
        return 0;  // 4012e5f0 beq s0,zero,0x4012e63c / 4012e63c daddu v0,zero,zero

    // Call testDamageLetterVolumeShape (4012e5f8-4012e608)
    int32_t testResult =
        testDamageLetterVolumeShape(letterRaw, judgeBlock, filterClass, obj);  // 4012e600 jal 0x402de210
    if (testResult == 0)
        return 0;  // 4012e608 beq v0,zero,0x4012e640 / 4012e60c daddu v0,zero,zero

    // Check optional callback at *(letter+0x34) (4012e610-4012e638)
    uint32_t letterStruct = letter->damageDef;  // 4012e610 lw v0,52(s3)
    uint32_t callbackAddr = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(static_cast<std::uint32_t>(letterStruct))
                                ->filterCallback;  // 4012e614 lw v0,4(v0)

    if (callbackAddr != 0) {  // 4012e618 beq v0,zero,0x4012e634
        // Stored PS2 callback dispatch (4012e620 jalr ra,v0 / 4012e624 daddu a0,s2,zero).
        int32_t cbResult =
            aomcc_damage_execFilterCallback(callbackAddr, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));
        if (cbResult == 0)
            return 0;
        return 1;
    }

    return 1;  // 4012e638 daddu v0,zero,zero / 4012e640 epilogue
}

// Exact port of damageLetterFilterDirect (PREVIEW MANAGER 0x402DF988), unnamed FUN_402df988
// Name invented: not in the binary
// UPGRADED: mods -- damageLetterFilterDirect is hookable
// SendDirectDamageLetter's filter word (stored at 0x402DF1E8). a1 (the staged header) is not read.
inline int32_t damageLetterFilterDirect(uint8_t* obj, uint8_t* header) {
    AOM_MOD_HOOK(damageLetterFilterDirect, obj, header);
    const ::manager::ScriptLayoutClass* slc = GetScriptLayoutClass(obj);  // 4012f990
    if (slc == 0)
        return 1;                             // 4012f99c
    return slc->letterProcMode != 0 ? 1 : 0;  // 4012f9a4 sltu
}

// Exact port of damageLetterDeliveryDispatch (PREVIEW MANAGER 0x402DF870)
// Name invented: not in the binary
// UPGRADED: mods -- damageLetterDeliveryDispatch is hookable
inline int32_t damageLetterDeliveryDispatch(uint8_t* obj, uint8_t* regionA) {
    AOM_MOD_HOOK(damageLetterDeliveryDispatch, obj, regionA);
    ::manager::DamageLetterRegionA* const region = reinterpret_cast<::manager::DamageLetterRegionA*>(regionA);
    const uint32_t cb = region->filterFunc;   // lw v0,0(a1)
    uint8_t* const header = region->bytes10;  // addiu a1,a1,16 (delay)
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(cb)) {
    case fn::manager::damageLetterFilterSphere:
        return damageLetterFilterSphere(obj, header);
    case fn::manager::damageLetterFilterCylinder:
        return damageLetterFilterCylinder(obj, header);
    case fn::manager::damageLetterFilterBox:
        return damageLetterFilterBox(obj, header);
    case fn::manager::damageLetterFilterVolumeShape:
        return damageLetterFilterVolumeShape(obj, header);
    case fn::manager::damageLetterFilterDirect:
        return damageLetterFilterDirect(obj, header);
    default:
        ::kernel::name_registry::missingFunction("damage letter filter", cb, "(regionA=%p)",
                                                 static_cast<void*>(regionA));
        return 0;
    }
}

// Exact port of damageLetterRegionACtor (PREVIEW MANAGER 0x402DF890)
// Name invented: not in the binary
// UPGRADED: mods -- damageLetterRegionACtor is hookable
// symtab-absent; The damage LetterType's region-A constructor (LT+0x8; create_letter calls it with a0 = letter+0x30):
// zeroes the filter word, then poison-fills the staged
// header area: memset(regionA+0x10, 126, 64) — memset reloc-NAMED @0x402df8ac.
inline void damageLetterRegionACtor(uint8_t* regionA) {
    AOM_MOD_HOOK(damageLetterRegionACtor, regionA);
    ::manager::DamageLetterRegionA* const region = reinterpret_cast<::manager::DamageLetterRegionA*>(regionA);
    region->filterFunc = 0;                 // sw zero,0(a0)
    std::memset(region->bytes10, 126, 64);  // tail j memset
}

// Exact port of damageLetterRegionBCtor (PREVIEW MANAGER 0x402DF8E0)
// Name invented: not in the binary
// UPGRADED: mods -- damageLetterRegionBCtor is hookable
inline void damageLetterRegionBCtor(void* param) {
    AOM_MOD_HOOK(damageLetterRegionBCtor, param);
    std::memset(param, 126, 128);
}
