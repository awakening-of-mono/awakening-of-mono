#pragma once
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "../boot/boot_sprite_menu_create.h"              // kernel pad types
#include "../gameflow/st_opflow_script_thread_entries.h"  // gamecore::initScriptAndSetFlag (selector setter)
#include "title_menu_items.h"                             // gamecore::title_newfile
#include "../../kernel/platform/display_adapt_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../kernel/render/gs_hw_fields.h"
#include "scr_sprite_param_struct.h"
#include "../../manager/tex/nto_header_struct.h"

namespace gamecore {

// ---- canonical in-TU leaves used by titlemenu (declared so this header is self-sufficient) ----
void ScrSpriteParamSetup(void* frame, void* work);                       // gamecore (0x401a7148)
void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* mode);  // gamecore (0x401a7180)
void scrRun();                                                           // 0x40187200
inline int32_t _optionWorkChk(int32_t index);
inline void fadeIn(float speed, int wait, int releaseGame);
inline void fadeOut(float duration, int wait, int releaseGame);
inline int32_t fadeCheck();
inline void gameModeSet(int bits);
inline void gameModeCls(int bits);
void PauseGame(int bits);
void ReleaseGame(int bits);
inline int bgmStandby(std::uint32_t voiceSetup, std::uint32_t attr, std::uint32_t hook, std::uint32_t hookArg);
inline void bgmPlay(float vol, char* bgmWork);
inline float getFadeValue();
extern std::uint32_t g_adpcmSeqMountLakeAmb13;
extern "C" int32_t sheetFsLanguageCode;

}  // namespace gamecore
void graphFrameBufferReInitializeRequest(int param);
namespace manager {
inline std::uint8_t* SpriteMenuGetPartsParamByHashStr(std::uint8_t* menuObjPtr, const char* layerName,
                                                      const char* partsName);
inline int32_t mcGetInfo(int32_t port, int32_t slot);
inline int32_t mcGetMainDataInfo(int32_t port, int32_t slot, int32_t infoPtr);
inline int32_t mcGetLastSaveGameDataIndex(int32_t mcInfo);
inline int32_t mcGetGameClearFlag();
inline void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);
inline std::uint32_t SpriteMenuIsFadeCheckAllLayer(std::uint8_t* obj);
inline std::uint32_t SpriteMenuGetMenuIdByHash(std::uint8_t* obj, int layerHash, int partsHash);
inline void SpriteMenuSetDefaultSelectMenu(std::uint8_t* obj, int layerIdx, std::uint32_t menuId);
inline std::uint32_t SpriteMenuGetLayerByHash(std::uint8_t* obj, std::uint32_t hash);
inline void mpegStart(int32_t movieId, int32_t audioStream);
inline int32_t mpegChkPlaying(int32_t callbackPtr);
inline void SetAndLockBgColor(int32_t r, int32_t g, int32_t b);
inline void LockFullScreenEffect();
}  // namespace manager
namespace kernel {
uint32_t MakeStrHashValue(const char* s);
}

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);                  // 0x4028E148
void SpriteMenuSetDispFlag(std::uintptr_t mgr, std::uintptr_t layer, int en);        // 0x4028E1E8
void SpriteMenuSetLayer(std::uintptr_t mgr, std::uintptr_t newLayer);                // 0x4028E450 (VOID)
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t mgr, std::uintptr_t hash);  // ..GetLayerNoByHash
int SpriteMenuIsFadeCheckLayer(void* mgr, std::uintptr_t layer);
}
namespace manager {}

namespace gamecore {

extern "C" {

// Exact port of renderClearTimeDigits (RETAIL GAMECORE 0x401C8190)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B17A0 -- the half extents come from the draw screen size
// UPGRADED: mods -- renderClearTimeDigits is hookable
inline void renderClearTimeDigits(float alpha) {
    AOM_MOD_HOOK(renderClearTimeDigits, alpha);
    const int32_t alphaFixed = static_cast<int32_t>(alpha * 64.0f);
    const int64_t zField = static_cast<int64_t>(0xFFFE524F00000000ULL);

    int32_t halfW = -::kernel::getDrawScreenWidth();
    halfW = halfW + static_cast<int32_t>(static_cast<uint32_t>(halfW) >> 31);
    int32_t halfH = -::kernel::getDrawScreenHeight();
    halfH = halfH + static_cast<int32_t>(static_cast<uint32_t>(halfH) >> 31);

    ::kernel::iosDlPushLayer(25);
    ::kernel::gsRegBegin();
    halfH = halfH >> 1;
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    const int64_t alphaField = static_cast<int64_t>(alphaFixed) << 24;
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 76);
    halfW = halfW >> 1;

    const int64_t qField = static_cast<int64_t>(0xFE00ULL << 46);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, alphaField | qField);
    const int32_t yTop = (halfH + 2048) << 4;
    const int32_t xLeft = (halfW + 2048) << 4;
    const int32_t xRight = (-halfW + 2048) << 4;
    const int32_t yBottom = (halfH + 2176) << 4;
    const int64_t yTop64 = static_cast<int64_t>(yTop) << 16;
    const int64_t yBottom64 = static_cast<int64_t>(yBottom) << 16;
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(xLeft) | yTop64 | zField);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(xRight) | yTop64 | zField);
    // The bottom edge has alpha 0: the band fades out downwards.
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, qField);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(xLeft) | yBottom64 | zField);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(xRight) | yBottom64 | zField);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

}  // extern "C"

