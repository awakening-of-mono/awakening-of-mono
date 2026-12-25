#pragma once
#include "../gamecore_cells_scalar.h"
#include "../boot/gc_global_var_struct.h"
#include "fade_cells.h"
#include "fade_param_struct.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);
}

namespace manager {
void setFadeColor(std::int32_t mode);
}

namespace gamecore {

void initFadeParam(FadeParam& fp, float initialValue);
void setFadeParam(FadeParam& fp, float target, float duration, int32_t layer);
void calcFadeParam(FadeParam& fp);
bool checkFadeParam(const FadeParam& fp);

void scrRun();

// The RETAIL-only bodies in this file (fadeCheck, setFadeValue, fadeBlackOut, scrSetFadeMax,
// scrFadeBlackIn, scrFadeWhiteIn, setLayerFade) use retail .data 0x4022C8F0..0x4022CA08, which is
// preview .bss; none may be called from the preview run.
// Exact port of fadeCheck (RETAIL GAMECORE 0x40113ED0)
// returns the fade STATE word 0x4022CA04 (`lui v1,0x4023 / jr ra / lw v0,-13820(v1)`, the delay slot).
// UPGRADED: mods -- fadeCheck is hookable
inline int32_t fadeCheck() {
    AOM_MOD_HOOK(fadeCheck);
    return static_cast<int32_t>(fadeState());  // 40113ed8
}

// Exact port of fadeChkStat (PREVIEW GAMECORE 0x40112108)
// UPGRADED: mods -- fadeChkStat is hookable
inline bool fadeChkStat(uint32_t bits) {
    AOM_MOD_HOOK(fadeChkStat, bits);
    return (fadeStatBits() & bits) != 0;
}

// Exact port of fadeWait (PREVIEW GAMECORE 0x40112120)
// UPGRADED: mods -- fadeWait is hookable
inline void fadeWait() {
    AOM_MOD_HOOK(fadeWait);
    while (fadeState() != 0) {  // 4011212c / 40112140
        ::gamecore::scrRun();   // 40112138
    }
}

// Exact port of setFadeValue (RETAIL GAMECORE 0x4010C488)
// UPGRADED: mods -- setFadeValue is hookable
inline void setFadeValue(float value) {
    AOM_MOD_HOOK(setFadeValue, value);
    screenFadeValue() = value;  // 4010c490
}

void PauseGame(int param);  // 0x4010BEE8, reloc-named at 0x401145D4

// Exact port of fadeWhiteOut (RETAIL GAMECORE 0x40114108)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401122C8 -- a zero duration sets the fade value to the max (0x4022C9FC)
// UPGRADED: mods -- fadeWhiteOut is hookable
// UNRECOVERABLE: the ORDER of the float and the two ints in the C++ signature (EABI draws GPR
// and FP arguments from independent pools). CHOICE: `(float duration, int wait, int
// releaseGame)`; tie-breaker: the byte-identical sibling fadeOut, spelled that way.
inline void fadeWhiteOut(float duration, int wait, int releaseGame) {
    AOM_MOD_HOOK(fadeWhiteOut, duration, wait, releaseGame);
    const float f20 = duration;
    ::manager::setFadeColor(1);
    if (f20 == 0.0f) {
        setFadeValue(fadeMaxValue());
        return;
    }
    fadeStatBits() = kFadeStatStarted;
    fadeDuration() = f20;
    fadeState() = 100u;  // jal delay slot
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEOUT");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);
    }
    if (wait != 0) {
        while (fadeState() != 0) {
            ::gamecore::scrRun();
        }
        if (releaseGame != 0)
            PauseGame(1);
    }
}

