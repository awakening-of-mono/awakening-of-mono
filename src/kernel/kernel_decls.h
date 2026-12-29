#pragma once
#include "kernel_cells_scalar.h"
#include "../debug/debug_hooks_backend.h"
#include "debug/crash_handler.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>  // std::min — used by fileRead below; was arriving transitively only
#include <new>
#include <unordered_map>
#include <deque>
#include <vector>
#include "memory/ps2_memory.h"
#include "io/file_backend.h"
#include "pad/pad.h"
#include "math/vu0_intrinsics.h"
#include "math/ios_math_constants.h"
#include "isys/strhash_resolve.h"
#include "isys/xff2_reloc.h"
#include "isys/isys_module_obj_struct.h"
#include "isys/isys_obj_struct.h"
#include "../manager/character/script_class_header_struct.h"
#include "sound/sg2_vab_struct.h"
#include "render/gs_hw_fields.h"  // GS register ids for gsReg
#include "render/gs_reglist_struct.h"
#include "render/dl_state_record_struct.h"
#include "render/render_backend.h"
#include "../link/name_registry_backend.h"  // functionOf / missingFunction for the dispatch sites
#include "platform/mod_lua_backend.h"

namespace gamecore {
extern int DldSysUndefSymbol;
}

// systemConfLang and gamecore's selectLanguage: the PS2 system configuration language codes.
enum SystemLanguage : std::int32_t {
    kSysLangJapanese = 0,
    kSysLangEnglish = 1,
    kSysLangFrench = 2,
    kSysLangSpanish = 3,
    kSysLangGerman = 4,
    kSysLangItalian = 5,
    kSysLangDutch = 6,
    kSysLangPortuguese = 7,
};

// ================= TYPE PRELUDES (structs/enums/typedefs, dependency order) =================

// ---- IirState (biquad filter, from KERNEL 0x4002ee38-0x4002f094) ----
namespace kernel {
struct IirState {
    int32_t mode;       // +0x00: filter mode selector (1-5)
    float coefA0;       // +0x04: divisor  // guess
    float coefA1;       // +0x08  // guess
    float coefA2;       // +0x0c  // guess
    float coefB0;       // +0x10  // guess
    float coefB1;       // +0x14  // guess
    float coefB2;       // +0x18  // guess
    float inHist2;      // +0x1c: x[n-2]  // guess
    float inHist1;      // +0x20: x[n-1]  // guess
    float outHist2;     // +0x24: y[n-2]  // guess
    float outHist1;     // +0x28: y[n-1]  // guess
    float q_factor;     // +0x2c: f13 param (Q factor)
    float freq;         // +0x30: f12 param (cutoff frequency)
    float coeff_norm0;  // +0x34: normalized coeff 0
    float coeff_norm1;  // +0x38: normalized coeff 1
    float coeff_norm2;  // +0x3c: normalized coeff 2
    float coeff_norm3;  // +0x40: normalized coeff 3
    float coeff_norm4;  // +0x44: normalized coeff 4
};
}  // namespace kernel

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <functional>
#include <mutex>

namespace kernel {

constexpr int THREAD_MAX = 16;
constexpr int SEMA_MAX = 64;

// EE-kernel thread states the system-thread seam (thread/ee_thread_backend.h) models.
enum class EeThreadState : int32_t { Dormant = 0, Ready, Run, WaitSleep, WaitSema, WaitCd, WaitFrame, WaitDelay };

struct ThreadSlot {
    bool active = false;
    int32_t priority = 0;
    void* entryPoint = nullptr;
    void* stackBase = nullptr;
    int32_t stackSize = 0;
    bool sleeping = false;
    // System-thread seam (rule 4(b)); written only by the EE syscalls in thread/ee_thread_backend.h.
    EeThreadState state = EeThreadState::Dormant;
    int32_t wakeupCount = 0;
    int32_t waitSema = -1;
    int64_t queueKey = 0;       // FIFO order within a priority, ready queue and sema waits
    void* hostFiber = nullptr;  // the fiber executing on this EE thread's behalf
    void* ownFiber = nullptr;   // the fiber the seam created; null for the adopted host main
    void (*hostEntry)() = nullptr;
    int32_t startArg = 0;
    bool fiberSpent = false;  // TerminateThread abandoned the fiber mid-body
    uint32_t delayUntil = 0;  // vblankSerial that ends a DelayThread
};

struct SemaSlot {
    bool active = false;
    int32_t count = 0;
    int32_t maxCount = 1;
};

struct ThreadSystem {
    ThreadSlot threads[THREAD_MAX] = {};
    SemaSlot semas[SEMA_MAX] = {};
    int32_t currentThread = 0;
    std::mutex globalMutex;  // single mutex for all sync (PS2 is single-core)
    bool initialized = false;

    // System-thread seam state (rule 4(b), thread/ee_thread_backend.h).
    static constexpr int INTC_MAX = 16;
    int32_t (*intcHandler[INTC_MAX])() = {};
    bool inInterrupt = false;
    bool reschedulePending = false;
    int64_t readyHeadKey = 0;
    int64_t readyTailKey = 0;
    uint32_t virtualVBlanks = 0;
    uint32_t idleRun = 0;              // consecutive idle passes, for the blocked-thread report
    int32_t hostMainThread = 0;        // the EE id InitMainThread gave the host main context
    uint32_t vblankSerial = 0;         // INTC 2 deliveries, from idle() or the host frame loop
    uint32_t idleReleaseSerial = ~0u;  // vblankSerial at the idle thread's last releasing receive
    uint32_t cdReadsThisVBlank = 0;    // sceCdSync(0) completions since the last INTC 2
    int32_t frameWaiter = 0;           // host-main while runFrameWait lets lower threads run

    void init() {
        for (auto& t : threads)
            t = {};
        for (auto& s : semas)
            s = {};
        currentThread = 0;
        for (auto& h : intcHandler)
            h = nullptr;
        inInterrupt = false;
        reschedulePending = false;
        readyHeadKey = 0;
        readyTailKey = 0;
        virtualVBlanks = 0;
        vblankSerial = 0;
        idleReleaseSerial = ~0u;
        cdReadsThisVBlank = 0;
        frameWaiter = 0;
        initialized = true;
    }

    // The EE-kernel syscalls the KERNEL module imports (sect 65521), as host equivalents.
    int32_t InitMainThread(int32_t priority);
    int32_t CreateThread(void (*entry)(), int32_t stackSize, int32_t priority);
    int32_t StartThread(int32_t id, int32_t arg);
    void ExitThread();
    int32_t TerminateThread(int32_t id);
    int32_t DeleteThread(int32_t id);
    int32_t GetThreadId();
    int32_t SleepThread();
    int32_t WakeupThread(int32_t id);
    int32_t iWakeupThread(int32_t id);
    int32_t WaitSema(int32_t semaId);
    int32_t SignalSema(int32_t semaId);
    int32_t iSignalSema(int32_t semaId);
    int32_t AddIntcHandler(int32_t cause, int32_t (*handler)());
    int32_t WaitCdSync();  // sceCdSync(0)
    void DelayThread(uint32_t usec);
    // Seam mechanics: interrupt delivery, the scheduling decision, and the idle thread.
    void raiseIntc(int32_t cause);
    void reschedule();
    int32_t pickReady() const;
    void makeReady(int32_t id, bool atHead);
    void switchTo(int32_t id);
    void idle();
    bool idleReceive();
    void runFrameWait();
};

// --- Thread functions ---

// --- Semaphore functions ---

// --- Semaphore wait/signal ---

constexpr int SUBTHREAD_OVERHEAD = 51;  // 0x33 bytes (from isysGetSubThreadWorkSize)

// --- Boot functions ---

// ==========================================
// Scheduler / Interrupt functions (Rule 6: PS2 hardware)
// ==========================================

// ==========================================
// Init/Boot Sequence (PS2 system init)
// ==========================================

// ==========================================
// Misc PS2 hardware functions (Rule 6 no-ops)
// ==========================================

// Forward declarations for helper functions
void iosFree(void* resource);

// NOTE: GAMEUTIL_get_interp_value is NOT a standalone function — it's a mid-function
// label within isysMoveModuleObj (0x40008438), which is already ported in
// isys_backend.h as a no-op stub (PS2 module system → static linking on PC).

}  // namespace kernel

// === end transitional wrapper ===

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace ios {

// Partition handle — opaque int matching PS2 pointer size.
// On PS2 this pointed to a partition header struct in EE RAM.
// On PC we accept it for API compatibility but route to standard heap.
using Partition = int32_t;

// The root partition is the cell's ADDRESS (`la reg,rootPtn`), spelled `::kernel::rootPtn`
// (kernel/memory/ios_malloc_cells.h) in preview- and retail-anchored bodies alike: one PS2 cell, one
// host home.

// --- Platform replacements (matching KERNEL signatures) ---

// --- Debug support ---

// Global storage for debug callback (matching PS2 global at 0x40032ca8)
extern void (*g_memoryDebugCallback)(void*);

}  // namespace ios

// === end transitional wrapper ===

#include <cmath>
#include <cstdint>
#include <cstring>

namespace kernel {

// Forward decl: iosGetAlignSinCosf is defined in math/ios_math.h (kernel.h includes this
// header first) — declare it here to break the inline cross-header cycle.
inline void iosGetAlignSinCosf(float rad, float* outSin, float* outCos);

constexpr float IOS_PI = 3.1415925f;                // 0x40490fda
constexpr float IOS_TWO_PI = 0x1.921fb60000000p+2;  // 0x40c90fdb
constexpr float IOS_INT16_TO_RAD = IOS_TWO_PI / 65536.0f;
constexpr float IOS_RAD_TO_INT16 = ::vu0::ps2_div(65536.0f, IOS_TWO_PI);

// --- Int16 angle trig (table-based in original, we use std math) ---

// --- Float angle trig ---

// --- Inverse trig ---

constexpr int IOS_SINCOS_TABLE_SIZE = 16385;

struct SinCosTable {
    float sinTable[IOS_SINCOS_TABLE_SIZE];
    int initialized = 0;
};

// --- Color scale ---

// --- Vector utilities ---

// --- Vector stabilize (project to plane + normalize) ---

// --- Rotation vector functions ---

// --- MMI vector multiply ---

// --- Power / modulo ---

// --- Vector operations ---

}  // namespace kernel

// === end transitional wrapper ===

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace kernel {

// Forward decls: iosGetTableSin/Cos are defined in math/ios_math.h; declare them here to
// break the inline cross-header cycle. Definitions resolve within the TU.
inline float iosGetTableSin(int16_t angle);
inline float iosGetTableCos(int16_t angle);

// 4x4 matrix in row-major order (matching PS2 VU0 row layout)
struct Mat4 {
    float m[4][4];
};

constexpr int IOS_MATRIX_STACK_SIZE = 32;

struct IosMatrixState {
    Mat4 current;  // vf1-vf4 equivalent
    Mat4 stack[IOS_MATRIX_STACK_SIZE];
    int stackPtr;  // current stack depth
};

// iosGetCurrentDC: see dc_backend.h (avoids duplicate definition)

}  // namespace kernel

// === end transitional wrapper ===

#include <cmath>
#include <cstdint>
#include <cstring>
#include "pad/pad.h"
#include "math/vu0_intrinsics.h"  // namespace vu0: load/store/vabs/vftoi etc. (file scope!)

namespace kernel {

// Forward decl: iosIColToFvec is defined in math/ios_vector.h — declare it here to break the
// inline cycle.
inline void iosIColToFvec(float* out, uint32_t col);

// ==========================================
// Basic Vector Operations
// ==========================================

// ==========================================
// Fixed-Point Vector Conversion (VU0 vftoi/vitof)
// ==========================================

// ==========================================
// Color Conversion
// ==========================================

// ==========================================
// Math Utilities
// ==========================================

#ifndef KERNEL_STRHASH_DEFINED
#define KERNEL_STRHASH_DEFINED
struct StrHashEntry {
    uint32_t hashValue;  // PS2 +0x00
    intptr_t data;       // PS2 +0x04
    const char* key;     // PS2 +0x08
    StrHashEntry* next;  // PS2 +0x0C
};

struct StrHash {
    int32_t numBuckets;      // PS2 +0x00: bucket count, a power of two
    StrHashEntry** buckets;  // PS2 +0x04: bucket array
};

#endif  // KERNEL_STRHASH_DEFINED

// ==========================================
// String Encoding Conversion
// ==========================================

// ==========================================
// Light Matrix Construction
// ==========================================

// ==========================================
// Misc Portable Functions
// ==========================================

// ==========================================
// PS2 Hardware No-ops (Rule 6)
// ==========================================

// Pad/Controller — backed by kernel::PadSystem (pad/pad.h)

// Last 15 non-sound non-clib functions:

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace kernel {

struct McInfo {
    int32_t type = 2;          // PS2 MC type (2 = standard 8MB)
    int32_t freeSpace = 8000;  // free space in KB
    int32_t formatted = 1;     // 1 = formatted
};

struct McSystem {
    std::string basePath = "saves";  // local save directory
    std::string currentDir = "/";
    bool initialized = false;
};

}  // namespace kernel

// === end transitional wrapper ===

#include <cmath>
#include <cstdint>
#include <cstring>

namespace kernel {

inline void GetQuaternionByEulerXYZ(float* q, float rx, float ry, float rz);
inline void GetQuaternionByEulerYXZ(float* q, float pitchX, float yawY, float rollZ);
// (out, rx, ry, rz): preview KERNEL 0x400104C0 tests f14 -- the THIRD float -- first, against
// ZUnitVector; f12 pairs with XUnitVector and f13 with YUnitVector.  ZXY is the composition
// order, not the argument order.
inline void GetQuaternionByEulerZXY(float* q, float rx, float ry, float rz);
inline void GetStabYRotQuaternion(float* out, const float* q);
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
inline void iosMulCurrentMatrixR(const Mat4& input);
inline float iosGetATan2fExact(float y, float x);

constexpr float QUAT_PI = 3.1415925f;

constexpr int QUAT_STACK_SIZE = 64;

struct QuatState {
    float stack[QUAT_STACK_SIZE][4];  // {i, j, k, s}; the current quaternion is stack[stackPtr]
    int stackPtr;
};

}  // namespace kernel

namespace kernel {}  // namespace kernel (moved TU-restructure functions)

// === end transitional wrapper ===

#include <bgfx/bgfx.h>
#include <cstdint>
#include <cstring>

namespace kernel {

constexpr int DC_MAX = 16;
constexpr int DC_STACK_MAX = 8;

struct DisplayContext {
    bool active = false;
    int32_t group = 0;
    // Viewport
    int16_t viewX = 0, viewY = 0;
    int16_t viewW = 640, viewH = 448;  // PS2 default: 640×448
    // Clear params
    uint32_t clearColor = 0x000000FF;  // ABGR black
    float clearDepth = 1.0f;
    bool clearOnActivate = false;
    // Scissor (same as viewport by default)
    int16_t scissorX = 0, scissorY = 0;
    int16_t scissorW = 640, scissorH = 448;
};

struct DCSystem {
    DisplayContext contexts[DC_MAX] = {};
    int32_t stack[DC_STACK_MAX] = {};
    int32_t stackDepth = 0;
    int32_t currentDC = 0;
    bool initialized = false;

    void init() {
        for (auto& dc : contexts)
            dc = {};
        // DC 0 is the root/default context
        contexts[0].active = true;
        stackDepth = 0;
        currentDC = 0;
        initialized = true;
    }
};

// --- Replaces KERNEL DC functions ---

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>

namespace kernel {

struct DLState {
    // Scheduler callbacks — stored so they can be called by the frame loop
    using CallbackFn = void (*)();
    CallbackFn iStartFunc = nullptr;      // frame start (VSync interrupt)
    CallbackFn gpFinishFunc = nullptr;    // GS path complete
    CallbackFn iFinishFunc = nullptr;     // interrupt finish
    CallbackFn dlTransFunc = nullptr;     // DL transfer complete
    CallbackFn vSchedulerFunc = nullptr;  // VSync scheduler tick
    CallbackFn syncNoReturnFunc = nullptr;
};

// --- Buffer management ---

// --- Layer stack ---
// PS2: rendering layers control draw order (0=background, 31=overlay).
// On PC: maps to bgfx view IDs for sort-order rendering.

// --- Object locking ---
// PS2: prevents DMA object from being overwritten during transfer.
// PC: reference counting for safety.

// --- Buffer queries ---

// --- Packet allocation ---
// PS2: allocates space in the DMA chain. PC: no DMA chain, returns 0.

// Replaces iosTransTex (0x40018140): one GS texture-upload request.
struct TexTransferRequest {
    int32_t src;           // a0 -> s5  EE-side source address
    int32_t vramWordAddr;  // a1 -> s4  GS local-memory word address
    int32_t width;         // a2 -> s1
    int32_t height;        // a3 -> s2
    int32_t psm;           // t0 -> s3  GS pixel storage mode; >= 45 makes the size -1
};

}  // namespace kernel

// === end transitional wrapper ===

#include <bgfx/bgfx.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace kernel {

// --- GS state tracking ---
// On PS2: GS registers are written via GIF packets.
// On PC: we track the state so bgfx can use it at frame end.

struct GSState {
    uint32_t bgColor = 0x000000FF;  // ABGR black
    int32_t screenWidth = 640;      // the draw size, retail d+0x08 / d+0x0C
    int32_t screenHeight = 448;     // PS2 default NTSC
    int32_t dispWidth = 640;        // the display size, retail d+0x00 / d+0x04
    int32_t dispHeight = 448;
    int32_t screenOffsetX = 0;
    int32_t screenOffsetY = 0;
    int32_t field = 0;
    bool progressive = false;
    int32_t drawContext = 0;

    // Queued 2D rectangles for deferred rendering
    struct Rect {
        int32_t x1, y1, x2, y2;
        uint32_t color;  // PS2 RGBA (R,G,B,A with A=0-128)
        int32_t z;
        bool filled;
        int32_t primReg = 0;
    };
    std::vector<Rect> queuedRects;
};

// --- GIF packet building ---
// On PS2: builds VIF/GIF DMA packets. On PC: accumulates register writes
// for state tracking.

// --- Screen management ---

// Replaces iosCopyFrameBuffer (0x400149C0): blit framebuffer region
// PS2: GS local→local copy via BITBLTBUF+TRXPOS+TRXREG registers.
// PC: queue blit request for bgfx at frame end.
struct BlitRequest {
    int32_t srcX, srcY, dstX, dstY, w, h;
};

// --- Display Parameter Query Functions ---
// PS2: these query CRTC registers to get display/framebuffer configuration.
// PC: return values from GSState. These are called by debug display code.

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstring>
#include <vector>

namespace kernel {

// Forward decls: defined in ui/font_code.h (kernel.h pulls this header in first) — declare to break the inline cross-header cycle.
inline int32_t iosGetFontIDWithJIS(int32_t jisCode);
inline int32_t iosGetFontIDWithSJIS(int32_t sjisCode);
inline int32_t iosGetFontIDWithEUC(int32_t eucCode);

constexpr int FONT_MAX_SLOTS = 2;   // Only 2 real entries in size table at 0x40033328
constexpr int FONT_SLOT_SIZE = 32;  // 32 bytes per slot at 0x000865B8
// Slot 0: 11×22 pixels, 242 bytes/glyph (ASCII range)
// Slot 1: 13×26 pixels, 338 bytes/glyph (JIS X 0208 kanji)

struct FontSlot {
    bool loaded = false;
    const uint8_t* dataBase = nullptr;  // glyph bitmap base pointer
    int32_t dataSize = 0;               // total data size
    int32_t glyphWidth = 0;             // pixels per glyph width (+0x10)
    int32_t glyphHeight = 0;            // pixels per glyph height (+0x14)
    int32_t glyphStride = 0;            // bytes per glyph = ceil(w/8) * h (1bpp)
};

struct FontSystem {
    FontSlot slots[FONT_MAX_SLOTS] = {};
    std::vector<uint8_t> fontData;  // loaded from KERNEL .rodata
    bool initialized = false;

    // Load font data from extracted KERNEL binary
    void loadFromRodata(const uint8_t* rodata, int32_t size) {
        fontData.assign(rodata, rodata + size);
        initialized = true;
    }

