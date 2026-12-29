#pragma once

#include <cstdint>
#include "../../manager/input/pad_manager_data.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "map_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../save/save_point_struct.h"
#include "../boss/boss_status_struct.h"
#include "scr_sprite_param_struct.h"

// Forward declarations at GLOBAL scope (before namespace gamecore opens)
namespace kernel {
int32_t isysGetThisSubThread();  // KERNEL 0x4001C5D8, returns int32_t
}

namespace manager {
inline int32_t fsEffectCreateSetScript(int32_t, int32_t, int32_t);
inline void feedbackBlur2(int32_t vertexAlpha);  // render/graph_frame.h
inline void screenBlur(int32_t dlLayer, int32_t width, int32_t height, int32_t nPlanes, int32_t dx, int32_t dy,
                       int32_t intensity, float angle, float zoom);  // render/graph_frame.h
void SetLayoutDisplayFlag(int);
int32_t SpriteMenuIsFadeCheckSelectLayer(uint8_t*);
void scriptIntrSignal(std::uint32_t);
inline uint32_t SpriteMenuGetLayerByHash(uint8_t* obj, uint32_t hash);
inline uint8_t* SpriteMenuGetPartsParamByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName);
inline uint8_t* SpriteMenuGetPartsDefByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName);
inline int32_t SpriteMenuGetProgressiveOffset(uint8_t* obj);
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct);
inline float SpriteMenuGetFadeByLayer(int menuObjPtr, int layerIndex);
inline void SpriteMenuSetDispFlagByHash(uint8_t* obj, uint32_t hash, int enable);
inline uint32_t SpriteMenuGetLayerStatus(uint8_t* obj, int layerIdx);
inline void SpriteMenuSetLayerPriorityAllLayer(int32_t menu, int32_t priority);
inline uint32_t SpriteMenuIsFadeCheckAllLayer(uint8_t* obj);
inline void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);
inline void spriteSetTextureCoordinateST(void*, float, float, float, float);
inline void spriteDeleteObject(void* sprite);  // sprite/sprite.h
}

inline void PauseMenuStart(uintptr_t menuAnim, uintptr_t work2);  // ui/pause_menu_map.h (global scope)
inline void getPosOnMap(float*, float*, float*);                  // (0x40121450)

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t);
void SpriteMenuSetDispFlag(uintptr_t, uintptr_t, int);
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t, std::uintptr_t);  // MANAGER 0x4028E800
inline void _SCRStartLWSIgnorePause(std::uint64_t handle, std::int32_t frame, std::int32_t mode,
                                    std::int32_t flags);  // player/scr_start_lws.h
}

void* get_game_camera(void*);
void begin_pause_rise_game_camera(int32_t*, int32_t*);
float get_begin_interp_finish_time_camera_pause_rise();
inline void request_end_pause_rise_game_camera(char*);
inline bool is_end_pause_rise_game_camera(const char*);

namespace gamecore {
inline std::uint8_t pauseMapZoomStick(std::uint8_t stick);  // ui/pause_save_ui_backend.h

void ScrSpriteParamSetup(void*, void*);
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // (0x401A7180)
void* get_main_cameraman();
void scrRun();
void updateMinimapCollectionUI(void*, const uint8_t*, MapWork*);
inline void PauseSeamlessStageManager(int32_t pause);            // ui/time_attack.h
inline std::int32_t gStatSaveDataGameFlagChk(int32_t id);        // save/gstat_save.h
inline void fadeOut(float duration, int wait, int releaseGame);  // fade/fade_in_out.h
void setNowLoadingMessageDisplayFlag(int flag);                  // demo/demo_wire.cpp
inline uint32_t _SCRSetupLWSIgnorePauseSetStackSize(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5,
                                                    uint32_t p6);  // script/scr_chara.h

extern void SCRPlayerGetWeapon(std::int32_t weaponId);  // player/weapon/weapon_pickup_cmds.h
inline bool pauseItemRowOffered();                      // ui/item_menu_backend.h
extern std::uint8_t* const gcGlobalVar;                 // 0x40209000
extern int DldSysUndefSymbol;
extern uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT

// Sprite-menu class POST (retail cls+0x24) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);

// Exact port of updateMapCameraZoom (RETAIL GAMECORE 0x401CFDA8), unnamed FUN_4016acf8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016ACF8 -- zoom and stick only (the sprite half is updateMapLayerSprites); no 0x4020A1B4 test; the stick runs in states 3 and 4
// UPGRADED: options_ui -- a mouse wheel notch tilts the zoom stick (up zooms in) while the mouse is free
// UPGRADED: mods -- updateMapCameraZoom is hookable
inline void updateMapCameraZoom(uintptr_t thread /*unread*/, uintptr_t spriteClass /*unread*/,
                                ::gamecore::MapWork* work) {
    AOM_MOD_HOOK(updateMapCameraZoom, thread, spriteClass, work);
    using ::kernel::ps2mem::ps2ptr;
    float zoom = work->zoom;

    const uint64_t player = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0
    if (player == 0)
        return;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(player)));
    if (lc == nullptr)
        return;
    ::getPosOnMap(ps2ptr<float>(lc->posPtr.addr), &work->posX, &work->posZ);
    work->posY = ps2ptr<float>(lc->posPtr.addr)[1];

    const float dt = gcGlobal()->systemDelta;
    const int32_t mode = work->zoomMode;
    if (mode == 3 || mode == 2 || mode == 1) {
        float target;
        bool reached;
        if (mode == 1) {
            target = 2.25f;
            if (zoom < target)
                zoom = zoom + (target - zoom) * dt * 30.0f * 0x1.333332p-1f;
            reached = 0x1.1fdf3ap+1f <= zoom;
        } else {
            target = 0x1.4ccccc0p+0f;
            if (target < zoom)
                zoom = zoom + (target - zoom) * dt * 30.0f * (mode == 3 ? 0x1.333332p-2f : 0x1.333332p-1f);
            reached = zoom <= 0x1.4d0e54p+0f;
        }
        if (!reached) {
            work->zoom = zoom;
            return;
        }
        work->zoomMode = 0;
        work->zoom = target;
        return;
    }
    if (static_cast<uint32_t>(work->state - 3) >= 2u) {
        work->zoom = zoom;
        return;
    }

    const ::manager::PadManagerChannel* const pad = ::manager::padManagerData();
    const float zAxis = ::vu0::ps2_div(static_cast<float>(pauseMapZoomStick(pad->state.rightStickY)), 127.5f) - 1.0f;
    float panY = ::vu0::ps2_div(static_cast<float>(pad->state.leftStickY), 127.5f) - 1.0f;
    panY = panY + panY;
    float panX = ::vu0::ps2_div(static_cast<float>(pad->state.leftStickX), 127.5f) - 1.0f;
    panX = panX + panX;
    float zin = 0.0f;
    if (zAxis < 0.0f) {
        if (zAxis < -0x1.333332p-1f)
            zin = 0.0f - zAxis;
    } else if (0x1.333332p-1f < zAxis) {
        zin = 0.0f - zAxis;
    }
    if (panX < 0.0f) {
        if (panX < -0x1.333332p-1f)
            work->panX = work->panX - panX;
    } else if (0x1.333332p-1f < panX) {
        work->panX = work->panX - panX;
    }
    if (panY < 0.0f) {
        if (panY < -0x1.333332p-1f)
            work->panY = work->panY - panY;
    } else if (0x1.333332p-1f < panY) {
        work->panY = work->panY - panY;
    }
    if (0x1.999998p-4f < zin) {
        if (zoom < 2.25f)
            zoom = zoom + (2.25f - zoom) * zin * 0x1.999998p-4f;
    } else if (zin < -0x1.999998p-4f && 0x1.4ccccc0p+0f < zoom) {
        zoom = zoom - (0x1.4ccccc0p+0f - zoom) * zin * 0x1.999998p-4f;
    }
    if (zoom < 0x1.4ccccc0p+0f)
        zoom = 0x1.4ccccc0p+0f;
    if (2.25f < zoom)
        zoom = 2.25f;
    work->zoom = zoom;
}

