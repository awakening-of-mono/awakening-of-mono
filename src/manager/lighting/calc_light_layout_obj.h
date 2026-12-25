#pragma once
#include "../manager_cells_scalar.h"
#include "../../debug/debug_hooks_backend.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel.h"                // kernel::iosIColToFvec (0x4000DA18)
#include "exec_global_light_man.h"              // manager::ExecGlobalLightMan (0x40275C90)
#include "../../link/extern_c_forward_decls.h"  // GetCharacterClass
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdlib>  // getenv (AOM_LIGHT_DIAG)
#include <SDL.h>    // SDL_Log (AOM_LIGHT_DIAG)
#include "../character/character_class_struct.h"
#include "light_col_man_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../particle/particle_effect_struct.h"

namespace manager {
// glSetLightColor (0x402134D0) / glSetLightVector (0x402134B0) — render/gl.h.
inline void glSetLightColor(const void* colorBlock);
inline void glSetLightVector(const void* vectorBlock);
namespace lightlayout {

using namespace vu0;

using ::kernel::ps2mem::ps2ptr;

// Exact port of GetDirColorFromWorkLight (PREVIEW MANAGER 0x40276850)
// UPGRADED: mods -- GetDirColorFromWorkLight is hookable
inline void GetDirColorFromWorkLight(uint8_t* outDir, uint8_t* outColor, ::manager::WorkLightClass* workLight) {
    AOM_MOD_HOOK(GetDirColorFromWorkLight, outDir, outColor, workLight);
    std::memcpy(outDir, workLight->direction, 16);  // lq/sq
    vec4f c = load(workLight->color);
    vec4f cn = vmulbc_x(c, qmtc2(__builtin_bit_cast(float, 0x3b808080u)));  // vmulbc.xyz.x (w lane also scaled)
    cn.w = c.w;                                                             // hw vmulbc.xyz keeps w
    store(outColor, cn);
}

inline int32_t GetNextWorkLightClass(::manager::LightColMan* lightMan) {
    int32_t count = lightMan->workLightCount;  // lw 1328
    int32_t slot = 0;
    if (count < 3) {  // slti v0,v0,3
        slot = static_cast<int32_t>(
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&lightMan->workLightClasses[count])));
        lightMan->workLights[count].addr = static_cast<uint32_t>(slot);  // sw a2, (a1+v0*4+1332)
        lightMan->workLightCount = count + 1;                            // increment count
    }
    return slot;
}

// ---------------------------------------------------------------------------
// Exact port of GetImpactWorstWorkLightClass (PREVIEW MANAGER 0x40276800)
// UPGRADED: mods -- GetImpactWorstWorkLightClass is hookable
//   Among the active class pointers (table at param+0x534, count param+0x530), returns
//   the one with the smallest brightness at +0x38 (the "worst" — to be replaced).
inline int32_t GetImpactWorstWorkLightClass(::manager::LightColMan* lightMan) {
    AOM_MOD_HOOK(GetImpactWorstWorkLightClass, lightMan);
    int32_t count = lightMan->workLightCount;                            // lw 1328 (count)
    int32_t worst = static_cast<int32_t>(lightMan->workLights[0].addr);  // lw 1332 (first ptr)
    if (1 < count) {
        ::kernel::ps2mem::Ptr32<::manager::WorkLightClass>* tbl = &lightMan->workLights[1];  // a0 + 1336
        int32_t remaining = count - 1;
        do {
            int32_t cur = static_cast<int32_t>(tbl->addr);                                          // lw 0(a0)
            float fCur = ps2ptr<::manager::WorkLightClass>(static_cast<uint32_t>(cur))->impact;     // lwc1 56(v1)
            float fBest = ps2ptr<::manager::WorkLightClass>(static_cast<uint32_t>(worst))->impact;  // lwc1 56(a1)
            if (fCur < fBest) {                                                                     // c.olt.s f0,f1
                worst = cur;
            }
            tbl += 1;
            remaining--;
        } while (remaining != 0);
    }
    return worst;
}