    // Register a font slot (called during KERNEL init)
    void registerSlot(int slot, const uint8_t* base, int32_t size, int32_t width, int32_t height) {
        if (slot < 0 || slot >= FONT_MAX_SLOTS)
            return;
        slots[slot].loaded = true;
        slots[slot].dataBase = base;
        slots[slot].dataSize = size;
        slots[slot].glyphWidth = width;
        slots[slot].glyphHeight = height;
        slots[slot].glyphStride = width * height;  // 8bpp assumed
    }
};

struct FontInfo {
    std::uint8_t pad00[0x8];
    int32_t dataBase;  // +0x08
    std::uint8_t pad0C[0x4];
    int32_t glyphWidth;   // +0x10
    int32_t glyphHeight;  // +0x14
    int32_t advanceTrim;  // the pen advances glyphWidth - advanceTrim / 2  // guess
    int32_t lineTrim;     // a line steps glyphHeight - lineTrim  // guess
};
static_assert(offsetof(FontInfo, dataBase) == 0x08);
static_assert(offsetof(FontInfo, glyphWidth) == 0x10);
static_assert(offsetof(FontInfo, advanceTrim) == 0x18);
static_assert(offsetof(FontInfo, lineTrim) == 0x1C);
static_assert(sizeof(FontInfo) == 0x20);

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstring>
#include <vector>

namespace kernel {

constexpr int LETTER_MAX_TYPES = 20;  // init_letter_type_store 0x4001AF5C: loop count 0x13+1

struct LetterType {
    int32_t kind;               // +0x00: 0=single receiver, 1=group early-stop-on-accept,
                                //        2=full group walk (ctor default)
    int32_t headerSize;         // +0x04: region-A size (create_letter 0x4001A7FC/0x4001A878)
    uint32_t createHook;        // +0x08: PS2 word — void(regionA)      (jalr 0x4001A864)
    uint32_t filterCb;          // +0x0C: PS2 word — int(obj, regionA)  (jalr 0x4001ABF4)
    int32_t contentsSize;       // +0x10: region-B size (create_letter 0x4001A804)
    uint32_t contentsInitHook;  // +0x14: PS2 word — void(regionB)      (jalr 0x4001A890)
};
static_assert(sizeof(LetterType) == 0x18, "LetterType is the PS2 0x18-byte record");

// Letter — the raw block create_letter 0x4001A7B0 allocates:
// iosMallocAlign(*(0x40033320), headerSize + contentsSize + 0x30, 16).
struct Letter {
    int32_t refcount;    // +0x00: create=1; 0x4001A928 ++ / 0x4001A938 -- (frees at 0)
    float reachTime;     // +0x04: is_letter_reach_time 0x4001A99C lwc1 f0,4(a0)
    float reachElapsed;  // +0x08: is_letter_reach_time 0x4001A998 lwc1 f1,8(a0)
    int32_t typeId;      // +0x0C: type-store index (create_letter 0x4001A834)
    uint32_t lt;         // +0x10: LetterType* (create_letter 0x4001A848)
    int32_t receiver;    // +0x14: OBJECT (kind 0) or GROUP (kind!=0) — 0x4001A918 movn
    uint32_t header;     // +0x18: region A = letter+0x30 (0x4001A850)
    uint32_t contents;   // +0x1C: region B = header + lt->headerSize (0x4001A87C)
    int32_t sendable;    // +0x20: create_letter=0, init_letter=1 (0x4001A8F8)
    // +0x24..+0x2F pad; +0x30.. region A then region B (reached via header/contents).
};
static_assert(sizeof(Letter) == 0x24, "Letter header cells are +0x00..+0x20");

// LetterNode — the 12-byte post-chain node push_back_letter_in_post 0x4001AD88 allocates
// (iosMallocAlign(*(0x40033320), 12, 16)).
struct LetterNode {
    uint32_t letter;  // +0x00: the Letter (doubles as a letter SLOT for 0x4001A938)
    uint32_t next;    // +0x04
    uint32_t prev;    // +0x08
};
static_assert(sizeof(LetterNode) == 0x0C, "LetterNode is the PS2 12-byte node");

// LetterPost — the 20-byte mailbox create_letter_post 0x4001AC30 allocates.
// Layout settled by open_letter_post 0x4001AD28 / the iterator 0x4001AD38 / the
// push_back tail 0x4001ADF8 (+0 is the chain COUNT, not a flag).
struct LetterPost {
    int32_t count;  // +0x00: chain count (get_total_letter_in_post 0x4001AD20)
    uint32_t head;  // +0x04: LetterNode*
    uint32_t tail;  // +0x08: LetterNode*
    uint32_t cur;   // +0x0C: current iteration node (discard_selecting's target)
    uint32_t iter;  // +0x10: iteration cursor (snapshot of head at open)
};
static_assert(sizeof(LetterPost) == 0x14, "LetterPost is the PS2 20-byte record");

// (The former LetterManager/getLetterManager() host container is GONE — replaced by the
//  raw cells: root post 0x400BD190, type store 0x400BD198[20], partition cell 0x40033320.)

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <chrono>
#include <ctime>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// <windows.h> defines `near`/`far` as empty legacy-segment macros, which break
// any ported function using them as identifiers (e.g. fog near/far planes).
// This is the TU's only <windows.h> include, so undef here clears them globally.
#undef near
#undef far
#else
#include "platform/host_fiber_backend.h"
#endif
#include <functional>
#include <unordered_map>
#include <fstream>
#include <atomic>

// SDL_GameController is declared in SDL_gamecontroller.h (included via runtime.h)

namespace manager {
inline void execScript();
}  // nico/exec_script.h, MANAGER 0x40280048
namespace manager {
inline uint8_t* GetScriptClass(uint8_t* obj);
}

namespace kernel {
namespace platform {

// ===================================================================
// Math Library Functions (retail KERNEL)
// ===================================================================

struct TimerState {
    uint32_t startTicks = 0;
    uint64_t perfFreq = 1;
    uint64_t perfStart = 0;
    bool initialized = false;

    // Cached values — updated once per frame by runtime.h
    uint32_t cachedTicks = 0;
    uint64_t cachedPerf = 0;

    // Call once at startup (after SDL_Init)
    void init(uint32_t sdlTicks, uint64_t sdlPerfCounter, uint64_t sdlPerfFreq) {
        startTicks = sdlTicks;
        perfStart = sdlPerfCounter;
        perfFreq = sdlPerfFreq > 0 ? sdlPerfFreq : 1;
        cachedTicks = sdlTicks;
        cachedPerf = sdlPerfCounter;
        cachedT0Perf = sdlPerfCounter;
        initialized = true;
    }

    // EE Timer 0 CUE (T0_MODE bit 7), which ischedStop / ischedRestart clear and set: the host
    // Timer 0 clock is the perf counter less the time CUE was clear.
    bool t0Counting = true;
    uint64_t t0StopPerf = 0;
    uint64_t t0StoppedTotal = 0;
    uint64_t cachedT0Perf = 0;

    void stopT0(uint64_t sdlPerfCounter) {
        if (!t0Counting)
            return;
        t0Counting = false;
        t0StopPerf = sdlPerfCounter;
    }
    void startT0(uint64_t sdlPerfCounter) {
        if (t0Counting)
            return;
        t0Counting = true;
        t0StoppedTotal += sdlPerfCounter - t0StopPerf;
    }

    // The host freeze (kernel/platform/game_freeze_backend.h): its span is taken out of the clock, and out of
    // Timer 0 unless CUE was already clear (no tick runs while held, so CUE cannot change inside it).
    bool hostHolding = false;
    bool hostHoldT0 = false;
    uint64_t hostHoldPerf = 0;
    uint64_t hostHeldTotal = 0;
    uint64_t hostHeldT0Total = 0;

    void holdHost(uint64_t sdlPerfCounter) {
        if (hostHolding)
            return;
        hostHolding = true;
        hostHoldT0 = t0Counting;
        hostHoldPerf = sdlPerfCounter;
    }
    void releaseHost(uint64_t sdlPerfCounter) {
        if (!hostHolding)
            return;
        hostHolding = false;
        hostHeldTotal += sdlPerfCounter - hostHoldPerf;
        if (hostHoldT0)
            hostHeldT0Total += sdlPerfCounter - hostHoldPerf;
    }

    // Called once per frame by the main loop to update cached values
    void updateFrame(uint32_t sdlTicks, uint64_t sdlPerfCounter) {
        const uint64_t holding = hostHolding ? sdlPerfCounter - hostHoldPerf : 0u;
        cachedTicks = sdlTicks - static_cast<uint32_t>((hostHeldTotal + holding) * 1000u / perfFreq);
        cachedPerf = sdlPerfCounter;
        cachedT0Perf = sdlPerfCounter - t0StoppedTotal - (t0Counting ? 0u : sdlPerfCounter - t0StopPerf) -
                       hostHeldT0Total - (hostHoldT0 ? holding : 0u);
    }

    // PS2 bus clock ticks (147.456 MHz) — convert from SDL millisecond ticks
    int getClock(uint32_t currentTicks) const { return static_cast<int>((currentTicks - startTicks) * 147456); }
    int getClock() const { return getClock(cachedTicks); }

    float getClockSecond(uint32_t currentTicks) const {
        return static_cast<float>(currentTicks - startTicks) / 1000.0f;
    }
    float getClockSecond() const { return getClockSecond(cachedTicks); }

    int getTCount(uint64_t currentPerf) const { return static_cast<int>(currentPerf - perfStart); }
    int getTCount() const { return getTCount(cachedPerf); }

    float getSecondFromTCount(int tc) const {
        return ::vu0::ps2_div(static_cast<float>(tc), static_cast<float>(perfFreq));
    }
};

constexpr int MAX_THREADS = 1024;
constexpr int MAX_SEMAS = 64;
constexpr int MAX_MSG_QUEUES = 32;

struct ThreadInfo {
    void* entry = nullptr;
    void* fiber = nullptr;  // OS fiber handle (Windows: LPVOID from CreateFiber)
    void* work = nullptr;   // work buffer passed to entry function
    int stackSize = 0;
    bool active = false;
    bool sleeping = false;
    bool started = false;
    int32_t psObj = 0;
    int32_t entryArg = 0;
    bool jumpPending = false;
    // deleteThread was asked to free the fiber that is running it; isysWakeupSubThread completes the
    // delete once the fiber has switched back to mainFiber.
    bool deletePending = false;
    bool inUse = false;  // handed out by createThread, not yet released by deleteThread
    // A host entry ran and returned: the 0x4001C264 store isysWakeupSubThread reads back.
    bool returned = false;
};

struct SemaInfo {
    int count = 0;
    int maxCount = 1;
    bool active = false;
    std::mutex mtx;
    std::condition_variable cv;
};

struct MsgQueue {
    std::queue<void*> messages;
    std::mutex mtx;
    bool active = false;
};

struct ThreadingState {
    ThreadInfo threads[MAX_THREADS] = {};
    SemaInfo semas[MAX_SEMAS] = {};
    MsgQueue msgQueues[MAX_MSG_QUEUES] = {};
    int currentThread = 0;
    int nextThreadId = 1;
    int freeThreadIds[MAX_THREADS] = {};  // FIFO ring of ids deleteThread has released
    int freeThreadHead = 0;
    int freeThreadCount = 0;
    int nextSemaId = 1;
    int nextQueueId = 1;
    void* mainFiber = nullptr;       // main thread's fiber handle
    bool fiberMode = false;          // true after convertToFiber()
    std::uint32_t mainOwnerTid = 0;  // OS thread that owns mainFiber and every task fiber
    // Rule 4(b) seam: a spawn wrapper's full-width host entry for the NEXT isysInitSubThreadObj
    // (link_bridges.h). createScriptObj carries the entry as the 32-bit setupParams[0], which
    // cannot hold a host function pointer. The bridge consumes it; the wrapper clears it.
    void* spawnHostEntry = nullptr;

    // The fiber isysInitSubThreadObj just made for a script object: the in-use, not-yet-started
    // id whose psObj is `obj`. 0 when there is none.
    int findSubThread(int32_t obj) const {
        if (obj == 0)
            return 0;
        for (int i = MAX_THREADS - 1; i > 0; --i)
            if (threads[i].inUse && threads[i].psObj == obj && !threads[i].started)
                return i;
        return 0;
    }

    // AOM_TRACE_FIBER: the scheduler's own switch log.  Host diagnostic inside the rule-4(b)
    // fiber scheduler.
    static bool fibTrace() {
        static const bool on = AOM_DBG_ON(TraceFiber);
        return on;
    }
    static void fibLog(const char* fmt, ...) {
        if (!fibTrace())
            return;
        std::va_list ap;
        va_start(ap, fmt);
        std::fprintf(stderr, "[fib] ");
        std::vfprintf(stderr, fmt, ap);
        va_end(ap);
        std::fputc('\n', stderr);
        std::fflush(stderr);
    }
    // Always on, capped at 8.  SwitchToFiber issued from a thread that does not own the fiber, or
    // a yield issued while already ON mainFiber, is undefined behaviour whose only symptom is a
    // 0-CPU hang; no other oracle in the tree can report it.
    void fibCheckYield(const char* site) {
        if (!fiberMode)
            return;
#ifdef _WIN32
        const std::uint32_t tid = static_cast<std::uint32_t>(GetCurrentThreadId());
        void* cur = GetCurrentFiber();
#else
        const std::uint32_t tid = static_cast<std::uint32_t>(gettid());
        void* cur = hostFiberCurrent();
#endif
        if (tid == mainOwnerTid && cur != mainFiber)
            return;
        static int warned = 0;
        if (warned++ >= 8)
            return;
        std::fprintf(stderr, "[fib] WRONG-CONTEXT %s: tid=%u (owner %u) cur=%p main=%p thread=%d\n", site, tid,
                     mainOwnerTid, cur, mainFiber, currentThread);
        std::fflush(stderr);
    }

    // Convert main thread to fiber mode.
    // Must be called before any createThread.
    // Matches PS2 KERNEL init: iosInitThreadSystem sets up the cooperative scheduler.
    void convertToFiber() {
#ifdef _WIN32
        if (!fiberMode) {
            mainFiber = ConvertThreadToFiber(nullptr);
            fiberMode = true;
            mainOwnerTid = static_cast<std::uint32_t>(GetCurrentThreadId());
            s_instance = this;
            fibLog("convertToFiber mainFiber=%p ownerTid=%u", mainFiber, mainOwnerTid);
        }
#else
        if (!fiberMode) {
            mainFiber = hostFiberThreadInit();
            fiberMode = true;
            mainOwnerTid = static_cast<std::uint32_t>(gettid());
            s_instance = this;
            fibLog("convertToFiber mainFiber=%p ownerTid=%u", mainFiber, mainOwnerTid);
        }
#endif
    }

    void shutdownFibers() {
        for (int i = 1; i < MAX_THREADS; i++) {
            if (threads[i].fiber && threads[i].fiber != mainFiber) {
#ifdef _WIN32
                DeleteFiber(threads[i].fiber);
#else
                hostFiberDelete(static_cast<HostFiber*>(threads[i].fiber));
#endif
                threads[i].fiber = nullptr;
            }
        }
#ifdef _WIN32
        if (fiberMode) {
            ConvertFiberToThread();
            mainFiber = nullptr;
            fiberMode = false;
        }
#else
        if (fiberMode) {
            hostFiberThreadExit();
            mainFiber = nullptr;
            fiberMode = false;
        }
#endif
    }

    static constexpr int kHostMinFiberStack = 0x100000;  // 1MB (Windows default thread stack)
    // CHOICE (no PS2 id space exists to copy): fresh ids first, then released ids oldest-first.
    // Tie-breaker: it keeps every id a run below MAX_THREADS lifetime spawns hands out
    // identical to the monotonic allocator, and puts the most time between a release and reuse.
    int createThread(void* entry, int stackSize) {
        int id;
        if (nextThreadId < MAX_THREADS) {
            id = nextThreadId++;
        } else if (freeThreadCount > 0) {
            id = freeThreadIds[freeThreadHead];
            freeThreadHead = (freeThreadHead + 1) % MAX_THREADS;
            --freeThreadCount;
        } else {
            return -1;
        }
        threads[id] = {};
        threads[id].inUse = true;
        threads[id].entry = entry;
        threads[id].stackSize = stackSize;
        threads[id].active = true;
        threads[id].sleeping = false;
        threads[id].started = false;
#ifdef _WIN32
        if (fiberMode && entry) {
            // Host fiber stack = max(faithful PS2 stackSize, host minimum).  The PS2 arg is kept
            // in threads[id].stackSize above (faithful); only the OS fiber reservation is floored.
            SIZE_T fiberStack = static_cast<SIZE_T>(stackSize > kHostMinFiberStack ? stackSize : kHostMinFiberStack);
            threads[id].fiber =
                CreateFiberEx(0, fiberStack, 0, fiberEntryProc, reinterpret_cast<void*>(static_cast<intptr_t>(id)));
        }
#else
        if (fiberMode && entry) {
            const std::size_t fiberStack =
                static_cast<std::size_t>(stackSize > kHostMinFiberStack ? stackSize : kHostMinFiberStack);
            threads[id].fiber =
                hostFiberCreate(fiberStack, fiberEntryProc, reinterpret_cast<void*>(static_cast<intptr_t>(id)));
        }
#endif
        return id;
    }

    void deleteThread(int id) {
        if (id <= 0 || id >= MAX_THREADS || !threads[id].inUse)
            return;
#ifdef _WIN32
        if (threads[id].fiber && threads[id].fiber != mainFiber) {
            if (fiberMode && GetCurrentFiber() == threads[id].fiber) {
                threads[id].active = false;
                threads[id].deletePending = true;
                return;
            }
            DeleteFiber(threads[id].fiber);
        }
#else
        if (threads[id].fiber && threads[id].fiber != mainFiber) {
            if (fiberMode && hostFiberCurrent() == threads[id].fiber) {
                threads[id].active = false;
                threads[id].deletePending = true;
                return;
            }
            hostFiberDelete(static_cast<HostFiber*>(threads[id].fiber));
        }
#endif
        threads[id] = {};
        freeThreadIds[(freeThreadHead + freeThreadCount) % MAX_THREADS] = id;
        ++freeThreadCount;
    }

    // Rule 4(b) host equivalent, sub-thread population: marks the slot active.
    void startThread(int id) {
        if (id > 0 && id < MAX_THREADS)
            threads[id].active = true;
    }

    void sleepThread() {
        if (currentThread > 0 && currentThread < MAX_THREADS)
            threads[currentThread].sleeping = true;
#ifdef _WIN32
        fibCheckYield("sleepThread");
        if (fiberMode && mainFiber) {
            fibLog("sleep  thread %d cur=%p -> main=%p", currentThread, GetCurrentFiber(), mainFiber);
            SwitchToFiber(mainFiber);
            fibLog("sleep  thread %d resumed", currentThread);
        }
#else
        fibCheckYield("sleepThread");
        if (fiberMode && mainFiber) {
            fibLog("sleep  thread %d cur=%p -> main=%p", currentThread, hostFiberCurrent(), mainFiber);
            hostFiberSwitch(static_cast<HostFiber*>(mainFiber));
            fibLog("sleep  thread %d resumed", currentThread);
        }
#endif
    }

    // Rule 4(b) host equivalent, sub-thread population: clears the sleeping flag.
    void wakeupThread(int id) {
        if (id > 0 && id < MAX_THREADS)
            threads[id].sleeping = false;
    }

    // Rule 4(b) host equivalent, sub-thread population (no symbol table names an iosYieldThread):
    // the running fiber switches back to mainFiber; scrRun reaches it.
    void yieldThread() {
#ifdef _WIN32
        fibCheckYield("yieldThread");
        if (fiberMode && mainFiber) {
            const int me = currentThread;
            fibLog("yield  thread %d cur=%p -> main=%p", me, GetCurrentFiber(), mainFiber);
            SwitchToFiber(mainFiber);
            fibLog("yield  thread %d resumed", me);
        }
#else
        fibCheckYield("yieldThread");
        if (fiberMode && mainFiber) {
            const int me = currentThread;
            fibLog("yield  thread %d cur=%p -> main=%p", me, hostFiberCurrent(), mainFiber);
            hostFiberSwitch(static_cast<HostFiber*>(mainFiber));
            fibLog("yield  thread %d resumed", me);
        }
#endif
    }

    int getThread() const { return currentThread; }

    int32_t currentPsObj = 0;

    // GP loop 0x4001A140..0x4001A158: the sub-thread task initgc registers (MANAGER execScript)
    // runs with ischedExecSubThread (0x40033304) held at 1.
    void runSubThreadTask() {
        auto cell = [](std::uint32_t addr) {
            return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr));
        };
        const std::uint32_t task =
            static_cast<std::uint32_t>(*cell(cell::kernel::ischedulerSubthreadTask));  // 4001a144
        if (task == 0u)
            return;                                    // 4001a148
        *cell(cell::kernel::ischedExecSubThread) = 1;  // 4001a154 (delay)
        if (::kernel::name_registry::functionOf(task) ==
            ::kernel::name_registry::fn::manager::execScript) {  // 4001a150 jalr
            ::manager::execScript();
        } else {
            ::kernel::name_registry::missingFunction("sub-thread task", task);
        }
        *cell(cell::kernel::ischedExecSubThread) = 0;  // 4001a158
    }

    // Fiber entry trampoline — called by OS when fiber first starts.
    // Uses a global pointer since this is a static callback.
    static inline ThreadingState* s_instance;

    // clang-format off
#ifdef _WIN32
    static void CALLBACK fiberEntryProc(LPVOID param) {
        ::kernel::debug::fiberStackGuarantee();
#else
    static void fiberEntryProc(void* param) {
#endif
        int id = static_cast<int>(reinterpret_cast<intptr_t>(param));
        auto* self = s_instance;
        if (!self || id <= 0 || id >= MAX_THREADS)
            return;
        self->threads[id].started = true;
        ::kernel::platform::modLuaFiberProbe(id);

        bool ran = false;  // an unmapped entry never ran, so 0x4001C264 never stores
        for (;;) {
            self->threads[id].jumpPending = false;
            ran = false;
            const std::uintptr_t addr = reinterpret_cast<std::uintptr_t>(self->threads[id].entry);
            if (addr >= 0x100000000ULL) {
                using EntryFn = void (*)(void*);
                auto fn = reinterpret_cast<EntryFn>(self->threads[id].entry);
                if (fn) {
                    fn(self->threads[id].work);
                    ran = true;
                }
            } else {
                // The priority is scriptClass+0x20, which initScriptObj stores at 0x400CFC2C.
                const std::uint32_t obj = static_cast<std::uint32_t>(self->threads[id].psObj);
                const ::manager::ScriptClassHeader* cls =
                    obj ? reinterpret_cast<const ::manager::ScriptClassHeader*>(::manager::GetScriptClass(
                              ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))
                        : nullptr;
                const int prio = cls ? cls->priority : 0;
                std::fprintf(stderr, "[sched] thread %d: unmapped PS2 entry 0x%08x (prio %d) — skipped\n", id,
                             static_cast<unsigned>(addr), prio);
            }
            if (!self->threads[id].jumpPending)
                break;
        }

        self->threads[id].returned = ran;  // 4001c264
        self->threads[id].active = false;
        self->deleteThread(id);
#ifdef _WIN32
        fibLog("thread %d entry RETURNED; parking fiber=%p", id, GetCurrentFiber());
        while (self->mainFiber) {
            self->threads[id].active = false;
            SwitchToFiber(self->mainFiber);
        }
#else
        fibLog("thread %d entry RETURNED; parking fiber=%p", id, hostFiberCurrent());
        while (self->mainFiber) {
            self->threads[id].active = false;
            hostFiberSwitch(static_cast<HostFiber*>(self->mainFiber));
        }
#endif
    }
// clang-format on

int createSema(int initCount, int maxCount) {
    int id = nextSemaId++;
    if (id >= MAX_SEMAS)
        return -1;
    semas[id].count = initCount;
    semas[id].maxCount = maxCount;
    semas[id].active = true;
    return id;
}

void deleteSema(int id) {
    if (id > 0 && id < MAX_SEMAS) {
        semas[id].count = 0;
        semas[id].maxCount = 1;
        semas[id].active = false;
    }
}

void signalSema(int id) {
    if (id <= 0 || id >= MAX_SEMAS || !semas[id].active)
        return;
    std::lock_guard<std::mutex> lock(semas[id].mtx);
    if (semas[id].count < semas[id].maxCount)
        semas[id].count++;
    semas[id].cv.notify_one();
}

void waitSema(int id) {
    if (id <= 0 || id >= MAX_SEMAS || !semas[id].active)
        return;
    std::unique_lock<std::mutex> lock(semas[id].mtx);
    semas[id].cv.wait(lock, [this, id] { return semas[id].count > 0; });
    semas[id].count--;
}

int createMsgQueue(int /*size*/) {
    int id = nextQueueId++;
    if (id >= MAX_MSG_QUEUES)
        return -1;
    msgQueues[id].active = true;
    return id;
}

void sendMsg(int id, void* msg) {
    if (id <= 0 || id >= MAX_MSG_QUEUES || !msgQueues[id].active)
        return;
    std::lock_guard<std::mutex> lock(msgQueues[id].mtx);
    msgQueues[id].messages.push(msg);
}

void* recvMsg(int id) {
    if (id <= 0 || id >= MAX_MSG_QUEUES || !msgQueues[id].active)
        return nullptr;
    std::lock_guard<std::mutex> lock(msgQueues[id].mtx);
    if (msgQueues[id].messages.empty())
        return nullptr;
    void* msg = msgQueues[id].messages.front();
    msgQueues[id].messages.pop();
    return msg;
}
};

struct PadState {
    float leftX = 0, leftY = 0;
    float rightX = 0, rightY = 0;
    uint32_t buttons = 0;
    bool connected = true;