// Exact port of updateMapLayerSprites (RETAIL GAMECORE 0x401CF9E8)
// Name invented: not in the binary
// UPGRADED: mods -- updateMapLayerSprites is hookable
// The MAP_ALL / MAP_BG sprites: map origin from the zoom and the player position, the pan clamped
// to the zoomed map, both sprites drawn at the layer.
inline void updateMapLayerSprites(uint8_t* thread, uintptr_t spriteClass /*unread*/, ::gamecore::MapWork* work) {
    AOM_MOD_HOOK(updateMapLayerSprites, thread, spriteClass, work);
    using ::kernel::ps2mem::ps2ptr;
    const char* const kMapAll = ps2ptr<const char>(cell::gamecore::strMapAll);
    const char* const kMapBg = ps2ptr<const char>(cell::gamecore::strMapBg);
    constexpr uint32_t kAllSprite = cell::gamecore::mapAllSprite;  // .bss +0x1C130
    constexpr uint32_t kBgSprite = cell::gamecore::mapBgSprite;    // .bss +0x1C180
    ::manager::Sprite& all = *ps2ptr<::manager::Sprite>(kAllSprite);
    ::manager::Sprite& bg = *ps2ptr<::manager::Sprite>(kBgSprite);

    const uint8_t* layer =
        ps2ptr<uint8_t>(::manager::SpriteMenuGetLayerByHash(thread, ::kernel::MakeStrHashValue(kMapAll)));
    ::manager::SpriteMenuSetSpriteObjectParam(
        static_cast<int32_t>(kAllSprite), static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                              ::manager::SpriteMenuGetPartsParamByHashStr(thread, kMapAll, kMapAll))));
    ::manager::SpriteMenuSetSpriteObjectParam(
        static_cast<int32_t>(kBgSprite), static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                             ::manager::SpriteMenuGetPartsParamByHashStr(thread, kMapAll, kMapBg))));
    work->scaleX = static_cast<float>(::kernel::getDrawScreenWidth());
    const float height = static_cast<float>(::kernel::getDrawScreenHeight() - 12);

    const float zoom = work->zoom;
    const float originX = work->posX * work->scaleX * 0x1.999998p-4f;
    const float extra = zoom - 1.0f;
    work->scaleZ = height;
    const float yTerm = work->posY * -0x1.126e96p-4f;
    const float originZ = -work->posZ * height * 0x1.999998p-4f;
    const float extraX = extra * 250.0f;
    work->drawLayer = 25;
    work->fade = reinterpret_cast<const ::manager::SpriteMenuLayer*>(layer)->fade;
    work->originX = originX;
    work->originY = work->posY;
    work->originZ = originZ;
    work->originScreenX = -originX * zoom;
    work->originScreenY = -(originZ + yTerm) * zoom;

    float panX = work->panX;
    const float maxX = extraX - work->originScreenX + 4.0f;
    if (maxX < panX) {
        work->panX = maxX;
        panX = maxX;
    }
    const float minX = -work->originScreenX - extraX - 4.0f;
    if (panX < minX)
        work->panX = minX;
    const float extraY = extra * 216.0f;
    float panY = work->panY;
    const float maxY = extraY - work->originScreenY + 4.0f;
    if (maxY < panY) {
        work->panY = maxY;
        panY = maxY;
    }
    const float minY = -work->originScreenY - extraY - 4.0f;
    if (panY < minY)
        work->panY = minY;

    all.scaleX = zoom;
    all.scaleY = work->zoom * 0x1.b6db6cp-1f;
    all.posX = work->originScreenX + work->panX;
    all.posY = work->originScreenY + work->panY;
    bg.renderWord &= ~(3ULL << 49) & ~(3ULL << 51);
    ::manager::spriteSetTextureCoordinateST(&bg, 0.0f, 0.0f, 16.0f, 16.0f);
    bg.scaleX = work->zoom * 16.0f;
    bg.scaleY = work->zoom * 16.0f * 0x1.b6db6cp-1f;
    bg.posX = work->originScreenX + work->panX;
    bg.posY = work->originScreenY + work->panY;

    uint8_t* const drawLayer =
        ps2ptr<uint8_t>(::manager::SpriteMenuGetLayerByHash(thread, ::kernel::MakeStrHashValue(kMapAll)));
    const float* const lf = reinterpret_cast<const float*>(drawLayer);
    const uint32_t* const lw = reinterpret_cast<const uint32_t*>(drawLayer);
    const uint8_t* partsDef = ::manager::SpriteMenuGetPartsDefByHashStr(thread, kMapAll, kMapBg);
    int32_t offset = ::manager::SpriteMenuGetProgressiveOffset(drawLayer);
    ::manager::spriteDrawSprite(
        &bg, lf[28 / 4], lf[32 / 4] + static_cast<float>(offset), lf[12 / 4], lw[36 / 4], lf[40 / 4], lf[44 / 4],
        lf[48 / 4], (lw[8 / 4] >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
        reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(partsDef)->cornerSelector);
    partsDef = ::manager::SpriteMenuGetPartsDefByHashStr(thread, kMapAll, kMapAll);
    offset = ::manager::SpriteMenuGetProgressiveOffset(drawLayer);
    ::manager::spriteDrawSprite(
        &all, lf[28 / 4], lf[32 / 4] + static_cast<float>(offset), lf[12 / 4], lw[36 / 4], lf[40 / 4], lf[44 / 4],
        lf[48 / 4], (lw[8 / 4] >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
        reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(partsDef)->cornerSelector);
}

inline std::int32_t getCurWeapon(void*);
// Exact port of pauseMapInputStateMachine (RETAIL GAMECORE 0x401D0190), unnamed FUN_4016b390
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016B390 -- six states: SPRITE_PAUSE opens through PauseMenuStart, the omake reload only after a clear with an omake item
// UPGRADED: item_menu -- the worn items reload whenever the Item row was offered, as a tick on an uncleared save needs
// work->state indexes the 6-entry jump table at .rodata 0x402333B0; returns 1 when the map closes.
// UPGRADED: mods -- pauseMapInputStateMachine is hookable
inline int32_t pauseMapInputStateMachine(uintptr_t thread, uint8_t* spriteClass /*unread*/, ::gamecore::MapWork* work) {
    AOM_MOD_HOOK(pauseMapInputStateMachine, thread, spriteClass, work);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ev = static_cast<uint32_t>(::manager::SpriteMenuGetPadEvent(reinterpret_cast<uint8_t*>(thread)));
    int32_t& reloadDone = loadOmakeReloadDone();  // .bss +0x1C1D0

    switch (static_cast<uint32_t>(work->state)) {
    case 1:
        ::PauseMenuStart(reinterpret_cast<uintptr_t>(&work->menuDone), reinterpret_cast<uintptr_t>(&work->gameCancel));
        work->state = 2;
        return 0;
    case 2:
        if (::manager::SpriteMenuIsFadeCheckSelectLayer(reinterpret_cast<uint8_t*>(thread)) != 0)
            return 0;
        work->state = 3;
        return 0;
    case 3:
        if (ev & ::manager::kMenuPadR1)
            work->zoomMode = 1;
        else if (ev & ::manager::kMenuPadL1)
            work->zoomMode = 2;
        if (work->menuDone == 0)
            return 0;
        if (pauseItemRowOffered()) {
            reloadDone = 0;
            gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                                  ::kernel::name_registry::fn::gamecore::st_pausemenu_load_omake_chara)),
                              reinterpret_cast<void*>(&loadOmakeReloadDone()), static_cast<int>(::kernel::rootPtn),
                              0x1000, 0, 8,
                              ::kernel::ps2mem::ps2ptr<void>(
                                  static_cast<std::uint32_t>(cell::gamecore::strStLoadOmake)));  // "st_load_omake"
            work->state = 4;
            return 0;
        }
        work->state = 5;
        return 0;
    case 4: {
        if (reloadDone == 0)
            return 0;
        const std::int32_t weapon =
            getCurWeapon(reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))))));
        if (!chkPossessWeapon(static_cast<int>(weapon)))
            SCRPlayerGetWeapon(1);
        ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(thread), 0);
        work->state = 0;
        return 1;
    }
    case 5:
        ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(thread), 0);
        work->state = 0;
        return 1;
    default:  // 0, and >= 6
        return 0;
    }
}