// Exact port of titleGalleryPollLoads (RETAIL GAMECORE 0x401C82F8)
// Name invented: not in the binary
// UPGRADED: mods -- titleGalleryPollLoads is hookable
// The 33 gallery records at 0x4022DC88, stride 20: +0 file id (u16), +4 module object, +8 file
// buffer, +0xC load status, +0x10 alpha. Returns how many buffers are still loading.
inline int32_t titleGalleryPollLoads() {
    AOM_MOD_HOOK(titleGalleryPollLoads);
    namespace pm = ::kernel::ps2mem;
    int32_t pending = 0;
    TitleGalleryRecord* rec = titleGalleryRecords();
    for (int32_t i = 0; i < 33; ++i, ++rec) {
        const std::uint32_t buf = static_cast<std::uint32_t>(rec->loadBuffer);
        if (buf == 0)
            continue;
        std::uint32_t status = rec->loadStatus;
        if (status - 0xDEAFu < 2u) {
            const int32_t obj = ::kernel::isysCreateModuleObjExisted(static_cast<int32_t>(buf), 0,
                                                                     static_cast<int32_t>(::kernel::rootPtn), 1, 0, 1,
                                                                     static_cast<int32_t>(::kernel::rootPtn));
            rec->loadStatus = 0xDEADu;
            rec->moduleObj = obj;
            status = 0xDEADu;
        }
        if (status != 0xDEADu)
            ++pending;
    }
    return pending;
}

