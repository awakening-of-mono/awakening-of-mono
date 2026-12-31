// Bit-identity of the VU0 / COP1 lane core (src/kernel/math/vu0_intrinsics.h) against the scalar
// core it replaced (tests/vu0_scalar_reference.h).
//   test_vu0_simd [--random N] [--exhaustive] [--threads T]
// --random N: N random lane pairs per core op (default 1e9). --exhaustive: every 32-bit pattern
// against a fixed operand set, both orders, for add and mul. Exit 0 = no mismatch.
// Each section prints a digest (64-bit FNV-1a over every lane output of the new core, fixed seeds): work is cut
// into fixed blocks, so the digest does not depend on --threads and must match on every platform.

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../src/kernel/math/vu0_intrinsics.h"
#include "../src/manager/collision/ray_cull_backend.h"
#include "vu0_scalar_reference.h"

using vu0::vec4f;
using vu0::vec4i;

namespace {

uint32_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
float flt(uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
vec4f toNew(vu0_ref::vec4f v) {
    return {v.x, v.y, v.z, v.w};
}
vu0_ref::vec4f toRef(vec4f v) {
    return {v.x, v.y, v.z, v.w};
}

enum Op { ADD, SUB, MUL, ADD4, SUB4, MUL4, ROWS, COMP, CULL, EXH, NOPS };
struct Tally {
    uint64_t run[NOPS] = {}, bad[NOPS] = {};
};
thread_local Tally tl;
thread_local uint64_t tl_digest;
void digest(uint32_t v) {
    for (int i = 0; i < 4; ++i)
        tl_digest = (tl_digest ^ ((v >> (8 * i)) & 0xFFu)) * 0x100000001B3ull;
}
Tally g_total;
std::mutex g_totalMutex;
void flushTally() {
    std::lock_guard<std::mutex> lock(g_totalMutex);
    for (int i = 0; i < NOPS; ++i)
        g_total.run[i] += tl.run[i], g_total.bad[i] += tl.bad[i];
    tl = Tally{};
}

std::mutex g_printMutex;
int g_printed = 0;

void report(const char* op, int lane, const uint32_t* in, int nin, uint32_t want, uint32_t got) {
    std::lock_guard<std::mutex> lock(g_printMutex);
    if (g_printed++ >= 40)
        return;
    std::printf("MISMATCH %s lane %d in", op, lane);
    for (int i = 0; i < nin; ++i)
        std::printf(" %08x", in[i]);
    std::printf(" -> ref %08x new %08x\n", want, got);
}

bool same4(const char* op, vu0_ref::vec4f r, vec4f n, const uint32_t* in, int nin) {
    const float rf[4] = {r.x, r.y, r.z, r.w}, nf[4] = {n.x, n.y, n.z, n.w};
    bool ok = true;
    for (int k = 0; k < 4; ++k)
        digest(bits(nf[k]));
    for (int k = 0; k < 4; ++k)
        if (bits(rf[k]) != bits(nf[k])) {
            report(op, k, in, nin, bits(rf[k]), bits(nf[k]));
            ok = false;
        }
    return ok;
}

// Operands: every exponent with edge mantissas, both signs, plus NaN / inf / denormal patterns.
std::vector<uint32_t> specialSet() {
    std::vector<uint32_t> s;
    const uint32_t mant[] = {0u,        1u,        2u,        0x000FFFu, 0x001000u, 0x1FFFFFu,
                             0x3FFFFFu, 0x400000u, 0x400001u, 0x555555u, 0x7FFFFEu, 0x7FFFFFu};
    for (uint32_t sign = 0; sign < 2; ++sign)
        for (uint32_t e = 0; e < 256; ++e)
            for (uint32_t m : mant)
                s.push_back((sign << 31) | (e << 23) | m);
    return s;
}

struct Rng {
    uint64_t s;
    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint32_t u32() { return static_cast<uint32_t>(next() >> 32); }
};

// A random operand, mixing classes: uniform bits, game-range values, an exponent near `near`,
// a special, and mantissas whose low bits are all ones or all zeros (the truncation boundary).
uint32_t operand(Rng& r, uint32_t near, const std::vector<uint32_t>& sp) {
    const uint32_t c = r.u32() % 10, x = r.u32();
    switch (c) {
    case 0:
    case 1:
    case 2:
        return x;
    case 3:
    case 4:
        return (x & 0x807FFFFFu) | ((100u + (r.u32() % 51u)) << 23);
    case 5:
    case 6: {
        const int e = static_cast<int>((near >> 23) & 0xFFu) + static_cast<int>(r.u32() % 61u) - 30;
        return (x & 0x807FFFFFu) | (static_cast<uint32_t>(e < 0 ? 0 : (e > 255 ? 255 : e)) << 23);
    }
    case 7:
        return sp[x % sp.size()];
    default: {
        const uint32_t k = r.u32() % 24u, low = (1u << k) - 1u;
        return (r.u32() & 1u) ? (x | low) : (x & ~low);
    }
    }
}

// fn(b) for every block b in [0, blocks), shared out to the threads; returns the digest of the blocks in order.
uint64_t parallelBlocks(int threads, uint64_t blocks, const std::function<void(uint64_t)>& fn) {
    std::vector<uint64_t> d(blocks);
    std::atomic<uint64_t> next{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < threads; ++t)
        ts.emplace_back([&] {
            for (uint64_t b; (b = next.fetch_add(1)) < blocks;) {
                tl_digest = 0xCBF29CE484222325ull;
                fn(b);
                d[b] = tl_digest;
            }
            flushTally();
        });
    for (auto& t : ts)
        t.join();
    tl_digest = 0xCBF29CE484222325ull;
    for (uint64_t v : d) {
        digest(static_cast<uint32_t>(v));
        digest(static_cast<uint32_t>(v >> 32));
    }
    return tl_digest;
}

// The three core ops on scalars and on every lane of the 4-lane forms.
void checkCore(const uint32_t a[4], const uint32_t b[4]) {
    vec4f na{flt(a[0]), flt(a[1]), flt(a[2]), flt(a[3])}, nb{flt(b[0]), flt(b[1]), flt(b[2]), flt(b[3])};
    const vu0_ref::vec4f ra = toRef(na), rb = toRef(nb);
    uint32_t badA = 0, badS = 0, badM = 0;
    const float af[4] = {na.x, na.y, na.z, na.w}, bf[4] = {nb.x, nb.y, nb.z, nb.w};
    for (int k = 0; k < 4; ++k) {
        const uint32_t in[2] = {a[k], b[k]};
        uint32_t w = bits(vu0_ref::ps2_fadd(af[k], bf[k])), g = bits(vu0::ps2_fadd(af[k], bf[k]));
        digest(g);
        if (w != g)
            ++badA, report("ps2_fadd", k, in, 2, w, g);
        w = bits(vu0_ref::ps2_fsub(af[k], bf[k]));
        g = bits(vu0::ps2_fsub(af[k], bf[k]));
        digest(g);
        if (w != g)
            ++badS, report("ps2_fsub", k, in, 2, w, g);
        w = bits(vu0_ref::ps2_fmul(af[k], bf[k]));
        g = bits(vu0::ps2_fmul(af[k], bf[k]));
        digest(g);
        if (w != g)
            ++badM, report("ps2_fmul", k, in, 2, w, g);
    }
    tl.run[ADD] += 4, tl.run[SUB] += 4, tl.run[MUL] += 4;
    tl.bad[ADD] += badA, tl.bad[SUB] += badS, tl.bad[MUL] += badM;
    const uint32_t in8[8] = {a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3]};
    tl.run[ADD4] += 4, tl.run[SUB4] += 4, tl.run[MUL4] += 4;
    if (!same4("vadd", vu0_ref::vadd(ra, rb), vu0::vadd(na, nb), in8, 8))
        ++tl.bad[ADD4];
    if (!same4("vsub", vu0_ref::vsub(ra, rb), vu0::vsub(na, nb), in8, 8))
        ++tl.bad[SUB4];
    if (!same4("vmul", vu0_ref::vmul(ra, rb), vu0::vmul(na, nb), in8, 8))
        ++tl.bad[MUL4];
    // The same sum and products inside rows4n, which rounds another way: a * 1 + b * 1, and a times each lane of b.
    const float zero[4] = {}, ones[4] = {1.0f, 1.0f, 0.0f, 0.0f};
    const float by[16] = {bf[0], 0, 0, 0, bf[1], 0, 0, 0, bf[2], 0, 0, 0, bf[3], 0, 0, 0};
    const vu0_ref::vec4f rz{};
    float sum[4], prod[16];
    vu0::detail_vu0::rows4n(sum, af, bf, zero, zero, ones, 1);
    vu0::detail_vu0::rows4n(prod, af, zero, zero, zero, by, 4);
    tl.run[ROWS] += 5;
    if (!same4("rows4n sum", vu0_ref::mat4_mul_vec4(ra, rb, rz, rz, {1, 1, 0, 0}), {sum[0], sum[1], sum[2], sum[3]},
               in8, 8))
        ++tl.bad[ROWS];
    for (int k = 0; k < 4; ++k)
        if (!same4("rows4n product", vu0_ref::mat4_mul_vec4(ra, rz, rz, rz, {bf[k], 0, 0, 0}),
                   {prod[4 * k], prod[4 * k + 1], prod[4 * k + 2], prod[4 * k + 3]}, in8, 8))
            ++tl.bad[ROWS];
}

// Every public function built on the core, on three random vectors (plus a matrix for mat4_mul_vec4).
void checkComposites(Rng& r, const std::vector<uint32_t>& sp) {
    uint32_t u[28];
    for (int i = 0; i < 28; ++i)
        u[i] = operand(r, i ? u[i - 1] : r.u32(), sp);
    const vec4f a{flt(u[0]), flt(u[1]), flt(u[2]), flt(u[3])}, b{flt(u[4]), flt(u[5]), flt(u[6]), flt(u[7])},
        c{flt(u[8]), flt(u[9]), flt(u[10]), flt(u[11])}, m0{flt(u[12]), flt(u[13]), flt(u[14]), flt(u[15])},
        m1{flt(u[16]), flt(u[17]), flt(u[18]), flt(u[19])}, m2{flt(u[20]), flt(u[21]), flt(u[22]), flt(u[23])};
    const vec4f m3{flt(u[24]), flt(u[25]), flt(u[26]), flt(u[27])};
    const vu0_ref::vec4f ra = toRef(a), rb = toRef(b), rc = toRef(c);
    const float q = c.x;
    uint64_t bad = 0, run = 0;
#define V2(fn)                                                                                                         \
    ++run;                                                                                                             \
    if (!same4(#fn, vu0_ref::fn(ra, rb), vu0::fn(a, b), u, 8))                                                         \
        ++bad;
#define V3(fn)                                                                                                         \
    ++run;                                                                                                             \
    if (!same4(#fn, vu0_ref::fn(rc, ra, rb), vu0::fn(c, a, b), u, 12))                                                 \
        ++bad;
    V2(vadd_xyz)
    V2(vmulbc_xyz_x)
    V2(vmulbc_xyz_y) V2(vmulbc_xyz_z) V2(vmulbc_xyz_w) V2(vaddbc_xyz_w) V3(vmaddbc_xyz_w) V3(vmsubbc_xyz_w)
        V3(vmadd_xyz) V2(vaddbc_x) V2(vaddbc_y) V2(vaddbc_z) V2(vaddbc_w) V2(vsubbc_x) V2(vsubbc_y) V2(vsubbc_z)
            V2(vsubbc_w) V2(vmulbc_x) V2(vmulbc_y) V2(vmulbc_z) V2(vmulbc_w) V2(vmulabc_x) V2(vmulabc_y) V2(vmulabc_z)
                V2(vmulabc_w) V3(vmaddbc_x) V3(vmaddbc_y) V3(vmaddbc_z) V3(vmaddbc_w) V3(vmadd) V3(vmaddabc_x)
                    V3(vmaddabc_y) V3(vmaddabc_z) V3(vmaddabc_w) V2(vaddabc_x) V3(vmsub) V3(vmsubbc_x) V3(vmsubbc_y)
                        V3(vmsubbc_z) V3(vmsubbc_w) V2(vopmula) V3(vopmsub) V2(cross3) V2(quat_rotate) V2(quat_mul)
                            V2(quat_matrix_mul)
#undef V2
#undef V3
                                ++ run;
    if (!same4("vmulq", vu0_ref::vmulq(ra, q), vu0::vmulq(a, q), u, 12))
        ++bad;
    ++run;
    if (!same4("lerp", vu0_ref::lerp(ra, rb, q), vu0::lerp(a, b, q), u, 12))
        ++bad;
    ++run;
    if (!same4("mat4_mul_vec4", vu0_ref::mat4_mul_vec4(toRef(m0), toRef(m1), toRef(m2), toRef(m3), ra),
               vu0::mat4_mul_vec4(m0, m1, m2, m3, a), u, 28))
        ++bad;
    // Four vectors in one call, a special one among them.
    float many[16];
    const vec4f vs[4] = {a, b, c, m3};
    vu0::detail_vu0::rows4n(many, &m0.x, &m1.x, &m2.x, &c.x, &vs[0].x, 4);
    for (int i = 0; i < 4; ++i) {
        ++run;
        const vec4f got{many[4 * i], many[4 * i + 1], many[4 * i + 2], many[4 * i + 3]};
        if (!same4("rows4n", vu0_ref::mat4_mul_vec4(toRef(m0), toRef(m1), toRef(m2), rc, toRef(vs[i])), got, u, 28))
            ++bad;
    }
    ++run;
    if (!same4("normalize3", vu0_ref::normalize3(ra), vu0::normalize3(a), u, 4))
        ++bad;
    ++run;
    if (!same4("quat_axis_y", vu0_ref::quat_axis_y(ra), vu0::quat_axis_y(a), u, 4))
        ++bad;
    ++run;
    if (!same4("quat_axis_z", vu0_ref::quat_axis_z(ra), vu0::quat_axis_z(a), u, 4))
        ++bad;
    {
        vu0_ref::vec4f r0, r1, r2;
        vec4f n0, n1, n2;
        vu0_ref::quat_matrix_rows(ra, r0, r1, r2);
        vu0::quat_matrix_rows(a, n0, n1, n2);
        run += 3;
        bad += !same4("quat_matrix_rows.0", r0, n0, u, 4) + !same4("quat_matrix_rows.1", r1, n1, u, 4) +
               !same4("quat_matrix_rows.2", r2, n2, u, 4);
    }
    const float sc[] = {vu0_ref::dot3(ra, rb),   vu0::dot3(a, b),     vu0_ref::dot4(ra, rb),     vu0::dot4(a, b),
                        vu0_ref::length3(ra),    vu0::length3(a),     vu0_ref::vsqrt(a.x),       vu0::vsqrt(a.x),
                        vu0_ref::vdiv(a.x, b.x), vu0::vdiv(a.x, b.x), vu0_ref::vrsqrt(a.x, b.x), vu0::vrsqrt(a.x, b.x)};
    const char* names[] = {"dot3", "dot4", "length3", "vsqrt", "vdiv", "vrsqrt"};
    for (int i = 0; i < 6; ++i) {
        ++run;
        digest(bits(sc[2 * i + 1]));
        if (bits(sc[2 * i]) != bits(sc[2 * i + 1])) {
            ++bad;
            report(names[i], 0, u, 8, bits(sc[2 * i]), bits(sc[2 * i + 1]));
        }
    }
    const vec4i iv{static_cast<int32_t>(u[0]), static_cast<int32_t>(u[1]), static_cast<int32_t>(u[2]),
                   static_cast<int32_t>(u[3])};
    const vu0_ref::vec4i riv{iv.x, iv.y, iv.z, iv.w};
    run += 4;
    bad += !same4("vitof0", vu0_ref::vitof0(riv), vu0::vitof0(iv), u, 4) +
           !same4("vitof4", vu0_ref::vitof4(riv), vu0::vitof4(iv), u, 4) +
           !same4("vitof12", vu0_ref::vitof12(riv), vu0::vitof12(iv), u, 4) +
           !same4("vitof15", vu0_ref::vitof15(riv), vu0::vitof15(iv), u, 4);
    tl.run[COMP] += run;
    tl.bad[COMP] += bad;
}

// RayCull may only reject a sphere ClipCollisionDirectCallBack's own test rejects. Returns how many it rejected.
uint64_t checkRayCull(Rng& r, const std::vector<uint32_t>& sp, int kind) {
    auto uni = [&](float lo, float hi) { return lo + (hi - lo) * (static_cast<float>(r.u32() >> 8) / 16777216.0f); };
    float v[21];  // the matrix, the centre, the radius, the depth
    if (kind == 0) {
        for (float& x : v)
            x = flt(r.u32());
    } else if (kind == 2) {  // small numbers, so that a flushed product of a denormal and a large value shows
        for (float& x : v)
            x = uni(-3.0f, 3.0f);
    } else {
        for (int i = 0; i < 12; ++i)
            v[i] = uni(-1.0f, 1.0f);
        for (int i = 12; i < 19; ++i)
            v[i] = uni(-1500.0f, 1500.0f);
        v[19] = uni(0.0f, 30.0f);
        v[20] = uni(0.0f, 60.0f);
        for (int i = 0; i < 16; ++i)
            if ((i & 3) == 3)
                v[i] = i == 15 ? 1.0f : 0.0f;
    }
    float* const m = v;
    const float* const c = v + 16;
    float &rad = v[19], &depth = v[20];
    auto through = [&](float* o) {
        vu0::store(o, vu0::mat4_mul_vec4(vu0::load(m), vu0::load(m + 4), vu0::load(m + 8), vu0::load(m + 12),
                                         vec4f{c[0], c[1], c[2], 1.0f}));
    };
    float o[4];
    if (kind == 1) {  // within a few ulp of the cylinder's side, and of either end
        through(o);
        const float k = rad * (1.0f + uni(-2e-6f, 2e-6f)), side = uni(-1.0f, 1.0f);
        m[12] += k * side - o[0];
        m[13] += k * std::sqrt(1.0f - side * side) - o[1];
        const float end = (r.u32() & 1u) ? -rad : depth + rad;
        m[14] += ((r.u32() & 1u) ? end * (1.0f + uni(-2e-6f, 2e-6f)) : uni(0.0f, depth)) - o[2];
    } else if (kind == 2) {
        for (int n = 1 + static_cast<int>(r.u32() % 4); n > 0; --n)
            v[r.u32() % 21] = flt(sp[r.u32() % sp.size()]);
        if (r.u32() & 1u) {  // denormals VU0 reads as 0, against a centre that would make them count
            const uint32_t k = r.u32() % 3;
            for (uint32_t row = 0; row < 3; ++row)
                v[4 * k + row] = flt((r.u32() & 0x80000000u) | (0x00400000u + (r.u32() >> 10)));
            v[16 + k] = flt(0x7E800000u + (r.u32() >> 9));
        }
    }
    through(o);
    const float side2 = o[0] * o[0] + o[1] * o[1], r2 = kind == 2 ? rad : rad * rad;
    const bool cylinder = side2 < rad * rad && -rad < o[2] && o[2] < depth + rad;
    bool capsule = side2 < r2 && (0.0f <= o[2] || o[2] * o[2] < r2);
    if (capsule && !(o[2] <= depth))
        capsule = (o[2] - depth) * (o[2] - depth) < r2;
    const manager::RayCull cull(m, depth);
    const bool a = cull.missesCylinder(c, rad), b = cull.missesCapsule(c, r2);
    tl.run[CULL] += 2;
    tl.bad[CULL] += (a && cylinder) + (b && capsule);
    return static_cast<uint64_t>(a) + b;
}

void line(const char* name, Op op) {
    std::printf("  %-22s %14llu checked  %llu mismatched\n", name, static_cast<unsigned long long>(g_total.run[op]),
                static_cast<unsigned long long>(g_total.bad[op]));
}
void lines(bool composites) {
    line("ps2_fadd", ADD), line("ps2_fsub", SUB), line("ps2_fmul", MUL);
    line("vadd lanes", ADD4), line("vsub lanes", SUB4), line("vmul lanes", MUL4);
    line("rows4n sums, products", ROWS);
    if (composites)
        line("composite results", COMP);
}
uint64_t takeBad() {
    uint64_t bad = 0;
    for (int i = 0; i < NOPS; ++i)
        bad += g_total.bad[i];
    g_total = Tally{};
    return bad;
}

}  // namespace

int main(int argc, char** argv) {
    uint64_t randomPairs = 1000000000ull;
    bool exhaustive = false;
    int threads = static_cast<int>(std::thread::hardware_concurrency());
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--random" && i + 1 < argc)
            randomPairs = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--exhaustive")
            exhaustive = true;
        else if (a == "--threads" && i + 1 < argc)
            threads = std::atoi(argv[++i]);
        else {
            std::printf("usage: test_vu0_simd [--random N] [--exhaustive] [--threads T]\n");
            return 2;
        }
    }
    if (threads < 1)
        threads = 1;
    const std::vector<uint32_t> sp = specialSet();

    // (a) every ordered pair of specials, the pair in each lane and the other lanes from the set.
    const uint64_t n = sp.size();
    const uint64_t dSpecial = parallelBlocks(threads, n, [&](uint64_t i) {
        for (uint64_t j = 0; j < n; ++j)
            for (int lane = 0; lane < 4; ++lane) {
                uint32_t a[4], b[4];
                for (int k = 0; k < 4; ++k) {
                    a[k] = sp[(i + 7 * k + 1) % n];
                    b[k] = sp[(j + 13 * k + 5) % n];
                }
                a[lane] = sp[i];
                b[lane] = sp[j];
                checkCore(a, b);
            }
    });
    std::printf("special pairs (%llu operands, all ordered pairs x 4 lanes):\n", static_cast<unsigned long long>(n));
    lines(false);
    std::printf("  digest %016llx\n", static_cast<unsigned long long>(dSpecial));
    uint64_t totalBad = takeBad();

    // (b) random pairs, four independent lanes per call.
    const uint64_t calls = randomPairs / 4, kBlock = 1ull << 16;
    const uint64_t dRandom = parallelBlocks(threads, (calls + kBlock - 1) / kBlock, [&](uint64_t blk) {
        Rng r{0x5EED0000ull + blk * 0x1000193ull};
        const uint64_t lo = blk * kBlock, hi = lo + kBlock < calls ? lo + kBlock : calls;
        for (uint64_t i = lo; i < hi; ++i) {
            uint32_t a[4], b[4];
            for (int k = 0; k < 4; ++k) {
                a[k] = operand(r, r.u32(), sp);
                b[k] = operand(r, a[k], sp);
            }
            checkCore(a, b);
            if ((i & 63u) == 0)
                checkComposites(r, sp);
        }
    });
    std::printf("random lane pairs (%llu):\n", static_cast<unsigned long long>(calls * 4));
    lines(true);
    std::printf("  digest %016llx\n", static_cast<unsigned long long>(dRandom));
    totalBad += takeBad();

    // (c) spheres against a ray: random bits, the test's own edge, special values.
    std::atomic<uint64_t> culled{0};
    parallelBlocks(threads, (calls + kBlock - 1) / kBlock, [&](uint64_t blk) {
        Rng r{0xC0110000ull + blk * 0x1000193ull};
        uint64_t n = 0;
        for (uint64_t i = 0; i < kBlock; ++i)
            n += checkRayCull(r, sp, static_cast<int>(i % 4));
        culled += n;
    });
    std::printf("ray culling (%llu rejected early):\n", static_cast<unsigned long long>(culled.load()));
    line("wrongly rejected", CULL);
    totalBad += takeBad() + (culled.load() == 0);

    // (d) all 2^32 patterns against each fixed operand, in both orders and in lane (pattern & 3).
    if (exhaustive) {
        const uint32_t fixed[] = {0x00000000u, 0x80000000u, 0x00000001u, 0x807FFFFFu, 0x00800000u, 0x3F800000u,
                                  0xBF800000u, 0x3FC00001u, 0x4B7FFFFFu, 0x33800000u, 0xB3FFFFFFu, 0x7F7FFFFFu,
                                  0xFF7FFFFFu, 0x7F800000u, 0xFFC00000u, 0x1F800000u, 0x5F800000u};
        uint64_t dExh = 0xCBF29CE484222325ull;
        for (uint32_t f : fixed) {
            const uint64_t d = parallelBlocks(threads, 1ull << 14, [&](uint64_t blk) {
                const uint64_t lo = blk << 16, hi = lo + (1ull << 16);
                uint64_t bad = 0;
                for (uint64_t i = lo; i < hi; ++i) {
                    const uint32_t x0 = static_cast<uint32_t>(i) << 2;
                    const vec4f va{flt(x0), flt(x0 | 1u), flt(x0 | 2u), flt(x0 | 3u)},
                        vf{flt(f), flt(f), flt(f), flt(f)};
                    const uint32_t in[2] = {x0, f};
                    bad += !same4("vadd(x,f)", vu0_ref::vadd(toRef(va), toRef(vf)), vu0::vadd(va, vf), in, 2);
                    bad += !same4("vadd(f,x)", vu0_ref::vadd(toRef(vf), toRef(va)), vu0::vadd(vf, va), in, 2);
                    bad += !same4("vmul(x,f)", vu0_ref::vmul(toRef(va), toRef(vf)), vu0::vmul(va, vf), in, 2);
                    for (int k = 0; k < 4; ++k) {
                        const float x = flt(x0 | static_cast<uint32_t>(k));
                        bad += bits(vu0_ref::ps2_fadd(x, flt(f))) != bits(vu0::ps2_fadd(x, flt(f)));
                        bad += bits(vu0_ref::ps2_fmul(flt(f), x)) != bits(vu0::ps2_fmul(flt(f), x));
                    }
                }
                tl.run[EXH] += (hi - lo) * 20;
                tl.bad[EXH] += bad;
            });
            for (int i = 0; i < 2; ++i)
                dExh = (dExh ^ (d >> (32 * i))) * 0x100000001B3ull;
        }
        std::printf("exhaustive (2^32 patterns x %zu operands, vadd both orders, vmul, scalar add/mul):\n",
                    sizeof(fixed) / sizeof(fixed[0]));
        line("lane results", EXH);
        std::printf("  digest %016llx\n", static_cast<unsigned long long>(dExh));
        totalBad += takeBad();
    }

    std::printf("%s: %llu mismatch(es)\n", totalBad ? "FAIL" : "PASS", static_cast<unsigned long long>(totalBad));
    return totalBad ? 1 : 0;
}
