#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The gaze work a character's work-module slot 0 points at (CharacterClass +0x110C): getSizeGazeIKWork returns 192,
// initGazeIKWork clears it, the set*GazeIKWork setters and nico_gazeHeadIK4 read and write it.
struct GazeIKWork {
    float targetPos[4];  // guess
    float gazeQuat[4];   // guess
    float moveQuat[4];   // guess
    std::int32_t exec;
    float limitRatioY;     // guess
    float limitRatioXNeg;  // guess
    float limitRatioXPos;  // guess
    float goingAngle;
    std::uint8_t pad44[0xC];
    float gazeDir[4];
    std::int32_t gazeMode;
    std::int32_t lastActive;    // guess
    std::int32_t gazeExecuted;  // guess
    std::int32_t moveLimited;   // guess
    float returnWeight;         // guess
    float returnSteps;          // guess
    std::uint8_t pad78[0x8];
    float localGazeQuat[4];         // guess
    float outOfRangeTime;           // guess
    std::int32_t lastExecRootQuat;  // guess
    float rootQuatWeight;           // guess
    std::uint8_t pad9C[0x4];
    float rootQuat[4];  // guess
    std::int32_t execRootQuat;
    float turnAngle;   // guess
    float pitchAngle;  // guess
    std::uint32_t subParam;
};
static_assert(offsetof(GazeIKWork, targetPos) == 0x00);
static_assert(offsetof(GazeIKWork, gazeQuat) == 0x10);
static_assert(offsetof(GazeIKWork, moveQuat) == 0x20);
static_assert(offsetof(GazeIKWork, exec) == 0x30);
static_assert(offsetof(GazeIKWork, limitRatioY) == 0x34);
static_assert(offsetof(GazeIKWork, limitRatioXNeg) == 0x38);
static_assert(offsetof(GazeIKWork, limitRatioXPos) == 0x3C);
static_assert(offsetof(GazeIKWork, goingAngle) == 0x40);
static_assert(offsetof(GazeIKWork, pad44) == 0x44);
static_assert(offsetof(GazeIKWork, gazeDir) == 0x50);
static_assert(offsetof(GazeIKWork, gazeMode) == 0x60);
static_assert(offsetof(GazeIKWork, lastActive) == 0x64);
static_assert(offsetof(GazeIKWork, gazeExecuted) == 0x68);
static_assert(offsetof(GazeIKWork, moveLimited) == 0x6C);
static_assert(offsetof(GazeIKWork, returnWeight) == 0x70);
static_assert(offsetof(GazeIKWork, returnSteps) == 0x74);
static_assert(offsetof(GazeIKWork, pad78) == 0x78);
static_assert(offsetof(GazeIKWork, localGazeQuat) == 0x80);
static_assert(offsetof(GazeIKWork, outOfRangeTime) == 0x90);
static_assert(offsetof(GazeIKWork, lastExecRootQuat) == 0x94);
static_assert(offsetof(GazeIKWork, rootQuatWeight) == 0x98);
static_assert(offsetof(GazeIKWork, pad9C) == 0x9C);
static_assert(offsetof(GazeIKWork, rootQuat) == 0xA0);
static_assert(offsetof(GazeIKWork, execRootQuat) == 0xB0);
static_assert(offsetof(GazeIKWork, turnAngle) == 0xB4);
static_assert(offsetof(GazeIKWork, pitchAngle) == 0xB8);
static_assert(offsetof(GazeIKWork, subParam) == 0xBC);
static_assert(sizeof(GazeIKWork) == 0xC0);

}  // namespace manager