    void getXZInputL(float* x, float* z) const {
        *x = leftX;
        *z = leftY;
    }
    void getXZInputR(float* x, float* z) const {
        *x = rightX;
        *z = rightY;
    }

    void getXZInputLwithThreshold(float* x, float* z, float threshold) const {
        *x = (std::abs(leftX) > threshold) ? leftX : 0.0f;
        *z = (std::abs(leftY) > threshold) ? leftY : 0.0f;
    }

    void getXZInputLwithThresholdIndepAxis(float* x, float* z, float tx, float tz) const {
        *x = (std::abs(leftX) > tx) ? leftX : 0.0f;
        *z = (std::abs(leftY) > tz) ? leftY : 0.0f;
    }
};

// ===================================================================
// String Hash Table (replaces PS2 custom hash)
// ===================================================================

struct StrHashTable {
    std::unordered_map<std::string, void*> table;

    int add(const char* key, void* data) {
        if (!key)
            return -1;
        table[key] = data;
        return 0;
    }

    void remove(const char* key) {
        if (key)
            table.erase(key);
    }

    void* search(const char* key) const {
        if (!key)
            return nullptr;
        auto it = table.find(key);
        return (it != table.end()) ? it->second : nullptr;
    }

    void releaseAll() { table.clear(); }
};

// ===================================================================
// Display Context (minimal state for bgfx integration)
// ===================================================================

struct DisplayContext {
    int width = 640;
    int height = 448;
    int clearR = 0, clearG = 0, clearB = 0;
    bool active = false;
};

constexpr int MAX_DC = 8;
constexpr int MAX_DC_STACK = 16;

struct DisplayState {
    DisplayContext contexts[MAX_DC] = {};
    int dcStack[MAX_DC_STACK] = {};
    int stackDepth = 0;
    int currentDC = 0;
    int rootDC = 0;
    int nextDC = 1;

    int bgR = 0, bgG = 0, bgB = 0;
    int screenW = 640, screenH = 448;
    int screenOffsetX = 0, screenOffsetY = 0;
    int gsMode = 0;
    int field = 0;
    int vsyncMode = 0;

    void* createDC(int w, int h) {
        int id = nextDC++;
        if (id >= MAX_DC)
            return nullptr;
        contexts[id] = {w, h, 0, 0, 0, true};
        return reinterpret_cast<void*>(static_cast<intptr_t>(id));
    }

    void releaseDC(void* dc) {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(dc));
        if (id > 0 && id < MAX_DC)
            contexts[id] = {};
    }

    void pushDC() {
        if (stackDepth < MAX_DC_STACK) {
            dcStack[stackDepth++] = currentDC;
        }
    }

    void popDC() {
        if (stackDepth > 0) {
            currentDC = dcStack[--stackDepth];
        }
    }

    void setBGColor(int r, int g, int b) {
        bgR = r;
        bgG = g;
        bgB = b;
    }
    void setScreenEnv(int w, int h) {
        screenW = w;
        screenH = h;
    }
};

struct Sg2State {
    int masterVolume = 127;
    bool initialized = false;
    int tickTime = 0;
    void* adpcmFunc = nullptr;
    std::vector<void*> adpcmQueue;

    void init() {
        initialized = true;
        masterVolume = 127;
    }
    void setMasterVolume(int vol) { masterVolume = vol; }
    int getMasterVolume() const { return masterVolume; }
    void tick() {
        // Per-frame audio processing — handled by SDL_mixer
        // Process ADPCM queue if scheduled
        if (adpcmFunc && !adpcmQueue.empty()) {
            // TODO: call adpcmFunc with queued data when audio backend is ready
            adpcmQueue.clear();
        }
    }
};

struct Letter {
    int type = 0;
    int refCount = 0;
    void* contentsData = nullptr;
    void* receiverData = nullptr;
    int receiverGroup = 0;
};

struct LetterPost {
    std::vector<Letter*> letters;
    bool open = false;
    int capacity = 0;
};

constexpr int MAX_LETTER_POSTS = 32;
constexpr int MAX_LETTER_TYPES = 64;

struct LetterSystem {
    using LetterCtor = std::function<Letter*()>;
    LetterCtor constructors[MAX_LETTER_TYPES] = {};
    LetterPost posts[MAX_LETTER_POSTS] = {};
    int nextPostId = 1;
    bool initialized = false;

    void init() { initialized = true; }

    void entryType(int type, LetterCtor ctor) {
        if (type >= 0 && type < MAX_LETTER_TYPES)
            constructors[type] = ctor;
    }

    Letter* createLetter(int type) {
        if (type >= 0 && type < MAX_LETTER_TYPES && constructors[type])
            return constructors[type]();
        auto* l = new Letter();
        l->type = type;
        return l;
    }

    void* createPost(int capacity) {
        int id = nextPostId++;
        if (id >= MAX_LETTER_POSTS)
            return nullptr;
        posts[id].capacity = capacity;
        posts[id].open = false;
        return reinterpret_cast<void*>(static_cast<intptr_t>(id));
    }

    void openPost(void* post) {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(post));
        if (id > 0 && id < MAX_LETTER_POSTS)
            posts[id].open = true;
    }

    void closePost(void* post) {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(post));
        if (id > 0 && id < MAX_LETTER_POSTS)
            posts[id].open = false;
    }

    void sendLetter(void* post, Letter* letter) {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(post));
        if (id > 0 && id < MAX_LETTER_POSTS && posts[id].open && letter) {
            letter->refCount++;
            posts[id].letters.push_back(letter);
        }
    }

    Letter* getNextLetter(void* post) {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(post));
        if (id <= 0 || id >= MAX_LETTER_POSTS || posts[id].letters.empty())
            return nullptr;
        Letter* l = posts[id].letters.front();
        posts[id].letters.erase(posts[id].letters.begin());
        return l;
    }

    int getTotalLetters(void* post) const {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(post));
        if (id <= 0 || id >= MAX_LETTER_POSTS)
            return 0;
        return static_cast<int>(posts[id].letters.size());
    }

    void discardAll(void* post) {
        int id = static_cast<int>(reinterpret_cast<intptr_t>(post));
        if (id > 0 && id < MAX_LETTER_POSTS)
            posts[id].letters.clear();
    }
};

struct VIntrState {
    int displayMode = 1;  // the displaymode cell (RETAIL KERNEL 0x400354A4): 1 = 50 Hz, otherwise 60 Hz
    // Host: the VBlank clock runs at 50 Hz while a movie plays, as retail plays its movies only in the
    // 50 Hz mode (BONUS_MV_50HZ_IN); the display mode stays 0. Set around moviePlayScriptEntry.
    bool movieClock50 = false;
};

struct KernelPlatform {
    TimerState timer;
    ThreadingState threading;
    PadState pad;
    StrHashTable strHash;
    DisplayState display;
    Sg2State sg2;
    LetterSystem letters;
    VIntrState vintr;

    int32_t* nowLoadingVerts = nullptr;  // cell 4003530C -- the 512-byte iosMallocAlign block
    int32_t nowLoadingFlag = 0;          // cell 40035310 -- the state word
    int32_t nowLoadingAlpha = 0;         // cell 40035314 -- the fade, 0..128 in steps of 4
    float nowLoadingPhase = 0.0f;        // cell 40035318 -- cleared when the block is rebuilt
    int64_t nowLoadingTCount = 0;        // cell 40035320 -- the previous frame's iosGetTCount

    void init() {
        sg2.init();
        letters.init();
    }
};

// ===================================================================
// Misc System Functions (retail KERNEL)
// ===================================================================

// ===================================================================
// Unified KERNEL Platform State
// ===================================================================

// ===================================================================
// Retail-only KERNEL functions (not in preview build)
// ===================================================================

}  // namespace platform
}  // namespace kernel

// === end transitional wrapper ===

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace kernel {

// ===================================================================
// String/Memory Functions
// ===================================================================

// ===================================================================
// Utility Functions
// ===================================================================

// namespace ios
}  // namespace kernel

namespace kernel {

// namespace ios
}  // namespace kernel (moved TU-restructure functions)

#include <cmath>
#include <cstring>
#include <ctime>

namespace kernel {

// ==========================================
// Public C math functions (thin wrappers to std::)
// ==========================================

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <functional>
#include <mutex>
#include <unordered_map>
#include "isys/strhash_resolve.h"  // kernel::xff2sym:: faithful hash + resident symbol table

namespace kernel {

uint32_t MakeStrHashValue(const char* str);

// ISys link node — the standard PS2 group-chain fields below match the 24-byte layout;
// pendingDeletePrev and addSeq stand for the PS2 fields +0x16 and +0x12/+0x14 -- host struct is 32 bytes.
struct IsysLinkNode {
    int32_t objDataPtr = 0;  // +0x00
    int16_t prevLink = 0;    // +0x04
    // Host carrier for the group the binary keeps at node+4 (0x40018990 `lw a2,4(a1)`): the
    // resolved groups[] slot + 1, 0 = none.  Set by the two add functions.
    int16_t groupSlot = 0;
    uint8_t unused_08 = 0;           // no reader or writer; PS2 node+0x08 is linkParam below
    uint8_t deleteFlag = 0;          // +0x0C
    uint8_t pad_0D[1] = {};          // +0x0D
    uint16_t nextLink = 0;           // +0x0E
    int32_t linkParam = 0;           // (PS2 node+0x08)
    int32_t unused_14 = 0;           // no reader or writer; PS2 node+0x14 is the object-chain link (addSeq)
    uint16_t pendingDeletePrev = 0;  // (PS2 node+0x16)
    // Host order of the object's chain (obj+0x0C..0x0E, node+0x12/+0x14): the binary appends every
    // new node to it, so the oldest live node of an object comes first.
    uint32_t addSeq = 0;
};
static_assert(sizeof(IsysLinkNode) == 32, "IsysLinkNode grew for isysDeleteAllGroup's +0x16 field "
                                          "and the object-chain order (see comments above)");

inline uint8_t& isysObjRefCount(int32_t objPtr) {
    return ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(objPtr))->groupIterCount;
}
inline uint16_t& isysObjFlags(int32_t objPtr) {
    return ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(objPtr))->deleteState;
}

// ISys group header — matches PS2 4-byte layout (2 halfwords)
struct IsysGroupHeader {
    uint16_t firstLink = 0;  // +0x00: first link index (0 = empty)
    uint16_t count = 0;      // +0x02: object count or last link
};

// isysInitObjSystem clears 0x52080 bytes of 24-byte PS2 nodes.
constexpr int ISYS_MAX_NODES = 0x52080 / 24;
constexpr int ISYS_MAX_GROUPS = 4096;
// HOST group walks in flight at once.  Walks nest -- KERNEL's group mutex (0x400332F4/F8) is
// recursive and scriptTaskMainLoop runs game code between steps -- so this is a small LIFO, not
// one cursor.
constexpr int ISYS_MAX_WALKS = 64;

struct IsysObjManager {
    IsysLinkNode nodes[ISYS_MAX_NODES] = {};
    IsysGroupHeader groups[ISYS_MAX_GROUPS] = {};
    int32_t freeHead = 1;  // first free node (0 = null sentinel)
    uint32_t nextAddSeq = 0;
    int32_t nextHandle = 1;
    // isysDeleteAllGroup's (0x400194D0) LIFO of nodes it has just marked deleted -- PS2 global
    // @ page 0x0008xxxx+13508, zeroed by isysInitObjSystem (0x40019e10). Kept as a node INDEX on
    // the host (see IsysLinkNode::pendingDeletePrev); isysDeleteObjManager drains it.
    int32_t pendingDeleteHead = 0;
    // isysRequestDeleteObj's object list (bss+0x834C8, chained through obj+0x10), a PS2 address.
    int32_t requestDeleteHead = 0;
    std::mutex mutex;
    bool initialized = false;

    struct IsysWalk {
        int32_t obj;
        int node;
        int group;
    };
    IsysWalk walks[ISYS_MAX_WALKS] = {};
    int walkCount = 0;
    // The node the last ForFirst/ForNext/SrhNext returned.  The binary hands that NODE back to
    // SrhNext and isysAddGroupRelativeWithLinkParam; the host hands the object, which names two nodes
    // while linkObjectHierarchy moves it, and the first one in the group is the deleted one.
    int lastNode = 0;
    int lastNodeOf(int32_t obj) const {
        return (lastNode > 0 && lastNode < ISYS_MAX_NODES && nodes[lastNode].objDataPtr == obj) ? lastNode : 0;
    }

    int walkFind(int32_t obj) const {
        for (int i = walkCount - 1; i >= 0; --i)
            if (walks[i].obj == obj)
                return i;
        return -1;
    }
    void walkErase(int i) {
        for (int j = i + 1; j < walkCount; ++j)
            walks[j - 1] = walks[j];
        if (walkCount > 0)
            --walkCount;
    }
    // A fresh ForFirst on a group supersedes any walk of that group the caller abandoned without
    // an isysGroupForExit; the table stays bounded whatever callers do.
    void walkOpen(int group, int32_t obj, int node) {
        for (int i = walkCount - 1; i >= 0; --i)
            if (walks[i].group == group)
                walkErase(i);
        if (walkCount >= ISYS_MAX_WALKS) {
            static bool warned = false;
            if (!warned) {
                warned = true;
                std::fprintf(stderr,
                             "[isys] WARNING: more than %d group walks in flight — the "
                             "oldest cursor is being dropped\n",
                             ISYS_MAX_WALKS);
            }
            walkErase(0);
        }
        walks[walkCount++] = IsysWalk{obj, node, group};
    }
    void walkClose(int32_t obj) {
        const int i = walkFind(obj);
        if (i >= 0)
            walkErase(i);
    }

    std::unordered_map<int32_t, int> groupKeyMap;
    int nextGroupIdx = 0;
    std::vector<int> freeGroupSlots;
    // A full table releases every slot whose group is empty and is not being walked.  An empty
    // group and a key never seen are the same zero header, so no caller can observe the reuse;
    // a key freed with its memory otherwise holds its slot for ever.
    void reclaimEmptyGroupSlots() {
        std::vector<bool> freed(ISYS_MAX_GROUPS, false);  // one slot can carry several keys
        for (auto it = groupKeyMap.begin(); it != groupKeyMap.end();) {
            const int g = it->second;
            bool walked = false;
            for (int w = 0; w < walkCount; ++w)
                walked = walked || walks[w].group == g;
            if (g != ISYS_MAX_GROUPS - 1 && groups[g].firstLink == 0 && groups[g].count == 0 && !walked) {
                if (!freed[g])
                    freeGroupSlots.push_back(g);
                freed[g] = true;
                it = groupKeyMap.erase(it);
            } else {
                ++it;
            }
        }
    }
    int resolveGroupIndex(int32_t key) {
        auto it = groupKeyMap.find(key);
        if (it != groupKeyMap.end())
            return it->second;
        if (nextGroupIdx >= ISYS_MAX_GROUPS && freeGroupSlots.empty())
            reclaimEmptyGroupSlots();
        if (!freeGroupSlots.empty()) {
            const int idx = freeGroupSlots.back();
            freeGroupSlots.pop_back();
            groups[idx] = {};
            groupKeyMap.emplace(key, idx);
            return idx;
        }
        if (nextGroupIdx >= ISYS_MAX_GROUPS) {
            // overflow: share last slot (cross-group pollution!) — warn once so the cap
            // bump is visible instead of silently corrupting group walks.
            static bool warned = false;
            if (!warned) {
                warned = true;
                std::fprintf(stderr,
                             "[isys] WARNING: group-slot overflow (>%d distinct group "
                             "keys) — later groups SHARE slot %d; raise ISYS_MAX_GROUPS\n",
                             ISYS_MAX_GROUPS, ISYS_MAX_GROUPS - 1);
            }
            return ISYS_MAX_GROUPS - 1;
        }
        int idx = nextGroupIdx++;
        groupKeyMap.emplace(key, idx);
        return idx;
    }

    void carryGroupHeaders(uint32_t dst, uint32_t src, uint32_t len) {
        std::vector<std::pair<int32_t, int>> carried;
        for (auto it = groupKeyMap.begin(); it != groupKeyMap.end();) {
            const uint32_t k = static_cast<uint32_t>(it->first);
            if (k - src < len)
                carried.emplace_back(static_cast<int32_t>(dst + (k - src)), it->second);
            if (k - dst < len)
                it = groupKeyMap.erase(it);
            else
                ++it;
        }
        for (const auto& c : carried)
            groupKeyMap[c.first] = c.second;
    }

    // isysInitObjSystem's body on this pool (see isys_backend.h).
    void init() {
        pendingDeleteHead = 0;                 // 4001b14c sw zero,-0x6E7C (bss+0x79184)
        requestDeleteHead = 0;                 // 4001b144 sw zero,-0x6E78 (bss+0x79188)
        std::memset(nodes, 0, sizeof(nodes));  // 4001b148 memset(pool, 0, 0x52080)
        std::memset(groups, 0, sizeof(groups));
        // 4001b164..94: a1 = 13998..0, node i +0x0E = i + 1; the last node keeps the memset's 0.
        for (int i = 0; i < ISYS_MAX_NODES - 1; i++) {
            nodes[i].nextLink = static_cast<uint16_t>(i + 1);
        }
        freeHead = 1;  // 4001b1b4: the free head is pool+24, node 1
        nextHandle = 1;
        walkCount = 0;
        lastNode = 0;
        groupKeyMap.clear();
        nextGroupIdx = 0;
        freeGroupSlots.clear();
        initialized = true;
    }

    // Allocate a node from free list
    uint16_t allocNode() {
        if (freeHead == 0) {  // pool exhausted
            static bool warned = false;
            if (!warned)
                std::fprintf(stderr, "[isys] WARNING: all %d group links are in use: new objects join no group\n",
                             ISYS_MAX_NODES - 1);
            warned = true;
            return 0;
        }
        uint16_t idx = static_cast<uint16_t>(freeHead);
        freeHead = nodes[idx].nextLink;
        nodes[idx] = {};  // clear
        nodes[idx].addSeq = ++nextAddSeq;
        return idx;
    }

    // Return node to free list
    void freeNode(uint16_t idx) {
        if (idx == 0 || idx >= ISYS_MAX_NODES)
            return;
        nodes[idx] = {};
        nodes[idx].nextLink = static_cast<uint16_t>(freeHead);
        freeHead = idx;
    }

    // rule 4(b): isysObjNodeUnlink's twin for this pool (that port addresses the PS2 pool at
    // 0x400622C0, which the host never fills).  Unlink from the node's group, then free.  The
    // object-side chain (node+0x12/+0x14) has no host form, so there is nothing to splice there.
    void unlinkFreeNode(uint16_t idx) {
        if (idx == 0 || idx >= ISYS_MAX_NODES)
            return;
        IsysLinkNode& n = nodes[idx];
        const uint16_t prev = static_cast<uint16_t>(n.prevLink);
        const uint16_t next = n.nextLink;
        const int g = n.groupSlot - 1;
        if (next != 0)
            nodes[next].prevLink = static_cast<int16_t>(prev);
        if (prev != 0)
            nodes[prev].nextLink = next;
        else if (g >= 0 && groups[g].firstLink == idx)
            groups[g].firstLink = next;
        if (g >= 0 && groups[g].count > 0)
            groups[g].count--;
        freeNode(idx);
    }
};

// --- Replaces KERNEL ISys functions ---

// MakeStrHashValue already ported in isys/str_hash.h (0x4001E1C8)

// (isysRelocateModuleObj ported above with real logic)

}  // namespace kernel

#include "isys/xff2_reloc.h"

#include <cstdint>
#include <cstring>

namespace kernel {

constexpr int SG2_NUM_CORES = 2;            // SPU2 has 2 cores
constexpr int SG2_CTRL_MAX_PROCS = 16;      // tick proc slots
constexpr int SG2_MASTER_VOL_MAX = 0x3FFF;  // 14-bit master volume

// ==========================================
// DSP Effect Types (matching PS2 SPU2 reverb modes)
// ==========================================
enum Sg2EffectType : int32_t {
    SG2_EFFECT_OFF = 0,
    SG2_EFFECT_ROOM = 1,
    SG2_EFFECT_STUDIO_A = 2,
    SG2_EFFECT_STUDIO_B = 3,
    SG2_EFFECT_STUDIO_C = 4,
    SG2_EFFECT_HALL = 5,
    SG2_EFFECT_SPACE = 6,
    SG2_EFFECT_ECHO = 7,
    SG2_EFFECT_DELAY = 8,
    SG2_EFFECT_PIPE = 9
};

// ==========================================
// DSP Core State (from Sg2Dsp* disassembly)
// ==========================================
struct Sg2DspCore {
    int32_t masterVolL = 0;      // +0x00
    int32_t masterVolR = 0;      // +0x04
    int32_t effectEndAdr = 0;    // +0x08: reverb work area end in SPU2 RAM
    int16_t effectDepthL = 0;    // +0x0C
    int16_t effectDepthR = 0;    // +0x0E
    int32_t effectDelay = 0;     // +0x10
    int32_t effectFeedBack = 0;  // +0x14
    Sg2EffectType effectType = SG2_EFFECT_OFF;
    bool effectSwitch = false;
};

// ==========================================
// Tick Proc Entry (from Sg2Ctrl* disassembly)
// ==========================================
using Sg2TickFunc = void (*)();

struct Sg2CtrlEntry {
    Sg2TickFunc func = nullptr;  // +0x00: function pointer
    int32_t param = 0;           // +0x04: parameter
};

// ==========================================
// System State
// ==========================================
struct Sg2HardwareState {
    // DSP cores (2)
    Sg2DspCore cores[SG2_NUM_CORES] = {};

    // Tick scheduler (16 slots)
    Sg2CtrlEntry tickProcs[SG2_CTRL_MAX_PROCS] = {};
    int32_t tickCounter = 0;  // 0x00099900
    int32_t tickMode = 0;     // 0x00099904

