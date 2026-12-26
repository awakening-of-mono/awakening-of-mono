#include <cstdint>

#include "name_registry_backend.h"
#include "../gamecore/boot/gc_global_var_struct.h"

// Also declared at global scope; a reference, so both scopes bind the one cell 0x40209178 (runScriptStateMachine `lwc1 f0,376(v0)` @0x401481d4).
float& gcGameTime = gcGlobal()->gameTime;

// GAMECORE .rodata 0x4020F2A8 (`lwc1 f1,-3416(v0)` @0x401bb1a4) = 0x3F400000 = 0.75f, the camera pause-rise finish threshold.
// Global scope and an object (not a window reference) to match its one `extern float` declaration; safe only because the cell is .rodata.
float g_pauseRiseTimeThreshold = 0x1.8p-1f;  // 0x3F400000 == 0.75f  @ GAMECORE .rodata 0x4020F2A8

namespace gamecore {

// --- main-RAM (0x000xxxxx) decompiler aliases ---
// sect=0 SHN_UNDEF imports defined in NICO.DAT as load-time pointers (sect-1 base + 0x40), so 0 is the un-linked pre-link word.
// CHOOSE_LANGUAGE_LAYOUT carries a host token instead, chooseLangScript 0x4013BA80, so st_gameflow's 0x401146E0 spin (waiting on 0x40209DF8) can exit.
unsigned int ScriptSpriteMenuObjDef_SPRITE_CHOOSE_LANGUAGE_LAYOUT =
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::chooseLangScript);
// sym_idx 1903 (`lw a0,0(v0)` @0x4016B480): NICO.DAT stores addend 0x40 under one R_MIPS_32, a load-time pointer; 0 is the un-linked word.
unsigned int ScriptSpriteMenuObjDef_SPRITE_PAUSE = 0;  // NICO sect4+0x00 addend 0x40
// The one home for the DldSysUndefSymbol word: KERNEL .data 0x40032F84 holds the code word of getCallerAddress (preview 0x4000B330), the loader's unresolved-import value; name_registry::relocateDataCodeWords writes its handle there.
// 0x40032F94 is NOT this cell: it is the +0x10-stale decoded operand of a sect=0 import, a neighbouring word holding 0x20000000.
constexpr std::int32_t kDldSysUndefSymbolValue = static_cast<std::int32_t>(
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::getCallerAddress));  // *(0x40032F84)
int DldSysUndefSymbol = kDldSysUndefSymbolValue;
#ifdef _MSC_VER
#pragma comment(linker, "/alternatename:?g_nullSentinel@gamecore@@3HA=?DldSysUndefSymbol@gamecore@@3HA")
// The manager-namespace declarations name the same cell.
#pragma comment(linker, "/alternatename:?DldSysUndefSymbol@manager@@3HA=?DldSysUndefSymbol@gamecore@@3HA")
#elif defined(__APPLE__)
__asm__(".globl __ZN8gamecore14g_nullSentinelE\n"
        ".set __ZN8gamecore14g_nullSentinelE, __ZN8gamecore17DldSysUndefSymbolE\n"
        ".globl __ZN7manager17DldSysUndefSymbolE\n"
        ".set __ZN7manager17DldSysUndefSymbolE, __ZN8gamecore17DldSysUndefSymbolE\n");
#else
extern int g_nullSentinel __attribute__((alias("_ZN8gamecore17DldSysUndefSymbolE")));
}  // namespace gamecore
namespace manager {
extern int DldSysUndefSymbol __attribute__((alias("_ZN8gamecore17DldSysUndefSymbolE")));
}  // namespace manager
namespace gamecore {
#endif
// SCameraModeConditionParam_INSURANCE: runtime-linked DATA import (sect=0) read by cameraModeConditionMatcher; in no local symbol table.
// UNRECOVERABLE: this cell's real VALUE. What IS recoverable from disasm (0x401C75D8..7604):
//   lui v0,HI16 / lw a0,LO16(v0)          -> a0 = *(&DldSysUndefSymbol).  The
//                                             operand decodes 0x2f94 because it is a sect=0
//                                             DATA import; the cell is 0x40032F84.
//   lui v1,HI16(sym) / addiu s0,v1,LO16   -> s0 = &SCameraModeConditionParam_INSURANCE
//   beq a0,s0,trap                        -> trap() only if the import's resolved address
//                                             happens to equal the fixed DldSysUndefSymbol
//                                             sentinel value, i.e. only if the DYNAMIC LOADER
//                                             failed to resolve this import.
// That failure mode is PS2-hardware/dynamic-loader-specific (Rule 4a): everything in this host
// port is statically linked, so "did this import fail to resolve" cannot occur here by
// construction -- the trap side is unreachable on host and is not modelled; the cell exists so
// the SUCCESS side (`*(int32_t*)&SCameraModeConditionParam_INSURANCE`, read once at 0x401C75FC)
// has real storage. Zero-initialized per the "PS2 globals mapped 1:1 but ZEROED" convention
// (unrecoverable content, recoverable address/name/access pattern).
int SCameraModeConditionParam_INSURANCE = 0;

// --- named game globals ---
// GAMECORE .bss 0x4022B7F0 / 0x4022B7F4: set*PathColiGroup (0x401D9A58/68) write them, getPathColiGroupByType reads both.
unsigned int& g_bossPathColiGroup =
    *reinterpret_cast<unsigned int*>(static_cast<std::uintptr_t>(cell::gamecore::bossPathColiGroup));
float g_currentGameTimeScale = 0.0f;
unsigned int g_gripAnimFlag = 0;
// Retail camera-option cells: from the reloc addends (symBase 0x4022c290 + 0x224..0x234), not the naive lui/addiu concat, which is 0x10000 high.
void* sightOnRevCntrlUD = nullptr;
void* freeModeRevControlLR = nullptr;
void* freeModeRevControlUD = nullptr;
void* freeModeRevAngleVelRatio = nullptr;
// 0x40208FE0 (getBossOrOverrideInterestPos) is read straight from the seeded window; do not shadow it with a host array.
unsigned short g_stageLoadRequestFlag = 0;
unsigned short g_stageLoadedFlag = 0;
int g_stageLoadCounter = 0;
unsigned int& g_horsePathColiGroup =
    *reinterpret_cast<unsigned int*>(static_cast<std::uintptr_t>(cell::gamecore::horsePathColiGroup));

// The preview LoadAreaGroupData list head, gcGlobalVar+0x7B8: the cell itself, which
std::uint32_t& g_loadAreaGroupDataHead =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::gamecore::loadAreaGroupDataHead));

// Blood-effect emitter cells, GAMECORE .data 0x40209E20..0x40209E38 (preview effect_blood_init
// 0x40147868 stores; the getters at 0x40148040.. hand the same addresses to scripts).
int& g_bloodParticleCount = *reinterpret_cast<int*>(static_cast<std::uintptr_t>(cell::gamecore::bloodParticleCount));
float& g_bloodEmitParam_f12 = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::bloodEmitParamF12));
float& g_bloodEmitParam_f13 = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::bloodEmitParamF13));
float& g_bloodEmitParam_f14 = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::bloodEmitParamF14));
float& g_bloodEmitParam_f15 = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::bloodEmitParamF15));
float& g_bloodEmitParam_f16 = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::bloodEmitParamF16));
float& g_bloodEmitParam_f17 = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::bloodEmitParamF17));

// --- misc effect/time globals referenced by the integrated RE ports ---
// GAMECORE .bss 0x402160BC: effectClearDamageWork clears it (0x40148018), effectSetDamageWork counts in it.
unsigned int& g_effectDamageWork =
    *reinterpret_cast<unsigned int*>(static_cast<std::uintptr_t>(cell::gamecore::effectDamageWork));

