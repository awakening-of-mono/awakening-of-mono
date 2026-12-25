#pragma once
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../manager_cells_scalar.h"
#include "fog_col_man_struct.h"
#include "fog_effect_struct.h"

namespace manager {

// Exact port of foginterp (RETAIL MANAGER 0x4020E208)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D7F0 -- calls iosSetClearColor (retail's iosSetBGColor slot)
// UPGRADED: mods -- foginterp is hookable
inline void foginterp() {
    AOM_MOD_HOOK(foginterp);
    ::manager::FogCellParams* const tgt = fogTargetParams();
    ::manager::FogCellParams* const cur = fogCurrentParams();
    int32_t* const timerCell = &fogInterpTimer();
    float* const mulCell = &fogColorMulRatio();

    const int32_t timer = *timerCell;
    if (timer == 0) {
        // snap current to target.
        cur->colorB = tgt->colorB;
        cur->mode = 1;
        cur->nearDist = tgt->nearDist;
        cur->farDist = tgt->farDist;
        cur->nearRate = tgt->nearRate;
        cur->farRate = tgt->farRate;
        cur->offset = tgt->offset;
        cur->colorR = tgt->colorR;
        cur->colorG = tgt->colorG;
    } else {
        // one frame of a linear approach to the target.
        const float t = ::vu0::ps2_div(1.0f, static_cast<float>(timer));
        *timerCell = timer - 1;

        // The four INTEGER fields.  The difference is an integer `subu`; only the result is
        // converted, so a wrapped difference wraps before it ever reaches the FPU.
        auto stepInt = [t](int32_t& c, int32_t target) {
            const int32_t d = target - c;                                                 // subu
            c = static_cast<int32_t>(static_cast<float>(c) + static_cast<float>(d) * t);  // cvt.s.w/mul/add/cvt.w.s
        };
        stepInt(cur->offset, tgt->offset);
        stepInt(cur->colorR, tgt->colorR);
        stepInt(cur->colorG, tgt->colorG);
        stepInt(cur->colorB, tgt->colorB);
        // The four FLOAT fields.
        auto stepFloat = [t](float& c, float target) { c = c + (target - c) * t; };
        stepFloat(cur->nearDist, tgt->nearDist);
        stepFloat(cur->farDist, tgt->farDist);
        stepFloat(cur->nearRate, tgt->nearRate);
        stepFloat(cur->farRate, tgt->farRate);
        // cur+0x00 (mode) and cur+0x14 (rate) are untouched on this path.
    }

    const float mul = *mulCell;
    const int32_t fogRed = static_cast<int32_t>(static_cast<float>(cur->colorR) * mul);    // R
    const int32_t fogGreen = static_cast<int32_t>(static_cast<float>(cur->colorG) * mul);  // G
    const int32_t fogBlue = static_cast<int32_t>(static_cast<float>(cur->colorB) * mul);   // B

    const int32_t fogOffset = cur->offset;
    if (cur->mode != 0) {
        graphSetFogParam(fogRed, fogGreen, fogBlue, fogOffset, 0.0f, 510.0f);
    } else {
        const float nearDist = cur->nearDist;  // f1
        const float farDist = cur->farDist;    // f12
        const float nearRate = cur->nearRate;  // f2
        const float farRate = cur->farRate;    // f0
        const float rate = cur->rate;          // f6
        const float sum = farDist + nearDist;
        const float diff = farDist - nearDist;
        float fogParamB = (farRate - nearRate) * sum;                   // da5c/da70
        float fogParamA = (farDist * nearDist) * (nearRate - farRate);  // da68/da64/da74
        fogParamB = ::vu0::ps2_div(fogParamB, diff);
        fogParamA = ::vu0::ps2_div(fogParamA, diff);
        fogParamB = fogParamB + (farRate + nearRate);  // da6c/da90
        fogParamB = fogParamB * rate;
        graphSetFogParam(fogRed, fogGreen, fogBlue, fogOffset, fogParamA, fogParamB);
    }

    int32_t br = fogRed, bg = fogGreen, bb = fogBlue;
    if (::bgColorLock() != 0) {
        br = static_cast<int32_t>(::bgColorR());
        bg = static_cast<int32_t>(::bgColorG());
        bb = static_cast<int32_t>(::bgColorB());
    }
    ::kernel::iosSetClearColor(br, bg, bb);

    *mulCell = 1.0f;
}

uint32_t getFogColorB();

uint32_t getFogColorG();

uint32_t getFogColorR();

int32_t getFogOffset();

inline uint32_t getFogColorR();
inline uint32_t getFogColorG();
inline uint32_t getFogColorB();
inline int32_t getFogOffset();
inline int32_t getFogNearDist();
inline int32_t getFogFarDist();
inline int32_t getFogNearRate();
inline int32_t getFogFarRate();
// Exact port of initFogEffect (PREVIEW MANAGER 0x4020D5E0):
// UPGRADED: mods -- initFogEffect is hookable
inline void initFogEffect(const ::kernel::SheetHeader* segment) {
    AOM_MOD_HOOK(initFogEffect, segment);
    constexpr float SENTINEL_FLOAT = -1.0f;  // 0xbf800000
    constexpr int32_t SENTINEL_INT = -1;

    const ::manager::FogEffect* const fog = ::kernel::ps2mem::ps2ptr<::manager::FogEffect>(segment->dataAdrs);

    if (fog->enable == 0) {
        return;
    }

    if (fog->nearDist != SENTINEL_FLOAT) {
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogNearDist())) = fog->nearDist;
    }

    if (fog->farDist != SENTINEL_FLOAT) {
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogFarDist())) = fog->farDist;
    }

    if (fog->nearRate != SENTINEL_FLOAT) {
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogNearRate())) = fog->nearRate;
    }

    if (fog->farRate != SENTINEL_FLOAT) {
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogFarRate())) = fog->farRate;
    }

    if (fog->colorR != SENTINEL_INT) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorR())) =
            static_cast<uint32_t>(fog->colorR);
    }

    if (fog->colorG != SENTINEL_INT) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorG())) =
            static_cast<uint32_t>(fog->colorG);
    }

    if (fog->colorB != SENTINEL_INT) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorB())) =
            static_cast<uint32_t>(fog->colorB);
    }

    if (fog->offset != SENTINEL_INT) {
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogOffset())) = fog->offset;
    }

    // Finalize fog state (tail call in original)
    ::changeFogParam();
}

