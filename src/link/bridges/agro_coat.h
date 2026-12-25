// skins (PC upgrade): Agro's coat chosen by host code and written as
// the game writes it: the omake select bit, gStatOmakeSave, then gStatReloadHorseChara once a reload is safe. A coat
// picked in the gameplay pause goes on under the pause, a rider kept on the new horse.
#pragma once
#include <cstddef>
#include <cstdint>
#include "../../gamecore/horse/horse_type_struct.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include <SDL.h>
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/player/coop_player_backend.h"
#include "../../gamecore/save/checkpoint_save_image_struct.h"
#include "../../gamecore/script/character_work_struct.h"
#include "../../gamecore/ui/skins_record_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/pad/pad_backend.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/save/mc_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/save/mc_main_data_info_struct.h"
#include "../../manager/input/menu_control_button_context_struct.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);
extern "C" inline void RecvCharacterObjMail(int32_t obj);  // gamecore/character/recv_charaobj_mail.h

namespace manager {
inline int32_t ForceAcceptMotion(float dt, uint8_t* cc, int32_t res);  // root_dynamics/motrootdyn_startmotionfall.h
}

namespace gamecore {

inline std::int32_t GAMEUTIL_get_player_obj();  // game_util/gameutil_queries.h
inline std::int32_t GAMEUTIL_get_horse_obj();
inline void gStatReloadHorseChara();  // horse/horse_chara_load.h
inline void gStatOmakeSave();         // horse/horse_parent_checks.h
inline void omakeGetAndSelectSet(int flag_index);
inline void omakeGetAndSelectCls(int flag_index);
inline int _omakeGetFlagChk(std::uint32_t flag);  // gamestat/game_flags.h
inline int32_t gStatGetHorseDemoStageIndex();
inline void nico_ResetPlayerHorseRidingControl(std::uint64_t obj);         // horse/horse_bridle.h
inline void nico_ForceChangePlayerHorseRidingControl(uint64_t playerObj);  // horse/player_horse_riding_control.h
void* GetSCRCharaAIWorkPtr(void* obj);
extern int32_t g_horseStandByFlag;  // horse/horse.h
void PauseGame(int bits);           // boot/game_pause.h
void ReleaseGame(int bits);
inline void scrRun();

namespace agro_coat {

enum class Coat { Normal, Brown, White, Ico };
constexpr int kWhite = 8, kBrown = 9, kIco = 10;

inline bool enabled() {
    return ::kernel::platform::skins();
}

inline int omakeOf(Coat c) {
    return c == Coat::White ? kWhite : c == Coat::Brown ? kBrown : c == Coat::Ico ? kIco : 0;
}

inline const char* nameOf(Coat c) {
    return c == Coat::White ? "white" : c == Coat::Brown ? "brown" : c == Coat::Ico ? "ico" : "normal";
}

// True once the Western Cape watermelon is eaten (aom_skins.dat), the ICO mark's only route with skins on (an ICO save on
// the card unlocks nothing, user 2026-11-11).
// Name invented: not in the binary
inline bool icoMarkUnlockedByRecord() {
#if AOM_DEBUG_TOOLS
    // AOM_SKINS_ICO_UNLOCKED=1 stands in for the record, for testing.
    if (const char* e = std::getenv("AOM_SKINS_ICO_UNLOCKED"); e != nullptr && *e != '\0' && *e != '0')
        return true;
#endif
    return skins_record::watermelonEaten();
}

// Brown and White as spriteMenuObjPadChangeHorse offers them (either / both card-wide Time Attack cells); the ICO mark
// from the unlock record only.
inline bool earned(Coat c) {
    using ::kernel::ps2mem::ps2ptr;
    const bool ta1 = *ps2ptr<std::int32_t>(cell::manager::mcCompleteTimeAttack1) != 0;
    const bool ta2 = *ps2ptr<std::int32_t>(cell::manager::mcCompleteTimeAttack2) != 0;
    switch (c) {
    case Coat::Brown:
        return ta1 || ta2;
    case Coat::White:
        return ta1 && ta2;
    case Coat::Ico:
        return icoMarkUnlockedByRecord();
    default:
        return true;
    }
}

inline bool selectBit(const std::uint8_t* bits, int id) {
    return ((bits[id >> 3] >> (id & 7)) & 1u) != 0;
}

// The coat player 1's select bits hold (the save's), first row first as the horse loaders scan.
inline Coat current() {
    std::uint8_t bits[kCoopSelectSize];
    coopSelectBits(0, bits);
    if (selectBit(bits, kWhite))
        return Coat::White;
    if (selectBit(bits, kBrown))
        return Coat::Brown;
    if (selectBit(bits, kIco))
        return Coat::Ico;
    return Coat::Normal;
}

extern "C" std::uint32_t SH_HorseTypeDEFAULT[10];

// The stage the horse loaders would load now: the first row from 1 whose select bit is set, else row 0.
inline std::int32_t coatStage() {
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t rows = static_cast<std::int32_t>(SH_HorseTypeDEFAULT[3]);
    const std::uint32_t base = SH_HorseTypeDEFAULT[4];
    if (base == 0)
        return 0;
    const ::kernel::platform::coop::Scope owner(0);
    std::uint32_t row = base;
    for (std::int32_t i = 0; i < rows - 1; ++i) {
        const std::uint32_t entry = base + 20u + 20u * static_cast<std::uint32_t>(i);
        if (_omakeSelectFlagChk(ps2ptr<const ::gamecore::HorseType>(entry)->selectFlag) != 0) {
            row = entry;
            break;
        }
    }
    return *ps2ptr<std::int32_t>(row);
}

struct State {
    bool pending = false;  // chosen, not yet written
    Coat want = Coat::Normal;
    bool inPause = false;  // chosen in the gameplay pause: written and put on under it
    bool reload = false;   // written, waiting for a safe reload
    bool busy = false;     // the reload fiber is running
    bool envRead = false;
    std::int32_t settleHorse = 0;  // the new horse, until its start has run
    std::int32_t settleRider = 0;  // the rider put back on it then, or 0
    std::int32_t standByFlag = 0;  // g_horseStandByFlag before the reload, which the new horse's start clears
};
inline State& state() {
    static State s;
    return s;
}

inline bool timeAttack() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gstatTimeAttackMode) != 0;
}