// Unreferenced: the cells these stood for resolved to real addresses (0x40209CD8, 0x40214520, 0x40214458/40/528); do not re-bind a port to them.
int32_t gStageTableBase = 0;   // *(0x40100000) loaded stage-table root
int32_t gFunc18ad0Global = 0;  // s8 group-link param object
int32_t gExitFill1[5] = {0, 0, 0, 0, 0};
int32_t gExitWorkList[5] = {0, 0, 0, 0, 0};
int32_t gExitFill3[5] = {0, 0, 0, 0, 0};

// --- gScriptDispObjGroupHead — the NICO script-object dispatch group (LEG-2 group-key fix) ---
// GAMECORE .bss base + 0 (sym_idx=4 sect=11, addend 0): the anonymous group scriptTaskMainLoop (0x4010aad4) iterates and loadObj registers nico_defaultAI objects into.
int32_t& gScriptDispObjGroupHead =
    *reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::scriptDispObjGroupHead));

// --- leg7(script-vm): GAMECORE anon .bss player-work blocks (sym_idx=4 sect=11, sized offsets) ---
// .bss+0x9FF0: player hang-point table, 4 records of stride 0x18 (HAND_L, HAND_R, FOOT_L, FOOT_R), written by player_initHangPointWork.
// .bss+0xA060: player slip-effect block, written by player_initSlipEffect (all 0 except +0x1c = 1, +0x38 = 2).
uint32_t gPlayerHangPointTable[0x60 / 4] = {};  // GAMECORE .bss+0x9FF0
uint32_t gPlayerSlipEffectWork[0x40 / 4] = {};  // GAMECORE .bss+0xA060

// --- gPlayerAttackPowerAccum (GAMECORE anon .bss+0x4A00) — LEG-8 wave-5 LANE P ---
// Attack-power accumulator (float), written by updatePowerWork (0x4011AA60); distinct from the grip cell.
float gPlayerAttackPowerAccum = 0.0f;  // GAMECORE .bss+0x4A00

// --- gAttackEffectWork (GAMECORE anon .bss+0x1B560) — the two attack-effect records ---
// Two attack-effect records of stride 0x18 at .bss+0x1B560 / +0x1B578 (setrollup / startAttackEffect), abutting the cell gaugeHighlightWork.
uint32_t (&gAttackEffectWork)[0x30 / 4] = *reinterpret_cast<uint32_t (*)[0x30 / 4]>(
    static_cast<std::uintptr_t>(cell::gamecore::attackEffectWork));  // .bss+0x1B560

alignas(16) uint32_t gPlayerColfitBlock[0x60 / 4] = {};  // GAMECORE .bss+0x7C90

// --- gWeaponSpriteStatus (GAMECORE anon .bss+0x1B590) ---
// 9 records of stride 0x20, initialised by initWeaponSpriteStatus (0x401a9868).
uint32_t (&gWeaponSpriteStatus)[0x120 / 4] = *reinterpret_cast<uint32_t (*)[0x120 / 4]>(
    static_cast<std::uintptr_t>(cell::gamecore::weaponSpriteStatus));  // .bss+0x1B590

// --- gBgmScriptFieldShift (GAMECORE anon .bss+0x4BB0) — de-fused from iRam00000000 ---
// dsrav shift amount for the BGM bitfield: written by initBgmScript (0x4012c760, = 59), read by bgmBossChangeTrack.
int32_t gBgmScriptFieldShift = 0;  // GAMECORE .bss+0x4BB0

extern uint8_t* const gMcBootInfoBuf;
extern uint8_t* const gMcBootInfoBuf =
    reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::mcBootInfoBuf));

extern std::uint8_t* const gcGlobalVar;
extern std::uint8_t* const gcGlobalVar =
    reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::gcGlobalVar));

std::int32_t& gcGlobalVar_mc_save_state =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::mcSaveState));
std::int32_t& gcGlobalVar_mc_state =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::mcState));
std::uint32_t (&gcGlobalVar_layerStrArray)[16] =
    *reinterpret_cast<std::uint32_t (*)[16]>(static_cast<std::uintptr_t>(cell::gamecore::layerStrArray));

// --- the six stage-grid cells, bound INTO gcGlobalVar rather than duplicated -----------------
// getStageIDWithOffset (0x401214B0) base 0x402097E8 (`addiu ...,-26648` subtracts) + 0x38..0x54, inside gcGlobalVar; the two int cells are converted with cvt.s.w on use.
std::int32_t& stageAreaCellsX =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::stageAreaCellsX));
std::int32_t& stageAreaCellsZ =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::stageAreaCellsZ));
float& stageChipSizeX = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::stageChipSizeX));
float& stageChipSizeZ = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::stageChipSizeZ));
float& stageOriginWorldX = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::stageOriginWorldX));
float& stageOriginWorldZ = *reinterpret_cast<float*>(static_cast<std::uintptr_t>(cell::gamecore::stageOriginWorldZ));

// --- the REST of the stage-grid block, same base, same treatment -----------------------------
// More cells off the same 0x402097E8 base; the displacement and `lw` width are on each line.
std::int32_t& stageChipTable = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageChipTable));  // 0x40121320 lw v1,8(a0)
std::int32_t& stageOriginCellX = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageOriginCellX));  // 0x4011c874 lw s1,40(v1)
std::int32_t& stageOriginCellZ = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageOriginCellZ));  // 0x4011c880 lw s0,44(v1)
std::int32_t& stageAreaCountX = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageAreaCountX));  // 0x40120b64 lw v0,48(a3)
std::int32_t& stageAreaCountZ = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageAreaCountZ));  // 0x40120b24 lw a1,52(a3)
std::int32_t& stageChipCountX = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageChipCountX));  // 0x40121154 lw v1,72(a3)
std::int32_t& stageChipCountZ = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageChipCountZ));  // 0x4012116c lw v0,76(a3)
std::int32_t& stageChipNum = *reinterpret_cast<std::int32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageChipNum));  // 0x4012132c lw v0,88(a0)
std::uint32_t& seamlessStageObjListHead = *reinterpret_cast<std::uint32_t*>(
    static_cast<std::uintptr_t>(cell::gamecore::stageAlignParamListHead));  // 0x40124e0c lw s0,-12868(v0)

float& gcGameTime = gcGlobal()->gameTime;
float& gcUsedPacketBufferSize = gcGlobal()->usedPacketBufferSize;
std::uint32_t& gcParticleCount = reinterpret_cast<std::uint32_t&>(gcGlobal()->ptclCounter);
float& gcGameInvDelta = gcGlobal()->gameDeltaInv;

// --- the last four of the 27, each with its own base -----------------------------------------
// iRam40100210 is the gcGlobalVar block base (demo_end2 uses it as `&it + 0x190`); uRam40100228 is a 64-bit `sd` (0x4010b9c8).
std::uint32_t& playerCtrlButton0 = reinterpret_cast<std::uint32_t&>(gcGlobal()->playerControlButtonContext[0]);
std::uint32_t& playerCtrlButton1 = reinterpret_cast<std::uint32_t&>(gcGlobal()->playerControlButtonContext[1]);

// --- gDemoTitleStateB780 (GAMECORE anon .bss+0x1B780) — de-fused from iRam00000000 ---
// Written twice by demo_title (0x401b171c / 0x401b1740), never read; the offset needs the +1 carry (0x20000 - 0x4880 = 0x1B780).
// UNRECOVERABLE: the NAME is a choice, not a derivation. With no reader anywhere in the module
// there is nothing to infer the semantics from, so this is named for its writer and offset.
// Tie-breaker: keep it obviously provisional rather than invent a plausible-sounding meaning.
// The demo_title port reproduces only the FIRST write (`= 0`);
// the second (`sw v2`) is missing. Separate port job, recorded there.
int32_t gDemoTitleStateB780 = 0;  // GAMECORE .bss+0x1B780

int32_t gLeoTorchScriptCtrlState = 0;  // GAMECORE .bss+0x7460