// Exact port of pauseMapRun (RETAIL GAMECORE 0x401D0318)
// Name invented: not in the binary
// UPGRADED: coop -- publishes its frame (+0x14: the map layer's fade) for the split view
// UPGRADED: mods -- pauseMapRun is hookable
// The pause map: blur in under the camera pause-rise, the map loop until the input state machine
// closes it, then the PAUSE_CLOUD_END LWS and the rise back, and MENU_CONTINUE or GAME_CANCEL.
inline void pauseMapRun(uint8_t* thread) {
    AOM_MOD_HOOK(pauseMapRun, thread);
    // The work is the binary's frame (sp+0..0x7F): +0x08/+0x0C leave through PauseMenuStart as
    // 4-byte words, so it is a low-4GB arena block.
    static ::gamecore::MapWork* const work =
        static_cast<::gamecore::MapWork*>(::kernel::ps2mem::mallocAlign(0, 0x80, 16));
    if (::kernel::platform::coopOn())
        ::kernel::platform::coop::view().pauseMap = reinterpret_cast<const std::uint8_t*>(work);
    const float* const gameTime = &gcGlobal()->systemTime;
    const float* const dt = &gcGlobal()->systemDelta;
    const uintptr_t self = reinterpret_cast<uintptr_t>(thread);
    const uint32_t self32 = static_cast<uint32_t>(self);

    const uintptr_t cls = reinterpret_cast<uintptr_t>(GetSpriteMenuClass(self));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    const float start = *gameTime;
    ::manager::fsEffectCreateSetScript(
        *reinterpret_cast<const int32_t*>(thread), static_cast<int32_t>(self32),
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("FsEffect_PAUSE_BLUR"))));
    void* const cameraman = ::gamecore::get_main_cameraman();
    begin_pause_rise_game_camera(reinterpret_cast<int32_t*>(get_game_camera(cameraman)),
                                 reinterpret_cast<int32_t*>(cameraman));
    const float riseTime = get_begin_interp_finish_time_camera_pause_rise();

    const float half = riseTime * 0.5f;
    if (*gameTime - start < half) {
        do {
            ::manager::feedbackBlur2(::vu0::ps2_cvt_w_s(::vu0::ps2_div((*gameTime - start) * 64.0f, half)));
            ::gamecore::scrRun();
        } while (*gameTime - start < half);
    }

    work->zoom = 2.25f;
    work->fade = 1.0f;
    work->postFlags = 1;
    work->zoomMode = 3;
    work->state = 1;
    work->unused_04 = 0;
    work->menuDone = 0;
    work->gameCancel = 0;
    static constexpr uint32_t kMops[6] = {cell::gamecore::strMapAllMop,   cell::gamecore::strSaveTowerIcon,
                                          cell::gamecore::strMapCursor,   cell::gamecore::strMapCursorVector,
                                          cell::gamecore::strBossIconSet, cell::gamecore::strGexIcon};
    for (int i = 0; i < 6; ++i)  // map_all .. gex_icon
        work->mops[i] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(kMops[i])))));
    work->panX = 0.0f;
    work->texAnimTime = *gameTime;
    work->panY = 0.0f;
    SpriteMenuSetDispFlag(self, 0, 1);

    const float total = riseTime + 0x1.999998p-4f;
    if (*gameTime - start < total) {
        do {
            updateMapCameraZoom(self, cls, work);
            aomcc_spriteMenu_execPost(clsObj->postFunc, self32, 0, 0, 0, *dt);
            updateMapLayerSprites(thread, cls, work);
            ::gamecore::updateMinimapCollectionUI(thread, reinterpret_cast<const uint8_t*>(cls), work);
            ::manager::feedbackBlur2(::vu0::ps2_cvt_w_s(::vu0::ps2_div((total - (*gameTime - start)) * 64.0f, total)));
            ::gamecore::scrRun();
        } while (*gameTime - start < total);
    }
    ::manager::SetLayoutDisplayFlag(0);

    for (;;) {
        updateMapCameraZoom(self, cls, work);
        if (pauseMapInputStateMachine(self, reinterpret_cast<uint8_t*>(cls), work) != 0)
            break;
        aomcc_spriteMenu_execPost(clsObj->postFunc, self32, work->postFlags != 0 ? 1u : 0u, 0, 0, *dt);
        updateMapLayerSprites(thread, cls, work);
        ::gamecore::updateMinimapCollectionUI(thread, reinterpret_cast<const uint8_t*>(cls), work);
        ::gamecore::scrRun();
    }
    ::manager::SetLayoutDisplayFlag(1);

    updateMapCameraZoom(self, cls, work);
    pauseMapInputStateMachine(self, reinterpret_cast<uint8_t*>(cls), work);
    aomcc_spriteMenu_execPost(clsObj->postFunc, self32, 0, 0, 0, *dt);
    updateMapLayerSprites(thread, cls, work);
    ::gamecore::updateMinimapCollectionUI(thread, reinterpret_cast<const uint8_t*>(cls), work);
    ::manager::feedbackBlur2(64);
    ::gamecore::scrRun();

    const uint32_t lws = _SCRSetupLWSIgnorePauseSetStackSize(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_PAUSE_CLOUD_END")), 0,
        cell::kernel::ZeroPoint /* ZeroPoint */, cell::kernel::IdentityQuaternion /* IdentityQuaternion */, self32,
        0x1000);
    _SCRStartLWSIgnorePause(lws, -1, 3, 0);
    void* const cameraman2 = ::gamecore::get_main_cameraman();
    char* const gameCamera2 = reinterpret_cast<char*>(get_game_camera(cameraman2));
    request_end_pause_rise_game_camera(gameCamera2);

    while (::manager::SpriteMenuIsFadeCheckSelectLayer(thread) != 0) {
        updateMapCameraZoom(self, cls, work);
        pauseMapInputStateMachine(self, reinterpret_cast<uint8_t*>(cls), work);
        aomcc_spriteMenu_execPost(clsObj->postFunc, self32, 0, 0, 0, *dt);
        updateMapLayerSprites(thread, cls, work);
        ::gamecore::updateMinimapCollectionUI(thread, reinterpret_cast<const uint8_t*>(cls), work);
        ::manager::feedbackBlur2(64);
        ::gamecore::scrRun();
    }
    while (!is_end_pause_rise_game_camera(gameCamera2)) {
        ::manager::feedbackBlur2(60);
        ::gamecore::scrRun();
    }

    if (work->gameCancel != 0)
        ::manager::scriptIntrSignal(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_GAME_CANCEL")));
    else
        ::manager::scriptIntrSignal(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_MENU_CONTINUE")));
}

// Exact port of drawLoadMapIcons (RETAIL GAMECORE 0x401D0848)
// Name invented: not in the binary
// UPGRADED: autofit -- the icons reach a wide window's sides, as the map does
// UPGRADED: mods -- drawLoadMapIcons is hookable
// The load-wait map's save tower (the save point setLoadMapOffset named) and boss icons, at the
// load-map offset and scale (.data 0x4022E038/3C, 0x4022E048), faded by the MAP_ALL layer.
inline void drawLoadMapIcons(uint8_t* thread, float alpha) {
    AOM_MOD_HOOK(drawLoadMapIcons, thread, alpha);
    const ::manager::SpriteBackend::MapMarks marks(::manager::getSpriteBackend());
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const float* const offX = &loadMapOffsetX();
    const float* const offY = &loadMapOffsetY();
    const int32_t* const savePointId = &loadMapOffsetPlaceId();
    const int32_t* const bossCount = &loadMapOffsetBossClearCnt();
    const float* const scale = &loadMapScale();
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const uint32_t bossMop = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::manager::texSearchMopByName(ps2ptr<const char>(cell::gamecore::strBossIconSet))));  // "boss_icon_set"
    const uint32_t bossImport = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));
    uint32_t bossRow = ps2ptr<::kernel::SheetHeader>((undef == bossImport) ? 0u : bossImport)->dataAdrs;
    const std::uintptr_t layerNo = SpriteMenuGetLayerNoByHash(
        reinterpret_cast<uintptr_t>(thread), ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strMapAll)));
    const float fade = ::manager::SpriteMenuGetFadeByLayer(static_cast<int>(reinterpret_cast<uintptr_t>(thread)),
                                                           static_cast<int>(layerNo)) *
                       alpha;

    if (*savePointId != 99 && *savePointId != 0 && *savePointId != 23) {
        const uint32_t spImport = ::kernel::xff_import::resolveImport("SH_SavePointDEFAULT");
        const uint32_t spTable = (undef == spImport) ? 0u : spImport;
        const int32_t n = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(spTable)->count);
        uint32_t entry = ps2ptr<::kernel::SheetHeader>(spTable)->dataAdrs;
        for (int32_t i = 0; i < n; ++i, entry += sizeof(::gamecore::SavePoint)) {
            const ::gamecore::SavePoint* const rec = ps2ptr<const ::gamecore::SavePoint>(entry);
            if (static_cast<int32_t>(rec->placeId) != *savePointId)
                continue;
            vec4f pos;
            pos.x = -rec->markerPos[0];
            pos.y = rec->markerPos[1];
            pos.z = -rec->markerPos[2];
            pos.w = 1.0f;
            vec4f center = {};
            ::gamecore::YattsukeGetSeamlessAreaCenter(&center.x, static_cast<int32_t>(rec->areaId));
            pos = vadd_xyz(pos, center);
            float mapX = 0.0f;
            float mapY = 0.0f;
            ::getPosOnMap(&pos.x, &mapX, &mapY);
            const float x = (*offX + mapX * 512.0f * 0x1.999998p-4f) * *scale;
            const float y = (*offY - mapY * 512.0f * 0x1.999998p-4f) * *scale + 32.0f;
            const uint32_t tex = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::texSearchMopByName(
                ps2ptr<const char>(cell::gamecore::strSaveTowerIcon))));  // "save_tower_icon"
            if (tex == 0)
                break;
            void* const spr =
                ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                              reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
            ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, 0x80);
            ::manager::spriteSetScale(spr, *scale, *scale);
            ::manager::spriteSetBlendMode(spr, 1, 0, 1);
            ::manager::spriteSetPosition(spr, x, y);
            ::manager::spriteSetRotation(spr, 0.0f);
            ::manager::spriteDrawSprite(spr, 0.0f, 0.0f, fade, 0xFFFFFFu, 1.0f, 1.0f, 0.0f, 4u, 0xFFFFFFFFu);
            ::manager::spriteDeleteObject(spr);
            break;
        }
    }

    if (*bossCount <= 0)
        return;
    for (int32_t i = 0; i < *bossCount; ++i, bossRow += static_cast<uint32_t>(sizeof(BossStatus))) {
        float pos[4] = {ps2ptr<BossStatus>(bossRow)->mapPos[0], ps2ptr<BossStatus>(bossRow)->mapPos[1],
                        ps2ptr<BossStatus>(bossRow)->mapPos[2], 0.0f};
        const int32_t icon = ps2ptr<BossStatus>(bossRow)->iconSetNumber - 1;
        float mapX = 0.0f;
        float mapY = 0.0f;
        ::getPosOnMap(pos, &mapX, &mapY);
        const int32_t iconRow = icon / 4;
        const float rowF = static_cast<float>(iconRow);
        const float colF = static_cast<float>(icon - iconRow * 4);
        const float x = (*offX - mapX * 512.0f * 0x1.999998p-4f) * *scale;
        const float y = (*offY + mapY * 512.0f * 0x1.999998p-4f) * *scale + 32.0f;
        if (bossMop == 0)
            continue;
        void* const spr =
            ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(bossMop)));
        ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, 0x80);
        ::manager::spriteSetScale(spr, *scale * 0.25f, *scale * 0.25f);
        ::manager::spriteSetBlendMode(spr, 1, 0, 1);
        ::manager::spriteSetTextureCoordinateST(spr, colF * 0.25f, rowF * 0.25f, 0.25f, 0.25f);
        ::manager::spriteSetPosition(spr, x, y);
        ::manager::spriteSetRotation(spr, 0.0f);
        ::manager::spriteDrawSprite(spr, 0.0f, 0.0f, fade, 0xFFFFFFu, 1.0f, 1.0f, 0.0f, 3u, 0xFFFFFFFFu);
        ::manager::spriteDeleteObject(spr);
    }
}

