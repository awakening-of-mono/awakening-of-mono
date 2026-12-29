#pragma once

#include <cstdint>
#include "../../kernel/platform/display_adapt_backend.h"
#include "../camera/camera_control_block_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

namespace manager {
inline void scriptIntrSignal(std::uint32_t signalRec);
inline int spriteMenuObjPadChangeHorse();  // sprite/sprite_menu_obj_pad_change_horse.h
}

namespace manager {
inline int SpriteMenuGetLayerNoByHashWithoutErrorCheck(void* obj, std::uint32_t hash);
}

namespace manager {
inline void SetLayoutDisplayFlag(int flag);
}

namespace manager {
inline void UnlockFullScreenEffect();
inline void UnlockBgColor();
}

extern "C" {
void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t mgr, std::uintptr_t hash);
}

namespace gamecore {

enum TitleBonusState : std::int32_t {  // guess
    kTitleBonusOff = 0,                // guess
    kTitleBonusMenu = 1,               // guess
    kTitleBonusMakingChosen = 2,       // guess
    kTitleBonusTrailerChosen = 3,      // guess
    kTitleBonusMakingAlert = 4,        // guess
    kTitleBonusTrailerAlert = 5,       // guess
    kTitleBonusMakingPlay = 6,         // guess
    kTitleBonusTrailerPlay = 7,        // guess
    kTitleBonusMovieOutAlert = 8,      // guess
    kTitleBonusGallery = 9,            // guess
    kTitleBonusGalleryClose = 10,      // guess
};

extern std::uint32_t g_scrIntrDefGameNewStart;

// Exact port of title_newfile (RETAIL GAMECORE 0x401CA0B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1A88 -- clears titlemenu's retail cells 0x4022DC58 / 0x4022DC68
// UPGRADED: mods -- title_newfile is hookable
inline void title_newfile() {
    AOM_MOD_HOOK(title_newfile);
    titleMenuOpen() = 0;
    titlePadOn() = 0;
    setGameHardMode(0);
    ::manager::scriptIntrSignal(g_scrIntrDefGameNewStart);
}

// Exact port of title_newfile_hard (RETAIL GAMECORE 0x401CA0F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1AB8 -- clears titlemenu's retail cells 0x4022DC58 / 0x4022DC68
// UPGRADED: mods -- title_newfile_hard is hookable
inline void title_newfile_hard() {
    AOM_MOD_HOOK(title_newfile_hard);
    titleMenuOpen() = 0;
    titlePadOn() = 0;
    setGameHardMode(1);
    ::manager::scriptIntrSignal(g_scrIntrDefGameNewStart);
}

inline void bootMemoryCardLoadScriptNoBlock(std::uint32_t callback, std::uint32_t loadCheck);

// Exact port of title_loadfile (RETAIL GAMECORE 0x401CA128)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1AE8 -- the held-pad horse choice into checkPointChangeHorse, the
// title's load-busy cell 0x4022DC5C, the end callback 0x401CA3D8 and opflowCompareOptionData as the load check
// UPGRADED: mods -- title_loadfile is hookable
inline void title_loadfile() {
    AOM_MOD_HOOK(title_loadfile);
    namespace nr = ::kernel::name_registry;
    ::checkPointChangeHorse() = ::manager::spriteMenuObjPadChangeHorse();  // checkPointChangeHorse
    titleLoadBusy() = 1;
    bootMemoryCardLoadScriptNoBlock(nr::handleOf(nr::fn::gamecore::titleLoadFileDone),
                                    nr::handleOf(nr::fn::gamecore::opflowCompareOptionData));
}

extern "C" inline void renderClearTimeDigits(float alpha);         // ui/titlemenu.h
inline void OptionMenuStart(uintptr_t menuAnim, uintptr_t work2);  // ui/map_menu.h

inline void scrRun();
inline void titleCoopDrawBegin(std::uint32_t cls);              // ui/title_coop_backend.h
inline void titleCoopDraw(std::uint32_t cls);                   // same
inline void titleVersionBegin();                                // ui/title_version_backend.h
inline void titleVersionDraw(std::uint32_t layer);              // same
inline void menuFadeTitleOptionsOpen();                         // ui/menu_fade_backend.h
inline void menuFadeTitleOptionsDrawBegin(std::uint32_t list);  // same
inline void menuFadeTitleOptionsDrawEnd(std::uint32_t list);    // same
inline void menuFadeTitleOptionsClosed(std::uint32_t list);     // same
// Exact port of title_options (RETAIL GAMECORE 0x401CA168)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1B10 -- keeps drawing the title menu while the options run
// UPGRADED: coop -- the title list keeps its host rows (Co-op, Mods) while Options covers it
// UPGRADED: options_ui -- the title's bottom line stays in the copyright note's place while Options covers the title
// UPGRADED: menu_fade -- the title list fades out before Options fades in, and back in once Options has gone
// UPGRADED: mods -- title_options is hookable
inline void title_options(std::uint64_t menuObj) {
    AOM_MOD_HOOK(title_options, menuObj);
    extern void PauseGame(int pause);
    extern void ReleaseGame(int release);
    namespace pm = ::kernel::ps2mem;
    const std::uintptr_t self = static_cast<std::uintptr_t>(menuObj);
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));
    PauseGame(1);
    // sp+0 (the option script's done flag) and sp+4, in the low-4GB arena: both reach the work block.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(16, 0x10);
    std::int32_t* const frame = reinterpret_cast<std::int32_t*>(s_frame);
    frame[0] = 0;
    frame[1] = 0;
    OptionMenuStart(s_frame, s_frame + 4);
    const std::uint32_t clsAddr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)));
    const std::uint32_t list =
        titleMenuLayer() < 0 ? 0u : cls->layers.addr + static_cast<std::uint32_t>(titleMenuLayer()) * 0x44u;
    menuFadeTitleOptionsOpen();
    while (frame[0] == 0) {
        const std::uintptr_t layerNo = SpriteMenuGetLayerNoByHash(
            self, ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(cell::gamecore::strTitleLogo)));  // "TITLE_LOGO"
        const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(layerNo) * 0x44u;
        renderClearTimeDigits(pm::ps2ptr<::manager::SpriteMenuLayer>(layer)->fade);
        titleVersionBegin();
        menuFadeTitleOptionsDrawBegin(list);
        titleCoopDrawBegin(clsAddr);
        aomcc_spriteMenu_execDraw(cls->drawFunc, static_cast<std::uint32_t>(self));
        titleCoopDraw(clsAddr);
        menuFadeTitleOptionsDrawEnd(list);
        titleVersionDraw(list);
        scrRun();
    }
    menuFadeTitleOptionsClosed(list);
    ReleaseGame(1);
}