// Exact port of populateLightSlot (PREVIEW MANAGER 0x40274130)
// Name invented: not in the binary
// UPGRADED: mods -- populateLightSlot is hookable
inline int32_t populateLightSlot(int32_t s1addr, ::manager::GameLightClass* gameLight,
                                 ::manager::GameLightTestWork* testWork) {
    AOM_MOD_HOOK(populateLightSlot, s1addr, gameLight, testWork);
    if (s1addr == 0)
        return 0;  // daddu v0,zero,zero @0x400C42F8
    ::manager::WorkLightClass* work = ps2ptr<::manager::WorkLightClass>(static_cast<uint32_t>(s1addr));
    work->type = 0;  // sw zero,48(s1)

    int32_t lightFlags = static_cast<int32_t>(gameLight->flags);
    if ((lightFlags & (::manager::kGameLightClipAimed | ::manager::kGameLightAimed)) != 0) {
        work->type = ::manager::kWorkLightDirectional;
    } else if ((lightFlags & ::manager::kGameLightClipDirectional) != 0) {
        work->type = ::manager::kWorkLightDirectional;
    } else {
        int32_t tflag = static_cast<int32_t>(testWork->outsideFlag);
        if (tflag == 0) {
            work->type = ::manager::kWorkLightDirectional;
        } else {
            work->type = ::manager::kWorkLightPoint;
            std::memcpy(work->position, gameLight->position, 16);  // lq/sq 0(s2)->0(s1)
            work->range = gameLight->range;                        // lwc1 40(s2)->60(s1)
        }
    }

    lightFlags = static_cast<int32_t>(gameLight->flags);
    if ((lightFlags & ::manager::kGameLightFrameFlag) != 0) {
        work->type |= ::manager::kWorkLightFrameFlag;
        lightFlags = static_cast<int32_t>(gameLight->flags);
    }

    // sp+16 is left UNWRITTEN by the binary when (flags & 0x1c) == 0; the zero-init here is
    // unobservable because the only reader is gated on flags & 0x4, and 0x4 is inside 0x1c.
    vec4f stackDir{};  // sp+16 (auStack_a0 region)
    if ((lightFlags & ::manager::kGameLightClipMask) != 0) {
        // Quaternion forward-dir extraction from s2->quaternion.
        stackDir = quat_axis_z(load(gameLight->quaternion));
    }

    // delta = *s3 - *s2 ; w=0 ; normalize -> sp.
    vec4f delta = vsub(load(testWork->position), load(gameLight->position));
    delta.w = 0.0f;  // sw zero,12(sp)
    delta =
        vmove_xyz(delta, vmulq(delta, vrsqrt(VF00.w, dot3(delta, delta))));  // vmul.xyz; w-lane dot; vrsqrt; vmulq.xyz

    if ((gameLight->flags & ::manager::kGameLightClipDirectional) != 0) {
        store(work->direction, stackDir);  // lq 16(sp) -> 16(s1)
    } else {
        store(work->direction, delta);  // lq 0(sp)  -> 16(s1)
    }

    work->name = gameLight->name;  // sw 48(s2)->52(s1)

    ::kernel::iosIColToFvec(work->color, gameLight->appliedColor);

    // brightness = light+0x24 * (1.0 - work+0x10 / light+0x28)
    float dist = testWork->distance;      // lwc1 16(s3)
    float range = gameLight->range;       // lwc1 40(s2)
    float bright = gameLight->intensity;  // lwc1 36(s2)
    float factor = 1.0f - (::vu0::ps2_div(dist, range));
    float scale = bright * factor;
    {
        vec4f col = load(work->color);
        col = vmulbc_x(col, qmtc2(scale));  // vmulbc.xyz.x
        col.w = load(work->color).w;
        store(work->color, col);
    }
    work->impact = testWork->impact;  // lwc1 20(s3)->56(s1)

    // optional second scale by work+0x20 if light+0x48 > work+0x1c.
    float outerCos = gameLight->coneOuterCos;  // lwc1 72(s2)
    float testCos = testWork->spotCos;         // lwc1 28(s3)
    if (testCos < outerCos) {                  // c.olt.s f0,f2 / bc1fl
        float s = testWork->coneFactor;        // lwc1 32(s3)
        vec4f col = load(work->color);
        col = vmulbc_x(col, qmtc2(s));
        col.w = load(work->color).w;
        store(work->color, col);
    }
    return 1;  // addiu v0,zero,1
}