// Exact port of _fadeOut (RETAIL GAMECORE 0x40114420)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401123A0 -- a zero duration sets the fade value to the max (0x4022C9FC)
// fadeWhiteOut without the setFadeColor call. The releaseGame test is reached only through the
// wait path, so it is nested inside it.
// UPGRADED: mods -- _fadeOut is hookable
// UNRECOVERABLE: the ORDER of the float and the two ints (EABI draws GPR and FP arguments from
// independent pools). CHOICE: `(float duration, int wait, int releaseGame)`; tie-breaker: the
// sibling fadeWhiteOut. Recovered, not a choice: exactly three arguments.
inline void _fadeOut(float duration, int wait, int releaseGame) {
    AOM_MOD_HOOK(_fadeOut, duration, wait, releaseGame);
    if (duration == 0.0f) {
        setFadeValue(fadeMaxValue());
        return;
    }
    fadeStatBits() = kFadeStatStarted;
    fadeDuration() = duration;
    fadeState() = 100u;  // jal delay slot
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEOUT");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);
    }
    if (wait != 0) {
        while (fadeState() != 0) {
            ::gamecore::scrRun();
        }
        if (releaseGame != 0)
            PauseGame(1);
    }
}

// Exact port of scrFadeIn (RETAIL GAMECORE 0x40114600)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40112458 -- a zero duration sets the fade value to 0 at once
// UPGRADED: mods -- scrFadeIn is hookable
inline void scrFadeIn(float duration) {
    AOM_MOD_HOOK(scrFadeIn, duration);
    if (duration == 0.0f) {
        setFadeValue(0.0f);
        return;
    }
    fadeStatBits() = kFadeStatInStart;
    fadeState() = 200u;
    fadeDuration() = duration;  // jal delay slot
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEIN");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);
    }
}

// Exact port of scrFadeBlackOut (RETAIL GAMECORE 0x40114330)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40112498 -- a zero duration sets the fade value to the max (0x4022C9FC)
// UPGRADED: mods -- scrFadeBlackOut is hookable
inline void scrFadeBlackOut(float duration) {
    AOM_MOD_HOOK(scrFadeBlackOut, duration);
    const float f20 = duration;
    ::manager::setFadeColor(0);
    if (f20 == 0.0f) {
        setFadeValue(fadeMaxValue());
        return;
    }
    fadeStatBits() = kFadeStatStarted;
    fadeDuration() = f20;
    fadeState() = 100u;  // jal delay slot
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEOUT");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);
    }
}

// Exact port of scrFadeWhiteOut (RETAIL GAMECORE 0x401143A8)
// UPGRADED: mods -- scrFadeWhiteOut is hookable
inline void scrFadeWhiteOut(float duration) {
    AOM_MOD_HOOK(scrFadeWhiteOut, duration);
    const float f20 = duration;
    ::manager::setFadeColor(1);
    if (f20 == 0.0f) {
        setFadeValue(fadeMaxValue());
        return;
    }
    fadeStatBits() = kFadeStatStarted;
    fadeDuration() = f20;
    fadeState() = 100u;  // jal delay slot
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEOUT");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);
    }
}

// Forward declarations for rendering functions
extern "C" {
void iosDlPushLayer(int mode);
void texTransRequest(int texId, int p2, int p3);
int32_t iosDlPopLayer();
}

// Global game time
extern float& gcGameTime;

// Forward declarations for script object creation
// gcCreateScriptObj/_gcCreateChildScriptObj: plain extern (C++ linkage)
extern int gcCreateScriptObj(void* func, void* context, int size, int flags1, int flags2, int priority, void* param);
extern int _gcCreateChildScriptObj(void* func, void* context, int size, int flags1, int flags2, int priority,
                                   void* param, int parentId);

extern "C" int32_t sheetFsLanguageCode;
extern int32_t DldSysUndefSymbol;

// Exact port of fadeBlackOut (RETAIL GAMECORE 0x401144F8)
// UPGRADED: mods -- fadeBlackOut is hookable
inline void fadeBlackOut(bool waitFlag, bool continueFlag, float duration) {
    AOM_MOD_HOOK(fadeBlackOut, waitFlag, continueFlag, duration);
    ::manager::setFadeColor(0);

    if (duration == 0.0f) {
        setFadeValue(fadeMaxValue());
        return;
    }

    fadeStatBits() = kFadeStatStarted;
    fadeDuration() = duration;
    fadeState() = 100;

    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEOUT");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);  // 40114584
    }

    if (!waitFlag) {
        return;  // 4011458c beql -> 401145e0 epilogue, skips the continueFlag arm too
    }

    while (fadeState() != 0) {
        ::gamecore::scrRun();  // 401145a0
    }

    if (continueFlag) {
        PauseGame(1);  // TAIL call at 0x401145D4, a0 = 1
    }
}