// --- gSubMenuIdMirrorSlot3 (GAMECORE anon .bss+0x71F8) - de-fused from iRam00000000 ---
// Mirrors the selected sub-menu id for slot 3; read only through pointer table 0x4020A230[3], so bound at the address that table publishes.
std::int32_t& gSubMenuIdMirrorSlot3 =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::subMenuIdMirrorSlot3));  // .bss+0x71F8

// --- gDemoOp2Skipped (GAMECORE anon .bss+0x71E0) - de-fused from iRam00000000 ---
// Latches 1 when the player skipped the OP2 attract demo (demo_op2's finish loop); read by cleanupDemo2AndReleaseGame (fade + opflow bit3).
// Bound by address, not a fresh object: the producer (demo_op2.h) writes 0x40216BE0 directly, so a host object would always read 0.
std::int32_t& gDemoOp2Skipped =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::demoOp2Skipped));  // .bss+0x71E0

// --- time-attack cells ---

// time_attack_search's three cells, GAMECORE .bss+0x4C98 / +0x4C9C / +0x4CA0: bossStatGetFromIconGObj's
// two outs, then the row index into the best-time array.
int32_t& gTimeAttackSekibanBossIdx =
    *reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::timeAttackSekibanBossIdx));
int32_t& timeAttackKaisouSelect =
    *reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::timeAttackKaisouSelect));
int32_t& gTimeAttackBestTimeBossIdx =
    *reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::timeAttackBestTimeBossIdx));

float& timeAttackBestTime = *reinterpret_cast<float*>(
    static_cast<std::uintptr_t>(cell::gamecore::timeAttackBestTime));  // GAMECORE .data, sect5 addend 0xFA8

// --- SH_WeaponListDEFAULT (GAMECORE runtime-linked weapon-list dispatch) — LEG-8 wave-5 LANE R ---
// Boot-linked import (sect=0, addr 0) whose +0x10 selectWeaponCycle reads; zero-init is the data-unloaded state.
extern "C" uint32_t SH_WeaponListDEFAULT[8] = {};  // GAMECORE boot-linked weapon-list head

extern "C" uint32_t SH_HorseTypeDEFAULT[10] = {};  // GAMECORE boot-linked horse-variant table

// --- SParticleSheetData_S_* (sword-FX particle-sheet imports) — LEG-8 LANE S ---
// Boot-linked particle-sheet imports (sect=0) whose ADDRESS cleanupSpriteObjectArray stores; zero = unstreamed, never dereferenced.
extern "C" uint32_t SParticleSheetData_S_GLOW[8] = {};       // idx 2825 (sect0/addr0)
extern "C" uint32_t SParticleSheetData_S_AURA[8] = {};       // idx 2011 (sect0/addr0)
extern "C" uint32_t SParticleSheetData_S_FLARE[8] = {};      // idx 223  (sect0/addr0)
extern "C" uint32_t SParticleSheetData_S_LINE[8] = {};       // idx 1059 (sect0/addr0)
extern "C" uint32_t SParticleSheetData_S_LINE_BOSS[8] = {};  // idx 2332 (sect0/addr0)

// --- SeList_sword_test (sword-test SFX list import) — LEG-8 LANE S ---
// Boot-linked SE-list import (sym_idx 570) read once by playSwordSoundCached; zero = unstreamed.
extern "C" uint32_t SeList_sword_test = 0;  // idx 570 (sect0/addr0)

// --- SParticleSheetData_S_REACTION / _SUB (boss weak-point reaction sheets) ---
// Same import class, but LOADED (`lw rY,0(rX)`) by smoothEffectAlpha / computeScalarLerpNormalizeChain; zero = no emitter.
extern "C" uint32_t SParticleSheetData_S_REACTION[8] = {};      // idx 3002 (sect0/addr0)
extern "C" uint32_t SParticleSheetData_S_REACTION_SUB[8] = {};  // idx 67   (sect0/addr0)

// --- ScriptRequestEffectDef_PLA_SLIP (player slip effect def) ---
// Same import class (sym_idx 2326); read as ExecEff's a0 by player_updateSlipEffect (0x401859E0).
extern "C" uint32_t ScriptRequestEffectDef_PLA_SLIP[8] = {};  // idx 2326 (sect0/addr0)

uint32_t gBossSearchCollisionEffectWork[0x70 / 4] = {};  // GAMECORE .bss+0x1B710

float gBossSearchApproachRate = 1.0f;        // GAMECORE .data 0x4020A598
float gBossSearchPlaneScale = 0.099999994f;  // GAMECORE .data 0x4020A5A0

// --- g_stageManagerState / g_stageLayoutData: GAMECORE .data 0x40209CD4 / 0x40209CD8 ---
// 0x401282F8 stores them (reloc addends 0xEE4 / 0xEE8 on .data 0x40208DF0) and the stream task
// 0x40127AF0 reads the same words, so the host storage is the PS2 cell itself.
uint32_t& g_stageManagerState = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(cell::gamecore::stageManagerState));
uint32_t& g_stageLayoutData = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(cell::gamecore::stageLayoutData));

// --- LANE 3: g_weaponMarkerData (sword-glint marker block, GAMECORE .data) ---
// sprWeaponSetMarker (0x401b49c8) writes pos (sq) -> 0x4020A6A0, dir (sq) -> 0x4020A6B0, enable (sw) -> 0x4020A6C0: a 0x24-byte block.
// Static .data initialiser: pos = dir = (0,0,0,1.0), enable = 0.
struct WeaponMarkerData {
    float position[4];   // 0x4020A6A0  (sq)
    float direction[4];  // 0x4020A6B0  (sq)
    int enable;          // 0x4020A6C0  (sw)
};
WeaponMarkerData g_weaponMarkerData_canonical = {
    {0.0f, 0.0f, 0.0f, 1.0f},  // position  (hex 00 00 00 00 / 00 00 00 00 / 00 00 00 00 / 00 00 80 3f)
    {0.0f, 0.0f, 0.0f, 1.0f},  // direction (hex 00 00 00 00 / 00 00 00 00 / 00 00 00 00 / 00 00 80 3f)
    0                          // enable (hex 00 00 00 00)
};

// --- gamecore::g_weaponMarkerData (array symbol demanded by the gate) ---
// The 32-byte array the misported sprWeaponSetMarker consumer indexes; the same static initialiser for [0..31].
uint8_t g_weaponMarkerData[32] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // position.x, position.y
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3f,  // position.z, position.w = 1.0f
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // direction.x, direction.y
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3f,  // direction.z, direction.w = 1.0f
};

// --- bootmccheck (0x40130fc0) / bootscelogo (0x40131488) sprite-menu SM globals ---
// Separate zero-initialised storage for the cells below (addresses on each line).
void* g_bootMcSelf = nullptr;  // 0x40209DF0
int32_t g_bootMcState = 0;     // 0x40209DE4
int32_t g_bootMcResult = 0;    // 0x40209DE8
void* g_bootMcMgr = nullptr;   // 0x40209DF0 (layer-table base via lw 4(self))
uintptr_t g_bootMcDrawBase = static_cast<uintptr_t>(cell::gamecore::gcGlobalVar);    // 0x40209000
int32_t g_bootSceState = 0;                                                          // 0x40209DF4
uintptr_t g_bootSceTimerBase = static_cast<uintptr_t>(cell::gamecore::gcGlobalVar);  // 0x40209000

// --- AOM_FRONTEND link-frontier: st_opflow / st_mcBootChk / horse-advertise globals ---

// g_mcBootErrorCode is NOT a separate cell.  st_mcBootChk's eleven state relocations all carry
// truetarget=0x40209de4 -- the SAME cell as g_bootMcState above -- so a second storage under this
// name would leave the bootmccheck state machine's input permanently 0.

// Retail global-init done flag polled by st_mcBootChk.
int32_t g_mcBootGlobalInit = 0;  // retail 0x4023d364