// Exact port of title_making (RETAIL GAMECORE 0x401CA228) — all 54 words of the extent
// UPGRADED: no_50hz -- no BONUS_MV_50HZ_IN alert before the movie
// UPGRADED: mods -- title_making is hookable
inline void title_making(std::uint64_t menuObj) {
    AOM_MOD_HOOK(title_making, menuObj);
    void* const obj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(menuObj));  // s0 = a0

    if (::kernel::platform::displaymode() != 1 &&
        ::kernel::platform::DisplayAdaptBackend::showRefreshScreens()) {  // 401ca230 / 401ca244
        int layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
            obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca254 / 401ca260
        if (layerNo != -1) {                                       // 401ca268 / 401ca26c
            layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
                obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca274 / 401ca280
            ::manager::SpriteMenuSetDefaultSelectMenu(                 // 401ca290
                reinterpret_cast<std::uint8_t*>(obj), layerNo, 0u);    //   a2 = 0 @401ca28c

            layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
                obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca298 / 401ca2a4
            ::SpriteMenuSetDispFlag(                                   // 401ca2b4
                static_cast<std::uintptr_t>(menuObj), static_cast<std::uintptr_t>(static_cast<std::uint32_t>(layerNo)),
                1);  //   a2 = 1 @401ca2b8

            layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
                obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca2bc / 401ca2c8
            ::SpriteMenuSetLayer(                                      // 401ca2d4
                static_cast<std::uintptr_t>(menuObj), static_cast<std::uintptr_t>(static_cast<std::uint32_t>(layerNo)));
        }
    }
    titleBonusState() = kTitleBonusMakingChosen;
}

