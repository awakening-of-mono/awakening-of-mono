// KERNEL subsystem tests — verifies each ported function produces correct output.
// Separate executable: build with `cmake --build build --target test_kernel`
// Run: build/Debug/test_kernel.exe

#include <cstdio>
#include <cmath>
#include <cstring>
#include <cassert>

// The KERNEL umbrella, in the order the game TU sees it.
#include "../src/kernel/kernel.h"
#include "../src/kernel/memory/module_data_backend.h"
#include "../src/kernel/memory/ps2_memory.h"
#include "../src/kernel/memory/host_map_backend.h"
#include "../src/kernel/math/quat.h"
#include "../src/kernel/math/mat.h"
#include "../src/kernel/math/vec.h"
#include "../src/kernel/math/ee_intrinsics.h"
#include "../src/kernel/math/vu0_intrinsics.h"
#include "../src/kernel/io/file_backend.h"
#include "../src/kernel/ui/font_backend.h"
#include "../src/kernel/debug/crash_handler.h"

#include <cstdarg>
#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <string>
#include <imgui.h>
#include <imgui_internal.h>
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include <miniz/miniz.h>
#include "../src/kernel/platform/mod_lua_backend.h"
#include "../src/kernel/platform/mod_data_lua_backend.h"
#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

// ==========================================
// Link boundary of a KERNEL-only executable
// ==========================================
// The game defines these in src/link/ (link_globals.cpp, bridges/kernel_seams.h,
// bridges/aomcc_dispatch.h), which drag in MANAGER. This executable loads no MANAGER, so no
// MANAGER code word can be installed: every jalr seam aborts if reached, so a test that strays
// into MANAGER fails loudly instead of being silently stubbed.
[[noreturn]] static void seamReached(const char* seam, std::uint32_t word) {
    std::fprintf(stderr, "test_kernel: %s reached with word 0x%08x -- MANAGER is not linked\n",
                 seam, static_cast<unsigned>(word));
    std::abort();
}
extern "C" void aomcc_adpcmTickProc(std::uint32_t w) { seamReached("aomcc_adpcmTickProc", w); }
extern "C" void aomcc_pcmTickProc(std::uint32_t w) { seamReached("aomcc_pcmTickProc", w); }
extern "C" void aomcc_schedAdpcmTickProc(std::uint32_t w) { seamReached("aomcc_schedAdpcmTickProc", w); }
extern "C" void aomcc_sg2CtrlTickProc(std::uint32_t w) { seamReached("aomcc_sg2CtrlTickProc", w); }
extern "C" void aomcc_pcmSignalCallback(std::uint32_t w, std::int32_t, std::int32_t,
                                        std::int32_t, std::int32_t) {
    seamReached("aomcc_pcmSignalCallback", w);
}
extern "C" int32_t aomcc_letter_execLetterTypeHook(uint32_t w, int32_t, int32_t) {
    seamReached("aomcc_letter_execLetterTypeHook", w);
}
extern "C" void aomcc_shockListFree(std::uint32_t w, std::uint8_t*, std::uint32_t) {
    seamReached("aomcc_shockListFree", w);
}
extern "C" void aomcc_shockDecodeHook(std::uint32_t w, std::uint8_t*, std::uint32_t) {
    seamReached("aomcc_shockDecodeHook", w);
}
// Same as the game's bridge for any word outside MANAGER: not a MANAGER entry.
extern "C" void (*aomcc_ee_resolveManagerThreadEntry(std::uint32_t))() { return nullptr; }
// The game's bridge invalidates the host mesh cache; this executable has none.
extern "C" void aomcc_heapBlockFreed(uint32_t, uint32_t) {}
// Boot-ELF loader console, as link_globals.cpp routes it.
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...) {
    if (fmt == nullptr) return -1;
    va_list ap;
    va_start(ap, fmt);
    const int32_t n = std::vprintf(fmt, ap);
    va_end(ap);
    return n;
}
extern "C" int32_t LoaderSysFWrite(int32_t fd, const void*, int32_t) {
    seamReached("LoaderSysFWrite", static_cast<std::uint32_t>(fd));
}

static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

// One count per assertion: a TEST may hold several CHECKs.
#define TEST(name) do { printf("  %-50s ", name); } while(0)
#define PASS() do { tests_run++; tests_passed++; printf("[PASS]\n"); } while(0)
#define FAIL(msg) do { tests_run++; tests_failed++; printf("[FAIL] %s\n", msg); } while(0)
#define CHECK(cond, msg) do { if (cond) { PASS(); } else { FAIL(msg); } } while(0)
#define CHECK_FLOAT(a, b, eps, msg) CHECK(std::fabs((a)-(b)) < (eps), msg)

// ==========================================
// Math / Trig Tests
// ==========================================
void test_trig() {
    printf("\n=== Trig ===\n");
    using namespace kernel;

    TEST("iosGetSinf(0) == 0");
    CHECK_FLOAT(iosGetSinf(0.0f), 0.0f, 1e-6f, "sin(0) != 0");

    TEST("iosGetSinf(PI/2) == 1");
    CHECK_FLOAT(iosGetSinf(1.5707963f), 1.0f, 1e-5f, "sin(pi/2) != 1");

    TEST("iosGetCosf(0) == 1");
    CHECK_FLOAT(iosGetCosf(0.0f), 1.0f, 1e-6f, "cos(0) != 1");

    TEST("iosGetCosf(PI) == -1");
    CHECK_FLOAT(iosGetCosf(3.1415925f), -1.0f, 1e-5f, "cos(pi) != -1");

    // One quadword store at 0x40010F18: { cos, sin, 0, 0 }.
    float sc[4] = {9.0f, 9.0f, 9.0f, 9.0f};
    TEST("iosGetSinCosf(PI/4) -> {cos, sin, 0, 0}");
    iosGetSinCosf(sc, 0.7853981f);
    CHECK(std::fabs(sc[0] - 0.7071068f) < 1e-4f && std::fabs(sc[1] - 0.7071068f) < 1e-4f &&
          sc[2] == 0.0f && sc[3] == 0.0f, "sincos(pi/4) wrong");

    TEST("iosGetSinCosf(-PI/2) -> sin negative");
    iosGetSinCosf(sc, -1.5707963f);
    CHECK(std::fabs(sc[0]) < 1e-3f && std::fabs(sc[1] + 1.0f) < 1e-3f, "sincos(-pi/2) wrong");

    TEST("iosGetACosf(0) == PI/2");
    CHECK_FLOAT(iosGetACosf(0.0f), 1.5707963f, 1e-4f, "acos(0) != pi/2");

    TEST("iosGetATan2fExact(1,1) == PI/4");
    CHECK_FLOAT(iosGetATan2fExact(1.0f, 1.0f), 0.7853981f, 1e-4f, "atan2(1,1) != pi/4");

    TEST("iosPowf(2, 10) == 1024");
    CHECK_FLOAT(iosPowf(2.0f, 10.0f), 1024.0f, 0.1f, "pow(2,10) != 1024");

    TEST("iosFmodf(5.5, 2.0) == 1.5");
    CHECK_FLOAT(iosFmodf(5.5f, 2.0f), 1.5f, 1e-6f, "fmod wrong");

    TEST("iosAbsVector({-1,-2,-3,-4}) -> {1,2,3,4}");
    float vin[4] = {-1, -2, -3, -4};
    float vout[4];
    iosAbsVector(vout, vin);
    CHECK(vout[0]==1 && vout[1]==2 && vout[2]==3 && vout[3]==4, "abs wrong");

    TEST("InitTableSinCos + iosGetTableSin(0x4000) ~ 1.0");
    InitTableSinCos();
    float ts = iosGetTableSin(0x4000); // 0x4000 = quarter turn = pi/2
    CHECK_FLOAT(ts, 1.0f, 0.01f, "table sin(pi/2) not ~1");

    TEST("iosGetTableCos(0) ~ 1.0");
    float tc = iosGetTableCos(0);
    CHECK_FLOAT(tc, 1.0f, 0.01f, "table cos(0) not ~1");
}

// ==========================================
// Matrix Tests
// ==========================================
void test_matrix() {
    printf("\n=== Matrix ===\n");
    using namespace kernel;

    TEST("iosUnitMatrix -> identity diagonal");
    Mat4 m;
    iosUnitMatrix(m);
    CHECK(m.m[0][0]==1 && m.m[1][1]==1 && m.m[2][2]==1 && m.m[3][3]==1 &&
          m.m[0][1]==0 && m.m[1][0]==0, "not identity");

    TEST("Push/Pop current matrix preserves state");
    iosUnitCurrentMatrix();
    auto& s = getMatrixState();
    s.current.m[0][0] = 42.0f;
    iosPushCurrentMatrix();
    s.current.m[0][0] = 99.0f;
    iosPopCurrentMatrix();
    CHECK_FLOAT(s.current.m[0][0], 42.0f, 1e-6f, "push/pop broken");

    TEST("mat4Multiply identity * identity = identity");
    Mat4 a, b, c;
    iosUnitMatrix(a); iosUnitMatrix(b);
    mat4Multiply(c, a, b);
    CHECK(c.m[0][0]==1 && c.m[1][1]==1 && c.m[2][2]==1 && c.m[3][3]==1, "I*I != I");

    TEST("iosTransposeMatrix swaps off-diagonal");
    iosUnitMatrix(m);
    m.m[0][1] = 5.0f; m.m[1][0] = 0.0f;
    iosTransposeMatrix(m, m);   // out == in is well defined: all rows load before any store
    CHECK(m.m[1][0] == 5.0f && m.m[0][1] == 0.0f, "transpose wrong");

    TEST("iosInverseMatrixPerfect of identity = identity");
    Mat4 inv;
    iosUnitMatrix(m);
    iosInverseMatrixPerfect(inv, m);
    bool isId = true;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (std::fabs(inv.m[i][j] - (i == j ? 1.0f : 0.0f)) > 1e-5f) isId = false;
    CHECK(isId, "inverse of I wrong");

    TEST("iosScaleCurrentMatrix(2,3,4) scales rows");
    iosUnitCurrentMatrix();
    iosScaleCurrentMatrix(2.0f, 3.0f, 4.0f);
    CHECK_FLOAT(s.current.m[0][0], 2.0f, 1e-6f, "scale X wrong");
    CHECK_FLOAT(s.current.m[1][1], 3.0f, 1e-6f, "scale Y wrong");

    TEST("iosRotCurrentMatrixX(0) preserves identity");
    iosUnitCurrentMatrix();
    iosRotCurrentMatrixX(0.0f);
    CHECK_FLOAT(s.current.m[0][0], 1.0f, 1e-5f, "rotX(0) changed matrix");

    TEST("iosGetXDirXYZFromMatrix extracts row 0");
    iosUnitMatrix(m);
    m.m[0][0] = 7.0f;
    m.m[0][3] = 5.0f;
    float dir[4] = {9.0f, 9.0f, 9.0f, 9.0f};   // 0x4000D2A8 stores a full quadword
    iosGetXDirXYZFromMatrix(dir, m);
    CHECK(dir[0] == 7.0f && dir[1] == 0.0f && dir[2] == 0.0f && dir[3] == 0.0f,
          "X dir wrong (w must be forced to 0)");
}

// ==========================================
// Quaternion Tests
// ==========================================
void test_quaternion() {
    printf("\n=== Quaternion ===\n");
    using namespace kernel;

    using math::Quat;

    TEST("Identity quaternion = (0,0,0,1)");
    Quat id = Quat::identity();
    CHECK(id.x==0 && id.y==0 && id.z==0 && id.w==1, "not identity");

    TEST("Quat * identity = same quat");
    Quat q(0.1f, 0.2f, 0.3f, 0.9f);
    Quat r = q * Quat::identity();
    CHECK_FLOAT(r.x, q.x, 1e-5f, "mul by identity changed x");
    CHECK_FLOAT(r.w, q.w, 1e-5f, "mul by identity changed w");

    TEST("Quat normalized has length 1");
    Quat n = q.normalized();
    float len = std::sqrt(n.x*n.x + n.y*n.y + n.z*n.z + n.w*n.w);
    CHECK_FLOAT(len, 1.0f, 1e-5f, "normalized length != 1");

    TEST("Quat * conjugate ~ identity");
    Quat qn = q.normalized();
    Quat qc = qn.conjugate();
    Quat prod = qn * qc;
    CHECK_FLOAT(prod.w, 1.0f, 1e-4f, "q * conj(q) != identity");

    TEST("fromAxisAngle(Y, PI/2) rotates correctly");
    Quat yrot = Quat::fromAxisAngle(math::Vec3(0, 1, 0), 1.5707963f);
    CHECK_FLOAT(yrot.y, std::sin(0.7853981f), 1e-4f, "Y rot sin wrong");
    CHECK_FLOAT(yrot.w, std::cos(0.7853981f), 1e-4f, "Y rot cos wrong");

    TEST("QuatState push/pop preserves");
    auto& qs = getQuatState();
    float q1[4] = {0.1f, 0.2f, 0.3f, 0.9f};
    SetCurrentQuaternion(q1);
    PushQuaternion();
    float q2[4] = {0, 0, 0, 1};
    SetCurrentQuaternion(q2);
    PopQuaternion();
    float qout[4];
    auto& qst = getQuatState();
    std::memcpy(qout, qst.stack[qst.stackPtr], 16);
    CHECK_FLOAT(qout[0], 0.1f, 1e-5f, "push/pop quat broken");
}