// g_currentHorseCharaId is gcGlobalVar+0x754, the one cell gStatLoad/Reload/Unload/RestartHorseChara
// all name (sect 5 LO16 addend 0x964).  A reference, not a fresh int: a private copy hid the load
// from gStatRestartHorseChara, which reads the PS2 cell.
int32_t& g_currentHorseCharaId =
    *reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::currentHorseCharaId));

// rootscripttest (0x40188320) reads and clears it, updateBossCloudMarker raises it (0x40187B64): GAMECORE .data 0x4020A348 (sect=5 addend 0x1558).
int32_t& g_bossRootScriptGate =
    *reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::bossRootScriptGate));

// gamecore-scope low-RAM flag the mc-boot path writes; separate from the manager-scope twin.

int32_t g_demoOp1DemoData = 0;

int32_t g_op1PlayerOrientRec = 0;
int32_t g_op1HorseOrientRec = 0;
int32_t g_op1GirlBOrientRec = 0;
int32_t g_op1BirdBOrientRec = 0;
int32_t g_op1LeafOrientRec = 0;

// [host] Ordered OP1 participant list {obj, orientRec}: the host registers all four into one group, so SCRGetFirstObj alone would surface only the last; 0 = fall back to the group-iterate path.
int32_t g_op1Participants[8] = {0, 0, 0, 0, 0, 0, 0, 0};
int32_t g_op1ParticipantRecs[8] = {0, 0, 0, 0, 0, 0, 0, 0};
int32_t g_op1ParticipantCount = 0;

int32_t g_lwsDemoOrientMgr = 0;

// [host] The title demo's reconstructed iRam00000000 cell ([0] TitleCameraOrient record, [8] demoId); separate from the OP1 cell, repointed by aom_hostEntry_demo_title.
int32_t g_demoTitleIRam = 0;

// [host] The title demo's own obj + demo-manager block, separate from OP1's, so aom_demoCommonDrive never steps the title curCut.
int32_t g_demoTitleObj = 0;
int32_t g_demoTitleDemoData = 0;

void* g_seamlessHighModelDispDistDefault = nullptr;    // stage.h:96
void* g_seamlessMiddleModelDispDistDefault = nullptr;  // stage.h:98

// GAMECORE .data 0x40209DDC: bgmEnvTickProckMask writes it (0x4012C758), bgmBossChangeTrack reads it (0x4012B144).
uint32_t& g_bgmEnvTickProckMask =
    *reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(cell::gamecore::bgmEnvTickMaskFlag));

// Runtime-linked import VALUES exported by NICO.DAT root DEFAULT modules: each holds the DEREFERENCED word (`lw a0,0(sym)`), filled by the boot path; 0 until resolved, so consumers skip as the un-linked binary would.
uint32_t g_scrIntrDefGameNewStart = 0;   // = *(&ScrIntrDef_GAME_NEWSTART)  (resident ScrIntrDef obj)
uint32_t g_scrIntrDefGameLoadStart = 0;  // = *(&ScrIntrDef_GAME_LOADSTART) (resident ScrIntrDef obj)
uint32_t g_scrIntrDefGameEnding = 0;     // = *(&ScrIntrDef_GAME_ENDING)    (resident ScrIntrDef obj)
uint32_t g_scrIntrDefJumpHokora = 0;     // = *(&ScrIntrDef_JUMP_HOKORA)    (resident ScrIntrDef obj)
uint32_t g_adpcmSeqOpening = 0;          // = *(&AdpcmSeq_opening)          (resident BGM-seq descriptor)
// AdpcmSeq_save_point (sym_idx 562, title_gallery retail 0x401C8B18/30), same family.
uint32_t g_adpcmSeqSavePoint = 0;  // = *(&AdpcmSeq_save_point)       (resident BGM-seq descriptor)
// AdpcmSeq_Mount_lake_amb13 (sym_idx 2172, title_gallery_end_request retail 0x401C8B98/B0): a different import from the gallery-entry one.
uint32_t g_adpcmSeqMountLakeAmb13 = 0;  // = *(&AdpcmSeq_Mount_lake_amb13)  (resident BGM-seq descriptor)
// AdpcmSeq_battle_14 / _pinch_14 (bgmBossChangeTrack 0x4012A748/4C): the 2-entry battle/pinch table its index selects from.
uint32_t g_adpcmSeqBattle14 = 0;  // = *(&AdpcmSeq_battle_14)        (resident BGM-seq descriptor)
uint32_t g_adpcmSeqPinch14 = 0;   // = *(&AdpcmSeq_pinch_14)         (resident BGM-seq descriptor)

// ScrIntrDef_TIMEATTACK_MENU_START (sym_idx 73), read at 0x401144b8 and 0x4012a698; same family.
uint32_t g_scrIntrDefTimeAttackMenuStart = 0;  // = *(&ScrIntrDef_TIMEATTACK_MENU_START)

// --- the six per-demo STARTER imports (GAMECORE sect=0 runtime-linked GameObject cells) ---
// Per-demo STARTER imports: `lw rY,0(&sym); lw rZ,8(rY)`. Each holds the word at its import; consumers do the +8 load.
// A value stand-in: no site tests the loaded word against DldSysUndefSymbol. 0 = un-linked.
uint32_t g_demoStarterOp2 = 0;  // = *(&GameObject_DEMO_OP2_STARTER)
// OP1 and TITLE are bound to the words their host publishers fill (aom_spawnDemoOp1 / aom_spawnDemoTitle), not given dead cells.
// OP1 has its own storage: the old alias, gamecore::iRam00000000, is a shared placeholder that clearBgmGlobals zeroes and three bodies dereference.
// TITLE stays aliased: its publisher writes g_demoTitleIRam by name, so de-aliasing would sever the publish.
uint32_t g_demoStarterOp1Cell = 0;  // dedicated storage for *(&GameObject_DEMO_OP1_STARTER)
uint32_t& g_demoStarterOp1 = g_demoStarterOp1Cell;
uint32_t& g_demoStarterTitle = reinterpret_cast<uint32_t&>(g_demoTitleIRam);

// Preview 0x40209CF0 (GAMECORE sect 5 symBase 0x40208DF0 + 0xF00): written by initWorldLayout /
// deleteWorldLayout, read by GetWorldLayoutSheetSegHeader; those three are its only accesses.
uint32_t g_worldLayoutSheetSegHeader = 0;

// AdpcmSeq_MONO_VOICE_05 (sym_idx 1629, 0x40114108/18), read as `lw a0,0(s0)` for bgmStandby.
// The host name is a misnomer, kept deliberately.
// No publisher resolves it, so it stays 0 (no BGM), as the un-linked binary would.
uint32_t AdpcmSeq_MONO_VOICE_05 = 0;  // = *(&AdpcmSeq_MONO_VOICE_05) (resident BGM-seq descriptor)
// ---------------------------------------------------------------------------------------------

}  // namespace gamecore

// --- leg9 full-body UNIFIED-UNBLOCK: MotOriKind_* collision-reaction dispatch markers ---
// Boot-linked imports collisionSubtaskDispatch compares row handlers against; each holds the word at its import, 0 until the resident module links. C linkage to match collision_subtask.h.
extern "C" {
uint32_t MotOriKind_TURN = 0u;
uint32_t MotOriKind_GLOBAL_XP = 0u;
uint32_t MotOriKind_GLOBAL_XM = 0u;
uint32_t MotOriKind_GLOBAL_ZP = 0u;
uint32_t MotOriKind_GLOBAL_ZM = 0u;
uint32_t MotOriKind_SLOPEHEAD_TURN = 0u;
uint32_t MotOriKind_WINDDIR = 0u;
uint32_t MotOriKind_WINDINVDIR = 0u;
uint32_t MotOriKind_WINDINVDIR_NATIVESPEED = 0u;
uint32_t MotOriKind_ADD_ROOTPOS_OFFSET = 0u;
uint32_t MotOriKind_SLOPETAIL_TURN = 0u;
uint32_t MotOriKind_RADICON_TURN = 0u;
uint32_t MotOriKind_FORCE_RADICON_MAXLEFTTURN = 0u;
uint32_t MotOriKind_FORCE_RADICON_MAXRIGHTTURN = 0u;
uint32_t MotOriKind_RADICON_TURN_INVERSE = 0u;
uint32_t MotOriKind_MOTPLAYSPEEDUP = 0u;
uint32_t MotOriKind_MOTPLAYSPEEDDOWN = 0u;
uint32_t MotOriKind_MOTPLAYSPEEDDOWN2 = 0u;
uint32_t MotOriKind_AIRRESIST_MOVE = 0u;
uint32_t MotOriKind_SLIP = 0u;
uint32_t MotOriKind_NOCLIMBABLESLIP = 0u;
uint32_t MotOriKind_CTRLCHANGE = 0u;
uint32_t MotOriKind_WALLAVOIDTURN = 0u;
uint32_t MotOriKind_WALLATTACKTURN = 0u;
uint32_t MotOriKind_CURRENTOBJECTSELECTOR = 0u;
}