// Exact port of titleGalleryDrawBackdrop (RETAIL GAMECORE 0x401C83D0)
// Name invented: not in the binary
// UPGRADED: mods -- titleGalleryDrawBackdrop is hookable
inline void titleGalleryDrawBackdrop(int32_t alpha) {
    AOM_MOD_HOOK(titleGalleryDrawBackdrop, alpha);
    ::kernel::iosDlPushLayer(25);
    const int32_t w = ::kernel::getDrawScreenWidth();
    const int32_t h = ::kernel::getDrawScreenHeight();
    int32_t nw = -w;
    int32_t nh = -h;
    nw = (nw + static_cast<int32_t>(static_cast<std::uint32_t>(nw) >> 31)) >> 1;
    nh = (nh + static_cast<int32_t>(static_cast<std::uint32_t>(nh) >> 31)) >> 1;
    const int32_t rect[4] = {nw << 4, nh << 4, w << 4, h << 4};
    int32_t rgba[4];
    std::memset(rgba, 0, sizeof(rgba));
    ::kernel::gsRegBegin();
    rgba[3] = alpha;
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::spriteNoTexFast(rect[0], rect[1], rect[2], rect[3], 0x00FFFFFF, rgba, 1);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of titleGalleryDrawPicture (RETAIL GAMECORE 0x401C84D8)
// Name invented: not in the binary
// UPGRADED: mods -- titleGalleryDrawPicture is hookable
// Uploads the record's 512x512 PSMT8 picture and its CLUT and draws it full screen.
inline void titleGalleryDrawPicture(int32_t idx) {
    AOM_MOD_HOOK(titleGalleryDrawPicture, idx);
    namespace pm = ::kernel::ps2mem;
    const TitleGalleryRecord* const rec = titleGalleryRecords() + idx;
    if (rec->moduleObj == 0)
        return;
    int32_t w = ::kernel::getDrawScreenWidth();
    const int32_t h = ::kernel::getDrawScreenHeight();
    if (_optionWorkChk(2) != 0)
        w = (w * 3) / 4;
    ::kernel::iosDlPushLayer(25);
    const int32_t rgba[4] = {128, 128, 128, rec->alpha};
    int32_t uv[4];
    std::memcpy(uv, pm::ps2ptr<const int32_t>(cell::gamecore::titleGalleryUvRect), sizeof(uv));
    int32_t nw = -w;
    int32_t nh = -h;
    nw = (nw + static_cast<int32_t>(static_cast<std::uint32_t>(nw) >> 31)) >> 1;
    nh = (nh + static_cast<int32_t>(static_cast<std::uint32_t>(nh) >> 31)) >> 1;
    const int32_t x = nw << 4;
    const int32_t y = nh << 4;

    const std::uint32_t tex = pm::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(rec->moduleObj))->entry;
    const ::manager::NtoHeader* const nto = pm::ps2ptr<const ::manager::NtoHeader>(tex);
    const std::uint32_t pixels = tex + nto->pixelOffset;
    const std::uint32_t clut = tex + static_cast<std::uint32_t>(nto->clutOffset);
    const int32_t tbp = ::kernel::getTextureAreaAddressTBP();
    const int32_t cbp = tbp + 1024;
    ::kernel::iosTransTex(static_cast<int32_t>(pixels), tbp, 512, 512, 19);
    ::kernel::iosTransTex(static_cast<int32_t>(clut), cbp, 16, 16, 0);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
    const int64_t tw = ::kernel::getTWH(512);
    const int64_t th = ::kernel::getTWH(512);
    const std::uint64_t tex0 =
        static_cast<std::uint64_t>(
            static_cast<std::uint32_t>(tbp | ((8 << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                              (::kernel::gslm::PSMT8 << ::kernel::gsp1::TEX0_PSM_SHIFT)))) |
        (0x8000ull << 46) | (static_cast<std::uint64_t>(tw) << ::kernel::gsp1::TEX0_TW_SHIFT) | (0x8000ull << 19) |
        (static_cast<std::uint64_t>(th) << ::kernel::gsp1::TEX0_TH_SHIFT) |
        (static_cast<std::uint64_t>(static_cast<int64_t>(cbp)) << ::kernel::gsp1::TEX0_CBP_SHIFT);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(tex0));
    ::kernel::spriteTexFast(x, y, w << 4, h << 4, 0x00FFFFFF, uv, rgba, 1);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

inline void titleVersionBegin();                                            // ui/title_version_backend.h
inline void titleVersionDraw(std::uint32_t layer);                          // same
inline void titleRecordsDrawBegin(std::uint32_t cls);                       // ui/title_records_backend.h
inline void titleRecordsDraw(std::uint32_t cls);                            // same
inline void menuFadeTitleDrawBegin(std::uint32_t self, std::uint32_t cls);  // ui/menu_fade_backend.h
inline void menuFadeTitleDrawEnd();                                         // same

// Sprite-menu class POST / DRAW word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// Exact port of titleBonusPlayMovie (RETAIL GAMECORE 0x401C8728)
// Name invented: not in the binary
// UPGRADED: colossus_records -- Bonus Material's host rows stay drawn through the fade to the movie
// UPGRADED: options_ui -- the title's bottom line stays drawn through it
// UPGRADED: mods -- titleBonusPlayMovie is hookable
// Fades the title out while the menu keeps running, plays the movie, then restarts the title BGM.
inline void titleBonusPlayMovie(int32_t movieId, int32_t audioTrack, std::uint32_t self) {
    AOM_MOD_HOOK(titleBonusPlayMovie, movieId, audioTrack, self);
    namespace pm = ::kernel::ps2mem;
    std::uint32_t* const titleBgm = &::titleBgm();
    bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(*titleBgm)), nullptr, 1.3f);
    fadeOut(1.0f, 0, 0);
    while (fadeCheck() != 0) {
        const std::uint32_t clsAddr =
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)));
        ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(clsAddr);
        aomcc_spriteMenu_execPost(cls->postFunc, self, 0, 0, 0, gcGlobal()->systemDelta);
        titleVersionBegin();
        menuFadeTitleDrawBegin(self, clsAddr);
        titleRecordsDrawBegin(clsAddr);
        aomcc_spriteMenu_execDraw(cls->drawFunc, self);
        titleRecordsDraw(clsAddr);
        menuFadeTitleDrawEnd();
        titleVersionDraw(cls->layers.addr +
                         static_cast<std::uint32_t>(*pm::ps2ptr<int32_t>(cell::gamecore::titleMenuLayer)) * 0x44u);
        scrRun();
    }
    ::kernel::platform::soundDspEffectSetDepth(0);
    gameModeSet(19);
    PauseGame(1);
    ::manager::SetAndLockBgColor(0, 0, 0);
    ::manager::LockFullScreenEffect();
    ::manager::mpegStart(movieId, audioTrack);
    while (::manager::mpegChkPlaying(0) == 0)
        scrRun();
    fadeIn(0.39999998f, 0, 0);  // 0x3ECCCCCC
    while (::manager::mpegChkPlaying(static_cast<int32_t>(
               ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::gameflowMpegCancelChk))) == 1)
        scrRun();
    fadeOut(0.39999998f, 1, 0);
    ::manager::UnlockFullScreenEffect();
    ::manager::UnlockBgColor();
    ReleaseGame(1);
    gameModeCls(19);
    for (;;) {
        *titleBgm = static_cast<std::uint32_t>(bgmStandby(g_adpcmSeqMountLakeAmb13, 0, 0, 0));
        if (*titleBgm != 0)
            break;
        scrRun();
    }
    ::kernel::platform::soundDspEffectSetDepth(60);
    bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<std::uintptr_t>(*titleBgm)));
    fadeIn(1.0f, 0, 0);
}