// ==========================================
// Vector / Color Tests
// ==========================================
void test_vector_color() {
    printf("\n=== Vector / Color ===\n");
    using namespace kernel;

    TEST("iosFTOI0Vector truncates floats");
    float fv[4] = {1.9f, -2.1f, 3.7f, 0.0f};
    int32_t iv[4];
    iosFTOI0Vector(iv, fv);
    CHECK(iv[0]==1 && iv[1]==-2 && iv[2]==3 && iv[3]==0, "ftoi0 wrong");

    TEST("iosITOF15Vector divides by 32768");
    int32_t iv2[4] = {32768, 16384, 0, -32768};
    float fv2[4];
    iosITOF15Vector(fv2, iv2);
    CHECK_FLOAT(fv2[0], 1.0f, 1e-6f, "itof15 wrong");
    CHECK_FLOAT(fv2[1], 0.5f, 1e-6f, "itof15 wrong");

    TEST("iosFvecToICol packs RGBA bytes");
    float color[4] = {128.0f, 64.0f, 32.0f, 255.0f};
    uint32_t packed = iosFvecToICol(color);
    CHECK((packed & 0xFF) == 128, "R wrong");
    CHECK(((packed >> 8) & 0xFF) == 64, "G wrong");

    TEST("iosIColToFvec unpacks correctly");
    float unpacked[4];
    iosIColToFvec(unpacked, 0xFF804020); // R=0x20, G=0x40, B=0x80, A=0xFF
    CHECK_FLOAT(unpacked[0], 32.0f, 1e-6f, "unpack R wrong");
    CHECK_FLOAT(unpacked[3], 255.0f, 1e-6f, "unpack A wrong");

    TEST("iosCalcFColorToBrightness NTSC luminance");
    float rgb[4] = {1.0f, 1.0f, 1.0f, 0.0f};
    float bright = iosCalcFColorToBrightness(rgb);
    CHECK_FLOAT(bright, 1.0f, 0.01f, "white brightness != 1.0");

    TEST("iosIColAddVec saturates at 255");
    uint32_t result = iosIColAddVec(0x80808080, 0xC0C0C0C0);
    CHECK((result & 0xFF) == 255, "should saturate to 255");

    TEST("iosClampSW_AddMvec saturating add");
    int32_t a[4] = {INT32_MAX, 0, -1, 100};
    int32_t b[4] = {1, 5, -1, 200};
    int32_t c[4];
    iosClampSW_AddMvec(c, a, b);
    CHECK(c[0] == INT32_MAX, "should saturate at INT32_MAX");
    CHECK(c[1] == 5, "0+5 != 5");

    TEST("iosCubicBezier at t=0 returns P0");
    float ctrl[3] = {10.0f, 20.0f, 30.0f};
    CHECK_FLOAT(iosCubicBezier(ctrl, 0.0f), 10.0f, 1e-5f, "bezier(0) != P0");

    TEST("iosCubicBezier at t=1 returns P2");
    CHECK_FLOAT(iosCubicBezier(ctrl, 1.0f), 30.0f, 1e-5f, "bezier(1) != P2");

    TEST("iosFloatModulo(5.5, 2.0) == 1.5");
    CHECK_FLOAT(iosFloatModulo(5.5f, 2.0f), 1.5f, 1e-5f, "fmod wrong");

    TEST("IirInit zeros history, q and freq");
    IirState iir;
    std::memset(&iir, 0x7F, sizeof(iir));
    IirInit(&iir);
    CHECK(iir.inHist2 == 0 && iir.inHist1 == 0 && iir.outHist2 == 0 && iir.outHist1 == 0 && iir.q_factor == 0 &&
              iir.freq == 0,
          "IirInit left a cell set");

    // IirParam is not exercised: its jump table names three mode helpers that have no body yet
    // (remote.h), so odr-using it here is an LNK2019.
    TEST("IirFilter with b0=1, other taps 0 passes samples through");
    IirInit(&iir);
    iir.coeff_norm0 = 1.0f;
    iir.coeff_norm1 = iir.coeff_norm2 = iir.coeff_norm3 = iir.coeff_norm4 = 0.0f;
    float smp[5] = {1.0f, -2.0f, 3.0f, -4.0f, 0.0f};   // 4002f03c reads samples[count]
    IirFilter(&iir, 4, smp);
    CHECK(smp[0] == 1.0f && smp[1] == -2.0f && smp[2] == 3.0f && smp[3] == -4.0f,
          "pass-through filter changed samples");

    TEST("IirFilter saves last two inputs and outputs as history");
    CHECK(iir.inHist2 == 3.0f && iir.inHist1 == -4.0f && iir.outHist2 == 3.0f && iir.outHist1 == -4.0f,
          "history cells wrong");
}

// ==========================================
// ISys Object Manager Tests
// ==========================================
void test_isys() {
    printf("\n=== ISys ===\n");
    using namespace kernel;

    TEST("isysInitObjSystem creates pool");
    isysInitObjSystem();
    auto& mgr = getIsysManager();
    CHECK(mgr.initialized, "not initialized");

    TEST("isysInitGroup zeros header");
    isysInitGroup(0);
    CHECK(mgr.groups[0].count == 0, "group not zeroed");

    // isysGetLinkNum (0x40019EC8) is POOL-wide: 15000 minus the free-list length.
    const int32_t inUse0 = isysGetLinkNum();

    TEST("isysAddGroupWithLinkParam adds object");
    // The walk reads the object's flags and refcount, so it must be real, zeroed EE memory.
    void* objMem = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), 0x40, 16);
    std::memset(objMem, 0, 0x40);
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(objMem));
    CHECK(isysAddGroupWithLinkParam(obj, 0, 64, 16) == 1, "add returned 0");

    TEST("isysGroupGetObjNumForce(0) == 1 after add");
    CHECK(isysGroupGetObjNumForce(0) == 1, "group count != 1");

    TEST("isysGetLinkNum grows by one link node");
    CHECK(isysGetLinkNum() == inUse0 + 1, "pool in-use count did not grow by 1");

    TEST("isysGroupForFirst finds the object");
    int32_t first = isysGroupForFirst(0);
    CHECK(first == obj, "iteration did not return the object");

    TEST("isysGroupForExit doesn't crash");
    isysGroupForExit(first);
    PASS();

    TEST("isysDeleteGroupAllObj empties group");
    isysDeleteGroupAllObj(0);
    CHECK(isysGroupGetObjNumForce(0) == 0, "group not empty after delete all");

    // 0x40019338 only flags the node; isysDeleteObjManager frees it later.
    TEST("isysDeleteGroupAllObj keeps the link node allocated");
    CHECK(isysGetLinkNum() == inUse0 + 1, "link node freed by delete-all");
}

// ==========================================
// Letter System Tests
// ==========================================
void test_letter() {
    printf("\n=== Letter ===\n");
    using namespace kernel;

    // init_letter_manager ran in test_boot: 0x40033320 = rootPtn, *(0x400BD190) = root post.
    TEST("init_letter_manager seeded the partition cell and root post");
    CHECK(*reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(0x400354DCu)) == ::kernel::rootPtn &&
          *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(0x400B5650u)) != 0,
          "letter manager cells not set");

    TEST("create_letter_post returns an empty post");
    LetterPost* post = create_letter_post();
    CHECK(post != nullptr && get_total_letter_in_post(post) == 0 && post->head == 0 &&
          post->tail == 0, "post not empty");

    // A kind-0 (single receiver) type with no hooks; the store holds 4-byte PS2 words, so the
    // record lives in EE memory.
    LetterType* lt = reinterpret_cast<LetterType*>(
        iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), sizeof(LetterType), 16));
    std::memset(lt, 0, sizeof(LetterType));
    lt->kind = 0;
    lt->headerSize = 16;
    lt->contentsSize = 32;
    TEST("entry_new_letter_type registers the type");
    const int32_t typeIdx = entry_new_letter_type(lt);
    CHECK(typeIdx >= 0 && get_letter_type(typeIdx) == lt, "type not registered");

    TEST("create_letter lays out header/contents, not yet sendable");
    int32_t hdr = 0, cont = 0;
    Letter* letter = create_letter(&hdr, &cont, typeIdx, 0x1234, 0x5678);
    const uint32_t l32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(letter));
    CHECK(letter != nullptr && letter->refcount == 1 && letter->typeId == typeIdx &&
          letter->receiver == 0x1234 && letter->header == l32 + 0x30 &&
          letter->contents == letter->header + 16 &&
          hdr == static_cast<int32_t>(letter->header) &&
          cont == static_cast<int32_t>(letter->contents) &&
          is_init_letter_called(letter) == 0, "create_letter layout wrong");

    TEST("init_letter clears the slots and marks sendable");
    init_letter(letter, &hdr, &cont);
    CHECK(hdr == 0 && cont == 0 && is_init_letter_called(letter) == 1, "init_letter wrong");

    TEST("push_back_letter_in_post counts and refs the letter");
    push_back_letter_in_post(post, letter);
    CHECK(get_total_letter_in_post(post) == 1 && letter->refcount == 2, "push_back wrong");

    TEST("open + get_next returns the letter");
    open_letter_post(post);
    Letter* got = get_next_letter_in_post(post);
    CHECK(got == letter, "wrong letter");

    TEST("get_next returns null after last");
    Letter* end = get_next_letter_in_post(post);
    CHECK(end == nullptr, "should be null after last");
    close_letter_post(post);

    TEST("discard_all_letter_in_post resets post, drops ref");
    discard_all_letter_in_post(post);
    CHECK(get_total_letter_in_post(post) == 0 && post->head == 0 && post->tail == 0 &&
          letter->refcount == 1, "discard_all wrong");

    TEST("check_free_letter_post frees post, zeroes the slot");
    uint32_t slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(post));
    check_free_letter_post(&slot);
    CHECK(slot == 0, "slot not cleared");
}

// ==========================================
// Thread / SubThread Tests
// ==========================================
void test_thread() {
    printf("\n=== Thread ===\n");
    using namespace kernel;

    // test_boot ran iosInitThreadSystem. 0x4001A500 (the vscheduler) is an entry the host
    // resolves; the thread is created, never started.
    void* stack = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), 0x1000, 16);
    const uint32_t stack32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stack));
    auto cell = [](uint32_t a) { return reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a)); };

    TEST("iosCreateThread returns a record mapped by thread id");
    const int32_t rec = iosCreateThread(0x4001A500u, stack32, 0x1000, 5);
    const uint32_t r32 = static_cast<uint32_t>(rec);
    const int32_t id = rec ? *cell(r32 + 4u) : -1;
    CHECK(rec != 0 && id > 0 && *cell(0x400445E0u + static_cast<uint32_t>(id) * 4u) == rec,
          "bad thread record");

    TEST("iosCreateThread stores the priority at record+0x14");
    CHECK(rec != 0 && *cell(r32 + 0x14u) == 5, "priority cell wrong");

    // 0x400069A0: `sw zero,20(a0)` then `daddu v0,zero,zero` -- returns 0 and clears the cell.
    TEST("iosGetThreadPriority returns 0, clears record+0x14");
    CHECK(rec != 0 && iosGetThreadPriority(rec) == 0 && *cell(r32 + 0x14u) == 0,
          "iosGetThreadPriority wrong");
}

