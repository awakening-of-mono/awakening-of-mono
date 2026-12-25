#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion (KERNEL data 0x40033000, reloc-named)
#include "light_col_man_struct.h"
#include "../animation/object_animation_frame_struct.h"
#include "../motion/anim_obj_def_struct.h"

extern "C" void aomcc_gameLightUserFunc(std::uint32_t ps2CodeWord, std::int32_t lightClass);

namespace manager {

// In-TU / cross-file callees (namespace-scope decls, manager_decls.h idiom):
bool IsFullFixFormat(uint32_t value);                   // 0x402387D0
void gluGetLookAtPosition(float* out, float distance);  // 0x40213670 (survivor)

// Exact port of UpdateClipGameLight (PREVIEW MANAGER 0x40273FC0)
// UPGRADED: mods -- UpdateClipGameLight is hookable
inline void UpdateClipGameLight(::manager::GameLightClass* gl, const uint8_t* animData) {
    AOM_MOD_HOOK(UpdateClipGameLight, gl, animData);
    const ::manager::GameLightFrameBlock* const s1 =
        &reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animData)->gameLight;  // 400c3fd0
    std::memcpy(gl->position, s1->position, 16);                                         // lq/sq +0x00
    std::memcpy(gl->quaternion, s1->quaternion, 16);                                     // lq/sq +0x10