// Exact port of titleBonusStep (RETAIL GAMECORE 0x401C9578)
// Name invented: not in the binary
// UPGRADED: no_50hz -- no BONUS_MV_50HZ_OUT alert after the movie
// UPGRADED: gallery_classic -- off: the gallery never advances on its own (no slideshow)
// UPGRADED: text_language -- the movie's audio track follows the Options language, not only the booted one
// UPGRADED: mods -- titleBonusStep is hookable
// The per-frame work of title bonus states 6..10 (0x4022DC6C): the two movies, the gallery, its close.
inline void titleBonusStep(std::uint32_t self) {
    AOM_MOD_HOOK(titleBonusStep, self);
    namespace pm = ::kernel::ps2mem;
    auto W = [](std::uint32_t a) -> int32_t& { return *pm::ps2ptr<int32_t>(a); };
    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(str)); };
    auto layerNoEC = [&](std::uint32_t str) {
        return ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(pm::ps2ptr<void>(self), hash(str));
    };
    void* const obj = pm::ps2ptr<void>(self);
    std::uint8_t* const objB = pm::ps2ptr<std::uint8_t>(self);
    const std::uint32_t kMv50In = cell::gamecore::strBonusMv50HzIn;    // "BONUS_MV_50HZ_IN"
    const std::uint32_t kLayout3 = cell::gamecore::strTitleLayout3;    // "TITLE_LAYOUT3"
    const std::uint32_t kGallery = cell::gamecore::strTitleGallery;    // "TITLE_GALLERY"
    const std::uint32_t kMv50Out = cell::gamecore::strBonusMv50HzOut;  // "BONUS_MV_50HZ_OUT"
    const std::uint32_t kState = cell::gamecore::titleBonusState;
    const std::uint32_t kCur = cell::gamecore::titleGalleryCursor;
    auto alpha = [&](int32_t i) -> int32_t& { return titleGalleryRecords()[i].alpha; };

    auto loadWindow = [&]() {
        const int32_t cur = W(kCur);
        for (int32_t i = cur - 1; !(cur + 1 < i); ++i) {
            if (!(static_cast<std::uint32_t>(i) < 33u))
                continue;
            TitleGalleryRecord* const rec = titleGalleryRecords() + i;
            if (rec->loadBuffer != 0)
                continue;
            const int32_t size = ::manager::sheetFsGetDirectFileSize(rec->fileIndex);
            void* const buf = ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 16);
            rec->loadBuffer = static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buf)));
            ::manager::sheetMgrDirectFileLoad(rec->fileIndex, 0, buf, size,
                                              static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&rec->loadStatus)));
        }
    };

    auto afterMovie = [&]() {
        // bss+0x19428: the display mode saved when the movie was chosen.
        if (W(cell::gamecore::savedDisplayMode) != 1 && ::kernel::platform::DisplayAdaptBackend::showRefreshScreens() &&
            layerNoEC(kMv50Out) != -1) {
            ::manager::SpriteMenuSetDefaultSelectMenu(objB, layerNoEC(kMv50Out), 0);
            SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(layerNoEC(kMv50Out))),
                                  1);
            SpriteMenuSetLayer(self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(layerNoEC(kMv50Out))));
            W(kState) = kTitleBonusMovieOutAlert;
            return;
        }
        SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, hash(kLayout3)));
        W(kState) = kTitleBonusMenu;
    };

    switch (W(kState)) {
    case kTitleBonusMakingPlay: {
        if (SpriteMenuIsFadeCheckLayer(
                obj, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(layerNoEC(kMv50In)))) != 0)
            return;
        // (audio track, movie) per language code, the byte pairs at 0x40233120.
        int8_t pairs[10];
        std::memcpy(pairs, pm::ps2ptr<const int8_t>(cell::gamecore::titleBonusMoviePairs), sizeof(pairs));
        const int8_t* const p = pairs + (::kernel::platform::movieLanguageCode(sheetFsLanguageCode) - 1) * 2;
        titleBonusPlayMovie(p[1], p[0], self);
        afterMovie();
        return;
    }
    case kTitleBonusTrailerPlay:
        if (SpriteMenuIsFadeCheckLayer(
                obj, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(layerNoEC(kMv50In)))) != 0)
            return;
        titleBonusPlayMovie(13, 0, self);
        afterMovie();
        return;
    case kTitleBonusMovieOutAlert:
        return;
    case kTitleBonusGallery: {
        bool loaded = titleGalleryPollLoads() == 0;
        if (loaded || W(cell::gamecore::titleGalleryPictureShown) != 0) {
            const int32_t cur = W(kCur);
            int32_t& a = alpha(cur);
            a = W(cell::gamecore::titleGalleryPictureShown) == 0 ? a + 4 : a + 8;
            if (a >= 128) {
                a = 128;
                for (int32_t i = 0; i < 33; ++i)
                    if (i != cur)
                        alpha(i) = 0;
            }
        }
        if (titleGalleryPollLoads() == 0 && W(cell::gamecore::titleGalleryPictureShown) != 0) {
            const int32_t cur = W(kCur);
            const float kShown = 128.0f;
            reinterpret_cast<::manager::SpriteMenuPartsParam*>(
                ::manager::SpriteMenuGetPartsParamByHashStr(
                    objB, pm::ps2ptr<const char>(kGallery),
                    pm::ps2ptr<const char>(cell::gamecore::strTitleGalleryBack)))
                ->alpha = cur == 0 ? 0.0f : kShown;
            reinterpret_cast<::manager::SpriteMenuPartsParam*>(
                ::manager::SpriteMenuGetPartsParamByHashStr(
                    objB, pm::ps2ptr<const char>(kGallery),
                    pm::ps2ptr<const char>(cell::gamecore::strTitleGalleryNext)))
                ->alpha = cur == 32 ? 0.0f : kShown;
            reinterpret_cast<::manager::SpriteMenuPartsParam*>(
                ::manager::SpriteMenuGetPartsParamByHashStr(
                    objB, pm::ps2ptr<const char>(kGallery),
                    pm::ps2ptr<const char>(cell::gamecore::strTitleGalleryMenu)))
                ->alpha = kShown;
        } else {
            for (std::uint32_t name : {cell::gamecore::strTitleGalleryBack, cell::gamecore::strTitleGalleryNext,
                                       cell::gamecore::strTitleGalleryMenu})
                reinterpret_cast<int32_t&>(
                    reinterpret_cast<::manager::SpriteMenuPartsParam*>(
                        ::manager::SpriteMenuGetPartsParamByHashStr(objB, pm::ps2ptr<const char>(kGallery),
                                                                    pm::ps2ptr<const char>(name)))
                        ->alpha) = 0;
        }
        if (titleGalleryPollLoads() == 0 && alpha(W(kCur)) == 128 && W(cell::gamecore::titleGalleryPictureShown) == 0) {
            ::manager::SetAndLockBgColor(0, 0, 0);
            ::manager::LockFullScreenEffect();
            ::manager::SetLayoutDisplayFlag(0);
            W(cell::gamecore::titleGalleryPictureShown) = 1;
        }
        if (_optionWorkChk(2) != 0)
            titleGalleryDrawBackdrop(alpha(W(kCur)));
        for (int32_t i = 0; i < 33; ++i) {
            if (i == W(kCur) || alpha(i) <= 0)
                continue;
            titleGalleryDrawPicture(i);
        }
        titleGalleryDrawPicture(W(kCur));
        if (W(cell::gamecore::titleGalleryClassicToggle) == 0 || !::kernel::platform::galleryClassic())
            return;
        // Slideshow: advance every 8 time units of gcGlobalVar+0x170.
        float& timer = titleGalleryTimer();
        timer = timer + gcGlobal()->systemDelta;
        if (!(8.0f < timer))
            return;
        timer = 0.0f;
        W(kCur) = W(kCur) + 1;
        if (!(static_cast<std::uint32_t>(W(kCur)) < 33u))
            W(kCur) = 0;
        {
            const int32_t cur = W(kCur);
            for (int32_t i = 0; i < 33; ++i) {
                if (i >= cur - 1 && !(cur + 1 < i))
                    continue;
                TitleGalleryRecord* const rec = titleGalleryRecords() + i;
                if (rec->moduleObj != 0) {
                    ::kernel::isysRequestDeleteObj(rec->moduleObj);
                    rec->moduleObj = 0;
                    rec->loadBuffer = 0;
                }
            }
        }
        loadWindow();
        return;
    }
    case kTitleBonusGalleryClose: {
        const int32_t cur = W(kCur);
        int32_t& a = alpha(cur);
        a -= 4;
        if (a > 0) {
            if (_optionWorkChk(2) != 0)
                titleGalleryDrawBackdrop(alpha(W(kCur)));
            titleGalleryDrawPicture(W(kCur));
            return;
        }
        W(kState) = kTitleBonusMenu;
        for (int32_t i = 0; i < 33; ++i) {
            TitleGalleryRecord* const rec = titleGalleryRecords() + i;
            if (rec->moduleObj != 0) {
                ::kernel::isysRequestDeleteObj(rec->moduleObj);
                rec->moduleObj = 0;
                rec->loadBuffer = 0;
            }
        }
        ReleaseGame(1);
        return;
    }
    default:
        return;
    }
}