// Exact port of SetWorkFromGlobalLight (PREVIEW MANAGER 0x402766B8).
// UPGRADED: mods -- SetWorkFromGlobalLight is hookable
inline void SetWorkFromGlobalLight(::manager::LightColMan* lightMan) {
    AOM_MOD_HOOK(SetWorkFromGlobalLight, lightMan);
    ::manager::GlobalLightSlot* globalSlot = lightMan->light240.slots;
    int32_t slotsLeft = 2;
    do {
        int32_t workLightAddr = GetNextWorkLightClass(lightMan);
        if (workLightAddr != 0) {
            ::manager::WorkLightClass* cls = ps2ptr<::manager::WorkLightClass>(static_cast<uint32_t>(workLightAddr));
            cls->type = ::manager::kWorkLightDistant;
            if ((globalSlot->flags & ::manager::kGlobalLightSlotFrameFlag) != 0) {
                cls->type = ::manager::kWorkLightFrameFlag | ::manager::kWorkLightDistant;
            }
            // quat forward-dir from globalSlot[0] -> cls+0x10
            store(cls->direction, quat_axis_z(load(globalSlot->quaternion)));
            cls->name = 0;
            // color = globalSlot[1] (=+0x10) .xyz * *(globalSlot+0x24) -> cls+0x20
            vec4f c = load(globalSlot->color);
            float cw = c.w;
            c = vmulbc_x(c, qmtc2(globalSlot->intensity));
            c.w = cw;
            store(cls->color, c);
            // brightness = abs(*(globalSlot+0x28)) -> cls+0x38
            float absBrightness = globalSlot->brightnessWeight;
            if (absBrightness < 0.0f)
                absBrightness = -absBrightness;
            cls->impact = absBrightness;
        }
        slotsLeft -= 1;
        globalSlot += 1;
    } while (-1 < slotsLeft);
}

