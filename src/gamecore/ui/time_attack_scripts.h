#pragma once
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

#include <cstdint>
#include "../boss/boss_status_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "scr_sprite_param_struct.h"

inline std::uint32_t handleSpriteMenuStateTransition(std::uintptr_t self, std::int32_t* work);
inline std::uint32_t handleMenuStateFlags(std::uintptr_t self, std::int32_t* work);

inline void setMenuStateFourAndRestart();

namespace kernel {
std::int32_t isysGetThisSubThread();              // KERNEL 0x4001C5D8
std::uint32_t MakeStrHashValue(const char* str);  // KERNEL 0x4001E1C8
}  // namespace kernel

namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);  // MANAGER 0x400D03D0 (GAMECORE view 0x400803D0)
}  // namespace manager

namespace gamecore {

// --- leaves, signatures matching the canonical bodies named in the header block above ---
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);                  // 0x4028E148
void ScrSpriteParamSetup(void* frame, void* work);                                   // 0x401A7148 (VOID)
void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* frame, void* callbackArg);        // 0x401A7180
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t mgr, std::uintptr_t hash);  // 0x4028E800
void SpriteMenuSetDispFlag(std::uintptr_t mgr, std::uintptr_t layer, int enable);    // 0x4028E1E8
void SpriteMenuSetLayer(std::uintptr_t mgr, std::uintptr_t layer);                   // 0x4028E450
void scrRun();                                                                       // 0x40187200
float time_attack_get_best_time();                                                   // 0x4012A528

std::int32_t time_attack_get_boss_status();  // 0x4012A560
std::int32_t getGameHardMode();
inline float getDemoBarFade();
inline float getFadeValue();

extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// gcGlobalVar = 0x40209000 (XFF sect=5 sym_idx=449, symBase 0x40209000, addend 0).
//   +0x170  frame delta fed to cls+0x28 by six of the seven scripts
//   +0x180  the delta timeAttackTimeScript uses instead (`lwc1 f12,384(s1)`)
inline constexpr std::uintptr_t kGcGlobalVar = cell::gamecore::gcGlobalVar;
// g_TimeAttack (retail 0x4022DBD0) + 4: retail inserted a word at +0, so the PREVIEW field offsets
// these bodies and their sprite-menu callbacks apply to this base land on the retail fields.
inline constexpr std::uintptr_t kTimeAttackWork = (cell::gamecore::g_TimeAttack + 0x4u);

inline constexpr const char* kStrTimeAttackIn = "TIME_ATTACK_IN";                // 0x4020EDA0
inline constexpr const char* kStrTimeAttackIie = "TIMEATTACK_IIE";               // 0x4020EDC0
inline constexpr const char* kStrTimeAttackPause = "TIME_ATTACK_PAUSE";          // 0x4020EDD0
inline constexpr const char* kStrContinue = "TIMEATTACK_CONTINUE";               // 0x4020EDE8
inline constexpr const char* kStrTimeAttackRetry = "TIME_ATTACK_RETRY";          // 0x4020EE38
inline constexpr const char* kStrTimeAttackEnd = "TIME_ATTACK_END";              // 0x4020EE50
inline constexpr const char* kStrRetry = "TIMEATTACK_RETRY";                     // 0x4020EE00
inline constexpr const char* kStrOver = "TIMEATTACK_OVER";                       // 0x4020EE60
inline constexpr const char* kStrOverBg = "TIMEATTACK_OVER_BG";                  // 0x4020EE70
inline constexpr const char* kStrTimeAttackTime = "TIME_ATTACK_TIME";            // 0x4020EE88
inline constexpr const char* kStrProgressTime = "TIMEATTACK_PROGRESS_TIME";      // 0x4020EEA0
inline constexpr const char* kStrRestTime = "TIMEATTACK_REST_TIME";              // 0x4020EEC0
inline constexpr const char* kStrRegulationTime = "TIMEATTACK_REGULATION_TIME";  // 0x4020EED8
inline constexpr const char* kStrRecordTime = "TIMEATTACK_RECORD_TIME";          // 0x4020EEF8
inline constexpr const char* kStrBossIconPos = "TIMEATTACK_BOSS_ICON_POS";       // 0x4020EF10
inline constexpr const char* kStrTimeAttackCheck = "TIME_ATTACK_CHECK";          // 0x4020EF30