    // Chip state
    int32_t digitalOutputMode = 0;
    bool chipInitialized = false;
    bool dmaInitialized = false;
    bool dspInitialized = false;
    bool ctrlInitialized = false;
};

// ==========================================
// Sg2Chip — SPU2 chip init
// ==========================================

// ==========================================
// Sg2Dma — SPU2 DMA voice data transfer
// ==========================================

// ==========================================
// Sg2Dsp — SPU2 DSP / reverb / master volume
// ==========================================

// ==========================================
// Sg2Ctrl — Tick scheduler
// ==========================================

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstring>
#include <vector>

namespace kernel {

constexpr int SG2_MAX_VABS = 8;            // from Sg2VabInit loop count
constexpr int SND_MAX_VABS = 20;           // from sndVabInit loop count (19+1)
constexpr int SND_VAB_STRIDE = 28;         // 0x1C bytes per snd vab slot
constexpr int SG2_REMOTE_BUF_SIZE = 8192;  // 0x2000 from Sg2RemoteInit

// ==========================================
// Sg2 VAB Slot (low-level, from Sg2Vab* disassembly)
// ==========================================
struct Sg2VabSlot {
    bool active = false;
    const uint8_t* hdData = nullptr;  // VAB header data (programs, splits, ADSR)
    const uint8_t* bdData = nullptr;  // VAB body data (ADPCM samples)
    int32_t hdSize = 0;
    int32_t bdSize = 0;
    int32_t spuAddr = 0;  // SPU2 RAM address where BD is loaded
    int32_t numPrograms = 0;
    int32_t numTones = 0;
};

struct SndVabSlot {
    int32_t flags = 0;          // +0x00: bit 0 = in use
    int32_t sg2VabId = -1;      // +0x04: low-level vab index, or -1
    int32_t hdSize = 0;         // +0x08
    int32_t hdData = 0;         // +0x0C: 32-bit address of the .HD blob
    int32_t bdCallback = 0;     // +0x10: 32-bit address of the .BD blob
    int32_t bdSize = 0;         // +0x14: BD byte count (sheetSeBDRegionLoad 0x40121068)
    int32_t bdRegionEntry = 0;  // +0x18: 32-bit address of the reserved regionTable entry
};

// ==========================================
// Remote command buffer (EE→IOP RPC)
// ==========================================
struct Sg2RemoteState {
    uint8_t cmdBuffer[SG2_REMOTE_BUF_SIZE] = {};
    int32_t writeIndex = 0;
    bool initialized = false;
};

struct Sg2VabSystem {
    Sg2VabSlot sg2Vabs[SG2_MAX_VABS] = {};
    bool initialized = false;
};

// ==========================================
// Sg2Vab — low-level VAB management
// ==========================================

// ==========================================
// sndVab — high-level VAB management
// ==========================================

// ==========================================
// vab_* — VAB data accessors
// ==========================================

// ==========================================
// Sg2Remote — EE↔IOP command buffer
// ==========================================

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstring>
#include <cmath>

namespace kernel {

constexpr int SG2_MAX_VOICES = 48;  // 24 per SPU2 core × 2
constexpr int SG2_VOICES_PER_CORE = 24;
constexpr int SG2_SLOT_SIZE = 224;      // 0xE0 bytes per slot
constexpr int SG2_SAMPLE_RATE = 48000;  // SPU2 native sample rate

// ADSR envelope phases (matching PS2 SPU2)
enum Sg2EnvPhase : int32_t {
    SG2_ENV_OFF = -1,
    SG2_ENV_ATTACK = 0,
    SG2_ENV_DECAY = 1,
    SG2_ENV_SUSTAIN = 2,
    SG2_ENV_RELEASE = 3
};

// Voice state
enum Sg2SlotState : int32_t { SG2_SLOT_FREE = 0, SG2_SLOT_ACTIVE = 1, SG2_SLOT_RELEASING = 2 };

// Dirty flag bits (from Sg2SlotSetVol/Pan: ori 0x1000/0x2000)
namespace Sg2Dirty {
constexpr uint32_t PITCH = 0x0001;
constexpr uint32_t ADSR = 0x0002;
constexpr uint32_t SSA = 0x0004;
constexpr uint32_t LOOP = 0x0008;
constexpr uint32_t VOL = 0x1000;
constexpr uint32_t PAN = 0x2000;
constexpr uint32_t REVERB = 0x4000;
constexpr uint32_t OUTPUT = 0x8000;
}

struct Sg2Voice {
    // Flags and dirty bits (+0x00)
    uint32_t flags = 0;

    // Pitch (+0x04..+0x20)
    int32_t pitchParam1 = 0;    // base note pitch
    int32_t pitchParam2 = 0;    // fine tune
    int32_t pitchParam3 = 0;    // pitch bend
    int32_t bendRange = 2;      // semitones
    int32_t bendValue = 0;      // current bend (-8192..8191)
    int32_t directPitch = 0;    // override pitch (0 = use note)
    int32_t computedPitch = 0;  // final SPU2 pitch register value

    // Volume (+0x48..+0x5C)
    int32_t volume = 0;   // base volume (0-127)
    int32_t volumeL = 0;  // computed left
    int32_t volumeR = 0;  // computed right
    int32_t pan = 64;     // 0=left, 64=center, 127=right
    int32_t basePan = 64;
    int32_t masterPan = 64;
    int32_t baseVol = 127;
    int32_t masterVol = 127;
    int32_t seMasterVol = 127;

    // ADSR envelope (+0x60..+0x62)
    uint16_t adsrLo = 0;  // PS2 SPU2 ADSR1 register (attack mode, attack rate, decay rate)
    uint16_t adsrHi = 0;  // PS2 SPU2 ADSR2 register (sustain mode, sustain rate, release mode, release rate)

    // Sample address (+0x64..+0x6C)
    int32_t ssa = 0;       // sample start address (in SPU2 RAM, 8-byte units)
    int32_t loopAddr = 0;  // loop point address
    int32_t endAddr = 0;   // end address

    // Identity (+0x70..+0x88)
    int32_t group = 0;
    int32_t vabId = -1;
    int32_t channel = -1;
    int32_t note = -1;
    int32_t velocity = 0;
    int32_t priority = 0;
    int32_t slotClass = 0;

    // State (+0x8C)
    Sg2SlotState state = SG2_SLOT_FREE;

    // Envelope state (+0xC0..+0xCC)
    Sg2EnvPhase envPhase = SG2_ENV_OFF;
    int32_t envLevel = 0;  // 0..0x7FFF (matches SPU2 15-bit envelope)
    int32_t envTarget = 0;
    int32_t envRate = 0;

    // LFO
    int32_t lfoPitchDepth = 0;
    int32_t lfoPitchSpeed = 0;
    int32_t lfoVolDepth = 0;
    int32_t lfoVolSpeed = 0;
    int32_t lfoPitchCounter = 0;
    int32_t lfoVolCounter = 0;

    // Portamento
    int32_t portamentoRate = 0;
    int32_t portamentoTarget = 0;

    // Time-based parameter automation
    int32_t timeVolTarget = 0;
    int32_t timeVolRate = 0;
    int32_t timePanTarget = 0;
    int32_t timePanRate = 0;
    int32_t timePitchTarget = 0;
    int32_t timePitchRate = 0;

    // Output mode
    int32_t outputMode = 0;  // 0=normal, 1=reverb, etc.
    bool reverb = false;
    bool noise = false;
    bool muted = false;
    bool paused = false;
    bool loopEnabled = false;
    bool damper = false;  // sustain pedal

    // Audio playback state (for software mixing)
    double samplePos = 0.0;  // fractional sample position
    float outputL = 0.0f;    // last output sample left
    float outputR = 0.0f;    // last output sample right
};

struct Sg2VoiceSystem {
    Sg2Voice voices[SG2_MAX_VOICES] = {};

    // Key on/off bit registers (matching 0x000A2130/2138)
    uint32_t keyOnBits[2] = {};  // [0]=voices 0-23, [1]=voices 24-47
    uint32_t keyOffBits[2] = {};
    uint32_t noiseBits[2] = {};
    uint32_t reverbBits[2] = {};
    uint32_t muteBits[2] = {};

    // Master controls
    int32_t masterVolume = 0x3FFF;  // 0-0x3FFF (SPU2 master vol)
    int32_t masterVolumeMax = 0x3FFF;

    bool initialized = false;