// g_stageDataBase: v1 of gcGetStageData's xor/movz guard (= &SH_StageDataDEFAULT); starts equal to the DldSysUndefSymbol marker so the guard yields null until the boot repoints it.
namespace gamecore {
// The marker IS the DldSysUndefSymbol word, the code word an unresolved import holds.
uint32_t* const kUnresolvedStageDataMarker =
    reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(kDldSysUndefSymbolValue));
uint32_t* g_stageDataBase = kUnresolvedStageDataMarker;  // v1 = &SH_StageDataDEFAULT (unresolved == marker)

// Same pair for &SH_BossStatusDEFAULT (sym_idx 736; guard at 0x4010ef98); repointed by loadBossStatusRootModule().
uint32_t* g_bossStatusBase = kUnresolvedStageDataMarker;  // v1 = &SH_BossStatusDEFAULT (unresolved == marker)

// Same pair for &SH_GameObjectStatusDEFAULT (bossStatInit 0x4010F4A8, guard at 0x4010F4E0/E8).
uint32_t* g_gameObjectStatusBase = kUnresolvedStageDataMarker;  // a0 = &SH_GameObjectStatusDEFAULT
}  // namespace gamecore

namespace manager {

// iRam00000000 — *(int*)0x40000000 null-RAM sentinel the chara-geometry pipeline
// (CalcNodeInterp 0x4023c530, AddSubGeometry 0x402474d0) compares packed-resource
// pointers against. 0 in the unwired preview (low-RAM word stays 0). LEG-8.
std::uint32_t& windowMouseStatus = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::windowMouseStatus});
float& windowCursorX = *reinterpret_cast<float*>(std::uintptr_t{cell::manager::windowCursorX});
float& windowCursorY = *reinterpret_cast<float*>(std::uintptr_t{cell::manager::windowCursorY});
std::uint32_t& windowCursorZ = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::windowCursorZ});
std::uint32_t& windowCursorW = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::windowCursorW});
std::uint32_t& windowListHead = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::windowListHead});
std::uint32_t& windowListTail = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::windowListTail});
std::int32_t& windowDisplayModeValue =
    *reinterpret_cast<std::int32_t*>(std::uintptr_t{cell::manager::windowDisplayMode});

// The kPrintf work (RETAIL MANAGER .data 0x4031EEA0): +4 the font slot, +0xB0 the static
// DMA/GIF packet of the font's GS registers, and the ASCII->EUC table (0x403253B8) less 32 entries:
// the LO16 at 0x402155CC folds the c-32 bias, so the path string at 0x40325378 itself is never read.
std::int32_t& kPrintfFontSlot = *reinterpret_cast<std::int32_t*>(std::uintptr_t{cell::manager::printfFontSlot});
std::uint64_t& kPrintfFontRegPacket =
    *reinterpret_cast<std::uint64_t*>(std::uintptr_t{cell::manager::printfFontRegPacket});
const std::uint16_t& kPrintfAsciiEuc =
    *reinterpret_cast<const std::uint16_t*>(std::uintptr_t{cell::manager::strKanji16FontPath});

// The FS effect list head (effectReset frees from it) and the fog record effectSet applies as rec 1.
std::uint32_t& fsEffectListHead = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::fsEffectListHead});
std::uint32_t& fsEffectFogRecord = *reinterpret_cast<std::uint32_t*>(std::uintptr_t{cell::manager::fsEffectFogRecord});

int32_t objectManagerResourceInfo = 0;

// MANAGER .data 0x40310680: the 16-bit layout sequence number the matBlock builders and getSeqNo
// (0x40270B60) all increment in place.
int16_t& layoutSeqNo = *reinterpret_cast<int16_t*>(static_cast<std::uintptr_t>(cell::manager::layoutSeqNo));

int32_t debugLineCurAttribute = -1;

// Runtime-linked MotRootDyn_* imports (sect=0) ExecCharaGeometry passes as the last argument of two call pairs; each holds the dereferenced word, 0 unwired.
uint32_t MotRootDyn_AFTERADD = 0;
uint32_t MotRootDyn_AFTERPOSADD = 0;
uint32_t MotRootDyn_AFTERPOSADD_NOSKEL = 0;
uint32_t MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY = 0;

// The "no root dynamics" MotRootDyn_* entries; with all three 0 a 0 motKind matches and useShift = false (the no-root-dynamics behaviour).
uint32_t MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB = 0;
uint32_t MotRootDyn_NOROOTDYNAMICS_VEL = 0;
uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE = 0;

uint32_t gFogParamDefaultRom[10] = {
    0x00000001u, 0x42480000u, 0x44960000u, 0x437F0000u, 0x00000000u,
    0x3F800000u, 0x00000014u, 0x000000BAu, 0x000000BEu, 0x000000B1u,
};
// [0..9] = .bss+0xC8 (destB), [10..19] = .bss+0xF0 (destA).  Zero-init = PS2 NOBITS fill.
uint32_t gFogParamBlock[20] = {};

}  // namespace manager

namespace ios {

void (*g_memoryDebugCallback)(void*) = nullptr;

}  // namespace ios

// --- global-namespace symbols ---
unsigned int& g_nowExecEventScriptObj = *reinterpret_cast<unsigned int*>(
    static_cast<std::uintptr_t>(cell::gamecore::nowExecEventScriptObj));  // GAMECORE .data

// --- Dynamics-subtree globals.
namespace manager {
// ExecAnimeTableInfo's context cells, MANAGER .data 0x403139D8/DC/E0/E4/E8: written by its
// prologue (get_chara_root_dynamics_subtree.h) and by ExecEff, read by the event walker.
unsigned int animeTableExecObj = 0, animeTableExecCharaClass = 0;
int animeTableExecGeometryPointer = 0;
unsigned int animeTableExecParam3 = 0, animeTableExecParam4 = 0;
}  // namespace manager

namespace manager {
std::uint32_t& padHistoryWriteIndex =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::padHistoryWriteIndex));
std::uint32_t& padHistoryCount =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::padHistoryCount));

// Exact port of mcMainNeedCluster (PREVIEW MANAGER 0x403111A0)
// One signed word in MANAGER .data that initMcManager writes; bound in place, not copied.
std::int32_t& mcMainNeedCluster =
    *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::manager::mcMainNeedCluster));
}  // namespace manager

// ================================ ControlMode_* IMPORT CELLS ================================
// sect=0 DATA imports get HOST STORAGE here: NICO.DAT defines them as R_MIPS_32 relocation addends (pointers into a _ControlMode<KIND> table), so 0 is the derived unresolved state.
// Measured in preview NICO.DAT: every addend is table base + n*0x18 (BAT 3, NAMAZU 5, KITE 6 cells).

extern "C" int subAnimDispatchCount = 0;
extern "C" int32_t motionExecCallback = 0;
extern "C" int32_t motionExecCallbackArg = 0;

