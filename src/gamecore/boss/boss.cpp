#include "../../manager/geometry/geometry_pointer_struct.h"
#include "boss.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../gamestat/game_flags.h"
#include "../boot/process_entity_flags_from_module.h"  // gamecore::processEntityGameFlags (0x4010F5D0)
#include "../boot/boss_stat_init.h"
#include "../boot/process_entity_game_flags.h"
#include "../boot/set_frame_rate_mode.h"
#include "../boot/set_player_max_hp.h"
#include "../boot/boss_stat_time_attack_jump_sekiban.h"

namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);  // MANAGER 0x402803D0
}

// Forward declarations for external functions
extern "C" {
void setSmallManagerSystemLock(int32_t locked);
int32_t _gameWorkChk(int32_t index);
void windowCloseRequest(uint32_t param);

int32_t _gameFlagChk(uint32_t param);                      // Check function, returns boolean
void SCRSetDispFlag(uint32_t objId, uint32_t enableFlag);  // Cloud enable/disable

void YattsukeGetSeamlessAreaCenter(void* outPos, uint8_t param);  // Get position offset
}

namespace gamecore {

// UNRECOVERABLE: obj's ORDER relative to the six floats (independent GPR/FP pools make
// every interleaving byte-identical on PS2).  CHOICE: obj first, as the
// definition (gameflow/gameflow_accessors.h) has it.
void gameflowSetPos(void* obj, float posX, float posY, float posZ, float rotYDeg, float rotXDeg, float rotZDeg);

extern int32_t bossRestartWindowObj;

// Exact port of bossRestartFromSekiban (PREVIEW GAMECORE 0x4010F7A8)
// Name invented: not in the binary
// PREVIEW body, kept on purpose: retail never reaches it. No retail counterpart (retail jals to
// setPlayerMaxHp/Grip are all in other functions) and no reference in preview or here; 0xB8/+0x98 are preview.
//   Locks small manager system, resets boss jump state, restores player HP/grip
//   from the active boss status entry, then jumps to the stored sekiban object.
void bossRestartFromSekiban() {
    setSmallManagerSystemLock(1);
    processEntityGameFlags();
    *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::unusedSekibanRestart) = 0;  // 0x4010F7D4 sect 5

    if (bossRestartWindowObj != 0) {
        windowCloseRequest(*reinterpret_cast<uint32_t*>(static_cast<intptr_t>(bossRestartWindowObj) + 4));
    }

    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)
    extern int32_t DldSysUndefSymbol;
    const uint32_t bossImportBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));
    const uint32_t* const bossTbl = (static_cast<uint32_t>(DldSysUndefSymbol) == bossImportBase)
                                        ? ::kernel::ps2mem::ps2ptr<const uint32_t>(0u)
                                        : g_bossStatusBase;
    const int32_t statusCount = static_cast<int32_t>(bossTbl[3]);  // +0xc
    const int32_t statusBase = static_cast<int32_t>(bossTbl[4]);   // +0x10

    int32_t activeIndex = _gameWorkChk(8);
    int32_t activeStatus = 0;
    if (activeIndex != -1) {
        activeStatus = statusBase + activeIndex * 0xb8;
    }

    float hp = 0.0f;
    float grip = 0.0f;
    int32_t status = statusBase;
    for (int32_t i = 0; i < statusCount; ++i, status += 0xb8) {
        if (status == activeStatus) {
            hp = *reinterpret_cast<float*>(static_cast<intptr_t>(status) + 0x98);
            grip = *reinterpret_cast<float*>(static_cast<intptr_t>(status) + 0x9c);
            break;
        }
    }

    if (hp != 0.0f) {
        setPlayerMaxHp(hp);
    }
    if (grip != 0.0f) {
        setPlayerMaxGrip(grip);
    }

    const uint32_t sekibanImp = ::kernel::xff_import::resolveImport("ScrIntrDef_JUMP_SEKIBAN");
    ::manager::scriptIntrSignal(sekibanImp != 0 ? ::kernel::xff_import::rd32(sekibanImp) : 0u);
}

}  // namespace gamecore