// Free play with a block to write: New Game's omakeStatInit and a load's gStatCheckPointLoad have run, the title and
// its advertise (which borrows select 11..14) are gone: st_opflow ends with gameModeCls(1), and every demo flow
// sets game mode 1 again. No pause bit holds the game either (loads, menus).
inline bool inPlay() {
    using ::kernel::ps2mem::ps2ptr;
    return GAMEUTIL_get_player_obj() != 0 && *ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) == 0 &&
           !timeAttack() && *ps2ptr<std::uint32_t>(cell::gamecore::__gameMode) == 0 && gcGlobal()->pauseGame == 0;
}

// The gameplay pause over free play, where the Skins window's pick is written and put on: the game's own Item menu
// writes omake bits and reloads stages there.
inline bool inPausedPlay() {
    using ::kernel::ps2mem::ps2ptr;
    return GAMEUTIL_get_player_obj() != 0 && *ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) == 0 &&
           !timeAttack() && gcGlobal()->pauseGame != 0;
}

inline bool canWrite() {
    return inPlay() || (state().inPause && inPausedPlay());
}

// The coats the card's saves hold, on every save page: a valid slot's GET or SELECT bit in the omake block of its
// image, as the card file stores it. Read when a popup that lists coats opens (rescanCard), else once.
// Name invented: not in the binary
struct CardCoats {
    bool scanned = false;
    bool held[4] = {};
};
inline CardCoats& cardCoats() {
    static CardCoats c;
    return c;
}

// The main data file's slots: the record at 0x800 + slot * 0x5800 (mcGetMainDataInfoWorker reads it), the image at
// 0xC00 + slot * 0x5800 (gStatMcSave writes it).
constexpr int kCardSlots = 10;
constexpr std::streamoff kSlotPitch = 0x5800, kSlotRecord = 0x800, kSlotImage = 0xC00;

inline void rescanCard() {
    using ::kernel::ps2mem::ps2ptr;
    CardCoats& cc = cardCoats();
    cc = CardCoats{};
    cc.scanned = true;
    const char* const name = ps2ptr<const char>(cell::manager::mcSaveDirName);
    const char* const magic = ps2ptr<const char>(cell::manager::mcStatMagic);
    if (name[0] == '\0')
        return;
    std::vector<std::filesystem::path> cards;
    if (::kernel::platform::pcSaveUiEnabled())
        for (std::int32_t p = 1; p <= ::kernel::mcHostPageCount(); ++p)
            cards.push_back(::kernel::mcHostPageRoot(p));
    else
        cards.push_back(::kernel::mcHostCardBase());
    constexpr std::streamoff kGet = cell::gamecore::omakeGetFlags - cell::gamecore::omakeStat;
    constexpr std::streamoff kSelect = cell::gamecore::omakeSelectFlags - cell::gamecore::omakeStat;
    int saves = 0;
    for (const std::filesystem::path& card : cards) {
        std::ifstream in(card / name / name, std::ios::binary);
        for (int slot = 0; in && slot < kCardSlots; ++slot) {
            ::manager::McGameData rec{};
            std::uint8_t omake[sizeof(OmakeStat)] = {};
            in.seekg(kSlotRecord + kSlotPitch * slot);
            if (!in.read(reinterpret_cast<char*>(&rec), sizeof rec))
                break;
            in.seekg(kSlotImage + kSlotPitch * slot +
                     static_cast<std::streamoff>(offsetof(CheckpointSaveImage, omakeStat)));
            if (!in.read(reinterpret_cast<char*>(omake), sizeof omake))
                break;
            if (rec.valid == 0 || std::strncmp(rec.magic, magic, sizeof rec.magic) != 0 ||
                std::strncmp(rec.magicTail, magic, sizeof rec.magicTail) != 0)
                continue;
            ++saves;
            for (const Coat c : {Coat::Brown, Coat::White, Coat::Ico})
                if (selectBit(omake + kGet, omakeOf(c)) || selectBit(omake + kSelect, omakeOf(c)))
                    cc.held[static_cast<int>(c)] = true;
        }
    }
    if (cc.held[1] || cc.held[2] || cc.held[3])
        SDL_Log("[skins] card coats: %d saves on %zu page(s) hold brown %d, white %d, ico %d", saves, cards.size(),
                cc.held[1], cc.held[2], cc.held[3]);
}