// Exact port of scrSetFadeColorBlack (RETAIL GAMECORE 0x40114210)
// UPGRADED: mods -- scrSetFadeColorBlack is hookable
inline void scrSetFadeColorBlack() {
    AOM_MOD_HOOK(scrSetFadeColorBlack);
    ::manager::setFadeColor(0);  // 40114220 tail call, a0 = 0
}

// Exact port of scrSetFadeColorWhite (RETAIL GAMECORE 0x40114228)
// tail-calls setFadeColor(1).  RETAIL-ONLY.
// UPGRADED: mods -- scrSetFadeColorWhite is hookable
inline void scrSetFadeColorWhite() {
    AOM_MOD_HOOK(scrSetFadeColorWhite);
    ::manager::setFadeColor(1);  // 40114238 tail call, a0 = 1
}

// Exact port of scrSetFadeMax (RETAIL GAMECORE 0x40114240)
// stores the float argument to the fade MAX value cell 0x4022C9FC. RETAIL-ONLY (no preview counterpart).
// UPGRADED: mods -- scrSetFadeMax is hookable
// Its reader is fadeBlackOut's duration==0 arm above; writer and reader share one host storage.
inline void scrSetFadeMax(float maxValue) {
    AOM_MOD_HOOK(scrSetFadeMax, maxValue);
    fadeMaxValue() = maxValue;  // 40114248
}

// Exact port of scrFadeBlackIn (RETAIL GAMECORE 0x40114250)
// UPGRADED: mods -- scrFadeBlackIn is hookable
inline void scrFadeBlackIn(float duration) {
    AOM_MOD_HOOK(scrFadeBlackIn, duration);
    ::manager::setFadeColor(0);  // 40114260, a0 = 0 -> black

    if (duration == 0.0f) {
        setFadeValue(0.0f);
        return;
    }

    fadeStatBits() = kFadeStatInStart;
    fadeDuration() = duration;  // 401142a4
    fadeState() = 200;

    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEIN");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);  // 401142a8
    }
}

// Exact port of scrFadeWhiteIn (RETAIL GAMECORE 0x401142C0)
// byte-for-byte the same shape as scrFadeBlackIn above (setFadeColor(1) instead of (0)).
// UPGRADED: mods -- scrFadeWhiteIn is hookable
inline void scrFadeWhiteIn(float duration) {
    AOM_MOD_HOOK(scrFadeWhiteIn, duration);
    ::manager::setFadeColor(1);  // 401142d0, a0 = 1 -> white

    if (duration == 0.0f) {
        setFadeValue(0.0f);
        return;
    }

    fadeStatBits() = kFadeStatInStart;
    fadeDuration() = duration;  // 40114314
    fadeState() = 200;

    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEIN");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);  // 40114318
    }
}

// Exact port of setLayerFade (RETAIL GAMECORE 0x4010C428)
// UPGRADED: mods -- setLayerFade is hookable
inline void setLayerFade(uint32_t value) {
    AOM_MOD_HOOK(setLayerFade, value);
    layerFadeValue() = value;  // 4010c430
}

// The demo-bar fade value lives at retail 0x4022C908 (preview 0x40209418) and is read by
// getDemoBarFade, whose body is demo/demo_bar.h.

}  // namespace gamecore

// Exact port of setTreeId (PREVIEW GAMECORE 0x40112548)
// UPGRADED: mods -- setTreeId is hookable
inline void setTreeId(uint32_t treeId) {
    AOM_MOD_HOOK(setTreeId, treeId);
    (scriptAnimTreeId()) = treeId;
    (reinterpret_cast<uint32_t&>(scriptAnimFruitId())) = 0;
}

// Forward declaration for standalone fruitsFlagSet (defined in gamestat/game_f_work.h)
namespace gamecore {
extern void fruitsFlagSet(uint32_t treeId, uint32_t fruitId);
}
// Exact port of resetTreeId (PREVIEW GAMECORE 0x40112560)
// UPGRADED: mods -- resetTreeId is hookable
inline void resetTreeId(uint32_t treeId) {
    AOM_MOD_HOOK(resetTreeId, treeId);
    for (int32_t i = static_cast<int32_t>((reinterpret_cast<uint32_t&>(scriptAnimFruitId()))); i < 32;
         ++i) {                                                     // 4011257c/9c slti
        gamecore::fruitsFlagSet(treeId, static_cast<uint32_t>(i));  // 40112594 jal 0x40113080
    }
    (reinterpret_cast<uint32_t&>(scriptAnimFruitId())) = 0;  // 401125ac
    (scriptAnimTreeId()) = treeId;                           // 401125b0
}