// Exact port of setupLoadMapSprites (RETAIL GAMECORE 0x401D0D38)
// Name invented: not in the binary
// UPGRADED: mods -- setupLoadMapSprites is hookable
// The load-wait map's MAP_ALL / MAP_BG sprites and layer, at the load-map offset and scale.
inline void setupLoadMapSprites(uint8_t* thread) {
    AOM_MOD_HOOK(setupLoadMapSprites, thread);
    using ::kernel::ps2mem::ps2ptr;
    const char* const kMapAll = ps2ptr<const char>(cell::gamecore::strMapAll);
    const char* const kMapBg = ps2ptr<const char>(cell::gamecore::strMapBg);
    constexpr uint32_t kAllSprite = cell::gamecore::mapAllSprite;
    constexpr uint32_t kBgSprite = cell::gamecore::mapBgSprite;
    ::manager::Sprite& bg = *ps2ptr<::manager::Sprite>(kBgSprite);
    const float* const scale = &loadMapScale();

    float* const layer =
        ps2ptr<float>(::manager::SpriteMenuGetLayerByHash(thread, ::kernel::MakeStrHashValue(kMapAll)));
    ::manager::SpriteMenuSetSpriteObjectParam(
        static_cast<int32_t>(kAllSprite), static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                              ::manager::SpriteMenuGetPartsParamByHashStr(thread, kMapAll, kMapAll))));
    ::manager::SpriteMenuSetSpriteObjectParam(
        static_cast<int32_t>(kBgSprite), static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                             ::manager::SpriteMenuGetPartsParamByHashStr(thread, kMapAll, kMapBg))));
    ::manager::spriteSetPosition(ps2ptr<void>(kAllSprite), loadMapOffsetX(), loadMapOffsetY());
    ::manager::spriteSetPosition(&bg, 0.0f, 0.0f);
    layer[28 / 4] = 0.0f;
    layer[32 / 4] = ::vu0::ps2_div(32.0f, *scale);
    layer[40 / 4] = *scale;
    layer[44 / 4] = *scale;
    bg.renderWord &= ~(3ULL << 49) & ~(3ULL << 51);
    ::manager::spriteSetTextureCoordinateST(&bg, 0.0f, 0.0f, 16.0f, 16.0f);
}