// ==========================================
// StrHash Tests
// ==========================================
void test_strhash() {
    printf("\n=== StrHash ===\n");
    using namespace kernel;

    TEST("MakeStrHashValue produces nonzero for non-empty string");
    uint32_t h = MakeStrHashValue("hello");
    CHECK(h != 0, "hash of 'hello' is 0");

    TEST("MakeStrHashValue(null) returns 0");
    CHECK(MakeStrHashValue(nullptr) == 0, "null hash != 0");

    TEST("Different strings produce different hashes");
    uint32_t h2 = MakeStrHashValue("world");
    CHECK(h != h2, "collision on 'hello' vs 'world'");

    TEST("CompareString16 equal blocks");
    uint8_t a[16] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    uint8_t b[16] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    CHECK(CompareString16(a, b) == 0, "equal blocks not equal");

    TEST("CompareString16 different blocks");
    b[7] = 99;
    CHECK(CompareString16(a, b) != 0, "different blocks appear equal");
}

// ==========================================
// Name registry: the two builds' export tables
// ==========================================
static const kernel::name_registry::ExportRow* findExport(kernel::name_registry::Build b, const char* name) {
    for (const auto& r : kernel::name_registry::exportRows(b))
        if (std::strcmp(r.name, name) == 0)
            return &r;
    return nullptr;
}

void test_name_registry() {
    printf("\n=== Name registry ===\n");
    namespace nr = kernel::name_registry;
    using nr::Build;

    TEST("existing handles keep their index (preview table unchanged)");
    CHECK(nr::kFunctionCount == 7079u && nr::kFunctions[nr::fn::gamecore::demo_op2_setHorseBridle].previewOrigin ==
                                             0x401665D8u,
          "preview entries moved");

    // Retail 0x4019A648 is AIDebug_GetAdvertisePauseFlag; preview 0x4019A648 is another function.
    const auto* ai = findExport(Build::Retail, "AIDebug_GetAdvertisePauseFlag");
    TEST("retail-only export resolves to an added entry at its retail origin");
    CHECK(ai && ai->function >= static_cast<int32_t>(nr::kFunctionCount) &&
              nr::kRetailSides[ai->function].origin == 0x4019A648u &&
              nr::functionAt(static_cast<uint32_t>(ai->function)).previewOrigin == 0u &&
              ai->value == nr::handleOf(static_cast<uint32_t>(ai->function)),
          "AIDebug_GetAdvertisePauseFlag is not an added retail entry");
    TEST("preview table does not export it");
    CHECK(findExport(Build::Preview, "AIDebug_GetAdvertisePauseFlag") == nullptr, "preview exports a retail-only name");
    TEST("functionOf(0x4019A648) is still the PREVIEW function there");
    CHECK(nr::functionOf(0x4019A648u) == nr::fn::gamecore::minoKiteFrameBody &&
              (ai == nullptr || nr::functionOf(0x4019A648u) != ai->function),
          "a retail origin decoded as a preview origin");
    TEST("an added entry's handle decodes to it");
    CHECK(ai && nr::functionOf(ai->value) == ai->function, "added handle out of range");

    const auto* ps = findExport(Build::Preview, "initstage");
    const auto* rs = findExport(Build::Retail, "initstage");
    TEST("a paired export names the same entry in both tables");
    CHECK(ps && rs && ps->function == rs->function && ps->xffAddr == 0x401879C0u && rs->xffAddr == 0x40194F70u &&
              ps->value == rs->value,
          "initstage differs between the tables");

    const auto* pk = findExport(Build::Preview, "sceCdReadClock");
    const auto* rk = findExport(Build::Retail, "sceCdReadClock");
    TEST("a name that changed module is two entries");
    CHECK(pk && rk && pk->module == nr::Module::Kernel && rk->module == nr::Module::Manager &&
              pk->function != rk->function,
          "sceCdReadClock entries");

    const auto* gfo = findExport(Build::Retail, "gameflowGameOver");
    TEST("a retail export joins the entry of its unexported preview twin");
    CHECK(gfo && gfo->function == nr::fn::gamecore::gameflowGameOver && gfo->xffAddr == 0x40118A30u &&
              findExport(Build::Preview, "gameflowGameOver") == nullptr,
          "gameflowGameOver");

    TEST("disc build: no SYSTEM.CNF is PREVIEW");
    std::string boot2;
    CHECK(nr::discBuild("aom-test-no-such-dir", boot2) == Build::Preview, "missing SYSTEM.CNF");

    const std::string dir = (std::filesystem::temp_directory_path() / "aom_test_kernel_systemcnf").string();
    std::filesystem::create_directories(dir);
    auto writeCnf = [&](const char* text) {
        std::FILE* f = std::fopen((dir + "/SYSTEM.CNF").c_str(), "wb");
        if (f) {
            std::fputs(text, f);
            std::fclose(f);
        }
    };
    writeCnf("BOOT2 = cdrom0:\\SCES_533.26;1\r\nVER = 1.00\r\nVMODE = PAL\r\n");
    TEST("disc build: SCES_533.26 is RETAIL");
    CHECK(nr::discBuild(dir, boot2) == Build::Retail && boot2 == "BOOT2 = cdrom0:\\SCES_533.26;1", "retail SYSTEM.CNF");
    writeCnf("BOOT2 = cdrom0:\\SCPS_150.97;1\r\nVER = 2.00\r\nVMODE = NTSC\r\n");
    TEST("disc build: SCPS_150.97 is PREVIEW");
    CHECK(nr::discBuild(dir, boot2) == Build::Preview, "preview SYSTEM.CNF");
    std::filesystem::remove_all(dir);
}

// ==========================================
// Memory Tests
// ==========================================
void test_memory() {
    printf("\n=== Memory ===\n");
    using namespace kernel;

    TEST("iosMallocAlign returns non-null");
    void* p = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), 1024, 16);
    CHECK(p != nullptr, "malloc returned null");

    TEST("iosMallocAlign alignment check");
    CHECK((reinterpret_cast<uintptr_t>(p) & 0xF) == 0, "not 16-aligned");

    TEST("iosFree doesn't crash");
    iosFree(p);
    PASS();

    TEST("iosGetMallocRootPtnRemainSize > 0");
    CHECK(iosGetMallocRootPtnRemainSize() > 0, "no memory remaining");
}

// ==========================================
// Font Tests
// ==========================================
void test_font() {
    printf("\n=== Font ===\n");
    using namespace kernel;

    // --- JIS index formula tests ---

    TEST("iosGetFontIDWithJIS(0x2121) = glyph 0 (first char)");
    CHECK(iosGetFontIDWithJIS(0x2121) == 0, "JIS 0x2121 != glyph 0");

    TEST("iosGetFontIDWithJIS(0x2122) = glyph 1");
    CHECK(iosGetFontIDWithJIS(0x2122) == 1, "JIS 0x2122 != glyph 1");

    TEST("iosGetFontIDWithJIS(0x217E) = glyph 93 (last col)");
    // 94 * 0x21 + 0x7E - 3135 = 94*33 + 126 - 3135 = 3102 + 126 - 3135 = 93
    CHECK(iosGetFontIDWithJIS(0x217E) == 93, "JIS 0x217E != glyph 93");

    TEST("iosGetFontIDWithJIS(0x2221) = glyph 94 (next row)");
    CHECK(iosGetFontIDWithJIS(0x2221) == 94, "JIS 0x2221 != glyph 94");

    TEST("iosGetFontIDWithEUC(0xA1A1) = glyph 0");
    // EUC: hi=0xA1-0x80=0x21, lo=0xA1-0x80=0x21 → same as JIS 0x2121
    CHECK(iosGetFontIDWithEUC(0xA1A1) == 0, "EUC 0xA1A1 != glyph 0");

    TEST("iosGetFontIDWithSJIS(0x8140) = glyph 0");
    // SJIS 0x8140 = JIS 0x2121 (first JIS character)
    CHECK(iosGetFontIDWithSJIS(0x8140) == 0, "SJIS 0x8140 != glyph 0");

    // --- Byte code reading ---

    TEST("iosGet2ByteCharCode little-endian");
    uint8_t bytes[2] = {0x34, 0x12};
    CHECK(iosGet2ByteCharCode(bytes) == 0x1234, "LE read wrong");

    TEST("iosGet2ByteCharCode {0x40, 0x81} = 0x8140 (SJIS first)");
    uint8_t sjis_first[2] = {0x40, 0x81};
    CHECK(iosGet2ByteCharCode(sjis_first) == 0x8140, "SJIS first char wrong");

    // --- Font slot registration and data retrieval ---

    TEST("iosGetDataSizeOfFont reads the KERNEL table at 0x40033328");
    CHECK(iosGetDataSizeOfFont(0) == *reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(0x400354E0u)) &&
              iosGetDataSizeOfFont(1) == *reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(0x400354E4u)),
          "size table read wrong");

    // Create test font data: slot 0 = 11×22 (ASCII), 4 glyphs
    static uint8_t testFontData[242 * 4]; // 4 glyphs × 242 bytes each
    // Fill glyph 0 with 0xAA, glyph 1 with 0xBB, glyph 2 with 0xCC, glyph 3 with 0xDD
    std::memset(testFontData + 242*0, 0xAA, 242);
    std::memset(testFontData + 242*1, 0xBB, 242);
    std::memset(testFontData + 242*2, 0xCC, 242);
    std::memset(testFontData + 242*3, 0xDD, 242);

    auto& fs = getFontSystem();
    fs.registerSlot(0, testFontData, 242 * 4, 11, 22);

    TEST("iosGetFontDataWithID(glyph 0) returns 0xAA data");
    const uint8_t* glyph0 = iosGetFontDataWithID(nullptr, 0, 0);
    CHECK(glyph0 != nullptr && glyph0[0] == 0xAA && glyph0[241] == 0xAA,
          "glyph 0 data wrong");

    TEST("iosGetFontDataWithID(glyph 1) returns 0xBB data");
    const uint8_t* glyph1 = iosGetFontDataWithID(nullptr, 1, 0);
    CHECK(glyph1 != nullptr && glyph1[0] == 0xBB, "glyph 1 data wrong");

    TEST("iosGetFontDataWithID(glyph 3) returns 0xDD data");
    const uint8_t* glyph3 = iosGetFontDataWithID(nullptr, 3, 0);
    CHECK(glyph3 != nullptr && glyph3[0] == 0xDD, "glyph 3 data wrong");

    TEST("iosGetFontDataWithID out-of-range returns null");
    const uint8_t* bad = iosGetFontDataWithID(nullptr, 999, 0);
    CHECK(bad == nullptr, "out-of-range glyph should be null");

    TEST("iosGetFontDataWithID copies to outBuffer");
    uint8_t outBuf[242] = {};
    iosGetFontDataWithID(outBuf, 0, 0);
    CHECK(outBuf[0] == 0xAA && outBuf[100] == 0xAA, "outBuffer copy wrong");

    // Register slot 1: 13×26 (JIS kanji), 2 glyphs
    static uint8_t testKanjiData[338 * 2];
    std::memset(testKanjiData + 338*0, 0x11, 338);
    std::memset(testKanjiData + 338*1, 0x22, 338);
    fs.registerSlot(1, testKanjiData, 338 * 2, 13, 26);

    TEST("iosGetFontDataWithJIS(0x2121) reads from slot with correct ID");
    // JIS 0x2121 → glyph 0 → should return testKanjiData[0]
    const uint8_t* jisGlyph = iosGetFontDataWithJIS(nullptr, 0x2121, 1);
    CHECK(jisGlyph != nullptr && jisGlyph[0] == 0x11, "JIS glyph 0 data wrong");

    TEST("iosGetFontDataWithJIS(0x2122) reads glyph 1");
    const uint8_t* jisGlyph1 = iosGetFontDataWithJIS(nullptr, 0x2122, 1);
    CHECK(jisGlyph1 != nullptr && jisGlyph1[0] == 0x22, "JIS glyph 1 data wrong");

    // 0x4001BAA0 block-copies the 32-byte record at 0x400BD1F8 + slot*32, the table
    // iosEntryLocaleFontNoLoad fills; registerSlot (host registry) never writes it.
    TEST("iosGetFontInfo copies the slot-1 record from 0x400BD1F8");
    int32_t* rec1 = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(0x400B56B8u + 1u * 32u));
    for (int i = 0; i < 8; i++) rec1[i] = 0x100 + i;
    FontInfo fi;
    std::memset(&fi, 0, sizeof(fi));
    iosGetFontInfo(&fi, 1);
    CHECK(std::memcmp(&fi, rec1, 32) == 0 && fi.glyphWidth == 0x104 && fi.glyphHeight == 0x105,
          "font info record not copied");

    TEST("iosGetFontDataWithSJIS(0x8140) reads glyph 0");
    // SJIS 0x8140 → JIS 0x2121 → glyph 0
    const uint8_t* sjisGlyph = iosGetFontDataWithSJIS(nullptr, 0x8140, 1);
    CHECK(sjisGlyph != nullptr && sjisGlyph[0] == 0x11, "SJIS glyph wrong");

    TEST("iosGetFontDataWithEUC(0xA1A1) reads glyph 0");
    // EUC 0xA1A1 → JIS 0x2121 → glyph 0
    const uint8_t* eucGlyph = iosGetFontDataWithEUC(nullptr, 0xA1A1, 1);
    CHECK(eucGlyph != nullptr && eucGlyph[0] == 0x11, "EUC glyph wrong");

    TEST("Invalid slot returns null");
    CHECK(iosGetFontDataWithID(nullptr, 0, 5) == nullptr, "invalid slot not null");
}