// Exact port of title_traler (RETAIL GAMECORE 0x401CA300) — all 54 words of the function
// UPGRADED: no_50hz -- no BONUS_MV_50HZ_IN alert before the movie
// UPGRADED: mods -- title_traler is hookable
inline void title_traler(std::uint64_t menuObj) {
    AOM_MOD_HOOK(title_traler, menuObj);
    void* const obj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(menuObj));  // s0 = a0

    if (::kernel::platform::displaymode() != 1 &&
        ::kernel::platform::DisplayAdaptBackend::showRefreshScreens()) {  // 401ca308 / 401ca31c
        int layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
            obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca32c / 401ca338
        if (layerNo != -1) {                                       // 401ca340 / 401ca344
            layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
                obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca34c / 401ca358
            ::manager::SpriteMenuSetDefaultSelectMenu(                 // 401ca368
                reinterpret_cast<std::uint8_t*>(obj), layerNo, 0u);    //   a2 = 0 @401ca364

            layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
                obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca370 / 401ca37c
            ::SpriteMenuSetDispFlag(                                   // 401ca38c
                static_cast<std::uintptr_t>(menuObj), static_cast<std::uintptr_t>(static_cast<std::uint32_t>(layerNo)),
                1);  //   a2 = 1 @401ca390

            layerNo = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
                obj, ::kernel::MakeStrHashValue("BONUS_MV_50HZ_IN"));  // 401ca394 / 401ca3a0
            ::SpriteMenuSetLayer(                                      // 401ca3ac
                static_cast<std::uintptr_t>(menuObj), static_cast<std::uintptr_t>(static_cast<std::uint32_t>(layerNo)));
        }
    }
    titleBonusState() = kTitleBonusTrailerChosen;
}

void CAM_get_camera_position_by_look_at(float, float*, const float*, const float*);

inline void CAM_get_camera_position_by_look_at(float, float*, const float*, const float*);
// Exact port of applyDebugCameraVelocity (RETAIL GAMECORE 0x401E7488)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C8B78 -- pitch limits 0x3FBDE44C -> 0x3FBDE44E
// UPGRADED: mods -- applyDebugCameraVelocity is hookable
inline void applyDebugCameraVelocity(::gamecore::CameraControlBlock* camWork) {
    AOM_MOD_HOOK(applyDebugCameraVelocity, camWork);
    constexpr float CONST_0x3E999999 = 0.29999998f;
    constexpr float CONST_1_0 = 1.0f;
    constexpr float kDebugCamPitchMax = 0x1.7bc89cp+0f;   // 0x3FBDE44E
    constexpr float kDebugCamPitchMin = -0x1.7bc89cp+0f;  // 0xBFBDE44E

    ::gamecore::CameraControlBlock* data = camWork;
    uint8_t* camData1 = reinterpret_cast<std::uint8_t*>(&data->camData[1]);
    uint8_t* camDir = reinterpret_cast<uint8_t*>(&data->camData[1].direction[0]);

    // 401c8b8c/401c8b94: sect=5 symBase 0x40208df0 + addend 0x1b80 = the frame-delta float at
    // 0x4020A970. The old `*(float*)0x40100000` was the unapplied bare-module-base operand.
    float globalParam = cameraFrameDelta();
    float modeTime = data->modeTime;
    float elapsed = modeTime + globalParam;  // 401c8bc8 add.s f12,f0,f12

    int stackFlags[2] = {0, 0};  // 401c8bcc / 401c8bd4 sw zero,0(sp)/4(sp)

    // 401c8bd0: f12 = above, f13 = 0.0f (401c8bb4 mtc1 zero,f13), f14 = 0x3E999999.
    float result = ::manager::GAMEUTIL_get_dist_ratio(elapsed, 0.0f, CONST_0x3E999999);
    float speedScale = CONST_1_0 - result;  // 401c8bdc sub.s f20,f20,f0 (f20 was 1.0f)

    float valA = speedScale * data->modeEnterYawSpeed;    // 401c8bf0
    float valB = speedScale * data->modeEnterPitchSpeed;  // 401c8bf4

    float yawStep = valA * globalParam;   // 401c8bfc
    float curYaw = data->camData[1].yaw;  // 401c8bec
    float res1 = ::manager::GAMEUTIL_increase_yaw(curYaw, yawStep, &stackFlags[0]);
    data->camData[1].yaw = res1;  // 401c8c04

    float pitchStep = valB * globalParam;     // 401c8c30
    float curPitch = data->camData[1].pitch;  // 401c8c00
    float res2 = ::manager::GAMEUTIL_increase_pitch(curPitch, pitchStep, kDebugCamPitchMax, kDebugCamPitchMin,
                                                    &stackFlags[1], 0);
    data->camData[1].pitch = res2;  // 401c8c44 (delay slot, always)

    if (stackFlags[0] != 0 || stackFlags[1] != 0) {
        // 401c8c54: a0 = s3, f12 = the yaw just stored at s1+0x30, f13 = the pitch result.
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(camDir), data->camData[1].yaw,
                                                       res2);
        // 401c8c68: f12 = *(float*)(s1+0x38) = *(p+0xD8), a0 = s1, a1 = s3, a2 = p+0xB0.
        CAM_get_camera_position_by_look_at(data->camData[1].distance, reinterpret_cast<float*>(camData1),
                                           reinterpret_cast<const float*>(camDir), &data->camData[1].lookAt[0]);
    }
}

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);                  // 0x402972F8
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t mgr, std::uintptr_t hash);  // 0x402979F0
void SpriteMenuSetDispFlag(std::uintptr_t mgr, std::uintptr_t layer, int enable);    // 0x40297398
void SpriteMenuSetLayer(std::uintptr_t mgr, std::uintptr_t newLayer);                // 0x40297780
}