// Name invented: not in the binary
inline bool heldOnCard(Coat c) {
    if (!cardCoats().scanned)
        rescanCard();
    return cardCoats().held[static_cast<int>(c)];
}

// The title and its front end, where no save is in play: no player, or the title menu up outside a Time Attack.
// Name invented: not in the binary
inline bool atTitle() {
    return GAMEUTIL_get_player_obj() == 0 ||
           (*::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) != 0 && !timeAttack());
}

// What the Skins window and the title's popups list and a pick may write: an earned coat, or one the save in play
// holds: its GET bit, which the game sets with the select bit (omakeGetAndSelectSet) and the debug Equipment window's
// Give sets alone, or the coat the horse wears. At the title no save's block is in play, so a coat any save on the
// card holds counts (user 2026-12-22, playtest #103).
inline bool owned(Coat c) {
    if (earned(c))
        return true;
    if (inPlay() || inPausedPlay())
        return _omakeGetFlagChk(static_cast<std::uint32_t>(omakeOf(c))) != 0 || current() == c;
    return atTitle() && heldOnCard(c);
}

// The reload waits for what checkpointRestartSequence guards its own with (game flag 28). A rider is kept.
inline bool reloadSafe() {
    return canWrite() && *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::currentHorseCharaId) != 0 &&
           _gameFlagChk(28) == 0;
}

// The pauseGame bit the swap holds the world with, so no frame runs between the old horse's unload and the rider on
// the new one; the game's callers pass 1 and its readers test the whole word.
constexpr std::uint32_t kHoldBit = 0x80000000u;

// The select bits for `c`, as the held-button toggle leaves them: a coat by omakeGetAndSelectSet (the radio clears
// the others), Normal by omakeGetAndSelectCls of White / Brown and a plain select clear of the ICO mark (the toggle's
// route back from it keeps GET 10).
inline void writeBits(Coat c) {
    if (c != Coat::Normal) {
        omakeGetAndSelectSet(omakeOf(c));
        return;
    }
    for (const int id : {kWhite, kBrown})
        if (_omakeSelectFlagChk(id) != 0)
            omakeGetAndSelectCls(id);
    if (_omakeSelectFlagChk(kIco) != 0)
        _omakeSelectFlagCls(kIco);
}

// Player 2's copies of the coat bits follow player 1's, so a horse reader in either context agrees.
inline void mirrorToSecondPlayer() {
    if (!::kernel::platform::coopOn())
        return;
    const std::uint8_t* live = reinterpret_cast<const std::uint8_t*>(kCoopSelect);
    for (std::uint8_t* copy : {coopRecords()[1].select, coopLoadout()[1].select})
        for (int id = kWhite; id <= 14; ++id) {
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << (id & 7));
            copy[id >> 3] =
                static_cast<std::uint8_t>(selectBit(live, id) ? (copy[id >> 3] | mask) : (copy[id >> 3] & ~mask));
        }
}

inline void write(Coat c) {
    {
        const ::kernel::platform::coop::Scope owner(0);
        writeBits(c);
        gStatOmakeSave();
        mirrorToSecondPlayer();
    }
    SDL_Log("[skins] coat %s written (select 8..10 = %d %d %d), omake block saved to the checkpoint", nameOf(c),
            _omakeSelectFlagChk(kWhite), _omakeSelectFlagChk(kBrown), _omakeSelectFlagChk(kIco));
}

