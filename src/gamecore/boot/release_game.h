#pragma once
#include <cstdint>
// Unknown GAMECORE functions in address range 0x4010bxxx

namespace gamecore {
void ReleaseGame(int bits);  // 0x4010B598, boot/game_pause.h
}