// ==========================================
// EE / MMI instruction properties (ee_intrinsics.h)
// ==========================================
void test_ee_intrinsics() {
    printf("\n=== EE / MMI Instructions ===\n");
    alignas(16) std::uint8_t buf[48];
    for (int i = 0; i < 48; ++i)
        buf[i] = static_cast<std::uint8_t>(0x80 + 7 * i);
    const std::uint64_t base = reinterpret_cast<std::uintptr_t>(buf);

    TEST("ldl off+7 / ldr off load an unaligned doubleword");
    bool ok = true;
    for (unsigned off = 0; off < 8; ++off) {
        std::uint64_t want;
        std::memcpy(&want, buf + 8 + off, 8);
        const std::uint64_t got = ee::ldr(ee::ldl(0x5A5A5A5A5A5A5A5Aull, base + 8 + off + 7), base + 8 + off);
        ok = ok && got == want;
    }
    CHECK(ok, "ldl/ldr pair != unaligned read");

    TEST("sdl off+7 / sdr off store an unaligned doubleword");
    ok = true;
    for (unsigned off = 0; off < 8; ++off) {
        alignas(16) std::uint8_t a[32], b[32];
        std::memcpy(a, buf, 32);
        std::memcpy(b, buf, 32);
        const std::uint64_t v = 0x0123456789ABCDEFull;
        const std::uint64_t ab = reinterpret_cast<std::uintptr_t>(a);
        ee::sdl(ab + 8 + off + 7, v);
        ee::sdr(ab + 8 + off, v);
        std::memcpy(b + 8 + off, &v, 8);
        ok = ok && std::memcmp(a, b, 32) == 0;
    }
    CHECK(ok, "sdl/sdr pair != unaligned write");

    TEST("lq/sq ignore the low four address bits");
    {
        const ee::Reg128 q = ee::lq(base + 16 + 9);
        alignas(16) std::uint8_t out[32] = {};
        ee::sq(reinterpret_cast<std::uintptr_t>(out) + 16 + 5, q);
        CHECK(std::memcmp(q.ub, buf + 16, 16) == 0 && std::memcmp(out + 16, buf + 16, 16) == 0, "lq/sq used low bits");
    }

    TEST("mtsab k / qfsrv rs,rt = bytes k..k+15 of rt:rs");
    ok = true;
    {
        const ee::Reg128 rt = ee::lq(base), rs = ee::lq(base + 16);
        for (unsigned k = 0; k < 16; ++k) {
            const ee::Reg128 d = ee::qfsrv(rs, rt, ee::mtsab(k ^ 3u, 3u));
            ok = ok && std::memcmp(d.ub, buf + k, 16) == 0;
        }
    }
    CHECK(ok, "qfsrv byte funnel wrong");

    TEST("32-bit ALU results and lw are sign-extended");
    std::int32_t word;
    std::memcpy(&word, buf + 12, 4);
    CHECK(ee::addiu(0x7FFFFFFFull, 1) == 0xFFFFFFFF80000000ull && ee::subu(0, 1) == ~std::uint64_t{0} &&
              ee::addu(0xFFFFFFFF00000001ull, 1) == 2 && ee::sll(1, 31) == 0xFFFFFFFF80000000ull &&
              ee::srl(0x80000000ull, 1) == 0x40000000ull && ee::sra(0x80000000ull, 4) == 0xFFFFFFFFF8000000ull &&
              ee::lw(base + 12) == static_cast<std::uint64_t>(static_cast<std::int64_t>(word)) && word < 0,
          "sign extension wrong");

    TEST("ppacb(pextub(0,x), pextlb(0,x)) == x");
    {
        const ee::Reg128 z{}, x = ee::lq(base + 32);
        const ee::Reg128 r = ee::ppacb(ee::pextub(z, x), ee::pextlb(z, x));
        CHECK(std::memcmp(r.ub, x.ub, 16) == 0, "byte interleave/pack not inverse");
    }

    TEST("pminh/pmaxh/pcgth/psrah are signed, paddh wraps");
    {
        const ee::Reg128 z{};
        ee::Reg128 a{}, b{};
        a.sh[0] = -5;
        b.sh[0] = 3;
        a.sh[1] = 0x7FFF;
        b.sh[1] = 1;
        const ee::Reg128 mn = ee::pminh(a, b), mx = ee::pmaxh(a, b), gt = ee::pcgth(a, b), s = ee::paddh(a, b);
        CHECK(mn.sh[0] == -5 && mx.sh[0] == 3 && gt.uh[0] == 0 && gt.uh[1] == 0xFFFF && s.sh[1] == -0x8000 &&
                  ee::psrah(a, 15).uh[0] == 0xFFFF && ee::psrlh(a, 15).uh[0] == 1 &&
                  ee::psrlh(ee::pnor(z, z), 15).uh[7] == 1 && ee::psllh(b, 15).uh[0] == 0x8000,
              "halfword op wrong");
    }

    TEST("pextlw/pextuw/pcpyld/pcpyud transpose a 4x4 (vu0 view)");
    {
        const vu0::vec4i r0{0, 1, 2, 3}, r1{4, 5, 6, 7}, r2{8, 9, 10, 11}, r3{12, 13, 14, 15};
        const vu0::vec4i e0 = vu0::pextlw(r1, r0), e1 = vu0::pextuw(r1, r0);
        const vu0::vec4i e2 = vu0::pextlw(r3, r2), e3 = vu0::pextuw(r3, r2);
        const vu0::vec4i c0 = vu0::pcpyld(e2, e0), c1 = vu0::pcpyud(e0, e2);
        const vu0::vec4i c2 = vu0::pcpyld(e3, e1), c3 = vu0::pcpyud(e1, e3);
        CHECK(c0.x == 0 && c0.y == 4 && c0.z == 8 && c0.w == 12 && c1.x == 1 && c1.w == 13 && c2.x == 2 &&
                  c2.w == 14 && c3.x == 3 && c3.w == 15,
              "MMI transpose wrong");
    }
}

// ==========================================
// Boot Sequence Test
// ==========================================
// The modules' data out of the disc folder AOM_DISC_DIR names. Without it the tests that
// allocate from the game's heap, whose size classes are in that data, do not run.
bool placeModuleData() {
    namespace md = kernel::module_data;
    const char* const disc = std::getenv("AOM_DISC_DIR");
    md::Image image;
    return disc != nullptr && md::parse(md::buildFrom(disc, [](const md::fs::path& p) { return p; }), image) &&
           kernel::ps2mem::placeModuleData(std::move(image));
}
static bool s_moduleData = false;

void test_host_map() {
    printf("\n=== Android memory map ===\n");
    namespace hm = kernel::ps2mem::hostmap;
    const auto maps = [](const char* main, const char* large, const char* jit) {
        return hm::parse(std::string(main) + " rw-p 00000000 00:00 0    [anon:dalvik-main space]\n" + large +
                         " rw-p 00000000 00:00 0    [anon:dalvik-free list large object space]\n" + jit +
                         " r-xs 00000000 00:01 7    /memfd:jit-cache (deleted)\n"
                         "7f0000000000-7f0000001000 r--p 00000000 00:00 0\n");
    };
    constexpr std::uint64_t MB = 1u << 20;
    const std::vector<hm::Need> globals = {{0x40000000u, 0x40400000u}}, window = {{0x60400000u, 0x64000000u}};

    TEST("maps are read, joined and cut at 2 GB");
    auto spans = maps("12c00000-22c00000", "32c00000-42c00000", "52c00000-54c00000");
    CHECK(spans.size() == 3 && hm::isMainSpace(spans[0]) && hm::isLargeObjectSpace(spans[1]) &&
              hm::isJitCache(spans[2]) && spans[1].lo == 0x32C00000u && spans[1].hi == 0x42C00000u,
          "wrong spans");
    CHECK(hm::parse("10000-20000 rw-p 0 00:00 0 [a]\n20000-30000 r--p 0 00:00 0 [a]\n").size() == 1, "not joined");
    CHECK(hm::heapBytes("512m") == 512 * MB && hm::heapBytes("") == 0, "heap size");

    TEST("a large-object space over the globals at every start");
    CHECK(hm::sameAtEveryStart(spans, {globals}, 512 * MB), "512/256 before the heap moved to 32 MB");
    CHECK(
        !hm::sameAtEveryStart(maps("02000000-12000000", "32c00000-42c00000", "52c00000-54c00000"), {globals}, 512 * MB),
        "512/256 after it: the draw decides");
    CHECK(
        !hm::sameAtEveryStart(maps("12c00000-22c00000", "3ff00000-4ff00000", "5ff00000-61f00000"), {globals}, 512 * MB),
        "a draw close under the globals");

    TEST("a JIT cache placed by the draw may move");
    CHECK(
        !hm::sameAtEveryStart(maps("12c00000-22c00000", "3f000000-4f000000", "5f000000-61000000"), {window}, 512 * MB),
        "the draw decides");

    TEST("the older collector's spaces never move");
    spans = hm::parse("12c00000-42c00000 rw-p 00000000 00:00 0    [anon:dalvik-main space (region space)]\n");
    CHECK(hm::isRegionSpace(spans[0]) && !hm::isRegionSpace({0x12C00000u, 0x22C00000u, "[anon:dalvik-main space]"}),
          "region space");
    CHECK(hm::sameAtEveryStart(spans, {globals, globals}, 512 * MB), "512/384");
    CHECK(!hm::sameAtEveryStart(spans, {globals, window}, 512 * MB), "one layout is free");
}

void test_boot() {
    printf("\n=== Boot Sequence ===\n");
    using namespace kernel;

    // The host boot order of main.cpp / runtime.h: the PS2 address windows first, then the
    // ioskernel heap, then the KERNEL inits these tests depend on. iosInit is not called: it
    // re-runs iosInitThreadSystem, and runtime.h open-codes it instead.
    TEST("ps2mem::reserve maps the PS2 windows");
    CHECK(ps2mem::reserve(), "reserve failed");
    s_moduleData = placeModuleData();

    TEST("iosInitMallocSystem sets up rootPtn");
    iosInitMallocSystem(ps2mem::INFO_AREA_BASE, ps2mem::infoAreaEnd(), 0xDE0000u);
    CHECK(iosGetMallocRootPtnRemainSize() > 0, "root partition empty");

    TEST("iosInitThreadSystem doesn't crash");
    platform::getKernelPlatform().init();
    getThreadSystem().InitMainThread(45);
    iosInitThreadSystem();
    PASS();

    TEST("InitSubThread doesn't crash");
    InitSubThread();
    PASS();

    TEST("InitMath doesn't crash");
    InitMath();
    iosInitCurrentMatrix();
    PASS();

    TEST("InitTableSinCos doesn't crash");
    InitTableSinCos();
    PASS();

    TEST("isysInitObjSystem doesn't crash");
    isysInitObjSystem();
    PASS();

    if (s_moduleData) {
        TEST("init_letter_manager doesn't crash");
        init_letter_manager();
        PASS();
    }

    TEST("iosCdInit doesn't crash");
    iosCdInit();
    PASS();
}

#include "test_texture_pack_install.h"