// Exact port of drawLoadMap (RETAIL GAMECORE 0x401D0EA0)
// Name invented: not in the binary
// UPGRADED: autofit -- the areas' parts reach a wide window's sides, as the map does
// UPGRADED: mods -- drawLoadMap is hookable
// MAP_BG and MAP_ALL, then every part of the 16 area layers named at .data 0x4022E050, each layer
// moved to the load-map offset and scale.
inline void drawLoadMap(uint8_t* thread) {
    AOM_MOD_HOOK(drawLoadMap, thread);
    using ::kernel::ps2mem::ps2ptr;
    // The part sprite is the binary's frame (sp+0..0x4F); SpriteMenuSetSpriteObjectParam takes it as
    // a 4-byte word, so it is a low-4GB arena block.
    static uint8_t* const sprite = static_cast<uint8_t*>(::kernel::ps2mem::mallocAlign(0, 0x50, 16));
    const char* const kMapAll = ps2ptr<const char>(cell::gamecore::strMapAll);
    const char* const kMapBg = ps2ptr<const char>(cell::gamecore::strMapBg);
    const float* const scale = &loadMapScale();

    uint8_t* const mapLayer =
        ps2ptr<uint8_t>(::manager::SpriteMenuGetLayerByHash(thread, ::kernel::MakeStrHashValue(kMapAll)));
    const float* lf = reinterpret_cast<const float*>(mapLayer);
    const uint32_t* lw = reinterpret_cast<const uint32_t*>(mapLayer);
    const uint8_t* partsDef = ::manager::SpriteMenuGetPartsDefByHashStr(thread, kMapAll, kMapBg);
    int32_t offset = ::manager::SpriteMenuGetProgressiveOffset(mapLayer);
    ::manager::spriteDrawSprite(
        ps2ptr<void>(cell::gamecore::mapBgSprite), lf[28 / 4], lf[32 / 4] + static_cast<float>(offset), lf[12 / 4],
        lw[36 / 4], lf[40 / 4], lf[44 / 4], lf[48 / 4],
        (lw[8 / 4] >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
        reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(partsDef)->cornerSelector);
    partsDef = ::manager::SpriteMenuGetPartsDefByHashStr(thread, kMapAll, kMapAll);
    offset = ::manager::SpriteMenuGetProgressiveOffset(mapLayer);
    ::manager::spriteDrawSprite(
        ps2ptr<void>(cell::gamecore::mapAllSprite), lf[28 / 4], lf[32 / 4] + static_cast<float>(offset), lf[12 / 4],
        lw[36 / 4], lf[40 / 4], lf[44 / 4], lf[48 / 4],
        (lw[8 / 4] >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
        reinterpret_cast<const ::manager::SpriteMenuPartsDef*>(partsDef)->cornerSelector);

    const ::manager::SpriteBackend::MapMarks marks(::manager::getSpriteBackend());
    const uint32_t* const names = &layerStrArray();
    for (int32_t i = 0; i < 16; ++i) {
        uint8_t* const layer = ps2ptr<uint8_t>(
            ::manager::SpriteMenuGetLayerByHash(thread, ::kernel::MakeStrHashValue(ps2ptr<const char>(names[i]))));
        float* const f = reinterpret_cast<float*>(layer);
        const uint32_t* const u = reinterpret_cast<const uint32_t*>(layer);
        f[28 / 4] = loadMapOffsetX();
        f[32 / 4] = loadMapOffsetY() + ::vu0::ps2_div(32.0f, *scale);
        f[40 / 4] = *scale;
        f[44 / 4] = *scale;
        for (int32_t j = 0; j < static_cast<int32_t>((u[8 / 4] >> ::manager::kSpriteLayerPartCountShift) &
                                                     ::manager::kSpriteLayerPartCountMask);
             ++j) {
            const uint32_t entry = u[4 / 4] + static_cast<uint32_t>(j) * 28u;
            const uint32_t pdef = *ps2ptr<uint32_t>(entry);
            ::manager::SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sprite)),
                                                      static_cast<int32_t>(entry));
            ::manager::spriteSetPosition(sprite, ps2ptr<const ::manager::SpriteMenuPartsDef>(pdef)->posX,
                                         ps2ptr<const ::manager::SpriteMenuPartsDef>(pdef)->posY * 0x1.2aaaaap+0f);
            const int32_t off = ::manager::SpriteMenuGetProgressiveOffset(layer);
            ::manager::spriteDrawSprite(
                sprite, f[28 / 4], f[32 / 4] + static_cast<float>(off), f[12 / 4], u[36 / 4], f[40 / 4], f[44 / 4],
                f[48 / 4], (u[8 / 4] >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
                ps2ptr<::manager::SpriteMenuPartsDef>(pdef)->cornerSelector);
        }
    }
}