    void init() {
        for (auto& v : voices)
            v = Sg2Voice{};
        std::memset(keyOnBits, 0, sizeof(keyOnBits));
        std::memset(keyOffBits, 0, sizeof(keyOffBits));
        std::memset(noiseBits, 0, sizeof(noiseBits));
        std::memset(reverbBits, 0, sizeof(reverbBits));
        std::memset(muteBits, 0, sizeof(muteBits));
        masterVolume = 0x3FFF;
        initialized = true;
    }
};

// ==========================================
// Exact ports of Sg2Slot functions
// ==========================================

// ==========================================
// Voice search functions
// ==========================================

// ==========================================
// Remaining Sg2Slot search/tick functions
// ==========================================

// ==========================================
// Remaining high-level sound functions
// ==========================================

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstring>

namespace kernel {

// ==========================================
// Sg2Sep — Sequence Player
// ==========================================
constexpr int SG2_SEP_MAX = 16;

enum Sg2SeqStatus : int32_t { SG2_SEQ_STOP = 0, SG2_SEQ_PLAY = 1, SG2_SEQ_PAUSE = 2 };

struct Sg2SepSlot {
    Sg2SeqStatus status = SG2_SEQ_STOP;
    int32_t vabId = -1;
    int32_t seqId = -1;
    int32_t core = 0;
    int32_t masterVol = 127;
    const uint8_t* seqData = nullptr;
    int32_t seqPos = 0;
    int32_t tickCounter = 0;
    int32_t tempo = 120;
    bool sndOn = false;
};

struct Sg2SepSystem {
    Sg2SepSlot slots[SG2_SEP_MAX] = {};
    bool initialized = false;
};

// ==========================================
// Sg2Smfp — Standard MIDI File Player
// ==========================================
constexpr int SG2_SMFP_MAX = 8;

struct Sg2SmfpSlot {
    Sg2SeqStatus status = SG2_SEQ_STOP;
    int32_t vabId = -1;
    int32_t core = 0;
    const uint8_t* midiData = nullptr;
    int32_t dataSize = 0;
    int32_t playPos = 0;
    int32_t tickCounter = 0;
    int32_t tempo = 500000;  // microseconds per beat (120 BPM default)
    int32_t signal = 0;
    bool sndOn = false;
};

struct Sg2SmfpSystem {
    Sg2SmfpSlot slots[SG2_SMFP_MAX] = {};
    bool initialized = false;
};

// ==========================================
// Sg2Mod — MIDI Output / Modulation Controller
// ==========================================
constexpr int SG2_MOD_MAX = 8;

struct Sg2ModSlot {
    bool active = false;
    int32_t vabId = -1;
    int32_t outputMode = 0;  // 0=BGM, 1=SE
    int32_t core = 0;
};

struct Sg2ModSystem {
    Sg2ModSlot slots[SG2_MOD_MAX] = {};
    bool initialized = false;
};

// ==========================================
// Remaining high-level sound functions
// ==========================================

}  // namespace kernel

// === end transitional wrapper ===

#include <cstdint>
#include <cstring>

namespace kernel {

// ==========================================
// Sg2StPcm — Basic Streaming PCM
// ==========================================

struct Sg2StPcmSystem {
    bool initialized = false;
    int32_t volume = 127;
    bool effectEnabled = false;
};

}  // namespace kernel

// === end transitional wrapper ===

// ---- types from sound/ios_sound.h ----
namespace kernel {

#include <cstdint>

// ===================================================================
// Internal Volume Helpers
// ===================================================================

// ===================================================================
// Global Mute/Pause Controls
// ===================================================================

// ===================================================================
// Tick Processing
// ===================================================================

// ===================================================================
// Internal Sound System Functions (from disassembly)
// ===================================================================

// TU restructure: bodies split into 3 files (included in original order).
}  // namespace kernel

#include <cstdint>

namespace kernel {}  // namespace kernel

#include <cstdint>
#include <new>
#include "memory/ps2_memory.h"  // ps2mem::mallocAlign — 32-bit-addressable arena

namespace kernel {}  // namespace kernel

#include <cstdint>

namespace kernel {}  // namespace kernel

// ---- struct SubMsgFifo ----
namespace kernel {
struct SubMsgFifo {
    std::unordered_map<uint32_t, std::deque<std::vector<uint8_t>>> queues;
};
}  // namespace kernel

// ================= CROSS-HOME FORWARD DECLARATIONS =================
namespace kernel {
// Partition handle type lives in ::ios; the kernel API uses it
// unqualified within `namespace kernel`, so bring it into scope here.
using ::ios::Partition;

inline void iosMakeLightColorMatrix(float* out, const float* color0, const float* color1, const float* color2,
                                    const float* color3);
inline void iosFTOI0Vector(int32_t* out, const float* in);
inline float iosCalcFColorToBrightness(const float* color);

inline void iosIopRead(int32_t /*lsn*/, int32_t /*sectorCount*/, int32_t /*iopAddr*/);
inline void iosInitDebPc();
inline void iosStopPc();
inline void iosDebPcVsyncCounterCheck();
inline int32_t iosGetCnt0Pc();
inline int32_t iosGetCnt1Pc();
inline void InitDebPc();
inline int32_t iosWaitIdleThread();
inline void iosCreateIdleThread();
inline std::int64_t iosGetClockSecond(const std::int64_t* clockRecord);
inline void iosInit();
inline void iosAddIntcHandler(int32_t intc, std::uint32_t handler);
inline int32_t iosCreateSema(int32_t initCount, int32_t maxCount);
inline void iosDeleteSema(int32_t semaId);
inline void iosInitIntrSystem();
inline int64_t iosGetTCount();
inline float iosGetSecondFromTCount(int64_t tcount);  // 0x40000BB8 -- returns SECONDS as a float
inline void iosResetCpuRapCounter(int32_t mode);
inline float iosGetCpuRapCountPar1Int();  // KERNEL 0x40000CC0 -- returns in f0, NOT v0
inline void iosWaitMalloc();
inline void iosSignalMalloc();
inline int32_t iosFollowAllLink(uint32_t partition);                  // KERNEL 0x40003D78 -- returns the block count
inline void iosDebugPartitionDump(uint32_t partition, int32_t flag);  // KERNEL 0x40003DD0 -- TWO args
inline void iosDebugPartitionFileDump(uint32_t partition, int32_t flag, int32_t fd);  // KERNEL 0x40003E30 -- THREE args
inline int32_t iosSendMsg(int32_t queue, const void* msg, int32_t flag);
inline int32_t iosRecvMsg(int32_t queue, void* msg, int32_t flag);
inline void iosInitMessageSystem();
inline void iosCreateMsgQueue(int32_t queue, int32_t buffer, int32_t capacity);  // KERNEL 0x40004AD0
inline void InitNet();
inline void iosSPrintf(char* dst, const char* fmt, ...);
inline void iosUsbSerialPrintf(const char* /*fmt*/, ...);
inline void iosCreatePrintMgr();
inline int32_t* iosGetPrintfMode();
inline int32_t iosCreateThread(std::uint32_t entry, std::uint32_t stack, int32_t stackSize, int32_t priority);
inline void iosInitThreadSystem();
inline int32_t iosGetThread();
inline int32_t iosCreateThreadS(std::uint32_t entry, int32_t partition, int32_t stackSize, int32_t priority);
inline void iosStartThread(int32_t record, int32_t arg);
inline int32_t iosSleepThread();
inline void iosWakeupThread(int32_t record);
inline int32_t iosiWakeupThread(int32_t record);
inline void iosChangeThreadPriority(int32_t record, int32_t priority);
inline int32_t iosGetThreadPriority(int32_t thread);
inline void iosDeleteThread(int32_t record);
inline void iosCallBackThreadMgr(std::uint32_t fn, int32_t arg);
inline void ioskernel();
inline void iosJumpRecoverPoint(const char* fmt, ...);
inline void iosResetKernel();
inline void initDldSys();
inline void isysCreateExceptionThread();
inline void iosClearTransCurrentMatrix();
inline void iosReleaseDC(int32_t dcId);  // KERNEL 0x40012010
inline void iosResetDC(int32_t dc);
inline void _iosPushDC(int32_t dc,
                       int32_t chainSub);  // 0x400124B0 -- TWO args (a0, a1 both read at 0x400124BC/0x400124C4)
inline float iosUsedPacketBufferSize();
inline void iosCreateIVArbitrationSema();
inline void initDLChainContext(uint32_t dlPacketQwords, uint32_t dlLayerMax);
inline void InitDL(int32_t dlPacketQwords, int32_t dlLayerMax);  // 0x40013388, both read by 0x400129c0
inline void iosSyncPath();
inline void iosResetGraph();
inline void iosResetPath();
inline void iosSyncV();
inline std::int32_t iosCheckDrawFinish();  // 0x40015870: 1 = pipeline idle, 0 = busy
inline void iosWaitDMA();
inline void iosWaitVU1();
inline void iosSyncGP();
inline void bootGPThread(int32_t gpThreadArg);  // 0x40015B30; a0 read at 0x40015b3c
inline std::int32_t iosChkGpDlTransExec();      // KERNEL 0x40015C50: 1 while VIF1/GIF DMA is busy
inline void iosGPFrameInit();
inline void iosWaitGPFinish();
inline void iStart();
inline void iFinish();
inline void bootSchedulerThread();
inline void iosAddISchedulerTaskList(void* /*func*/, int32_t /*priority*/);
inline int32_t iosGetISchedulerExecCnt();
inline void ischedStop();
inline void ischedRestart();
inline void iosSetISchedulerSubthreadTask(void* /*func*/);
inline void iosSetIVSyncMode(int32_t mode);
inline void _isysCreateSubMsgQueue(void* queue, void* buf, std::uint32_t msgSize, std::uint32_t msgCount);
inline int32_t _isysRecvSubMsg(void* queue, void* buf, int32_t size);
inline int32_t _isysSendSubMsg(void* queue, const void* msg, int32_t size);
inline void InitSubThread();
inline void iosCdStStart(int32_t sector);
inline void iosCdStStop();
inline int32_t iosCdStRead(void* buffer, int32_t bytes);  // BYTES (KERNEL 0x40000498)
inline void iosCdStSkip(int32_t bytes);                   // BYTES (KERNEL 0x400005A8)
inline void iosCdStSectorAlignSkip();
inline void iosCdSetErrorCallback(void* callback1, void* callback2);
inline void iosCdSetMode(int /*mode*/);
inline void iosCdStInit(const char* filename);  // FILENAME (KERNEL 0x40000668)
inline void iosCdInit();
inline void iosLoaderResetEntry();
inline int32_t iosLoaderGetFileSizeName(const char* filename);
inline int32_t iosFileRead(const char* filename, void* buffer, int32_t /*flags*/);
inline int32_t iosLoaderFOpen(const char* filename);
inline void iosLoaderFClose(int32_t handle);
inline int32_t iosLoaderFRead(int32_t handle, void* buffer, int32_t size);
inline int32_t iosLoaderGetFileSize(int32_t fd);  // KERNEL 0x4000ACD0: fd key, not an index
inline void iosDI();
inline void iosEI();
inline int32_t iosEE2IopRequest(int32_t eeSrc, int32_t iopDst, int32_t size);  // 0x40000F40
inline int32_t iosEE2IopEndChk();
inline void iosCreateIopMgr();
inline void addMemoryDebugCallback(void (*callback)(void*));
inline int32_t& getMemorySafetyLockFlag();
inline int32_t iosNetRecvMsg(int32_t /*sock*/, void* /*buf*/, int32_t /*size*/);
inline int32_t iosNetRecv(int32_t /*sock*/, void* /*buf*/, int32_t /*size*/);
inline int32_t iosNetSend(int32_t /*sock*/, const void* /*data*/, int32_t /*size*/);
inline int32_t iosNetRecvMsgWithStateCallback(int32_t /*s*/, void* /*b*/, int32_t /*sz*/, void* /*cb*/);
inline void iosNetClose(int32_t /*sock*/);
inline int32_t iosNetOpen(const char* name);  // KERNEL 0x400055C0
inline void iosPadTickProc();
inline void iosPadGetXZInputL(float* out, const void* /*padData*/);
inline void iosPadGetXZInputLwithThreshold(float* out, const void* padData, float thresh);
inline void iosPadGetXZInputLwithThresholdIndepAxis(float* out, const void* padData, float thresh);
inline void iosPadGetXZInputR(float* out, const void* /*padData*/);
inline void iosPadEntryTickFunc(void* /*func*/);
inline void iosPadRead(int32_t padId, void* buf);
inline int32_t iosPadChkConnect(int32_t /*padId*/);
inline void iosPadInit();
inline void iosSrpWaitDMA();
// (a0,a1,a2) = (MADR main-memory address, QWC quadword count, SADR scratchpad address) — the
// three DMAC ch9 stores at KERNEL 0x40006270/78/7c. The old (dst,src,size) mis-named all three.
inline void iosMemToSprDmaAdrCopy(const void* madr, uint32_t qwc, uint32_t sadr);
// Same (MADR, QWC, SADR) roles as the ch9 twin — DMAC ch8 stores at KERNEL 0x400062d8/dc/e0.
inline void iosSprToMemDmaAdrCopy(void* madr, uint32_t qwc, uint32_t sadr);
inline void endSCEDemo();
inline float iosCubicBezier(const float* control, float t);
inline void iosCubicInterVectorXYZ(float* out, const float* a, const float* b, const float* weights, float t);
inline float iosFourthBezier(const float* control, float t);
inline void iosCubicBezierVectorXYZ(float* out, const float* src, float t);
inline int32_t CompareString16(const void* a, const void* b);
inline void iosInitCurrentMatrix();
// ONE argument (a0 = the caller's 1008-byte work buffer), not zero — the two retail MANAGER
// call sites both pass `sp` (0x40276d54, 0x402c0fa4). Body: math/ios_vu0_registers.h.
inline void iosPushVu0RegistersToWork(void* work);
// Likewise ONE argument (a0 = the same work buffer its push was given), not zero — the two retail
// MANAGER call sites both pass `sp` (0x40276d68, 0x402c1090). Body: math/ios_vu0_registers.h.
inline void iosPopVu0RegistersFromWork(void* work);
inline void iosPushVu0Registers();
inline void iosPopVu0Registers();
inline void iosInitPushPosVuSema();
inline float iosFloatModulo(float a, float b);
inline void iosMakeNormalLightMatrix(float* out, const float* dir0, const float* dir1, const float* dir2,
                                     const float* dir3);
inline void iosAddMvec(int32_t* out, const int32_t* a, const int32_t* b);
inline void iosClampSW_AddMvec(int32_t* out, const int32_t* a, const int32_t* b);
inline void iosClampUW_AddMvec(uint32_t* out, const uint32_t* a, const uint32_t* b);
inline void iosSubMvec(int32_t* out, const int32_t* a, const int32_t* b);
inline int32_t iosCalcIcolorToBrightness(uint32_t col);
inline uint32_t iosIColScale(uint32_t col, float scale);
inline uint32_t iosIColAddVec(uint32_t a, uint32_t b);
inline void iosSwClip255Mvec(int32_t* out, const int32_t* val);
inline uint32_t iosIColAddVecXYZ(uint32_t col, uint8_t dr, uint8_t dg, uint8_t db);
inline uint32_t iosUcharColClampAdd(uint32_t a, uint32_t b);
inline void iosSWToMmColMvec(uint32_t* out, const int32_t* in);
inline void iosMmColToSWMvec(int32_t* out, uint32_t col);
inline void iosITOF15ToMmColMvec(uint32_t* out, const int32_t* in);
inline void iosMmColToITOF15Mvec(int32_t* out, uint32_t col);
inline void iosFvecToMmColMvec(uint32_t* out, const float* in);
inline void iosSwClipMvec(int32_t* out, const int32_t* val, const int32_t* minv, const int32_t* maxv);
inline uint32_t iosFvecToICol(const float* fvec);
inline void iosIColToMvecSl(int32_t* out, uint32_t col);
inline float iosFastPowf(float base, float exp);
inline void resetArcFuncCall();
inline void iosFTOI15Vector(int32_t* out, const float* in);
inline void iosFTOI12Vector(int32_t* out, const float* in);
inline void iosFTOI4Vector(int32_t* out, const float* in);
inline void iosITOF15Vector(float* out, const int32_t* in);
inline void iosITOF12Vector(float* out, const int32_t* in);
inline void iosITOF4Vector(float* out, const int32_t* in);
inline void iosITOF0Vector(float* out, const int32_t* in);
inline void iosITOF15VectorXYZ(float* out, const int32_t* in);
inline void iosDumpDMAStatus();
inline void iosDumpVIF1Status();
inline void iosDumpGIFStatus();
inline int32_t& getScreenOffsetX();
inline int32_t& getScreenOffsetY();
inline int32_t& getAntiAlias();
inline std::uint64_t* crtcDispRecord(int32_t i);
inline int32_t& crtcFieldSelect();
inline void iosDmaSendPath1(void* /*data*/, int32_t /*size*/);
inline void iosDmaSendPath2(void* /*data*/, int32_t /*size*/);
inline void iosDmaSendPath3(void* /*data*/, int32_t /*size*/);
inline void iosDmaSendSChainPath1(void* /*tag*/);
inline void iosDmaSendSChainPath2(void* /*tag*/);
inline void iosDmaSendSChainPath3(void* /*tag*/);
inline int64_t& getIntrGpCount();
inline void spriteNoTexFast(int32_t /*x*/, int32_t /*y*/, int32_t /*w*/, int32_t /*h*/, int32_t /*z*/,
                            const int32_t* /*rgba*/, int32_t /*prim*/);
inline void spriteTexFast(int32_t /*x*/, int32_t /*y*/, int32_t /*w*/, int32_t /*h*/, int32_t /*z*/,
                          const int32_t* /*uv*/, const int32_t* /*rgba*/, int32_t /*prim*/);
inline int32_t& getSpriteDrawFirst();
inline int32_t getVIntrCnt();
inline void setVIntrBaseTime(std::uint32_t* rec);
inline float getVIntrDiffTime(const std::uint32_t* rec);
inline float addVIntrTime(std::uint32_t* rec, float seconds);
inline std::uint64_t GetGarbageTime();
inline void iosConvertStringSJIStoEUC(char* dst, const char* src);
inline void iosConvertStringEUCtoSJIS(char* dst, const char* src);
inline int32_t iosConvertStringEUCtoID(uint16_t eucCode);
inline std::int32_t iosEntryLocaleFontNoLoad(std::int32_t texHandle, const void* desc);  // 0x4001BA48
inline void iosMallocGarbageTickProc(std::int32_t (*continueFn)(std::int32_t), std::int32_t continueArg);
void* iosMallocAlign(Partition partition, size_t size, size_t alignment);
inline void* iosMallocAlignNoCheck(Partition partition, size_t size, size_t alignment);
inline void* iosMallocInGarbagePtn(size_t size, size_t alignment);
inline void iosMallocSetExecGarbageCallback(uint32_t block, uint32_t callbackAddr, uint32_t param);
inline void* iosReallocAlign(Partition /*partition*/, void* ptr, size_t newSize, size_t alignment);
inline void iosFree(void* ptr);
inline void iosFreeParts(Partition /*partition*/, void* ptr, std::int32_t /*extra*/);
inline Partition iosCreatePartition(Partition /*parent*/, size_t size);
inline Partition iosCreatePartitionWithPc(Partition /*parent*/, size_t size, uint32_t /*pc*/);
inline void iosInitMallocSystem(uint32_t infoAreaLow, uint32_t infoAreaHigh, uint32_t allocSize);
// ONE argument, a block pointer -- KERNEL 0x40003D40 is `lw v1,-4(a0)` + three lbu's out of that
// block's descriptor, not a zero-arg "current partition" accessor.
inline Partition iosGetMallocPtn(void* /*block*/);
inline size_t iosGetMallocRootPtnRemainSize();
inline int32_t iosMcInit();
inline int32_t iosMcGetInfo(int32_t /*device*/, int32_t /*verbose*/, int32_t* outInfo);
inline int32_t iosMcChDir(int32_t /*port*/, int32_t /*slot*/, const char* dir);
inline int32_t iosMcMkDir(int32_t /*port*/, int32_t /*slot*/, const char* /*dir*/);
inline int32_t iosMcDeleteFile(int32_t /*port*/, int32_t /*slot*/, const char* name);
inline int32_t iosMcFormat(int32_t /*device*/, int32_t verbose);
inline int32_t iosMcUnformat(int32_t /*port*/, int32_t /*slot*/);
inline uint32_t loadtest(const char* /*name*/, int32_t /*partition*/);
inline void DldExceptionByOriginAdr(intptr_t /*addr*/);
inline int32_t isysSearchCalledModuleFuncNameByAddr(char* /*moduleNameOut*/, char* /*funcNameOut*/,
                                                    uintptr_t /*addr*/);  // 0x4000B268
inline void isysDeleteObjManager();
inline void iosUnitCurrentMatrix();
inline void iosPushCurrentMatrix();
inline void iosPopCurrentMatrix();
inline void iosTransCurrentMatrix(const Mat4& mat);
inline void iosSetTransCurrentMatrix(const Mat4& mat);
inline void iosRotCurrentMatrixX(float angle);
inline void iosRotCurrentMatrixY(float angle);
inline void iosRotCurrentMatrixZ(float angle);
inline void iosScaleCurrentMatrix(float sx, float sy, float sz);
inline void iosGetCurrentMatrix(Mat4& out);
inline void iosGetCurrentMatrixTrans(Mat4& out);
inline void iosSetCurrentMatrix(const Mat4& mat);
inline void iosMulCurrentMatrixL(const Mat4& input);
inline void iosApplyCurrentMatrix(float* out, const float* v);
inline void iosApplyRotCurrentMatrix(float* out, const float* v);
inline void iosRotTransPersCurrentMatrix(float* out, const float* v);
inline void iosTransposeCurrentMatrix();
inline void iosTransposeRotationCurrentMatrix();
inline void iosCopyMatrix(Mat4& dst, const Mat4& src);
inline void iosApplyRotMatrix(Mat4& out, const Mat4& mat, const Mat4& vec);
inline void iosUnitMatrix(Mat4& mat);
inline void iosUnitRotation(Mat4& mat);
inline void iosTransposeMatrix(Mat4& out, const Mat4& in);
// matrixGaussianSolver: the unnamed KERNEL file-static Gauss-Jordan inverse that
// iosInverseMatrixPerfect tail-calls (`j 0x4000B568` at 0x4000CA94).
inline void matrixGaussianSolver(int n, float* dst, const float* src);
// 0x4000CA78: argument shuffle onto matrixGaussianSolver(4, out, in), a TAIL CALL -- and the callee
// never writes v0, so there is NO return value.  The old `bool` came from a substituted
// cofactor body, not from the binary.
inline void iosInverseMatrixPerfect(Mat4& out, const Mat4& in);
inline void iosScaleMatrixV(Mat4& out, const Mat4& in, const float* scale);  // 0x4000CAA0: rows 0/1/2 *= scale.x/y/z
inline void iosSetCameraMatrix(float* out, const float* eye, const float* fwd, const float* up);
inline void iosScaleNormalLightMatrix(Mat4& out, const Mat4& in, const float* scale);
inline void iosTransMatrix(Mat4& out, const Mat4& in, const float* vec);
// iosTransMatrixF (0x4000CDF8): out = in, then out row 3 = in * (x, y, z, 1.0f).  FIVE args --
// a0=out, a1=in, f12=x, f13=y, f14=z.  The old (Mat4&, const Mat4&, const float*) form was
// iosScaleMatrixV's shape anchored on the stale sotc_prev_01 address 0x4001EE70.
inline void iosTransMatrixF(Mat4& out, const Mat4& in, float x, float y, float z);
inline void iosScaleMatrix(float* out, float sx, float sy, float sz);
inline void iosMulRotMatrixXInt16(Mat4& out, const Mat4& in, int16_t angle);
inline void iosRotMatrixX(Mat4& out, float angle);
inline void iosRotMatrixY(Mat4& out, float angle);
inline void iosRotMatrixZ(Mat4& out, float angle);
inline void iosDumpMatrix(const char* label1, const char* label2, const char* /*format*/, const float* mat);
inline void iosGetScaleMatrixV(float* out, const float* scale);
inline void iosGetYDirXYZFromMatrix(float* out, const Mat4& mat);
inline void iosGetXDirXYZFromMatrix(float* out, const Mat4& mat);
inline void iosRotTransCurrentMatrix(float rx, float ry, float rz, float tx, float ty, float tz);
inline void iosMvecZero(float* out);
inline void iosMvecAllOnes(float* out);
inline void iosMvecAllOne(float* out);
inline void iosMmColToFvecMvec(float* out, const uint8_t* color);
inline void iosDumpFVector();
inline void iosDumpIVector();
inline void transformVec4ByCurrentMatrix(float* out, const float* in);
inline void iosGetRotXVector(float* out, const float* in, float angle);
inline void iosGetRotYVector(float* out, const float* in, float angle);
inline float iosFmodf(float a, float b);
inline float iosPowf(float base, float exp);
// (out, rad), NOT (rad, out): one `sqc2 vf18,0(a0)` writes the quadword { cos, sin, 0, 0 }.
// The parameter ORDER is UNRECOVERABLE -- see the note at kernel/math/ios_math.h.
inline void iosGetSinCosf(float* out, float rad);
inline float iosGetSinf(float rad);
inline float iosGetCosf(float rad);
inline float iosGetTanf(float rad);
// Q31 angle unit (0x80000000 = -pi), NOT int16: KERNEL 0x40011190/0x400111D0/0x40011210/
// 0x40011250 all read the GPR as a signed 32-bit int and scale it by 0x2FFFFFF5 * 0x40490FDA.
inline void iosGetSinCos(float* out, int32_t angle);
inline float iosGetSin(int32_t angle);
inline float iosGetCos(int32_t angle);
inline float iosGetTan(int32_t angle);
inline float iosGetACosf(float val);
inline float iosGetACos(int32_t val);
inline float iosGetACosfExact(float val);
inline float iosGetASinfExact(float val);
inline float iosGetATanfExact(float val);
inline float iosGetASin(float);
inline float iosGetATan2(float, float);  // KERNEL 0x400114F8 is a 3-instruction stub: 0.0f
inline void iosGetStabXZVector(float* out, const float* in);
inline void iosGetRandomVector(float* out);
inline void iosGetDRandomVector(float* out);
inline void iosGetRandomVector0(float* out);
inline void iosAbsVector(float* out, const float* in);
inline void iosGetReflectVector(float* out, const float* v, const float* n);
inline void iosGetArbitraryUpVectorElement(float* out, const float* in);
inline void iosGetStabXYVector(float* out, const float* in);
inline void iosGetStabYZVector(float* out, const float* in);
inline void iosGetLengthPointToLine(float* out, const float* a, const float* b, const float* p);
inline void iosGetInverseVectorXYZ(float* out, const float* in);
inline void iosGetExceptAxisVector(float* out, const float* in, const float* axisVec);
inline void iosScaleColorTo255(float* out, const float* in);
inline void iosScaleColorToONE(float* out, const float* in);
inline void GetMirrorQuaternion(float* out, const float* q, int32_t plane);
inline void RotQuaternionZExact(float* out, const float* q, float rad);
inline void GetDifferencialQuaternionWithNoRegularize(
    float* out, const float* a, const float* b,
    const float* fallbackAxis);  // 0x4000FEC8 faithful (shortest-arc, a3=antiparallel fallback axis)
inline void GetQuaternionFromMatrix(float* q, const float* m);
inline void matrixToQuaternionShoemake(float* out, const float* m);
inline void CopyMultiQuaternion(float* dst, const float* src, int32_t count);  // 0x40010018 (real)
inline void SetQuaternionByCosineAxisRotateVWithNoRegularize(float* q, const float* axis, float cosAngle);
inline void SetQuaternionByAxisRotateVWithNoRegularizeRadian(float* q, const float* axis, float rad);
inline void GetYRotQuaternionFromDir(float* q, const float* dir);
inline void GetEulerYXZFromQuaternionZHalfPI(float* euler, const float* q);
inline int GetLimitationQuaternion(float* out, const float* q, float maxAngle);  // 0 = copied through, 1 = clamped
inline void GetZDirFromQuaternion(float* dir, const float* q);
inline void GetQuaternionByDegEulerYXZ(float* q, float xDeg, float yDeg, float zDeg);
inline float GetQuaternionAxisRotInfo(float* axis, const float* q);
inline void SetQuaternionByCosineAxisRotateV(float* q, const float* axis, float cosAngle);
inline int32_t iosCreateDC(int32_t partition, int32_t count);
inline void iosSetDCParam(int32_t dc, int32_t frameWord, int32_t zbufWord, int32_t width, int32_t height);
inline void iosSetDCClearParam(int32_t dc, int32_t clearEnable, int32_t r, int32_t g, int32_t b, int32_t a);
inline void iosSetDCViewPort(int32_t dc, int32_t x, int32_t y, int32_t w, int32_t h);
inline void iosSetDCViewPortCenter(int32_t dc, int32_t x, int32_t y, int32_t w, int32_t h, int32_t ofsx, int32_t ofsy);
inline void iosBuildScreenDCs();
inline void iosSetRootContext();
inline void iosSetDC(int32_t dcId);
inline void iosPushDC(int32_t dcId);
inline void iosPopDC();
inline int32_t iosGetRootDC();
inline void iosSetRootDC();
inline int32_t iosGetCurrentDC();
// 0x40012328 is the same seven-instruction shape as iosSetRootDC above, one cell over: it loads
// a0 FROM the current-DC cell 0x40033130 (overwriting any incoming a0) and tail-calls
// iosDlChainTailCurrent. ZERO arguments, and it sets nothing -- see render/dc_backend.h.
inline void iosSetCurrentDC();
// 0x40012410 OVERWRITES a0 (`lui a0,0x0002 / addiu a0,a0,-5432`) before reading it and touches
// no other argument register, then tail-calls isysInitGroup with the DC group head 0x40055708.
// ZERO arguments -- see render/dc_backend.h for the seven-instruction trace.
inline void iosInitDC();
// 0x40012430 is three instructions and reads NO argument register: `lui v0,0x0002 / jr ra /
// addiu v0,v0,-5432`, i.e. it returns the constant sect-11 address 0x40055708 (the DC objects'
// isys group head). ZERO arguments -- see render/dc_backend.h for the relocation trace.
inline int32_t iosGetDCGroup();
// 0x40012450 -- TWO arguments (0x40012458 `daddu s0,a0` and 0x40012468 `daddu s1,a1` both read
// before write). The second gates the +0xD0 sub-chain at 0x4001247C; see render/dc_backend.h.
inline void iosSetDCWithClear(int32_t dc, int32_t chainSub);
inline void iosPushDCWithClear(int32_t dcId);
inline int32_t iosDlPopLayer();
inline int32_t iosDlGetTransAdrs();
inline int32_t iosGetPacketPtrPath1();
inline void iosSetPacketPtrPath1(int32_t ptr);
inline int32_t iosAllocPacketPtrPath1(int32_t size);
inline int32_t
iosDlChainHead(int32_t /*chainIndex*/,
               int32_t /*chainTarget*/);  // a1 = DMAtag ADDR (0x40012C80 reads it before its 0x40012C94 write)
inline int32_t iosDlChainTail(int32_t chainIndex, int32_t chainTarget);  // a1 = DMAtag ADDR
inline int32_t iosDlChainHeadCurrent(int32_t /*chainTarget*/);
// a0 is LIVE: KERNEL 0x40012EDC `dsll32 a0,a0,0` reads the incoming a0 with no prior write and
// 0x40012EEC `sd a0,0(a2)` stores it as the ADDR field of a 64-bit DMAtag (ID 5 = call).
inline int32_t iosDlChainTailCurrent(int32_t /*chainTarget*/);
inline void iosDlSwap();
inline void dlChainNodeInit();
inline void iosDlTrans();
inline void iosDlLockObj(int32_t /*ptr*/);
inline int32_t iosDlGetWorkBufId();
inline int32_t iosDlGetTransBufId();
inline int32_t iosDlGetEndAdrs();
inline int32_t iosDlGetLayer();
inline void iosDlSetLayer(int32_t layer);
inline void iosDlPushLayer(int32_t layer);
inline int32_t iosDlGetLayerNum();
inline void iosDlRelease();
inline int32_t iosDlCheckAdrs(int32_t /*addr*/);
inline int32_t iosDlCheckSize();  // 0x40013400 -- ZERO args (a0 written at 0x40013424), returns bytes remaining
inline int32_t iosDlGetCreateAdrs();
// Same bump on the same cell, result OR'd with the 0x30000000 UCAB segment alias
// (KERNEL 0x40013490; 400134a4 `or v0,v0,a2`).  0 call sites in GAMECORE.XFF and MANAGER.XFF.
inline int32_t iosAllocPacketPtrPath1UnCachedA(int32_t size);
inline void iosDlTransNow();
inline int32_t iosSetSyncNoReturnFunc(void* func);
inline int32_t iosSetIStartFunc(void* func);
inline int32_t iosSetGpFinishFunc(void* func);
inline int32_t iosSetIFinishFunc(void* func);
// Returns 1 (KERNEL 0x40015D48; 40015d4c `addiu v0,zero,1`).  Declaration and definition must
// agree on return type AND on inline-ness -- a mismatch here compiles and fails at LINK time.
inline int32_t iosSetDlTransFunc(void* func);
inline int32_t iosSetVSchedulerFunc(void* func);
inline void iosGsSetDrawContext();
inline void iosSetScreenEnv();
inline int32_t iosGetField();
inline void iosGsChange480PMode();
inline void iosSetClearColor(int32_t r, int32_t g, int32_t b);
inline void iosGsResetCRTC();
inline void iosGsInitDC();
inline void iosGsChangeScreenOffset();
inline int32_t gsRegBegin();
inline void gsRegEnd();
inline uint32_t gsRegEndWithPtr();
inline void gsReglistBegin();
inline void gsReglistEnd(int32_t prim);
inline void gsReg(int32_t regAddr, int64_t regData);

inline void gsReglist();
inline void waitVscheduler();
inline int32_t iosGetDataSizeOfFont(int32_t fontIndex);
inline int32_t iosGet2ByteCharCode(const uint8_t* ptr);
inline void initSound();
inline char* getSlotInfo(int32_t group, char* out);  // KERNEL 0x4001D840 -> Sg2SlotTbl
inline intptr_t iosAllocIopHeap(int32_t /*size*/);
inline std::int32_t iosFreeIopHeap(intptr_t addr);  // 0x4001D8E0: 0 ok / -1 fail
inline void iosKeybdInit();
inline std::int32_t iosKeybdSetCallBackFunc(void* cb);  // 0x4001DD30: 1 ok / 0 driver not ready
inline int32_t iosKeybdGetInfo(void* infoOut);          // KERNEL 0x4001DD78
inline void iosMouseInit();
inline std::int32_t iosMouseSetCallBackFunc(void* cb);  // 0x4001E080: 1 ok / 0 driver not ready
inline int32_t GetStrHashWorkBuffer(int32_t numBuckets, int32_t numEntries);
inline uint32_t MakeStrHashValue(const char* str);
inline void addAdpcmTickProcFunc(void* func);
inline int32_t isysResolveAllModuleObjOfGroup(int32_t grp);  // 0x4000A670 -- returns the object COUNT (s4)
inline void readEModule(int32_t /*obj*/);
inline void isysWriteLinkerScriptFile();
inline void isysDeleteGroupAllObj(int32_t groupId);
inline void isysDeleteAllGroup(int32_t objPtr,
                               int32_t (*predicateFn)(int32_t));  // 0x400194D0
inline int32_t isysGroupForFirstForce(int32_t groupId);
int32_t isysGroupForFirst(int32_t groupId);    // 0x40019690
int32_t isysGroupForNext(int32_t prevObjPtr);  // 0x40019C50
void isysGroupForExit(int32_t objPtr);         // 0x40019D38
// AOM_DIAG_ISYSWALK — read-only walk instrumentation, no PS2 symbol.
inline bool isysWalkDiagOn();
inline int32_t& isysWalkDiagWatchKey();
inline int isysWalkDiagWatchedNodeOf(int32_t objPtr);
inline bool isysWalkDiagInWatched(int node);
inline int isysWalkDiagGroupOf(int node);
inline int isysWalkDiagNodesOf(int32_t objPtr, char* out, size_t cap);
inline void isysWalkDiagDumpGroup(const char* what, int32_t groupKey);
inline int32_t isysGroupGetObjNumForce(int32_t groupId);
inline int32_t _isysCreateObj(int32_t /*partition*/, int32_t type, int32_t baseSize, int32_t dataSize,
                              int32_t /*flags*/, int32_t /*alignment*/);
inline void isysSetObjImmediateDeleteFunc(int32_t objPtr, void* callback);
inline void isysRequestDeleteObj(int32_t objPtr);
inline void isysInitGroup(int32_t groupId);
inline void isysObjDeleteLock(int32_t objPtr);
inline void isysObjDeleteUnLock(int32_t objPtr);
inline void isysAddGroupWithLinkParamNoWait(int32_t objPtr, int32_t groupId, int caller, int32_t linkParam);
inline int32_t isysGroupForNextForce(int32_t prevObjPtr);
inline void isysObjWaitSema();
inline void isysObjSignalSema();
inline void isysInitObjSystem();
inline int32_t isysGetLinkNum();
inline void _isysDeleteGroup(int32_t objPtr, int32_t grp, int32_t quiet);
inline int32_t iosGetIVSyncMode();
inline void isysInitSubThreadExecEnv(int32_t objPtr, int32_t entry);
inline int32_t isysStartSubThread(int32_t objPtr, int32_t arg);
inline void isysDeleteSubThread(int32_t objPtr);
inline void isysDumpSubThreadStatus(int32_t /*objPtr*/);
inline int32_t isysWakeupSubThread(int32_t objPtr);
inline void isysSleepSubThread();
inline void SubThreadTerminateRestorePoint();
inline int32_t isysGetThisSubThread();
inline int32_t isysInitSubThreadObj(int32_t objPtr, int32_t entry, int32_t /*a2*/, int32_t stackSize);
inline int32_t isysCreateSubThreadS(int32_t entry, int32_t partition, int32_t stackSize);
inline void isysSleepSubThreadM(int32_t frames);
inline void isysJumpSubThread(void* newEntry, void* arg);
inline int32_t isysGetSubThreadWorkSize(int32_t dataSize);
inline int32_t isysGetSubThreadStackUse(int32_t /*threadIdx*/);
inline int32_t isysGetSubThreadStackSize(int32_t objPtr);
inline void isysDumpSubThreadPC(int32_t /*objPtr*/);
inline void isysDebugSetSubThreadSleepProtection(int32_t protect);
inline int32_t iosGetIopTotalFreeMemSize();
inline int32_t iosGetIopTotalMemSize();
inline void iosWaitIopSema();
inline void iosSignalIopSema();
inline void InitIopDev();
inline void iosInitRandom(float seed);
inline float iosGetRandom();
inline void isysInitISYSLetterObj(int32_t obj);          // 0x4001A680: *(obj+0x1C)=create_letter_post()
inline void isysFlushISYSLetterObj(int32_t obj);         // 0x4001A6A8: tail j check_free_letter_post(obj+0x1C)
inline void isysLetterObjDiscardLetterAll(int32_t obj);  // 0x4001A700: class-gated post flush
inline int32_t is_hope_letter_type(Letter* letter, int32_t typeId);  // 0x4001A900: *(letter+0xC)==typeId
inline int32_t is_init_letter_called(Letter* letter);                // 0x4001A9C0: *(letter+0x20)
inline void doit_letter_manager();
inline void sndSepTickProc();
inline int32_t sndSepReq(uint32_t handlerWord, uint32_t tickWord, uint32_t deleteWord, int32_t node, uint32_t initWord,
                         int32_t type, int32_t link);                         // 0x4001CE38
inline int32_t sndSepPlayerSrh(int32_t voice, int32_t key14, int32_t key16);  // 0x4001CFA8
inline int32_t sndSepPlayerSrh2(int32_t voice, int32_t key14);                // 0x4001D030
inline void sndSepStopReq(void* rec);            // 0x4001D0A8 -- a0 is a POINTER; SETS bit 32 of *(u64*)(rec+8)
inline void sndSepSetVol(void* rec, float vol);  // 0x4001D0C0 -- POINTER + FLOAT (FP pool)
inline void sndSepSetPan(void* rec, float pan);  // 0x4001D100 -- POINTER + FLOAT (FP pool)
inline void sndSepSetDefaultParam(void* rec);    // 0x4001D158 -- ONE arg, a POINTER
inline void sndSepPauseAll(int32_t pause);       // 0x4001D1B8 -- ONE arg; writes 1/0 to 0x4003353C
inline void sndSepPause(void* rec);              // 0x4001D1E0 -- a0 is a POINTER; sets bit 33 of *(u64*)(rec+8)
inline void sndSepCont(void* rec);               // 0x4001D1F8 -- POINTER; CLEARS bit 33 (sndSepPause sets it)
inline void sndSepStopTypeAll(int32_t type);     // 0x4001D220 -- a TYPE (bits 34..36), not a vabId
inline void sndSepInitTickParam(void* buffer, int32_t count, int32_t advance);  // 0x4001D270 THREE args
inline int32_t sndSepInit();              // 0x4001D2E0 -- returns the semaphore handle (UNRECOVERABLE void/int)
inline void tickProcSound(int32_t mode);  // 0x4001D6E8: ONE arg, compared against and stored to 0x40033548
inline int32_t soundGetTickProcCnt();
inline void soundSetRevMode(int32_t clear, int32_t mask);  // 0x4001D7F8: clear==0 -> |= mask, else &= ~mask
inline int32_t& soundRevMode();
inline SndVabSlot* sndVabCreate();
inline void sndBDClose();
inline void sndVabInit();
inline void setPcmTickProcFunc(void* /*func*/);
inline void setSoundMode(int32_t /*mode*/);
inline int32_t Sg2ChipSetDigitalOutputMode(int32_t mode);
inline int32_t Sg2ChipInit();
inline int32_t Sg2ChipInitHot();
inline int32_t soundGetRevMode();
// --- end forward declarations ---
}  // namespace kernel

// ================= GENERATED FORWARD DECLARATIONS (every relocated fn) =================
namespace kernel {
inline ThreadSystem& getThreadSystem();
inline void iosWaitSema(int32_t semaId);
inline void iosSignalSema(int32_t semaId);
inline void schedAddGabageDisableCnt();
inline void schedDecGabageDisableCnt();
inline void cleanupThreadLinkedList(uint8_t* controlBlock);
inline float iosGetATan2fExact2(float y, float x);
inline SinCosTable& sinCosTable();
inline void InitTableSinCos();
inline void iosGetScaleInverseVector(float* out, const float* in);
inline void iosMulMvec(int32_t* out, const int32_t* a, const int32_t* b);
inline void iosApplyM_Mat(float* out, const float* mat, const float* vec);
inline IosMatrixState& getMatrixState();
inline void mat4Multiply(Mat4& out, const Mat4& a, const Mat4& b);
inline void iosMulRotMatrixYInt16(Mat4& out, const Mat4& in, int16_t angle);
inline void iosMulRotMatrixZInt16(Mat4& out, const Mat4& in, int16_t angle);
inline void IirInit(IirState* state);
inline void IirParam(IirState* state, int32_t mode, float freq, float q_factor);
inline void IirFilter(IirState* state, int32_t count, float* samples);  // a1=count, a2=samples; returns void
inline int32_t sceCdGetError();
inline void Shock_Decode(void* listHead, std::uint8_t* outOrFlags, std::uint8_t* outSum);  // KERNEL 0x40007650, 3 args
inline std::int32_t Shock_SetShockVoiceSet(std::int32_t index, void* vset);                // KERNEL 0x40007528
inline void ____VolPerBackup(void* obj, std::int32_t toBackup);  // 0x4001F858: 0=restore 1=backup
inline void ____VolReflection(std::int32_t work);                // 0x4001F7C8: ONE arg, the stream work pointer
inline void all_keyoff(int32_t classIdx);                        // 0x40020478
inline void debug_mod_config(std::int32_t index, char* out, std::int32_t phase);
inline void debug_sep_config(int32_t index, char* out);
inline void debug_set_smfp_time_count_delta_per(std::int32_t index, std::int32_t percent);
inline void debug_smfp_mod_config(std::int32_t index, char* out);
inline McSystem& getMcSystem();
inline int32_t iosMcCreateFile(int32_t device, int32_t verbose, const char* name);  // 0x40004280 (save/mc_backend.h)
inline int32_t iosMcReadFile(int32_t /*port*/, int32_t /*slot*/, const char* name, void* buffer, int32_t offset,
                             int32_t size);
inline int32_t iosMcWriteFile(int32_t /*port*/, int32_t /*slot*/, const char* name, const void* buffer, int32_t offset,
                              int32_t size);
inline int32_t iosMcGetDir(int32_t device, int32_t verbose, int32_t a2, int32_t a3, int32_t t0, int32_t t1,
                           int32_t t2);  // 0x40004650 (save/mc_backend.h)
inline void GetQuaternionByEulerXYZExact(float* q, float rx, float ry, float rz);
inline void GetQuaternionByEulerYXZExact(float* q, float pitchX, float yawY, float rollZ);
inline void GetQuaternionByEulerZXYExact(float* q, float rx, float ry, float rz);
inline void GetInverseMatrixFromQuaternionPos(float* mat, const float* q, const float* pos);
inline void GetQuaternionByAxisDirZX(float* q, const float* zDir, const float* xDir);
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
inline void GetQuaternionByAxisDirZYExact(float* q, const float* zDir, const float* yDir);
inline void StabilizeToYRotQuaternion(float* quat);  // 1-arg, in-place (0x40010168)
inline QuatState& getQuatState();
inline void quatNormalize(float* q);
inline void quatMul(float* out, const float* a, const float* b);
inline void RotQuaternionXExact(float* out, const float* q, float rad);
inline void RotQuaternionYExact(float* out, const float* q, float rad);
inline void SetQuaternionByAxisRotateVExact(float* q, const float* axis, float rad);
inline void SetQuaternionByAxisRotateV(float* q, int16_t angle, const float* axis);
inline void GetEulerYXZFromQuaternion(float* euler, const float* q);
inline void GetEulerZXYFromQuaternion(float* euler, const float* q);
inline void GetEulerXYZFromQuaternion(float* euler, const float* q);
inline int32_t GetRotLimitationQuaternion(float* out, const float* q, const float* limits);
inline void GetLimitationQuaternionWithBaseAxis(float* out, const float* q, const float* axis, float maxAngle);
inline float* GetCurrentQuaternion();
inline float* GetLastQuaternion();
inline void MultiCurrentQuaternion(const float* q);
inline void MultiCurrentQuaternionL(const float* q);
inline void InvertCurrentQuaternion();
inline void SetCurrentQuaternion(const float* q);
inline void RotCurrentQuaternionX(int16_t angle);
inline void RotCurrentQuaternionY(int16_t angle);
inline void RotCurrentQuaternionZ(int16_t angle);
inline void PushQuaternion();
inline void PushQuaternionWithNoCopy();
inline void PopQuaternion();
inline void InitQuaternionDrive();
inline void SetQuaternionByAxisRotate(float* q, float axisX, float axisY, float axisZ, int16_t angle);
inline void SetQuaternionByAxisRotateWithNoRegularize(float* q, float ax, float ay, float az, int16_t angle);
inline void DivQuaternion(float* out, const float* a, const float* b);
inline void MultiMatrixByQuaternion(const float* q);
inline DCSystem& getDCSystem();
inline const DisplayContext& getCurrentDisplayContext();
inline DLState& getDLState();
inline void iosTransGP();
inline std::vector<TexTransferRequest>& getTexTransferQueue();
inline void iosTransTex(int32_t src, int32_t vramWordAddr, int32_t w, int32_t h, int32_t psm);
inline GSState& getGSState();
inline void gsBox(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t z);
inline void gsBox2(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t z);
inline void gsBoxLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t z);
inline void gsFlushRects(bgfx::ProgramHandle colorProg, bgfx::ViewId viewId);
inline std::vector<BlitRequest>& getBlitQueue();
// TAKES NO ARGUMENTS -- 0x400149C0 reads no a0..a3 before writing them across all 280 of its
// instructions, and its sole PS2 caller (iosGPFrameInit, 40015CA0) sets up none.  The old
// six-parameter spelling was invented; see the body below for the measurement.
inline void iosCopyFrameBuffer();
inline int32_t getCRTCoffsetU();
inline int32_t getCRTCoffsetV();
inline int32_t getDispBufferAddressFBP();
inline int32_t getDispBufferAddressTBP();
inline int32_t getDispScreenHeight();
inline int32_t getDispScreenWidth();
inline int32_t getDrawBufferAddressFBP();
inline int32_t getDrawBufferAddressTBP();
inline int32_t getDrawScreenHeight();
inline int32_t getDrawScreenWidth();
inline int32_t getFrameBufferSize();
inline int32_t getFrameBufferSizeFBP();
inline int32_t getFrameBufferSizeTBP();
inline int32_t getProgressiveMode();
inline int32_t getTWH(int32_t dim);  // RETAIL 0x400196F8 -- takes the dimension
inline int32_t getTextureAreaAddressFBP();
inline int32_t getTextureAreaAddressTBP();
inline int32_t getZBufferAddressFBP();
inline int32_t getZBufferAddressTBP();
inline FontSystem& getFontSystem();
inline const uint8_t* iosGetFontDataWithID(uint8_t* outBuffer, int32_t glyphID, int32_t fontSlot);
inline const uint8_t* iosGetFontDataWithJIS(uint8_t* outBuffer, int32_t jisCode, int32_t fontSlot);
inline const uint8_t* iosGetFontDataWithSJIS(uint8_t* outBuffer, int32_t sjisCode, int32_t fontSlot);
inline const uint8_t* iosGetFontDataWithEUC(uint8_t* outBuffer, int32_t eucCode, int32_t fontSlot);
inline float tanf(float x);
inline float coshf(float x);
inline float sinhf(float x);
inline float tanhf(float x);
inline float expf(float x);
inline float logf(float x);
inline float log10f(float x);
inline double fabs(double x);
inline float ceilf(float x);
inline double floor(double x);
inline double ceil(double x);
inline double fmod(double x, double y);
inline float modff(float x, float* iptr);
inline double modf(double x, double* iptr);
inline float frexpf(float x, int* exp);
inline float ldexpf(float x, int exp);
inline double frexp(double x, int* exp);
inline double ldexp(double x, int exp);
inline ldiv_t ldiv(long numer, long denom);
inline std::time_t mktime(std::tm* tm);
inline const char* strstr(const char* haystack, const char* needle);
float scalbnf(float x, int exp);
inline float copysignf(float x, float y);
inline int sceGsPutIMR(int mask);
inline int sceGsGetIMR();
inline int isceGsPutIMR(int mask);
inline int sceCdRead(uint32_t lsn, uint32_t sectors, void* buffer, void* mode);
inline int sceCdReadIOPm(uint32_t lsn, uint32_t sectors, void* buffer, void* mode);
inline int sceCdStatus();
inline int32_t sceCdReadClock(uint8_t* clockBuffer);
inline div_t div(int numer, int denom);
inline float atanf(float x);
inline float cosf(float x);
inline float fabsf(float x);
inline float sinf(float x);
inline double sqrt(double x);
inline float acosf(float x);
inline float asinf(float x);
inline float atan2f(float y, float x);
inline float fmodf(float x, float y);
inline float powf(float x, float y);
inline float sqrtf(float x);
inline double __ieee754_sqrt(double x);
inline float __ieee754_acosf(float x);
inline float __ieee754_asinf(float x);
inline float __ieee754_atan2f(float y, float x);
inline float __ieee754_fmodf(float x, float y);
inline float __ieee754_powf(float x, float y);
inline int __ieee754_rem_pio2f(float x, float* y);
inline float __ieee754_sqrtf(float x);
inline int __kernel_rem_pio2f(float* x, float* y, int e0, int nx, int prec, const int* ipio2);
inline float floorf(float x);
inline float __kernel_cosf(float x, float /*y*/);
inline float __kernel_sinf(float x, float /*y*/, int /*iy*/);
inline IsysObjManager& getIsysManager();
inline int32_t isysAddGroupWithLinkParam(int32_t objPtr, int32_t groupId, int /*caller*/, int32_t linkParam);
inline void isysDeleteGroupWithLinkParam(int32_t objPtr, int32_t groupId, int /*linkParam*/, int32_t /*caller*/);
inline int32_t SearchStrHashKey(int32_t hashTablePtr, uint32_t hashKey);

inline void registerExportedSymbol(const char* name, uint32_t residentAddr);
inline int32_t iosLoadIopModule(const char* path, const char* moduleArg, int32_t arg3,
                                int32_t arg4);  // 0x4001D928
inline void iosGetFontInfo(FontInfo* out, int32_t fontSlot);
inline void InitStrHash(int32_t table, int32_t partition, int32_t sizeHint);
inline void ReleaseStrHashKeyAll(StrHash* table);
inline void DeleteStrHashKey(int32_t table, int32_t entry);

#include "isys/xff2_import_resolve.h"
inline int isysGroupCollect(int32_t groupId, int32_t* out, int maxN);
inline int32_t _isysCreateObj(int32_t /*partition*/, int32_t type, int32_t baseSize, int32_t dataSize,
                              int32_t /*flags*/, int32_t alignment);
inline int32_t
isysGetLetterObj(int32_t obj);  // 0x4001A6C0 (class gate; old 0-arg decl was anchored to interior 0x4001B008)
inline Letter* create_letter(int32_t* headerOut, int32_t* contentsOut, int32_t typeIdx, int32_t recvObj,
                             int32_t recvGroup);  // 0x4001A7B0 (binary out-pointer ABI)
inline void init_letter(Letter* letter, int32_t* headerSlot, int32_t* contentsSlot);  // 0x4001A8E8
inline int32_t* get_letter_contents_data(Letter* letter);                             // 0x4001A910: *(letter+0x1C)
inline void increment_letter_refcount(Letter* letter);                                // 0x4001A928
inline int32_t decrement_letter_refcount(int32_t* letterSlot);              // 0x4001A938: takes the SLOT; 1 = freed
inline int32_t is_letter_reach_time(Letter* letter, float dt);              // KERNEL 0x4001A998
inline LetterType* get_reference_letter_type(Letter* letter);               // 0x4001A9C8: *(letter+0x10)
inline int32_t get_letter_receiver_obj_group(Letter* letter);               // KERNEL 0x4001A9D0
inline int32_t get_letter_receiver_data(Letter* letter);                    // 0x4001A9D8: *(letter+0x18) = region A
inline int32_t deliverLetter(int32_t obj, Letter* letter, LetterType* lt);  // deliver (symtab-absent)
inline void sndVabDelete(SndVabSlot* slot);
inline int32_t sndVabHDOpen(SndVabSlot* slot, uint8_t* hdData, int32_t hdSize);
inline int32_t sndVabHDClose(SndVabSlot* slot);
inline int32_t sndBDOpen(SndVabSlot* slot, uint32_t feedFn, int32_t eeBuf, int32_t iopSize, uint32_t pumpFn);
inline Sg2HardwareState& getSg2Hardware();
inline Sg2VabSystem& getSg2VabSystem();
inline void Sg2RemoteTickProc();
inline Sg2VoiceSystem& getSg2VoiceSystem();
inline Sg2SepSystem& getSg2SepSystem();
inline Sg2SmfpSystem& getSg2SmfpSystem();
inline Sg2ModSystem& getSg2ModSystem();
inline Sg2StPcmSystem& getSg2StPcmSystem();
inline void Init_ShockVoiceSet(void* vset, const void* buf);  // KERNEL 0x40007430, TWO args
inline void Init_Shock();
inline void Init_Player(void* pad);  // KERNEL 0x40007560
inline void Init_Controler(void* /*pad*/);
inline void IosCdvdManagerSimulation();
inline const char* IosGetMergeDataFileName();
inline int32_t get_vabid();
inline void isysMoveModuleObj(int32_t /*obj*/, int32_t /*dst*/);
inline int32_t isysCreateModuleObjExisted(int32_t buf, int32_t workSize, int32_t partition, int32_t a3, int32_t t0,
                                          int32_t t1, int32_t t2);
inline int32_t isysResolveAllModuleObjHasUndefSymbol();  // 0x400087A8 -- returns 1
inline void isysLaunchModule(int32_t /*moduleObjPtr*/);
// obj is the XFF image base (a 32-bit PS2 address).  The parameter is LIVE -- the body resolves
// every section's load address into the image and returns the entry point.
inline intptr_t isysGetXffEntryPointPreRelocation(int32_t obj);
inline void IosLoadIrxSimulation();
inline int32_t isysSearchSymbol(int32_t* destPtr, uint32_t hashKey);
inline std::int32_t isysSearchModuleFuncNameByAddr(char*, char*, std::intptr_t);  // 0x40009750
inline void isysDumpExecutableModules();
inline int32_t isysSearchModuleSymbolByGroup(const char* /*name*/, int32_t /*grp*/);
inline void isysRemoveModuleObjGroup(int32_t obj);  // 0x40009A78
inline int32_t isysResolveOneModuleObj(int32_t obj);
inline void isysResolveAllProgramModule();
inline void isysLaunchExecModule(int32_t /*moduleObjPtr*/);
inline int32_t isysInitModuleObjExisted(int32_t obj, int32_t xffData, int32_t addSymbolDefGroup,
                                        int32_t addNeedResolveGroup, int32_t setupSymbols, int32_t partition);
inline int32_t isysFlushModuleObj(int32_t obj);
inline int32_t GetSymbolByIndex(int32_t /*mod*/, int32_t /*idx*/);
inline void relocWorkerModuleObj(int32_t obj, bool relocateFlag);
inline void isysRelocateModuleObj(int32_t obj);
inline int32_t isysGetXffWorkSize(int32_t obj);
inline int32_t isysGetModuleObjMallocSize(int32_t obj);
inline void isysDisposeModuleObjRelocationElement(int32_t obj);
inline int32_t GetExecModuleSize();  // KERNEL 0x4000A188 -- no argument; see isys_backend.h
inline int32_t getModuleSize(int32_t /*obj*/);
inline int32_t isysGetUndefModuleObjNum();
inline int32_t isysGetSymdefModuleObjNum();
inline void InitDld();
inline void Sg2ModMidiout1(int32_t id, int32_t byte);                 // 0x400206D8
inline void Sg2ModMidiout1Exclusive(int32_t id, const void* src);     // 0x40020760 SysEx
inline void Sg2ModMidiout(int32_t id, int32_t len, const void* src);  // 0x40020800 ring
inline void Sg2ModTickProc();
inline void Sg2ModInitBgmRec(int32_t id);                   // 0x400201F8 static BGM mod-record initialiser
inline void Sg2ModInitSeRec(int32_t id);                    // 0x40020348 static SE  mod-record initialiser
inline int32_t Sg2ModOpenBgm(int32_t vabId, int32_t core);  // 0x40020CA8 (a0,a1)
inline int32_t Sg2ModOpenSe(int32_t vabId, int32_t core);   // 0x40020E78 (a0,a1)
inline int32_t Sg2ModCheckSndOn(int32_t id);
inline int32_t Sg2ModClose(int32_t id);  // 0x40021080 returns int 0
inline int32_t Sg2ModSetParam(int32_t id, int32_t param, int32_t value1,
                              int32_t value2);  // 0x400210B0 -- FOUR args, returns int 0
inline int32_t Sg2ModGetParam(int32_t id, int32_t param, int32_t* out1, int32_t* out2);  // 0x40021AF8
inline int32_t Sg2ModSetOutputMode(int32_t mode);                                        // 0x40021BC0 tail-j, ONE arg
inline int32_t Sg2ModInit();                                                             // 0x40021BD8 returns int 0
inline int32_t Sg2SepPlay(int32_t vabId, int32_t seqIdx, int32_t flags,
                          int32_t limit);  // 0x400249C8 trampoline, core = 2
inline int32_t Sg2SepPlaySelectCore(int32_t vabId, int32_t seqIdx, int32_t flags, int32_t limit,
                                    int32_t core);  // 0x400249E0 FIVE args
inline void Sg2SepLimitVoices(int32_t vabId, int32_t seqIdx, int32_t flags,
                              int32_t limit);  // 0x400248C0 static voice limiter
inline int32_t Sg2SepStop(int32_t id);
inline int32_t Sg2SepStopSndOff(int32_t id);
inline int32_t Sg2SepPause(int32_t id, int32_t mute);  // 0x40024D68 TWO args
inline int32_t Sg2SepCont(int32_t id);
inline int32_t Sg2SepVabStopSndOff(int32_t vabId);
inline int32_t Sg2SepAllStopSndOff();
inline int32_t Sg2SepStatus(int32_t id);
inline int32_t Sg2SepCheckSndOn(int32_t id);  // 0x40024FD8 ALWAYS returns 0
inline int32_t Sg2SepSetParam(int32_t id, int32_t param, int32_t value1, int32_t value2);  // 0x40025018 FOUR args
inline std::int32_t Sg2SepMidiOut(std::int32_t port, std::int32_t count, const std::uint8_t* data);  // 0x400251B0
inline int32_t Sg2SepMasterVol(int32_t vabId, int32_t vol);  // 0x40025270 a0 is a vabId; returns the volume
inline void Sg2SepTickProc();
inline int32_t Sg2SepInit();                                          // 0x400255B0 returns int 0
inline int32_t Sg2SmfpOpen(int32_t vabId, const std::uint8_t* data);  // 0x4002A678 trampoline, core = 2
inline int32_t Sg2SmfpOpenSelCore(int32_t vabId, const std::uint8_t* data, int32_t core);  // 0x4002A690 THREE args
struct Sg2Smfp;
inline int32_t Sg2SmfpCheckHeader(Sg2Smfp* rec);      // 0x4002A5A0 static SMF MThd check
inline int32_t Sg2SmfpSkipTrackHeader(Sg2Smfp* rec);  // 0x4002A660 static MTrk skip
inline int32_t Sg2SmfpClose(int32_t id);
inline int32_t Sg2SmfpVabStopSndOff(int32_t vabId);
inline int32_t Sg2SmfpPlay(int32_t id);  // 0x4002A970 -- bit 16 of the id is a flag
inline int32_t Sg2SmfpStop(int32_t id);
inline int32_t Sg2SmfpStopSndOff(int32_t id);
inline int32_t Sg2SmfpPause(int32_t id, int32_t sndOff);  // 0x4002AC30 TWO args
inline int32_t Sg2SmfpCont(int32_t id);
inline int32_t Sg2SmfpStatus(int32_t id);      // 0x4002AD08 -- returns ONE out of range
inline int32_t Sg2SmfpCheckSndOn(int32_t id);  // 0x4002AD30 tail-calls Sg2ModCheckSndOn
inline int32_t Sg2SmfpSetParam(int32_t id, int32_t param, int32_t value1, int32_t value2);  // 0x4002AD68 FOUR args
inline int32_t Sg2SmfpGetParam(int32_t id, int32_t param);                                  // KERNEL 0x4002B120
inline std::int32_t Sg2SmfpMidiOut(std::int32_t port, std::int32_t count, const std::uint8_t* data);  // 0x4002B1F0
inline void Sg2SmfpSetSignal(int32_t signal);  // 0x4002B288 -- ONE arg; a SINGLE global cell 0x400DBC08
inline void Sg2SmfpTickProc();
inline int32_t Sg2SmfpInit();  // 0x4002B588 returns int 0
inline int32_t Sg2RemoteSend(int32_t cmd, int32_t p1, int32_t p2, int32_t p3);
inline int32_t Sg2RemoteSendDmaCom(int32_t cmd, int32_t p1, int32_t p2, int32_t p3);
inline int32_t Sg2RemoteDmaTransStatus(int32_t ch);        // KERNEL 0x40024560
inline int32_t Sg2RemoteGetAdpStmAdr(int32_t slot);        // KERNEL 0x40024580
inline int32_t Sg2RemoteGetPcmStmTransOffset();            // KERNEL 0x40024598
inline int32_t Sg2RemoteGetSlotReleaseLv(int32_t slot);    // KERNEL 0x400245A8
inline int32_t Sg2RemoteGetDspChangeStatus(int32_t slot);  // KERNEL 0x400245C0
inline int32_t Sg2RemoteSyncStatus();
inline int32_t Sg2RemoteInit();
inline int32_t vab_check_alive(int32_t vabId);
inline int32_t vab_get_info(int32_t vabId, int32_t* outBdAddr, int32_t* outType);
inline const uint8_t* vab_get_seseq(int32_t vabId, int32_t seqIdx, int32_t subIdx);
inline const uint8_t* vab_get_seprogchunk(int32_t vabId, int32_t index);
inline const uint8_t* vab_get_progchunk(int32_t vabId, int32_t index);
inline const uint8_t* vab_get_splitchunk(const uint8_t* progEntry);
inline const uint8_t* vab_get_veltbl(int32_t vabId, int32_t* outCount);
inline const uint8_t* vab_get_lfotbl_param(int32_t vabId, int32_t* outCount, int32_t* outBase);
inline int32_t vab_set_semastervol(int32_t vabId, int32_t vol);  // returns the PREVIOUS volume
inline int32_t vab_get_semastervol(int32_t /*vabId*/);
inline int32_t Sg2VabParseHeader(Sg2Vab* rec, uint8_t* hd);  // static VAB-header parser
inline int32_t Sg2VabHdOpen(uint8_t* hdData);
inline int32_t Sg2VabGetBdSize(int32_t vabId);
inline int32_t Sg2VabBdOpen(int32_t vabId, const uint8_t* bdData);
inline LetterPost* create_letter_post();                    // 0x4001AC30
inline void check_free_letter_post(uint32_t* postSlot);     // 0x4001AC70: FREES *(slot) ("free" is the verb)
inline void discard_all_letter_in_post(LetterPost* post);   // 0x4001ACB0
inline int32_t get_total_letter_in_post(LetterPost* post);  // 0x4001AD20: *(post+0) count
inline void open_letter_post(LetterPost* post);             // 0x4001AD28
inline Letter* get_next_letter_in_post(LetterPost* post);   // 0x4001AD38 (the node iterator)
inline void close_letter_post(LetterPost* post);            // 0x4001AD60
inline void push_back_letter_in_post(LetterPost* post, Letter* letter);  // 0x4001AD88
inline void discard_selecting_letter_in_post(LetterPost* post);          // 0x4001AE20: unlinks *(post+0xC); ONE arg
inline void constructor_letter_type(LetterType* lt);                     // 0x4001AEF8
inline int32_t entry_new_letter_type(LetterType* lt);                    // 0x4001AF18
inline void init_letter_type_store();                                    // 0x4001AF58
inline LetterType* get_letter_type(int32_t typeIdx);                     // 0x4001AF90: store lookup BY INDEX
inline void init_letter_manager();                                       // 0x4001AB40
inline void send_letter(int32_t* letterSlot);                            // 0x4001AB78: takes the caller's SLOT
inline void InitMath();
inline SubMsgFifo& getSubMsgFifo();
void* iosMallocAlign(Partition partition, size_t size, size_t alignment);
inline int32_t Sg2VabClose(int32_t vabId);
inline int32_t Sg2VabHdClose(int32_t vabId);
inline int32_t Sg2VabInit();
inline int32_t Sg2SlotGetSlotClassIdx();             // 0x40025F18 -- ZERO args; reads+post-increments 0x400D8DA4
inline int32_t Sg2SlotFreeSearch(int32_t mode);      // 0x40025F38 -- rotating scan, DESTRUCTIVE
inline int32_t Sg2SlotFreeSearchTerm(int32_t mode);  // 0x40026340 -- reverse scan, DESTRUCTIVE
inline int32_t Sg2SlotSearchPriority(int32_t mode, int32_t type, int32_t priorityCeiling);       // 0x40026700
inline int32_t Sg2SlotSearchPriorityOlder(int32_t mode, int32_t type, int32_t priorityCeiling);  // 0x40026AF8
inline int32_t Sg2SlotSearchParam(int32_t mode, int32_t key4, int32_t key12, int32_t key20,
                                  int32_t key36);  // 0x40026F00
inline int32_t Sg2SlotSearchParamOlder0(int32_t mode, int32_t key4, int32_t key12, int32_t key20,
                                        int32_t key36);                                             // 0x400273B8
inline int32_t Sg2SlotSearchParamOlder1(int32_t mode, int32_t key4, int32_t key12, int32_t key20);  // 0x40027878
inline int32_t Sg2SlotSearchTypeOlder(int32_t mode, int32_t type);                                  // 0x40027CD0
inline void Sg2SlotBlock(int32_t type, int32_t index);  // 0x400280C8 -- index is A1
inline void Sg2SlotFree(int32_t index);                 // 0x40028138 -- clears rec+0x04 only when it is > 0
inline int32_t Sg2SlotCheckSlotClass(int32_t slotClass);
inline int32_t Sg2SlotFindLoop(int32_t* outSlots);  // 0x400281C0: fills array (flags bit 2), returns count
inline int32_t Sg2SlotFindVab(int32_t* outSlots, int32_t vabId);  // 0x40028208: fills array, returns count
inline int32_t Sg2SlotFindVabCh(int32_t* outSlots, int32_t vabId, int32_t ch);                    // 0x40028258
inline int32_t Sg2SlotFindVabChNote(int32_t* outSlots, int32_t vabId, int32_t ch, int32_t note);  // 0x400282B8
inline int32_t Sg2SlotFindVabChSsaBaseNote(int32_t* outSlots, int32_t vabId, int32_t ch, int32_t ssa,
                                           int32_t baseNote);               // 0x40028320
inline int32_t Sg2SlotFindSlotClass(int32_t* outSlots, int32_t slotClass);  // 0x40028398: fills array, returns count
inline int32_t Sg2SlotFindSlotClassCh(int32_t* outSlots, int32_t slotClass, int32_t ch);  // 0x400283E8
inline int32_t Sg2SlotFindSlotClassChNote(int32_t* outSlots, int32_t slotClass, int32_t ch,
                                          int32_t note);  // 0x40028448
inline int32_t Sg2SlotFindSlotClassChSsaBaseNote(int32_t* outSlots, int32_t slotClass, int32_t ch, int32_t ssa,
                                                 int32_t baseNote);  // 0x400284B0
inline void Sg2SlotSetBasicParam(int32_t type, int32_t index, int32_t slotClass, int32_t vabId, int32_t ch,
                                 int32_t priority);  // 0x40028528 -- SIX args, index is A1
inline void Sg2SlotSetSsa(int32_t index, int32_t addr);
inline void Sg2SlotSetGroup(int32_t index, int32_t group);
inline void Sg2SlotSetMute(int32_t index, int32_t mute);
inline void Sg2SlotSetMasVol(int32_t index, int32_t masterVolL,
                             int32_t masterVolR);  // 0x40028700 -- THREE args (sw a1,0(v0) / sw a2,0(a3))
inline void Sg2SlotSetSeMasVol(int32_t index, int32_t vol);
inline void Sg2SlotSetBaseVol(int32_t index, int32_t vol);
inline void Sg2SlotSetVol(int32_t index, int32_t vol);
inline void Sg2SlotSetMasPan(int32_t index, int32_t pan);
inline void Sg2SlotSetBasePan(int32_t index, int32_t pan);
inline void Sg2SlotSetPan(int32_t index, int32_t pan);
inline void Sg2SlotSetBendRange(int32_t index, int32_t range);
inline void Sg2SlotSetBendValue(int32_t index, int32_t value);
inline void Sg2SlotSetPitch(int32_t index, int32_t note, int32_t p44, int32_t baseNote, int32_t p48,
                            int32_t directPitch);  // 0x40028988 -- SIX args (a1..t1)
inline void Sg2SlotSetPause(int32_t index, int32_t pause);
inline void Sg2SlotSetDirectPitch(int32_t index, int32_t pitch);
inline void Sg2SlotSetMasTune(int32_t index, int32_t tune);
inline void Sg2SlotSetAdsr(int32_t index, int32_t adsr1, int32_t adsr2);  // 0x40028AE0 -- masks to 16 bits itself
inline void Sg2SlotSetVolPhase(int32_t index, int32_t phase,
                               int32_t phase2);  // 0x40028B30 -- THREE args (sh a1,116 / sh a2,118)
inline void Sg2SlotSetLoop(int32_t index);       // 0x40028B68 -- ONE arg, flags |= 4
inline void Sg2SlotSetDumperOn(int32_t index);
inline void Sg2SlotSetLfoPitchTbl(int32_t /*index*/, const void* /*tbl*/);
inline void Sg2SlotSetLfoPitchSpeed(int32_t index, int32_t speed);
inline void Sg2SlotSetLfoPitchDepth(int32_t index, int32_t depth);
inline void Sg2SlotSetLfoVolTbl(int32_t /*index*/, const void* /*tbl*/);
inline void Sg2SlotSetLfoVolSpeed(int32_t index, int32_t speed);
inline void Sg2SlotSetLfoVolDepth(int32_t index, int32_t depth);
inline void Sg2SlotSetTimeVolParam(int32_t index, float rate, float target);      // f12 -> rec+172, f13 -> rec+168
inline void Sg2SlotSetTimePitchParam(int32_t index, float rate, float target);    // f12 -> rec+196, f13 -> rec+192
inline void Sg2SlotSetTimePanParam(int32_t index, float rate, float target);      // f12 -> rec+184, f13 -> rec+180
inline void Sg2SlotSetPoltamentParam(int32_t index, int32_t target, float rate);  // 0x40029100 -- f12 is the rate
inline int32_t Sg2SlotGetVol(int32_t index);
inline int32_t Sg2SlotGetPan(int32_t index);
inline void Sg2SlotSetDumperOff(int32_t key0C, int32_t key14);              // 0x400291A0 -- TWO args, 48-slot sweep
inline void Sg2SlotModKeyOff(int32_t key0C, int32_t key14, int32_t key24);  // 0x40029280 -- THREE args
inline void Sg2SlotVabKeyOff(int32_t vabId, int32_t key14, int32_t key24);  // 0x40029390 -- THREE args
inline void Sg2SlotVabKeyOffGroup(int32_t vabId, int32_t group);
inline void Sg2SlotSetKeyOnBit(int32_t reg, int32_t mask);      // a0 is a WORD index (0/1), not a voice
inline void Sg2SlotSetKeyOffBit(int32_t reg, int32_t mask);     // 0x400D8D78[reg] |= mask
inline void Sg2SlotSetReverbOnBit(int32_t reg, int32_t mask);   // 0x400D8D90[reg] |= mask
inline void Sg2SlotSetReverbOffBit(int32_t reg, int32_t mask);  // 0x400D8D90[reg] &= ~mask
inline void Sg2SlotSetNoiseOnBit(int32_t reg, int32_t mask);    // 0x400D8D80[reg] |= mask
inline void Sg2SlotSetNoiseOffBit(int32_t reg, int32_t mask);   // 0x400D8D80[reg] &= ~mask
inline int32_t Sg2SlotSetOutputMode(int32_t mode);              // one arg, returns previous (0x40029868)
inline int32_t Sg2SlotSetVolShiftDownParam(int32_t param);      // 0x40029880 -- ONE arg, returns previous
inline int32_t Sg2SlotGetVolShiftDownParam();                   // 0x40029898 -- ZERO args, reads 0x400D8DAC
inline void Sg2SlotTickProc();
inline int32_t Sg2SlotInit();                       // 0x4002A260 -- returns 0; registers Sg2SlotTickProc as tick id 3
inline char* Sg2SlotTbl(int32_t group, char* out);  // KERNEL 0x4002A410 -- formats 24 slots
inline void Sg2SlotEnvTbl(char* out);               // KERNEL 0x4002A4D8
inline int32_t Sg2CtrlEntryTickProc(std::uint32_t func);  // func: a PS2 code word
inline int32_t Sg2CtrlEntryTickProcById(int32_t id, std::uint32_t func);
inline int32_t Sg2CtrlRemoveTickProc(std::uint32_t func);
inline void Sg2CtrlTickProc();
inline int32_t Sg2CtrlSetTickMode(int32_t mode);
inline int32_t Sg2CtrlGetTickMode();
inline int32_t Sg2CtrlSetTickTime(int32_t time);
inline int32_t Sg2CtrlGetTickTime();
inline int32_t Sg2CtrlInit();
inline int32_t Sg2DmaTransVoice(int32_t iopSrc, const void* spuDst, int32_t size);
inline int32_t Sg2DmaTransStatus(int32_t ch);  // KERNEL 0x4001E710
inline int32_t Sg2DmaInit();
inline int32_t Sg2DspEffectSetEndAdr(int32_t core, int32_t addr);
inline int32_t Sg2DspEffectSetType(int32_t core, int32_t type);
inline int32_t Sg2DspEffectSetDepth(int32_t core, int32_t depth);
inline int32_t Sg2DspEffectSetDepth2(int32_t core, int32_t depthL, int32_t depthR);
inline int32_t Sg2DspEffectSetDelay(int32_t core, int32_t delay);
inline int32_t Sg2DspEffectSetFeedBack(int32_t core, int32_t feedback);
inline int32_t Sg2DspEffectChange(int32_t core);
inline int32_t Sg2DspEffectSetSwitch(int32_t core, int32_t enable);
inline void Sg2DspSetMasterVolume(int32_t core, int32_t volL, int32_t volR);
inline void Sg2DspSetMasterVolumeMax();
inline int32_t Sg2DspGetMasterVolume(int32_t core);
inline int32_t Sg2DspInit();
inline void Sg2ExStAdpcmInit();                        // 0x4001EC48 -- no args
inline void Sg2ExStAdpcmStopMode(int32_t mode);        // 0x4001ECA8 -- ONE arg, a GLOBAL
inline int32_t Sg2ExStAdpcmQuit();                     // 0x4001ECB8 -- no args
inline int32_t Sg2ExStAdpcmSlotMalloc(int32_t count);  // KERNEL 0x4001ECD8
inline int32_t
Sg2ExStAdpcmSlotReserv(int32_t flag,
                       int32_t count);       // 0x4001ECF8 -- a0 is a FLAG, a1 a COUNT; returns the count reserved
inline std::int32_t Sg2ExStAdpcmSlotFree();  // 0x4001EDA8: NO args; returns slots freed
inline void Sg2ExStAdpcmWorkClear(int32_t work, int32_t value);  // KERNEL 0x4001EE18
inline int32_t Sg2ExStAdpcmAllocVoices(int32_t work);  // KERNEL 0x4001EE60 -- unnamed local, the voice allocator
inline int32_t Sg2ExStAdpcmOpenFake(int32_t work);     // 0x4001F0F8 (NOT 0x4001F13C -- interior)
inline int32_t Sg2ExStAdpcmOpen(int32_t work, int32_t src, int32_t a2, int32_t a3, int32_t t0,
                                int32_t t1);                           // 0x4001F180 -- SIX args
inline int32_t Sg2ExStAdpcmSetFd(int32_t work, int32_t fd);            // 0x4001F2E0 -> +0x2D8
inline int32_t Sg2ExStAdpcmGetFd(int32_t work);                        // 0x4001F2F0 <- +0x2D8
inline int32_t Sg2ExStAdpcmSetLsn(int32_t work, int32_t lsn);          // 0x4001F2F8 -> +0x2D8 (same cell)
inline int32_t Sg2ExStAdpcmGetLsn(int32_t work);                       // 0x4001F308 <- +0x2D8 (same cell)
inline int32_t Sg2ExStAdpcmGetTargetLsn(int32_t work);                 // 0x4001F310 -- computed
inline int32_t Sg2ExStAdpcmSetUserParam(int32_t work, int32_t param);  // 0x4001F328 -> +0x2DC
inline int32_t Sg2ExStAdpcmGetUserParam(int32_t work);                 // 0x4001F338 <- +0x2DC
inline int32_t Sg2ExStAdpcmApplyTrackVolume(int32_t work, int32_t voiceBit,
                                            int32_t trk);             // KERNEL 0x4001F340 -- unnamed local
inline int32_t Sg2ExStAdpcmVolumePercent(int32_t work, int32_t pct);  // 0x4001F448
inline int32_t Sg2ExStAdpcmTrkVolumeDirect(int32_t work, int32_t trk, int32_t volL,
                                           int32_t volR);  // 0x4001F500 -- FOUR args
inline int32_t Sg2ExStAdpcmTrkVolumePercent(int32_t work, int32_t trk, int32_t volL,
                                            int32_t volR);  // 0x4001F628 -- FOUR args
inline int32_t Sg2ExStAdpcmTrkDspSw(int32_t work, int32_t trk,
                                    int32_t sw);  // 0x4001F6C8 -- a0 is the WORK POINTER; int32 status
inline int32_t Sg2ExStAdpcmPitchPercent(int32_t work, int32_t pct);                 // 0x4001F8A8
inline int32_t Sg2ExStAdpcmPlay(int32_t work);                                      // 0x4001F908
inline int32_t Sg2ExStAdpcmPause(int32_t work);                                     // 0x4001F980
inline int32_t Sg2ExStAdpcmCont(int32_t work);                                      // 0x4001F9C8
inline int32_t Sg2ExStAdpcmStop(int32_t work);                                      // 0x4001F9F0
inline int32_t Sg2ExStAdpcmIopReadAdr(int32_t work, int32_t n);                     // KERNEL 0x4001FA70
inline void Sg2ExStAdpcmSetOutputMode(int32_t work, int32_t mode);                  // 0x4001FAD8 -- mode is a GLOBAL
inline int32_t Sg2ExStAdpcmLoopSecNum(int32_t work, int32_t* out0, int32_t* out1);  // 0x4001FB08 -- THREE args, two OUT
inline int32_t Sg2ExStAdpcmGetBuffer(int32_t work, int32_t* out0, int32_t* out1, int32_t* out2,
                                     int32_t* out3);  // 0x4001FB20 -- FIVE args, four OUT
inline void Sg2ExStAdpcmSetSignal(int32_t callback);  // 0x4001FB48 -- ONE arg, a GLOBAL fn ptr
struct Sg2ExStAdpcmWork;
inline void Sg2ExStAdpcmPushCommand(Sg2ExStAdpcmWork* obj, int32_t kind, int32_t v1, int32_t v2);  // 0x4001FB58

inline int32_t Sg2ExStAdpcmPreLoad(int32_t work);  // KERNEL 0x40020030
inline int32_t Sg2ExStAdpcmClose(int32_t work);    // 0x400200C0
inline void Sg2ExStAdpcmTickProc(Sg2ExStAdpcmWork* obj);
inline int32_t Sg2StAdpcmOpen(int32_t cfg);     // 0x4002C028 -- ONE arg, a STRUCT PTR; packs command 24
inline int32_t Sg2StAdpcmClose(int32_t voice);  // 0x4002C0B0 -- command 25
inline int32_t Sg2StAdpcmSetVolume(uint64_t voiceMask, int32_t volL, int32_t volR);  // 0x4002C0E0 -- command 26
inline int32_t Sg2StAdpcmSetPitch(uint64_t voiceMask, int32_t pitch);                // 0x4002C158 -- command 27
inline int32_t Sg2StAdpcmPlay(uint64_t voiceMask);                                   // 0x4002C1C0 -- command 28
inline int32_t Sg2StAdpcmStop(uint64_t voiceMask);                                   // 0x4002C210 -- command 29
inline int32_t Sg2StAdpcmIopReadAdr(int32_t id);                                     // KERNEL 0x4002C260
inline int32_t Sg2StAdpcmInit();                                                     // 0x4002C278 -- command 22
inline int32_t Sg2StAdpcmQuit();                                                     // 0x4002C2A8 -- command 23
inline int32_t Sg2ExPcmInputOpenDoubleBuffer(int32_t param1, int32_t size,
                                             int32_t param3);  // 0x4002DC28: THREE args, tail-jumps 0x4002DAD0
inline int32_t
Sg2ExPcmInputOpen(int32_t param1,
                  int32_t cfg);  // 0x4002DC60: a1 is a STRUCT PTR; tail-jumps 0x4002DAD0 with EIGHT int args
inline void Sg2ExPcmInputClose(int32_t id);
inline void Sg2ExPcmInputCtrl(int32_t id, int32_t flags);  // KERNEL 0x4002DD60
inline int32_t Sg2ExPcmInputGetLipFrame(int32_t id);
inline int32_t Sg2ExPcmInputGetRealPlayFrameCount(int32_t id);
inline void Sg2ExPcmInputSetVol(int32_t id, int32_t vol);
inline void Sg2ExPcmInputSetPan(int32_t id, int32_t pan);
inline void Sg2ExPcmInputSetPhase(int32_t id, int32_t phaseL,
                                  int32_t phaseR);                     // 0x4002DF60: THREE args (a2 read at 4002df8c)
inline void Sg2ExPcmInputSetOutputMode(int32_t id, int32_t mode);      // 0x4002DFB0 -> record +0x1A8
inline void Sg2ExPcmInputAutoFilterInit(int32_t bank, int32_t index);  // 0x4002DFD8: TWO args (a1 forwarded)
inline void Sg2ExPcmInputSetAutoFilterDirect(int32_t bank, int32_t index, int32_t ms, int32_t mode, float freq,
                                             float q);  // 0x4002E020: SIX args (4 GPR + 2 FP)
inline int32_t Sg2ExPcmInputSetAutoFilter(int32_t bank, int32_t seq,
                                          int32_t idx);  // 0x4002E110: THREE args, int32 status
inline void Sg2ExPcmInputAutoFilterCtrl(int32_t bank, int32_t chan, int32_t value);  // 0x4002E1A0: THREE args
inline int32_t Sg2ExPcmOutputOpen(int32_t iopAddr, int32_t pcmBuf,
                                  int32_t size);  // 0x4002E1E0: THREE args (MovieInit agrees)
inline int32_t Sg2ExPcmOutputClose();             // 0x4002E2C0 -- ZERO args (a0 written at 4002e2d8), int32 status
inline int32_t Sg2ExPcmOutputBufferClear();       // 0x4002E320 -- NO argument (a0 clobbered at 4002e324)
inline void Sg2ExPcmOutputSetVol(int32_t arg0, int32_t arg1);  // 0x4002E398 thunk -> Sg2RemoteSend(34,...)
inline int32_t Sg2ExPcmOutputSetEffect(int32_t enable);  // 0x4002E3B0 -- ONE arg, tail-call thunk to Sg2StPcmSetEffect
inline void Sg2ExPcmOutputSetOutputMode(int32_t mode);   // 0x4002E3C8 -- ONE arg, writes block +0x00
inline void Sg2ExPcmOutputCtrl(int32_t flags);           // KERNEL 0x4002E3D8 -- ONE arg, the flags word
inline int32_t Sg2ExPcmOutputGetLipFrame();              // 0x4002E478 -- ZERO args, reads block +0x18
inline void Sg2ExPcmOutputAutoFilterInit(int32_t id);    // 0x4002E488: ONE arg (a1 = a0)
inline void Sg2ExPcmOutputSetAutoFilterDirect(int32_t index, int32_t ms, int32_t mode, float freq,
                                              float q);                // 0x4002E4A8: FIVE args (3 GPR + 2 FP)
inline int32_t Sg2ExPcmOutputSetAutoFilter(int32_t seq, int32_t idx);  // 0x4002E570: a0 is the blob PTR; int32 status
inline void Sg2ExPcmOutputAutoFilterCtrl(int32_t /*id*/, int32_t /*cmd*/);
inline int32_t Sg2ExPcmCheckAutoFilterSeq(const std::uint8_t* seq);  // KERNEL 0x4002E608
inline void Sg2ExPcmTickProc();
inline void Sg2ExPcmSetSignal(int32_t callback);           // 0x4002E6E0 -- a CODE address, not a value
inline int32_t Sg2ExPcmInit();                             // 0x4002E6F0 -- NO args, int32 0
inline int32_t Sg2StPcmStart(int32_t arg0, int32_t arg1);  // TWO args, Sg2RemoteSend(32,...), returns 0
inline int32_t Sg2StPcmStop();
inline int32_t Sg2StPcmSetVolume(int32_t vol, int32_t p2);  // 0x4002F0F8 -- TWO args, Sg2RemoteSend(34,...), returns 0
inline int32_t Sg2StPcmSetEffect(int32_t enable);           // 0x4002F128 -- ONE arg, Sg2RemoteSend(35,...), returns 0
inline int32_t Sg2StPcmIopTransOffset();
inline int32_t Sg2StPcmInit();  // 0x4002F170 -- ZERO args, Sg2RemoteSend(30,0,0,0)
inline void Sg2StPcmQuit();
}  // namespace kernel
namespace kernel {
namespace ios {
inline std::int32_t Shock_Request(std::int32_t padData, std::int32_t seId, std::uint32_t patternWord, std::int32_t seq,
                                  std::int32_t flags);  // KERNEL 0x400075B0
inline void Shock_SetMotor(int motorA, int motorB, uint8_t* rampingState);
inline void all_soundoff(int32_t classIdx);  // 0x40020518
inline void all_soundpause(int32_t classIdx,
                           int32_t pause);  // 0x400205C8 -- TWO args (a1 set in the jal delay slot at 0x40021554)
inline void all_soundmute(int32_t classIdx, int32_t muteFlag);  // 0x40020650
}  // namespace ios
}  // namespace kernel
namespace kernel {
namespace platform {
inline void* alignedMalloc(size_t size, size_t align);
inline void alignedFree(void* ptr);
inline int sceScfGetLanguage();
inline int sceScfGetAspect();
inline int sceScfGetDateNotation();
inline int sceScfGetTimeNotation();
inline int sceScfGetTimeZone();
inline int sceScfGetSummerTime();
inline void sceScfGetLocalTimefromRTC(void* clockPtr);
inline void sceScfGetGMTfromRTC(void* clockPtr);
inline int sceScfGetSpdif();
inline void sceScfSetT10kConfig(const void* config);  // RETAIL 0x400346F0 -- a POINTER
inline KernelPlatform& getKernelPlatform();
inline int displaymode();
inline int systemConfLang();
inline int getSoundMode();
inline void soundSetTickMode(int mode);
inline void soundDspEffectSetDepth(int depth);
inline void schedAdpcmFunc(void* func);
inline void schedAdpcmTickProc();
inline int isysGetLinkMax();
inline int iosClock();
inline uint64_t iosGetTCountExtension();
inline void set_nowloadingflag(int flag);
inline void drawNowLoadingIndicator();
}  // namespace platform
}  // namespace kernel

// ================= ACCESSORS & NON-MAP HELPER DEFINITIONS =================
namespace kernel {
inline ThreadSystem& getThreadSystem() {
    static ThreadSystem ts;
    return ts;
}

// Host spelling of the EE-kernel WaitSema / SignalSema imports (sect 65521) that ported bodies
// call by relocation name: they forward to the system-thread seam (thread/ee_thread_backend.h),
// where a wait on a zero count blocks the calling EE thread. Not the isysObj* pair (isys.h).
inline void iosWaitSema(int32_t semaId) {
    getThreadSystem().WaitSema(semaId);
}

inline void iosSignalSema(int32_t semaId) {
    getThreadSystem().SignalSema(semaId);
}

}  // namespace kernel -- closed so the declaration below lands where the DEFINITION lives

namespace gamecore {
extern int DldSysUndefSymbol;
}

namespace kernel {

inline SinCosTable& sinCosTable() {
    static SinCosTable t;
    return t;
}

// Global matrix state (in original: VU0 registers + memory at GL context)
inline IosMatrixState& getMatrixState() {
    static IosMatrixState state = {};
    return state;
}

// VU0 4x4 matrix multiply (vmula/vmadd/vmadd/vmadd pattern, row-major)
// Used by iosMulCurrentMatrixR (0x4000C4A0) and iosMulCurrentMatrixL (0x4000C508)
inline void mat4Multiply(Mat4& out, const Mat4& a, const Mat4& b) {
    Mat4 tmp;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            tmp.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
        }
    }
    out = tmp;
}

inline McSystem& getMcSystem() {
    static McSystem mc;
    return mc;
}

inline QuatState& getQuatState() {
    static QuatState state = {{}, -1};  // stack in .bss; stackPtr .data 0x400350F0 = -1
    return state;
}

// VU0 normalize pattern (vmul+vaddbc+vrsqrt+vmulq)
// Used by SetQuaternionByAxisRotate (0x4000F8B8) and others
inline void quatNormalize(float* q) {
    float len = ::vu0::ps2_sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (len > 0.0f) {
        float inv = ::vu0::ps2_div(1.0f, len);
        q[0] *= inv;
        q[1] *= inv;
        q[2] *= inv;
        q[3] *= inv;
    }
}

// VU0 quaternion multiply pattern (vopmula/vopmsub + vmulbc.w + vadd)
// Used by MultiCurrentQuaternion (0x4000F518), DivQuaternion (0x4000FA40)
inline void quatMul(float* out, const float* a, const float* b) {
    out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

inline DCSystem& getDCSystem() {
    static DCSystem sys;
    return sys;
}

// Get the current DC viewport for bgfx rendering
inline const DisplayContext& getCurrentDisplayContext() {
    auto& sys = getDCSystem();
    return sys.contexts[sys.currentDC];
}

inline DLState& getDLState() {
    static DLState s;
    return s;
}

inline std::vector<TexTransferRequest>& getTexTransferQueue() {
    static std::vector<TexTransferRequest> q;
    return q;
}

inline GSState& getGSState() {
    static GSState s;
    return s;
}

// Replaces gsBox (0x400167F0): draw filled rectangle
inline void gsBox(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t z) {
    getGSState().queuedRects.push_back({x1, y1, x2, y2, color, z, true});
}

// Replaces gsBox2 (PREVIEW 0x40016C38): filled rect variant (same queue)
inline void gsBox2(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t z) {
    getGSState().queuedRects.push_back({x1, y1, x2, y2, color, z, true});
}

// Replaces gsBoxLine (0x400171D8): rectangle outline
inline void gsBoxLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color, int32_t z) {
    getGSState().queuedRects.push_back({x1, y1, x2, y2, color, z, false});
}

// Flush queued rects — called by rendering backend at frame end
// PS2: gsBox builds SPRITE primitives, submitted to GS via DMA
// PC: render all queued rects as screen-space quads via bgfx transient buffers
inline void gsFlushRects(bgfx::ProgramHandle colorProg, bgfx::ViewId viewId = 2) {
    auto& gs = getGSState();
    if (gs.queuedRects.empty())
        return;
    if (!bgfx::isValid(colorProg))
        return;

    // Each rect = 2 triangles = 6 vertices
    // PS2 coords: 4096 scale (12.4 fixed point), origin at center
    // bgfx NDC: [-1, 1] with Y flipped
    const size_t rectCount = gs.queuedRects.size();
    const size_t vertexCount = rectCount * 6;

    if (vertexCount > bgfx::getAvailTransientVertexBuffer(vertexCount, render::Vertex::layout)) {
        gs.queuedRects.clear();
        return;  // Not enough transient buffer space
    }

    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, vertexCount, render::Vertex::layout);
    auto* verts = reinterpret_cast<render::Vertex*>(tvb.data);

