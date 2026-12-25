#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../boss/boss_status_records.h"  // gamecore::SCRGetBossTypeDef
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"
#include "../ui/scr_sprite_param_struct.h"

// Leaves, each declared at NAMESPACE scope to match its definition's linkage, namespace and
// signature (variant C) so this header is self-sufficient like ui/titlemenu.h.
extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);                  // 0x4028E148
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t mgr, std::uintptr_t hash);  // 0x4028E800
void SpriteMenuSetDispFlag(std::uintptr_t mgr, std::uintptr_t layer, int enable);    // 0x4028E1E8
void SpriteMenuSetLayer(std::uintptr_t mgr, std::uintptr_t newLayer);                // 0x4028E450
}
namespace manager {
inline std::uint8_t* SpriteMenuGetPartsParamByHashStr(std::uint8_t* menuObjPtr, const char* layerName,
                                                      const char* partsName);                // sprite/sprite_menu_ops.h
std::uint32_t SpriteMenuGetLayerStatus(std::uint8_t* obj, int layerIdx);                     // 0x4028E4B0
void SpriteMenuSetDefaultSelectMenu(std::uint8_t* obj, int layerIdx, std::uint32_t menuId);  // 0x4028EC68
void SpriteMenuSetPadEventCallback(std::uint8_t* obj, int layerIdx, std::uint32_t cb);       // 0x4028F138
void* texSearchMopByName(const char* name);                                                  // 0x4022CD88
}
namespace kernel {
std::int32_t isysGetThisSubThread();              // 0x4001C5D8
std::uint32_t MakeStrHashValue(const char* str);  // 0x4001E1C8
}