// Exact port of loadMapStep (RETAIL GAMECORE 0x401D1120)
// Name invented: not in the binary
// UPGRADED: mods -- loadMapStep is hookable
// One frame of the load-wait map: sprites, POST, the map and its icons, the zoom-in
// (scale += scale * work+0x20 * 30 * dt, capped at 4), the optional screen blur, scrRun.
inline void loadMapStep(uint8_t* thread, uintptr_t cls, ::gamecore::MapWork* work, int32_t blur) {
    AOM_MOD_HOOK(loadMapStep, thread, cls, work, blur);
    using ::kernel::ps2mem::ps2ptr;
    float& scale = loadMapScale();
    const float dt = gcGlobal()->systemDelta;
    const uint32_t self32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(thread));

    setupLoadMapSprites(thread);
    aomcc_spriteMenu_execPost(reinterpret_cast<const ::manager::SpriteMenuClass*>(cls)->postFunc, self32, 0, 0, 0, dt);
    drawLoadMap(thread);
    ::kernel::iosDlPushLayer(26);
    const float iconAlpha = (0x1.199998p+0f - scale) * 10.0f;
    if (0.0f < iconAlpha)
        drawLoadMapIcons(thread, iconAlpha);
    ::kernel::iosDlPopLayer();

    scale = scale + scale * work->zoomSpeed * 30.0f * dt;
    work->zoomSpeed = work->zoomSpeed * work->zoomSpeedDecay;
    if (4.0f < scale)
        scale = 4.0f;
    if (blur != 0) {
        const int32_t planes = ::vu0::ps2_cvt_w_s(scale * 5.0f);
        const std::uintptr_t layerNo =
            SpriteMenuGetLayerNoByHash(reinterpret_cast<uintptr_t>(thread),
                                       ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strMapAll)));
        const float fade = ::manager::SpriteMenuGetFadeByLayer(static_cast<int>(self32), static_cast<int>(layerNo));
        ::manager::screenBlur(28, 512, 512, planes < 17 ? planes : 16, 0, 0,
                              ::vu0::ps2_cvt_w_s(fade * 128.0f * 64.0f * 0x1.0p-7f), 0.0f,
                              (scale - 1.0f) * 0x1.333332p-3f + 1.0f);
    }
    ::gamecore::scrRun();
}