// Exact port of ExecGameLight (RETAIL MANAGER 0x4027C608)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40274318 -- game lights whose byte +0x39 is 0 are skipped
// UPGRADED: mods -- ExecGameLight is hookable
inline void ExecGameLight(::manager::LightColMan* testMan, uint32_t isOutside, ::manager::LightColMan* workMan) {
    AOM_MOD_HOOK(ExecGameLight, testMan, isOutside, workMan);
    ::manager::LightColMan* lightMan = workMan;
    ::manager::GameLightTestWork* testWork = &lightMan->gameLightTest;
    int32_t lightIndex = 0;
    lightMan->gameLightTest.outsideFlag = isOutside;

    if (lightMan->gameLightCount <= 0)
        return;

    const float zero = 0.0f;
    ::kernel::ps2mem::Ptr32<::manager::GameLightClass>* lightCursor = lightMan->gameLights;

    do {
        ::manager::GameLightClass* gameLight = lightCursor->get();
        if (gameLight->available == 0) {  // retail: a game light whose +0x39 flag is clear is skipped
            lightCursor += 1;
            lightIndex += 1;
            continue;
        }

        vec4f d = vsub(load(gameLight->position), load(testMan->position));
        d = vmul(d, d);
        float distSq = d.x + d.y + d.z;  // vaddbc.x.y then vaddbc.x.z
        float distOver = distSq - testMan->radiusSq;
        lightMan->gameLightTest.distance = distOver;
        if (distOver < zero) {
            reinterpret_cast<int32_t&>(lightMan->gameLightTest.distance) = 0;
        }
        distOver = lightMan->gameLightTest.distance;

        if (distOver < gameLight->rangeSq) {
            // copy *testMan -> *testWork and the +0x24/+0x28/+0x2c lanes
            store(testWork->position, load(testMan->position));
            std::memcpy(&lightMan->gameLightTest.position[1], &testMan->position[1], 12);

            uint32_t flags = gameLight->flags;
            if ((flags & ::manager::kGameLightClipMask) == 0) {
                // ----- point light: distance attenuation -----
                lightMan->gameLightTest.distance = ::vu0::ps2_sqrt(std::fabs(distOver));
                float att = gameLight->maxIntensity *
                            (1.0f - ::vu0::ps2_div(::vu0::ps2_sqrt(std::fabs(distOver)), gameLight->range));
                if (att < zero)
                    att = -att;
                lightMan->gameLightTest.impact = att;

                if (lightMan->gameLightTest.outsideFlag == 0) {
                    int32_t slotI = GetImpactWorstWorkLightClass(workMan);
                    ::manager::WorkLightClass* slot = ps2ptr<::manager::WorkLightClass>(static_cast<uint32_t>(slotI));
                    if (slot != nullptr && slot->impact < lightMan->gameLightTest.impact) {
                        populateLightSlot(slotI, gameLight, testWork);
                    }
                } else {
                    ::manager::WorkLightClass* slot = &lightMan->workLightClasses[0];
                    if ((lightMan->workLightClasses[0].type & 4) != 0) {
                        if (lightMan->workLightClasses[0].impact < att) {
                            populateLightSlot(
                                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot))),
                                gameLight, testWork);
                        }
                    } else {
                        populateLightSlot(
                            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot))), gameLight,
                            testWork);
                    }
                }
            } else if (gameLight->clipRangeSq <= distOver) {
                // ----- spot light: cone test -----
                vec4f dir = quat_axis_z(load(gameLight->quaternion));  // spotlight axis
                vec4f delta = vsub(load(testMan->position), load(gameLight->position));
                delta.w = 0.0f;
                vec4f deltaN = vmove_xyz(delta, vmulq(delta, vrsqrt(VF00.w, dot3(delta, delta))));
                // dot(dir, deltaN) -> .x  (vaddbc reductions in MIPS)
                vec4f dm = vmul(dir, deltaN);
                float cosAng = dm.x + dm.y + dm.z;
                lightMan->gameLightTest.spotCos = cosAng;

                if (gameLight->coneInnerCos <= cosAng) {
                    float coneOuter = gameLight->coneOuterCos;
                    if (cosAng < coneOuter) {
                        lightMan->gameLightTest.coneFactor =
                            1.0f - ::vu0::ps2_div((cosAng - coneOuter), (gameLight->coneInnerCos - coneOuter));
                    } else {
                        lightMan->gameLightTest.coneFactor = 1.0f;
                    }
                    float sq = lightMan->gameLightTest.distance;
                    lightMan->gameLightTest.distance = ::vu0::ps2_sqrt(std::fabs(sq));
                    float att = gameLight->maxIntensity *
                                (1.0f - ::vu0::ps2_div(::vu0::ps2_sqrt(std::fabs(sq)), gameLight->range));
                    if (att < zero)
                        att = -att;
                    att = att * lightMan->gameLightTest.coneFactor;
                    lightMan->gameLightTest.impact = att;

                    bool doPopulate;
                    ::manager::WorkLightClass* slot;
                    int32_t slotI;
                    if (lightMan->gameLightTest.outsideFlag == 0) {
                        slotI = GetImpactWorstWorkLightClass(workMan);
                        slot = ps2ptr<::manager::WorkLightClass>(static_cast<uint32_t>(slotI));
                        doPopulate = slot->impact < lightMan->gameLightTest.impact;
                    } else {
                        slot = &lightMan->workLightClasses[0];
                        slotI = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot)));
                        if ((lightMan->workLightClasses[0].type & 4) != 0) {
                            doPopulate = lightMan->workLightClasses[0].impact < att;
                        } else {
                            doPopulate = true;
                        }
                    }
                    if (doPopulate) {
                        populateLightSlot(slotI, gameLight, testWork);
                    }
                }
            }
        }

        lightCursor += 1;
        lightIndex += 1;
    } while (lightIndex < lightMan->gameLightCount);
}