    // Colour bytes: the float->u32 sequence (c.ole.s 2^31; its 0x80000000 OR misses the low byte).
    uint8_t* col = reinterpret_cast<uint8_t*>(&gl->color);  // +0x20
    col[0] = static_cast<uint8_t>((2147483648.0f <= (s1->colorR))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((s1->colorR), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(s1->colorR));  // sb +0x20 (bc1fl pair)
    col[1] = static_cast<uint8_t>((2147483648.0f <= (s1->colorG))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((s1->colorG), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(s1->colorG));  // sb +0x21 (bc1fl pair)
    col[2] = static_cast<uint8_t>((2147483648.0f <= (s1->colorB))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((s1->colorB), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(s1->colorB));  // sb +0x22 (bc1f)
    col[3] = 0xff;                                                        // 400c4094 sb -1,+0x23

    int32_t cb = static_cast<int32_t>(gl->userFunc);                                              // 400c4098 lw +0x54
    reinterpret_cast<int32_t&>(gl->intensity) = reinterpret_cast<const int32_t&>(s1->intensity);  // 400c40a0 swc1 +0x24
    reinterpret_cast<int32_t&>(gl->range) = reinterpret_cast<const int32_t&>(s1->range);  // 400c40ac swc1 +0x28 (delay)
    if (cb != 0) {                                                                        // 400c40a8 beq
        aomcc_gameLightUserFunc(static_cast<uint32_t>(cb),                                // 400c40b0 jalr
                                static_cast<int32_t>(reinterpret_cast<uintptr_t>(gl)));
    }
    int32_t colorWord = static_cast<int32_t>(gl->color);       // 400c40b8 lw +0x20
    reinterpret_cast<int32_t&>(gl->appliedColor) = colorWord;  // 400c40c0 (jal delay) sw +0x3c
    uint8_t brightness =
        static_cast<uint8_t>(::kernel::iosCalcIcolorToBrightness(static_cast<uint32_t>(colorWord)));  // 400c40bc
    gl->brightness = brightness;                                             // 400c40c8 sb +0x38
    float scaledIntensity = static_cast<float>(brightness) * gl->intensity;  // 400c40dc mul.s
    if (scaledIntensity < 0.0f)
        scaledIntensity = -scaledIntensity;  // 400c40e4 bc1tl neg.s
    gl->maxIntensity = scaledIntensity;      // 400c40f0 swc1 +0x40
    float range = gl->range;                 // 400c40ec lwc1 +0x28
    gl->rangeSq = range * range;             // 400c40fc swc1 +0x34
    reinterpret_cast<int32_t&>(gl->coneInnerCos) =
        reinterpret_cast<const int32_t&>(s1->coneInnerCos);  // 400c4104 swc1 +0x44
    reinterpret_cast<int32_t&>(gl->coneOuterCos) =
        reinterpret_cast<const int32_t&>(s1->coneOuterCos);  // 400c410c swc1 +0x48
    float clipRange = s1->clipRange;                         // 400c4110 lwc1
    gl->clipRangeSq = clipRange * clipRange;                 // 400c411c swc1 +0x4c
}

// Exact port of NewCreateGameLightClass (RETAIL MANAGER 0x4027CBF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402748A8 -- also sets the byte at +0x39
// UPGRADED: mods -- NewCreateGameLightClass is hookable
inline int32_t NewCreateGameLightClass(uint32_t flags, int32_t param2) {
    AOM_MOD_HOOK(NewCreateGameLightClass, flags, param2);
    ::manager::GameLightClass* lightClass = nullptr;  // s0
    int32_t lastObj = 0;                              // s1
    bool created = false;                             // s5
    int32_t mgr = GetLightColMan();                   // 400c48dc  s2
    ::manager::LightColMan* const mgrObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(mgr));

    int32_t link = ::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->gameLightFreeGroup)));  // 400c48f0
    if (link != 0) {
        lastObj = link;
        if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(lastObj))->type ==
            ::kernel::kGameLightObj) {
            lightClass = &::kernel::ps2mem::ps2ptr<::manager::GameLightObj>(static_cast<std::uint32_t>(lastObj))
                              ->gameLight20;  // 400c4920 movz
        }
        isysAddGroupWithLinkParam(lastObj,
                                  static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->gameLightActiveGroup)),
                                  0, 0);  // 400c491c
        ::kernel::_isysDeleteGroup(lastObj,
                                   static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->gameLightFreeGroup)),
                                   0);                        // 400c492c
        mgrObj->dirtyFlags |= ::manager::kLightColGameAdded;  // 400c4938
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);  // 400c4948
    }
    if (lightClass != nullptr) {
        lightClass->flags =
            flags | (0x80000u | kGameLightFixed | kGameLightFrameFlag | kGameLightPoint);  // 400c4970 sw +0x2c

        float camPos[4];                                // sp+0
        gluGetLookAtPosition(camPos, 8.0f);             // 400c496c (f12 = 0x41000000)
        std::memcpy(lightClass->position, camPos, 16);  // 400c498c sq +0x00

        // 400c4994..400c49a0: sb -1 at +0x23,+0x20,+0x21,+0x22 (white, alpha 0xff)
        reinterpret_cast<uint8_t*>(&lightClass->color)[3] = 0xff;
        reinterpret_cast<uint8_t*>(&lightClass->color)[0] = 0xff;
        reinterpret_cast<uint8_t*>(&lightClass->color)[1] = 0xff;
        reinterpret_cast<uint8_t*>(&lightClass->color)[2] = 0xff;

        lightClass->intensity = 1.0f;                                   // 400c49a4 swc1 +0x24
        int32_t colorWord = static_cast<int32_t>(lightClass->color);    // 400c49a8 lw +0x20
        std::memcpy(lightClass->quaternion, ::IdentityQuaternion, 16);  // 400c49ac sq +0x10 (0,0,0,1)
        lightClass->appliedColor = static_cast<uint32_t>(colorWord);    // 400c49b4 (jal delay) sw +0x3c
        uint8_t brightness =
            static_cast<uint8_t>(::kernel::iosCalcIcolorToBrightness(static_cast<uint32_t>(colorWord)));  // 400c49b0
        lightClass->brightness = brightness;                                             // 400c49bc sb +0x38
        float scaledIntensity = static_cast<float>(brightness) * lightClass->intensity;  // 400c49d8 mul.s
        if (scaledIntensity < 0.0f)
            scaledIntensity = -scaledIntensity;      // 400c49e0 bc1tl neg.s
        lightClass->maxIntensity = scaledIntensity;  // 400c49e8 swc1 +0x40

        created = true;
        lightClass->available = 1;         // 4027cd4c sb v0,57(s0)
        lightClass->range = 10.0f;         // 400c4a00 swc1 +0x28 (0x41200000)
        lightClass->rangeSq = 100.0f;      // 400c4a04 swc1 +0x34 (0x42c80000)
        lightClass->name = param2;         // 400c4a08 sw +0x30 (incoming a1)
        lightClass->coneOuterCos = -1.0f;  // 400c4a0c swc1 +0x48
        lightClass->clipRangeSq = 0.0f;    // 400c4a10 swc1 +0x4c
        lightClass->userFunc = 0;          // 400c4a14 sw +0x54
        lightClass->coneInnerCos = -1.0f;  // 400c4a18 swc1 +0x44
        lightClass->userParam = 0;         // 400c4a1c sw +0x50
    }
    return created;  // v0 = s5
}

