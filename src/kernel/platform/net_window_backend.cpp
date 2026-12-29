// The Online co-op window (net_window_backend.h).
#include "net_window_backend.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include "../render/imgui_bgfx_backend.h"
#include "horse_colour_backend.h"
#include "host_menu_mouse_backend.h"
#include "net_online_backend.h"
#include "net_session_backend.h"
#include "settings_backend.h"
#include "version_backend.h"

namespace kernel {
namespace net {

namespace {

constexpr Uint32 kConnectedShowMs = 3000, kGuestShowMs = 8000, kHostShowMs = 10000;

struct Window {
    bool open = true;
    bool ownContext = false, ownFrame = false;
    bool holdsMouse = false;
    OnlineState seen = OnlineState::Off;
    Uint32 connectedAt = 0, showMs = kConnectedShowMs;
    OnlineWorld world = OnlineWorld::None;
    bool toCorner = false;  // the hub: out of the way of the player
    enum class Copy : uint8_t { No, Done, Failed } copy = Copy::No;
    std::string code;     // the last one copied by itself
    bool look = true;     // something may have been copied elsewhere
    uint64_t looked = 0;  // what was looked at last, as a hash: what a player copies is not kept
    bool found = false;   // it was an invite
    InviteError pasteError = InviteError::None;
};
Window& window() {
    static Window w;
    return w;
}

const char* inviteErrorText(InviteError e) {
    switch (e) {
    case InviteError::None:
        return "";
    case InviteError::NotACode:
        return "No code was copied. Copy the whole code, which starts with AOM2, and try again.";
    case InviteError::Damaged:
        return "The code changed on its way. Ask for it again, and copy it as it is.";
    case InviteError::CutShort:
        return "The end of the code is missing. Copy all of it, or ask for it again.";
    case InviteError::WrongVersion:
        return "The code comes from another version of the game.";
    case InviteError::NotAnInvite:
        return "This is a reply, not an invite. Ask the host for the invite.";
    case InviteError::OwnInvite:
        return "This is your own invite, not the reply. The other player pastes it with Join, then presses Copy the "
               "reply and sends you that new code. Copy that one, then press Paste the reply.";
    case InviteError::OtherHost:
        return "The other player is hosting too: this is an invite, not a reply. Only one of you hosts. The other "
               "presses Cancel, then joins with the host's invite.";
    case InviteError::OtherInvite:
        return "This reply answers an old invite. An invite works for one player, once. Your new invite is copied "
               "again: send it, and ask for a new reply.";
    }
    return "";
}

const char* refusalText(WelcomeResult r) {
    switch (r) {
    case WelcomeResult::VersionMismatch:
    case WelcomeResult::BuildMismatch:
        return "The other player has another version of the game.";
    case WelcomeResult::SettingsMismatch:
        return "The two players have different co-op settings.";
    case WelcomeResult::Full:
        return "The host's game is full.";
    default:
        return "The host refused the connection.";
    }
}

std::string problemText(const OnlineStatus& st, OnlineProblem problem) {
    switch (problem) {
    case OnlineProblem::BadCode:
        return inviteErrorText(st.inviteError);
    case OnlineProblem::NoNetwork:
        return "No network was found. Check the connection, and online_server in the settings.";
    case OnlineProblem::NoConnection:
        return "The two games could not reach each other. Try again, or let the other player host. Some networks "
               "allow no direct connection: they need a TURN server in online_server.";
    case OnlineProblem::Refused:
        return refusalText(st.refusal);
    case OnlineProblem::Lost:
        return "The other player left, or the connection was lost.";
    case OnlineProblem::None:
        break;
    }
    return "";
}

// AOM_NET_CLIPBOARD=<file>: a test's own clipboard, so that it leaves the machine's alone.
const char* clipboardFile() {
    static const char* const file = std::getenv("AOM_NET_CLIPBOARD");
    return file;
}

// Another program can hold the clipboard for a moment, so both ways are tried a few times.
constexpr int kClipboardTries = 8;
constexpr Uint32 kClipboardWaitMs = 15;

std::string clipboard() {
    if (const char* const file = clipboardFile()) {
        std::ifstream f(std::filesystem::u8path(file), std::ios::binary);
        return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    }
    std::string s;
    for (int i = 0; i < kClipboardTries && s.empty() && SDL_HasClipboardText(); ++i) {
        if (i != 0)
            SDL_Delay(kClipboardWaitMs);
        char* const t = SDL_GetClipboardText();
        s = t != nullptr ? t : "";
        SDL_free(t);
    }
    return s;
}

void copyCode(const std::string& code) {
    Window& w = window();
    if (const char* const file = clipboardFile()) {
        std::ofstream(std::filesystem::u8path(file), std::ios::binary) << code;
        w.copy = Window::Copy::Done;
        return;
    }
    w.copy = Window::Copy::Failed;
    for (int i = 0; i < kClipboardTries && w.copy != Window::Copy::Done; ++i) {
        if (i != 0)
            SDL_Delay(kClipboardWaitMs);
        if (SDL_SetClipboardText(code.c_str()) == 0)
            w.copy = Window::Copy::Done;
    }
}

void takeReply(const std::string& text, const OnlineStatus& st) {
    if (!onlineSubmitReply(text) && onlineStatus().inviteError == InviteError::OtherInvite)
        copyCode(st.code);
}

// Once a frame. A new code is copied by itself, right after the press that asked for it; and what a player copies in a
// chat is looked at once: a reply to the open invite is taken, an invite is offered to join with.
void followClipboard(const OnlineStatus& st) {
    Window& w = window();
    if (st.byHand && !st.code.empty() && st.code != w.code) {
        w.code = st.code;
        copyCode(st.code);
    }
    if (clipboardFile() != nullptr)
        w.look = true;
    const bool idle = st.state == OnlineState::Off || st.state == OnlineState::Failed,
               waits = st.byHand && (st.state == OnlineState::InviteReady || st.invite == OnlineState::InviteReady);
    if (!w.look || (!idle && !waits))
        return;
    w.look = false;
    const std::string text = clipboard();
    const uint64_t hash = fnv1a64(text) ^ (waits ? st.tag : 0);
    if (hash == w.looked)
        return;
    w.looked = hash;
    Invite invite;
    if (idle) {
        w.found = decodeInvite(text, InviteKind::Invite, 0, invite) == InviteError::None;
        return;
    }
    const InviteError e = decodeInvite(text, InviteKind::Reply, st.tag, invite);
    if (e != InviteError::NotACode && e != InviteError::OwnInvite)
        takeReply(text, st);
}

void start(bool host, const std::string& invite) {
    OnlineConfig cfg;
    cfg.host = host;
    cfg.invite = invite;
    cfg.buildHash = buildHashOf(AOM_VERSION_STRING);
    onlineConfigFromSettings(cfg);
    window().copy = Window::Copy::No;
    window().pasteError = InviteError::None;
    onlineStart(cfg);
}

void warning(const std::string& text) {
    if (text.empty())
        return;
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.65f, 0.4f, 1.0f));
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

void copyButton(const char* label, const OnlineStatus& st) {
    Window& w = window();
    if (ImGui::Button(label))
        copyCode(st.code);
    if (w.copy == Window::Copy::Done) {
        ImGui::SameLine();
        ImGui::TextUnformatted("Copied.");
    } else if (w.copy == Window::Copy::Failed) {
        warning("The code could not be copied. Press the button again.");
    }
}

void startButtons() {
    Window& w = window();
    if (ImGui::Button("Host a game"))
        start(true, "");
    ImGui::SameLine();
    if (ImGui::Button(w.found ? "Join with the invite you copied" : "Join: paste the host's invite")) {
        const std::string text = clipboard();
        Invite invite;
        const InviteError e = decodeInvite(text, InviteKind::Invite, 0, invite);
        if (e == InviteError::None)
            start(false, text);
        else
            w.pasteError = e;
    }
    warning(inviteErrorText(w.pasteError));
    ImGui::Spacing();
    ImGui::TextWrapped("Everyone plays in the host's game. Before you join, save your own: joining leaves it.");
    ImGui::Spacing();
    ImGui::TextWrapped("A code holds this device's network addresses. Send it only to the person you play with.");
}

constexpr const char* kLocalOnly =
    "Only addresses on this network were found: the other player may have to be on the same network.";

void inviteSteps(const OnlineStatus& st) {
    ImGui::TextWrapped("1. The invite is copied. Send it to the other player: paste it in a chat.");
    copyButton("Copy the invite", st);
    ImGui::Spacing();
    ImGui::TextWrapped("2. The other player presses Join and sends you a new code, the reply. Copy it: the game takes "
                       "it by itself. If it does not, press:");
    if (ImGui::Button("Paste the reply"))
        takeReply(clipboard(), st);
    warning(inviteErrorText(st.inviteError));
    if (!st.outside)
        warning(kLocalOnly);
}

// A connected host: one more player, up to the game's four. Each needs an invite of its own.
void inviteAnother(const OnlineStatus& st) {
    ImGui::Separator();
    switch (st.invite) {
    case OnlineState::Preparing:
        ImGui::TextUnformatted("Preparing the code...");
        return;
    case OnlineState::InviteReady:
        inviteSteps(st);
        break;
    case OnlineState::Connecting:
        ImGui::TextUnformatted("Connecting...");
        break;
    default:
        if (st.full) {
            ImGui::TextUnformatted("The game is full.");
            return;
        }
        if (ImGui::Button("Invite another player")) {
            window().copy = Window::Copy::No;
            onlineInviteAnother();
        }
        warning(problemText(st, st.inviteProblem));
        return;
    }
    ImGui::Spacing();
    if (ImGui::Button("Cancel this invite"))
        onlineCancelInvite();
}

bool choice(const char* label, uint8_t& value, const char* const* names, int count) {
    bool changed = false;
    if (ImGui::BeginCombo(label, names[value])) {
        for (int i = 0; i < count; ++i)
            if (ImGui::Selectable(names[i], i == value) && i != value) {
                value = static_cast<uint8_t>(i);
                changed = true;
            }
        ImGui::EndCombo();
    }
    return changed;
}

// This machine's player's mask, cloak and horse colour; in play they change at once.
void lookPanel() {
    static const char* const kMasks[] = {"None", "Shaman's Mask", "Mask of Strength", "Mask of Power",
                                         "Mask of the Titans"};
    static const char* const kCloaks[] = {"Your own", "Shaman's Cloak", "Cloak of Force", "Cloak of Deception"};
    OnlineLook look = onlineLook();
    static const char* const kCharacters[] = {"Wander", "Mono"};
    ImGui::PushItemWidth(200);
    bool changed = choice("Character", look.character, kCharacters, onlineMonoReady() || look.character != 0 ? 2 : 1);
    changed = choice("Mask", look.mask, kMasks, platform::restoredItems() ? 5 : 4) || changed;
    changed = choice("Cloak", look.cloak, kCloaks, 4) || changed;
    ImGui::PopItemWidth();
    if (!onlineMonoReady())
        ImGui::TextDisabled("Mono is still being prepared.");
    else if (onlineCharacterChosen() && onlineWorld() != OnlineWorld::WaitsHere)
        ImGui::TextDisabled("You change once you stand still, outside a fight.");
    const int shownColour = look.horseColour;
    ImGui::TextUnformatted("Horse:");
    ImGui::SameLine();
    ImGui::TextUnformatted(platform::kHorseColours[look.horseColour].name);
    for (int i = 0; i < platform::kHorseColourCount; ++i) {
        const platform::HorseColour& c = platform::kHorseColours[i];
        const auto part = [&](int k) { return static_cast<float>(c.dark[k] + 2 * c.light[k]) / (3.0f * 255.0f); };
        const ImVec4 shown = i == 0 ? ImVec4(0.13f, 0.10f, 0.10f, 1.0f) : ImVec4(part(0), part(1), part(2), 1.0f);
        if (i != 0 && i != 7)
            ImGui::SameLine();
        ImGui::PushID(i);
        if (i == shownColour)
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.9f, 0.4f, 1.0f));
        if (ImGui::ColorButton(c.name, shown, ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                               ImVec2(40, 22))) {
            look.horseColour = static_cast<uint8_t>(i);
            changed = true;
        }
        if (i == shownColour)
            ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", c.name);
        ImGui::PopID();
    }
    if (changed)
        onlineChooseLook(look);
}