inline void timeAttackPauseScriptBegin();  // 0x401B08F0

// Exact port of timeAttackInScript (RETAIL GAMECORE 0x401C4890)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AF7C0 -- times in 100ths, hard-mode regulation, no START skip
// UPGRADED: mods -- timeAttackInScript is hookable
inline void timeAttackInScript(void* work) {
    AOM_MOD_HOOK(timeAttackInScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));
    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);
    auto* const W = g_TimeAttack();
    std::uint8_t* const obj = reinterpret_cast<std::uint8_t*>(self);

    const std::uintptr_t bossStatus =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(time_attack_get_boss_status()));
    ::gamecore::BossStatus* const bossStatusObj = reinterpret_cast<::gamecore::BossStatus*>(bossStatus);
    const BossStatus* const row = bossStatusObj;
    const float regulation = getGameHardMode() != 0 ? row->timeAttackLimit[1] : row->timeAttackLimit[0];
    const float kHundredths = 100.0f;

    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackIn)), 1);
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackIn)));
    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackIn);
        const std::uintptr_t hItem = ::kernel::MakeStrHashValue(kStrTimeAttackIie);
        ::manager::SpriteMenuSetSelectMenuId(
            obj, ::manager::SpriteMenuGetMenuIdByHash(obj, static_cast<int>(hLayout), static_cast<int>(hItem)));
    }
    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackIn);
        const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrRegulationTime);
        const std::uintptr_t parts = static_cast<std::uintptr_t>(
            ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart)));
        reinterpret_cast<::manager::SpriteMenuPartsDef*>(parts)->value =
            static_cast<std::uint32_t>(static_cast<std::int32_t>(regulation * kHundredths));
    }
    {
        std::int32_t record = static_cast<std::int32_t>(time_attack_get_best_time() * kHundredths);
        if (599999 < record)  // 99'59"99
            record = 599999;
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackIn);
        const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrRecordTime);
        const std::uintptr_t parts = static_cast<std::uintptr_t>(
            ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart)));
        reinterpret_cast<::manager::SpriteMenuPartsDef*>(parts)->value = static_cast<std::uint32_t>(record);
    }
    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackIn);
        const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrBossIconPos);
        const std::uintptr_t parts = static_cast<std::uintptr_t>(
            ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart)));
        reinterpret_cast<::manager::SpriteMenuPartsDef*>(parts)->value =
            static_cast<std::uint32_t>(bossStatusObj->iconSetNumber - 1);
        if (time_attack_get_best_time() != 0.0f && time_attack_get_best_time() <= regulation)
            SpriteMenuSetDispFlag(self,
                                  SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackCheck)), 1);
    }

    for (;;) {
        aomcc_spriteMenu_execPost(
            cls->postFunc, static_cast<std::uint32_t>(self), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setEventTargetState),
            static_cast<std::uint32_t>(kTimeAttackWork), gcGlobal()->systemDelta);
        bool done = false;
        const std::int32_t state = W->menuState;
        if ((state == 8 || state == 13) && ::manager::SpriteMenuIsFadeCheckAllLayer(obj) == 0) {
            ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(self), 0);
            done = true;
        } else {
            const std::uint32_t flags = static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(&W->closeFlags));
            if ((flags & ::gamecore::kTaCloseIn) != 0) {
                *reinterpret_cast<std::int32_t*>(&W->closeFlags) =
                    static_cast<std::int32_t>(flags & ~::gamecore::kTaCloseIn);
                SpriteMenuSetDispFlag(
                    self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackIn)), 0);
                done = true;
            }
        }
        if (done)
            break;
        aomcc_spriteMenu_execDraw(cls->drawFunc, static_cast<std::uint32_t>(self));
        scrRun();
    }
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