// Exact port of applyGameLightLayoutCommand (PREVIEW MANAGER 0x40273B60)
// Name invented: not in the binary
// UPGRADED: mods -- applyGameLightLayoutCommand is hookable
inline int32_t applyGameLightLayoutCommand(int32_t lightClass, int32_t def, int32_t src) {
    AOM_MOD_HOOK(applyGameLightLayoutCommand, lightClass, def, src);
    ::manager::GameLightClass* const gl =
        ::kernel::ps2mem::ps2ptr<::manager::GameLightClass>(static_cast<std::uint32_t>(lightClass));
    int32_t envBlk = 0;  // s1
    int32_t srcBlk = 0;  // s2
    const ::manager::AnimObjResourceNode* const defRec =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNode>(static_cast<std::uint32_t>(def));
    gl->flags = 0;                                // 400c3b84
    int32_t type = defRec->nodeType;              // 400c3b88
    if (static_cast<uint32_t>(type - 27) < 9u) {  // 400c3b90 sltiu
        switch (type) {                           // 400c3bac jr (table 0x40318230)
        case ::manager::kAnimTrackGameLightFlag2:
            srcBlk = src + 0x10;
            gl->flags |= kGameLightAimed;
            break;
        case ::manager::kAnimTrackGameLightFlag1:
            srcBlk = src + 0x10;
            gl->flags |= kGameLightPoint;
            break;
        case ::manager::kAnimTrackClipGameLightDirectional:
            envBlk = src + 0x10;
            gl->flags |= kGameLightClipDirectional;
            break;
        case ::manager::kAnimTrackClipGameLightFlag8:
            envBlk = src + 0x10;
            gl->flags |= kGameLightClipPoint;
            break;
        case ::manager::kAnimTrackClipGameLightFlag10:
            envBlk = src + 0x10;
            gl->flags |= kGameLightClipAimed;
            break;
        default:
            break;  // 29..32 → 0x40273c08
        }
    }
    gl->name = defRec->name;  // 400c3c08/10

    int32_t blk = (envBlk != 0) ? envBlk : srcBlk;  // 400c3c0c beq s1,zero
    const ::manager::GameLightFrameBlock* const blkRec =
        ::kernel::ps2mem::ps2ptr<const ::manager::GameLightFrameBlock>(static_cast<std::uint32_t>(blk));
    std::memcpy(gl->position, blkRec->position, 16);      // lq/sq +0x00
    std::memcpy(gl->quaternion, blkRec->quaternion, 16);  // lq/sq +0x10
    uint8_t* col = reinterpret_cast<uint8_t*>(&gl->color);
    col[0] = static_cast<uint8_t>((2147483648.0f <= (blkRec->colorR))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((blkRec->colorR), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(blkRec->colorR));  // sb +0x20
    col[1] = static_cast<uint8_t>((2147483648.0f <= (blkRec->colorG))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((blkRec->colorG), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(blkRec->colorG));  // sb +0x21
    col[2] = static_cast<uint8_t>((2147483648.0f <= (blkRec->colorB))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((blkRec->colorB), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(blkRec->colorB));  // sb +0x22
    col[3] = 0xff;                                                            // sb +0x23
    gl->intensity = blkRec->intensity;
    gl->range = blkRec->range;
    if (envBlk != 0) {  // env-only tail 400c3ce4..
        const ::manager::GameLightFrameBlock* const envRec =
            ::kernel::ps2mem::ps2ptr<const ::manager::GameLightFrameBlock>(static_cast<std::uint32_t>(envBlk));
        gl->coneInnerCos = envRec->coneInnerCos;
        gl->coneOuterCos = envRec->coneOuterCos;
        float r = envRec->clipRange;
        gl->clipRangeSq = r * r;  // 400c3cf8 mul.s
    }

    int32_t cb = static_cast<int32_t>(gl->userFunc);
    if (cb != 0) {                                                       // 400c3ddc beql
        aomcc_gameLightUserFunc(static_cast<uint32_t>(cb), lightClass);  // 400c3de4 jalr
    }
    int32_t colorWord = static_cast<int32_t>(gl->color);
    reinterpret_cast<int32_t&>(gl->appliedColor) = colorWord;  // 400c3df4 (jal delay)
    uint8_t b =
        static_cast<uint8_t>(::kernel::iosCalcIcolorToBrightness(static_cast<uint32_t>(colorWord)));  // 400c3df0
    gl->brightness = b;                                                                               // 400c3dfc sb
    float scaled = static_cast<float>(b) * gl->intensity;                                             // 400c3e10 mul.s
    if (scaled < 0.0f)
        scaled = -scaled;         // 400c3e18 bc1tl neg.s
    gl->maxIntensity = scaled;    // 400c3e24
    float range = gl->range;      // 400c3e20
    gl->rangeSq = range * range;  // 400c3e30

    int32_t blk2 = (envBlk != 0) ? envBlk : srcBlk;  // 400c3e2c beq s1,zero
    if (::kernel::ps2mem::ps2ptr<const ::manager::GameLightFrameBlock>(static_cast<std::uint32_t>(blk2))->lightFlag !=
        0) {                               // 400c3e34/68 lb
        gl->flags |= kGameLightFrameFlag;  // ori 0x100
    }
    int32_t fmtPtr = defRec->nodeData;  // lw v0,8(s3)
    bool full = IsFullFixFormat(static_cast<uint32_t>(
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(fmtPtr))));  // 400c3e50/84 jal, a0=*(*(def+8))
    reinterpret_cast<int32_t&>(gl->flags) |=
        (full ? static_cast<int32_t>(kGameLightFixed) : static_cast<int32_t>(kGameLightEnvelope));  // 400c3ea0/3e98
    return 1;                                                                                       // 400c3eb0
}

// Exact port of AddGaLightMan (PREVIEW MANAGER 0x40274A78)
// UPGRADED: mods -- AddGaLightMan is hookable
inline int32_t AddGaLightMan(int32_t param1, int32_t param2) {
    AOM_MOD_HOOK(AddGaLightMan, param1, param2);
    int32_t lastObj = 0;                              // s2
    ::manager::GameLightClass* lightClass = nullptr;  // s4
    bool found = false;                               // sp+0
    int32_t mgr = GetLightColMan();                   // 400c4ab4  s5
    ::manager::LightColMan* const mgrObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(mgr));
    int32_t link = ::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->gameLightFreeGroup)));  // 400c4ac4  s0
    while (link != 0) {
        lastObj = link;  // 400c4af0 (identity)
        lightClass =
            (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(lastObj))->type ==
             ::kernel::kGameLightObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::GameLightObj>(static_cast<std::uint32_t>(lastObj))->gameLight20
                : nullptr;                    // 400c4b04 movz
        if (lightClass != nullptr) {          // 400c4b08
            bool foundHere = false;           // s3 (400c4b14)
            int32_t mgr2 = GetLightColMan();  // 400c4b10  s1 (jal-delay v0 capture)
            ::manager::LightColMan* const mgr2Obj =
                ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(mgr2));
            if (applyGameLightLayoutCommand(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(lightClass)), param1,
                                            param2) != 0) {  // 400c4b24 (always 1)
                isysAddGroupWithLinkParam(
                    lastObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgr2Obj->gameLightActiveGroup)), 0,
                    0);            // 400c4b40
                foundHere = true;  // (jal delay 400c4b44)
                ::kernel::_isysDeleteGroup(
                    lastObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgr2Obj->gameLightFreeGroup)),
                    0);  // 400c4b50
            }
            if (foundHere) {   // 400c4b58
                found = true;  // 400c4b60 sw sp+0
                break;
            }
        }
        link = ::kernel::isysGroupForNext(link);  // 400c4adc
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);  // 400c4b6c
    }
    int32_t result = found ? static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(lightClass)) : 0;  // 400c4b88 movn
    mgrObj->dirtyFlags |= ::manager::kLightColGameAdded;                                              // 400c4b8c
    return result;
}