namespace gamecore {

void ScrSpriteParamSetup(void* frame, void* work);                              // 0x401A7148
void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // 0x401A7180
void scrRun();                                                                  // 0x40187200
inline std::uint64_t SCRGetFirstObj(std::uint32_t listAddr);                    // 0x4013C3A0
void bgmStartGameOver();                                                        // 0x4012D050
void bgmEndGameOver();                                                          // 0x4012D058
void fadeOut(float duration, int wait, int releaseGame);                        // 0x401121F0
void gameflowSelectGameoverMenu(std::uint32_t selection);                       // 0x40115948
inline bool fadeChkStat(uint32_t bits);                                         // fade/fade.h
inline void aom_bossRushGameOverFrame(std::int32_t menuState);                  // ui/boss_rush_backend.h
inline std::int32_t bossStatBootChk();                                          // gamestat/gstat_gobj_adrs.h
// The KERNEL sentinel the packed-reference resolve compares against.  Its relocation bakes
// 0x40032F94, which is the documented preview DATA-import +0x10 skew; the true cell is
// 0x40032F84 and the tree's storage for it is link/link_globals.cpp.
extern int DldSysUndefSymbol;

// Sprite-menu class POST (cls+0x24) / DRAW (cls+0x28) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

enum GameoverMenuState : std::int32_t {  // guess
    kGameoverMenu = 0,                   // guess
    kGameoverContinue = 1,               // guess
    kGameoverEndAlertOpen = 2,           // guess
    kGameoverContinueFade = 3,           // guess
    kGameoverEndAlertWait = 4,           // guess
    kGameoverEndAlert = 5,               // guess
    kGameoverQuit = 6,                   // guess
    kGameoverEndAlertCancel = 7,         // guess
    kGameoverQuitFade = 8,               // guess
};

// Exact port of gameover (RETAIL GAMECORE 0x40154100)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014E728 -- boss background only after bossStatBootChk, fades in the
// state machine, pad flags only in the idle states, class +0x24/+0x28
// UPGRADED: boss_rush -- in a Boss Rush the run's results show over the menu, and its Retry starts the run again
// UPGRADED: mods -- gameover is hookable
inline void gameover(std::uint64_t taskData) {
    AOM_MOD_HOOK(gameover, taskData);
    namespace pm = ::kernel::ps2mem;
    ::gamecore::ScrSpriteParam frame = {};
    void* const work = reinterpret_cast<void*>(static_cast<std::uintptr_t>(taskData));
    const std::uintptr_t scriptObj =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    std::uint8_t* const menuObj = reinterpret_cast<std::uint8_t*>(scriptObj);
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::GetSpriteMenuClass(scriptObj))));
    ScrSpriteParamSetup(&frame, work);
    auto layerOf = [&](std::uint32_t str) {
        return ::SpriteMenuGetLayerNoByHash(scriptObj, ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(str)));
    };
    constexpr std::uint32_t kGameOverBg = cell::gamecore::strGameOverBg;      // "GAME_OVER_BG"
    constexpr std::uint32_t kGameOver = cell::gamecore::strGameOver;          // "GAME_OVER"
    constexpr std::uint32_t kGameEndAlert = cell::gamecore::strGameEndAlert;  // "GAME_END_ALERT"

    // The GO_BG_sizeaffect entry; +8 is its texture.
    const std::uint32_t bgPart =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::SpriteMenuGetPartsParamByHashStr(
            menuObj, pm::ps2ptr<const char>(kGameOverBg), pm::ps2ptr<const char>(cell::gamecore::strGoBgSizeaffect))));
    std::int32_t* const bgTex =
        reinterpret_cast<std::int32_t*>(&pm::ps2ptr<::manager::SpriteMenuPartsParam>(bgPart)->texture);
    bool useDefaultBg = true;
    if (bossStatBootChk() == 1) {
        const std::uint32_t typeDef = SCRGetBossTypeDef(reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))))));
        *bgTex = 0;
        if (typeDef != 0) {
            // The packed-XFF-reference resolve, expanded inline.
            const std::uint32_t refAddr = typeDef + 16u;
            const std::uint32_t word = *pm::ps2ptr<const std::uint32_t>(refAddr);
            const std::uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
            const std::int32_t container = back != 0u ? *pm::ps2ptr<const std::int32_t>(refAddr - back) : 0;
            std::int32_t record = 0;
            if (container != 0 && container != DldSysUndefSymbol) {
                const std::uint32_t c = static_cast<std::uint32_t>(container);
                const std::int32_t base =
                    static_cast<std::int32_t>(pm::ps2ptr<const ::kernel::SheetHeader>(c)->dataAdrs);
                const std::int32_t stride =
                    static_cast<std::int32_t>(pm::ps2ptr<const ::kernel::SheetHeader>(c)->type->recordSize);
                record = base + static_cast<std::int32_t>((word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                          ::kernel::ps2mem::kBackRefIndexMask) *
                                    stride;
            }
            if (record != 0)
                *bgTex = static_cast<std::int32_t>(
                    pm::ps2ptr<const ::manager::TexListDef>(static_cast<std::uint32_t>(record))->texture);
        }
        useDefaultBg = (*bgTex == 0);
    }
    if (useDefaultBg)
        *bgTex = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::texSearchMopByName(
            pm::ps2ptr<const char>(cell::gamecore::strGameOverBgDefault))));  // "game_over_bg_default"

    ::SpriteMenuSetDispFlag(scriptObj, layerOf(kGameOverBg), 1);
    ::manager::SpriteMenuSetPadEventCallback(
        menuObj, static_cast<int>(layerOf(kGameOver)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::gameoverPadEventGameOverLayer));
    ::manager::SpriteMenuSetPadEventCallback(
        menuObj, static_cast<int>(layerOf(kGameEndAlert)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::gameoverPadEventGameEndAlertLayer));
    ::SpriteMenuSetDispFlag(scriptObj, layerOf(kGameOver), 1);
    ::SpriteMenuSetLayer(scriptObj, layerOf(kGameOver));
    ::SpriteMenuSetDispFlag(scriptObj, layerOf(kGameEndAlert), 0);
    ::manager::SpriteMenuSetDefaultSelectMenu(menuObj, static_cast<int>(layerOf(kGameOver)), 0u);
    ::manager::SpriteMenuSetDefaultSelectMenu(menuObj, static_cast<int>(layerOf(kGameEndAlert)), 0u);
    bgmStartGameOver();

    std::int32_t* const stateCell = reinterpret_cast<std::int32_t*>(&gameoverState());
    *stateCell = kGameoverMenu;
    bool running = true;
    std::uint32_t menuResult = 0;
    do {
        aom_bossRushGameOverFrame(*stateCell);
        std::uint32_t postFlags = 0;
        switch (static_cast<std::uint32_t>(*stateCell)) {
        case kGameoverMenu:
        case kGameoverEndAlert:
            postFlags = 1;
            break;
        case kGameoverContinue:
            fadeOut(1.0f, 0, 1);
            *stateCell = kGameoverContinueFade;
            break;
        case kGameoverEndAlertOpen:
            ::SpriteMenuSetDispFlag(scriptObj, layerOf(kGameEndAlert), 1);
            ::SpriteMenuSetLayer(scriptObj, layerOf(kGameEndAlert));
            *stateCell = kGameoverEndAlertWait;
            break;
        case kGameoverContinueFade:
            if (fadeChkStat(2)) {
                running = false;
                menuResult = 0;
            }
            break;
        case kGameoverEndAlertWait:
            if (::manager::SpriteMenuGetLayerStatus(menuObj, static_cast<int>(layerOf(kGameEndAlert))) == 3)
                *stateCell = kGameoverEndAlert;
            break;
        case kGameoverQuit:
            fadeOut(1.0f, 0, 1);
            *stateCell = kGameoverQuitFade;
            break;
        case kGameoverEndAlertCancel:
            ::SpriteMenuSetDispFlag(scriptObj, layerOf(kGameEndAlert), 0);
            ::SpriteMenuSetLayer(scriptObj, layerOf(kGameOver));
            *stateCell = kGameoverMenu;
            break;
        case kGameoverQuitFade:
            if (fadeChkStat(2)) {
                bgmEndGameOver();
                running = false;
                menuResult = 1;
            }
            break;
        default:
            break;
        }
        aomcc_spriteMenu_execPost(cls->postFunc, static_cast<std::uint32_t>(scriptObj), postFlags, 0, 0,
                                  gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(cls->drawFunc, static_cast<std::uint32_t>(scriptObj));
        scrRun();
    } while (running);

    gameflowSelectGameoverMenu(menuResult);
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

// Exact port of gameoverPadEventGameOverLayer (RETAIL GAMECORE 0x401545A0), unnamed FUN_4014ed00, which gameover
// Name invented: not in the binary
// UPGRADED: mods -- gameoverPadEventGameOverLayer is hookable
inline void gameoverPadEventGameOverLayer(std::uintptr_t unreadA0, std::uint32_t* unreadA1, std::uint64_t eventFlags,
                                          std::intptr_t selectedItem) {
    AOM_MOD_HOOK(gameoverPadEventGameOverLayer, unreadA0, unreadA1, eventFlags, selectedItem);
    if ((eventFlags & 1u) == 0)
        return;  // 4014ed00
    std::int32_t* const stateCell = reinterpret_cast<std::int32_t*>(&gameoverState());
    if (selectedItem == 0)
        *stateCell = kGameoverContinue;  // 4014ed30
    else if (selectedItem == 1)
        *stateCell = kGameoverEndAlertOpen;  // 4014ed3c
}

// Exact port of gameoverPadEventGameEndAlertLayer (RETAIL GAMECORE 0x401545E8), unnamed FUN_4014ed48, which gameover
// Name invented: not in the binary
// UPGRADED: mods -- gameoverPadEventGameEndAlertLayer is hookable
// registers at 0x4014E8E0 for the "GAME_END_ALERT" layer.  COINED host name; same invoker
// contract as gameoverPadEventGameOverLayer above.
inline void gameoverPadEventGameEndAlertLayer(std::uintptr_t unreadA0, std::uint32_t* unreadA1,
                                              std::uint64_t eventFlags, std::intptr_t selectedItem) {
    AOM_MOD_HOOK(gameoverPadEventGameEndAlertLayer, unreadA0, unreadA1, eventFlags, selectedItem);
    if ((eventFlags & 1u) == 0)
        return;  // 4014ed48
    std::int32_t* const stateCell = reinterpret_cast<std::int32_t*>(&gameoverState());
    if (selectedItem == 0)
        *stateCell = kGameoverEndAlertCancel;  // 4014ed78
    else if (selectedItem == 1)
        *stateCell = kGameoverQuit;  // 4014ed6c
}

}  // namespace gamecore