// --- texInit (0x4022c1d8) / texReset (0x4022cc60) texture-manager globals --------
// texInit / texReset cells (preview MANAGER relocs): .bss+0x1664/68 slot arrays, +0x166c slot count; .data 0x4030fd48 init flag, fd4c scale, fd50 angle, fd54 texture-object list head.
// .data seeds read from the image: fd4c = 0x3fa2f985 (not float(4/pi) = 0x3fa2f983), fd50 = 1.0f.
extern "C" int32_t texInitDone = 0;                       // 0x4030fd48 = 0x00000000
extern "C" float texLodScaleCoeff = 1.2732397317886353f;  // 0x4030fd4c = 0x3fa2f985
extern "C" float texLodScale = 1.0f;                      // 0x4030fd50 = 0x3f800000
extern "C" int32_t texObjListHead = 0;                    // 0x4030fd54 = 0x00000000

// Tables read by updateTexturePaletteAnimation (0x4022b950), seeded from the preview image (PROGBITS).
//
// texCsm1IndexTable: GS 8-bit CLUT index remap, NOT identity (the middle two 8-entry groups of each 32 are swapped).
extern "C" uint8_t texCsm1IndexTable[256] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x08, 0x09, 0x0a,
    0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25,
    0x26, 0x27, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x38,
    0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x50, 0x51, 0x52, 0x53,
    0x54, 0x55, 0x56, 0x57, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e,
    0x5f, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x68, 0x69,
    0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 0x80, 0x81, 0x82, 0x83, 0x84,
    0x85, 0x86, 0x87, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f,
    0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xb0, 0xb1, 0xb2,
    0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd,
    0xbe, 0xbf, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xc8,
    0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 0xd8, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf, 0xe0, 0xe1, 0xe2, 0xe3,
    0xe4, 0xe5, 0xe6, 0xe7, 0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee,
    0xef, 0xf8, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff,
};

// Exact port of texClutEntryCount (RETAIL MANAGER 0x40325BB0)
// Name invented: not in the binary
// 60 words; texCsm1IndexTable follows at +0xF0, so psm 60..63 read its first 16 bytes.
extern "C" int32_t texClutEntryCount[64] = {
    0,  0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0,          0,          0,          256,        16, 0,
    0,  0, 0, 0, 0, 256, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0,          0,          0,          0,          0,  0,
    16, 0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0x03020100, 0x07060504, 0x13121110, 0x17161514,
};

// --- the 21 ENDING-demo participant GameObject imports (GAMECORE sect=0, runtime-linked) ---
// resetDemoEndCamera (0x401482f8) resets 21 actors, each `lw v0,0(&sym); lw a0,8(v0)` on its own sect=0 import; each holds the word at its import. Sibling resetDemoEndCamera* sites must bind to these cells.
namespace gamecore {
uint32_t GameObject_GIRL = 0;         // sym 2540  reloc 0x40148304/0x4014830c
uint32_t GameObject_SMOKE_MAN = 0;    // sym 2303  reloc 0x40148428/0x40148434
uint32_t GameObject_SMOKE_MAN_B = 0;  // sym  219  reloc 0x401484b0/0x401484bc
uint32_t GameObject_SMOKE_MAN_C = 0;  // sym 1811  reloc 0x40148538/0x40148544
uint32_t GameObject_SMOKE_MAN_D = 0;  // sym 3441  reloc 0x401485c0/0x401485cc
uint32_t GameObject_SMOKE_MAN_E = 0;  // sym 2082  reloc 0x40148648/0x40148654

}  // namespace gamecore

uint32_t ScriptCtrlDef_SCRPlayerRHandSlipEdge = 0;  // sym 857   +0x12C n=43
uint32_t ScriptCtrlDef_SCRPlayerLHandSlipEdge = 0;  // sym 2684  +0x130 n=44
uint32_t ScriptCtrlDef_SCRPlayerHandGripSub = 0;    // sym 314   +0x14C n=51
uint32_t ScriptCtrlDef_SCRPlayerEdgeGripSub = 0;    // sym 4043  +0x150 n=52
uint32_t ScriptCtrlDef_SCRPlayerRDirectSlip = 0;    // sym 1909  +0x154 n=53
uint32_t ScriptCtrlDef_SCRPlayerLDirectSlip = 0;    // sym 1828  +0x158 n=54
uint32_t ScriptCtrlDef_SCRPlayerFDirectSlip = 0;    // sym 1674  +0x15C n=55
uint32_t ScriptCtrlDef_SCRPlayerBDirectSlip = 0;    // sym 1313  +0x160 n=56

namespace gamecore {

// _SkelFocusDefPLAYER n=21 (NICO.DAT addend 0x114 = 0x18 + 21*0xC), read by checkCollisionWithHeightThreshold as *(cell) + 8.
uint32_t SkelFocusDef_PLAYER_HAND_SUB_START = 0;  // sym 3167  reloc 0x4018437c/0x40184380  +0x5c 0x114 n=21
// Weapon focus nodes read by handleCollisionTwoBoneRayWeapon (0x4016D290) as *(cell + 8).
// player_swim_animation.h reaches the same two cells through resolveImport() instead.
uint32_t SkelFocusDef_PLAYER_SWORD = 0;     // sym  671  reloc 0x4016d294/0x4016d2a8  (lw a2 -> a1)
uint32_t SkelFocusDef_PLAYER_SWORDTOP = 0;  // sym 2234  reloc 0x4016d298/0x4016d2c8  (lw v0 -> a2)

// ControlMode_PLAYER_DEFAULT (sym 3092): NICO.DAT R_MIPS_32 addend 0x1608, a load-time pointer; 0 is the unresolved state.
int32_t ControlMode_PLAYER_DEFAULT = 0;  // sym 3092  reloc 0x40185a2c/0x40185a30
// More ControlMode_PLAYER_* cells: addends 0x1608 + n*0x18 into _ControlModePLAYER_CONTROL_MODE; 0 = unresolved. Trailing: sect-4 offset, addend, n.
// _JUMP, _RUN_FALL and _HANG_AFTER_FALL are also read through resolveImport() (player/player_attr_status.h), a second host path to these cells.
uint32_t ControlMode_PLAYER_JUMP = 0;             // sym 3794  +0x58 0x1818 n=22
uint32_t ControlMode_PLAYER_RUN_FALL = 0;         // sym 3038  +0x5c 0x1830 n=23
uint32_t ControlMode_PLAYER_HANG_AFTER_FALL = 0;  // sym 3609  +0x64 0x1860 n=25
uint32_t ControlMode_PLAYER_FALL = 0;             // sym 1073  +0x6c 0x1890 n=27
uint32_t ControlMode_PLAYER_TUMBLE_FALL = 0;      // sym 1053  +0x88 0x1938 n=34

}  // namespace gamecore

// --- the ENDING-demo-3 participants NOT already covered by the 21-actor block above ---
// resetDemoEnd3Camera (0x4014a908): thirteen of its 24 imports bind to the 21-actor cells above; only new symbols are defined here.
// cleanupDemoAndPauseGame still reads GameObject_BIRD_B_DEMO through the fused iRam00000000: bind it here.
namespace gamecore {
uint32_t GameObject_BIRD_B_DEMO = 0;  // sym 1136  reloc 0x4014b1b0/0x4014b1bc
}  // namespace gamecore