#if AOM_DEBUG_TOOLS
// AOM_SKINS_COAT_TRACE=<frames> (a test tool): one [coat-trace] line every 10 frames for that many frames from each
// swap, or from pad tick AOM_SKINS_COAT_TRACE_AT: the player's riding horse and control mode, the horse's place, motion
// and speed.
// Name invented: not in the binary
inline void traceLine(const char* tag) {
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t player = GAMEUTIL_get_player_obj();
    const std::int32_t horse = GAMEUTIL_get_horse_obj();
    float hp[3] = {0, 0, 0}, pp[3] = {0, 0, 0};
    float speed = 0.0f, frame = 0.0f;
    std::uint32_t anim = 0, mode = 0, hmode = 0;
    int nodes = 0, ctrlBy = 0, standBy = -1, semi = -1, ridingFlag = -1, autoCtrl = -1;
    float neutral = -1.0f;
    if (horse != 0) {
        const ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse)));
        if (cc != nullptr) {
            if (cc->layout.posPtr.addr != 0)
                std::memcpy(hp, ps2ptr<float>(cc->layout.posPtr.addr), 12);
            speed = cc->motionCurrentSpeed;
            anim = cc->animation.curAnimation.addr;
            frame = cc->animation.animationFrame;
            hmode = cc->controlMode;
            nodes = cc->layout.nbNodes;
            ctrlBy = cc->controlledTarget;
        }
        if (const HorseWork* const w =
                static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(horse))));
            w != nullptr) {
            standBy = static_cast<int>(w->standBy);
            semi = w->semiAutomaticCtrl;
            neutral = w->padNeutralTime;
        }
    }
    std::int32_t riding = 0;
    if (player != 0) {
        const ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player)));
        if (cc != nullptr) {
            if (cc->layout.posPtr.addr != 0)
                std::memcpy(pp, ps2ptr<float>(cc->layout.posPtr.addr), 12);
            mode = cc->controlMode;
        }
        riding = nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(player));
        if (const PlayerWork* const w =
                static_cast<const PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(player))));
            w != nullptr) {
            ridingFlag = w->ridingFlag;
            autoCtrl = w->horseAutoControl;
        }
    }
    SDL_Log("[coat-trace] %s tick %u pause 0x%x stage %d horse 0x%08x nodes %d at (%.2f %.2f %.2f) mode 0x%08x anim "
            "0x%08x f %.2f speed %.3f by 0x%08x standby %d semi %d neutral %.2f | player 0x%08x riding 0x%08x flag %d "
            "auto %d mode 0x%08x at (%.2f %.2f %.2f) | standby flag %d ai stop %d",
            tag, ::kernel::pad_backend_detail::tickCount(), static_cast<std::uint32_t>(gcGlobal()->pauseGame),
            *ps2ptr<std::int32_t>(cell::gamecore::currentHorseCharaId), static_cast<std::uint32_t>(horse), nodes, hp[0],
            hp[1], hp[2], hmode, anim, frame, speed, static_cast<std::uint32_t>(ctrlBy), standBy, semi, neutral,
            static_cast<std::uint32_t>(player), static_cast<std::uint32_t>(riding), ridingFlag, autoCtrl, mode, pp[0],
            pp[1], pp[2], g_horseStandByFlag, ::horseAIStopFlag());
}

inline int& traceLeft() {
    static int n = 0;
    return n;
}

inline void traceStart() {
    const char* e = std::getenv("AOM_SKINS_COAT_TRACE");
    if (e != nullptr && *e != '\0')
        traceLeft() = std::atoi(e);
}
#endif

// The new horse has run its start (nico_horseRStart), whose last step installs charaAIActionDecision as its control
// bypass; its bridle is hooked to its AI work by the bridle's script. Character scripts sleep while pauseGame is set,
// so a horse loaded under the pause starts on the first frame after it.
inline bool horseStarted(std::int32_t horse, bool& bridle) {
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse)));
    const HorseWork* const work =
        static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(horse))));
    bridle = work != nullptr && work->bridleObj.addr != 0;
    return cc != nullptr && cc->controlBypassFunc != 0 && work != nullptr;
}

// The horse's gait while ridden, carried to the new horse. Every coat's stage holds the same control modes, motions
// and AI defs at its own addresses: a control mode is carried by its import name, a motion by its offset from the
// class's default motion (checked by the motion's animation name), and the pace by the plain values of the move and
// AI work.
struct Gait {
    bool ok = false;
    int mode = -1, prevMode = -1;
    std::int32_t motion = -1, stopMotion = -1;
    char motionName[96] = {};
    ::manager::AnimationClass anim{};
    float currentSpeed = 0.0f;
    HorseCtrlWork ctrl{};
    HorseWork tail{};
};

inline const char* const kHorseModes[] = {
    "ControlMode_HORSE_DEFAULT",    "ControlMode_HORSE_WALK",          "ControlMode_HORSE_RUN_N",
    "ControlMode_HORSE_RUN",        "ControlMode_HORSE_TURN",          "ControlMode_HORSE_TURN_WALK",
    "ControlMode_HORSE_TURN_RUN_N", "ControlMode_HORSE_TURN_RUN",      "ControlMode_HORSE_QUICK_TURN",
    "ControlMode_HORSE_RUN_STOP",   "ControlMode_HORSE_RUN_STOP_TURN", "ControlMode_HORSE_JUMP"};

inline std::uint32_t modeRecord(int i) {
    const std::uint32_t c = ::kernel::xff_import::resolveImport(kHorseModes[i]);
    return c != 0 ? ::kernel::xff_import::rd32(c) : 0u;
}

inline int modeIndex(std::uint32_t rec) {
    for (int i = 0; rec != 0 && i < static_cast<int>(sizeof kHorseModes / sizeof kHorseModes[0]); ++i)
        if (modeRecord(i) == rec)
            return i;
    return -1;
}

// The motion record's animation name (record +0x50 resolved).
inline const char* motionNameOf(std::uint32_t mot) {
    using ::kernel::ps2mem::isMapped;
    if (mot < 0x10000u || !isMapped(mot + 0x50u, 4))
        return "";
    const std::uint32_t ref = mot + 0x50u;
    const std::uint32_t tag = ::kernel::xff_import::rd32(ref);
    const std::uint32_t back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t base = back != 0 ? ::kernel::xff_import::rd32(ref - back) : 0u;
    if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol) || !isMapped(base, 20))
        return "";
    const std::uint32_t res = ::kernel::xff_import::rd32(base + 16u) +
                              ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                  ::kernel::xff_import::rd32(::kernel::xff_import::rd32(base + 8u) + 12u);
    if (res == 0 || !isMapped(res, 4))
        return "";
    const std::uint32_t name = ::kernel::xff_import::rd32(res);
    return isMapped(name, 1) ? reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name)) : "";
}