// ==========================================
// Mods: tests/mods/sample_mod and a few
// written here, in a temporary mods folder, headless
// ==========================================
namespace mods_test {
namespace fs = std::filesystem;

void writeText(const fs::path& p, const char* text) {
    fs::create_directories(p.parent_path());
    std::FILE* f = std::fopen(p.string().c_str(), "wb");
    if (f) {
        std::fputs(text, f);
        std::fclose(f);
    }
}

void manifest(const fs::path& dir, const char* id, const char* extra = "", int api = 1) {
    char buf[512];
    std::snprintf(buf, sizeof buf,
                  "{\"id\": \"%s\", \"name\": \"%s\", \"version\": \"1\", \"author\": \"test\", \"api\": %d%s}\n", id,
                  id, api, extra);
    writeText(dir / id / "mod.json", buf);
}

kernel::platform::ModStatus statusOf(const char* id) {
    for (const auto& s : kernel::platform::modsStatus())
        if (s.id == id)
            return s;
    return {};
}

bool anyLine(const std::vector<std::string>& lines, const char* needle) {
    for (const auto& l : lines)
        if (l.find(needle) != std::string::npos)
            return true;
    return false;
}

const char* const kSandboxMain = R"lua(
assert(io == nil and package == nil and debug == nil and dofile == nil and loadfile == nil, "libraries")
assert(os.execute == nil and os.remove == nil and os.getenv == nil and os.exit == nil, "os removed")
assert(type(os.clock) == "function" and type(os.time) == "function" and type(os.date) == "function", "os kept")
local bin = string.dump(function() return 1 end)
local f, e = load(bin)
assert(f == nil and e:find("binary"), "binary chunk refused")
assert(load(bin, "b", "b") == nil, "binary chunk refused with mode b")
assert(load("return 7")() == 7, "text chunk")
local env = {}
load("x = 1", "c", "t", env)()
assert(env.x == 1 and x == nil, "load with env")
assert(not pcall(require, "../sample_mod/main"), "require outside")
assert(not pcall(require, "missing"), "require missing")
assert(not pcall(json.save, "../escape.json", {}), "json outside")
assert(not pcall(json.save, "/abs.json", {}), "json absolute")
assert(not pcall(json.load, "a/../../b.json"), "json dotdot")
json.save("sub/round.json", {list = {1, 2, 3}, name = "x\n\"q\"", flag = true, nested = {a = 1.5}})
local r = json.load("sub/round.json")
assert(r.list[3] == 3 and r.name == "x\n\"q\"" and r.flag == true and r.nested.a == 1.5, "json round trip")
assert(json.load("nothing.json") == nil, "json missing file")
assert(not pcall(json.save, "t.json", {1, x = 2}), "json mixed keys")
assert(not pcall(imgui.text, "x"), "imgui outside on_draw_ui")
input.action("dash", {pad = "l3", key = "F"})
local pad, key = input.binding("dash")
assert(pad == "l3" and key == "F" and input.held("dash") == false and input.pressed("dash") == false, "input action")
assert(not pcall(input.action, "x", {pad = "nope"}), "input unknown button")
assert(not pcall(input.action, "x", {key = "NoSuchKey"}), "input unknown key")
assert(not pcall(input.held, "missing"), "input unknown action")
assert(not pcall(screen.text, 1, 2, "a"), "screen outside on_tick")
assert(not pcall(sound.play, "../x.wav"), "sound outside sounds/")
assert(not pcall(text.get, "C:00000000:0"), "text without a host")
local w, h = screen.size()
assert(h == 720 and w > 0, "screen size")
log.info("sandbox ok")
)lua";

const char* const kLoopMain = R"lua(
mod.on_tick(function()
    while true do pcall(function() while true do end end) end
end)
mod.on_tick(function() log.info("still ticking") end)
)lua";

// Step 3: tests/mods/data_test checks objects against this group.
void fakeObjects(std::vector<kernel::platform::ModObjectGroup>& out) {
    out.push_back({0x01003000u, {0x01100000u, 0x01101000u}});
}