// Exact port of timeAttackPauseScript (RETAIL GAMECORE 0x401C4BB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AFAC0 -- class POST/DRAW at +0x24/+0x28, the retail pause callback
// UPGRADED: mods -- timeAttackPauseScript is hookable
inline void timeAttackPauseScript(void* work) {
    AOM_MOD_HOOK(timeAttackPauseScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);

    auto* const W = g_TimeAttack();  // s3 = 0x4020A5E0

    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackPause)), 1);
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackPause)));

    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackPause);
        const std::uintptr_t hItem = ::kernel::MakeStrHashValue(kStrContinue);
        ::manager::SpriteMenuSetSelectMenuId(reinterpret_cast<std::uint8_t*>(self),
                                             ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self),
                                                                                  static_cast<int>(hLayout),
                                                                                  static_cast<int>(hItem)));
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;
        aomcc_spriteMenu_execPost(
            update, static_cast<std::uint32_t>(self), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::timeAttackPauseMenuSelect),
            static_cast<std::uint32_t>(kTimeAttackWork), delta);

        if (::handleSpriteMenuStateTransition(self, reinterpret_cast<std::int32_t*>(&W->menuState)) != 0)
            break;

        const std::uint32_t draw = cls->drawFunc;
        aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));
        scrRun();
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));

    const std::int32_t state = W->menuState;
    if (state < 3)
        return;
    if (state < 5)
        return;
    if (state != 9)
        return;
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_MENU_CONTINUE")));
}

// Exact port of timeAttackRetryScript (RETAIL GAMECORE 0x401C4D30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AFC40 -- class POST/DRAW at +0x24/+0x28
// UPGRADED: mods -- timeAttackRetryScript is hookable
inline void timeAttackRetryScript(void* work) {
    AOM_MOD_HOOK(timeAttackRetryScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);

    auto* const W = g_TimeAttack();  // s2 = 0x4020A5E0

    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackRetry)), 1);
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackRetry)));

    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackRetry);
        const std::uintptr_t hItem = ::kernel::MakeStrHashValue(kStrTimeAttackIie);
        ::manager::SpriteMenuSetSelectMenuId(reinterpret_cast<std::uint8_t*>(self),
                                             ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self),
                                                                                  static_cast<int>(hLayout),
                                                                                  static_cast<int>(hItem)));
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;
        // a2 = 0x401B0F10, the per-menu selection callback (::timeAttackRetryMenuSelect).
        aomcc_spriteMenu_execPost(
            update, static_cast<std::uint32_t>(self), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::timeAttackRetryMenuSelect),
            static_cast<std::uint32_t>(kTimeAttackWork), delta);

        bool done;
        const std::int32_t state = W->menuState;
        if (state == 2) {
            SpriteMenuSetDispFlag(self,
                                  SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackRetry)), 0);
            timeAttackPauseScriptBegin();
            done = true;
        } else if (state == 8) {
            SpriteMenuSetDispFlag(self,
                                  SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackRetry)), 0);
            done = true;
        } else {
            const std::uint32_t flags = static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(&W->closeFlags));
            if ((flags & ::gamecore::kTaCloseRetry) == 0) {
                done = false;
            } else {
                *reinterpret_cast<std::int32_t*>(&W->closeFlags) =
                    static_cast<std::int32_t>(flags & ~::gamecore::kTaCloseRetry);
                SpriteMenuSetDispFlag(
                    self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackRetry)), 0);
                done = true;
            }
        }
        if (done)
            break;

        const std::uint32_t draw = cls->drawFunc;
        aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));
        scrRun();
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));

    if (W->menuState == 8) {
        ::manager::scriptIntrSignal(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_TIMEATTACK_RETRY")));
    }
}

// Exact port of timeAttackEndScript (RETAIL GAMECORE 0x401C4F58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AFE68 -- class POST/DRAW at +0x24/+0x28
// UPGRADED: mods -- timeAttackEndScript is hookable
inline void timeAttackEndScript(void* work) {
    AOM_MOD_HOOK(timeAttackEndScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);

    auto* const W = g_TimeAttack();  // s3 = 0x4020A5E0

    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackEnd)), 1);
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackEnd)));

    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackEnd);
        const std::uintptr_t hItem = ::kernel::MakeStrHashValue(kStrTimeAttackIie);
        ::manager::SpriteMenuSetSelectMenuId(reinterpret_cast<std::uint8_t*>(self),
                                             ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self),
                                                                                  static_cast<int>(hLayout),
                                                                                  static_cast<int>(hItem)));
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;
        // a2 = 0x401B0FF0, the per-menu selection callback (::timeAttackEndMenuSelect).
        aomcc_spriteMenu_execPost(
            update, static_cast<std::uint32_t>(self), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::timeAttackEndMenuSelect),
            static_cast<std::uint32_t>(kTimeAttackWork), delta);

        if (::handleMenuStateFlags(self, reinterpret_cast<std::int32_t*>(&W->menuState)) != 0)
            break;

        const std::uint32_t draw = cls->drawFunc;
        aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));
        scrRun();
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));

    if (W->menuState == 11) {
        ::manager::scriptIntrSignal(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_GAME_CANCEL")));
    }
}