// Exact port of UpdateGameLight (PREVIEW MANAGER 0x40274BF8)
// UPGRADED: mods -- UpdateGameLight is hookable
inline void UpdateGameLight(::manager::GameLightClass* gl, const uint8_t* animData) {
    AOM_MOD_HOOK(UpdateGameLight, gl, animData);
    const ::manager::GameLightFrameBlock* const s1 =
        &reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animData)->gameLight;  // 400c4bfc
    std::memcpy(gl->position, s1->position, 16);                                         // lq/sq +0x00
    std::memcpy(gl->quaternion, s1->quaternion, 16);                                     // lq/sq +0x10

    uint8_t* col = reinterpret_cast<uint8_t*>(&gl->color);  // +0x20
    col[0] = static_cast<uint8_t>((2147483648.0f <= (s1->colorR))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((s1->colorR), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(s1->colorR));  // sb +0x20 (bc1fl pair)
    col[1] = static_cast<uint8_t>((2147483648.0f <= (s1->colorG))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((s1->colorG), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(s1->colorG));  // sb +0x21 (bc1fl pair)
    col[2] = static_cast<uint8_t>((2147483648.0f <= (s1->colorB))
                                      ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((s1->colorB), 2147483648.0f))
                                      : ::vu0::ps2_cvt_w_s(s1->colorB));  // sb +0x22 (bc1f)
    col[3] = 0xff;                                                        // 400c4cc8 sb -1,+0x23

    int32_t cb = static_cast<int32_t>(gl->userFunc);                                              // 400c4ccc lw +0x54
    reinterpret_cast<int32_t&>(gl->intensity) = reinterpret_cast<const int32_t&>(s1->intensity);  // 400c4cd4 swc1 +0x24
    reinterpret_cast<int32_t&>(gl->range) = reinterpret_cast<const int32_t&>(s1->range);  // 400c4ce0 swc1 +0x28 (delay)
    if (cb != 0) {                                                                        // 400c4cdc beq
        aomcc_gameLightUserFunc(static_cast<uint32_t>(cb),                                // 400c4ce4 jalr
                                static_cast<int32_t>(reinterpret_cast<uintptr_t>(gl)));
    }
    int32_t colorWord = static_cast<int32_t>(gl->color);       // 400c4cec lw +0x20
    reinterpret_cast<int32_t&>(gl->appliedColor) = colorWord;  // 400c4cf4 (jal delay) sw +0x3c
    uint8_t brightness =
        static_cast<uint8_t>(::kernel::iosCalcIcolorToBrightness(static_cast<uint32_t>(colorWord)));  // 400c4cf0
    gl->brightness = brightness;                                             // 400c4cfc sb +0x38
    float scaledIntensity = static_cast<float>(brightness) * gl->intensity;  // 400c4d10 mul.s
    if (scaledIntensity < 0.0f)
        scaledIntensity = -scaledIntensity;  // 400c4d18 bc1tl neg.s
    gl->maxIntensity = scaledIntensity;      // 400c4d24 swc1 +0x40
    float range = gl->range;                 // 400c4d20 lwc1 +0x28
    gl->rangeSq = range * range;             // 400c4d30 swc1 +0x34
}

