#pragma once
// Online co-op: the connection (invite codes the players send each other, or the dev entry AOM_NET_HOST /
// AOM_NET_JOIN with the codes in two files), the session, and the player snapshot streams with their interpolation.
// Pure network: the game side (what a player's state is, and where a puppet's pose goes) is link/bridges/net_puppet.h,
// the window net_window_backend.h.
#include <cstdint>
#include <string>
#include <vector>

#include "net_codec_backend.h"
#include "net_invite_backend.h"

namespace kernel {
namespace net {

struct OnlineConfig {
    bool host = false;
    std::string invite;  // guest: the host's invite code
    std::string dir;     // the dev entry's exchange folder; empty: the codes go through the window
    bool loopback = false;
    std::vector<std::string> iceServers;
    std::string nickname;
    uint64_t buildHash = 0;
    uint8_t character = 0;
};

enum class OnlineState : uint8_t {
    Off,
    Preparing,    // this machine's addresses are being gathered
    InviteReady,  // host: onlineStatus().code is the invite; onlineSubmitReply takes the reply
    ReplyReady,   // guest: onlineStatus().code is the reply; connects once the host has it
    Connecting,   // host: the reply was taken
    Connected,
    Failed
};

enum class OnlineProblem : uint8_t {
    None,
    BadCode,       // inviteError says why
    NoNetwork,     // no address could be gathered
    NoConnection,  // the codes matched, but no packet came through
    Refused,       // refusal says why
    Lost           // the partner left, or stopped answering
};

// The host's view of a guest that is not in its game yet.
enum class OnlineGuest : uint8_t {
    None,
    NotReady,      // it has not asked to come in: a scene, or a game of its own, is in the way there
    WaitsForHost,  // it asked, and the host is not in play
    Hub,
    Enters
};

struct OnlineStatus {
    OnlineState state = OnlineState::Off;
    OnlineProblem problem = OnlineProblem::None;
    InviteError inviteError = InviteError::None;
    WelcomeResult refusal = WelcomeResult::Ok;
    bool host = false;
    // The code holds an address seen from outside; without one it works on the same network only, as a rule.
    bool outside = false;
    std::string code;
    uint32_t tag = 0;                  // the invite's
    bool byHand = false;               // the players carry the codes themselves, through the clipboard
    std::vector<std::string> players;  // Connected: every player's nickname, this machine's first
    std::vector<bool> seen;            // by player: it has been in the game with this machine
    std::vector<OnlineGuest> guests;   // by player, for the host: how far each guest is on its way in
    // Connected host: a further invite, Off or Preparing to Connecting as `state` for the first one. `code`, `outside`
    // and `inviteError` are its own, `inviteProblem` why the last one came to nothing.
    OnlineState invite = OnlineState::Off;
    OnlineProblem inviteProblem = OnlineProblem::None;
    bool full = false;  // no place left for another player
};

// Where a guest stands with the host's game (link/bridges/net_world.h).
enum class OnlineWorld : uint8_t {
    None,       // no guest, or not connected
    Waiting,    // it enters once the host is in play and it can
    WaitsHere,  // as Waiting, at the title
    Hub,        // it gets ready at the shrine, apart from the others: onlineEnterWorld lets it in
    Inside,
    Left  // it left the host's game for the title: onlineEnterWorld takes it back
};
// `held`: the guest waits because of its own game, not the host's: a scene or a menu is in the way.
void onlineSetWorld(OnlineWorld world, bool held);
OnlineWorld onlineWorld();
bool onlineWorldHeld();
void onlineSetGuest(uint8_t slot, OnlineGuest guest);
// The game's own menu is up in the hub, where the window would cover it.
void onlineSetMenu(bool open);
bool onlineMenuOpen();
void onlineEnterWorld();
bool onlineTakeEnterWorld();

// What this machine's player looks like online: chosen in the window or in the game's menus, kept in the setting
// online_look.
struct OnlineLook {
    uint8_t mask = 0;         // 0 none, 1 Shaman's, 2 of Strength, 3 of Power, 4 of the Titans
    uint8_t cloak = 0;        // 0 the plain one, 1 Shaman's, 2 of Force, 3 of Deception
    uint8_t horseColour = 0;  // horse_colour_backend.h
    uint8_t character = 0;    // 0 Wander, 1 Mono
    friend bool operator==(const OnlineLook&, const OnlineLook&) = default;
};
OnlineLook onlineLook();
// The window or a menu: `look` from now on. The game puts it on when it can, and says so with onlineNoteLook, which it
// also calls when the player changes in the game's own menu.
void onlineChooseLook(const OnlineLook& look);
bool onlineLookChosen();
// Another character than before was chosen, and the game has not changed to it yet.
bool onlineCharacterChosen();
void onlineCharacterTaken();
// Whether Mono is there to choose (the game builds her at its first start): the game tells the window.
void onlineSetMonoReady(bool ready);
bool onlineMonoReady();
void onlineNoteLook(const OnlineLook& look);

// Apart from the others: a guest who is not in the host's game. Nothing of the game goes out or comes in, and the
// functions below answer as with nobody there. The host's game (WorldKind::Enter) ends it, so what follows is kept.
void onlineSetApart(bool apart);
// onlineLocalSlot, apart or not.
uint8_t onlineSessionSlot();

// Reads AOM_NET_HOST / AOM_NET_JOIN / AOM_NET_NICK. False when neither is set.
bool onlineConfigFromEnv(OnlineConfig& out);
// The settings online_nickname and online_server.
void onlineConfigFromSettings(OnlineConfig& out);

// Leaves any connection there is and starts a new one.
void onlineStart(const OnlineConfig& config);
// Host, with an invite ready: the guest's reply. A wrong one leaves the invite as it is and sets inviteError.
bool onlineSubmitReply(const std::string& text);
// Host, Connected: makes an invite for one more player, or gives it up. The players there are play on.
void onlineInviteAnother();
void onlineCancelInvite();
void onlineLeave();
OnlineStatus onlineStatus();

// The game thread, once a tick: polls the session, decodes snapshots, acknowledges them, relays (host), and sends
// this machine's player (own: null while it has none; away: as it is not in the host's game).
void onlineTick(uint32_t nowMs, const PlayerState* own, bool away);

// This machine's network slot; kNoSlot until welcomed.
uint8_t onlineLocalSlot();
bool onlineSlotPresent(int slot);
// A remote slot's state as it is drawn this tick, a little behind; false before its first snapshot and while it is away.
bool onlineRemoteState(int slot, PlayerState& out);
// Milliseconds since its last snapshot; the most there is without one.
uint32_t onlineSilence(int slot);
// The colossus this machine controls: sent to every other machine each tick until the next call; null: none.
void onlineSetColossus(const ColossusState* own);
// The colossus slot `slot` controls, as it is drawn this tick; false before its first snapshot.
bool onlineRemoteColossus(int slot, ColossusState& out);
// Its damage as last received, undelayed.
bool onlineNewestColossus(int slot, ColossusState& out);
// A strike on the colossus `owner` controls, delivered once and in order; one for this machine comes out of
// onlineNextStrike.
void onlineSendStrike(int owner, const HitMsg& strike);
bool onlineNextStrike(HitMsg& out);
// A colossus died on the machine that controls it: every other machine hears of it once.
void onlineSendKill(uint8_t boss);
bool onlineNextKill(uint8_t& boss);

// This machine's player ate a fruit or a lizard's tail: every other machine hears of it once.
void onlineSendPickup(const PickupMsg& pickup);
bool onlineNextPickup(PickupMsg& out);

// This machine's player spoke: every other machine hears of it once.
void onlineSendVoice(const VoiceMsg& voice);
bool onlineNextVoice(VoiceMsg& out);

// The extra sigils' places on the colossus this machine controls, for the player in slot `slot`.
void onlineSendSigils(const SigilsMsg& sigils, uint8_t slot);
bool onlineNextSigils(SigilsMsg& out);

// Where this machine's player is in a shared Boss Rush, for every other machine, at the title included.
void onlineSendRush(const RushMsg& rush);
bool onlineNextRush(RushMsg& out);
void onlineSendPause(const PauseMsg& pause);
bool onlineNextPause(PauseMsg& out);

// A colossus's scene starts, is skipped or ends here: every other machine hears of it once.
void onlineSendScene(const SceneMsg& scene);
bool onlineNextScene(SceneMsg& out);

// The host's game. From a guest it goes to the host; from the host to slot `slot`, or with kNoSlot to every guest.
void onlineSendWorld(const WorldMsg& world, uint8_t slot);
// fromSlot: who sent it.
bool onlineNextWorld(WorldMsg& out, uint8_t& fromSlot);

// The newest decoded state of a slot, undelayed (for measurement); false before its first snapshot.
bool onlineNewestState(int slot, PlayerState& out);

struct OnlineStats {
    float rttMs = -1;            // the smoothed round trip to the host (guest) or to the first guest (host)
    float delayMs = 0;           // how far behind that player is drawn
    int snapshotsPerSecond = 0;  // snapshots applied from the other slots in the last whole second
    int sentPerSecond = 0;
    int bytesInPerSecond = 0, bytesOutPerSecond = 0;
};
OnlineStats onlineStats();

}  // namespace net
}  // namespace kernel