// Exact port of timeAttackOverBGScript (RETAIL GAMECORE 0x401C50C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AFFD0 -- class POST/DRAW at +0x24/+0x28
// UPGRADED: mods -- timeAttackOverBGScript is hookable
inline void timeAttackOverBGScript(void* work) {
    AOM_MOD_HOOK(timeAttackOverBGScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));

    auto* const W = g_TimeAttack();  // s2 = 0x4020A5E0

    ::gamecore::ScrSpriteParam frame = {};
    const std::int32_t savedInOverMenu = W->inOverMenu;
    ScrSpriteParamSetup(&frame, work);

    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOverBg)), 1);

    for (;;) {
        W->inOverMenu = 1;
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;
        aomcc_spriteMenu_execPost(update, static_cast<std::uint32_t>(self), 1, 0,
                                  static_cast<std::uint32_t>(kTimeAttackWork), delta);

        bool done;
        const std::int32_t state = W->menuState;
        if (state == 8 || state == 11) {
            SpriteMenuSetDispFlag(self,
                                  SpriteMenuGetLayerNoByHash(self,  //   -> 401b00ec
                                                             ::kernel::MakeStrHashValue(kStrOverBg)),
                                  0);  //   -> 401b00fc
            done = true;
        } else {
            const std::uint32_t flags = static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(&W->closeFlags));
            if ((flags & ::gamecore::kTaCloseOverBg) == 0) {
                done = false;
            } else {
                *reinterpret_cast<std::int32_t*>(&W->closeFlags) =
                    static_cast<std::int32_t>(flags & ~::gamecore::kTaCloseOverBg);
                SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOverBg)),
                                      0);
                done = true;
            }
        }
        if (done)
            break;

        const std::uint32_t draw = cls->drawFunc;
        aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));
        scrRun();
    }

    W->inOverMenu = savedInOverMenu;
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

// Exact port of timeAttackOverAlertScript (RETAIL GAMECORE 0x401C5258)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0168 -- class POST/DRAW at +0x24/+0x28
// UPGRADED: mods -- timeAttackOverAlertScript is hookable
inline void timeAttackOverAlertScript(void* work) {
    AOM_MOD_HOOK(timeAttackOverAlertScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);

    auto* const W = g_TimeAttack();  // s2 = 0x4020A5E0

    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOver)), 1);
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOver)));

    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrOver);
        const std::uintptr_t hItem = ::kernel::MakeStrHashValue(kStrRetry);
        ::manager::SpriteMenuSetSelectMenuId(reinterpret_cast<std::uint8_t*>(self),
                                             ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self),
                                                                                  static_cast<int>(hLayout),
                                                                                  static_cast<int>(hItem)));
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;
        // a2 = 0x401B10E0, the per-menu selection callback (::timeAttackOverMenuSelect).
        aomcc_spriteMenu_execPost(
            update, static_cast<std::uint32_t>(self), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::timeAttackOverMenuSelect),
            static_cast<std::uint32_t>(kTimeAttackWork), delta);

        bool done;
        const std::int32_t state = W->menuState;
        if (state == 4) {
            SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOver)), 0);
            *reinterpret_cast<std::int32_t*>(&W->timeAttackTimer) = 0;
            // BEFORE the call below)
            setMenuStateFourAndRestart();
            done = true;
        } else if (state == 8) {
            SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOver)), 0);
            done = true;
        } else {
            const std::uint32_t flags = static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(&W->closeFlags));
            if ((flags & ::gamecore::kTaCloseOver) == 0) {
                done = false;
            } else {
                *reinterpret_cast<std::int32_t*>(&W->closeFlags) =
                    static_cast<std::int32_t>(flags & ~::gamecore::kTaCloseOver);
                SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrOver)), 0);
                done = true;
            }
        }
        if (done)
            break;

        const std::uint32_t draw = cls->drawFunc;
        aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));
        scrRun();
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