constexpr int32_t kFogColMan = static_cast<int32_t>(cell::manager::fogColMan);

constexpr int32_t kFogGroupPool_98 = static_cast<int32_t>(cell::manager::fogColGroupPool);
constexpr int32_t kFogGroupActive_A0 = static_cast<int32_t>(cell::manager::fogColGroupActive);

inline void fsEffectSetParam(int32_t newParam);

int32_t getFogOffset();
uint32_t getFogColorR();
uint32_t getFogColorG();
uint32_t getFogColorB();

inline int32_t getFogOffset();
inline uint32_t getFogColorR();
inline uint32_t getFogColorG();
inline uint32_t getFogColorB();
inline int32_t getFogNearDist();
inline int32_t getFogFarDist();
inline int32_t getFogNearRate();
inline int32_t getFogFarRate();
// Exact port of blendFogLayers (RETAIL MANAGER 0x402712D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269EA0 -- the fs effect record is 0x60 bytes
// UPGRADED: mods -- blendFogLayers is hookable
inline void blendFogLayers(int32_t fogRecordBase, int32_t count,
                           const float* camPos /*camPos -- a2, never read; see the banner*/, const float* camDir) {
    AOM_MOD_HOOK(blendFogLayers, fogRecordBase, count, camPos, camDir);
    using namespace vu0;

    // 0x400BA2EC..0x400BA360 -- declared exactly as ExecFogColMan below declares them.

    ::manager::FogColMan* const rec =
        ::kernel::ps2mem::ps2ptr<::manager::FogColMan>(static_cast<uint32_t>(fogRecordBase));

    // The EE frame slots this function uses: [0,0x90) is the accumulator record (memset below),
    // [0x90,0xA0) the directional colour triple, [0xA0,0xB0) the rotated axis quad.  Both of the
    // latter are written before any read on every path.
    alignas(16)::manager::FogColClass fogColClass;
    alignas(16) float layerColor[4];
    alignas(16) float worldAxis[4];
    std::memset(&fogColClass, 0, 0x90);  // 400B9EC8 memset(sp,0,0x90)

    float& accNearDist = fogColClass.nearDist;
    float& accFarDist = fogColClass.farDist;
    float& accOffset = fogColClass.offset;
    float& accNearRate = fogColClass.nearRate;
    float& accFarRate = fogColClass.farRate;
    float& acc6c = fogColClass.unused_fogParam10;  // accumulated, never published

    // ---- 400B9ED0..400B9F70: normalise the layer weights so they sum to 1. ----
    float sum = 0.0f;  // 400B9ED0 mtc1 zero,f3
    int32_t used = 0;  // 400B9ED8 (blez delay slot)
    if (count > 0) {   // 400B9ED4 blez s0
        ::manager::FogColClass* lp = ::kernel::ps2mem::ps2ptr<::manager::FogColClass>(
            static_cast<uint32_t>(rec->activeClasses[0]));  // 400B9EDC lw a1,164(s1)
        float w = lp->rate;                                 // 400B9EE8
        sum = w + sum;                                      // 400B9EEC
        lp->blendWeight = w;                                // 400B9EF8 (delay, always runs)
        if (1.0f <= sum) {                                  // 400B9EF0/F4
            used = 1;                                       // 400B9F00
        } else {
            for (;;) {
                ++used;  // 400B9F08
                if (!(used < count))
                    break;  // 400B9F10/14
                lp = ::kernel::ps2mem::ps2ptr<::manager::FogColClass>(
                    static_cast<uint32_t>(rec->activeClasses[used]));  // 400B9F0C/18/24
                w = lp->rate * (1.0f - sum);                           // 400B9F28/2C/30
                sum = sum + w;                                         // 400B9F34
                lp->blendWeight = w;                                   // 400B9F40 (delay)
                if (1.0f <= sum) {
                    ++used;
                    break;
                }  // 400B9F38/3C/44
            }
        }
    }
    int32_t layerCount = used;                     // 400B9F58 (bc1f delay slot)
    if (sum < 1.0f) {                              // 400B9F50/54
        rec->activeClasses[used] = fogRecordBase;  // 400B9F6C
        rec->stageFog.blendWeight = 1.0f - sum;    // 400B9F5C/70
        layerCount = used + 1;                     // 400B9F68
    }

    // ---- 400B9F74..400BA2E8: blend every layer into the accumulator record. ----
    if (layerCount > 0) {                // 400B9F74 blez s0
        const float half = 0.5f;         // 400B9F7C/80 -> f8
        const float one = 1.0f;          // 400B9F8C mov.s f9,f0
        int32_t remaining = layerCount;  // 400B9F90
        int32_t slot = 0;                // 400B9FA0 t2 = 160, the activeClasses index here
        do {
            const ::manager::FogColClass* const layer = ::kernel::ps2mem::ps2ptr<::manager::FogColClass>(
                static_cast<uint32_t>(rec->activeClasses[slot]));  // 400B9FA8/B0 (a3 = s1+4)
            const float w = layer->blendWeight;                    // 400B9FBC

            // Non-accumulating carry-overs: the LAST layer wins.
            fogColClass.name = layer->name;                    // 400B9FB8/C0
            fogColClass.fogMode = layer->fogMode;              // 400B9FC8/D0
            fogColClass.fsEffectIndex = layer->fsEffectIndex;  // 400B9FD8/E0

            accNearDist += layer->nearDist * w;     // 400B9FE4..FF0
            accFarDist += layer->farDist * w;       // 400B9FF4..400BA000
            accNearRate += layer->nearRate * w;     // 400BA004..010
            accFarRate += layer->farRate * w;       // 400BA014..020
            acc6c += layer->unused_fogParam10 * w;  // 400BA024..030
            accOffset += layer->offset * w;         // 400BA034..040

            float ambientWeight;                                                     // f3
            if ((layer->flags & (kFogColSplitAmbient | kFogColDirectional)) != 0) {  // 400BA044/48/4C
                static const float fogAxisSelect[4] = {0.0f, 0.0f, 1.0f, 1.0f};
                std::memcpy(worldAxis, fogAxisSelect, 16);
                const vec4f vf8 = load(worldAxis);  // 400BA064

                vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};  // 400BA068 vaddbc.xyz.w
                vec4f vf11 = load(layer->quaternion);                                    // 400BA06C lqc2 vf11,0(a0)
                vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};                          // 400BA070 vmr32.w
                vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};                          // 400BA074
                vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};                          // 400BA078

                vec4f ACC = vopmula(vf11, vf12);   // 400BA07C
                vf11.x = ACC.x + VF00.x * VF00.x;  // 400BA080 vmadd.xyz vf11,vf0,vf0
                vf11.y = ACC.y + VF00.y * VF00.y;
                vf11.z = ACC.z + VF00.z * VF00.z;  //   -> (q.y, q.z, q.x, q.w)

                vec4f vf10;                        // 400BA084 vmadd.xyz vf10,vf11,vf12
                vf10.x = ACC.x + vf11.x * vf12.x;  //   ACC still holds the
                vf10.y = ACC.y + vf11.y * vf12.y;  //   400BA07C product
                vf10.z = ACC.z + vf11.z * vf12.z;
                vf10.w = 0.0f;

                const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};  // 400BA088 vmul.xyz

                ACC = vopmula(vf11, vf10);         // 400BA08C
                vf15.x = ACC.x + vf10.x * vf11.w;  // 400BA090 vmaddbc.xyz.w
                vf15.y = ACC.y + vf10.y * vf11.w;
                vf15.z = ACC.z + vf10.z * vf11.w;
                vf16.x = ACC.x - vf10.x * vf11.w;  // 400BA094 vmsubbc.xyz.w
                vf16.y = ACC.y - vf10.y * vf11.w;
                vf16.z = ACC.z - vf10.z * vf11.w;

                ACC = vopmula(vf13, vf12);  // 400BA098
                vec4f vf17;                 // 400BA09C vmadd.xyz vf17
                vf17.x = ACC.x + vf13.x * vf12.x;
                vf17.y = ACC.y + vf13.y * vf12.y;
                vf17.z = ACC.z + vf13.z * vf12.z;
                vf17.w = 0.0f;

                ACC = vopmula(vf15, vf12);         // 400BA0A0
                vf15.x = ACC.x + VF00.x * VF00.x;  // 400BA0A4 vmadd.xyz vf15,vf0,vf0
                vf15.y = ACC.y + VF00.y * VF00.y;
                vf15.z = ACC.z + VF00.z * VF00.z;

                vf14.x = vf12.x - vf17.x;  // 400BA0A8 vsub.xyz
                vf14.y = vf12.y - vf17.y;
                vf14.z = vf12.z - vf17.z;

                vf17 = vmove_yz(vf17, vf14);  // 400BA0AC
                vf14 = vmove_y(vf14, vf16);   // 400BA0B0
                vf16 = vmove_y(vf16, vf15);   // 400BA0B4
                vf15 = vmove_y(vf15, vf17);   // 400BA0B8
                vf14 = vmove_z(vf14, vf15);   // 400BA0BC
                vf15 = vmove_z(vf15, vf16);   // 400BA0C0
                vf16 = vmove_z(vf16, vf17);   // 400BA0C4
                // rows: vf14 = (1-2(y2+z2), 2xy-2zw, 2zx+2yw, 0)
                //       vf15 = (2xy+2zw, 1-2(x2+z2), 2yz-2xw, 0)
                //       vf16 = (2zx-2yw, 2yz+2xw, 1-2(x2+y2), 0)

                // 400BA0C8..400BA0D8: matrix * kAxisSelect, i.e. row0*0 + row1*0 + row2*1 plus
                // vf0*1 -- the volume's local +Z axis in world space, w forced to 1.
                ACC = vmulabc_x(vf14, vf8);        // 400BA0C8
                ACC = vmaddabc_y(ACC, vf15, vf8);  // 400BA0CC
                ACC = vmaddabc_z(ACC, vf16, vf8);  // 400BA0D0
                vf10 = vmaddbc_w(ACC, VF00, vf8);  // 400BA0D4
                store(worldAxis, vf10);            // 400BA0D8 sqc2 vf10,0(t0)

                // 400BA0DC..400BA0F8: dot3(camDir, that axis), accumulated into lane x only.
                const vec4f vf5 = load(camDir);                              // 400BA0DC lqc2 vf5,0(s2)
                vec4f vf6 = load(worldAxis);                                 // 400BA0E0
                const vec4f vf7 = {VF00.x + VF00.w, 0.0f, 0.0f, 0.0f};       // 400BA0E4 vaddbc.x.w -> 1
                vf6 = {vf5.x * vf6.x, vf5.y * vf6.y, vf5.z * vf6.z, vf6.w};  // 400BA0E8 vmul.xyz
                float acc_x = VF00.x + vf6.x;                                // 400BA0EC vaddabc.x.x
                acc_x = acc_x + vf7.x * vf6.y;                               // 400BA0F0 vmaddabc.x.y
                const float dot = acc_x + vf7.x * vf6.z;                     // 400BA0F4 vmaddbc.x.z

                float dirMul;                              // f2
                if (dot < 0.0f) {                          // 400BA104/08
                    const float a = -dot;                  // 400BA114
                    ambientWeight = w * (one - a) * half;  // 400BA118/20/28
                    dirMul = w * a * half + half;          // 400BA11C/24/30
                } else {
                    dirMul = w * (one - dot) * half;        // 400BA138/40/48
                    ambientWeight = w * dot * half + half;  // 400BA13C/44/4C
                }
                layerColor[0] = static_cast<float>(layer->dirColorR) * dirMul;  // 400BA150..160
                layerColor[1] = static_cast<float>(layer->dirColorG) * dirMul;  // 400BA164..174
                layerColor[2] = static_cast<float>(layer->dirColorB) * dirMul;  // 400BA178..18C
            } else {
                ambientWeight = w;               // 400BA190 mov.s f3,f7
                std::memset(layerColor, 0, 16);  // 400BA194 sq zero,0(t3)
            }

            // 400BA198..400BA244: accumulate the ambient colour, clamped at 255.
            const float kMax = 255.0f;  // 0x437F0000
            for (int32_t c = 0; c < 3; ++c) {
                float& dst = layerColor[c];
                float v = dst + (static_cast<float>((&layer->colorR)[c]) * ambientWeight +
                                 static_cast<float>((&fogColClass.colorR)[c]));
                dst = v;
                if (kMax < v) {
                    dst = kMax;
                }
            }

            // 400BA248..400BA2E0: float -> byte, with the PS2 `cvt.w.s` >= 2^31 wrap the
            // compiler emits for an UNSIGNED conversion.  The clamp above keeps every value in
            // [0,255], so the wrap arm is unreachable in practice; it is kept for fidelity.
            const float kTwo31 = 2147483648.0f;  // 0x4F000000
            for (int32_t c = 0; c < 3; ++c) {
                const float v = layerColor[c];
                int32_t iv = static_cast<int32_t>(v);
                if (kTwo31 <= v) {
                    iv = static_cast<int32_t>(v - kTwo31) | static_cast<int32_t>(0x80000000u);
                }
                (&fogColClass.colorR)[c] = static_cast<uint8_t>(iv);
            }

            slot += 1;  // 400BA2E8
        } while (--remaining != 0);  // 400BA2CC/E4
    }

    // ---- 400BA2EC..400BA360: publish the blended set through the address getters. ----
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogNearDist())) = accNearDist;  // 400BA2EC/F4/FC
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogFarDist())) = accFarDist;    // 400BA2F8/300/308
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogNearRate())) = accNearRate;  // 400BA304/30C/314
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(getFogFarRate())) = accFarRate;    // 400BA310/318/320
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogOffset())) = static_cast<int32_t>(accOffset);
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorR())) =
        fogColClass.colorR;  // 400BA330/338/340
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorG())) =
        fogColClass.colorG;  // 400BA33C/344/34C
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorB())) =
        fogColClass.colorB;  // 400BA348/354/360

    extern int32_t DldSysUndefSymbol;
    const int32_t fsEffectDefaultAddr = static_cast<int32_t>(
        ::kernel::xff_import::resolveImport("SH_FsEffectDEFAULT"));  // 400BA35C addiu (import addr)
    int32_t resolvedDefault = 0;                                     // 400BA2F0 s0 = 0
    if ((DldSysUndefSymbol ^ fsEffectDefaultAddr) != 0) {            // 400BA364/6C
        resolvedDefault = fsEffectDefaultAddr;                       // 400BA378 movn
    }
    if ((fogColClass.fogMode & 2) != 0) {  // 400BA368/70/74
        *getFogUnderWater() = 1;           // 400BA37C/84/88
    }
    if (resolvedDefault != 0) {  // 400BA38C beql
        const int32_t table =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(resolvedDefault))
                                     ->dataAdrs);             // 400BA394 lw a1,16(s0)
        if (table != 0) {                                     // 400BA398
            const int32_t index = fogColClass.fsEffectIndex;  // 400BA39C
            if (index != -1) {                                // 400BA3A0/A4
                // retail 0x402717E4..EC: (i*3) << 5 = i * 0x60, the retail record size.
                fsEffectSetParam(table + index * 96);
            }
        }
    }
}

inline int32_t getFogOffset();
inline uint32_t getFogColorR();
inline uint32_t getFogColorG();
inline uint32_t getFogColorB();
inline uint8_t* get_camera_position(uint8_t* cameraObj);
inline uint8_t* get_camera_direction(uint8_t* cameraObj);
inline float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                                 const float* innerRadii, const float* outerRadii);
inline float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii);

}  // namespace manager