inline std::int32_t motionOffset(const ::manager::CharacterClass* cc, std::uint32_t rec) {
    return rec != 0 && cc->defaultMotion != 0
               ? static_cast<std::int32_t>(rec - static_cast<std::uint32_t>(cc->defaultMotion))
               : -1;
}

// In static storage: the work copy is too big for a fiber stack.
inline Gait& gaitSlot() {
    static Gait g;
    return g;
}

inline void clearGait(Gait& g) {
    g.ok = false;
    g.mode = g.prevMode = -1;
    g.motion = g.stopMotion = -1;
    g.motionName[0] = 0;
    g.anim.animationFrame = 0.0f;
    g.currentSpeed = 0.0f;
}

inline void takeGait(std::int32_t horse, Gait& g) {
    using ::kernel::ps2mem::ps2ptr;
    clearGait(g);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse)));
    const HorseWork* const work =
        static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(horse))));
    if (cc == nullptr || work == nullptr)
        return;
    g.mode = modeIndex(cc->controlMode);
    g.prevMode = modeIndex(static_cast<std::uint32_t>(cc->prevControlMode));
    g.motion = motionOffset(cc, cc->animation.curAnimation.addr);
    std::snprintf(g.motionName, sizeof g.motionName, "%s", motionNameOf(cc->animation.curAnimation.addr));
    g.anim = cc->animation;
    g.currentSpeed = cc->motionCurrentSpeed;
    std::memcpy(&g.ctrl, work->scrDataCtrlWork10.moveCtrlWork, sizeof g.ctrl);
    g.stopMotion = motionOffset(cc, g.ctrl.stopMotion);
    g.tail = *work;
    g.ok = g.mode >= 0 && g.motion >= 0 && g.motionName[0] != 0;
}

// Returns false when the new horse's records do not match (its own gait is kept).
inline bool putGait(std::int32_t horse, const Gait& g) {
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse)));
    HorseWork* const work =
        static_cast<HorseWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(horse))));
    if (!g.ok || cc == nullptr || work == nullptr || cc->defaultMotion == 0)
        return false;
    const std::uint32_t mode = modeRecord(g.mode);
    const std::uint32_t mot = static_cast<std::uint32_t>(cc->defaultMotion) + static_cast<std::uint32_t>(g.motion);
    if (mode == 0 || std::strcmp(motionNameOf(mot), g.motionName) != 0)
        return false;
    cc->prevControlMode = static_cast<std::int32_t>(g.prevMode >= 0 ? modeRecord(g.prevMode) : mode);
    cc->controlMode = mode;
    ::manager::ForceAcceptMotion(0.0f, reinterpret_cast<std::uint8_t*>(cc), static_cast<std::int32_t>(mot));
    cc->animation.animationFrame = g.anim.animationFrame;
    cc->animation.pastAnimationFrame = g.anim.pastAnimationFrame;
    cc->animation.play = g.anim.play;
    cc->animation.motionSpeed = g.anim.motionSpeed;
    cc->motionCurrentSpeed = g.currentSpeed;
    HorseCtrlWork* const ctrl = reinterpret_cast<HorseCtrlWork*>(work->scrDataCtrlWork10.moveCtrlWork);
    ctrl->finalAttainWalk = g.ctrl.finalAttainWalk;
    ctrl->dash = g.ctrl.dash;
    ctrl->wallStop = g.ctrl.wallStop;
    ctrl->freeze = g.ctrl.freeze;
    ctrl->allowMaxSpeed = g.ctrl.allowMaxSpeed;
    ctrl->prevSteerAngle = g.ctrl.prevSteerAngle;
    ctrl->moveSpeed = g.ctrl.moveSpeed;
    ctrl->peakMotionSpeed = g.ctrl.peakMotionSpeed;
    ctrl->peakInterpSpeed = g.ctrl.peakInterpSpeed;
    ctrl->timeSincePeak = g.ctrl.timeSincePeak;
    ctrl->interpSpeed = g.ctrl.interpSpeed;
    ctrl->stopMotion = g.stopMotion >= 0
                           ? static_cast<std::uint32_t>(cc->defaultMotion) + static_cast<std::uint32_t>(g.stopMotion)
                           : 0u;
    work->standBy = g.tail.standBy;
    work->riderlessRunTime = g.tail.riderlessRunTime;
    std::memcpy(work->followPos, g.tail.followPos, sizeof work->followPos);
    work->prevTurnState = g.tail.prevTurnState;
    work->turnState = g.tail.turnState;
    work->turnTime = g.tail.turnTime;
    work->keptSteer = g.tail.keptSteer;
    work->padNeutralTime = g.tail.padNeutralTime;
    work->semiAutomaticCtrl = g.tail.semiAutomaticCtrl;
    work->runShiftUp = g.tail.runShiftUp;
    work->walkShiftUp = g.tail.walkShiftUp;
    work->steerDecided = g.tail.steerDecided;
    std::memcpy(work->accelTimes, g.tail.accelTimes, sizeof work->accelTimes);
    work->repeatAccelTime = g.tail.repeatAccelTime;
    work->life = g.tail.life;
    work->targetHeading = g.tail.targetHeading;
    work->angleFromPlayerToHorse = g.tail.angleFromPlayerToHorse;
    work->stillnessTimer = g.tail.stillnessTimer;
    work->standSelect = g.tail.standSelect;
    return true;
}