// Exact port of title_bonus (RETAIL GAMECORE 0x401C8CC8)
// UPGRADED: no_50hz -- no TITLE_BONUS_ALERT (the 50 Hz note) over the list
// UPGRADED: mods -- title_bonus is hookable
// UNRECOVERABLE: whether v0 is a RETURN VALUE.  0x401C8DD8 sets v0 and 0x401C8DE8 stores it in the
// state cell; it is then still live across `jr ra`.  title_bonus has no call site in the three
// modules: NICO resolves it by name hash at runtime.  CHOICE: `void`, as the sibling title_* NICO
// entries (title_newfile, title_newfile_hard) and SpriteMenuSetLayer, which leaves v0 the same way.
//
// The state cell set here is read by the state machine at 0x401C8DF8, which jumps through a
// 10-entry table, so writing 1 arms its state 1.
inline void title_bonus(std::uintptr_t ctx) {
    AOM_MOD_HOOK(title_bonus, ctx);
    // 401c8cdc / 401c8ce0 / 401c8ce4 -- s1 = the incoming object, s0 = its sprite-menu class.
    const std::uintptr_t self = ctx;         // s1
    ::manager::SpriteMenuClass* menuClass =  // s0
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(ctx))));

    // 401c8ce8/401c8cec  lui v0,0x4023 ; addiu s2,v0,12616 -> 0x40230000 + 0x3148 = 0x40233148,
    // which reads "TITLE_LAYOUT3" in the retail image.
    const char* const kStrTitleLayout3 =  // s2
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleLayout3));
    // 401c8d2c/401c8d34  lui s0,0x4023 ; addiu s0,s0,12648 -> 0x40230000 + 0x3168 = 0x40233168,
    // which reads "TITLE_BONUS_ALERT".
    const char* const kStrTitleBonusAlert =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleBonusAlert));

    const std::uintptr_t layoutHash0 = static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLayout3));
    const std::uintptr_t layoutLayerRaw = SpriteMenuGetLayerNoByHash(self, layoutHash0);
    const std::int32_t layoutLayer = static_cast<std::int32_t>(static_cast<std::uint32_t>(layoutLayerRaw));

    std::uint8_t* layerArray =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(menuClass->layers.addr));
    // 401c8d08/10/18/20: ((no<<4) + no) << 2 = no*68, the retail layer-slot stride.
    std::uint8_t* layoutSlot = layerArray + static_cast<std::intptr_t>(layoutLayer) * 68;
    // 401c8d28 lw v0,56(v1) ; 401c8d38 and v0,v0,a1 ; 401c8d3c sw v0,56(v1).
    // a1 = 0xFFE007FF (401c8d0c lui 0xffe0 / 401c8d14 ori 0x07ff), i.e. clear bits 11..20 of the
    // slot's +0x38 flags word and leave every other bit alone.
    reinterpret_cast<::manager::SpriteMenuLayer*>(layoutSlot)->selectFlags &=
        ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift);

    // 401c8d44 (delay slot of the jal) lw a1,-9116(a3) -> 0x40230000 - 0x239C = 0x4022DC64.
    // `lw` sign-extends into the 64-bit argument register, so narrow-then-widen signed.
    const std::int32_t savedLayer = titleMenuLayer();
    // 401c8d24 a0 = s1 ; 401c8d30 a2 = 0 ; 401c8d40 jal SpriteMenuSetDispFlag
    SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(savedLayer)), 0);

    // 401c8d48..401c8d58: hash "TITLE_BONUS_ALERT" and look the layer up WITHOUT the error check.
    const std::int32_t alertLayer = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
        reinterpret_cast<void*>(self), ::kernel::MakeStrHashValue(kStrTitleBonusAlert));
    // 401c8d5c/401c8d60 addiu v1,zero,-1 ; beq v0,v1 -> the whole block is skipped when the alert
    // layer does not exist.
    if (alertLayer != -1 && ::kernel::platform::DisplayAdaptBackend::showRefreshScreens()) {
        const std::int32_t alertLayerAgain = ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
            reinterpret_cast<void*>(self), ::kernel::MakeStrHashValue(kStrTitleBonusAlert));
        SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(alertLayerAgain)), 1);
    }

    // 401c8d8c..401c8dac: re-hash "TITLE_LAYOUT3", re-look-up, and show the layer (a2 = 1).
    const std::uintptr_t layoutHash1 = static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLayout3));
    const std::uintptr_t layoutLayer1 = SpriteMenuGetLayerNoByHash(self, layoutHash1);
    SpriteMenuSetDispFlag(self, layoutLayer1, 1);

    // 401c8db0..401c8dcc: a THIRD hash + lookup of the same name, then select the layer.
    const std::uintptr_t layoutHash2 = static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLayout3));
    const std::uintptr_t layoutLayer2 = SpriteMenuGetLayerNoByHash(self, layoutHash2);
    SpriteMenuSetLayer(self, layoutLayer2);

    // 401c8dd0/401c8dd8/401c8de8: *(s32*)(0x40230000 - 0x2394) = 1 -- arm state 1 of the title
    // bonus state machine.  The store is scheduled among the `ld` restores; it is the last thing
    // the function does.
    titleBonusState() = kTitleBonusMenu;
}