// Exact port of stageLightMatrices (PREVIEW MANAGER 0x40273530), unnamed FUN_40273530
// Name invented: not in the binary
// UPGRADED: mods -- stageLightMatrices is hookable
inline int32_t stageLightMatrices(int32_t workManAddr, int32_t dispAddr, int32_t testManAddr) {
    AOM_MOD_HOOK(stageLightMatrices, workManAddr, dispAddr, testManAddr);
    ::manager::LightColMan* workMan = ps2ptr<::manager::LightColMan>(static_cast<uint32_t>(workManAddr));
    ::manager::GeoDispClass* disp = ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(dispAddr));
    ::manager::LightColMan* testMan = ps2ptr<::manager::LightColMan>(static_cast<uint32_t>(testManAddr));

    uint8_t* dirRows = reinterpret_cast<uint8_t*>(workMan->workLightDirection);  // dir rows
    uint8_t* colorRows = reinterpret_cast<uint8_t*>(workMan->workLightColor);    // color rows

    // ambientRow = *(workMan->light240.ambientColor) * 1/255 (40273578 vmulbc.xyzw.x) ; ambientRow.w = 1.0
    vec4f amb = vmulbc_x(load(workMan->light240.ambientColor), qmtc2(__builtin_bit_cast(float, 0x3b808080u)));
    float ambientRow[4];
    store(ambientRow, amb);
    ambientRow[3] = 1.0f;  // uStack_44 = 0x3f800000

    if (reinterpret_cast<int32_t&>(testMan->outsideFlag) == 0) {
        // ----- lighting enabled: 3 work-light classes -----
        ::kernel::ps2mem::Ptr32<::manager::WorkLightClass>* workLightCursor = workMan->workLights;
        int32_t lightNo = 0;
        int32_t rowOffset = 0;
        do {
            lightNo += 1;
            ::manager::WorkLightClass* workLight = workLightCursor->get();
            workLightCursor += 1;
            GetDirColorFromWorkLight(dirRows + rowOffset, colorRows + rowOffset, workLight);
            rowOffset = lightNo * 0x10;
        } while (lightNo < 3);

        reinterpret_cast<int32_t&>(workMan->workLightDirection[0][3]) = 0;
        reinterpret_cast<int32_t&>(workMan->workLightDirection[1][3]) = 0;
        reinterpret_cast<int32_t&>(workMan->workLightDirection[2][3]) = 0;

        // sp+16 = a copy of the +0x80 row, normalised in place (0x400c36a0..0x400c36cc); the row is untouched
        const vec4f row = load(workMan->workLightDirection[0]);
        vec4f n = vmove_xyz(row, vmulq(row, vrsqrt(VF00.w, dot3(row, row))));
        float mainDir[4];
        store(mainDir, n);
        // clamp .y: if (-0.70710677 < y) y = -0.70710677 (0xbf3504f3)
        if (-0.70710677f < mainDir[1]) {
            uint32_t b = 0xbf3504f3u;
            std::memcpy(&mainDir[1], &b, 4);
        }
        ::kernel::iosMakeNormalLightMatrix(disp->normalLightMatrix, workMan->workLightDirection[0],
                                           workMan->workLightDirection[1], workMan->workLightDirection[2], mainDir);
        ::kernel::iosMakeLightColorMatrix(disp->lightColorMatrix, workMan->workLightColor[0],
                                          workMan->workLightColor[1], workMan->workLightColor[2], ambientRow);
    } else {
        // ----- lighting disabled: find a single global light -----
        ::kernel::ps2mem::Ptr32<::manager::WorkLightClass>* tbl = workMan->workLights;
        int32_t chosenIndex;
        ::manager::WorkLightClass* workLight = tbl[0].get();
        if ((workLight->type & ::manager::kWorkLightPoint) == 0) {
            int32_t probeIndex = 1;
            chosenIndex = -1;
            while (probeIndex < 3) {
                workLight = tbl[probeIndex].get();
                chosenIndex = probeIndex;
                if ((workLight->type & ::manager::kWorkLightPoint) == 0) {
                    probeIndex += 1;
                } else {
                    break;
                }
            }
            if (probeIndex >= 3 && (workLight->type & ::manager::kWorkLightPoint) == 0)
                chosenIndex = -1;
        } else {
            chosenIndex = 0;
        }

        if (chosenIndex == -1) {
            disp->lightFlags &= ~::manager::kGeoDispSinglePointLight;
        } else {
            // copy the chosen light: dir->matrix40 ; color->colorRows (*0x50)
            std::memcpy(disp->normalLightMatrix, workLight->position, 16);
            reinterpret_cast<int32_t&>(disp->normalLightMatrix[3]) = reinterpret_cast<int32_t&>(workLight->range);
            store(workMan->workLightColor[0],
                  vmulbc_x(load(workLight->color), qmtc2(__builtin_bit_cast(float, 0x3b808080u))));
            store(workMan->workLightColor[1], VF00);
            store(workMan->workLightColor[2], VF00);
            ::kernel::iosMakeLightColorMatrix(disp->lightColorMatrix, workMan->workLightColor[0],
                                              workMan->workLightColor[1], workMan->workLightColor[2], ambientRow);
            disp->lightFlags |= ::manager::kGeoDispSinglePointLight;
        }
    }
    return 1;
}

