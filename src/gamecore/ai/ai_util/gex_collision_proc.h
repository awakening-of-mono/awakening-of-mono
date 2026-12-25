#pragma once
#include "ai_util_decls.h"
#include "animal_work_struct.h"
#include "../gex_tail_work_struct.h"
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::XUnitVector / ::YUnitVector -- extern "C" at
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../../manager/character/script_class_struct.h"
// GLOBAL scope, NOT inside namespace kernel.
#include "../ai_debug.h"
#include <cstring>

namespace gamecore {

// Exact port of AI_InitAnimalWork (PREVIEW GAMECORE 0x4018ABC0):
// UPGRADED: mods -- AI_InitAnimalWork is hookable
inline void AI_InitAnimalWork(std::uintptr_t work, std::uint32_t animalType) {
    AOM_MOD_HOOK(AI_InitAnimalWork, work, animalType);
    AnimalWork* w = reinterpret_cast<AnimalWork*>(work);
    w->type = static_cast<int32_t>(animalType);
    w->group08 = -1;
    w->param = 0;
    w->group04 = -1;
    w->skipMotionTime = 0;
}

// Exact port of AI_InitAnimalOptimize (PREVIEW GAMECORE 0x4018AA40)
// UPGRADED: mods -- AI_InitAnimalOptimize is hookable
// The parameter is the plain address the binary passes in a0 (`4018aa4c sw zero,8(a0)`), not a
// reference: every call site holds it as an integer handle, exactly as for AI_InitAnimalWork above.
inline void AI_InitAnimalOptimize(std::uintptr_t optimize) {
    AOM_MOD_HOOK(AI_InitAnimalOptimize, optimize);
    AnimalOptimize* opt = reinterpret_cast<AnimalOptimize*>(optimize);
    opt->screenRadius = 0.0f;  // 4018aa4c  sw zero,8(a0)
    opt->active = 1;           // 4018aa50  sw v0,0(a0)
    opt->distance = 30.0f;     // 4018aa58  swc1 f0,4(a0)   (0x41f00000)
}

// Exact port of gexStopColProc (RETAIL GAMECORE 0x401B1748)
// UPGRADED: mods -- gexStopColProc is hookable
inline void gexStopColProc(void* charaObj) {
    AOM_MOD_HOOK(gexStopColProc, charaObj);
    ::manager::setCharacterObjCollisionProcFlag(static_cast<uint8_t*>(charaObj), 0);
}

// Exact port of gextailStopColProc (RETAIL GAMECORE 0x401B3BD8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A0318 -- after the flag, copies the character work's +0x60 quaternion to the layout class's, as gextailSetLandQuat
// UPGRADED: mods -- gextailStopColProc is hookable
inline void gextailStopColProc(void* charaObj) {
    AOM_MOD_HOOK(gextailStopColProc, charaObj);
    ::manager::setCharacterObjCollisionProcFlag(static_cast<uint8_t*>(charaObj), 0);
    ::manager::ScriptCharacterClass* const scc = ::manager::GetScriptCharacterClass(static_cast<uint8_t*>(charaObj));
    const std::uint32_t work = scc->aiWork.addr;
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
    if (work != 0) {
        float* const dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(layout->quatPtr.addr));
        std::memcpy(dst, ::kernel::ps2mem::ps2ptr<const GexTailWork>(work)->attachedQuat, 16);
    }
}

// Exact port of gextailStartColProc (PREVIEW GAMECORE 0x401A0330):
// UPGRADED: mods -- gextailStartColProc is hookable
// Tail-call wrapper. Preserves a0, sets a1 to 1, and jumps to KERNEL 0x40042ef0.
inline void gextailStartColProc(void* charaObj) {
    AOM_MOD_HOOK(gextailStartColProc, charaObj);
    ::manager::setCharacterObjCollisionProcFlag(static_cast<uint8_t*>(charaObj), 1);
}

// Exact port of gextailSetLandQuat (RETAIL GAMECORE 0x401B3B90):
// UPGRADED: mods -- gextailSetLandQuat is hookable
inline void gextailSetLandQuat(void* obj) {
    AOM_MOD_HOOK(gextailSetLandQuat, obj);
    ::manager::ScriptCharacterClass* srcLayout = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    // 401b3ba8 `lw s1,4608(v0)` -- 4-byte field; was an 8-byte host read (void**).
    void* quatSrc = reinterpret_cast<void*>(static_cast<uintptr_t>(srcLayout->aiWork.addr));

    ::manager::LayoutClass* dstObj = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    if (quatSrc != nullptr) {
        float* srcQ = (float*)((uint8_t*)quatSrc + 0x60);
        // 401b3bbc `lw v1,316(v0)` -- 4-byte field; was an 8-byte host read (float**).
        float* dstQ = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(dstObj->quatPtr.addr));
        dstQ[0] = srcQ[0];
        dstQ[1] = srcQ[1];
        dstQ[2] = srcQ[2];
        dstQ[3] = srcQ[3];
    }
}