// The panel, folded away while the player is in the game.
void look(bool open) {
    ImGui::SetNextItemOpen(open, ImGuiCond_Appearing);
    if (ImGui::CollapsingHeader("Your look"))
        lookPanel();
}

const char* guestText(OnlineGuest guest, bool seen) {
    switch (guest) {
    case OnlineGuest::NotReady:
        return " (not ready: a scene or a game of their own)";
    case OnlineGuest::WaitsForHost:
        return " (waits for you to be playing)";
    case OnlineGuest::Hub:
        return " (chooses a look, then enters)";
    case OnlineGuest::Enters:
    case OnlineGuest::None:
        break;
    }
    return seen ? "" : " (getting ready)";
}

// A guest and the host's game.
void hostsGame() {
    switch (onlineWorld()) {
    case OnlineWorld::Waiting:
    case OnlineWorld::WaitsHere:
        if (!onlineWorldHeld())
            ImGui::TextWrapped("You enter the host's game as soon as the host is playing: not paused, climbing or in a "
                               "scene. If the host starts a New Game, that is after the opening. A menu open at the "
                               "title closes by itself then.");
        else if (onlineWorld() == OnlineWorld::WaitsHere)
            ImGui::TextWrapped(
                "The title's list comes first: a scene or menu in front of it closes by itself. At the first "
                "start, answer the questions.");
        else
            ImGui::TextWrapped("Close your menu, or let the scene end: then you enter the host's game.");
        break;
    case OnlineWorld::Hub:
        ImGui::TextWrapped("Get ready: only you are here. Choose how you look, then join the host where they are.");
        lookPanel();
        ImGui::Spacing();
        if (ImGui::Button("Enter the host's game", ImVec2(-1, 34)))
            onlineEnterWorld();
        return;
    case OnlineWorld::Left:
        ImGui::TextWrapped("You left the host's game.");
        if (ImGui::Button("Enter the host's game"))
            onlineEnterWorld();
        break;
    case OnlineWorld::Inside:
        ImGui::TextWrapped("You are in the host's game. Only the host saves it.");
        break;
    case OnlineWorld::None:
        return;
    }
    look(onlineWorld() == OnlineWorld::WaitsHere);
    bool keep = platform::onlineKeepSave();
    if (ImGui::Checkbox("Keep a copy of the host's saves on this device", &keep))
        platform::SettingsBackend::get().save("online_keep_save", keep ? "1" : "0");
}