// Exact port of CalcColorParamGameLight (RETAIL MANAGER 0x4027D098)
// UPGRADED: mods -- CalcColorParamGameLight is hookable
inline void CalcColorParamGameLight(::manager::GameLightClass* gl) {
    AOM_MOD_HOOK(CalcColorParamGameLight, gl);
    const std::uint32_t colorWord = gl->color;
    gl->appliedColor = colorWord;
    const std::uint8_t brightness = static_cast<std::uint8_t>(::kernel::iosCalcIcolorToBrightness(colorWord));
    gl->brightness = brightness;
    float result = static_cast<float>(brightness) * gl->intensity;
    if (result < 0.0f)
        result = -result;
    gl->maxIntensity = result;
}

// Exact port of DeleteGameLight (PREVIEW MANAGER 0x40273ed0):
// UPGRADED: mods -- DeleteGameLight is hookable
inline void DeleteGameLight(int32_t lightClass) {
    AOM_MOD_HOOK(DeleteGameLight, lightClass);
    int32_t lightColMan = GetLightColMan();  // GetLightCollisionManager singleton
    ::manager::LightColMan* const lightColManObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(lightColMan));
    int64_t listNode = ::kernel::isysGroupForFirst(static_cast<int32_t>(
        reinterpret_cast<std::uintptr_t>(&lightColManObj->gameLightActiveGroup)));  // isysGroupForEntry
    // Host isysGroupForFirst returns objDataPtr directly (PS2's lw at offset 0 is already applied)
    int32_t currentObj = listNode;

    while (listNode != 0) {
        currentObj = listNode;
        ::manager::GameLightClass* const objClass =
            (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(currentObj))->type ==
             ::kernel::kGameLightObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::GameLightObj>(static_cast<std::uint32_t>(currentObj))
                       ->gameLight20
                : nullptr;

        if (objClass != nullptr && static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(objClass)) == lightClass) {
            int32_t managerBase = GetLightColMan();
            ::manager::LightColMan* const managerBaseObj =
                ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(managerBase));
            objClass->flags = 0;
            isysAddGroupWithLinkParam(
                currentObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&managerBaseObj->gameLightFreeGroup)),
                0, 0);  // Move to active list
            ::kernel::_isysDeleteGroup(
                currentObj,
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&managerBaseObj->gameLightActiveGroup)),
                0);  // Remove from pool
            break;
        }
        listNode = ::kernel::isysGroupForNext(listNode);  // isysNext
    }

    if (currentObj != 0) {
        ::kernel::isysGroupForExit(currentObj);  // isysGroupForExit
    }

    lightColManObj->dirtyFlags |= ::manager::kLightColDeleted;
}

