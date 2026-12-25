#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

enum ShockRequestState : std::uint8_t {
    kShockFlagsActive = 0x01u,  // guess
    kShockLevelActive = 0x10u,  // guess
    kShockBothActive = 0x11u,   // guess
};

// Control ops of the two shock streams (op & 0x3F of a byte with bit 7 set), named from what
// shockDecodeFlags / shockDecodeLevel do with each; the level stream numbers them one lower.
enum ShockFlagsOp : std::uint8_t {
    kShockFlagsOpJump = 1,
    kShockFlagsOpLoopStart = 2,
    kShockFlagsOpLoopEnd = 3,
    kShockFlagsOpCallback = 0x3F,
};
enum ShockLevelOp : std::uint8_t {
    kShockLevelOpJump = 0,
    kShockLevelOpLoopStart = 1,
    kShockLevelOpLoopEnd = 2,
    kShockLevelOpCallback = 0x3F,
};

// One 64-byte node of a pad's shock list (the pool steps 64, RETAIL KERNEL 0x40007958). Shock_Request
// returns it; +0x04/+0x08.. decode the flags stream and +0x14/+0x18.. the level stream; +0x30/+0x34 link it.
struct ShockRequest {
    std::uint8_t state;                // guess
    std::uint8_t unused_patternByte1;  // written (Shock_Request pattern word bits 8..15), never read
    // The level decoder scales by it; the flags decoder turns its upper nibble into the on/off duty cycle.
    std::uint8_t intensity;       // guess
    std::uint8_t timeScale;       // guess
    std::uint32_t flagsStream;    // guess
    std::uint16_t flagsCursor;    // guess
    std::uint16_t flagsPos;       // guess
    std::uint16_t flagsSegStart;  // guess
    std::uint16_t flagsSegEnd;    // guess
    std::uint16_t flagsTime;      // guess
    std::uint16_t flagsSegLen;    // guess
    std::uint32_t levelStream;    // guess
    std::uint16_t levelCursor;    // guess
    std::uint16_t levelPos;       // guess
    std::uint16_t levelSegStart;  // guess
    std::uint16_t levelSegEnd;    // guess
    std::uint16_t levelTime;      // guess
    std::uint16_t levelSegLen;    // guess
    std::uint8_t levelFrom;       // guess
    std::uint8_t levelTo;         // guess
    std::uint8_t flagsLoopCount;  // guess
    std::uint8_t levelLoopCount;  // guess
    std::uint32_t requestSeq;     // guess
    std::uint32_t requestFlags;   // guess
    std::uint32_t prev;           // guess
    std::uint32_t next;           // guess
    std::uint8_t voiceSet;        // guess
    std::uint8_t pad39[0x3];
    std::uint32_t seEntry;  // guess
};
static_assert(offsetof(ShockRequest, state) == 0x0);
static_assert(offsetof(ShockRequest, unused_patternByte1) == 0x1);
static_assert(offsetof(ShockRequest, intensity) == 0x2);
static_assert(offsetof(ShockRequest, timeScale) == 0x3);
static_assert(offsetof(ShockRequest, flagsStream) == 0x4);
static_assert(offsetof(ShockRequest, flagsCursor) == 0x8);
static_assert(offsetof(ShockRequest, flagsPos) == 0xA);
static_assert(offsetof(ShockRequest, flagsSegStart) == 0xC);
static_assert(offsetof(ShockRequest, flagsSegEnd) == 0xE);
static_assert(offsetof(ShockRequest, flagsTime) == 0x10);
static_assert(offsetof(ShockRequest, flagsSegLen) == 0x12);
static_assert(offsetof(ShockRequest, levelStream) == 0x14);
static_assert(offsetof(ShockRequest, levelCursor) == 0x18);
static_assert(offsetof(ShockRequest, levelPos) == 0x1A);
static_assert(offsetof(ShockRequest, levelSegStart) == 0x1C);
static_assert(offsetof(ShockRequest, levelSegEnd) == 0x1E);
static_assert(offsetof(ShockRequest, levelTime) == 0x20);
static_assert(offsetof(ShockRequest, levelSegLen) == 0x22);
static_assert(offsetof(ShockRequest, levelFrom) == 0x24);
static_assert(offsetof(ShockRequest, levelTo) == 0x25);
static_assert(offsetof(ShockRequest, flagsLoopCount) == 0x26);
static_assert(offsetof(ShockRequest, levelLoopCount) == 0x27);
static_assert(offsetof(ShockRequest, requestSeq) == 0x28);
static_assert(offsetof(ShockRequest, requestFlags) == 0x2C);
static_assert(offsetof(ShockRequest, prev) == 0x30);
static_assert(offsetof(ShockRequest, next) == 0x34);
static_assert(offsetof(ShockRequest, voiceSet) == 0x38);
static_assert(offsetof(ShockRequest, pad39) == 0x39);
static_assert(offsetof(ShockRequest, seEntry) == 0x3C);
static_assert(sizeof(ShockRequest) == 0x40);

// The voice-set file Init_ShockVoiceSet resolves: word offsets of its three tables.
struct ShockVoiceSetFile {  // guess
    std::uint8_t pad00[0x2];
    std::uint16_t flagsTableOffset;  // guess
    std::uint8_t pad04[0x2];
    std::uint16_t levelTableOffset;  // guess
    std::uint16_t entryCount;        // Shock_Request's bound on the SE id  // guess
    std::uint16_t entryTableOffset;  // guess
};
static_assert(offsetof(ShockVoiceSetFile, flagsTableOffset) == 0x2);
static_assert(offsetof(ShockVoiceSetFile, levelTableOffset) == 0x6);
static_assert(offsetof(ShockVoiceSetFile, entryCount) == 0x8);
static_assert(offsetof(ShockVoiceSetFile, entryTableOffset) == 0xA);

// The four words Init_ShockVoiceSet fills: the file and its tables as PS2 addresses.
struct ShockVoiceSet {         // guess
    std::uint32_t file;        // guess
    std::uint32_t flagsTable;  // guess
    std::uint32_t levelTable;  // guess
    std::uint32_t entries;     // guess
};
static_assert(offsetof(ShockVoiceSet, file) == 0x0);
static_assert(offsetof(ShockVoiceSet, flagsTable) == 0x4);
static_assert(offsetof(ShockVoiceSet, levelTable) == 0x8);
static_assert(offsetof(ShockVoiceSet, entries) == 0xC);
static_assert(sizeof(ShockVoiceSet) == 0x10);

// The registry Init_Shock publishes in shockVoiceSetRegistry: capacity slots of ShockVoiceSet addresses
// (Shock_SetShockVoiceSet, shockCreateNode) and the hook Shock_Decode hands the two decoders.
struct ShockVoiceSetRegistry {
    std::int32_t capacity;
    std::uint32_t slots;
    std::uint32_t decodeHook;
};
static_assert(offsetof(ShockVoiceSetRegistry, slots) == 0x4);
static_assert(offsetof(ShockVoiceSetRegistry, decodeHook) == 0x8);
static_assert(sizeof(ShockVoiceSetRegistry) == 0xC);

}  // namespace kernel
