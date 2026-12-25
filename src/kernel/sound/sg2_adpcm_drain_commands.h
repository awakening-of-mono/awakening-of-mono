#pragma once

#include "sg2_ex_st_adpcm_work_struct.h"

// Stream-signal seam (DEFINED in src/link/link_bridges.h): calls the PS2 code word the signal
// cell 0x400C0640 holds (Sg2ExStAdpcmSetSignal).
extern "C" std::int32_t aomcc_adpcmStreamSignal(std::uint32_t ps2CodeWord, std::int32_t work, std::int32_t kind,
                                                std::int32_t v1, std::int32_t v2);

namespace kernel {

// Exact port of Sg2ExStAdpcmDrainCommands (PREVIEW KERNEL 0x4001FD40), unnamed FUN_4001fd40
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExStAdpcmDrainCommands is hookable
// Drains the stream work's command ring through the signal cell as (work, kind, v1, v2).
// s3 (the stall bit 0x8000) is sampled once on entry, so every command drained in a call that
// began stalled replays the restore block.
inline void Sg2ExStAdpcmDrainCommands(Sg2ExStAdpcmWork* obj) {
    AOM_MOD_HOOK(Sg2ExStAdpcmDrainCommands, obj);
    const int32_t work = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    const int32_t stalled = obj->state & 0x8000;     // 4001fd70
    while (obj->commandRead != obj->commandWrite) {  // 4001fd78/7c
        const int32_t rd = obj->commandRead;
        const std::uint32_t signal = reinterpret_cast<const std::uint32_t&>(sg2ExStAdpcmSignalFunc());  // 4001fd94
        const int32_t r = aomcc_adpcmStreamSignal(signal, work, obj->commandRing[rd][0], obj->commandRing[rd][1],
                                                  obj->commandRing[rd][2]);  // 4001fdb4 jalr
        if (r < 0) {                                                     // 4001fdc0
            if (r == -1 && stalled == 0) {                               // 4001fe94 / 9c
                ____VolPerBackup(obj, 1);                                // 4001fea4
                obj->savedPitchPercent = obj->pitchPercent;              // 4001febc
                Sg2ExStAdpcmVolumePercent(work, 0);                      // 4001feb8
                Sg2ExStAdpcmPitchPercent(work, 0);                       // 4001fec4
                obj->state |= 0x8000;                                    // 4001fecc..d4
            }
            return;
        }
        const int32_t cur = obj->commandRead;  // 4001fdc8..d4
        if (obj->commandRing[cur][0] == kExStCmdTransfer)
            obj->transferPos += obj->commandRing[cur][2];  // 4001fddc..e04
        if (stalled != 0) {                 // 4001fe08
            const int32_t st =
                static_cast<int32_t>(static_cast<std::uint32_t>(obj->state) & 0xFFFF7FFFu);  // 4001fe24 (delay)
            ____VolPerBackup(obj, 0);                                                    // 4001fe20
            ____VolReflection(work);                                                     // 4001fe28
            Sg2ExStAdpcmPitchPercent(work, obj->savedPitchPercent);                      // 4001fe34
            obj->state = st;                                                             // 4001fe3c
        }
        Sg2ExStAdpcmStepState(obj);       // 4001fe40
        obj->commandRing[obj->commandRead][0] = 0;       // 4001fe5c
        obj->commandRead = (obj->commandRead + 1) % 32;  // 4001fe60..88
    }
}

}  // namespace kernel