void draw(const OnlineStatus& st) {
    switch (st.state) {
    case OnlineState::Off:
        startButtons();
        return;
    case OnlineState::Failed:
        warning(problemText(st, st.problem));
        ImGui::Spacing();
        startButtons();
        return;
    case OnlineState::Preparing:
        ImGui::TextUnformatted("Preparing the code...");
        break;
    case OnlineState::InviteReady:
        inviteSteps(st);
        break;
    case OnlineState::ReplyReady:
        ImGui::TextWrapped("Your reply, a new code, is copied. Send it to the host now: paste it in the chat. The game "
                           "connects once the host has copied it. The reply works for 10 minutes.");
        copyButton("Copy the reply", st);
        if (!st.outside)
            warning(kLocalOnly);
        break;
    case OnlineState::Connecting:
        ImGui::TextUnformatted("Connecting...");
        break;
    case OnlineState::Connected: {
        ImGui::Text("Connected: %d players", static_cast<int>(st.players.size()));
        for (size_t i = 0; i < st.players.size(); ++i)
            ImGui::BulletText("%s%s", st.players[i].c_str(), i == 0 ? " (you)" : guestText(st.guests[i], st.seen[i]));
        const float rtt = onlineStats().rttMs;
        if (rtt >= 0)
            ImGui::Text("Delay: %.0f ms", rtt);
        if (st.host) {
            ImGui::TextWrapped("The others play in your game. Only you save it.");
            bool powers = platform::onlineItemPowers();
            if (ImGui::Checkbox("Masks and cloaks have their powers, for everyone", &powers))
                platform::SettingsBackend::get().save("online_item_powers", powers ? "1" : "0");
            look(false);
            inviteAnother(st);
        } else {
            hostsGame();
        }
        ImGui::Separator();
        break;
    }
    }
    ImGui::Spacing();
    if (ImGui::Button(st.state == OnlineState::Connected ? "Leave" : "Cancel"))
        onlineLeave();
}

}  // namespace