    const float halfW = static_cast<float>(gs.screenWidth) * 0.5f;
    const float halfH = static_cast<float>(gs.screenHeight) * 0.5f;

    size_t idx = 0;
    for (const auto& rect : gs.queuedRects) {
        float x1 = ::vu0::ps2_div((rect.x1 / 16.0f), halfW);
        float y1 = ::vu0::ps2_div(-(rect.y1 / 16.0f), halfH);  // flip Y
        float x2 = ::vu0::ps2_div((rect.x2 / 16.0f), halfW);
        float y2 = ::vu0::ps2_div(-(rect.y2 / 16.0f), halfH);

        // PS2 color: RGBA with A=0-128. CLAMP the doubling: 0x80 is GS-opaque and 128*2 == 256,
        // which wrapped to 0 in the uint8_t and made every fully opaque rect invisible.
        uint8_t r = (rect.color >> 0) & 0xFF;
        uint8_t g = (rect.color >> 8) & 0xFF;
        uint8_t b = (rect.color >> 16) & 0xFF;
        uint8_t a = static_cast<uint8_t>(std::min(static_cast<int>((rect.color >> 24) & 0xFF) * 2, 255));

        uint32_t abgr = (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);

        // Two triangles: (x1,y1), (x2,y1), (x2,y2) and (x1,y1), (x2,y2), (x1,y2)
        // render::Vertex layout is flat: {x,y,z, nx,ny,nz, u,v, color} (color last).
        verts[idx++] = {x1, y1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, abgr};
        verts[idx++] = {x2, y1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, abgr};
        verts[idx++] = {x2, y2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, abgr};
        verts[idx++] = {x1, y1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, abgr};
        verts[idx++] = {x2, y2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, abgr};
        verts[idx++] = {x1, y2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, abgr};
    }