// Exact port of titleMenuPadEvent (RETAIL GAMECORE 0x401C8DF8)
// Name invented: not in the binary
// UPGRADED: no_50hz -- a movie plays in the 59.94 Hz mode, with no 50 Hz alert or note
// UPGRADED: gallery_classic -- off: the gallery's slideshow button (0x200) does nothing
// UPGRADED: mods -- titleMenuPadEvent is hookable
// titlemenu's event callback in the bonus states (0x4022DC6C 1..10); idx is the cursor item.
inline void titleMenuPadEvent(std::uintptr_t selfIn, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    AOM_MOD_HOOK(titleMenuPadEvent, selfIn, work, flags, idx);
    namespace pm = ::kernel::ps2mem;
    const std::uint32_t self = static_cast<std::uint32_t>(selfIn);
    auto W = [](std::uint32_t a) -> int32_t& { return *pm::ps2ptr<int32_t>(a); };
    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(str)); };
    auto layerNoEC = [&](std::uint32_t str) -> std::uintptr_t {
        return static_cast<std::uintptr_t>(static_cast<std::intptr_t>(
            ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(pm::ps2ptr<void>(self), hash(str))));
    };
    auto hideIfPresent = [&](std::uint32_t str) {
        if (static_cast<int32_t>(layerNoEC(str)) != -1)
            SpriteMenuSetDispFlag(self, layerNoEC(str), 0);
    };
    const std::uint32_t kMv50In = cell::gamecore::strBonusMv50HzIn;        // "BONUS_MV_50HZ_IN"
    const std::uint32_t kLayout3 = cell::gamecore::strTitleLayout3;        // "TITLE_LAYOUT3"
    const std::uint32_t kGallery = cell::gamecore::strTitleGallery;        // "TITLE_GALLERY"
    const std::uint32_t kBonusAlert = cell::gamecore::strTitleBonusAlert;  // "TITLE_BONUS_ALERT"
    const std::uint32_t kMv50Out = cell::gamecore::strBonusMv50HzOut;      // "BONUS_MV_50HZ_OUT"
    const std::uint32_t kState = cell::gamecore::titleBonusState;
    const std::uint32_t kCur = cell::gamecore::titleGalleryCursor;
    const std::uint32_t kSavedDisplayMode = cell::gamecore::savedDisplayMode;  // .bss+0x19428
    int& displaymode = ::kernel::platform::getKernelPlatform().vintr.displayMode;

    const int setAspect =
        static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect));
    auto toLayout3 = [&]() {
        SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(self, hash(kLayout3)));
        W(kState) = kTitleBonusMenu;
    };
    auto deleteOutside = [&](int32_t lo, int32_t hi) {
        for (int32_t i = 0; i < 33; ++i) {
            if (!(i < lo) && !(hi < i))
                continue;
            TitleGalleryRecord* const rec = titleGalleryRecords() + i;
            if (rec->moduleObj != 0) {
                ::kernel::isysRequestDeleteObj(rec->moduleObj);
                rec->moduleObj = 0;
                rec->loadBuffer = 0;
            }
        }
    };
    auto loadWindow = [&]() {
        const int32_t cur = W(kCur);
        for (int32_t i = cur - 1; !(cur + 1 < i); ++i) {
            if (!(static_cast<std::uint32_t>(i) < 33u))
                continue;
            TitleGalleryRecord* const rec = titleGalleryRecords() + i;
            if (rec->loadBuffer != 0)
                continue;
            const int32_t size = ::manager::sheetFsGetDirectFileSize(rec->fileIndex);
            void* const buf = ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 16);
            rec->loadBuffer = static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buf)));
            ::manager::sheetMgrDirectFileLoad(rec->fileIndex, 0, buf, size,
                                              static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&rec->loadStatus)));
        }
    };
    // The 50/60 Hz alert before a movie: decide (idx 0) switches to 50 Hz and plays.
    auto movieAlert = [&](int32_t playState) {
        if ((flags & ::manager::kMenuPadDecide) != 0) {
            hideIfPresent(kMv50In);
            if (idx != 0) {
                toLayout3();
                return;
            }
            if (displaymode != 1) {
                displaymode = 1;
                ::graphFrameBufferReInitializeRequest(setAspect);
                scrRun();
            }
            W(kState) = playState;
        } else if ((flags & ::manager::kMenuPadCancel) != 0) {
            hideIfPresent(kMv50In);
            toLayout3();
        }
    };

    switch (W(kState)) {
    case kTitleBonusMenu:
        if ((flags & ::manager::kMenuPadCancel) != 0) {
            SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, hash(kLayout3)), 0);
            hideIfPresent(kBonusAlert);
            SpriteMenuSetDispFlag(
                self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(W(cell::gamecore::titleMenuLayer))), 1);
            SpriteMenuSetLayer(
                self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(W(cell::gamecore::titleMenuLayer))));
            W(kState) = kTitleBonusOff;
        } else if ((flags & ::manager::kMenuPadVertical) != 0) {
            if (static_cast<int32_t>(layerNoEC(kBonusAlert)) == -1)
                return;
            SpriteMenuSetDispFlag(self, layerNoEC(kBonusAlert),
                                  idx < 3 && ::kernel::platform::DisplayAdaptBackend::showRefreshScreens() ? 1 : 0);
        }
        return;
    case kTitleBonusMakingChosen:
    case kTitleBonusTrailerChosen: {
        const int32_t mode = displaymode;
        W(kSavedDisplayMode) = mode;
        const bool alert = mode != 1 && ::kernel::platform::DisplayAdaptBackend::showRefreshScreens();
        W(kState) = alert ? (W(kState) == kTitleBonusMakingChosen ? kTitleBonusMakingAlert : kTitleBonusTrailerAlert)
                          : (W(kState) == kTitleBonusMakingChosen ? kTitleBonusMakingPlay : kTitleBonusTrailerPlay);
        return;
    }
    case kTitleBonusMakingAlert:
        movieAlert(kTitleBonusMakingPlay);
        return;
    case kTitleBonusTrailerAlert:
        movieAlert(kTitleBonusTrailerPlay);
        return;
    case kTitleBonusMovieOutAlert:
        if ((flags & ::manager::kMenuPadDecide) == 0)
            return;
        if (idx == 0 && W(kSavedDisplayMode) != 1) {
            displaymode = 0;
            ::graphFrameBufferReInitializeRequest(setAspect);
            scrRun();
        }
        hideIfPresent(kMv50Out);
        toLayout3();
        return;
    case kTitleBonusGallery: {
        if (titleGalleryPollLoads() != 0 || W(cell::gamecore::titleGalleryPictureShown) == 0)
            return;
        if ((flags & ::manager::kMenuPadRight) != 0) {
            const int32_t cur = W(kCur);
            if (!(static_cast<std::uint32_t>(cur) < 32u))
                return;
            W(kCur) = cur + 1;
            deleteOutside(cur, cur + 2);
            loadWindow();
        } else if ((flags & ::manager::kMenuPadLeft) != 0) {
            const int32_t cur = W(kCur);
            if (cur <= 0)
                return;
            W(kCur) = cur - 1;
            deleteOutside(cur - 2, cur);
            loadWindow();
        } else if ((flags & ::manager::kMenuPadStart) != 0) {
            if (::kernel::platform::galleryClassic())
                W(cell::gamecore::titleGalleryClassicToggle) ^= 1;
        } else if ((flags & ::manager::kMenuPadSelect) != 0) {
            const std::uint32_t layer =
                ::manager::SpriteMenuGetLayerByHash(pm::ps2ptr<std::uint8_t>(self), hash(kGallery));
            W(cell::gamecore::titleGalleryCaptionShown) ^= 1;
            pm::ps2ptr<::manager::SpriteMenuLayer>(layer)->fade =
                W(cell::gamecore::titleGalleryCaptionShown) != 0 ? 1.0f : 0.0f;
        } else if ((flags & ::manager::kMenuPadCancel) != 0) {
            title_gallery_end_request(self);
        }
        return;
    }
    default:
        return;
    }
}

