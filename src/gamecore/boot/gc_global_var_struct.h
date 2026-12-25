#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

// gcGlobalVar, the 0x380-byte GAMECORE global (retail XFF symbol, sized by its own symbol).
struct GcGlobalVar {
    std::uint64_t curTick;             // guess
    std::uint64_t bootTick;            // guess
    std::uint64_t frameTaskStartTick;  // guess
    std::uint64_t frameTaskEndTick;    // guess
    std::uint64_t gpTaskStartTick;     // guess
    std::uint64_t gpTaskEndTick;       // guess
    std::uint64_t dispTaskStartTick;  // guess
    std::uint64_t dispTaskEndTick;    // guess
    std::uint64_t stageStreamTaskStartTick;  // guess
    std::uint64_t stageStreamTaskEndTick;    // guess
    std::uint64_t particleTaskStartTick;   // guess
    std::uint64_t particleTaskEndTick;     // guess
    std::uint64_t cameramanTaskStartTick;  // guess
    std::uint64_t cameramanTaskEndTick;    // guess
    std::uint64_t pathTaskTick;            // guess
    std::uint64_t mainTaskTick;            // guess
    std::uint64_t gpFrameInitTaskStartTick;  // guess
    std::uint64_t gpFrameInitTaskEndTick;    // st_reloadtask also stamps it at its frame tail // guess
    std::uint8_t pad090[0x10];
    std::uint64_t windTaskStartTick;  // guess
    std::uint64_t windTaskEndTick;    // guess
    std::uint8_t pad0B0[0x20];
    std::int64_t demoTaskStartTick;     // guess
    std::int64_t demoTaskEndTick;       // guess
    std::uint64_t windowTaskStartTick;  // guess
    std::uint64_t windowTaskEndTick;    // guess
    std::uint8_t pad0F0[0x10];
    std::uint64_t frameBeginTick;   // guess
    std::int64_t systemTick;        // guess
    std::int64_t prevSystemTick;    // guess
    std::int64_t systemTickBase;    // guess
    std::int64_t systemTickOffset;  // guess
    std::uint64_t gameTick;         // guess
    std::int64_t prevGameTick;      // guess
    std::uint64_t gameTickBase;     // guess
    std::uint64_t gameTickOffset;   // guess
    std::uint64_t animeTick;        // guess
    std::int64_t prevAnimeTick;     // guess
    std::uint64_t animeTickBase;    // guess
    std::uint64_t animeTickOffset;  // guess
    float systemTime;      // guess
    float prevSystemTime;  // guess
    float systemDelta;     // guess
    float systemDeltaInv;  // guess
    float gameTime;        // guess
    float prevGameTime;    // guess
    float gameDelta;       // guess
    float gameDeltaInv;    // guess
    float animeTime;       // guess
    float prevAnimeTime;   // guess
    float animeDelta;      // guess
    float animeDeltaInv;   // guess
    std::int32_t gameTimeScale;
    float gameTimeScaleRatio;
    float currentGameAnimeTimeScaleRatio;
    float gameAnimeTimeScaleSpeed;        // guess
    float targetGameAnimeTimeScaleRatio;  // guess
    std::int32_t pauseGame;
    std::int64_t frameCount;  // guess
    std::uint8_t pad1B8[0x8];
    float usedPacketBufferSize;
    std::int32_t ptclCounter;
    std::uint32_t objectManagerResourceInfo;
    std::uint32_t stageSheetGroup;  // guess
    std::uint8_t pad1D0[0x58];
    std::uint32_t charTypeColiGroup0;   // guess
    std::uint32_t cameraMoveColiGroup;  // guess
    std::uint32_t worldColiGroup;       // guess
    std::uint32_t horseColiGroup;  // guess
    std::uint32_t bossColiGroup;   // guess
    std::uint8_t pad23C[0x4];
    std::uint32_t particleColiGroup;  // guess
    std::uint32_t bossPathColiGroup;  // guess
    std::uint32_t terrainColiGroup;   // guess
    std::uint8_t pad24C[0x4];
    std::uint32_t perceptionColiGroup;  // guess
    std::uint8_t pad254[0x4];
    std::uint32_t weakPointColiGroup;  // guess
    std::uint32_t horsePathColiGroup;  // guess
    std::uint32_t arrowColiGroup;      // guess
    std::uint32_t charType15ColiGroup;  // guess
    std::uint32_t charType16ColiGroup;  // guess
    std::uint8_t pad26C[0x4];
    std::uint32_t loadObjGroup;             // guess
    std::uint32_t cameraTargetGroup;        // guess
    std::uint32_t scriptAnimationObjGroup;  // guess
    std::uint32_t lwsorientObjGroup;        // guess
    std::uint32_t rootScriptGroup;          // guess
    std::uint32_t scriptObjGroup;           // guess
    std::uint32_t sdClassGroup0;            // guess
    std::uint32_t sdClass1Group;            // guess
    std::uint32_t pickUpObjGroup;  // guess
    std::uint8_t pad294[0xC];
    std::uint32_t fruitObjGroup;  // guess
    std::uint32_t itemObjGroup;   // guess
    std::uint32_t charClassGroup0;  // guess
    std::uint8_t pad2AC[0x4];
    std::uint32_t playerGroup;  // guess
    std::uint32_t horseGroup;   // guess
    std::uint32_t bossGroup;    // guess
    std::uint32_t animalGroup;  // guess
    std::uint8_t pad2C0[0x2C];
    std::uint32_t pathObjGroup0;  // guess
    std::uint32_t pathObjGroup1;  // guess
    std::uint32_t pathObjGroup2;  // guess
    std::uint8_t pad2F8[0x4];
    std::uint32_t eventScriptGroup;    // guess
    std::uint32_t specialEffectGroup;  // guess
    std::uint32_t bossRockGroup;       // guess
    std::uint32_t rootPtn;
    std::int32_t curStage;  // guess
    std::int32_t pauseAI;
    std::int32_t playerControlButtonContext[10];
    std::uint8_t pad33C[0x4];
    float cameraPos[4];
    float prevCameraPos[4];   // guess
    float cameraDir[4];       // guess
    float frameCameraPos[4];  // guess
};