// gStatReloadHorseChara on its own fiber (the segment load yields), the world held; the new horse takes the old one's
// place rather than its stagecore spawn point, and a co-op player 2 is rebuilt where it stood. A rider leaves the old
// horse by the game's instant dismount before it goes; settle() puts him on the new one once it has started.
inline void reloadEntry(void*) {
    using ::kernel::ps2mem::ps2ptr;
    State& st = state();
    alignas(16) float pos[4] = {0, 0, 0, 1}, quat[4] = {0, 0, 0, 1};
    bool kept = false;
    const std::int32_t player = GAMEUTIL_get_player_obj();
    const std::int32_t old = GAMEUTIL_get_horse_obj();
    // A second coat picked before the first new horse has started: its rider is still waiting to go back on.
    const bool waiting = st.settleRider != 0 && st.settleRider == player && st.settleHorse == old;
    const bool riding =
        player != 0 && old != 0 && nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(player)) == old;
    if (old != 0) {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(old)));
        if (lc != nullptr && lc->posPtr.addr != 0 && lc->quatPtr.addr != 0) {
            std::memcpy(pos, ps2ptr<float>(lc->posPtr.addr), 16);
            std::memcpy(quat, ps2ptr<float>(lc->quatPtr.addr), 16);
            pos[3] = 1.0f;
            kept = true;
        }
    }
#if AOM_DEBUG_TOOLS
    traceLine("before");
#endif
    Gait& gait = gaitSlot();
    if (riding) {
        takeGait(old, gait);
        nico_ResetPlayerHorseRidingControl(static_cast<std::uint64_t>(old));
    } else if (!waiting) {
        clearGait(gait);
    }
    if (st.settleHorse == 0)
        st.standByFlag = g_horseStandByFlag;
    st.settleHorse = 0;
    st.settleRider = 0;
    const std::int32_t before = *ps2ptr<std::int32_t>(cell::gamecore::currentHorseCharaId);
    aom_coopBeforeHorseCoat();
    gStatReloadHorseChara();
    const std::int32_t after = *ps2ptr<std::int32_t>(cell::gamecore::currentHorseCharaId);
    const std::int32_t horse = GAMEUTIL_get_horse_obj();
    if (kept && horse != 0)
        DebugSetObjectGeometry(static_cast<std::uint32_t>(horse), quat, pos);
    if (horse != 0) {
        st.settleHorse = horse;
        st.settleRider = riding || waiting ? player : 0;
    }
    // The old horse's gait shows on the new one for the rest of the pause; her start then rewrites the work, so
    // settle() puts it on again.
    if (st.settleRider != 0) {
        for (int waited = 0;
             waited < 60 && GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(horse))) == nullptr; ++waited)
            ::gamecore::scrRun();
        putGait(horse, gait);
    }
    aom_coopAfterPlayerAccessories();
    SDL_Log(
        "[skins] horse reloaded: stage %d -> %d, demo stage %d, horse 0x%08x -> 0x%08x at (%.2f %.2f %.2f)%s; rider "
        "%s",
        before, after, gStatGetHorseDemoStageIndex(), static_cast<std::uint32_t>(old),
        static_cast<std::uint32_t>(horse), pos[0], pos[1], pos[2], kept ? "" : " (spawn point)",
        st.settleRider != 0 ? "goes back on once it has started" : "on foot");
#if AOM_DEBUG_TOOLS
    traceLine("after");
#endif
    ReleaseGame(static_cast<int>(kHoldBit));
    st.busy = false;
}