inline void titleCharacterBegin(std::uint32_t self);  // ui/title_character_backend.h
inline bool titleCharacterOpen();
inline void titleCharacterAfterPost(std::uint32_t self, std::uint32_t cls, float dt);
inline void titleCharacterDrawBegin(std::uint32_t cls);
inline void titleCharacterDraw(std::uint32_t cls);
inline void titleCoopBegin(std::uint32_t self);  // ui/title_coop_backend.h
inline void titleCoopAfterPost(std::uint32_t self, std::uint32_t cls, float dt);
inline void titleCoopDrawBegin(std::uint32_t cls);
inline void titleCoopDraw(std::uint32_t cls);
inline bool titleExtraPageOpen();
inline void titleRecordsBegin(std::uint32_t self);  // ui/title_records_backend.h
inline bool titleRecordsOpen();
inline void titleRecordsAfterPost(std::uint32_t self, std::uint32_t cls, float dt);
inline bool titleBossRushResultOpen();  // ui/title_records_backend.h
inline void titleBossRushResultInput();
inline void titleExitAfterPost(std::uint32_t self, std::uint32_t cls);  // ui/title_exit_backend.h
inline void titleExitDraw(std::uint32_t cls);
// Exact port of titlemenu (RETAIL GAMECORE 0x401C9C40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1908 -- card-aware default item, bonus states, retail class slots
// UPGRADED: options_ui -- the title's bottom line (version, author, copyright) drawn in the copyright note's place
// UPGRADED: player_character -- with a character installed, New Game opens a character popup over the list
// UPGRADED: coop -- a Co-op row under Load Game (the list a row taller upwards) opens a co-op New Game / Load Game list
// UPGRADED: mods -- with a mod installed, a Mods row under Co-op opens the Mods page; the menu takes no pad while it is open
// UPGRADED: colossus_records -- a Records row under Bonus Material's Gallery opens the Records page; the menu takes no pad while it is open
// UPGRADED: boss_rush -- a Boss Rush row beside Records once the game is cleared; a finished run's result over the list takes its pad
// UPGRADED: title_exit -- Back on the main list asks whether to exit the game; the menu takes no pad while it is asked
// UPGRADED: menu_fade -- entering or leaving a list, the list going away fades out and the next fades in (drawn only)
// UPGRADED: mods -- titlemenu is hookable
inline void titlemenu(std::uint64_t menuWork) {
    AOM_MOD_HOOK(titlemenu, menuWork);
    namespace pm = ::kernel::ps2mem;
    auto W = [](std::uint32_t a) -> int32_t& { return *pm::ps2ptr<int32_t>(a); };
    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(str)); };
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    const std::uintptr_t cls = reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    // The ScrSpriteParam frame; the bonus callback's work.
    ::gamecore::ScrSpriteParam* const frame =
        reinterpret_cast<::gamecore::ScrSpriteParam*>(::kernel::ps2mem::createPartition(16, 0x10));
    ScrSpriteParamSetup(frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(menuWork)));

    const std::uint32_t kLayout2 = cell::gamecore::strTitleLayout2;  // "TITLE_LAYOUT2"
    const std::uint32_t kLayout = cell::gamecore::strTitleLayout;    // "TITLE_LAYOUT"
    const std::uint32_t kLogo = cell::gamecore::strTitleLogo;        // "TITLE_LOGO"
    const std::uint32_t kLoad = cell::gamecore::strTitleLoad;        // "TITLE_LOAD"
    const std::uint32_t kLoad2 = cell::gamecore::strTitleLoad2;      // "TITLE_LOAD2"
    const std::uint32_t kMenuLayer = cell::gamecore::titleMenuLayer;

    int32_t saveIndex = -1;
    void* const info = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 1736, 16);
    const int32_t infoPtr = static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(info)));
    for (int32_t port = 0; port < 2; ++port) {
        const int32_t st = ::manager::mcGetInfo(port, 0);
        if (st != 0 && st != 2)
            continue;
        if (::manager::mcGetMainDataInfo(port, 0, infoPtr) != 0)
            continue;
        const int32_t idx = ::manager::mcGetLastSaveGameDataIndex(infoPtr);
        if (idx != -1)
            saveIndex = idx;
    }
    ::kernel::iosFree(info);

    W(kMenuLayer) = static_cast<int32_t>(
        SpriteMenuGetLayerNoByHash(self, hash(::manager::mcGetGameClearFlag() != 0 ? kLayout2 : kLayout)));
    W(cell::gamecore::titleMenuOpen) = 1;
    W(cell::gamecore::titlePadOn) = 1;
    W(cell::gamecore::titleLoadBusy) = 0;
    W(cell::gamecore::titleLoadFileDoneFlag) = 0;
    SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(W(kMenuLayer))), 1);
    SpriteMenuSetDispFlag(self, SpriteMenuGetLayerNoByHash(self, hash(kLogo)), 1);
    SpriteMenuSetLayer(self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(W(kMenuLayer))));
    if (saveIndex != -1) {
        std::uint32_t loadId;
        if (W(kMenuLayer) == static_cast<int32_t>(SpriteMenuGetLayerNoByHash(self, hash(kLayout)))) {
            const int32_t h1 = static_cast<int32_t>(hash(kLayout));
            loadId = ::manager::SpriteMenuGetMenuIdByHash(pm::ps2ptr<std::uint8_t>(self), h1,
                                                          static_cast<int32_t>(hash(kLoad)));
        } else {
            const int32_t h1 = static_cast<int32_t>(hash(kLayout2));
            loadId = ::manager::SpriteMenuGetMenuIdByHash(pm::ps2ptr<std::uint8_t>(self), h1,
                                                          static_cast<int32_t>(hash(kLoad2)));
        }
        ::manager::SpriteMenuSetDefaultSelectMenu(pm::ps2ptr<std::uint8_t>(self), W(kMenuLayer), loadId);
    }
    titleCharacterBegin(self);
    titleCoopBegin(self);
    titleRecordsBegin(self);

    auto logoAlpha = [&]() -> float {
        const std::uint32_t layer =
            clsObj->layers.addr + static_cast<std::uint32_t>(SpriteMenuGetLayerNoByHash(self, hash(kLogo))) * 0x44u;
        return pm::ps2ptr<::manager::SpriteMenuLayer>(layer)->fade;
    };
    const std::uint32_t padEvent =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::titleMenuPadEvent);
    const std::uint32_t work = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(frame));
    int32_t* const running = pm::ps2ptr<int32_t>(frame->runCell);
    while (*running != 0) {
        // Pad and ext-ok only on the first pass, and not while the title demo is ending.
        const std::uint32_t flags =
            (W(cell::gamecore::titlePadOn) == 1 && W(cell::gamecore::titleDemoFinishFlag) == 0 &&
             !titleCharacterOpen() && !titleBossRushResultOpen() && !titleExtraPageOpen())
                ? 9u
                : 0u;
        if (W(cell::gamecore::titleLoadBusy) == 0 && getFadeValue() == 0.0f) {
            const float dt = gcGlobal()->systemDelta;
            if (W(cell::gamecore::titleBonusState) == kTitleBonusOff) {
                aomcc_spriteMenu_execPost(clsObj->postFunc, self, flags, 0, 0, dt);
                titleCharacterAfterPost(self, static_cast<std::uint32_t>(cls), dt);
                titleCoopAfterPost(self, static_cast<std::uint32_t>(cls), dt);
                titleBossRushResultInput();
                titleExitAfterPost(self, static_cast<std::uint32_t>(cls));
            } else {
                titleWaitTime() = 30.0f;  // titleWaitTime
                titleBonusStep(self);
                const int32_t st = W(cell::gamecore::titleBonusState);
                const std::uint32_t bonusFlags = titleRecordsOpen()
                                                     ? 0u
                                                     : ((st >= kTitleBonusMakingAlert &&
                                                         (st < kTitleBonusMakingPlay || st == kTitleBonusMovieOutAlert))
                                                            ? 5u
                                                            : 1u);
                aomcc_spriteMenu_execPost(clsObj->postFunc, self, bonusFlags, padEvent, work, gcGlobal()->systemDelta);
                titleRecordsAfterPost(self, static_cast<std::uint32_t>(cls), dt);
            }
        }
        if (W(cell::gamecore::titleLoadFileDoneFlag) == 0) {
            renderClearTimeDigits(logoAlpha());
            titleVersionBegin();
            menuFadeTitleDrawBegin(self, static_cast<std::uint32_t>(cls));
            titleCharacterDrawBegin(static_cast<std::uint32_t>(cls));
            titleCoopDrawBegin(static_cast<std::uint32_t>(cls));
            titleRecordsDrawBegin(static_cast<std::uint32_t>(cls));
            aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
            titleCharacterDraw(static_cast<std::uint32_t>(cls));
            titleCoopDraw(static_cast<std::uint32_t>(cls));
            titleRecordsDraw(static_cast<std::uint32_t>(cls));
            titleExitDraw(static_cast<std::uint32_t>(cls));
            menuFadeTitleDrawEnd();
            titleVersionDraw(clsObj->layers.addr + static_cast<std::uint32_t>(W(kMenuLayer)) * 0x44u);
        }
        scrRun();
    }
    ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(self), 0);
    while (::manager::SpriteMenuIsFadeCheckAllLayer(pm::ps2ptr<std::uint8_t>(self)) != 0) {
        aomcc_spriteMenu_execPost(clsObj->postFunc, self, 0, 0, 0, gcGlobal()->systemDelta);
        renderClearTimeDigits(logoAlpha());
        titleVersionBegin();
        titleCharacterDrawBegin(static_cast<std::uint32_t>(cls));
        titleCoopDrawBegin(static_cast<std::uint32_t>(cls));
        titleRecordsDrawBegin(static_cast<std::uint32_t>(cls));
        aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
        titleCharacterDraw(static_cast<std::uint32_t>(cls));
        titleCoopDraw(static_cast<std::uint32_t>(cls));
        titleRecordsDraw(static_cast<std::uint32_t>(cls));
        titleVersionDraw(clsObj->layers.addr + static_cast<std::uint32_t>(W(kMenuLayer)) * 0x44u);
        scrRun();
    }
    ScrSpriteParamEnd(frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

}  // namespace gamecore

#include "menu_fade_backend.h"
#include "title_version_backend.h"
#include "title_character_backend.h"
#include "title_coop_backend.h"
#include "title_records_backend.h"
#include "title_exit_backend.h"