// Exact port of SetGeoDispClassLightColMan (PREVIEW MANAGER 0x40273A90):
// UPGRADED: mods -- SetGeoDispClassLightColMan is hookable
inline int32_t SetGeoDispClassLightColMan(int32_t dispAddr) {
    AOM_MOD_HOOK(SetGeoDispClassLightColMan, dispAddr);
    ::manager::GeoDispClass* dispClass = ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(dispAddr));
    // cell lightColMan = light-col-man work-block pointer.
    int32_t lightManAddr = reinterpret_cast<int32_t&>(::lightColMan());
    ::manager::LightColMan* lightMan = ps2ptr<::manager::LightColMan>(static_cast<uint32_t>(lightManAddr));

    uint32_t outsideFlag = dispClass->lightFlagsByte0 & 1;
    if (dispClass->name != 0) {
        // seed work block from the disp class
        std::memcpy(lightMan->position, dispClass->boundSphere, 16);  // sq vec10 -> work
        reinterpret_cast<int32_t&>(lightMan->initRadiusSq) = 0;       // sw zero,16
        reinterpret_cast<int32_t&>(lightMan->radiusSq) = reinterpret_cast<int32_t&>(lightMan->initRadiusSq);  // 20 = 16
        lightMan->position[3] = 1.0f;                                                                         // w = 1.0
        lightMan->outsideFlag = outsideFlag;  // outside flag
        lightMan->workLightCount = 0;         // sw zero,1328 (slot count)

        int32_t activeLights =
            ExecGlobalLightMan(reinterpret_cast<uint8_t*>(lightMan), reinterpret_cast<uint8_t*>(lightMan));
        SetWorkFromGlobalLight(lightMan);
        ExecGameLight(lightMan, outsideFlag, lightMan);

        stageLightMatrices(lightManAddr, dispAddr, lightManAddr);
        if (AOM_DBG_ON(LightDiag)) {
            int32_t slotCount = lightMan->workLightCount;
            // The layout stageLightMatrices writes: dir0 is the first column of the transposed
            // normal-light matrix, color0 the first colour row, ambient the fourth.
            float d0x = dispClass->normalLightMatrix[0];
            float d0y = dispClass->normalLightMatrix[4];
            float d0z = dispClass->normalLightMatrix[8];
            vec4f c0 = load(dispClass->lightColorMatrix);       // staged color0
            vec4f am = load(&dispClass->lightColorMatrix[12]);  // staged ambient (color-matrix 4th row)
            AOM_DBG_LOG("[calc-light] disp=0x%08x worker: ExecGlobalLightMan active=%d workSlots=%d "
                        "staged dir0=(%.3f,%.3f,%.3f) color0=(%.3f,%.3f,%.3f) amb=(%.3f,%.3f,%.3f)",
                        static_cast<uint32_t>(dispAddr), activeLights, slotCount, d0x, d0y, d0z, c0.x, c0.y, c0.z, am.x,
                        am.y, am.z);
        }
    }
    return 1;
}

inline void _CalcLightLayoutObj(int32_t layoutObj, int32_t resolveLightParent);

// Exact port of CalcLightLayoutObj (RETAIL MANAGER 0x4027B3A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402721F8 -- the body moved to _CalcLightLayoutObj, called with 1
// UPGRADED: mods -- CalcLightLayoutObj is hookable
inline void CalcLightLayoutObj(int32_t layoutObj) {
    AOM_MOD_HOOK(CalcLightLayoutObj, layoutObj);
    _CalcLightLayoutObj(layoutObj, 1);
}