// Exact port of GameLightCalcOutSideParam (PREVIEW MANAGER 0x40274D98):
// UPGRADED: mods -- GameLightCalcOutSideParam is hookable
inline void GameLightCalcOutSideParam(::manager::GameLightClass* gl) {
    AOM_MOD_HOOK(GameLightCalcOutSideParam, gl);
    float range = gl->range;
    gl->rangeSq = range * range;
}

inline int32_t GetLightColMan();
// Exact port of ForceDelGameLighObj (PREVIEW MANAGER 0x40274da8):
// UPGRADED: mods -- ForceDelGameLighObj is hookable
inline void ForceDelGameLighObj(uint8_t* obj) {
    AOM_MOD_HOOK(ForceDelGameLighObj, obj);
    extern void isysAddGroupWithLinkParam(int32_t, int32_t, int32_t, int32_t);

    ::manager::LightColMan* const lightColMan =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(GetLightColMan()));
    ::manager::GameLightClass* target =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kGameLightObj)
            ? &reinterpret_cast<::manager::GameLightObj*>(obj)->gameLight20
            : nullptr;
    if (target) {
        target->flags = 0;
    }

    int32_t objPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    int32_t grp524 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lightColMan->gameLightFreeGroup));
    int32_t grp528 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lightColMan->gameLightActiveGroup));

    isysAddGroupWithLinkParam(objPtr, grp524, 0, 0);
    ::kernel::_isysDeleteGroup(objPtr, grp528, 0);
}