void run() {
    using namespace kernel::platform;
    const fs::path root = fs::temp_directory_path() / ("aom_mods_test_" + std::to_string(SDL_GetPerformanceCounter()));
    const fs::path dir = root / "mods";

    TEST("mods: only a crash, a freeze or a second unexplained end before the title turns them off");
    {
        using End = ::kernel::debug::LastRun::End;
        CHECK(modsEndsAfterStart(End::Clean, false, 0) == 0 && modsEndsAfterStart(End::Clean, false, 1) == 0,
              "a closed game counted against the mods");
        CHECK(modsEndsAfterStart(End::Crash, false, 0) == kModsTurnOff &&
                  modsEndsAfterStart(End::Freeze, false, 0) == kModsTurnOff &&
                  modsEndsAfterStart(End::Crash, true, 0) == kModsTurnOff,
              "a crash or a freeze left the mods on");
        CHECK(modsEndsAfterStart(End::NoReport, false, 0) == 1 && modsEndsAfterStart(End::None, false, 0) == 1 &&
                  modsEndsAfterStart(End::NoReport, false, 1) == kModsTurnOff &&
                  modsEndsAfterStart(End::None, false, 1) == kModsTurnOff,
              "not the second unexplained end in a row, or not only it");
        CHECK(modsEndsAfterStart(End::NoReport, true, 0) == 0 && modsEndsAfterStart(End::NoReport, true, 1) == 1,
              "an end in the background was counted");
    }
    TEST("mods: no mods folder -> no Lua state");
    modsStart(dir, {"sample_mod"}, false);
    modsTick();
    CHECK(modsLiveStates() == 0 && modsStatus().empty(), "a state or a mod without a folder");

    fs::create_directories(dir);
    fs::copy(fs::path(AOM_TEST_MODS_DIR) / "sample_mod", dir / "sample_mod", fs::copy_options::recursive);
    fs::copy(fs::path(AOM_TEST_MODS_DIR) / "data_test", dir / "data_test", fs::copy_options::recursive);
    manifest(dir, "too_new", "", 99);
    writeText(dir / "bad_json" / "mod.json", "{\"id\": \"bad_json\",}");
    manifest(dir, "unknown_key", ", \"colour\": \"red\"");
    manifest(dir, "needs_dep", ", \"dependencies\": [\"missing_mod\"]");
    manifest(dir, "dep_child", ", \"dependencies\": [\"sample_mod\"]");
    writeText(dir / "dep_child" / "main.lua", "log.info('child up')\n");
    manifest(dir, "broken");
    writeText(dir / "broken" / "main.lua", "this is not lua\n");
    manifest(dir, "sandbox");
    writeText(dir / "sandbox" / "main.lua", kSandboxMain);
    manifest(dir, "loop");
    writeText(dir / "loop" / "main.lua", kLoopMain);
    manifest(dir, "ver_ok", ", \"min_game_version\": \"0.0.0\", \"description\": \"short\"");
    const std::string game = modsGameVersion();
    const std::string pre = ", \"min_game_version\": \"" + game.substr(0, game.find('-')) + "-0\"";
    manifest(dir, "ver_pre", pre.c_str());
    manifest(dir, "ver_new", ", \"min_game_version\": \"999.0.0\"");
    manifest(dir, "ver_bad", ", \"min_game_version\": \"1.2\"");
    manifest(dir, "repl_ok", ", \"replace_groups\": {\"102\": \"mantle\", \"0\": \"root\"}");
    writeText(dir / "repl_ok" / "groups" / "mantle" / "group.json", "{}");
    writeText(dir / "repl_ok" / "groups" / "root" / "group.json", "{}");
    manifest(dir, "repl_bad", ", \"replace_groups\": {\"0102\": \"mantle\"}");
    manifest(dir, "tex_ok", ", \"replace_tex_groups\": {\"114\": \"menu\", \"3.5\": \"logo\"}");
    writeText(dir / "tex_ok" / "groups" / "menu" / "group.json", "{}");
    writeText(dir / "tex_ok" / "groups" / "logo" / "group.json", "{}");
    manifest(dir, "unbuilt", ", \"groups\": [\"rope\"]");
    writeText(dir / "unbuilt" / "main.lua", "error('it ran')\n");
    manifest(dir, "unbuilt_defs", ", \"groups\": [\"rope\"]");
    writeText(dir / "unbuilt_defs" / "groups" / "rope" / "group.json",
              "{\"format\": 1, \"entries\": [{\"def\": \"defs/a.xff2\"}]}");
    manifest(dir, "built", ", \"groups\": [\"rope\"]");
    writeText(dir / "built" / "groups" / "rope" / "group.json",
              "{\"format\": 1, \"entries\": [{\"def\": \"defs/a.xff2\"}]}");
    writeText(dir / "built" / "groups" / "rope" / "defs" / "a.xff2", "x");
    manifest(dir, "tex_bad", ", \"replace_tex_groups\": {\"114.6\": \"menu\"}");
    manifest(dir, "tex_overlap", ", \"replace_tex_groups\": {\"114\": \"menu\", \"114.2\": \"menu_fr\"}");
    writeText(dir / "desc_long" / "mod.json",
              ("{\"id\": \"desc_long\", \"name\": \"desc_long\", \"version\": \"1\", \"author\": \"t\", \"api\": 1, "
               "\"description\": \"" +
               std::string(1025, 'x') + "\"}")
                  .c_str());

    TEST("mods: found, none enabled -> no Lua state");
    modsStart(dir, {}, false);
    modsTick();
    CHECK(modsLiveStates() == 0 && modsStatus().size() == 23 && statusOf("sample_mod").state == "disabled",
          "a state was created or a mod is missing");

    TEST("mods: newer API refused by name");
    {
        const auto s = statusOf("too_new");
        CHECK(s.state == "refused" && s.reason.find("too_new needs mod API 99") != std::string::npos, s.reason.c_str());
    }
    TEST("mods: refusals carry the player's text key");
    CHECK(statusOf("too_new").reasonKey == "mods_why_api" && statusOf("too_new").reasonArg == "99" &&
              statusOf("unknown_key").reasonKey == "mods_why_mistake" &&
              statusOf("bad_json").reasonKey == "mods_why_mistake" && statusOf("ver_new").reasonKey == "mods_why_game" &&
              statusOf("sample_mod").reasonKey.empty(),
          (statusOf("too_new").reasonKey + " | " + statusOf("unknown_key").reasonKey + " | " +
           statusOf("ver_new").reasonKey)
              .c_str());
    TEST("mods: bad mod.json and unknown key refused");
    CHECK(statusOf("bad_json").state == "refused" &&
              statusOf("unknown_key").reason.find("unknown key") != std::string::npos,
          (statusOf("bad_json").reason + " | " + statusOf("unknown_key").reason).c_str());
    TEST("mods: min_game_version and description accepted");
    CHECK(statusOf("ver_ok").state == "disabled" && statusOf("ver_ok").description == "short" &&
              statusOf("ver_pre").state == "disabled" && statusOf("sample_mod").minGameVersion == "0.1.0" &&
              !statusOf("sample_mod").description.empty(),
          (statusOf("ver_ok").reason + " | " + statusOf("ver_pre").reason).c_str());
    TEST("mods: newer min_game_version refused by name");
    CHECK(statusOf("ver_new").state == "refused" &&
              statusOf("ver_new").reason ==
                  "ver_new needs game version 999.0.0 or later, and this game is " + modsGameVersion(),
          statusOf("ver_new").reason.c_str());
    TEST("mods: malformed min_game_version refused");
    CHECK(statusOf("ver_bad").state == "refused" &&
              statusOf("ver_bad").reason.find("'min_game_version' must be") != std::string::npos,
          statusOf("ver_bad").reason.c_str());
    TEST("mods: a mod whose asset groups are not built is refused, and does not run");
    CHECK(statusOf("unbuilt").state == "refused" && statusOf("unbuilt").reasonKey == "mods_why_build" &&
              statusOf("unbuilt").reason.find("groups/rope/group.json") != std::string::npos &&
              statusOf("unbuilt_defs").reason.find("groups/rope/defs/a.xff2") != std::string::npos &&
              statusOf("built").state == "disabled",
          (statusOf("unbuilt").reason + " | " + statusOf("unbuilt_defs").reason + " | " + statusOf("built").reason)
              .c_str());
    CHECK(modsSetEnabled("unbuilt", true) && statusOf("unbuilt").state == "refused" &&
              statusOf("unbuilt").errors.empty() && !statusOf("unbuilt").hasState && modsSetEnabled("unbuilt", false),
          "an unbuilt mod ran");
    TEST("mods: replace_groups accepted; a malformed group number refused");
    CHECK(statusOf("repl_ok").state == "disabled" && statusOf("repl_bad").state == "refused" &&
              statusOf("repl_bad").reason.find("'replace_groups' must map") != std::string::npos,
          (statusOf("repl_ok").reason + " | " + statusOf("repl_bad").reason).c_str());
    TEST("mods: replace_tex_groups accepted; a language past 5 and an overlap refused");
    CHECK(statusOf("tex_ok").state == "disabled" && statusOf("tex_bad").state == "refused" &&
              statusOf("tex_bad").reason.find("'replace_tex_groups' must map") != std::string::npos &&
              statusOf("tex_overlap").state == "refused",
          (statusOf("tex_ok").reason + " | " + statusOf("tex_bad").reason + " | " + statusOf("tex_overlap").reason)
              .c_str());
    TEST("mods: description over 1024 bytes refused");
    CHECK(statusOf("desc_long").state == "refused" &&
              statusOf("desc_long").reason.find("'description' must be a string of 0 to 1024") != std::string::npos,
          statusOf("desc_long").reason.c_str());

    modsSetObjectSource(&fakeObjects);
    modsStart(dir,
              {"sample_mod", "too_new", "bad_json", "needs_dep", "dep_child", "broken", "sandbox", "loop", "data_test"},
              true);
    TEST("mods: enabled mods load, one state each");
    CHECK(statusOf("sample_mod").state == "running" && statusOf("dep_child").state == "running" &&
              statusOf("sandbox").state == "running" && statusOf("loop").state == "running" &&
              statusOf("data_test").state == "running" && modsLiveStates() == 5,
          "a mod did not load");
    TEST("mods: missing dependency refused with its name");
    CHECK(statusOf("needs_dep").state == "refused" &&
              statusOf("needs_dep").reason == "needs 'missing_mod', which is not installed" &&
              statusOf("needs_dep").reasonKey == "mods_why_dep_missing" &&
              statusOf("needs_dep").reasonArg == "missing_mod",
          statusOf("needs_dep").reason.c_str());
    TEST("mods: a main chunk that does not load is errored");
    CHECK(statusOf("broken").state == "errored" && !statusOf("broken").hasState &&
              statusOf("broken").reasonKey == "mods_why_load_error",
          statusOf("broken").reason.c_str());
    TEST("mods: sandbox checks pass inside the state");
    CHECK(anyLine(statusOf("sandbox").log, "sandbox ok") && statusOf("sandbox").errors.empty(),
          statusOf("sandbox").errors.empty() ? "no log line" : statusOf("sandbox").errors[0].c_str());
    TEST("mods: require and json.load in the sample");
    CHECK(anyLine(statusOf("sample_mod").log, "loaded 1 time(s)"), "no load line");
    TEST("mods: cells, struct views, mem and objects; every refusal a Lua error");
    {
        const auto s = statusOf("data_test");
        CHECK(anyLine(s.log, "data ok") && s.errors.empty(),
              s.errors.empty() ? s.reason.c_str() : s.errors[0].c_str());
    }

    const auto t0 = std::chrono::steady_clock::now();
    modsTick();
    const double loopMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    for (int k = 0; k < 4; ++k)
        modsTick();
    printf("  (instruction limit reached in %.1f ms of one tick)\n", loopMs);
    TEST("mods: instruction limit stops a pcall loop");
    {
        const auto s = statusOf("loop");
        CHECK(s.state == "running" && s.disabledCallbacks == 1 && anyLine(s.errors, "instruction limit reached") &&
                  anyLine(s.log, "still ticking"),
              s.errors.empty() ? "no error" : s.errors[0].c_str());
    }
    TEST("mods: failing callback off, the other one ticks on");
    {
        const auto s = statusOf("sample_mod");
        CHECK(s.state == "running" && s.errors.size() == 1 && anyLine(s.errors, "deliberate failure at tick 3") &&
                  s.disabledCallbacks == 1 && anyLine(s.log, "tick 1"),
              s.errors.empty() ? "no error" : s.errors[0].c_str());
    }

    TEST("mods: on_draw_ui runs in the Mods window");
    {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1280, 720);
        io.DeltaTime = 1.0f / 60.0f;
        io.IniFilename = nullptr;
        unsigned char* px;
        int w, h;
        io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
        ImGui::NewFrame();
        modsSetWindowOpen(true);
        modsUiDraw();
        const bool drawn = ImGui::FindWindowByName("Mods") != nullptr &&
                           ImGui::FindWindowByName("Sample mod###mod_ui_sample_mod") != nullptr;
        ImGui::EndFrame();
        modDataExplorerOpen(0x01000000u, "ScriptCharObj");
        for (int tab = 0; tab < 3; ++tab) {
            ImGui::NewFrame();
            ImGui::Begin("explorer");
            if (ImGui::BeginTabBar("explorer_tabs")) {
                modDataDrawExplorerTabs(tab);
                ImGui::EndTabBar();
            }
            ImGui::End();
            ImGui::EndFrame();
        }
        ImGui::DestroyContext();
        modsSetWindowOpen(false);
        CHECK(drawn && statusOf("sample_mod").errors.size() == 1, "window missing or on_draw_ui failed");
    }

    TEST("mods: reload runs on_unload and loads again");
    modsReload("sample_mod");
    {
        const auto s = statusOf("sample_mod");
        CHECK(s.state == "running" && s.loads == 2 && s.disabledCallbacks == 0 &&
                  anyLine(s.log, "unloading after 5 ticks") &&
                  anyLine(s.log, "loaded 2 time(s), ticks saved last time: 5") &&
                  statusOf("dep_child").state == "running",
              "reload did not unload, save or load");
    }

    TEST("mods: developer mode reloads a saved script");
    fs::last_write_time(dir / "sample_mod" / "main.lua",
                        fs::last_write_time(dir / "sample_mod" / "main.lua") + std::chrono::seconds(5));
    modsCheckFileChanges();
    CHECK(statusOf("sample_mod").loads == 3, "no reload after the file changed");

    TEST("mods: disabling a dependency stops its dependent");
    modsSetEnabled("sample_mod", false);
    CHECK(!statusOf("sample_mod").hasState && statusOf("dep_child").state == "refused" &&
              statusOf("dep_child").reason == "needs 'sample_mod', which is not enabled" && modsLiveStates() == 3,
          statusOf("dep_child").reason.c_str());
    TEST("mods: enabling it again starts both");
    modsSetEnabled("sample_mod", true);
    CHECK(statusOf("sample_mod").state == "running" && statusOf("dep_child").state == "running" &&
              modsLiveStates() == 5,
          "not both running");

    TEST("mods: shutdown drops every state");
    modsShutdown();
    CHECK(modsLiveStates() == 0 && anyLine(statusOf("sample_mod").log, "unloading after"), "states left");

    auto posOf = [](const char* id) {
        const auto v = modsStatus();
        for (std::size_t i = 0; i < v.size(); ++i)
            if (v[i].id == id)
                return static_cast<int>(i);
        return -1;
    };
    TEST("mods: load order puts a dependency first; moves past it refused");
    modsStart(dir, {}, false);
    CHECK(posOf("sample_mod") >= 0 && posOf("dep_child") == posOf("sample_mod") + 1 &&
              modsMove("dep_child", -1) == -1 && modsMove("sample_mod", 1) == -1,
          "dep_child is not right after sample_mod, or a move past its dependency went through");
    TEST("mods: a move is saved in mod_state.txt and read at the next start");
    {
        const int was = posOf("ver_ok");
        const int moved = modsMove("ver_ok", was > 0 ? -1 : 1);
        const int now = posOf("ver_ok");
        modsStart(dir, {}, false);
        CHECK(moved == 1 && now != was && posOf("ver_ok") == now && fs::is_regular_file(root / "mod_state.txt"),
              "the move did not happen or was not kept");
    }
    TEST("mods: Add from file takes a folder, off, and again replacing it");
    {
        manifest(root / "incoming", "added_mod", ", \"description\": \"from a file\"");
        writeText(root / "incoming" / "added_mod" / "main.lua", "log.info('added')\n");
        const ModInstall a = modsInstall(root / "incoming" / "added_mod");
        const ModInstall b = modsInstall(root / "incoming" / "added_mod" / "mod.json");
        const auto s = statusOf("added_mod");
        CHECK(a.ok && !a.replaced && b.ok && b.replaced && s.state == "disabled" && !s.enabled &&
                  s.description == "from a file" && fs::is_regular_file(dir / "added_mod" / "main.lua") &&
                  !fs::exists(root / "mod_install_tmp"),
              (a.why + " | " + b.why).c_str());
    }
    TEST("mods: Add from file refuses a newer API and a file that is not a mod");
    {
        manifest(root / "incoming", "future_mod", "", 99);
        writeText(root / "incoming" / "notes.txt", "x");
        const ModInstall a = modsInstall(root / "incoming" / "future_mod");
        const ModInstall b = modsInstall(root / "incoming" / "notes.txt");
        CHECK(!a.ok && a.why.find("needs mod API 99") != std::string::npos && a.reasonKey == "mods_why_api" &&
                  !b.ok && !b.why.empty() && b.reasonKey == "mods_why_not_mod" && !fs::exists(dir / "future_mod"),
              (a.why + " | " + b.why).c_str());
    }
    TEST("mods: Add from file unpacks a zip with the mod in one folder");
    {
        const std::string json = "{\"id\": \"zipped\", \"name\": \"Zipped\", \"version\": \"2\", \"author\": \"t\", "
                                 "\"api\": 1}";
        const fs::path zip = root / "incoming" / "zipped.zip";
        const bool made =
            mz_zip_add_mem_to_archive_file_in_place(zip.string().c_str(), "zipped_1.0/mod.json", json.data(),
                                                    json.size(), nullptr, 0, MZ_BEST_COMPRESSION) &&
            mz_zip_add_mem_to_archive_file_in_place(zip.string().c_str(), "zipped_1.0/main.lua", "log.info('z')\n",
                                                    14, nullptr, 0, MZ_BEST_COMPRESSION);
        const ModInstall r = modsInstall(zip);
        CHECK(made && r.ok && r.id == "zipped" && statusOf("zipped").version == "2" &&
                  fs::is_regular_file(dir / "zipped" / "main.lua"),
              r.why.c_str());
    }
    TEST("mods: Add from file says why a zip cannot be read, and leaves nothing");
    {
        namespace tt = texpack_install_test;
        const auto add = [&](const tt::Bytes& z) {
            const fs::path zip = root / "incoming" / "bad.zip";
            std::FILE* f = kernel::platform::dataOpen(zip, "wb");
            std::fwrite(z.data(), 1, z.size(), f);
            std::fclose(f);
            return modsInstall(zip).reasonKey;
        };
        const tt::Bytes x = tt::noise(3000, 5);
        tt::In unknown = tt::packedIn("mod.json", 14), whole = tt::packedIn("mod.json", 14);
        unknown.method = 97;
        whole.packed[60] ^= 1;
        tt::Bytes seven = x;
        std::memcpy(seven.data(), "7z\xBC\xAF\x27\x1C", 6);
        const std::string k[] = {add(tt::makeZip({unknown})),
                                 add(tt::makeZip({whole})),
                                 add(seven),
                                 add(x),
                                 add(tt::makeZip({{"mod.json", x}, {"../out.txt", x}})),
                                 add(tt::makeZip({tt::packedIn("a.txt", 98), tt::packedIn("b.txt", 95)}))};
        CHECK(k[0] == "archive_why_packing" && k[1] == "mods_why_damaged" && k[2] == "archive_why_other" &&
                  k[3] == "mods_why_not_zip" && k[4] == "mods_why_not_allowed" && k[5] == "mods_why_no_json" &&
                  !fs::exists(root / "mod_install_tmp") && !fs::exists(root / "out.txt"),
              (k[0] + " " + k[1] + " " + k[2] + " " + k[3] + " " + k[4] + " " + k[5]).c_str());
    }
    TEST("mods: mod.json settings, their values on the page, in mod_settings.txt and in Lua");
    {
        writeText(dir / "tuned" / "mod.json",
                  "{\"id\": \"tuned\", \"name\": \"Tuned\", \"version\": \"1\", \"author\": \"t\", \"api\": 1, "
                  "\"settings\": [{\"id\": \"corner\", \"type\": \"choice\", \"label\": \"Corner\", \"choices\": "
                  "[\"Top right\", \"Top left\"]}, {\"id\": \"opacity\", \"type\": \"slider\", \"label\": \"Opacity\", "
                  "\"min\": 0.2, \"max\": 1, \"step\": 0.1, \"default\": 0.5}, {\"id\": \"sound\", \"type\": "
                  "\"toggle\", \"label\": \"Sound\", \"default\": true}]}\n");
        writeText(dir / "tuned" / "main.lua",
                  "log.info(string.format('tuned: %s %.2f %s', settings.get('corner'), settings.get('opacity'), "
                  "tostring(settings.get('sound'))))\n"
                  "log.info('unknown: ' .. tostring(pcall(settings.get, 'nope')))\n");
        writeText(dir / "tuned_bad" / "mod.json",
                  "{\"id\": \"tuned_bad\", \"name\": \"Bad\", \"version\": \"1\", \"author\": \"t\", \"api\": 1, "
                  "\"settings\": [{\"id\": \"a\", \"type\": \"toggle\", \"label\": \"A\", \"min\": 0}]}\n");
        modsStart(dir, {"tuned"}, true);
        const auto s = statusOf("tuned");
        const bool parsed = s.settings.size() == 3 && s.settings[0].type == "choice" && s.settings[0].value == 0.0 &&
                            s.settings[1].value == 0.5 && s.settings[2].value == 1.0;
        const bool firstRun = anyLine(s.log, "tuned: Top right 0.50 true") && anyLine(s.log, "unknown: false");
        const bool bad = statusOf("tuned_bad").reasonKey == "mods_why_mistake" &&
                         statusOf("tuned_bad").reason.find("a toggle takes only") != std::string::npos &&
                         statusOf("tuned_bad").settings.empty();
        const bool set = modsSetSetting("tuned", "opacity", 0.73) && modsSetSetting("tuned", "corner", 1.0) &&
                         modsSetSetting("tuned", "sound", 0.0) && !modsSetSetting("tuned", "nope", 1.0) &&
                         !modsSetSetting("tuned_bad", "a", 1.0);
        std::string saved;
        if (std::FILE* in = std::fopen((root / "mod_settings.txt").string().c_str(), "rb")) {
            char buf[1024];
            saved.assign(buf, std::fread(buf, 1, sizeof buf, in));
            std::fclose(in);
        }
        const bool file = saved.find("tuned opacity 0.7\n") != std::string::npos &&
                          saved.find("tuned corner Top left\n") != std::string::npos &&
                          saved.find("tuned sound off\n") != std::string::npos;
        modsReload("tuned");
        const auto t = statusOf("tuned");
        const bool reread = t.settings.size() == 3 && t.settings[0].value == 1.0 && t.settings[2].value == 0.0 &&
                            anyLine(t.log, "tuned: Top left 0.70 false");
        CHECK(parsed && firstRun && bad && set && file && reread,
              (std::string(parsed ? "" : "parse ") + (firstRun ? "" : "first-run ") + (bad ? "" : "bad ") +
               (set ? "" : "set ") + (file ? "" : "file ") + (reread ? "" : "reread ") + "| " +
               statusOf("tuned_bad").reason + " | " + saved)
                  .c_str());
    }

    modsStart(dir / "none", {}, false);
    std::error_code ec;
    fs::remove_all(root, ec);
}
}  // namespace mods_test