// Exact port of timeAttackTimeStep (RETAIL GAMECORE 0x401C4710)
// Name invented: not in the binary
// UPGRADED: mods -- timeAttackTimeStep is hookable
// timeAttackTimeScript's per-frame step. W is g_TimeAttack + 4: [2] flags, [3] timer on, +0x10 limit, +0x14 elapsed.
inline std::uint32_t timeAttackTimeStep(std::uintptr_t self, std::int32_t* W) {
    AOM_MOD_HOOK(timeAttackTimeStep, self, W);
    std::uint8_t* const obj = reinterpret_cast<std::uint8_t*>(self);
    float* const limit = reinterpret_cast<float*>(W + 4);
    float* const elapsed = reinterpret_cast<float*>(W + 5);
    if (W[3] != 0) {
        if (getDemoBarFade() == 1.0f && getFadeValue() == 0.0f)
            *elapsed = *elapsed + gcGlobal()->gameDelta;
        std::int32_t progress = static_cast<std::int32_t>(*elapsed * 100.0f);
        const std::int32_t full = static_cast<std::int32_t>(*limit * 100.0f);
        if (599999 < progress)
            progress = 599999;
        const std::int32_t rest = full - progress;
        {
            const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackTime);
            const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrProgressTime);
            reinterpret_cast<::manager::SpriteMenuPartsDef*>(
                static_cast<std::uintptr_t>(
                    ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart))))
                ->value = static_cast<std::uint32_t>(progress);
        }
        {
            const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackTime);
            const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrRestTime);
            reinterpret_cast<::manager::SpriteMenuPartsDef*>(
                static_cast<std::uintptr_t>(
                    ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart))))
                ->value = static_cast<std::uint32_t>(rest);
        }
    }
    const std::uint32_t flags = static_cast<std::uint32_t>(W[2]);
    if ((flags & ::gamecore::kTaCloseTime) == 0)
        return 0;
    W[2] = static_cast<std::int32_t>(flags & ~::gamecore::kTaCloseTime);
    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackTime)), 0);
    return 1;
}

// Exact port of timeAttackTimeScript (RETAIL GAMECORE 0x401C5460)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0370 -- times in 100ths through timeAttackTimeStep, retail class slots
// UPGRADED: mods -- timeAttackTimeScript is hookable
inline void timeAttackTimeScript(void* work) {
    AOM_MOD_HOOK(timeAttackTimeScript, work);
    const std::uintptr_t self =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));
    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);
    auto* const W = g_TimeAttack();
    std::uint8_t* const obj = reinterpret_cast<std::uint8_t*>(self);
    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackTime);
        const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrProgressTime);
        reinterpret_cast<::manager::SpriteMenuPartsDef*>(
            static_cast<std::uintptr_t>(
                ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart))))
            ->value = 0;
    }
    {
        const std::uintptr_t hLayout = ::kernel::MakeStrHashValue(kStrTimeAttackTime);
        const std::uintptr_t hPart = ::kernel::MakeStrHashValue(kStrRestTime);
        const std::uintptr_t parts = static_cast<std::uintptr_t>(
            ::manager::SpriteMenuGetPartsDefByHash(obj, static_cast<int>(hLayout), static_cast<int>(hPart)));
        reinterpret_cast<::manager::SpriteMenuPartsDef*>(parts)->value =
            static_cast<std::uint32_t>(static_cast<std::int32_t>(W->timeLimit * 100.0f));
    }
    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrTimeAttackTime)), 1);
    for (;;) {
        aomcc_spriteMenu_execPost(cls->postFunc, static_cast<std::uint32_t>(self), 1, 0,
                                  static_cast<std::uint32_t>(kTimeAttackWork), gcGlobal()->gameDelta);
        if (timeAttackTimeStep(self, reinterpret_cast<std::int32_t*>(&W->menuState)) != 0)
            break;
        aomcc_spriteMenu_execDraw(cls->drawFunc, static_cast<std::uint32_t>(self));
        scrRun();
    }
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

}  // namespace gamecore