bool onlineHandleEvent(const SDL_Event& e) {
    if (!platform::onlineOn())
        return false;
    Window& w = window();
    if (e.type == SDL_CLIPBOARDUPDATE || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED))
        w.look = true;
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_o && (e.key.keysym.mod & KMOD_CTRL) && !e.key.repeat) {
        if (!onlineMenuOpen()) {  // the game's own menu covers the window: it comes back as it was
            w.open = !w.open;
            w.connectedAt = 0;
        }
        return true;
    }
    if (w.ownContext && w.open && ImGui::GetCurrentContext())
        return manager::imguiBgfxProcessEvent(e);
    return false;
}

void onlineHoldMouse() {
    Window& w = window();
    int x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    const bool over = onlineWindowOpen() && ImGui::GetCurrentContext() &&
                      manager::imguiBgfxWindowAt(static_cast<float>(x), static_cast<float>(y));
    if (over || w.holdsMouse)
        platform::hostMenuMouseHeldBack() = over;
    w.holdsMouse = over;
}

void onlineUiBeginFrame(SDL_Window* sdlWindow) {
    if (!platform::onlineOn())
        return;
    Window& w = window();
    followClipboard(onlineStatus());
    const OnlineStatus st = onlineStatus();
    const OnlineState state = st.state;
    if (state != w.seen) {
        w.connectedAt = state == OnlineState::Connected ? SDL_GetTicks() : 0;
        w.showMs = st.host ? kHostShowMs : kConnectedShowMs;
        if (state == OnlineState::Failed)
            w.open = true;
        w.seen = state;
    }
    // At the title a guest has nothing to do but wait, so the window that says so stays until it is in the host's game.
    if (const OnlineWorld world = onlineWorld(); world != w.world) {
        w.open = w.open || world == OnlineWorld::Left || world == OnlineWorld::Hub;
        w.toCorner = world == OnlineWorld::Hub;
        if ((w.world == OnlineWorld::WaitsHere || w.world == OnlineWorld::Hub) && w.connectedAt != 0) {
            w.connectedAt = SDL_GetTicks();
            w.showMs = kGuestShowMs;
        }
        w.world = world;
    }
    if (w.connectedAt != 0 && w.world != OnlineWorld::WaitsHere && w.world != OnlineWorld::Hub &&
        SDL_GetTicks() - w.connectedAt > w.showMs) {
        w.connectedAt = 0;
        w.open = false;
    }
    if (!w.open)
        return;
    if (!ImGui::GetCurrentContext())
        manager::imguiBgfxCreate();
    // Another window (the debug tools, Mods) can have this frame open already.
    w.ownContext = !ImGui::GetCurrentContext()->WithinFrameScope;
    if (w.ownContext) {
        manager::imguiBgfxBeginFrame(sdlWindow);
        w.ownFrame = true;
    }
}