// ==========================================
// Mods step 4: AOM_MOD_HOOK, hook kinds, game.call, fibers, the trace,
// on functions this file defines and binds itself
// ==========================================
namespace aom_mod_id {
enum : int { tkAdd, tkScale, tkVoid, tkYield, tkRecurse, tkSelf, tkBoss, tkErr, tkHot, tkCb, tkCount };
}
#undef AOM_MOD_HOOK
#define AOM_MOD_HOOK_NO_IDS
#include "../src/kernel/platform/mod_binding_backend.h"
#include "../src/kernel/platform/mod_data_tables_backend.h"
#include "../src/kernel/platform/mod_hook_lua_backend.h"

namespace tk {
int g_body = 0;
int g_voidLast = 0;
std::vector<int> g_yieldBody;
void* g_mainFiber = nullptr;

inline int tkAdd(int a, float b) {
    AOM_MOD_HOOK(tkAdd, a, b);
    ++g_body;
    return a + static_cast<int>(b);
}
inline float tkScale(float v) {
    AOM_MOD_HOOK(tkScale, v);
    ++g_body;
    return v * 2.0f;
}
AOM_MOD_NOINLINE float tkScalePlain(float v) {
    ++g_body;
    return v * 2.0f;
}
AOM_MOD_NOINLINE float tkScaleHooked(float v) {
    return tkScale(v);
}
inline void tkVoid(int x) {
    AOM_MOD_HOOK(tkVoid, x);
    ++g_body;
    g_voidLast = x;
}
// Switches to the main fiber in the middle of its body, as a game function that waits a frame does.
inline void tkYield(int x) {
    AOM_MOD_HOOK(tkYield, x);
    g_yieldBody.push_back(x);
#ifdef _WIN32
    SwitchToFiber(g_mainFiber);
#else
    kernel::platform::hostFiberSwitch(static_cast<kernel::platform::HostFiber*>(g_mainFiber));
#endif
    g_yieldBody.push_back(-x);
}
inline int tkRecurse(int n) {
    AOM_MOD_HOOK(tkRecurse, n);
    ++g_body;
    return n <= 0 ? 0 : 1 + tkRecurse(n - 1);
}
inline int tkSelf(int n) {
    AOM_MOD_HOOK(tkSelf, n);
    return n * 10;
}
inline int tkBoss(::gamecore::BossWork* w, int k) {
    AOM_MOD_HOOK(tkBoss, w, k);
    return w ? k : -1;
}
inline int tkErr(int n) {
    AOM_MOD_HOOK(tkErr, n);
    return n + 1;
}
inline int tkHot(int n) {
    AOM_MOD_HOOK(tkHot, n);
    return n * 3;
}
int tkTwice(int v) {
    return v * 2;
}
inline int tkCb(int (*cb)(int), int x) {
    AOM_MOD_HOOK(tkCb, cb, x);
    return cb ? cb(x) : -1;
}

const kernel::platform::modhook::BindingRow kTable[] = {
    AOM_MOD_BINDING(tkAdd, "a,b", 0),
    AOM_MOD_BINDING(tkScale, "v", 0),
    AOM_MOD_BINDING(tkVoid, "x", 0),
    AOM_MOD_BINDING(tkYield, "x", kernel::platform::modhook::kFlagYields),
    AOM_MOD_BINDING(tkRecurse, "n", 0),
    AOM_MOD_BINDING(tkSelf, "n", 0),
    AOM_MOD_BINDING(tkBoss, "w,k", 0),
    AOM_MOD_BINDING(tkErr, "n", 0),
    AOM_MOD_BINDING(tkHot, "n", kernel::platform::modhook::kFlagHot),
    AOM_MOD_BINDING(tkCb, "cb,x", 0),
};

// A function nothing calls is not emitted, and neither is its registration: keep the ones only Lua calls.
void* volatile g_keep[] = {reinterpret_cast<void*>(&tkVoid), reinterpret_cast<void*>(&tkRecurse),
                           reinterpret_cast<void*>(&tkSelf), reinterpret_cast<void*>(&tkBoss)};

#ifdef _WIN32
void __stdcall fiberA(void*) {
    tkYield(1);
    SwitchToFiber(g_mainFiber);
}
void __stdcall fiberB(void*) {
    tkYield(2);
    SwitchToFiber(g_mainFiber);
}
#else
void fiberA(void*) {
    tkYield(1);
    kernel::platform::hostFiberSwitch(static_cast<kernel::platform::HostFiber*>(g_mainFiber));
}
void fiberB(void*) {
    tkYield(2);
    kernel::platform::hostFiberSwitch(static_cast<kernel::platform::HostFiber*>(g_mainFiber));
}
#endif
}  // namespace tk