// Exact port of loadMapClose (RETAIL GAMECORE 0x401D1320)
// Name invented: not in the binary
// UPGRADED: mods -- loadMapClose is hookable
// Steps the load-wait map until LoadWaitCancel stores 2, then either fades out to the now-loading
// screen (checkpoint flag 27) or plays the camera pause-rise ending.
inline void loadMapClose(uint8_t* thread, uintptr_t cls, ::gamecore::MapWork* work, const int32_t* cancel) {
    AOM_MOD_HOOK(loadMapClose, thread, cls, work, cancel);
    const float* const gameTime = &gcGlobal()->systemTime;
    void* const cameraman = ::gamecore::get_main_cameraman();
    char* const gameCamera = reinterpret_cast<char*>(get_game_camera(cameraman));
    while (*cancel != 2)
        loadMapStep(thread, cls, work, 1);

    if (gStatSaveDataGameFlagChk(27) != 0) {
        const float start = *gameTime;
        fadeOut(1.0f, 0, 0);
        while (*gameTime - start < 1.0f)
            loadMapStep(thread, cls, work, 1);
        setNowLoadingMessageDisplayFlag(1);
        ::manager::SetLayoutDisplayFlag(1);
        return;
    }

    work->zoomSpeedDecay = 0x1.333332p+0f;
    begin_pause_rise_game_camera(reinterpret_cast<int32_t*>(gameCamera), reinterpret_cast<int32_t*>(cameraman));
    const float half = get_begin_interp_finish_time_camera_pause_rise() * 0.5f;
    const float start = *gameTime;
    if (start - start < half) {  // 0x401D147C sub.s f0,f20,f20: the entry test is (start - start) < half
        do {
            loadMapStep(thread, cls, work, 1);
        } while (*gameTime - start < half);
    }
    ::manager::SetLayoutDisplayFlag(1);
    ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(reinterpret_cast<uintptr_t>(thread)), 0);
    request_end_pause_rise_game_camera(gameCamera);
    while (::manager::SpriteMenuIsFadeCheckAllLayer(thread) != 0 || !is_end_pause_rise_game_camera(gameCamera)) {
        loadMapStep(thread, cls, work, 1);
        ::manager::feedbackBlur2(80);
    }
}

// Exact port of loadMapRun (RETAIL GAMECORE 0x401D1568)
// Name invented: not in the binary
// UPGRADED: mods -- loadMapRun is hookable
// The load-wait map (LoadWaitScript's SPRITE_MAP_SMOKE_REND_LAYOUT): shows the area layers of
// the save, steps while the idle word (params+4) is set, then closes by the cancel word (params+8).
inline void loadMapRun(uint8_t* thread, const ::gamecore::ScrSpriteParam* params) {
    AOM_MOD_HOOK(loadMapRun, thread, params);
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) gamecore::MapWork frame = {};
    ::gamecore::MapWork* const work = &frame;
    const uintptr_t self = reinterpret_cast<uintptr_t>(thread);
    const uint32_t self32 = static_cast<uint32_t>(self);
    const float dt = gcGlobal()->systemDelta;
    const uint32_t* const names = &layerStrArray();
    const int32_t* const areaCount = &loadMapOffsetBossClearCnt();

    const uintptr_t cls = reinterpret_cast<uintptr_t>(GetSpriteMenuClass(self));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    ::manager::fsEffectCreateSetScript(
        *reinterpret_cast<const int32_t*>(thread), static_cast<int32_t>(self32),
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("FsEffect_PAUSE_BLUR"))));
    work->postFlags = 1;
    work->zoom = 2.25f;
    work->state = 1;
    work->unused_04 = 0;
    work->menuDone = 0;
    work->zoomMode = 0;
    work->fade = 1.0f;
    static constexpr uint32_t kMops[3][2] = {
        {0, cell::gamecore::strMapAllMop}, {1, cell::gamecore::strSaveTowerIcon}, {4, cell::gamecore::strBossIconSet}};
    for (const auto& m : kMops)  // map_all, save_tower_icon, boss_icon_set
        work->mops[m[0]] = static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(m[1]))));
    loadMapScale() = 1.0f;
    work->zoomSpeed = 0.0f;
    work->texAnimTime = gcGlobal()->systemTime;
    work->panY = 0.0f;
    work->panX = 0.0f;
    SpriteMenuSetDispFlag(self, 0, 1);

    while (::manager::SpriteMenuGetLayerStatus(thread, 0) != 3) {
        for (int32_t i = 0; i < 16; ++i)
            ::manager::SpriteMenuSetDispFlagByHash(thread, ::kernel::MakeStrHashValue(ps2ptr<const char>(names[i])),
                                                   i < *areaCount ? 0 : 1);
        setupLoadMapSprites(thread);
        aomcc_spriteMenu_execPost(clsObj->postFunc, self32, 0, 0, 0, dt);
        drawLoadMap(thread);
        ::gamecore::scrRun();
    }
    ::manager::SetLayoutDisplayFlag(0);

    while (*ps2ptr<int32_t>(params->runCell) != 0) {
        for (int32_t i = 0; i < 16; ++i)
            ::manager::SpriteMenuSetDispFlagByHash(thread, ::kernel::MakeStrHashValue(ps2ptr<const char>(names[i])),
                                                   i < *areaCount ? 0 : 1);
        loadMapStep(thread, cls, work, 0);
    }
    work->zoomSpeed = 0x1.0624dcp-10f;
    work->zoomSpeedDecay = 0x1.00c49ap+0f;

    if (*ps2ptr<int32_t>(params->argCell) != 0) {
        ::manager::SpriteMenuSetLayerPriorityAllLayer(static_cast<int32_t>(self32), 2);
        loadMapClose(thread, cls, work, ps2ptr<int32_t>(params->argCell));
        return;
    }
    ::manager::SetLayoutDisplayFlag(1);
    ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(self32), 0);
    while (::manager::SpriteMenuIsFadeCheckAllLayer(thread) != 0)
        loadMapStep(thread, cls, work, 0);
}