// Once the new horse has started: the stand-by flag its start cleared is put back, and a rider is put on it by the
// game's instant mount, its mails received at once so the control, sync and parent links hold before any script runs,
// then given the old horse's gait. Mounted before the start, the rider's control pass reaches the horse without its
// control bypass, and the rider's own script keys pass to her control rows (SCRHorseShiftUp: she walks off).
inline void settle() {
    State& s = state();
    if (s.settleHorse == 0 || s.busy)
        return;
    const std::int32_t horse = s.settleHorse, rider = s.settleRider;
    if (GAMEUTIL_get_horse_obj() != horse || (rider != 0 && GAMEUTIL_get_player_obj() != rider)) {
        s.settleHorse = 0;
        s.settleRider = 0;
        SDL_Log("[skins] the new horse or its rider is gone before it started; nothing put back");
        return;
    }
    bool bridle = false;
    if (!horseStarted(horse, bridle) || (rider != 0 && !bridle))
        return;
    s.settleHorse = 0;
    s.settleRider = 0;
    g_horseStandByFlag = s.standByFlag;
    if (rider == 0)
        return;
    Gait& gait = gaitSlot();
    nico_ForceChangePlayerHorseRidingControl(static_cast<std::uint64_t>(rider));
    RecvCharacterObjMail(rider);
    RecvCharacterObjMail(horse);
    const bool mounted = nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(rider)) == horse;
    const bool paced = mounted && putGait(horse, gait);
    SDL_Log("[skins] the new horse 0x%08x has started: rider %s; gait %s mode %d motion %s +0x%x f %.2f speed %.3f",
            static_cast<std::uint32_t>(horse), mounted ? "put back on" : "NOT put back on",
            paced ? "carried" : (gait.ok ? "NOT carried" : "none"), gait.mode, gait.motionName,
            static_cast<unsigned>(gait.motion), gait.anim.animationFrame, gait.currentSpeed);
    clearGait(gait);
#if AOM_DEBUG_TOOLS
    traceLine("settled");
#endif
}

// Chooses `c`; false when skins is off or `c` is not owned. Written and put on at once in play or under the gameplay
// pause it was picked in, else at the first point in play.
inline bool choose(Coat c) {
    if (!enabled() || !owned(c)) {
        SDL_Log("[skins] coat %s refused (%s)", nameOf(c), enabled() ? "not owned" : "skins off");
        return false;
    }
    State& s = state();
    s.want = c;
    s.pending = true;
    s.inPause = inPausedPlay();
    return true;
}

// AOM_SKINS_COAT=normal|brown|white|ico: chooses that coat once, for testing.
inline void readEnv() {
    State& s = state();
    if (s.envRead)
        return;
    s.envRead = true;
    const char* e = std::getenv("AOM_SKINS_COAT");
    if (e == nullptr || *e == '\0')
        return;
    for (const Coat c : {Coat::Normal, Coat::Brown, Coat::White, Coat::Ico})
        if (SDL_strcasecmp(e, nameOf(c)) == 0) {
            SDL_Log("[skins] AOM_SKINS_COAT=%s", e);
            choose(c);
            return;
        }
    SDL_Log("[skins] AOM_SKINS_COAT=%s: not a coat (normal, brown, white, ico)", e);
}

#if AOM_DEBUG_TOOLS
// AOM_SKINS_COAT_PICK=<pad tick>:<normal|brown|white|ico>,... (a test tool): at each tick the coat is chosen as the
// Skins window's pick chooses it (skinsWindow::decide), for runs that cannot steer the menu.
// Name invented: not in the binary
inline void debugPickTick() {
    static bool parsed = false;
    static std::vector<std::pair<std::uint32_t, Coat>> picks;
    static std::size_t next = 0;
    if (!parsed) {
        parsed = true;
        for (const char* e = std::getenv("AOM_SKINS_COAT_PICK"); e != nullptr && *e != '\0';) {
            const char* colon = std::strchr(e, ':');
            if (colon == nullptr)
                break;
            const char* comma = std::strchr(colon, ',');
            const std::size_t len =
                comma != nullptr ? static_cast<std::size_t>(comma - colon - 1) : std::strlen(colon + 1);
            for (const Coat c : {Coat::Normal, Coat::Brown, Coat::White, Coat::Ico})
                if (std::strlen(nameOf(c)) == len && SDL_strncasecmp(colon + 1, nameOf(c), len) == 0)
                    picks.emplace_back(static_cast<std::uint32_t>(std::strtoul(e, nullptr, 10)), c);
            e = comma != nullptr ? comma + 1 : nullptr;
        }
    }
    if (next >= picks.size() || ::kernel::pad_backend_detail::tickCount() < picks[next].first)
        return;
    const Coat c = picks[next++].second;
    SDL_Log("[skins] AOM_SKINS_COAT_PICK: coat %s chosen (%s)", nameOf(c),
            choose(c) ? (state().inPause ? "in the pause" : "in play") : "refused");
}
#endif

inline void tick() {
    settle();
    if (!enabled())
        return;
    State& s = state();
    {
        // The title's held-button coat requests (spriteMenuObjPadChangeHorse), logged when they change.
        using ::kernel::ps2mem::ps2ptr;
        const std::int32_t load = *ps2ptr<std::int32_t>(cell::gamecore::checkPointChangeHorse);
        const std::int32_t newGame = *ps2ptr<std::int32_t>(cell::gamecore::opflowHorseSelect);
        static std::int32_t s_load = 0, s_newGame = 0;
        if (load != s_load || newGame != s_newGame) {
            s_load = load;
            s_newGame = newGame;
            const std::uint32_t map = *ps2ptr<std::uint32_t>(cell::manager::menuControlButtonMap);
            SDL_Log("[skins] held-button coat request: load %d, new game %d (1 white, 2 brown; held bits %d / %d)",
                    load, newGame, map ? ps2ptr<::manager::MenuControlButtonContext>(map)->horseChange1 : -1,
                    map ? ps2ptr<::manager::MenuControlButtonContext>(map)->horseChange2 : -1);
        }
    }
    if (GAMEUTIL_get_player_obj() != 0 && *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) == 0)
        readEnv();