// Exact port of GameLightCalcImpact (PREVIEW MANAGER 0x40274E28):
// Exact port of GameLightCalcImpact (PREVIEW MANAGER 0x40274E28):
// UPGRADED: mods -- GameLightCalcImpact is hookable
inline float GameLightCalcImpact(float dist, const ::manager::GameLightClass* gl) {
    AOM_MOD_HOOK(GameLightCalcImpact, dist, gl);
    float range = gl->range;
    float maxInt = gl->maxIntensity;
    float val = maxInt * (1.0f - ::vu0::ps2_div(dist, range));
    return val < 0.0f ? -val : val;
}

// Exact port of deleteGameLightObj (PREVIEW MANAGER 0x40274A50): FAITHFUL EMPTY — the binary is
// UPGRADED: mods -- deleteGameLightObj is hookable
inline void deleteGameLightObj() {
    AOM_MOD_HOOK(deleteGameLightObj);
}

// Exact port of GetGameLightClass (PREVIEW MANAGER 0x40274a58):
// UPGRADED: mods -- GetGameLightClass is hookable
inline GameLightClass* GetGameLightClass(int objPtr) {
    AOM_MOD_HOOK(GetGameLightClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kGameLightObj
               ? &::kernel::ps2mem::ps2ptr<GameLightObj>(o)->gameLight20
               : nullptr;
}

// Exact port of SetGameLightUserParam (PREVIEW MANAGER 0x40274E10):
// UPGRADED: mods -- SetGameLightUserParam is hookable
inline void SetGameLightUserParam(int lightClassPtr, uint32_t param) {
    AOM_MOD_HOOK(SetGameLightUserParam, lightClassPtr, param);
    ::manager::GameLightClass* const gl =
        ::kernel::ps2mem::ps2ptr<::manager::GameLightClass>(static_cast<std::uint32_t>(lightClassPtr));
    gl->userParam = param;
}

// Exact port of SetGameLightUserFunc (PREVIEW MANAGER 0x40274E18):
// UPGRADED: mods -- SetGameLightUserFunc is hookable
inline void SetGameLightUserFunc(int lightClassPtr, uint32_t funcPtr) {
    AOM_MOD_HOOK(SetGameLightUserFunc, lightClassPtr, funcPtr);
    ::manager::GameLightClass* const gl =
        ::kernel::ps2mem::ps2ptr<::manager::GameLightClass>(static_cast<std::uint32_t>(lightClassPtr));
    gl->userFunc = funcPtr;
}

// Exact port of SetGameLightAvailable (RETAIL MANAGER 0x4027CDC8)
// UPGRADED: mods -- SetGameLightAvailable is hookable
//   Simple setter: stores byte value at obj+57.
inline void SetGameLightAvailable(::manager::GameLightClass* gl, uint8_t value) {
    AOM_MOD_HOOK(SetGameLightAvailable, gl, value);
    gl->available = value;
}

}  // namespace manager