namespace hooks_test {
namespace fs = std::filesystem;

const char* const kHooksMain = R"lua(
local function check(c, msg) if not c then error("check failed: " .. msg, 2) end end
pre_n, post_n, rec_pre, observed, dropped, yields_pre, yields_post = 0, 0, 0, {}, -1, {}, {}

check(hook.skip ~= nil and type(hook.list) == "function" and #hook.list() == 10, "hook table")
local okH, eH = pcall(hook.add, "tkHot", function() end)
check(not okH and eH:find("is hot") and eH:find("hook.rule"), "a Lua hook on a hot function refused: " .. tostring(eH))
hook.rule("tkHot", {result = true, add = 1})
for _, f in ipairs(hook.list()) do
    if f.name == "tkCb" then cb_type = f.args[1].type end
    if f.name == "tkHot" then hot_listed = f.hot end
end
check(cb_type == "function pointer" and hot_listed == true, "hook.list kinds")
hook.add("tkCb", function(a)
    cb_seen = a.cb
    if a.x == 5 then a.cb = a.cb + 16 end
end)
local ok, e = pcall(function() return game.call.tkAdd(1, 1) end)
check(not ok and e:find("only from on_tick"), "game.call outside on_tick: " .. tostring(e))
check(not pcall(hook.add, "noSuchFunction", function() end), "unknown name")
check(not pcall(hook.rule, "tkScale", {arg = "v"}), "rule without an op")
check(not pcall(hook.rule, "tkScale", {arg = "nope", scale = 2}), "rule on an unknown arg")
check(not pcall(hook.observe, "tkAdd", function() end, 0), "observe max 0")

hook.add("tkAdd",
    function(a) pre_n = pre_n + 1; if a.a == 100 then a.a = 10 end end,
    function(a, ret) post_n = post_n + 1; if a.a == 10 then return ret + 1000 end end)
hook.rule("tkScale", {arg = "v", scale = 0.5})
hook.rule("tkScale", {result = true, add = 1})
hook.add("tkVoid", function(a) if a.x == 7 then return hook.skip end end)
hook.add("tkErr", function(a) if a.n == 3 then return hook.skip, 99 end end)
hook.add("tkErr", nil, function(a, ret) if a.n == 4 then error("deliberate hook failure") end end)
hook.add("tkRecurse", function(a) rec_pre = rec_pre + 1 end)
hook.add("tkSelf", function(a) if a.n == 1 then self_inner = game.call.tkSelf(2) end end)
hook.add("tkBoss", function(a) boss_view = struct.name(a.w) end)
hook.add("tkYield",
    function(a) yields_pre[#yields_pre + 1] = a.x; if a.x == 2 then a.x = 20 end end,
    function(a) yields_post[#yields_post + 1] = a.x end)
hook.observe("tkAdd", function(calls)
    for _, c in ipairs(calls) do observed[#observed + 1] = c end
    dropped = calls.dropped
end, 4)
local removable = hook.add("tkScale", function(a) error("removed hooks never run") end)
check(hook.remove(removable) == true and hook.remove(removable) == false, "remove")

local tick = 0
mod.on_tick(function()
    tick = tick + 1
    if tick == 1 then
        check(game.call.tkAdd(1, 2.5) == 3, "plain call")
        check(game.call.tkAdd(100, 0) == 1010, "argument rewrite and post result")
        check(game.call.tkScale(4) == 5, "native rules on the argument and the result")
        game.call.tkVoid(7)
        game.call.tkVoid(8)
        check(game.call.tkErr(3) == 99, "hook.skip with a result")
        check(game.call.tkRecurse(3) == 3 and rec_pre == 4, "recursion still hooks: " .. rec_pre)
        check(game.call.tkSelf(1) == 10 and self_inner == 20, "a hook's own call skips that hook")
        local okY, eY = pcall(game.call.tkYield, 1)
        check(not okY and eY:find("tkYield can yield"), "a yielding function refused: " .. tostring(eY))
        check(not pcall(game.call.tkAdd, 1), "argument count")
        check(not pcall(game.call.tkAdd, 1.5, 1), "an integer argument")
        check(not pcall(game.call.tkAdd, 1 << 40, 1), "an int32 argument out of range")
        check(not pcall(game.call.tkBoss, 0x7FFFFFF0, 1), "an unmapped pointer")
        check(game.call.tkBoss(0x01200000, 5) == 5 and boss_view == "BossWork", "a struct view argument")
        check(game.call.tkBoss(struct.BossWork(0x01200000), 6) == 6, "a view passed back as a pointer")
        check(game.call.tkHot(2) == 7, "a rule on a hot function")
        local okC, eC = pcall(game.call.tkCb, 0, 1)
        check(not okC and eC:find("function pointer"), "game.call with a function pointer refused: " .. tostring(eC))
        log.info("hooks tick 1 ok")
    elseif tick == 2 then
        check(#observed == 4 and dropped == 1, "observer batch: " .. #observed .. " calls, " .. dropped .. " dropped")
        check(observed[1].a == 1 and observed[1].ret == 3 and observed[2].a == 10 and observed[2].ret == 1010,
            "observed arguments and results")
        check(pre_n == 5 and post_n == 5, "C++ callers fire the hooks: " .. pre_n .. "/" .. post_n)
        log.info("hooks tick 2 ok")
    elseif tick == 3 then
        check(#yields_pre == 2 and yields_pre[1] == 1 and yields_pre[2] == 2, "yield pre order")
        check(#yields_post == 2 and yields_post[1] == 20 and yields_post[2] == 1, "yield post order and args")
        log.info("hooks tick 3 ok")
    end
end)
log.info("hooks main ok")
)lua";

void run() {
    using namespace kernel::platform;
    namespace mh = kernel::platform::modhook;
    const fs::path root = fs::temp_directory_path() / ("aom_hooks_test_" + std::to_string(SDL_GetPerformanceCounter()));
    const fs::path dir = root / "mods";
    mh::ViewSlot<::gamecore::BossWork>::id = static_cast<std::int16_t>(moddata::ModViewId<::gamecore::BossWork>::value);
    mh::registerBindings(tk::kTable, std::size(tk::kTable));

    TEST("hooks: each hook line registered its function's types before main");
    bool all = tk::g_keep[0] != nullptr;
    for (int id = 0; id < aom_mod_id::tkCount; ++id)
        all = all && mh::g_reg[id] != nullptr;
    CHECK(all && tk::tkHot(1) == 3 && mh::g_reg[aom_mod_id::tkCb]->typed.nargs == 2 &&
              mh::g_reg[aom_mod_id::tkCb]->typed.args[0].kind == mh::Kind::Fn &&
              mh::g_reg[aom_mod_id::tkBoss]->typed.args[0].kind == mh::Kind::Ptr,
          "a hook line did not register");

    TEST("hooks: nothing registered -> the flag stays off and the body runs once");
    tk::g_body = 0;
    CHECK(!mh::g_on[aom_mod_id::tkAdd] && tk::tkAdd(2, 3.0f) == 5 && tk::g_body == 1, "flag on or body ran twice");

    mods_test::manifest(dir, "hooks");
    mods_test::writeText(dir / "hooks" / "main.lua", kHooksMain);
    modsStart(dir, {"hooks"}, false);
    TEST("hooks: the test mod loads");
    {
        const auto s = mods_test::statusOf("hooks");
        CHECK(s.state == "running" && mods_test::anyLine(s.log, "hooks main ok"),
              s.errors.empty() ? s.reason.c_str() : s.errors[0].c_str());
    }
    TEST("hooks: registering turns the flag on");
    CHECK(mh::g_on[aom_mod_id::tkAdd] && mh::g_on[aom_mod_id::tkScale] && !mh::g_consume[aom_mod_id::tkAdd],
          "flag off");

    modsSetObjectSource(nullptr);
    tk::g_body = 0;
    modsTick();
    TEST("hooks: Lua pre and post, rewrite, skip, rules, recursion, game.call checks");
    {
        const auto s = mods_test::statusOf("hooks");
        CHECK(mods_test::anyLine(s.log, "hooks tick 1 ok") && s.errors.empty(),
              s.errors.empty() ? "no tick 1 line" : s.errors[0].c_str());
    }
    TEST("hooks: hook.skip leaves the body out");
    CHECK(tk::g_voidLast == 8, "the skipped call ran its body");
    for (int i = 0; i < 3; ++i)
        tk::tkAdd(i, 0.0f);
    modsTick();
    TEST("hooks: batched observer, with the calls past its limit dropped");
    {
        const auto s = mods_test::statusOf("hooks");
        CHECK(mods_test::anyLine(s.log, "hooks tick 2 ok") && s.errors.empty(),
              s.errors.empty() ? "no tick 2 line" : s.errors[0].c_str());
    }

    TEST("hooks: a hooked body that yields resumes with its own call");
#ifdef _WIN32
    if (!IsThreadAFiber())
        ConvertThreadToFiber(nullptr);
    tk::g_mainFiber = GetCurrentFiber();
    tk::g_yieldBody.clear();
    void* a = CreateFiber(256 * 1024, tk::fiberA, nullptr);
    void* b = CreateFiber(256 * 1024, tk::fiberB, nullptr);
    SwitchToFiber(a);  // A: pre(1), body yields
    SwitchToFiber(b);  // B: pre(2 -> 20), body yields
    SwitchToFiber(b);  // B: body ends, post(20)
    SwitchToFiber(a);  // A: body ends, post(1)
    DeleteFiber(a);
    DeleteFiber(b);
    CHECK(tk::g_yieldBody == std::vector<int>({1, 20, -20, -1}) && !mh::g_consume[aom_mod_id::tkYield],
          "bodies out of order or a guard left set");
#else
    {
        namespace kp = kernel::platform;
        if (!kp::hostFiberCurrent())
            kp::hostFiberThreadInit();
        tk::g_mainFiber = kp::hostFiberCurrent();
        tk::g_yieldBody.clear();
        kp::HostFiber* a = kp::hostFiberCreate(256 * 1024, tk::fiberA, nullptr);
        kp::HostFiber* b = kp::hostFiberCreate(256 * 1024, tk::fiberB, nullptr);
        kp::hostFiberSwitch(a);
        kp::hostFiberSwitch(b);
        kp::hostFiberSwitch(b);
        kp::hostFiberSwitch(a);
        kp::hostFiberDelete(a);
        kp::hostFiberDelete(b);
        CHECK(tk::g_yieldBody == std::vector<int>({1, 20, -20, -1}) && !mh::g_consume[aom_mod_id::tkYield],
              "bodies out of order or a guard left set");
    }
#endif
    modsTick();
    TEST("hooks: pre and post paired per fiber");
    {
        const auto s = mods_test::statusOf("hooks");
        CHECK(mods_test::anyLine(s.log, "hooks tick 3 ok") && s.errors.empty(),
              s.errors.empty() ? "no tick 3 line" : s.errors[0].c_str());
    }

    TEST("hooks: a function pointer reaches Lua as an address and cannot be replaced");
    {
        const int r1 = tk::tkCb(&tk::tkTwice, 4);
        const int r2 = tk::tkCb(&tk::tkTwice, 5);  // the hook tries to move it: refused, the hook is turned off
        const auto s = mods_test::statusOf("hooks");
        CHECK(r1 == 8 && r2 == 10 && mods_test::anyLine(s.errors, "function pointer cannot be replaced"),
              s.errors.empty() ? "no error" : s.errors.back().c_str());
    }

    TEST("hooks: a failing hook is turned off and the function still works");
    {
        const int r = tk::tkErr(4);
        const auto s = mods_test::statusOf("hooks");
        CHECK(r == 5 && tk::tkErr(4) == 5 && mods_test::anyLine(s.errors, "deliberate hook failure") &&
                  mods_test::anyLine(s.errors, "hook tkErr post (now off)"),
              s.errors.empty() ? "no error" : s.errors[0].c_str());
    }

    TEST("hooks: trace lines for a traced function");
    {
        modHooksSetTraced("tkAdd", true);
        tk::tkAdd(7, 1.0f);
        const auto lines = modHooksTrace();
        bool found = false;
        for (const auto& l : lines)
            found = found || l.text.find("tkAdd(a=7, b=1) -> 8 [pre] [post]") != std::string::npos;
        modHooksSetTraced("tkAdd", false);
        CHECK(found, lines.empty() ? "no trace" : lines.back().text.c_str());
    }

    TEST("hooks: the Hooks tab draws");
    {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1280, 720);
        io.DeltaTime = 1.0f / 60.0f;
        io.IniFilename = nullptr;
        unsigned char* px;
        int w, h;
        io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
        ImGui::NewFrame();
        ImGui::Begin("hooks tab");
        if (ImGui::BeginTabBar("t")) {
            modHooksDrawTab();
            ImGui::EndTabBar();
        }
        ImGui::End();
        ImGui::EndFrame();
        ImGui::DestroyContext();
        PASS();
    }

    // Cost of the line and of each hook kind, on tkScale. Release numbers are the ones that mean anything.
    {
        constexpr int kN = 2000000;
        auto time = [](auto fn) {
            volatile float sink = 0.0f;
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < kN; ++i)
                sink = sink + fn(static_cast<float>(i & 7));
            return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / kN;
        };
        modsShutdown();  // drops the mod's rules: tkScale's flag is off again
        const double plain = time(tk::tkScalePlain);
        const double off = time(tk::tkScaleHooked);
        mods_test::manifest(dir, "cost");
        mods_test::writeText(dir / "cost" / "main.lua", "hook.rule('tkScale', {arg = 'v', scale = 0.5})\n");
        modsStart(dir, {"cost"}, false);
        const double rule = time(tk::tkScaleHooked);
        mods_test::writeText(dir / "cost" / "main.lua", "hook.observe('tkScale', function(c) end, 4096)\n");
        modsReload("cost");
        const double observe = time(tk::tkScaleHooked);
        mods_test::writeText(dir / "cost" / "main.lua",
                             "hook.add('tkScale', function(a) a.v = a.v end, function(a, r) return r end)\n");
        modsReload("cost");
        const double lua = time(tk::tkScaleHooked);
        printf("  (ns per call: no hook line %.2f, line with nothing on %.2f, native rule %.1f, observer %.1f, "
               "Lua pre+post %.0f)\n",
               plain, off, rule, observe, lua);
        TEST("hooks: unloading a mod drops its hooks");
        modsShutdown();
        CHECK(!mh::g_on[aom_mod_id::tkScale] && modHooksCounts("tkScale").hooks == 0, "a hook outlived its state");
    }

    modsStart(dir / "none", {}, false);
    mh::registerBindings(nullptr, 0);
    std::error_code ec;
    fs::remove_all(root, ec);
}
}  // namespace hooks_test

#ifndef _WIN32
// ==========================================
// P4 guard page: a fiber that overflows its stack faults on the PROT_NONE page, and the crash
// handler names it. Run in a child process, which dies.
// ==========================================
namespace fiber_guard_test {

int (*volatile g_recurse)(int);

int recurse(int depth) {
    volatile unsigned char pad[1024];
    pad[0] = static_cast<unsigned char>(depth);
    return g_recurse(depth + 1) + pad[0];
}

void overflowEntry(void*) {
    g_recurse = recurse;
    g_recurse(0);
}

void run() {
    TEST("fibers: stack overflow hits the guard page");
    int fds[2];
    if (pipe(fds) != 0) {
        FAIL("pipe");
        return;
    }
    const pid_t pid = fork();
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], 2);
        namespace kp = kernel::platform;
        kp::hostFiberThreadInit();
        kp::hostFiberSwitch(kp::hostFiberCreate(64 * 1024, overflowEntry, reinterpret_cast<void*>(std::intptr_t{7})));
        _exit(0);
    }
    close(fds[1]);
    std::string err;
    char buf[4096];
    for (ssize_t n; (n = read(fds[0], buf, sizeof buf)) > 0;)
        err.append(buf, static_cast<std::size_t>(n));
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    const bool died = WIFSIGNALED(status) || (WIFEXITED(status) && WEXITSTATUS(status) != 0);
    CHECK(pid > 0 && died && err.find("fiber stack overflow (thread 7)") != std::string::npos,
          "no overflow line, or the child exited 0");
}

}  // namespace fiber_guard_test
#endif

// ==========================================
// Main
// ==========================================
#include "test_texture_pack_levels.h"
#include "test_subtitle_font_install.h"
#include "test_save_mods.h"
#include "test_pad_keyboard.h"

int main(int, char**) {   // SDL_main.h renames this to SDL_main(int, char**)
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // a crash or hang must not swallow the log
    kernel::debug::installCrashHandler();
    printf("========================================\n");
    printf("  KERNEL Subsystem Tests\n");
    printf("========================================\n");

    test_host_map();
    test_boot();
    test_trig();
    test_matrix();
    test_quaternion();
    test_vector_color();
    if (s_moduleData) {
        test_isys();
        test_letter();
        test_thread();
    }
    test_strhash();
    test_name_registry();
    if (s_moduleData)
        test_memory();
    test_font();
    test_ee_intrinsics();
    mods_test::run();
    texpack_install_test::run();
    texpack_levels_test::run();
    font_install_test::run();
    save_mods_test::run();
    pad_keyboard_test::run();
    hooks_test::run();
#ifndef _WIN32
    fiber_guard_test::run();
#endif

    printf("\n========================================\n");
    printf("  Results: %d/%d passed", tests_passed, tests_run);
    if (tests_failed > 0)
        printf(", %d FAILED", tests_failed);
    if (!s_moduleData)
        printf(" (UNMEASURED: the isys, letter, thread and memory tests, which need AOM_DISC_DIR)");
    printf("\n========================================\n");

    return tests_failed > 0 ? 1 : 0;
}