// Exact port of gextailUpdateQuat (RETAIL GAMECORE 0x401B3188)
// 136 instructions, COVERAGE
// UPGRADED: mods -- gextailUpdateQuat is hookable
inline void gextailUpdateQuat(void* obj) {
    AOM_MOD_HOOK(gextailUpdateQuat, obj);
    using namespace vu0;

    // 0x401B3198/9C: a0 forwarded; s0 = obj.
    ::manager::ScriptCharacterClass* charClass = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));

    // 0x401B31A8 -- the `jal GetLayoutClass` DELAY SLOT, so it reads the PREVIOUS v0.
    uint8_t* tailWork = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->aiWork.addr));

    // 0x401B31A0/A4
    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    float refVec[4];    // sp+0x00
    float crossVec[4];  // sp+0x10
    float xAxis[4];     // sp+0x20
    float yAxis[4];     // sp+0x30

    if (layout->hasGeometryPointer != 0) {  // 0x401B31AC/B0
        // 0x401B31B4/B8 (the `beq`'s delay slot, so a0 is formed on both paths)
        uint8_t* plane = ::manager::GetCollisionDBPlane(reinterpret_cast<std::uint8_t*>(&layout->geometryPointer));
        store(refVec, load(plane));  // 0x401B31C0 lq / 31C8 sq
    } else {
        if (reinterpret_cast<GexTailWork*>(tailWork)->landed == 0) {  // 0x401B31D0/D4
            return;                                                   // -> 0x401B339C
        }
        store(refVec, load(reinterpret_cast<GexTailWork*>(tailWork)->landNormal));  // 0x401B31DC lq / 31E0 sq
    }

    // ---- 0x401B31E4..0x401B3268: quat -> matrix, then matrix * XUnitVector -> xAxis ----
    {
        vec4f vf8 = load(::XUnitVector);                                              // 0x401B31F4 (reloc: XUnitVector)
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};       // 31F8
        vec4f vf11 = load(reinterpret_cast<GexTailWork*>(tailWork)->attachBaseQuat);  // 0x401B31FC (v1 = s1+112)
        vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};                                        // 0x401B3200 vmr32.w vf14,vf0
        vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};                                        // 0x401B3204
        vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};                                        // 0x401B3208
        vec4f ACC = vopmula(vf11, vf12);                                              // 0x401B320C
        vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};   // 0x401B3210 -- vf11.w KEPT (quat w)
        vec4f vf10 = {ACC.x + vf11.x * vf12.x,  // 0x401B3214
                      ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};  // 0x401B3218
        ACC = vopmula(vf11, vf10);                                               // 0x401B321C
        vf15 = {ACC.x + vf10.x * vf11.w,                                         // 0x401B3220 -- BROADCASTS vf11.w
                ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
        vf16 = {ACC.x - vf10.x * vf11.w,  // 0x401B3224 -- same broadcast
                ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
        ACC = vopmula(vf13, vf12);              // 0x401B3228
        vec4f vf17 = {ACC.x + vf13.x * vf12.x,  // 0x401B322C
                      ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
        ACC = vopmula(vf15, vf12);                                           // 0x401B3230
        vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};                                // 0x401B3234
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};  // 0x401B3238
        vf17 = vmove_yz(vf17, vf14);                                         // 0x401B323C
        vf14 = vmove_y(vf14, vf16);                                          // 0x401B3240
        vf16 = vmove_y(vf16, vf15);                                          // 0x401B3244
        vf15 = vmove_y(vf15, vf17);                                          // 0x401B3248
        vf14 = vmove_z(vf14, vf15);                                          // 0x401B324C
        vf15 = vmove_z(vf15, vf16);                                          // 0x401B3250
        vf16 = vmove_z(vf16, vf17);                                          // 0x401B3254
        ACC = vmulabc_x(vf14, vf8);                                          // 0x401B3258
        ACC = vmaddabc_y(ACC, vf15, vf8);                                    // 0x401B325C
        ACC = vmaddabc_z(ACC, vf16, vf8);                                    // 0x401B3260
        vf10 = vmaddbc_w(ACC, VF00, vf8);                                    // 0x401B3264
        store(xAxis, vf10);                                                  // 0x401B3268 sqc2 vf10,0(a0)
    }

    // ---- 0x401B326C..0x401B32F0: the SAME block again, with YUnitVector -> yAxis ----
    {
        vec4f vf8 = load(::YUnitVector);                                              // 0x401B327C (reloc: YUnitVector)
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};       // 3280
        vec4f vf11 = load(reinterpret_cast<GexTailWork*>(tailWork)->attachBaseQuat);  // 0x401B3284 (v1 = s1+112 again)
        vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};                                        // 0x401B3288
        vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};                                        // 0x401B328C
        vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};                                        // 0x401B3290
        vec4f ACC = vopmula(vf11, vf12);                                              // 0x401B3294
        vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};                                         // 0x401B3298 -- vf11.w KEPT
        vec4f vf10 = {ACC.x + vf11.x * vf12.x,                                        // 0x401B329C
                      ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};  // 0x401B32A0
        ACC = vopmula(vf11, vf10);                                               // 0x401B32A4
        vf15 = {ACC.x + vf10.x * vf11.w,                                         // 0x401B32A8
                ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
        vf16 = {ACC.x - vf10.x * vf11.w,  // 0x401B32AC
                ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
        ACC = vopmula(vf13, vf12);              // 0x401B32B0
        vec4f vf17 = {ACC.x + vf13.x * vf12.x,  // 0x401B32B4
                      ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
        ACC = vopmula(vf15, vf12);                                           // 0x401B32B8
        vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};                                // 0x401B32BC
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};  // 0x401B32C0
        vf17 = vmove_yz(vf17, vf14);                                         // 0x401B32C4
        vf14 = vmove_y(vf14, vf16);                                          // 0x401B32C8
        vf16 = vmove_y(vf16, vf15);                                          // 0x401B32CC
        vf15 = vmove_y(vf15, vf17);                                          // 0x401B32D0
        vf14 = vmove_z(vf14, vf15);                                          // 0x401B32D4
        vf15 = vmove_z(vf15, vf16);                                          // 0x401B32D8
        vf16 = vmove_z(vf16, vf17);                                          // 0x401B32DC
        ACC = vmulabc_x(vf14, vf8);                                          // 0x401B32E0
        ACC = vmaddabc_y(ACC, vf15, vf8);                                    // 0x401B32E4
        ACC = vmaddabc_z(ACC, vf16, vf8);                                    // 0x401B32E8
        vf10 = vmaddbc_w(ACC, VF00, vf8);                                    // 0x401B32EC
        store(yAxis, vf10);                                                  // 0x401B32F0 sqc2 vf10,0(a0)
    }

    // ---- 0x401B32F4..0x401B3310: crossVec = cross(xAxis, refVec), with .w forced to 0 ----
    {
        vec4f vf5 = load(xAxis);                     // 0x401B32FC
        vec4f vf6 = load(refVec);                    // 0x401B3300
        vec4f ACC = vopmula(vf5, vf6);               // 0x401B3304
        vec4f vf7 = vopmsub(ACC, vf6, vf5);          // 0x401B3308 -- .xyz = cross(vf5,vf6)
        vf7 = {vf7.x, vf7.y, vf7.z, vf7.w - vf7.w};  // 0x401B330C vsub.w vf7,vf7,vf7
        store(crossVec, vf7);                        // 0x401B3310
    }

    // ---- 0x401B3314..0x401B3334: normalize crossVec ----
    {
        vec4f vf5 = load(crossVec);           // 0x401B3314
        vec4f vf7 = vmul(vf5, vf5);           // 0x401B3318
        vec4f ACC = vmulabc_x(VF00, vf7);     // 0x401B331C  ACC.w = vf0.w*vf7.x
        ACC = vmaddabc_y(ACC, VF00, vf7);     // 0x401B3320  ACC.w += vf0.w*vf7.y
        vf7 = vmaddbc_z(ACC, VF00, vf7);      // 0x401B3324  vf7.w = |cross|^2
        const float Q = vrsqrt(1.0f, vf7.w);  // 0x401B3328/2C vrsqrt + vwaitq
        vf5 = vmulq(vf5, Q);                  // 0x401B3330
        store(crossVec, vf5);                 // 0x401B3334
    }

    // ---- 0x401B3338..0x401B336C: dot(refVec, yAxis), then the sign test ----
    vec4f vf5 = load(refVec);          // 0x401B333C
    vec4f vf6 = load(yAxis);           // 0x401B3340
    vec4f vf7 = vaddbc_w(VF00, VF00);  // 0x401B3344 -- only .x (= 1) is read
    vf6 = vmul(vf5, vf6);              // 0x401B3348
    vec4f ACC = vaddabc_x(VF00, vf6);  // 0x401B334C
    ACC = vmaddabc_y(ACC, vf7, vf6);   // 0x401B3350
    vf6 = vmaddbc_z(ACC, vf7, vf6);    // 0x401B3354
    const float dot = qmfc2_x(vf6);    // 0x401B3358/5C qmfc2 + mtc1

    // 0x401B3368 `c.olt.s f1,f0` / 0x401B336C `bc1f` -- negate BOTH vectors when dot < 0.
    if (dot < 0.0f) {
        AI_GetNegaVector(crossVec, crossVec);  // 0x401B3364/70/74
        AI_GetNegaVector(refVec, refVec);      // 0x401B337C/80/84
    }

    // 0x401B3388..0x401B3394
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<GexTailWork*>(tailWork)->attachedQuat, crossVec, refVec);
}
}  // namespace gamecore