    // Submit to bgfx
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                   BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA));
    AOM_DBG_DRAW(viewId, 0, idx);
    bgfx::submit(viewId, colorProg);

    gs.queuedRects.clear();
}

inline std::vector<BlitRequest>& getBlitQueue() {
    static std::vector<BlitRequest> q;
    return q;
}

// Host equivalent of iosCopyFrameBuffer (RETAIL KERNEL 0x40015300)
// It textures the draw buffer onto the display buffer: FRAME_1 FBP 0, FBW dispW / 64,
// PSMCT24 (0x40015344..400153ec), and SCISSOR_1 0..dispW-1 x 0..dispH-1 (0x4001535C..400153FC).
inline void iosCopyFrameBuffer() {
    const uint64_t w = static_cast<uint64_t>(static_cast<uint32_t>(getDispScreenWidth()));
    const uint64_t h = static_cast<uint64_t>(static_cast<uint32_t>(getDispScreenHeight()));
    const uint64_t frame = (((w >> 6) & 0x3F) << 16) | 0x01000000ull;
    const uint64_t scissor = ((w - 1) << 16) | ((h - 1) << 48);
    if (::render::g_gsFrameCopyHook)
        ::render::g_gsFrameCopyHook(frame, scissor);
}

inline FontSystem& getFontSystem() {
    static FontSystem fs;
    return fs;
}