#if AOM_DEBUG_TOOLS
    debugPickTick();
    static bool s_traceAt = false;
    if (const char* at = std::getenv("AOM_SKINS_COAT_TRACE_AT");
        at != nullptr && !s_traceAt &&
        ::kernel::pad_backend_detail::tickCount() >= static_cast<std::uint32_t>(std::atoi(at))) {
        s_traceAt = true;
        traceStart();
    }
    if (traceLeft() > 0 && traceLeft()-- % 10 == 0)
        traceLine("frame");
#endif
    if (s.pending || (s.reload && !s.busy)) {
        // What holds a waiting write or reload, logged when it changes.
        using ::kernel::ps2mem::ps2ptr;
        const std::int32_t player = GAMEUTIL_get_player_obj();
        const unsigned held =
            (player != 0 ? 1u : 0u) | (*ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) != 0 ? 2u : 0u) |
            (timeAttack() ? 4u : 0u) | (*ps2ptr<std::uint32_t>(cell::gamecore::__gameMode) != 0 ? 8u : 0u) |
            (gcGlobal()->pauseGame != 0 ? 16u : 0u) | (_gameFlagChk(28) != 0 ? 32u : 0u) | (s.inPause ? 64u : 0u);
        static unsigned s_last = ~0u;
        if (held != s_last) {
            s_last = held;
            SDL_Log("[skins] waiting (%s): player %u title %u ta %u gameMode 0x%x pause 0x%x flag28 %u picked in the "
                    "pause %u",
                    s.pending ? "write" : "reload", held & 1u, (held >> 1) & 1u, (held >> 2) & 1u,
                    *ps2ptr<std::uint32_t>(cell::gamecore::__gameMode), gcGlobal()->pauseGame, (held >> 5) & 1u,
                    (held >> 6) & 1u);
        }
    }
    if (s.pending && canWrite() && owned(s.want)) {
        s.pending = false;
        write(s.want);
        s.reload = true;
    }
    if (s.reload && !s.busy && reloadSafe()) {
        s.reload = false;
        s.inPause = false;
        if (*::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::currentHorseCharaId) == coatStage())
            return;
        s.busy = true;
        PauseGame(static_cast<int>(kHoldBit));
#if AOM_DEBUG_TOOLS
        traceStart();
#endif
        gcCreateScriptObj(reinterpret_cast<void*>(&reloadEntry), nullptr, static_cast<int>(::kernel::rootPtn), 0x1000,
                          0, 8, nullptr);
    }
}

}  // namespace agro_coat

// Every skin: the three coats, and Untouched and Possessed for Wander and Mono.
// Name invented: not in the binary
inline bool aom_skinsEverySkinEarned() {
    namespace sr = skins_record;
    using agro_coat::Coat;
    return agro_coat::enabled() && agro_coat::earned(Coat::Brown) && agro_coat::earned(Coat::White) &&
           agro_coat::earned(Coat::Ico) && sr::untouchedUnlocked("wander") && sr::possessedUnlocked("wander") &&
           sr::untouchedUnlocked("mono") && sr::possessedUnlocked("mono");
}

inline void aom_agroCoatTick() {
    agro_coat::tick();
}

// The Skins window's coat rows (ui/skins_window_backend.h), by agro_coat::Coat number.
// Name invented: not in the binary
inline bool aom_skinsCoatEarned(int c) {
    return agro_coat::enabled() && agro_coat::owned(static_cast<agro_coat::Coat>(c));
}

// The coat the window ticks: a choice still waiting to be written, else the select bits'.
// Name invented: not in the binary
inline int aom_skinsCoatShown() {
    const agro_coat::State& s = agro_coat::state();
    return static_cast<int>(s.pending ? s.want : agro_coat::current());
}

// Name invented: not in the binary
inline bool aom_skinsCoatChoose(int c) {
    return agro_coat::choose(static_cast<agro_coat::Coat>(c));
}

// The card's coats read again: the title's popups call it as they open.
// Name invented: not in the binary
inline void aom_skinsCardCoatsRescan() {
    if (agro_coat::enabled())
        agro_coat::rescanCard();
}

// st_opflow's New Game, after the held-button coat: a coat still waiting (the popup's pick, AOM_SKINS_COAT, or picked
// in a pause or the F1 panel and not written before the game was quit), earned or held by a save on the card, is
// written as the held button writes its own, so OP2's horse (gStatGetHorseDemoStageIndex) and the play horse after it
// take it.
// Name invented: not in the binary
inline void aom_skinsNewGameCoat() {
    using namespace agro_coat;
    State& s = state();
    if (!enabled() || !s.pending || !(earned(s.want) || heldOnCard(s.want)))
        return;
    s.pending = false;
    {
        const ::kernel::platform::coop::Scope owner(0);
        writeBits(s.want);
        mirrorToSecondPlayer();
    }
    SDL_Log("[skins] coat %s written at New Game, before the opening", nameOf(s.want));
}

}  // namespace gamecore