namespace gamecore {

// Exact port of initFadeParam (PREVIEW GAMECORE 0x40112038)
// UPGRADED: mods -- initFadeParam is hookable
inline void initFadeParam(FadeParam& fp, float initialValue) {
    AOM_MOD_HOOK(initFadeParam, fp, initialValue);
    // 0x40209168 = gcGlobalVar (0x40209000) + 0x168.
    const float clock = gcGlobal()->systemTime;
    fp.startTime = clock;
    fp.endTime = clock;
    fp.startValue = initialValue;
    fp.targetValue = initialValue;
    fp.currentValue = initialValue;
}

// Exact port of setFadeParam (RETAIL GAMECORE 0x40113E28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40112060 -- a new int argument (a1) is stored as the layer at +0x14
// UPGRADED: mods -- setFadeParam is hookable
// UNRECOVERABLE: where a1 sits among the two floats in the C++ signature (EABI draws GPR and FP
// arguments from independent pools). CHOICE: appended after the preview's (target, duration);
// tie-breaker: the preview spelling every caller already uses.
inline void setFadeParam(FadeParam& fp, float target, float duration, int32_t layer) {
    AOM_MOD_HOOK(setFadeParam, fp, target, duration, layer);
    const float cur = fp.currentValue;
    const float clock = gcGlobal()->systemTime;
    fp.startTime = clock;
    fp.layer = layer;  // 40113e40 sw a1,20(a0)
    fp.startValue = cur;
    fp.targetValue = target;
    fp.endTime = clock + duration;
}

// Exact port of calcFadeParam (PREVIEW GAMECORE 0x40112090)
// UPGRADED: mods -- calcFadeParam is hookable
inline void calcFadeParam(FadeParam& fp) {
    AOM_MOD_HOOK(calcFadeParam, fp);
    // 0x40209168 = gcGlobalVar (0x40209000) + 0x168.
    const float clock = gcGlobal()->systemTime;
    if (clock <= fp.endTime) {  // c.ole.s f3,f4 / bc1f
        float t = ::vu0::ps2_div((clock - fp.startTime), (fp.endTime - fp.startTime));
        fp.currentValue = fp.startValue + (fp.targetValue - fp.startValue) * t;
    } else {
        fp.currentValue = fp.targetValue;
    }
}

// Exact port of checkFadeParam (PREVIEW GAMECORE 0x401120E0)
// UPGRADED: mods -- checkFadeParam is hookable
inline bool checkFadeParam(const FadeParam& fp) {
    AOM_MOD_HOOK(checkFadeParam, fp);
    // 0x40209168 = gcGlobalVar (0x40209000) + 0x168, the frame clock.
    const float cur = gcGlobal()->systemTime;
    return cur <= fp.endTime;  // c.ole.s f0,f1 / bc1t / delay-slot addiu v0,1
}

// Exact port of setFade (RETAIL GAMECORE 0x4010C438)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BB98 -- passes layer 27 to setFadeParam
// UPGRADED: mods -- setFade is hookable
inline void setFade(float target, float duration) {
    AOM_MOD_HOOK(setFade, target, duration);
    setFadeParam(*screenFadeParam(), target, duration,
                 27);  // 4010c444 addiu a1,zero,27; j setFadeParam
}

// Exact port of getFade (PREVIEW GAMECORE 0x4010BBB8)
// UPGRADED: mods -- getFade is hookable
inline int32_t getFade() {
    AOM_MOD_HOOK(getFade);
    return checkFadeParam(*screenFadeParam());
}

}  // namespace gamecore (second open: definitions of initFadeParam / setFadeParam / calcFadeParam / checkFadeParam)

#include "../debug/bone_collision_debug_mode.h"

#include "../demo/demo_common.h"
#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===