extern std::uint32_t g_adpcmSeqSavePoint;

void bgmStop(void* bgmStreamPtr, std::int32_t* callback, float fadeTime);

inline void scrRun();
inline std::uint32_t bgmAutoStart(std::uint32_t voiceSetup, std::uint32_t attr, std::uint64_t hook,
                                  std::uint32_t hookArg);
inline void bgmStop(void* bgmStreamPtr, std::int32_t* callback, float fadeTime);
// Exact port of title_gallery (RETAIL GAMECORE 0x401C8928)
// UPGRADED: gallery_classic -- off: the title BGM keeps playing and no gallery BGM starts (its cell holds 0)
// UPGRADED: mods -- title_gallery is hookable
inline void title_gallery(std::uintptr_t ctx) {
    AOM_MOD_HOOK(title_gallery, ctx);
    extern void PauseGame(int pause);

    const std::uintptr_t self = ctx;
    const bool classic = ::kernel::platform::galleryClassic();

    // The three resident .rodata names, from the sect-8 relocation truetargets; each string was
    // read back out of retail/GAMECORE_relocated.bin at that address.
    const char* const kStrTitleLogo =  // 401c897c/8984
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleLogo));
    const char* const kStrTitleLayout3 =  // 401c89a4/89ac
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleLayout3));
    const char* const kStrTitleGallery =  // 401c894c/8978 (s0)
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleGallery));

    if (classic)
        bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::titleBgm())), nullptr, 3.0f);

    // 401c8980..401c899c  hide "TITLE_LOGO"
    SpriteMenuSetDispFlag(
        self, SpriteMenuGetLayerNoByHash(self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLogo))),
        0);
    // 401c89a8..401c89c4  hide "TITLE_LAYOUT3"
    SpriteMenuSetDispFlag(
        self,
        SpriteMenuGetLayerNoByHash(self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLayout3))), 0);
    // 401c89cc..401c89e8  show "TITLE_GALLERY" (a2 = 1)
    SpriteMenuSetDispFlag(
        self,
        SpriteMenuGetLayerNoByHash(self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleGallery))), 1);
    // 401c89f0..401c8a08  re-hash and re-look-up the SAME name, then select the layer.  Both the
    // hash and the lookup are real calls in the binary, so they are reproduced, not folded.
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(
                                 self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleGallery))));

    // 401c8a14/8a1c/8a20: v0 = 9 is stored in the JAL's delay slot, so the state cell is armed
    // BEFORE PauseGame runs.  0x4022DC6C is the title-bonus state cell title_bonus documents.
    titleBonusState() = kTitleBonusGallery;
    PauseGame(1);  // 401c8a18/8a1c

    // 401c8a40..401c8a54, in the binary's own order.
    titleGalleryPictureShown() = 0;                             // 401c8a40
    reinterpret_cast<std::int32_t&>(titleGalleryTimer()) = 0;   // 401c8a44
    reinterpret_cast<std::int32_t&>(titleGalleryCursor()) = 0;  // 401c8a48
    titleGalleryCaptionShown() = 1;                             // 401c8a4c
    titleGalleryClassicToggle() = 0;                            // 401c8a54

    // 401c8a3c/8a50: v1 = (0x40230000 - 0x2378) + 12 = 0x4022DC94, i.e. record0 + 0x0C.
    // 401c8a58 a1 = 0xdead ; 401c8a5c a0 = 0 ; the loop runs for a0 = 1..33 (401c8a68 sltiu 33).
    TitleGalleryRecord* rec = titleGalleryRecords();
    for (std::int32_t n = 0; n < 33; ++n) {
        rec->moduleObj = 0;        // 401c8a64
        rec->loadBuffer = 0;       // 401c8a6c
        rec->alpha = 0;            // 401c8a70
        rec->loadStatus = 0xdead;  // 401c8a74
        ++rec;                     // 401c8a7c
    }

    // 401c8a80/84/88: the load window is [cur-1, cur+1] around *(s32*)0x4022DC70, which the clear
    // above just set to 0.
    const std::int32_t cur = reinterpret_cast<std::int32_t&>(titleGalleryCursor());
    const std::int32_t hi = cur + 1;                             // 401c8a84 (s5)
    std::int32_t idx = cur - 1;                                  // 401c8a88 (s2)
    if (!(hi < idx)) {                                           // 401c8a8c/90
        TitleGalleryRecord* const recs = titleGalleryRecords();  // 401c8ac0, 401c8a9c, 401c8aa8
        // 401c8a98/aa0/aa4: s1 = ((idx << 2) + idx) << 2 = idx * 20.
        std::int32_t recIdx = idx;  // (s1 / 20)
        for (;;) {
            const bool inTable = (static_cast<std::uint32_t>(idx) < 33u);
            ++idx;  // 401c8ab8
            if (inTable) {
                std::int32_t* const bufSlot = &recs[recIdx].loadBuffer;  // 401c8abc (s3)
                std::uint16_t* const fileId = &recs[recIdx].fileIndex;   // 401c8acc (s4)
                if (*bufSlot == 0) {                                     // 401c8ac4/ac8
                    const std::int32_t size = ::manager::sheetFsGetDirectFileSize(static_cast<std::int32_t>(*fileId));
                    // 401c8ad8 a1 = 16 ; 401c8ae0 jal iosMallocInGarbagePtn ; delay a0 = size.
                    void* const buf = ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 16);
                    *bufSlot = static_cast<std::int32_t>(  // 401c8aec
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buf)));
                    // 401c8ae8 a1 = 0 ; 401c8af0 a2 = buf ; 401c8af4 a3 = size ;
                    // 401c8af8 t0 = &record word0C ; 401c8afc jal ; delay RE-LOADS lhu 0(s4).
                    ::manager::sheetMgrDirectFileLoad(
                        static_cast<std::int32_t>(*fileId), 0, buf, size,
                        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&recs[recIdx].loadStatus)));
                }
            }
            ++recIdx;        // 401c8b0c
            if (hi < idx) {  // 401c8b04/08
                break;
            }
        }
    }

    ::kernel::platform::soundDspEffectSetDepth(60);  // 401c8b10/b14

    // 401c8b1c jumps PAST the scrRun call into the test, so the first bgmAutoStart happens with
    // no yield; 401c8b44's `beq v0,zero` loops back to scrRun, and 401c8b48 (a plain-branch delay
    // slot) stores the handle on EVERY pass, including the failing ones.
    if (!classic) {
        titleGalleryHandle() = 0;
        return;
    }
    for (;;) {
        const std::uint32_t handle = bgmAutoStart(g_adpcmSeqSavePoint, 0, 0, 0);  // 401c8b30..b3c
        // .bss +0x1942C (HI16 0x20000 + LO16 -0x6BD4): the gallery BGM handle, read back only at 0x401C8BDC.
        titleGalleryHandle() = handle;  // 401c8b48
        if (handle != 0u) {             // 401c8b44
            break;
        }
        scrRun();  // 401c8b28
    }
}