// --- the OP1/OP2 teardown-callback imports not covered by any block above ---
// OP1/OP2 teardown-callback imports not covered above; GameObject_GIRL_B is read by both callbacks (one cell).
// The two StageLayout_* cells are the pair cleanupDemo2AndReleaseGame sends SCRSetDispFlag to; the consumer does the 0x48 load.
namespace gamecore {
uint32_t GameObject_GIRL_B = 0;          // sym 2677  reloc 0x40165ac8/0x40165ad4 (also 0x40165284/0x40165290)
uint32_t GameObject_GIRL_CLOTH = 0;      // sym  959  reloc 0x40165b50/0x40165b5c
uint32_t GameObject_OP1_LEAF = 0;        // sym 3244  reloc 0x4016530c/0x40165318
uint32_t StageLayout_HOME_STOP_LWS = 0;  // sym  772  reloc 0x40165fa4/0x40165fa8
uint32_t StageLayout_HOME_EFF_LWS = 0;   // sym 3209  reloc 0x40165fb8/0x40165fbc

uint32_t SDemoStationedMotOriData_OPDEMO1_CAMERA = 0;  // sym 3889  0x40165644/0x40165650
uint32_t SDemoStationedMotOriData_OPDEMO1_PLAYER = 0;  // sym 3146  0x401656a0/0x401656a4
uint32_t SDemoStationedMotOriData_OPDEMO1_HORSE = 0;   // sym  686  0x401656f0/0x401656f4
uint32_t SDemoStationedMotOriData_OPDEMO1_BIRD_B = 0;  // sym 1687  0x40165740/0x40165744
uint32_t SDemoStationedMotOriData_OPDEMO1_GIRL_B = 0;  // sym  699  0x40165790/0x40165794
uint32_t SDemoStationedMotOriData_OPDEMO1_LEAF = 0;    // sym 3726  0x401657e0/0x401657e4
uint32_t SDemoStationedMotOriData_OPDEMO1_LWS = 0;     // sym 3890  0x40165818/0x4016581c

// demo_op2 (0x40166010): the same model, one cell per import.
uint32_t SDemoStationedMotOriData_OPDEMO2_CAMERA = 0;       // sym 2153  0x40166108/0x40166110
uint32_t SDemoStationedMotOriData_OPDEMO2_PLAYER = 0;       // sym  580  0x40166170/0x40166174
uint32_t SDemoStationedMotOriData_OPDEMO2_HORSE = 0;        // sym 2578  0x401661c4/0x401661c8
uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL = 0;         // sym 2889  0x40166214/0x40166218
uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL_B = 0;       // sym  621  0x40166264/0x40166268
uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL_CLOTH = 0;   // sym  651  0x401662b4/0x401662b8
uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_A = 0;  // sym 1745  0x40166304/0x40166308
uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_B = 0;  // sym 3085  0x40166354/0x40166358
uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_C = 0;  // sym 2061  0x401663a4/0x401663a8
uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_D = 0;  // sym  480  0x401663f4/0x401663f8
uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_E = 0;  // sym 1046  0x40166444/0x40166448
uint32_t SDemoStationedMotOriData_OPDEMO2_LWS = 0;          // sym 4077  0x4016647c/0x40166480

uint32_t SDemoStationedMotOriData_TITLEDEMO_CAMERA = 0;  // sym 3205  reloc 0x401b15c0/0x401b15cc
uint32_t SDemoStationedMotOriData_TITLEDEMO_PLAYER = 0;  // sym 4031  reloc 0x401b162c/0x401b1630
uint32_t SDemoStationedMotOriData_TITLEDEMO_HORSE = 0;   // sym 3799  reloc 0x401b167c/0x401b1680
uint32_t SDemoStationedMotOriData_TITLEDEMO_LWS = 0;     // sym 2220  reloc 0x401b16b4/0x401b16b8

}  // namespace gamecore

#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <sys/types.h>
#include <sys/stat.h>

static FILE* aom_loaderSysFiles[16] = {};

extern "C" int32_t LoaderSysFOpen(const char* path, int32_t mode, int32_t /*perms*/) {
    if (path == nullptr)
        return -1;
    if (std::strncmp(path, "host0:", 6) == 0)
        path += 6;
    const bool rd = (mode & 0x001) != 0;
    const bool creat = (mode & 0x600) != 0;  // CREAT|TRUNC
    const bool wr = (mode & 0x002) != 0;
    const char* fm = creat ? (rd ? "w+b" : "wb") : (wr ? "r+b" : "rb");
    for (int32_t fd = 0; fd < 16; ++fd) {
        if (aom_loaderSysFiles[fd] == nullptr) {
            aom_loaderSysFiles[fd] = std::fopen(path, fm);
            return (aom_loaderSysFiles[fd] != nullptr) ? fd : -1;
        }
    }
    return -1;  // table exhausted
}
extern "C" int32_t LoaderSysFRead(int32_t fd, void* buf, int32_t len) {
    if (fd < 0 || fd >= 16 || aom_loaderSysFiles[fd] == nullptr || len < 0)
        return -1;
    return static_cast<int32_t>(std::fread(buf, 1, static_cast<size_t>(len), aom_loaderSysFiles[fd]));
}
extern "C" int32_t LoaderSysFWrite(int32_t fd, const void* buf, int32_t len) {
    if (fd < 0 || fd >= 16 || aom_loaderSysFiles[fd] == nullptr || len < 0)
        return -1;
    return static_cast<int32_t>(std::fwrite(buf, 1, static_cast<size_t>(len), aom_loaderSysFiles[fd]));
}
extern "C" int32_t LoaderSysFClose(int32_t fd) {
    if (fd < 0 || fd >= 16 || aom_loaderSysFiles[fd] == nullptr)
        return -1;
    std::fclose(aom_loaderSysFiles[fd]);
    aom_loaderSysFiles[fd] = nullptr;
    return 0;
}
// LoaderSysFSeek64 (KERNEL 0x40103050): byte offset and POSIX whence, per its sole call site (cd_loader.h).
extern "C" int64_t LoaderSysFSeek64(int32_t fd, uint64_t offset, int32_t whence) {
    // int64_t is DERIVED from boot-ELF 0x0010D428, not tie-broken -- see platform_backend.h.
    // The binary yields the resulting offset (`ld v0`, 64-bit) or -11; mirror that shape.
    if (fd < 0 || fd >= 16 || aom_loaderSysFiles[fd] == nullptr)
        return -11;
#ifdef _WIN32
    if (_fseeki64(aom_loaderSysFiles[fd], static_cast<int64_t>(offset), whence) != 0)
        return -11;
    return _ftelli64(aom_loaderSysFiles[fd]);
#else
    if (fseeko(aom_loaderSysFiles[fd], static_cast<off_t>(offset), whence) != 0)
        return -11;
    return static_cast<int64_t>(ftello(aom_loaderSysFiles[fd]));
#endif
}
// Loader console printf (R_MIPS_26 sym 'LoaderSysPrintf', sym.sect=0 — the loader ELF's
// kernel-console print; the mc* family's error path).  Host: route to stdout via vprintf
// (the PS2 strings carry their own ANSI color escapes, which Windows Terminal renders).
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...) {
    if (fmt == nullptr)
        return -1;
    va_list ap;
    va_start(ap, fmt);
    const int32_t n = std::vprintf(fmt, ap);
    va_end(ap);
    return n;
}
// memprintf: boot-ELF 0x00103FF8 (absolute, named by MANAGER and KERNEL relocs).
// Faithful empty body: the function is only the varargs spill into its own frame (`jr ra` at 0x00104038); v0 is never written.
extern "C" void memprintf(const char* /*fmt*/, ...) {}
// The only field the ported callers read is the 8 bytes at stat+12
// (nicosysdRebootRequest compares them to detect the daemon touching its FIFO):
// publish the 64-bit mtime there, zero +0..+11.  Returns 0 on success.
extern "C" int32_t LoaderSysGetstat(const char* path, void* statOut) {
    if (path == nullptr || statOut == nullptr)
        return -1;
    if (std::strncmp(path, "host0:", 6) == 0)
        path += 6;
#ifdef _WIN32
    struct __stat64 st;
    if (_stat64(path, &st) != 0)
        return -1;
#else
    struct stat st;
    if (stat(path, &st) != 0)
        return -1;
#endif
    std::memset(statOut, 0, 12);
    const int64_t mtime = static_cast<int64_t>(st.st_mtime);
    std::memcpy(static_cast<uint8_t*>(statOut) + 12, &mtime, 8);
    return 0;
}