// Host RTC: the console's clock reads back as sceCdCLOCK (stat, sec, min, hour, pad, day, month,
// 2-digit year), BCD, in Japan time (UTC+9), the zone libscf's -540 minute offset undoes.
inline int32_t sceCdReadClock(uint8_t* clockBuffer) {
    if (!clockBuffer)
        return 0;
    const std::time_t jst = std::time(nullptr) + 9 * 3600;
    std::tm t{};
#ifdef _WIN32
    gmtime_s(&t, &jst);
#else
    gmtime_r(&jst, &t);
#endif
    auto bcd = [](int v) { return static_cast<uint8_t>(((v / 10) << 4) | (v % 10)); };
    clockBuffer[0] = 0;
    clockBuffer[1] = bcd(t.tm_sec);
    clockBuffer[2] = bcd(t.tm_min);
    clockBuffer[3] = bcd(t.tm_hour);
    clockBuffer[4] = 0;
    clockBuffer[5] = bcd(t.tm_mday);
    clockBuffer[6] = bcd(t.tm_mon + 1);
    clockBuffer[7] = bcd(t.tm_year % 100);
    return 1;
}

inline IsysObjManager& getIsysManager() {
    static IsysObjManager mgr;
    return mgr;
}

// Replaces isysAddGroupWithLinkParam (0x40018AD0):
// Exact port of isysAddGroupWithLinkParam (PREVIEW KERNEL 0x40018ad0)
inline int32_t isysAddGroupWithLinkParam(int32_t objPtr, int32_t groupId, int /*caller*/, int32_t linkParam) {
    auto& mgr = getIsysManager();
    groupId = mgr.resolveGroupIndex(groupId);  // address- or index-keyed -> stable slot
    uint16_t idx = mgr.allocNode();
    if (idx == 0)
        return 0;  // sltu v0,zero,s0 with s0 == 0
    mgr.nodes[idx].objDataPtr = objPtr;
    mgr.nodes[idx].groupSlot = static_cast<int16_t>(groupId + 1);  // sw s2,4(s0)
    mgr.nodes[idx].linkParam = linkParam;                          // sw s4,8(s0)
    // 0x40018BC8 reads the group's LAST link (header +2) and 0x40018C00 splices the node AFTER it
    // (0x40018700 with a2 = 1): the binary APPENDS.  The host header keeps a count at +2, so the
    // tail is found by walking the chain.
    uint16_t last = 0;
    for (uint16_t i = mgr.groups[groupId].firstLink; i != 0 && i < ISYS_MAX_NODES; i = mgr.nodes[i].nextLink)
        last = i;
    mgr.nodes[idx].nextLink = 0;
    mgr.nodes[idx].prevLink = static_cast<int16_t>(last);
    if (last != 0)
        mgr.nodes[last].nextLink = idx;
    else
        mgr.groups[groupId].firstLink = idx;
    mgr.groups[groupId].count++;
    return 1;  // sltu v0,zero,s0 with s0 != 0
}

inline void registerExportedSymbol(const char* name, uint32_t residentAddr) {
    xff2sym::registerResolvedSymbolByName(name, residentAddr);
}

inline int isysGroupCollect(int32_t groupId, int32_t* out, int maxN) {
    auto& mgr = getIsysManager();
    groupId = mgr.resolveGroupIndex(groupId);
    uint16_t idx = mgr.groups[groupId].firstLink;
    int n = 0, guard = 0;
    while (idx != 0 && idx < ISYS_MAX_NODES && guard++ < ISYS_MAX_NODES) {
        auto& node = mgr.nodes[idx];
        if (node.deleteFlag == 0 && (isysObjFlags(node.objDataPtr) & 1) == 0) {
            if (out && n < maxN)
                out[n] = node.objDataPtr;
            ++n;
        }
        idx = node.nextLink;
    }
    return n;
}

inline int32_t& soundRevMode() {
    static int32_t mode = 0;
    return mode;
}

inline Sg2HardwareState& getSg2Hardware() {
    static Sg2HardwareState hw;
    return hw;
}

inline Sg2VabSystem& getSg2VabSystem() {
    static Sg2VabSystem sys;
    return sys;
}

inline Sg2VoiceSystem& getSg2VoiceSystem() {
    static Sg2VoiceSystem sys;
    return sys;
}

inline Sg2SepSystem& getSg2SepSystem() {
    static Sg2SepSystem sys;
    return sys;
}

inline Sg2SmfpSystem& getSg2SmfpSystem() {
    static Sg2SmfpSystem sys;
    return sys;
}

inline Sg2ModSystem& getSg2ModSystem() {
    static Sg2ModSystem sys;
    return sys;
}

inline Sg2StPcmSystem& getSg2StPcmSystem() {
    static Sg2StPcmSystem sys;
    return sys;
}

inline SubMsgFifo& getSubMsgFifo() {
    static SubMsgFifo f;
    return f;
}

}  // namespace kernel

namespace kernel {
namespace platform {
inline void* alignedMalloc(size_t size, size_t align) {
    if (align < sizeof(void*))
        align = sizeof(void*);
#ifdef _MSC_VER
    return _aligned_malloc(size, align);
#else
    return aligned_alloc(align, (size + align - 1) & ~(align - 1));
#endif
}

inline void alignedFree(void* ptr) {
#ifdef _MSC_VER
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

inline KernelPlatform& getKernelPlatform() {
    static KernelPlatform instance;
    return instance;
}

// Host equivalent of displaymode (RETAIL KERNEL 0x400354A4), a data cell the binary reads directly
inline int displaymode() {
    return getKernelPlatform().vintr.displayMode;
}

// Host equivalent of systemConfLang (RETAIL KERNEL 0x400354D0), the data cell bootSchedulerThread fills
inline int systemConfLang() {
    return ::systemConfLang();
}

}  // namespace platform

// KERNEL .data word setSoundMode writes (2 or 1); the binary gives it no symbol.
inline std::int32_t& soundOutputMode =
    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::kernel::soundOutputMode));

namespace platform {

// Exact port of getSoundMode (RETAIL KERNEL 0x4001EFC0)
// UPGRADED: mods -- getSoundMode is hookable
inline int getSoundMode() {
    AOM_MOD_HOOK(getSoundMode);
    return ::kernel::soundOutputMode == 1 ? 1 : 0;
}

// Exact port of soundSetTickMode (RETAIL KERNEL 0x4001EF18)
// UPGRADED: mods -- soundSetTickMode is hookable
// UNRECOVERABLE: whether it returns Sg2CtrlSetTickMode's value; `j Sg2CtrlSetTickMode` compiles the
//   same either way. CHOICE: void, the declaration the sole caller (st_gameflow) already uses.
inline void soundSetTickMode(int mode) {
    AOM_MOD_HOOK(soundSetTickMode, mode);
    ::kernel::Sg2CtrlSetTickMode(mode);
}

// Exact port of soundDspEffectSetDepth (RETAIL KERNEL 0x4001EDC0)
// UPGRADED: mods -- soundDspEffectSetDepth is hookable
inline void soundDspEffectSetDepth(int depth) {
    AOM_MOD_HOOK(soundDspEffectSetDepth, depth);
    const std::int16_t d = static_cast<std::int16_t>(depth);
    ::kernel::Sg2DspEffectSetDepth(0, d);
    ::kernel::Sg2DspEffectSetDepth(1, d);
    ::kernel::Sg2DspEffectChange(0);
    ::kernel::Sg2DspEffectChange(1);
}

inline void schedAdpcmFunc(void* func) {
    getKernelPlatform().sg2.adpcmFunc = func;
}

// See the block above: schedAdpcmTickProc is the DATA cell at retail 400354ac, not a function.
// PC: Call stored ADPCM callback if queue has data (actual decode handled by SDL_mixer)
inline void schedAdpcmTickProc() {
    getKernelPlatform().sg2.tick();
}

inline int iosClock() {
    return getKernelPlatform().timer.getClock();
}

}  // namespace platform
}  // namespace kernel