extern std::uint32_t g_adpcmSeqMountLakeAmb13;

inline void scrRun();
inline std::uint32_t bgmAutoStart(std::uint32_t voiceSetup, std::uint32_t attr, std::uint64_t hook,
                                  std::uint32_t hookArg);
inline void bgmStop(void* bgmStreamPtr, std::int32_t* callback, float fadeTime);
// Exact port of title_gallery_end_request (RETAIL GAMECORE 0x401C8B80)
// UPGRADED: gallery_classic -- no gallery BGM was started (cell 0): the title BGM is neither restarted nor stopped
// UPGRADED: mods -- title_gallery_end_request is hookable
inline void title_gallery_end_request(std::uintptr_t ctx) {
    AOM_MOD_HOOK(title_gallery_end_request, ctx);
    const std::uintptr_t self = ctx;  // 401c8b88

    // Decided by the cell, not the setting, so changing it inside the gallery still ends it right.
    if (titleGalleryHandle() != 0u) {
        // 401c8b9c jumps PAST the scrRun call into the test, so the first bgmAutoStart happens with
        // no yield; 401c8bc4's `beq v0,zero` loops back to scrRun, and 401c8bc8 (a plain-branch delay
        // slot) stores the handle into `titleBgm` on EVERY pass, including the failing ones.
        for (;;) {
            const std::uint32_t handle =  // 401c8bb0..bc0
                bgmAutoStart(g_adpcmSeqMountLakeAmb13, 0, 0, 0);
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(  // 401c8bc8
                static_cast<std::uint32_t>(cell::gamecore::titleBgm)) = handle;
            if (handle != 0u) {  // 401c8bc4
                break;
            }
            scrRun();  // 401c8ba8
        }

        bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(titleGalleryHandle())), nullptr, 1.3f);
    }

    // ROOT-QUALIFIED through platform, the same nesting title_gallery above honours.
    ::kernel::platform::soundDspEffectSetDepth(60);  // 401c8bec/bf0

    // The three resident .rodata names, from the sect-8 relocation truetargets; each string was
    // read back out of retail/GAMECORE_relocated.bin at that address.  s0 holds TITLE_LAYOUT3
    // from 0x401C8BE8/0x401C8C00 and is reused by the last two lookups.
    const char* const kStrTitleLogo =  // 401c8bf4/bf8
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleLogo));
    const char* const kStrTitleLayout3 =  // 401c8be8/c00
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleLayout3));
    const char* const kStrTitleGallery =  // 401c8c20/c28
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTitleGallery));

    // 401c8bfc..401c8c1c  show "TITLE_LOGO" (a2 = 1)
    SpriteMenuSetDispFlag(
        self, SpriteMenuGetLayerNoByHash(self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLogo))),
        1);
    // 401c8c24..401c8c44  hide "TITLE_GALLERY" (a2 = 0)
    SpriteMenuSetDispFlag(
        self,
        SpriteMenuGetLayerNoByHash(self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleGallery))), 0);
    // 401c8c48..401c8c68  show "TITLE_LAYOUT3" (a2 = 1)
    SpriteMenuSetDispFlag(
        self,
        SpriteMenuGetLayerNoByHash(self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLayout3))), 1);
    // 401c8c6c..401c8c88  re-hash and re-look-up the SAME name, then select the layer.  Both the
    // hash and the lookup are real calls in the binary, so they are reproduced, not folded.
    SpriteMenuSetLayer(self, SpriteMenuGetLayerNoByHash(
                                 self, static_cast<std::uintptr_t>(::kernel::MakeStrHashValue(kStrTitleLayout3))));

    ::manager::SetLayoutDisplayFlag(1);   // 401c8c8c/c90
    ::manager::UnlockFullScreenEffect();  // 401c8c94
    ::manager::UnlockBgColor();           // 401c8c9c

    // 401c8ca4/cac/cbc: the same title-bonus state cell title_gallery arms with 9 and title_bonus
    // with 1.  The store sits after the register restores but before the `jr ra`.
    titleBonusState() = kTitleBonusGalleryClose;
}

}  // namespace gamecore