// Exact port of mapScript (RETAIL GAMECORE 0x401D1A50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016B600 -- a dispatcher: the pause map (pauseMapRun) under a stage-manager pause, or the load-wait map (loadMapRun) when the cancel word is set
// UPGRADED: mods -- mapScript is hookable
inline void mapScript(void* scriptWork) {
    AOM_MOD_HOOK(mapScript, scriptWork);
    ::gamecore::ScrSpriteParam params;
    uint8_t* const thread =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::ScrSpriteParamSetup(&params, scriptWork);
    if (params.argCell == 0) {
        PauseSeamlessStageManager(1);
        pauseMapRun(thread);
        PauseSeamlessStageManager(0);
    } else {
        loadMapRun(thread, &params);
    }
    ::gamecore::ScrSpriteParamEnd(&params, reinterpret_cast<void*>(1));
}

void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

// Exact port of OptionMenuStart (RETAIL GAMECORE 0x40172FF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BA88 -- a second work word (a1 -> t1), no 0x4020A1B0 clear
// UPGRADED: mods -- OptionMenuStart is hookable
inline void OptionMenuStart(uintptr_t menuAnim, uintptr_t work2) {
    AOM_MOD_HOOK(OptionMenuStart, menuAnim, work2);
    _SCRStartSpriteMenuAnim(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_OPTION")), 0,
        nullptr, reinterpret_cast<void*>(menuAnim), nullptr, reinterpret_cast<void*>(work2));
}

// Exact port of getSprLogWorkAddress (PREVIEW GAMECORE 0x4016BF40)
// UPGRADED: mods -- getSprLogWorkAddress is hookable
// It does NOT return 0.
inline uint32_t getSprLogWorkAddress() {
    AOM_MOD_HOOK(getSprLogWorkAddress);
    return cell::gamecore::sprLogWork;  // 4016bf48 LO16 sect11 addend 0x7280
}

// Exact port of getSprLogStatusAddress (PREVIEW GAMECORE 0x4016BF58)
// (was anchored to retail 0x401d18d0).
// UPGRADED: mods -- getSprLogStatusAddress is hookable
inline void* getSprLogStatusAddress() {
    AOM_MOD_HOOK(getSprLogStatusAddress);
    return ::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(cell::gamecore::sprLogTail));  // 4016bf60 LO16 sect5 addend 0x14e0
}

// canonical getSprLogStatusSize: see src/gamecore/save/save_data.h

// Exact port of getLogLineColorR (PREVIEW GAMECORE 0x4016BF68).
// UPGRADED: mods -- getLogLineColorR is hookable
inline void* getLogLineColorR() {
    AOM_MOD_HOOK(getLogLineColorR);
    return reinterpret_cast<void*>(&logLineColorR());
}

// Exact port of getLogLineColorG (PREVIEW GAMECORE 0x4016BF78):
// UPGRADED: mods -- getLogLineColorG is hookable
inline void* getLogLineColorG() {
    AOM_MOD_HOOK(getLogLineColorG);
    return reinterpret_cast<void*>(&logLineColorG());
}

// Exact port of getLogLineColorB (PREVIEW GAMECORE 0x4016BF88)
// UPGRADED: mods -- getLogLineColorB is hookable
inline void* getLogLineColorB() {
    AOM_MOD_HOOK(getLogLineColorB);
    return reinterpret_cast<void*>(&logLineColorB());
}

// Exact port of getLogLineColorA (PREVIEW GAMECORE 0x4016BF98)
// UPGRADED: mods -- getLogLineColorA is hookable
inline void* getLogLineColorA() {
    AOM_MOD_HOOK(getLogLineColorA);
    return reinterpret_cast<void*>(&logLineColorA());
}

// Exact port of execPause (RETAIL GAMECORE 0x401D1B00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016C0A8 -- the work word is .data 0x4022E090; no 0x4020A1B0 clear
// UPGRADED: mods -- execPause is hookable
inline void execPause(void) {
    AOM_MOD_HOOK(execPause);
    _SCRStartSpriteMenuAnim(
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_MAP_SMOKE_REND_LAYOUT")),
        0, nullptr, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::mapSmokeRendAnimWork)),
        nullptr, nullptr);
}

// Exact port of initSavePoint (PREVIEW GAMECORE 0x4016BF18)
// UPGRADED: mods -- initSavePoint is hookable
inline void initSavePoint(void) {
    AOM_MOD_HOOK(initSavePoint);
}

// Exact port of deleteSavePoint (PREVIEW GAMECORE 0x4016BF20)
// UPGRADED: mods -- deleteSavePoint is hookable
// UNRECOVERABLE: the signature.  An empty body reads no argument register and writes no v0, so
// every signature compiles to these two words, and nothing in the preview GAMECORE image calls it
// or holds its address (scanned for the J-type encoding and for the literal word: 0 hits each).
// CHOICE `void(void)`, tie-broken to match the identical twin above.
inline void deleteSavePoint(void) {
    AOM_MOD_HOOK(deleteSavePoint);
}

// canonical getSprLogWorkSize: see src/gamecore/save/save_data.h (returns uint32_t)

}  // namespace gamecore
