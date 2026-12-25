#pragma once
// Host Lua runtime for mods, in its own translation unit so main.cpp's
// unity build never sees Lua or sol2. Step 1: AOM_MOD_LUA_PROBE=1 runs the stack measurement
// once, on the first game fiber to start. Step 2: the loader, one sandboxed
// state per enabled mod, the callbacks and the Mods window. With no mod
// enabled no Lua state exists and every call below returns at once.
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include "../debug/crash_reports.h"

struct SDL_Window;
union SDL_Event;

namespace kernel {
namespace platform {

// Called by the fiber entry trampoline before the thread's entry runs; acts at most once per run.
void modLuaFiberProbe(int threadId);

// The mod API this game provides; a mod.json naming a newer one is refused. Every break bumps it and lists itself
// in docs_site/docs/reference/api_changes.md (the rule: tools/mod_lua_api.txt's header).
inline constexpr int kModApiVersion = 2;
// The game version mod.json's min_game_version is compared with: AOM_VERSION_TAG without its "v".
std::string modsGameVersion();

// Game start: mods/ in the data location, the enabled ids from mods_enabled, developer_mode.
void modsBoot();
// The same from an explicit folder and id list (the headless check in tests/test_kernel.cpp).
void modsStart(const std::filesystem::path& modsDir, const std::vector<std::string>& enabledIds, bool developer);
// Once per game tick, on the game's thread, after the scheduler (main.cpp).
void modsTick();
// Exit: on_save_config and on_unload for each loaded mod, newest first, then every state dropped.
void modsShutdown();

// F12 in developer mode; the event goes to ImGui while the Mods window owns its own ImGui context.
bool modsHandleEvent(const SDL_Event& e);
// After runtime::frameBegin, and before runtime::frameEnd (the debug UI's ImGui frame is open between them).
void modsUiBeginFrame(SDL_Window* window);
void modsUiDraw();
bool modsWindowOpen();
void modsSetWindowOpen(bool open);
bool modsDeveloperMode();
// The colossus surface overlay (debug/ui/surface_viz.h): set by Lua dev.show_surfaces, the Mods window and F1 >
// Inspect; it draws only in developer mode.
bool modsSurfaceOverlay();
void modsSetSurfaceOverlay(bool on);

// A setting from mod.json "settings", with its value from mod_settings.txt (beside mods/) or its default. `value`:
// 0 or 1 for a toggle, the number for a slider, the index into `choices` for a choice.
struct ModSetting {
    std::string id, type, label;  // type: "toggle", "slider" or "choice"
    double min = 0.0, max = 1.0, step = 0.0, def = 0.0, value = 0.0;
    std::vector<std::string> choices;
};

struct ModStatus {
    std::string id, name, version, author, description, minGameVersion, folder;
    int api = 0;
    std::vector<std::string> dependencies;
    // "disabled", "running", "refused" or "errored"
    std::string state;
    std::string reason;  // developer text (F12, the log)
    // The player's text: a string key (options_ui_strings.h, "mods_why_*") and its {arg}; empty when nothing holds it.
    std::string reasonKey, reasonArg;
    std::vector<std::string> errors;
    std::vector<std::string> log;
    bool enabled = false;
    bool hasState = false;
    int callbacks = 0;          // registered
    int disabledCallbacks = 0;  // turned off by an error
    int loads = 0;              // times its main chunk ran this run
    // What its assets did at startup (modsAssets), and where another mod's replace the same group or texture.
    std::vector<std::string> assets, conflicts;
    bool hasAssets = false;  // groups, replaced groups or textures: a change to it applies at the next start
    std::vector<ModSetting> settings;
};
// In load order (the Mods page's order, dependencies first).
std::vector<ModStatus> modsStatus();
int modsLiveStates();
bool modsSetEnabled(const std::string& id, bool on);
bool modsReload(const std::string& id);
// The Mods page's change to a mod's setting (ModSetting::value's meaning), clamped and snapped to its step, saved in
// mod_settings.txt at once; a running mod reads it with settings.get. False for an unknown mod or setting.
bool modsSetSetting(const std::string& mod, const std::string& setting, double value);

// Step 11: the host files beside mods/ are mod_state.txt (load order,
// first-use notice, mods turned off after a failed start) and mod_boot_marker.txt (a start with mods in progress: the
// enabled ids, and in a comment line how many such starts in a row ended without a word before the title).
// main(), after crashReportsPeekLastRun and before anything starts: a marker left by a start that never reached the
// title turns every mod off, and the title says so once, when modsEndsAfterStart says that start failed.
void modsRecoverAfterCrash();
inline constexpr int kModsTurnOff = -1;
// How a start with mods that never reached the title ended, and the unexplained ends in a row before it: the new count,
// the mods staying on, or kModsTurnOff. A kill by the player and a crash the game could not record look the same, so
// the second in a row turns the mods off; an end in the background (Android) is the player's or the system's.
int modsEndsAfterStart(::kernel::debug::LastRun::End end, bool inBackground, int before);
// Before it, for the player's answer to the window after a failed start (gamecore/ui/crash_report_backend.h): the mods
// stay as they are, or all go off whether or not the failed start left its marker.
void modsForgetFailedStart();
void modsTurnOffForStart();
// The title list is up (or kSettledTicks ticks ran, or the game exits): this start with mods counts as good.
void modsBootSettled();
// A mod with an accepted mod.json is on: saves and records made now are modded.
bool modsInForce();
std::vector<std::string> modsInForceList();  // "id version" each, in load order
// Mods' own saved state (mod.save_state): JSON text by mod id, the current
// game's, written beside the card with each save (gamecore/ui/save_character_backend.h), never into the card.
std::map<std::string, std::string> modStateAll();
// A load or a New Game: the current game's states become these; each loaded mod's on_state_loaded runs on the next
// tick.
void modStateReplace(const std::map<std::string, std::string>& states, const char* why);
// The Mods page's switch, applied at once (a mod's assets wait for the restart).
bool modsToggle(const std::string& id, bool on);
// One place earlier (dir -1) or later (1) in the load order: 1 moved, 0 already at that end, -1 a dependency holds it.
int modsMove(const std::string& id, int dir);
bool modsRestartNeeded();
void modsRequestRestart();
bool modsRestartRequested();
bool modsNoticeSeen();
void modsSetNoticeSeen();
std::vector<std::string> modsTurnedOffAtStart();
bool modsTakeRecoveryNotice();  // once, for the title
// A mod zip's size limit, and that of what it unpacks to.
inline constexpr std::uint64_t kModInstallMaxBytes = 1ull << 30;
// Add from file: a .zip, a folder or its mod.json, copied into mods/<id> after its mod.json is accepted. It starts off.
struct ModInstall {
    bool ok = false, replaced = false;
    std::string id, name, why;         // why: developer text
    std::string reasonKey, reasonArg;  // the player's text, as in ModStatus
};
ModInstall modsInstall(const std::filesystem::path& from);
// Developer mode's check for saved files, which modsTick runs every 30 ticks.
void modsCheckFileChanges();

// Step 6a: the asset groups the enabled mods list in mod.json "groups",
// each packed from its groups/<name>/ folder into a NICO.DAT group blob. Read once, before the disc's header is; a
// group that fails names why in `error` and has no blob.
struct ModAssetGroup {
    std::string mod, name, source, error;
    std::vector<std::uint8_t> blob;
    std::size_t entries = 0;
};
// Step 9: every enabled mod's assets, in load order. `replacements` holds
// the mod.json "replace_groups" in force, one per disc group (the last mod in load order wins); `textures` each mod's
// textures/ folder. Conflicts go to the Mods window's per-mod Assets section.
struct ModTextureFolder {
    std::string mod;
    std::filesystem::path folder;
};
struct ModAssets {
    std::vector<ModAssetGroup> groups;        // new groups (mod.json "groups")
    std::vector<ModAssetGroup> replacements;  // `name`: the asset folder; `group`: the disc group it replaces
    std::vector<int> replacedGroups;          // parallel to `replacements`
    // mod.json "replace_tex_groups" in force: a language texture group each, and the disc languages (bit l-1 for
    // language l) it takes; a later mod takes a language from an earlier one.
    std::vector<ModAssetGroup> texReplacements;
    std::vector<int> texGroups;
    std::vector<unsigned> texLanguages;
    std::vector<ModTextureFolder> textures;
};
ModAssets modsAssets();
// The game's texture lookup, after it has read `folders`: replacement files per folder (parallel), and each key two
// mods give, with the one in force.
struct ModTextureConflict {
    std::string key, winner, loser;
};
// A replacement the game could not put in place (NicoOverlay::modProblems), for that mod's Assets section.
void modsNoteAssetProblem(const std::string& mod, const std::string& line);
void modsSetTextureReport(const std::vector<ModTextureFolder>& folders, const std::vector<std::size_t>& files,
                          const std::vector<ModTextureConflict>& conflicts);

// The colossus workbench (gamecore/boss/mod_workbench_backend.h): the mod
// exe registers its tick, run once a frame in developer mode, and its window, drawn while the Mods window is open
// and the workbench is switched on there.
using ModWorkbenchFn = void (*)();
void modsSetWorkbench(ModWorkbenchFn frame, ModWorkbenchFn draw);
bool modsWorkbenchOpen();
void modsSetWorkbenchOpen(bool open);
// Hot reload: a mod's asset group folder (`name` from mod.json "groups"), then the group packed from it as the
// game's start packs it. The pack touches no game state and may run off the main thread.
std::filesystem::path modsGroupFolder(const std::string& mod, const std::string& name);
// The workbench's placement editor and cutscene director: a file in a loaded mod's data/ folder (json.load's paths),
// read as flat leaves ("colossus.x", "keys.2.at.1": arrays from 1) and written through a temporary file.
struct ModJsonLeaf {
    bool isStr = false, isBool = false;
    double num = 0.0;
    std::string text;
};
bool modsDataFile(const std::string& mod, const std::string& rel, std::filesystem::path& out, std::string& err);
bool modsReadDataJson(const std::string& mod, const std::string& rel, std::map<std::string, ModJsonLeaf>& out,
                      std::string& err);
bool modsWriteDataText(const std::string& mod, const std::string& rel, const std::string& text, std::string& err);
bool modsPackGroupFolder(const std::filesystem::path& dir, std::vector<std::uint8_t>& blob, std::size_t& entries,
                         std::string& err);
// A climb checker report (tools/check_climb.py --json): its findings and warnings as text, then, from its first
// pose, the collision groups each check names, for the workbench's overlay.
enum ModClimbKind { kClimbFinding, kClimbWarning, kClimbSteep, kClimbOverhang, kClimbLedge, kClimbPathStop };
struct ModClimbItem {
    int kind = kClimbWarning;
    std::string text;
    std::vector<int> groups;
};
bool modsReadClimbCheck(const std::filesystem::path& p, std::vector<ModClimbItem>& out, std::string& err);

// Step 3's live object list: one isys group's key and the PS2
// addresses of its live members. The game registers the walk (mod_objects_backend.h); without one, Lua's
// `objects` raises and the explorer's Objects tab says so.
struct ModObjectGroup {
    std::uint32_t key = 0;
    std::vector<std::uint32_t> objects;
};
using ModObjectSource = void (*)(std::vector<ModObjectGroup>& out);
void modsSetObjectSource(ModObjectSource source);

}  // namespace platform
}  // namespace kernel