static_assert(sizeof(GcGlobalVar) == 0x380);
static_assert(offsetof(GcGlobalVar, curTick) == 0x00);
static_assert(offsetof(GcGlobalVar, bootTick) == 0x08);
static_assert(offsetof(GcGlobalVar, frameTaskStartTick) == 0x10);
static_assert(offsetof(GcGlobalVar, frameTaskEndTick) == 0x18);
static_assert(offsetof(GcGlobalVar, gpTaskStartTick) == 0x20);
static_assert(offsetof(GcGlobalVar, gpTaskEndTick) == 0x28);
static_assert(offsetof(GcGlobalVar, dispTaskStartTick) == 0x30);
static_assert(offsetof(GcGlobalVar, dispTaskEndTick) == 0x38);
static_assert(offsetof(GcGlobalVar, stageStreamTaskStartTick) == 0x40);
static_assert(offsetof(GcGlobalVar, stageStreamTaskEndTick) == 0x48);
static_assert(offsetof(GcGlobalVar, particleTaskStartTick) == 0x50);
static_assert(offsetof(GcGlobalVar, particleTaskEndTick) == 0x58);
static_assert(offsetof(GcGlobalVar, cameramanTaskStartTick) == 0x60);
static_assert(offsetof(GcGlobalVar, cameramanTaskEndTick) == 0x68);
static_assert(offsetof(GcGlobalVar, pathTaskTick) == 0x70);
static_assert(offsetof(GcGlobalVar, mainTaskTick) == 0x78);
static_assert(offsetof(GcGlobalVar, gpFrameInitTaskStartTick) == 0x80);
static_assert(offsetof(GcGlobalVar, gpFrameInitTaskEndTick) == 0x88);
static_assert(offsetof(GcGlobalVar, windTaskStartTick) == 0xA0);
static_assert(offsetof(GcGlobalVar, windTaskEndTick) == 0xA8);
static_assert(offsetof(GcGlobalVar, demoTaskStartTick) == 0xD0);
static_assert(offsetof(GcGlobalVar, demoTaskEndTick) == 0xD8);
static_assert(offsetof(GcGlobalVar, windowTaskStartTick) == 0xE0);
static_assert(offsetof(GcGlobalVar, windowTaskEndTick) == 0xE8);
static_assert(offsetof(GcGlobalVar, frameBeginTick) == 0x100);
static_assert(offsetof(GcGlobalVar, systemTick) == 0x108);
static_assert(offsetof(GcGlobalVar, prevSystemTick) == 0x110);
static_assert(offsetof(GcGlobalVar, systemTickBase) == 0x118);
static_assert(offsetof(GcGlobalVar, systemTickOffset) == 0x120);
static_assert(offsetof(GcGlobalVar, gameTick) == 0x128);
static_assert(offsetof(GcGlobalVar, prevGameTick) == 0x130);
static_assert(offsetof(GcGlobalVar, gameTickBase) == 0x138);
static_assert(offsetof(GcGlobalVar, gameTickOffset) == 0x140);
static_assert(offsetof(GcGlobalVar, animeTick) == 0x148);
static_assert(offsetof(GcGlobalVar, prevAnimeTick) == 0x150);
static_assert(offsetof(GcGlobalVar, animeTickBase) == 0x158);
static_assert(offsetof(GcGlobalVar, animeTickOffset) == 0x160);
static_assert(offsetof(GcGlobalVar, systemTime) == 0x168);
static_assert(offsetof(GcGlobalVar, prevSystemTime) == 0x16C);
static_assert(offsetof(GcGlobalVar, systemDelta) == 0x170);
static_assert(offsetof(GcGlobalVar, systemDeltaInv) == 0x174);
static_assert(offsetof(GcGlobalVar, gameTime) == 0x178);
static_assert(offsetof(GcGlobalVar, prevGameTime) == 0x17C);
static_assert(offsetof(GcGlobalVar, gameDelta) == 0x180);
static_assert(offsetof(GcGlobalVar, gameDeltaInv) == 0x184);
static_assert(offsetof(GcGlobalVar, animeTime) == 0x188);
static_assert(offsetof(GcGlobalVar, prevAnimeTime) == 0x18C);
static_assert(offsetof(GcGlobalVar, animeDelta) == 0x190);
static_assert(offsetof(GcGlobalVar, animeDeltaInv) == 0x194);
static_assert(offsetof(GcGlobalVar, gameTimeScale) == 0x198);
static_assert(offsetof(GcGlobalVar, gameTimeScaleRatio) == 0x19C);
static_assert(offsetof(GcGlobalVar, currentGameAnimeTimeScaleRatio) == 0x1A0);
static_assert(offsetof(GcGlobalVar, gameAnimeTimeScaleSpeed) == 0x1A4);
static_assert(offsetof(GcGlobalVar, targetGameAnimeTimeScaleRatio) == 0x1A8);
static_assert(offsetof(GcGlobalVar, pauseGame) == 0x1AC);
static_assert(offsetof(GcGlobalVar, frameCount) == 0x1B0);
static_assert(offsetof(GcGlobalVar, usedPacketBufferSize) == 0x1C0);
static_assert(offsetof(GcGlobalVar, ptclCounter) == 0x1C4);
static_assert(offsetof(GcGlobalVar, objectManagerResourceInfo) == 0x1C8);
static_assert(offsetof(GcGlobalVar, stageSheetGroup) == 0x1CC);
static_assert(offsetof(GcGlobalVar, charTypeColiGroup0) == 0x228);
static_assert(offsetof(GcGlobalVar, cameraMoveColiGroup) == 0x22C);
static_assert(offsetof(GcGlobalVar, worldColiGroup) == 0x230);
static_assert(offsetof(GcGlobalVar, horseColiGroup) == 0x234);
static_assert(offsetof(GcGlobalVar, bossColiGroup) == 0x238);
static_assert(offsetof(GcGlobalVar, particleColiGroup) == 0x240);
static_assert(offsetof(GcGlobalVar, bossPathColiGroup) == 0x244);
static_assert(offsetof(GcGlobalVar, terrainColiGroup) == 0x248);
static_assert(offsetof(GcGlobalVar, perceptionColiGroup) == 0x250);
static_assert(offsetof(GcGlobalVar, weakPointColiGroup) == 0x258);
static_assert(offsetof(GcGlobalVar, horsePathColiGroup) == 0x25C);
static_assert(offsetof(GcGlobalVar, arrowColiGroup) == 0x260);
static_assert(offsetof(GcGlobalVar, charType15ColiGroup) == 0x264);
static_assert(offsetof(GcGlobalVar, charType16ColiGroup) == 0x268);
static_assert(offsetof(GcGlobalVar, loadObjGroup) == 0x270);
static_assert(offsetof(GcGlobalVar, cameraTargetGroup) == 0x274);
static_assert(offsetof(GcGlobalVar, scriptAnimationObjGroup) == 0x278);
static_assert(offsetof(GcGlobalVar, lwsorientObjGroup) == 0x27C);
static_assert(offsetof(GcGlobalVar, rootScriptGroup) == 0x280);
static_assert(offsetof(GcGlobalVar, scriptObjGroup) == 0x284);
static_assert(offsetof(GcGlobalVar, sdClassGroup0) == 0x288);
static_assert(offsetof(GcGlobalVar, sdClass1Group) == 0x28C);
static_assert(offsetof(GcGlobalVar, pickUpObjGroup) == 0x290);
static_assert(offsetof(GcGlobalVar, fruitObjGroup) == 0x2A0);
static_assert(offsetof(GcGlobalVar, itemObjGroup) == 0x2A4);
static_assert(offsetof(GcGlobalVar, charClassGroup0) == 0x2A8);
static_assert(offsetof(GcGlobalVar, playerGroup) == 0x2B0);
static_assert(offsetof(GcGlobalVar, horseGroup) == 0x2B4);
static_assert(offsetof(GcGlobalVar, bossGroup) == 0x2B8);
static_assert(offsetof(GcGlobalVar, animalGroup) == 0x2BC);
static_assert(offsetof(GcGlobalVar, pathObjGroup0) == 0x2EC);
static_assert(offsetof(GcGlobalVar, pathObjGroup1) == 0x2F0);
static_assert(offsetof(GcGlobalVar, pathObjGroup2) == 0x2F4);
static_assert(offsetof(GcGlobalVar, eventScriptGroup) == 0x2FC);
static_assert(offsetof(GcGlobalVar, specialEffectGroup) == 0x300);
static_assert(offsetof(GcGlobalVar, bossRockGroup) == 0x304);
static_assert(offsetof(GcGlobalVar, rootPtn) == 0x308);
static_assert(offsetof(GcGlobalVar, curStage) == 0x30C);
static_assert(offsetof(GcGlobalVar, pauseAI) == 0x310);
static_assert(offsetof(GcGlobalVar, playerControlButtonContext) == 0x314);
static_assert(offsetof(GcGlobalVar, cameraPos) == 0x340);
static_assert(offsetof(GcGlobalVar, prevCameraPos) == 0x350);
static_assert(offsetof(GcGlobalVar, cameraDir) == 0x360);
static_assert(offsetof(GcGlobalVar, frameCameraPos) == 0x370);

}  // namespace gamecore

inline ::gamecore::GcGlobalVar* gcGlobal() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::GcGlobalVar>(cell::gamecore::gcGlobalVar);
}