void onlineUiDraw() {
    Window& w = window();
    ImGuiContext* const c = ImGui::GetCurrentContext();
    if (w.open && !onlineMenuOpen() && platform::onlineOn() && c && c->WithinFrameScope) {
        const ImGuiViewport* const vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + 24.0f), ImGuiCond_FirstUseEver,
                                ImVec2(0.5f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(520, 350), ImGuiCond_FirstUseEver);
        if (w.toCorner) {
            w.toCorner = false;
            ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + 16.0f, vp->Pos.y + 16.0f));
            ImGui::SetNextWindowSize(ImVec2(400, 380));
        }
        if (ImGui::Begin("Online co-op (in development)", &w.open, ImGuiWindowFlags_NoCollapse)) {
            const OnlineStatus st = onlineStatus();
            draw(st);
            ImGui::Separator();
            ImGui::TextDisabled(st.host && st.state == OnlineState::Connected && !st.full
                                    ? "Ctrl+O opens this window again, to invite more players."
                                    : "Ctrl+O opens and closes this window.");
        }
        ImGui::End();
    }
    if (w.ownFrame) {
        manager::imguiBgfxEndFrame();
        w.ownFrame = false;
    }
}

bool onlineWindowOpen() {
    return platform::onlineOn() && window().open && !onlineMenuOpen();
}

}  // namespace net
}  // namespace kernel