// Exact port of _CalcLightLayoutObj (RETAIL MANAGER 0x4027A608)
// UPGRADED: mods -- _CalcLightLayoutObj is hookable
inline void _CalcLightLayoutObj(int32_t layoutObj, int32_t resolveLightParent) {
    AOM_MOD_HOOK(_CalcLightLayoutObj, layoutObj, resolveLightParent);
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)));  // 4027a638
    ::manager::LayoutClass* ctx = layoutClass;

    const int32_t dispModelAddr = static_cast<int32_t>(ctx->dispBlock.addr);  // 4027a644
    if ((ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(dispModelAddr))->dispFlags &
         ::manager::kDispModelLightCalc) == 0)
        return;  // 4027a648-50

    const int32_t sortObjAddr = static_cast<int32_t>(ctx->sortObj);  // 4027a658
    ::manager::GeoDispClass* const dispObj = ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(sortObjAddr));

    if (resolveLightParent != 0) {    // 4027a65c
        int32_t walkObj = layoutObj;  // 4027a664
        int32_t lightParentObj = 0;   // 4027a668
        ::manager::LayoutClass* const selfLayout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(walkObj)));  // 4027a670
        ::manager::LayoutClass* p5 = selfLayout;
        if (p5->hasGeometryPointer == 0) {  // 4027a67c/80
            p5->lightParent = 0;            // 4027a68c
        } else {
            ::manager::LayoutClass* walkLayout = selfLayout;  // 4027a684
            for (;;) {
                // 4027a6a4/a8 -- the loop test, re-read through the CURRENT layout class.
                if (walkLayout->hasGeometryPointer == 0) {
                    p5->lightParent = lightParentObj;  // 4027a6ac
                    break;
                }
                const int32_t parentObj =
                    ::manager::GetGeometryPointerObject(&walkLayout->geometryPointer);  // 4027a6b0/b4
                const int32_t walkChara =
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(walkObj)))));  // 4027a6bc
                ::manager::CharacterClass* const walkCharaObj =
                    ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(walkChara));
                const int32_t parentChara =
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)))));  // 4027a6c8
                ::manager::CharacterClass* const parentCharaObj =
                    ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(parentChara));
                walkLayout = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));  // 4027a6d4
                if (parentChara == 0 || walkLayout == 0) {                                 // 4027a6dc / 6e4
                    p5->lightParent = lightParentObj;                                      // 4027a70c / 6e8
                    break;
                }
                // 4027a6ec / 6f8 / 704 -- all three are `continue` edges into 4027a690.
                if (walkChara != 0 && parentCharaObj->characterType != ::manager::kCharacterTypeHorse  // 4027a6f4/f8
                    && walkCharaObj->characterType == ::manager::kCharacterTypePlayer) {               // 4027a700/04
                    p5->lightParent = lightParentObj;                                                  // 4027a70c
                    break;
                }
                // 4027a690/94: only the ADVANCE is conditional -- both arms fall into the
                // 4027a6a4 re-read (that is what the beql's delay slot at 4027a698 loads).
                if (static_cast<int32_t>(walkLayout->dispBlock.addr) != 0) {
                    lightParentObj = parentObj;  // 4027a69c
                    walkObj = parentObj;         // 4027a6a0
                }
            }
        }
        if (static_cast<int32_t>(ctx->lightParent) != 0)
            return;  // 4027a710/14
    }

    // 4027a724-4027a75c: the view-matrix transform of the model's bound-sphere centre into disp+0x10.
    {
        const int32_t blockAddr = static_cast<int32_t>(ctx->dispBlock.addr);
        const int32_t nodeMatAddr = static_cast<int32_t>(ctx->nodeMatrices4.addr);  // 4027a72c
        const int32_t boundModel = static_cast<int32_t>(
            ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(blockAddr))->model.addr);  // 4027a724
        const int32_t lightVec =
            static_cast<int32_t>(ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(boundModel))->entry) +
            static_cast<int32_t>(offsetof(::manager::NmoModelHeader, boundSphere));  // 4027a730/34

        vec4f vf8 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(lightVec)));           // 4027a738
        vec4f r0 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeMatAddr)) + 0x00);  // 4027a73c
        vec4f r1 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeMatAddr)) + 0x10);  // 4027a740
        vec4f r2 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeMatAddr)) + 0x20);  // 4027a744
        vec4f r3 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeMatAddr)) + 0x30);  // 4027a748
        vec4f acc = vmulabc_x(r0, vf8);                                               // 4027a74c
        acc = vmaddabc_y(acc, r1, vf8);                                               // 4027a750
        acc = vmaddabc_z(acc, r2, vf8);                                               // 4027a754
        vec4f outRow = vmaddbc_w(acc, r3, VF00);  // 4027a758 -- vf0, so the weight is 1.0
        store(dispObj->boundSphere, outRow);      // 4027a75c
    }

    // 4027a760-4027a788: disp+0x1c = *(matBlk+0x250) * *(*(*(matBlk))+0x20 + 0x2c).
    {
        const int32_t blockAddr = static_cast<int32_t>(ctx->dispBlock.addr);  // 4027a760
        ::manager::DispModelClass* const dispModel =
            ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(blockAddr));
        ::manager::GeoDispClass* disp =
            ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(static_cast<int32_t>(ctx->sortObj)));  // 4027a768
        const int32_t modelObj = static_cast<int32_t>(dispModel->model.addr);                            // 4027a770
        const float modelScale = dispModel->scale;                                                       // 4027a778
        const int32_t boundHeader =
            static_cast<int32_t>(ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(modelObj))->entry);  // 4027a77c
        const float boundRadius =
            ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(boundHeader))->boundSphere[3];  // 4027a780
        disp->boundSphere[3] = modelScale * boundRadius;                                            // 4027a784/88
    }

    // 4027a78c-4027a7b0: disp+0xc0 bit0 = (*(matBlk+0x260) >> 2) & 1.  The binary's `andi
    // v0,v0,0xffff` between the shift and the `andi v0,v0,1` cannot change the result; both
    // masks are reproduced as the single `& 1`.
    {
        const int32_t blockAddr = static_cast<int32_t>(ctx->dispBlock.addr);  // 4027a78c
        ::manager::GeoDispClass* disp =
            ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(static_cast<int32_t>(ctx->sortObj)));  // 4027a790
        const uint64_t v = disp->lightFlags & ~1ull;                                                     // 4027a798/a4
        const uint64_t bit = (ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(blockAddr))->dispFlags >> 2) &
                             1ull;   // 4027a794/9c/a8
        disp->lightFlags = v | bit;  // 4027a7ac/b0
    }

    // 4027a7b4/bc: the jal's delay slot, so it lands BEFORE the worker chain runs, which is
    // exactly what SetGeoDispClassLightColMan tests.
    dispObj->name = static_cast<int32_t>(ctx->name.addr);
    SetGeoDispClassLightColMan(sortObjAddr);  // 4027a7b8

    // 4027a7c0-c8: iosScaleNormalLightMatrix(disp+0x40, disp+0x40, ctx+0x90).
    ::kernel::iosScaleNormalLightMatrix(*reinterpret_cast<::kernel::Mat4*>(dispObj->normalLightMatrix),
                                        *reinterpret_cast<const ::kernel::Mat4*>(dispObj->normalLightMatrix),
                                        &ctx->scale[0]);

    // 4027a7d0-800: *(matBlk+0x260) bit3 = (disp+0xc0 >> 1) & 1.
    {
        const int32_t blockAddr = static_cast<int32_t>(ctx->dispBlock.addr);  // 4027a7d0
        ::manager::DispModelClass* const dispModel =
            ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(blockAddr));
        ::manager::GeoDispClass* disp =
            ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(static_cast<int32_t>(ctx->sortObj)));  // 4027a7d4
        const uint64_t v =
            dispModel->dispFlags & ~static_cast<uint64_t>(::manager::kDispModelSinglePointLight);  // 4027a7dc/e8
        const uint64_t bit = (disp->lightFlags >> 1) & 1ull;                                       // 4027a7e4/ec/f4
        dispModel->dispFlags = v | (bit << 3);                                                     // 4027a7f8-800
    }

    // 4027a804-824: the matBlock's light-colour-matrix block is re-read before EACH call, as the
    // binary does.  COLOUR <- disp+0x80 (a1 from 4027a7e0), VECTOR <- disp+0x40 (a1 from
    // 4027a818) -- see the banner: the two sources differ.
    {
        ::manager::DispModelPacket* const lcm = ctx->dispBlock->currentPacket.get();  // 4027a804/08
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(lcm->lightColor),
                                *reinterpret_cast<const ::kernel::Mat4*>(dispObj->lightColorMatrix));  // 4027a80c/10
    }
    {
        ::manager::DispModelPacket* const lcm = ctx->dispBlock->currentPacket.get();  // 4027a814/1c
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(lcm->lightVector),
                                *reinterpret_cast<const ::kernel::Mat4*>(dispObj->normalLightMatrix));  // 4027a820/24
    }
    {
        const ::manager::DispModelPacket* const lcm = ctx->dispBlock->currentPacket.get();  // 4027a828/2c
        ::manager::glSetLightColor(lcm->lightColor);                                        // 4027a830/34
    }
    {
        const ::manager::DispModelPacket* const lcm = ctx->dispBlock->currentPacket.get();  // 4027a838/3c
        ::manager::glSetLightVector(lcm->lightVector);                                      // 4027a840/44
    }
}

}  // namespace lightlayout
}  // namespace manager