// Exact port of LoaderSysEntryExternalIopMemoryList (PREVIEW BOOT-ELF 0x00102830)
static uint32_t aom_loaderSysIopMemoryList[256] = {};

extern "C" int32_t LoaderSysEntryExternalIopMemoryList(uint32_t block) {
    if (block == 0)
        return -1;
    int32_t slot = -1;
    for (int32_t i = 0; i < 256; ++i) {
        if (aom_loaderSysIopMemoryList[i] == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return -1;                             // 00102870 bltz a1 -> 00102898
    aom_loaderSysIopMemoryList[slot] = block;  // 00102888 sw a0,0(v1) (delay slot)
    return slot;                               // 00102880 daddu v0,a1,zero
}

// Exact port of LoaderSysDeleteExternalIopMemoryList (PREVIEW BOOT-ELF 0x00102970)
// Unlike the Entry above there is no null test: a0 == 0 matches the first free word.
extern "C" int32_t LoaderSysDeleteExternalIopMemoryList(uint32_t block) {
    int32_t slot = -1;
    for (int32_t i = 0; i < 256; ++i) {
        if (aom_loaderSysIopMemoryList[i] == block) {
            slot = i;
            break;
        }
    }
    if (slot >= 0)
        aom_loaderSysIopMemoryList[slot] = 0;  // 001029a8 bltz / 001029b8
    return slot;                               // 001029c0 daddu v0,a3,zero
}

extern "C" uint32_t iosgluCreateObject(uint32_t /*partition*/) {
    return 1;
}
extern "C" void iosgluAddCylinderObject(uint32_t /*obj*/, int32_t /*a1*/, int32_t /*a2*/, float /*f12*/, float /*f13*/,
                                        float /*f14*/) {}
extern "C" void iosgluAddLineCylinderObject(uint32_t /*obj*/, int32_t /*a1*/, int32_t /*a2*/, float /*f12*/,
                                            float /*f13*/, float /*f14*/) {}

// iosgluAddSphereObject: same family (sect=0 import at its only call site, MANAGER image 0x400518ac).
// Five arguments: a0..a3 (a3 written to 0) and f12 = 1.0f; f13/f14 are not written, unlike the Cylinder siblings.
extern "C" void iosgluAddSphereObject(uint32_t /*obj*/, int32_t /*a1*/, int32_t /*a2*/, int32_t /*a3*/, float /*f12*/) {
}

// glDrawGLUObj: same family; the call site spelled it by the jal's own address (0x40050F54) while its R_MIPS_26 names it.
// Four arguments, matching the sole call site (DEBUG_disp_cylinder_object); a no-op, it only draws the debug wireframe.
extern "C" void glDrawGLUObj(uint32_t /*obj*/, const float* /*matrix*/, uint64_t /*a2*/, uint64_t /*a3*/) {}

// glDrawBox: same family (MANAGER reloc @0x40201a8c sym_idx 1718, sect=0).
// Six arguments: a0..a2 plus f12..f14, which DEBUG_disp_box_object never touches but carries through from its callers.
// UNRECOVERABLE: the TYPES of a1 and a2, and whether glDrawBox READS the three floats.
//   DEBUG_disp_box_object only `daddu`s a1/a2 through without reading them and never touches the
//   floats, and glDrawBox itself is in none of the three images, so nothing in the binaries we
//   hold ever dereferences them -- this is not the EABI independent-pools case, it is "the only
//   consumer is not in any image".  What IS decided is that the PS2 PASSES all six; only their
//   use inside glDrawBox is unknowable.  CHOICE: `uint64_t` for the two pass-through GPRs, the
//   same spelling glDrawGLUObj's two pass-through slots already carry three functions above;
//   tie-breaker is that keeping the family uniform costs nothing while a guessed pointer type at
//   one member would have to be undone at all four.  (Its call sites do pass a colour quad
//   pointer and a small integer, but that is the CALLER's knowledge, not the callee's.)
extern "C" void glDrawBox(const float* /*matrix*/, uint64_t /*a1*/, uint64_t /*a2*/, float /*f12*/, float /*f13*/,
                          float /*f14*/) {}

// glDrawNull: same family (sect=0 in all four MANAGER/GAMECORE XFFs, absent from both KERNELs).
// Four arguments (a0..a2 + f12), unanimous across five call sites in two modules; a0 is the float block at *(layout + 0x134).
// UNRECOVERABLE: the ORDER of the GPR block relative to the FP block, and the TYPE of a2.
//   PS2 EABI draws GPR and FP arguments from independent pools, so every interleaving of
//   (a0,a1,a2) with (f12) compiles to byte-identical PS2 code; and a2 is only ever `daddu`d
//   through by callers that never dereference it, while glDrawNull is in none of the six images,
//   so nothing we hold ever consumes it.  CHOICE: GPRs in a0..a3 order first, then floats in
//   f12..f14 order, and `uint64_t` for the pass-through -- the spelling all five existing members
//   of this family already carry.  Tie-breaker is family uniformity: neither this name nor
//   glDrawLineArrow had a call site anywhere in src/ before today, so there was no existing site
//   to stay consistent with instead.
extern "C" void glDrawNull(const float* /*a0*/, const float* /*a1*/, uint64_t /*a2*/, float /*f12*/) {}

extern "C" void glDrawLineArrow(const float* /*a0*/, const float* /*a1*/, const float* /*a2*/, uint64_t /*a3*/,
                                float /*f12*/, float /*f13*/) {}

// Exact port of sheetFsLanguageCode (RETAIL MANAGER 0x40323138)
// One cell, one storage: chooseLangScript writes it and three reader paths must agree.
// The .data image seeds it to 1 and the only writer stores 1; language-tagged sheet entries resolve only when kind == this value.
extern "C" int32_t sheetFsLanguageCode = 1;

namespace gamecore {}  // namespace gamecore

extern "C" const uint32_t aom_menuColorTable[28] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,  // 0x40322B60
    0x000000C0, 0x000000C0, 0x000000C0, 0x00000080,  // 0x40322B70
    0x00000080, 0x00000080, 0x00000080, 0x00000080,  // 0x40322B80
    0x000000C0, 0x000000C0, 0x000000C0, 0x00000080,  // 0x40322B90
    0x00000060, 0x00000060, 0x00000060, 0x00000080,  // 0x40322BA0
    0x000000FF, 0x00000000, 0x00000000, 0x00000080,  // 0x40322BB0
    0x00000080, 0x00000080, 0x00000080, 0x00000080,  // 0x40322BC0
};

namespace kernel {
std::uint32_t& g_cdCallback1 =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::cdCallback1));
std::uint32_t& g_cdCallback2 =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::cdCallback2));
}  // namespace kernel

// --- cdFillReadRing (KERNEL CD loader) .bss cells: sect 11 base 0x40036C40 + the LO16 addends ---
namespace kernel {
std::uint32_t& g_cdLoaderGlobal_0xc =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::cdReadModePtr));
std::uint32_t& g_cdLoaderGlobal_0x14 =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderDiscFileLsn));
std::uint32_t& g_cdLoaderGlobal_0x18 =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderUseHostFile));
std::uint32_t& g_cdLoaderFileHandle =
    *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderFileHandle));
std::uint8_t (&g_cdLoaderBuffer_0x40)[64] =
    *reinterpret_cast<std::uint8_t (*)[64]>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderBuffer));
std::uint64_t& g_cdLoaderGlobal_0x8040 =
    *reinterpret_cast<std::uint64_t*>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderReadOffset));
std::uint64_t& g_cdLoaderGlobal_0x8048 =
    *reinterpret_cast<std::uint64_t*>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderReadEnd));
std::uint8_t (&g_cdLoaderPath_0x8058)[64] =
    *reinterpret_cast<std::uint8_t (*)[64]>(static_cast<std::uintptr_t>(cell::kernel::cdLoaderPath));
}  // namespace kernel
