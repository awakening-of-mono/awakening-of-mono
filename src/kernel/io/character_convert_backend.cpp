// Host character converter: each function names the function of the
// project's Python converter that it reproduces, and the output is byte-identical to that converter's.
#include "character_convert_backend.h"
#include <cstdint>

#include "character_bone_map_data.h"
#include "character_voice_backend.h"
#include "../../manager/asset/gs_swizzle_backend.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace kernel {
namespace character {

Recipe monoRecipe() {
    Recipe r;
    r.boneMap = boneMapData();
    return r;
}

std::string stamp(const Recipe& recipe) {
    std::string voice = "none";
    std::ifstream f(recipe.voicePatch, std::ios::binary);
    uint8_t head[68] = {};
    if (!recipe.voicePatch.empty() && f.read(reinterpret_cast<char*>(head), sizeof head)) {
        char b[16];
        std::snprintf(b, sizeof b, "%08x", voiceU32(head + 40));
        voice = b;
    }

    return "aom-character-convert 28 " + recipe.name + " " + recipe.build + " bonemap " + recipe.boneMap.md5 +
           " voice " + voice + "\n";
}

namespace {

using Bytes = std::vector<uint8_t>;
using Vec3 = std::array<double, 3>;
using Mat3 = std::array<Vec3, 3>;    // row-major M[i][j]
using Quat = std::array<double, 4>;  // (w, x, y, z)
using Infl = std::vector<std::pair<int, double>>;

[[noreturn]] void fail(const std::string& why) {
    throw std::runtime_error(why);
}

std::string hex8(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%08x", v);
    return b;
}

void need(const Bytes& b, size_t o, size_t n) {
    if (o + n > b.size() || o + n < o)
        fail("read past the end of a buffer");
}
uint32_t u32(const Bytes& b, size_t o) {
    need(b, o, 4);
    uint32_t v;
    std::memcpy(&v, b.data() + o, 4);
    return v;
}
int32_t i32(const Bytes& b, size_t o) {
    return static_cast<int32_t>(u32(b, o));
}
int16_t i16(const Bytes& b, size_t o) {
    need(b, o, 2);
    int16_t v;
    std::memcpy(&v, b.data() + o, 2);
    return v;
}
double f32(const Bytes& b, size_t o) {
    need(b, o, 4);
    float v;
    std::memcpy(&v, b.data() + o, 4);
    return v;
}
void put32(Bytes& b, size_t o, uint32_t v) {
    need(b, o, 4);
    std::memcpy(b.data() + o, &v, 4);
}
void putf(Bytes& b, size_t o, double v) {
    need(b, o, 4);
    const float f = static_cast<float>(v);
    std::memcpy(b.data() + o, &f, 4);
}
void put16(Bytes& b, size_t o, int16_t v) {
    need(b, o, 2);
    std::memcpy(b.data() + o, &v, 2);
}
void app32(Bytes& b, uint32_t v) {
    const size_t o = b.size();
    b.resize(o + 4);
    std::memcpy(b.data() + o, &v, 4);
}
void appf(Bytes& b, double v) {
    const float f = static_cast<float>(v);
    const size_t o = b.size();
    b.resize(o + 4);
    std::memcpy(b.data() + o, &f, 4);
}
void app(Bytes& a, const Bytes& b) {
    a.insert(a.end(), b.begin(), b.end());
}
void appStr(Bytes& a, const std::string& s) {
    a.insert(a.end(), s.begin(), s.end());
}
void padTo(Bytes& b, size_t align) {
    while (b.size() % align)
        b.push_back(0);
}
Bytes slice(const Bytes& b, size_t a, size_t e) {
    a = std::min(a, b.size());
    e = std::min(std::max(e, a), b.size());
    return Bytes(b.begin() + a, b.begin() + e);
}
Bytes bytesOf(const std::string& s) {
    return Bytes(s.begin(), s.end());
}
std::string strOf(const Bytes& b) {
    return std::string(b.begin(), b.end());
}
std::string rstripNul(const Bytes& b) {
    size_t n = b.size();
    while (n && b[n - 1] == 0)
        --n;
    return std::string(b.begin(), b.begin() + n);
}
std::string cstrAt(const Bytes& b, size_t o) {
    if (o > b.size())
        fail("string past the end of a buffer");
    const auto it = std::find(b.begin() + o, b.end(), 0);
    if (it == b.end())
        fail("unterminated string");
    return std::string(b.begin() + o, it);
}
bool startsWith(const std::string& s, const std::string& p) {
    return s.compare(0, p.size(), p) == 0;
}
bool endsWith(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;
}

// ------------------------------------------------------------------------- double math, numpy order

Vec3 add(const Vec3& a, const Vec3& b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
Vec3 sub(const Vec3& a, const Vec3& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vec3 mul(double s, const Vec3& a) {
    return {s * a[0], s * a[1], s * a[2]};
}
double dot(const Vec3& a, const Vec3& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
double norm(const Vec3& a) {
    return std::sqrt(dot(a, a));
}
Vec3 vmin(const Vec3& a, const Vec3& b) {
    return {std::min(a[0], b[0]), std::min(a[1], b[1]), std::min(a[2], b[2])};
}
Vec3 vmax(const Vec3& a, const Vec3& b) {
    return {std::max(a[0], b[0]), std::max(a[1], b[1]), std::max(a[2], b[2])};
}
Mat3 eye() {
    return {Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
}
Mat3 zeros3() {
    return {Vec3{0, 0, 0}, Vec3{0, 0, 0}, Vec3{0, 0, 0}};
}
Mat3 madd(const Mat3& a, const Mat3& b) {
    Mat3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = a[i][j] + b[i][j];
    return r;
}
Mat3 mscale(double s, const Mat3& a) {
    Mat3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = s * a[i][j];
    return r;
}
Mat3 transpose(const Mat3& a) {
    Mat3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = a[j][i];
    return r;
}
// numpy (OpenBLAS dgemv_t) for a C-contiguous 3x3 @ vector.
Vec3 gemvC(const Mat3& m, const Vec3& v) {
    Vec3 y;
    for (int i = 0; i < 3; ++i)
        y[i] = std::fma(m[i][2], v[2], std::fma(m[i][0], v[0], m[i][1] * v[1]));
    return y;
}
// numpy for a Fortran-ordered 3x3 (a transposed view) @ vector: the plain sum.
Vec3 gemvF(const Mat3& m, const Vec3& v) {
    Vec3 y;
    for (int i = 0; i < 3; ++i)
        y[i] = m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2];
    return y;
}
// numpy (OpenBLAS dgemm) for C-contiguous 3x3 @ 3x3.
Mat3 gemm(const Mat3& a, const Mat3& b) {
    Mat3 c;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            c[i][j] = std::fma(a[i][2], b[2][j], std::fma(a[i][1], b[1][j], a[i][0] * b[0][j]));
    return c;
}
// The tool's _mm: each entry the plain left-to-right sum.
Mat3 gemmPlain(const Mat3& a, const Mat3& b) {
    Mat3 c;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            c[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    return c;
}
Mat3 outer(const Vec3& a, const Vec3& b) {
    Mat3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = a[i] * b[j];
    return r;
}
double det3(const Mat3& m) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}
// np.linalg.inv on this numpy's OpenBLAS (dgesv): left-looking getf2 (column update as a plain dot,
// scaled by the pivot's reciprocal), then the identity solved by trsm (forward with fma, backward by
// the reciprocal diagonal). Bit-exact against np.linalg.inv on 4300 random and rotation matrices.
Mat3 inv3(const Mat3& m) {
    Mat3 a = m;
    int perm[3];
    for (int j = 0; j < 3; ++j) {
        double b[3] = {a[0][j], a[1][j], a[2][j]};
        for (int i = 0; i < j; ++i)
            if (perm[i] != i)
                std::swap(b[i], b[perm[i]]);
        for (int i = 1; i < j; ++i)
            for (int k = 0; k < i; ++k)
                b[i] = b[i] - b[k] * a[i][k];
        for (int i = j; i < 3; ++i) {
            double s = 0.0;
            for (int k = 0; k < j; ++k)
                s = s + a[i][k] * b[k];
            b[i] = b[i] - s;
        }
        int jp = j;
        for (int i = j + 1; i < 3; ++i)
            if (std::fabs(b[i]) > std::fabs(b[jp]))
                jp = i;
        perm[j] = jp;
        if (jp != j) {
            std::swap(b[j], b[jp]);
            for (int k = 0; k < j; ++k)
                std::swap(a[j][k], a[jp][k]);
        }
        if (b[j] == 0.0)
            fail("singular matrix");
        const double r = 1.0 / b[j];
        for (int i = j + 1; i < 3; ++i)
            b[i] = b[i] * r;
        for (int i = 0; i < 3; ++i)
            a[i][j] = b[i];
    }
    Mat3 B = eye();
    for (int i = 0; i < 3; ++i)
        if (perm[i] != i)
            std::swap(B[i], B[perm[i]]);
    for (int c = 0; c < 3; ++c) {
        for (int i = 0; i < 3; ++i)
            for (int k = i + 1; k < 3; ++k)
                B[k][c] = std::fma(-B[i][c], a[k][i], B[k][c]);
        for (int i = 2; i >= 0; --i) {
            B[i][c] = B[i][c] * (1.0 / a[i][i]);
            for (int k = 0; k < i; ++k)
                B[k][c] = B[k][c] - B[i][c] * a[k][i];
        }
    }
    return B;
}
// One-sided Jacobi SVD of a 3x3: h = W diag(s) Z^T, singular values descending. The Python tool's
// _svd3 is this function line for line (numpy's LAPACK SVD differs per CPU kernel).
void svd3(const Mat3& h, Mat3& W, Vec3& s, Mat3& Z) {
    Mat3 a = h;  // columns are orthogonalised in place
    Z = eye();
    for (int sweep = 0; sweep < 60; ++sweep) {
        double off = 0;
        for (int p = 0; p < 2; ++p)
            for (int q = p + 1; q < 3; ++q) {
                double alpha = 0, beta = 0, gamma = 0;
                for (int i = 0; i < 3; ++i) {
                    alpha += a[i][p] * a[i][p];
                    beta += a[i][q] * a[i][q];
                    gamma += a[i][p] * a[i][q];
                }
                if (gamma == 0.0)
                    continue;
                off = std::max(off, std::fabs(gamma) / std::sqrt(alpha * beta));
                const double zeta = (beta - alpha) / (2 * gamma);
                const double t = (zeta >= 0 ? 1.0 : -1.0) / (std::fabs(zeta) + std::sqrt(1 + zeta * zeta));
                const double c = 1 / std::sqrt(1 + t * t), sn = c * t;
                for (int i = 0; i < 3; ++i) {
                    const double ap = a[i][p], aq = a[i][q];
                    a[i][p] = c * ap - sn * aq;
                    a[i][q] = sn * ap + c * aq;
                    const double zp = Z[i][p], zq = Z[i][q];
                    Z[i][p] = c * zp - sn * zq;
                    Z[i][q] = sn * zp + c * zq;
                }
            }
        if (off < 1e-17)
            break;
    }
    int order[3] = {0, 1, 2};
    Vec3 sv;
    for (int j = 0; j < 3; ++j)
        sv[j] = std::sqrt(a[0][j] * a[0][j] + a[1][j] * a[1][j] + a[2][j] * a[2][j]);
    std::stable_sort(order, order + 3, [&](int x, int y) { return sv[x] > sv[y]; });
    Mat3 zs, ws;
    for (int k = 0; k < 3; ++k) {
        const int j = order[k];
        s[k] = sv[j];
        for (int i = 0; i < 3; ++i) {
            zs[i][k] = Z[i][j];
            ws[i][k] = sv[j] > 0 ? a[i][j] / sv[j] : 0.0;
        }
    }
    if (!(s[2] > 1e-300 && s[2] > s[0] * 1e-14)) {
        const Vec3 u0{ws[0][0], ws[1][0], ws[2][0]}, u1{ws[0][1], ws[1][1], ws[2][1]};
        const Vec3 u2{u0[1] * u1[2] - u0[2] * u1[1], u0[2] * u1[0] - u0[0] * u1[2], u0[0] * u1[1] - u0[1] * u1[0]};
        for (int i = 0; i < 3; ++i)
            ws[i][2] = u2[i];
    }
    W = ws;
    Z = zs;
}
// numpy round(): half to even.
std::int32_t roundHalfEven(double v) {
    return static_cast<std::int32_t>(std::nearbyint(v));
}
int16_t qnormal(double c) {
    const double r = static_cast<double>(roundHalfEven(c * 4096.0));
    return static_cast<int16_t>(std::max(-32768.0, std::min(32767.0, r)));
}

// numpy's add.reduce over a contiguous float64 run (pairwise_sum).
double pairwiseSum(const double* a, size_t n) {
    if (n < 8) {
        double s = 0.0;
        for (size_t i = 0; i < n; ++i)
            s += a[i];
        return s;
    }
    if (n <= 128) {
        double r[8];
        for (int j = 0; j < 8; ++j)
            r[j] = a[j];
        size_t i = 8;
        for (; i < n - (n % 8); i += 8)
            for (int j = 0; j < 8; ++j)
                r[j] += a[i + j];
        double s = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        for (; i < n; ++i)
            s += a[i];
        return s;
    }
    size_t n2 = n / 2;
    n2 -= n2 % 8;
    return pairwiseSum(a, n2) + pairwiseSum(a + n2, n - n2);
}

// ------------------------------------------------------------------------- xff (write_xff2_def.py)

constexpr uint32_t kBase = 0x40010000;

struct Sym {
    uint32_t name = 0, value = 0, size = 0;
    uint8_t info = 0, other = 0;
    uint16_t shndx = 0;
};
Sym readSym(const Bytes& x, size_t o) {
    Sym s;
    s.name = u32(x, o);
    s.value = u32(x, o + 4);
    s.size = u32(x, o + 8);
    need(x, o + 12, 4);
    s.info = x[o + 12];
    s.other = x[o + 13];
    std::memcpy(&s.shndx, x.data() + o + 14, 2);
    return s;
}
void writeSym(Bytes& out, size_t o, const Sym& s) {
    put32(out, o, s.name);
    put32(out, o + 4, s.value);
    put32(out, o + 8, s.size);
    out[o + 12] = s.info;
    out[o + 13] = s.other;
    std::memcpy(out.data() + o + 14, &s.shndx, 2);
}
using Words = std::vector<uint32_t>;
Words words(const Bytes& x, size_t o, size_t n) {
    Words w(n);
    for (size_t i = 0; i < n; ++i)
        w[i] = u32(x, o + 4 * i);
    return w;
}
void putWords(Bytes& out, size_t o, const Words& w) {
    for (size_t i = 0; i < w.size(); ++i)
        put32(out, o + 4 * i, w[i]);
}

struct Decoded {
    Words w;
    std::vector<Words> secs, blks;
    std::vector<Sym> syms;
};
Decoded decode(const Bytes& x) {
    Decoded d;
    d.w = words(x, 0, 28);
    for (uint32_t i = 0; i < d.w[16]; ++i)
        d.secs.push_back(words(x, d.w[23] + 32 * i, 8));
    for (uint32_t i = 0; i < d.w[9]; ++i)
        d.syms.push_back(readSym(x, d.w[21] + 16 * i));
    for (uint32_t i = 0; i < d.w[14]; ++i)
        d.blks.push_back(words(x, d.w[25] + 28 * i, 7));
    return d;
}

struct Rel {
    uint32_t off, si, rt, add;
};
struct Global {
    std::string name;
    uint32_t addr, size, sec;
};
struct Content {
    std::map<uint32_t, Bytes> secs;
    std::vector<Global> globals;
    std::map<uint32_t, std::vector<Rel>> rel;
};

uint32_t bfdHash(const std::string& s) {
    uint32_t h = 0;
    for (unsigned char c : s) {
        h = h + c + (static_cast<uint32_t>(c) << 17);
        h ^= h >> 2;
    }
    const uint32_t n = static_cast<uint32_t>(s.size());
    h = h + n + (n << 17);
    h ^= h >> 2;
    return h;
}

Content extract(const Bytes& x) {
    const Decoded d = decode(x);
    const uint32_t nloc = d.w[3] + 1;
    const uint32_t strt = d.w[22];
    Content c;
    for (size_t i = 0; i < d.secs.size(); ++i)
        if (d.secs[i][4] == 1 && d.secs[i][2])
            c.secs[static_cast<uint32_t>(i)] = slice(x, d.secs[i][7], d.secs[i][7] + d.secs[i][2]);
    for (size_t i = nloc; i < d.syms.size(); ++i)
        c.globals.push_back({cstrAt(x, strt + d.syms[i].name), d.syms[i].value, d.syms[i].size, d.syms[i].shndx});
    for (const Words& b : d.blks)
        if (b[1]) {
            std::vector<Rel> rows;
            for (uint32_t j = 0; j < b[1]; ++j) {
                const uint32_t off = u32(x, b[5] + 8 * j), info = u32(x, b[5] + 8 * j + 4);
                rows.push_back({off, info >> 8, info & 0xFF, u32(x, b[6] + 8 * j)});
            }
            c.rel[b[2]] = rows;
        }
    return c;
}

Bytes build(const Bytes& donor, const Content& content) {
    const Decoded d = decode(donor);
    const size_t nsec = d.secs.size();
    const uint32_t nloc = d.w[3] + 1;
    const Bytes shname = slice(donor, d.w[26], d.w[26] + 4 * nsec);
    size_t shstrI = nsec;
    for (size_t i = 0; i < nsec; ++i)
        if (d.secs[i][4] == 3) {
            shstrI = i;
            break;
        }
    if (shstrI == nsec)
        fail("xff donor has no string table section");
    const uint32_t shstrSize = d.secs[shstrI][2];
    const Bytes shstr = slice(donor, d.w[20], d.w[20] + shstrSize);
    std::vector<Global> glob = content.globals;
    std::stable_sort(glob.begin(), glob.end(),
                     [](const Global& a, const Global& b) { return bfdHash(a.name) % 4051 < bfdHash(b.name) % 4051; });
    const uint32_t nsym = nloc + static_cast<uint32_t>(glob.size());
    auto al = [](size_t n, size_t a) { return (n + a - 1) / a * a; };
    size_t o = 0x70;
    const size_t oShname = o;
    o += 4 * nsec;
    const size_t oSect = o;
    o += 32 * nsec;
    const size_t oSymaddr = o;
    o += 4 * nsym;
    const size_t oBlk = o;
    o += 28 * d.blks.size();
    const size_t oShstr = o;
    o += shstrSize;
    std::map<size_t, size_t> dataOff;
    for (size_t i = 0; i < nsec; ++i)
        if (d.secs[i][4] == 1 && d.secs[i][2]) {
            o = al(o, d.secs[i][3]);
            dataOff[i] = o;
            const auto it = content.secs.find(static_cast<uint32_t>(i));
            if (it == content.secs.end())
                fail("xff build: no content for a section");
            o += it->second.size();
        }
    size_t symtabI = nsec;
    for (size_t i = 0; i < nsec; ++i)
        if (d.secs[i][4] == 2) {
            symtabI = i;
            break;
        }
    if (symtabI == nsec)
        fail("xff donor has no symbol table");
    o = al(o, d.secs[symtabI][3]);
    const size_t oSym = o;
    o += 16 * nsym;
    Bytes strtab{0};
    std::vector<uint32_t> nameOff;
    for (const Global& g : glob) {
        nameOff.push_back(static_cast<uint32_t>(strtab.size()));
        appStr(strtab, g.name);
        strtab.push_back(0);
    }
    const size_t oStr = o;
    o += strtab.size();
    o = al(o, 4);
    std::vector<uint32_t> relSecs;
    for (const Words& b : d.blks)
        if (b[1] != 0)
            relSecs.push_back(b[2]);
    auto relOf = [&](uint32_t s) -> const std::vector<Rel>& {
        const auto it = content.rel.find(s);
        if (it == content.rel.end())
            fail("xff build: no relocations for a relocated section");
        return it->second;
    };
    std::map<uint32_t, size_t> entOff, addOff;
    for (uint32_t s : relSecs) {
        entOff[s] = o;
        o += 8 * relOf(s).size();
    }
    for (uint32_t s : relSecs) {
        addOff[s] = o;
        o += 8 * relOf(s).size();
    }
    const size_t total = o;
    Bytes out(total, 0);
    Words hw = d.w;
    hw[5] = static_cast<uint32_t>(total);
    hw[8] = static_cast<uint32_t>(kBase + oShstr);
    hw[9] = nsym;
    hw[10] = static_cast<uint32_t>(kBase + oSym);
    hw[11] = static_cast<uint32_t>(kBase + oStr);
    hw[12] = static_cast<uint32_t>(kBase + oSect);
    hw[13] = static_cast<uint32_t>(kBase + oSymaddr);
    hw[15] = static_cast<uint32_t>(kBase + oBlk);
    hw[17] = static_cast<uint32_t>(kBase + oShname);
    hw[18] = static_cast<uint32_t>(kBase + oShstr);
    bool sh = false;
    for (const Global& g : glob)
        if (startsWith(g.name, "SH_")) {
            hw[19] = g.addr;
            sh = true;
            break;
        }
    if (!sh)
        fail("xff build: no SH_ global");
    hw[20] = static_cast<uint32_t>(oShstr);
    hw[21] = static_cast<uint32_t>(oSym);
    hw[22] = static_cast<uint32_t>(oStr);
    hw[23] = static_cast<uint32_t>(oSect);
    hw[24] = static_cast<uint32_t>(oSymaddr);
    hw[25] = static_cast<uint32_t>(oBlk);
    hw[26] = static_cast<uint32_t>(oShname);
    hw[27] = static_cast<uint32_t>(oShstr);
    putWords(out, 0, hw);
    std::copy(shname.begin(), shname.end(), out.begin() + oShname);
    for (size_t i = 0; i < nsec; ++i) {
        Words s = d.secs[i];
        if (dataOff.count(i)) {
            s[1] = static_cast<uint32_t>(kBase + dataOff[i]);
            s[2] = static_cast<uint32_t>(content.secs.at(static_cast<uint32_t>(i)).size());
            s[7] = static_cast<uint32_t>(dataOff[i]);
        } else if (i == symtabI) {
            s[1] = static_cast<uint32_t>(kBase + oSym);
            s[2] = 16 * nsym;
            s[7] = static_cast<uint32_t>(oSym);
        } else if (s[4] == 3 && i != shstrI) {
            s[2] = static_cast<uint32_t>(strtab.size());
        } else if (s[4] == 9 && s[2]) {
            size_t prog = 0;
            bool any = false;
            for (const auto& kv : dataOff)
                if (kv.first < i) {
                    prog = kv.first;
                    any = true;
                }
            if (!any)
                fail("xff build: relocation section before any data");
            const auto it = content.rel.find(static_cast<uint32_t>(prog));
            s[2] = it == content.rel.end() ? 0 : static_cast<uint32_t>(8 * it->second.size());
        }
        putWords(out, oSect + 32 * i, s);
    }
    for (uint32_t i = 0; i < nsym; ++i)
        put32(out, oSymaddr + 4 * i, i >= nloc ? glob[i - nloc].addr : 0);
    size_t first = o;
    if (!entOff.empty()) {
        first = SIZE_MAX;
        for (const auto& kv : entOff)
            first = std::min(first, kv.second);
    }
    for (size_t i = 0; i < d.blks.size(); ++i) {
        Words b = d.blks[i];
        const uint32_t s = b[2];
        if (b[1] != 0) {
            b[1] = static_cast<uint32_t>(relOf(s).size());
            b[3] = static_cast<uint32_t>(kBase + entOff[s]);
            b[4] = static_cast<uint32_t>(kBase + addOff[s]);
            b[5] = static_cast<uint32_t>(entOff[s]);
            b[6] = static_cast<uint32_t>(addOff[s]);
        } else {
            b[3] = b[4] = static_cast<uint32_t>(kBase + first);
            b[5] = b[6] = static_cast<uint32_t>(first);
        }
        putWords(out, oBlk + 28 * i, b);
    }
    std::copy(shstr.begin(), shstr.end(), out.begin() + oShstr);
    for (const auto& kv : dataOff) {
        const Bytes& s = content.secs.at(static_cast<uint32_t>(kv.first));
        std::copy(s.begin(), s.end(), out.begin() + kv.second);
    }
    for (uint32_t i = 0; i < nloc; ++i)
        writeSym(out, oSym + 16 * i, d.syms.at(i));
    for (size_t k = 0; k < glob.size(); ++k) {
        Sym s;
        s.name = nameOff[k];
        s.value = glob[k].addr;
        s.size = glob[k].size;
        s.info = 0x11;
        s.other = 0;
        s.shndx = static_cast<uint16_t>(glob[k].sec);
        writeSym(out, oSym + 16 * (nloc + k), s);
    }
    std::copy(strtab.begin(), strtab.end(), out.begin() + oStr);
    for (uint32_t s : relSecs) {
        const auto& rows = relOf(s);
        for (size_t j = 0; j < rows.size(); ++j) {
            put32(out, entOff[s] + 8 * j, rows[j].off);
            put32(out, entOff[s] + 8 * j + 4, (rows[j].si << 8) | rows[j].rt);
            put32(out, addOff[s] + 8 * j, rows[j].add);
            put32(out, addOff[s] + 8 * j + 4, 0);
        }
    }
    return out;
}

// ------------------------------------------------------------------------- group blobs (pack_nico_group.py)

constexpr size_t kDataAlign = 2048;

struct Sub {
    uint32_t elem = 0, field = 0;
    Bytes path, data, pad;
};
struct Payload {
    Bytes name;
    std::vector<Sub> subs;
};
struct Entry {
    uint32_t type = 0, hash = 0;
    Bytes nameRaw, xff;
    bool hasPl = false;
    Payload pl;
    std::string name() const { return rstripNul(nameRaw); }
};
using Entries = std::vector<Entry>;

Payload parsePayload(const Bytes& p) {
    const uint32_t nsub = u32(p, 0), nl = u32(p, 4);
    size_t o = 8 + nl;
    Payload out;
    out.name = slice(p, 8, 8 + nl);
    for (uint32_t k = 0; k < nsub; ++k) {
        Sub s;
        s.elem = u32(p, o);
        s.field = u32(p, o + 4);
        const uint32_t pl = u32(p, o + 8), dl = u32(p, o + 12), padl = u32(p, o + 16);
        o += 20;
        need(p, o, pl);
        s.path = slice(p, o, o + pl);
        o += pl;
        s.pad = slice(p, o, o + padl);
        o += padl;
        need(p, o, dl);
        s.data = slice(p, o, o + dl);
        o += dl;
        out.subs.push_back(std::move(s));
    }
    if (o != p.size())
        fail("payload parse ended early");
    return out;
}

Bytes writePayload(const Payload& pl, size_t start) {
    Bytes b;
    app32(b, static_cast<uint32_t>(pl.subs.size()));
    app32(b, static_cast<uint32_t>(pl.name.size()));
    app(b, pl.name);
    for (const Sub& s : pl.subs) {
        const size_t here = start + b.size() + 20 + s.path.size();
        const size_t padl = (kDataAlign - here % kDataAlign) % kDataAlign;
        app32(b, s.elem);
        app32(b, s.field);
        app32(b, static_cast<uint32_t>(s.path.size()));
        app32(b, static_cast<uint32_t>(s.data.size()));
        app32(b, static_cast<uint32_t>(padl));
        app(b, s.path);
        b.insert(b.end(), padl, 0);
        app(b, s.data);
    }
    return b;
}

Entries parseGroup(const Bytes& blob) {
    const uint32_t n = u32(blob, 0);
    std::vector<Words> toc;
    for (uint32_t i = 0; i < n; ++i)
        toc.push_back(words(blob, 4 + 16 * i, 4));
    size_t o = 4 + 16ull * n;
    Entries ents;
    for (const Words& t : toc) {
        const uint32_t nl = u32(blob, o), xs = u32(blob, o + 4);
        Entry e;
        e.type = t[0];
        e.hash = t[1];
        e.nameRaw = slice(blob, o + 8, o + 8 + nl);
        e.xff = slice(blob, o + 8 + nl, o + 8 + nl + xs);
        o += 8 + nl + xs;
        ents.push_back(std::move(e));
    }
    for (size_t i = 0; i < ents.size(); ++i) {
        const uint32_t f3 = toc[i][3];
        need(blob, o, f3);
        if (f3) {
            ents[i].hasPl = true;
            ents[i].pl = parsePayload(slice(blob, o, o + f3));
        }
        o += f3;
    }
    if (o != blob.size())
        fail("group parse ended early");
    return ents;
}

Bytes writeGroup(const Entries& ents) {
    const size_t n = ents.size();
    Bytes body;
    for (const Entry& e : ents) {
        app32(body, static_cast<uint32_t>(e.nameRaw.size()));
        app32(body, static_cast<uint32_t>(e.xff.size()));
        app(body, e.nameRaw);
        app(body, e.xff);
    }
    size_t pos = 4 + 16 * n + body.size();
    std::vector<Bytes> pays;
    for (const Entry& e : ents) {
        pays.push_back(e.hasPl ? writePayload(e.pl, pos) : Bytes());
        pos += pays.back().size();
    }
    Bytes out;
    app32(out, static_cast<uint32_t>(n));
    for (size_t i = 0; i < n; ++i) {
        app32(out, ents[i].type);
        app32(out, ents[i].hash);
        app32(out, static_cast<uint32_t>(8 + ents[i].nameRaw.size() + ents[i].xff.size()));
        app32(out, static_cast<uint32_t>(pays[i].size()));
    }
    app(out, body);
    for (const Bytes& p : pays)
        app(out, p);
    return out;
}

uint32_t makeHash(const std::string& s) {
    if (s.empty() || s == "NULL")
        return 0;
    uint32_t h = 0;
    const size_t n = s.size();
    for (size_t outer = 0; outer < 2; ++outer)
        for (size_t i = outer; i < n; i += 2) {
            const int32_t c = static_cast<int8_t>(s[i]);
            h = h * 77u + static_cast<uint32_t>(c - 45);
        }
    return h;
}

struct DefParts {
    uint32_t s1 = 0, count = 0, defOff = 0, sh = 0;
    std::vector<std::array<uint32_t, 3>> A;
    size_t nB = 0;
    std::map<uint32_t, Rel> rel1;
    Content c;
    Decoded d;
};
const Global& shGlobal(const Content& c) {
    for (const Global& g : c.globals)
        if (startsWith(g.name, "SH_"))
            return g;
    fail("def has no SH_ global");
}
DefParts defParts(const Bytes& x) {
    DefParts p;
    p.d = decode(x);
    p.c = extract(x);
    const Global& sh = shGlobal(p.c);
    p.sh = sh.addr;
    p.s1 = p.d.secs.at(1)[7];
    const Words shw = words(x, p.s1 + sh.addr, 10);
    for (uint32_t i = 0; i < shw[6]; ++i)
        p.A.push_back({u32(x, p.s1 + 12 * i), u32(x, p.s1 + 12 * i + 4), u32(x, p.s1 + 12 * i + 8)});
    if (p.c.rel.count(1))
        for (const Rel& r : p.c.rel.at(1))
            p.rel1[r.off] = r;
    p.nB = (shw[8] && p.rel1.count(sh.addr + 36)) ? shw[8] : 0;
    p.count = shw[3];
    p.defOff = shw[4];
    return p;
}

// pack_nico_group.rename_def.
std::pair<Bytes, uint32_t> renameDef(const Bytes& x, const std::string& nu) {
    Content c = extract(x);
    const Global sh = shGlobal(c);
    Bytes s1 = c.secs.at(1);
    std::vector<uint32_t> a;
    if (c.rel.count(1))
        for (const Rel& r : c.rel.at(1))
            if (r.off == sh.addr)
                a.push_back(r.add);
    if (a.size() != 1 || a[0] >= s1.size())
        fail(sh.name + ": the name string is not the tail of sect 1");
    const auto z = std::find(s1.begin() + a[0], s1.end(), 0);
    if (z == s1.end() || static_cast<size_t>(z - s1.begin()) != s1.size() - 1)
        fail(sh.name + ": the name string is not the tail of sect 1");
    const std::string old(s1.begin() + a[0], s1.end() - 1);
    if (!endsWith(sh.name, old))
        fail(sh.name + ": SH symbol does not end with the name");
    const std::string tname = sh.name.substr(3, sh.name.size() - 3 - old.size());
    const uint32_t nloc = decode(x).w[3] + 1;
    for (const auto& kv : c.rel)
        for (const Rel& r : kv.second)
            if (r.si >= nloc)
                fail(sh.name + ": relocation against a global");
    const uint32_t h = makeHash("SH_" + tname + nu);
    s1.resize(a[0]);
    appStr(s1, nu);
    s1.push_back(0);
    put32(s1, sh.addr + 4, h);
    c.secs[1] = s1;
    for (Global& g : c.globals)
        if (endsWith(g.name, old))
            g.name = g.name.substr(0, g.name.size() - old.size()) + nu;
    return {build(x, c), h};
}

// pack_nico_group.def_record_refs' checks plus def_records for the fields the alias test reads.
struct AliasFields {
    uint32_t count = 0;
    bool ref4 = false;
    uint32_t ref4Hash = 0;
    uint32_t word8 = 0;
    bool ref8 = false;
};
AliasFields aliasFields(const Bytes& x, uint32_t size, const std::vector<uint32_t>& roffs) {
    const DefParts p = defParts(x);
    AliasFields f;
    f.count = p.count;
    for (uint32_t i = 0; i < p.count; ++i)
        for (uint32_t o : roffs) {
            const int64_t fa = p.defOff + i * size + o;
            const uint32_t v = u32(x, p.s1 + fa);
            if (v == 0)
                continue;
            const int64_t num = fa - (v & 0x3FFFF);
            int64_t j = num / 12, rem = num % 12;
            if (rem < 0) {
                rem += 12;
                --j;
            }
            if (rem || !(0 < j && j < static_cast<int64_t>(p.A.size())))
                fail("reference does not land on an A row");
            if (i == 0 && o == 4) {
                f.ref4 = true;
                f.ref4Hash = p.A[static_cast<size_t>(j)][1];
            }
            if (i == 0 && o == 8)
                f.ref8 = true;
        }
    if (p.count)
        f.word8 = u32(x, p.s1 + p.defOff + 8);
    return f;
}

// pack_nico_group.edit_def with one `sets` entry {(rec, off): ("A", hash, typeWord, row)} and no inserts.
Bytes editDefSetRef(const Bytes& x, uint32_t size, const std::vector<uint32_t>& refs, uint32_t rec, uint32_t off,
                    uint32_t hash, uint32_t typeWord, uint32_t row) {
    const DefParts p = defParts(x);
    const Content& c = p.c;
    const Decoded& d = p.d;
    const uint32_t nloc = d.w[3] + 1;
    const Bytes& S1 = c.secs.at(1);
    const uint32_t sh = p.sh, dOff = p.defOff, n = p.count;
    const size_t nA = p.A.size(), nB = p.nB;
    for (const auto& kv : c.rel)
        for (const Rel& r : kv.second)
            if (r.si >= nloc)
                fail("edit_def: a relocation against a global symbol");
    std::map<std::pair<uint32_t, uint32_t>, size_t> akey;
    for (size_t j = 1; j < nA; ++j)
        akey.emplace(std::make_pair(p.A[j][1], p.A[j][2] & 0x3FF), j);
    bool newA = false;
    const auto key = std::make_pair(hash, typeWord & 0x3FF);
    if (!akey.count(key)) {
        akey[key] = nA;
        newA = true;
    }
    const uint32_t setAt = dOff + rec * size + off;
    if (u32(S1, setAt) || p.rel1.count(setAt))
        fail("edit_def: only an empty word is filled");
    const size_t chunkPos = 12 * nA;
    const size_t chunkLen = newA ? 16 : 0;
    auto M = [&](int64_t o) -> int64_t { return o + (newA && static_cast<int64_t>(chunkPos) <= o ? chunkLen : 0); };
    Bytes nw;
    if (newA) {
        nw.assign(S1.begin(), S1.begin() + std::min(chunkPos, S1.size()));
        app32(nw, 0);
        app32(nw, hash);
        app32(nw, typeWord);
        app32(nw, 0);  // pad8 of the 12-byte row: the chunk is 16 bytes wherever it lands
        nw.insert(nw.end(), S1.begin() + std::min(chunkPos, S1.size()), S1.end());
    } else {
        nw = S1;
    }
    const int64_t start = M(dOff);
    auto put = [&](int64_t o, int64_t v) { put32(nw, static_cast<size_t>(o), static_cast<uint32_t>(v & 0xFFFFFFFF)); };
    for (uint32_t i = 0; i < n; ++i)
        for (uint32_t k : refs) {
            const int64_t o = dOff + i * size + k;
            const uint32_t v = u32(S1, static_cast<size_t>(o));
            if (v) {
                const int64_t arow = o - (v & 0x3FFFF);
                put(M(o), static_cast<int64_t>(v & ~0x3FFFFu) | (M(o) - arow));
            }
        }
    {
        const int64_t o = M(setAt);
        const int64_t back = o - 12 * static_cast<int64_t>(akey.at(key));
        if (!(0 < back && back <= 0x3FFFF) || row > 0xFFF)
            fail("edit_def: reference out of encoding range");
        put(o, (static_cast<int64_t>(row) << 18) | back);
    }
    const int64_t nsh = M(sh);
    put32(nw, static_cast<size_t>(nsh + 12), n);
    put32(nw, static_cast<size_t>(nsh + 24), static_cast<uint32_t>(nA + (newA ? 1 : 0)));
    put32(nw, static_cast<size_t>(nsh + 32), static_cast<uint32_t>(nB));
    Content out;
    out.secs = c.secs;
    out.secs[1] = nw;
    for (const auto& kv : c.rel) {
        const uint32_t s = kv.first;
        std::vector<Rel> rows;
        for (const Rel& r0 : kv.second) {
            Rel r = r0;
            const int64_t off2 = s == 1 ? M(r.off) : r.off;
            if (d.syms.at(r.si).shndx == 1) {
                const int64_t na = (s == 1 && r.off == sh + 16) ? start : M(r.add);
                Bytes& sec = out.secs.at(s);
                if (u32(sec, static_cast<size_t>(off2)) == r.add)
                    put32(sec, static_cast<size_t>(off2), static_cast<uint32_t>(na));
                r.add = static_cast<uint32_t>(na);
            }
            r.off = static_cast<uint32_t>(off2);
            rows.push_back(r);
        }
        out.rel[s] = rows;
    }
    for (const Global& g : c.globals) {
        Global h = g;
        if (g.sec == 1 && g.addr == dOff)
            h.addr = static_cast<uint32_t>(start);
        else if (g.sec == 1)
            h.addr = static_cast<uint32_t>(M(g.addr));
        out.globals.push_back(h);
    }
    return build(x, out);
}

// ------------------------------------------------------------------------- NMO container

struct NmoRel {
    uint32_t off, si, rt, add, fill;
};

struct Nmo {
    Bytes x;
    Words w;
    uint32_t nloc = 0;
    std::vector<Words> secs;
    std::vector<Sym> syms;
    Words blk;
    Bytes rodata;
    std::vector<NmoRel> rel;
    std::vector<std::string> names;
    uint32_t hdr = 0, base = 0;
    Bytes preTail, strTail;

    Nmo(const Bytes& data, bool magic) : x(data) {
        w = words(x, 0, 28);
        if (x.size() < 4 || std::memcmp(x.data(), "xff\0", 4) != 0 || w[16] != 2 || w[14] != 1)
            fail("not a 2-section NMO xff");
        nloc = w[3] + 1;
        for (int i = 0; i < 2; ++i)
            secs.push_back(words(x, w[23] + 32 * i, 8));
        for (uint32_t i = 0; i < w[9]; ++i)
            syms.push_back(readSym(x, w[21] + 16 * i));
        blk = words(x, w[25], 7);
        need(x, secs[1][7], secs[1][2]);
        rodata = slice(x, secs[1][7], secs[1][7] + secs[1][2]);
        for (uint32_t j = 0; j < blk[1]; ++j) {
            const uint32_t off = u32(x, blk[5] + 8 * j), info = u32(x, blk[5] + 8 * j + 4);
            rel.push_back({off, info >> 8, info & 0xFF, u32(x, blk[6] + 8 * j), u32(x, blk[6] + 8 * j + 4)});
        }
        for (const Sym& s : syms)
            names.push_back(cstrAt(x, w[22] + s.name));
        hdr = w[4];
        base = secs[1][1] - secs[1][7];
        if (magic && (hdr + 4 > rodata.size() || std::memcmp(rodata.data() + hdr, "NMO\0", 4) != 0))
            fail("entry is not an NMO header");
    }

    size_t strtabEnd() const {
        size_t m = w[22] + 1;
        const size_t k = std::min<size_t>(w[9], std::min(syms.size(), names.size()));
        for (size_t i = 0; i < k; ++i)
            m = std::max(m, w[22] + syms[i].name + names[i].size() + 1);
        return m;
    }

    Bytes buildBytes() const {
        Words ww = w;
        Bytes pre = slice(x, w[20], w[21]);
        app(pre, preTail);
        const Bytes shstr = slice(x, w[27], w[22]);
        Bytes strtab = slice(x, w[22], strtabEnd());
        app(strtab, strTail);
        const size_t nsym = syms.size();
        size_t o = 0x70;
        const size_t oShname = o;
        o += 8;
        const size_t oSect = o;
        o += 64;
        const size_t oSymaddr = o;
        o += 4 * nsym;
        const size_t oBlk = o;
        o += 28;
        const size_t oPre = o;
        o += pre.size();
        const size_t oSym = o;
        o += 16 * nsym;
        const size_t oShstr = o;
        o += shstr.size();
        const size_t oStr = o;
        o += strtab.size();
        const size_t align = secs[1][3] ? secs[1][3] : 16;
        o = (o + align - 1) / align * align;
        const size_t oRd = o;
        o += rodata.size();
        o = (o + 3) / 4 * 4;
        const size_t oEnt = o;
        o += 8 * rel.size();
        const size_t oAdd = o;
        o += 8 * rel.size();
        Bytes out(o, 0);
        const uint32_t XB = base;
        ww[5] = static_cast<uint32_t>(o);
        ww[8] = static_cast<uint32_t>(XB + oPre);
        ww[9] = static_cast<uint32_t>(nsym);
        ww[7] = static_cast<uint32_t>(w[7] + nsym - w[9]);
        ww[10] = static_cast<uint32_t>(XB + oSym);
        ww[11] = static_cast<uint32_t>(XB + oStr);
        ww[12] = static_cast<uint32_t>(XB + oSect);
        ww[13] = static_cast<uint32_t>(XB + oSymaddr);
        ww[15] = static_cast<uint32_t>(XB + oBlk);
        ww[17] = static_cast<uint32_t>(XB + oShname);
        ww[18] = static_cast<uint32_t>(XB + oShstr);
        ww[4] = ww[19] = hdr;
        ww[20] = static_cast<uint32_t>(oPre);
        ww[21] = static_cast<uint32_t>(oSym);
        ww[22] = static_cast<uint32_t>(oStr);
        ww[23] = static_cast<uint32_t>(oSect);
        ww[24] = static_cast<uint32_t>(oSymaddr);
        ww[25] = static_cast<uint32_t>(oBlk);
        ww[26] = static_cast<uint32_t>(oShname);
        ww[27] = static_cast<uint32_t>(oShstr);
        putWords(out, 0, ww);
        need(x, w[26], 8);
        std::copy(x.begin() + w[26], x.begin() + w[26] + 8, out.begin() + oShname);
        Words s1 = secs[1];
        s1[1] = static_cast<uint32_t>(XB + oRd);
        s1[2] = static_cast<uint32_t>(rodata.size());
        s1[7] = static_cast<uint32_t>(oRd);
        putWords(out, oSect, secs[0]);
        putWords(out, oSect + 32, s1);
        for (size_t i = 0; i < nsym; ++i)
            put32(out, oSymaddr + 4 * i, i < w[9] ? u32(x, w[24] + 4 * i) : 0);
        Words b = blk;
        b[1] = static_cast<uint32_t>(rel.size());
        b[3] = static_cast<uint32_t>(XB + oEnt);
        b[4] = static_cast<uint32_t>(XB + oAdd);
        b[5] = static_cast<uint32_t>(oEnt);
        b[6] = static_cast<uint32_t>(oAdd);
        putWords(out, oBlk, b);
        std::copy(pre.begin(), pre.end(), out.begin() + oPre);
        for (size_t i = 0; i < nsym; ++i)
            writeSym(out, oSym + 16 * i, syms[i]);
        std::copy(shstr.begin(), shstr.end(), out.begin() + oShstr);
        std::copy(strtab.begin(), strtab.end(), out.begin() + oStr);
        std::copy(rodata.begin(), rodata.end(), out.begin() + oRd);
        const size_t gaps[2][4] = {{oStr + strtab.size(), oRd, strtabEnd(), secs[1][7]},
                                   {oRd + rodata.size(), oEnt, secs[1][7] + secs[1][2], blk[5]}};
        for (const auto& g : gaps)
            if (g[1] - g[0] == g[3] - g[2] && g[1] >= g[0]) {
                need(x, g[2], g[3] - g[2]);
                std::copy(x.begin() + g[2], x.begin() + g[3], out.begin() + g[0]);
            }
        for (size_t j = 0; j < rel.size(); ++j) {
            put32(out, oEnt + 8 * j, rel[j].off);
            put32(out, oEnt + 8 * j + 4, (rel[j].si << 8) | rel[j].rt);
            put32(out, oAdd + 8 * j, rel[j].add);
            put32(out, oAdd + 8 * j + 4, rel[j].fill);
        }
        return out;
    }

    uint32_t rd32(size_t o) const { return u32(rodata, o); }
    std::pair<uint32_t, uint32_t> table(uint32_t slot) const { return {rd32(hdr + slot), rd32(hdr + slot + 4)}; }
    std::vector<std::string> texNames() const {
        const auto t = table(0x40);
        std::vector<std::string> out;
        for (uint32_t i = 0; i < t.second; ++i)
            out.push_back(cstrAt(rodata, rd32(t.first + 32 * i + 4)));
        return out;
    }
    struct Geo {
        uint32_t size, lod, surf, strip;
    };
    std::vector<Geo> geos() const {
        const auto t = table(0x60);
        std::vector<Geo> out;
        for (uint32_t i = 0; i < t.second; ++i) {
            const size_t o = t.first + 32 * i;
            out.push_back({rd32(o), rd32(o + 4), rd32(o + 8), rd32(o + 16)});
        }
        return out;
    }
};

// ------------------------------------------------------------------------- VIF vertex walk

struct Vert {
    size_t posOff = 0;
    std::int32_t nrmOff = -1;
    int nrmKind = 0;  // 0 none, 1 f32, 2 i16
    std::int32_t skinOff = -1;
    int geo = 0, sub = 0;
    Vec3 pos{}, nrm{};
    uint32_t count = 0;
    Infl infl;
};

void walkStrip(const Bytes& rd, size_t start, size_t size, int geoIndex, std::vector<Vert>& out, int& subs) {
    size_t pos = start + 12;
    const size_t end = start + size;
    need(rd, start, size);
    int cycle = 0;
    for (std::int32_t k = static_cast<std::int32_t>(start); k < static_cast<std::int32_t>(std::min(pos, end)) - 3;
         k += 4)
        if (rd[k + 3] == 0x01 && rd[k + 2] == 0)
            cycle = rd[k];
    std::vector<size_t> curP, curS;
    std::vector<std::pair<std::int32_t, int>> curN;
    auto flush = [&]() {
        const size_t n = curP.size();
        if (!n)
            return;
        if (!curS.empty() && curS.size() != n)
            fail("strip: positions and skin records differ in count");
        ++subs;
        for (size_t i = 0; i < n; ++i) {
            Vert v;
            v.geo = geoIndex;
            v.sub = subs;
            v.posOff = curP[i];
            if (i < curN.size()) {
                v.nrmOff = curN[i].first;
                v.nrmKind = curN[i].second;
            }
            v.skinOff = curS.empty() ? -1 : static_cast<std::int32_t>(curS[i]);
            out.push_back(v);
        }
        curP.clear();
        curN.clear();
        curS.clear();
    };
    while (end >= 3 && pos < end - 3) {
        const uint8_t a = rd[pos], b = rd[pos + 1], c = rd[pos + 2], d = rd[pos + 3];
        pos += 4;
        if (d == 0 && a == 0 && b == 0 && c == 0)
            break;
        if (d <= 0x05 && c == 0 && d != 0) {
            if (d == 0x01)
                cycle = a;
            continue;
        }
        if (d == 0x17 && c == 0)
            flush();
        else if (d == 0x6d && a == (cycle == 3 ? 2 : 3))
            pos += 8 * c;
        else if (d == 0x65)
            pos += 4 * c;
        else if (d == 0x68) {
            if (a == 1)
                for (int i = 0; i < c; ++i)
                    curP.push_back(pos + 12 * i);
            else if (a == 2 && cycle >= 4)
                for (int i = 0; i < c; ++i)
                    curN.push_back({static_cast<std::int32_t>(pos + 12 * i), 1});
            pos += 12 * c;
        } else if (d == 0x6c) {
            if (c == 1)
                pos += 16;
            else {
                for (int i = 0; i < c; ++i)
                    curS.push_back(pos + 16 * i);
                pos += 16 * c;
            }
        } else if (d == 0x6d) {
            for (int i = 0; i < c; ++i)
                curN.push_back({static_cast<std::int32_t>(pos + 8 * i), 2});
            pos += 8 * c;
        } else if (d == 0x6e)
            pos += 4 * c;
    }
    flush();
}

Infl decodeSkin(const double f[3], uint32_t count) {
    Infl out;
    for (uint32_t k = 0; k < std::min<uint32_t>(count, 3); ++k) {
        const double b = std::max(std::floor(f[k]), 0.0);
        out.push_back({static_cast<int>(b), f[k] - b});
    }
    if (out.empty())
        out.push_back({0, 1.0});
    return out;
}

std::vector<Vert> readVertices(const Bytes& rd, std::vector<Vert> out);

std::vector<Vert> nmoVertices(const Nmo& nmo) {
    const Bytes& rd = nmo.rodata;
    std::vector<Vert> out;
    int subs = 0;
    const auto gs = nmo.geos();
    for (size_t gi = 0; gi < gs.size(); ++gi)
        if (gs[gi].size)
            walkStrip(rd, gs[gi].strip, gs[gi].size, static_cast<int>(gi), out, subs);
    return readVertices(rd, std::move(out));
}

// read_vertices: position, normal and skin of every walked vertex.
std::vector<Vert> readVertices(const Bytes& rd, std::vector<Vert> out) {
    for (Vert& v : out) {
        v.pos = {f32(rd, v.posOff), f32(rd, v.posOff + 4), f32(rd, v.posOff + 8)};
        if (v.nrmKind == 1)
            v.nrm = {f32(rd, v.nrmOff), f32(rd, v.nrmOff + 4), f32(rd, v.nrmOff + 8)};
        else if (v.nrmKind == 2)
            v.nrm = {i16(rd, v.nrmOff) / 4096.0, i16(rd, v.nrmOff + 2) / 4096.0, i16(rd, v.nrmOff + 4) / 4096.0};
        if (v.skinOff >= 0) {
            const double f[3] = {f32(rd, v.skinOff), f32(rd, v.skinOff + 4), f32(rd, v.skinOff + 8)};
            v.count = u32(rd, v.skinOff + 12);
            v.infl = decodeSkin(f, v.count);
        } else {
            v.count = 0;
            v.infl = {{0, 1.0}};
        }
    }
    return out;
}

constexpr double kLone = 0.99999;

Infl sortedByWeight(Infl infl) {
    std::stable_sort(infl.begin(), infl.end(), [](const auto& a, const auto& b) { return -a.second < -b.second; });
    return infl;
}

void encodeSkin(Bytes& rd, size_t at, Infl infl) {
    infl = sortedByWeight(infl);
    if (infl.size() == 1)
        infl = {{infl[0].first, kLone}};
    float f[3] = {0, 0, 0};
    for (size_t k = 0; k < infl.size() && k < 3; ++k) {
        const int b = infl[k].first;
        const double w = std::min(std::max(infl[k].second, 1e-5), kLone);
        const float v = static_cast<float>(static_cast<double>(b) + w);
        if (std::floor(v) != b)
            fail("a bone weight does not survive float32");
        f[k] = v;
    }
    if (infl.size() > 3)
        fail("more than 3 influences");
    need(rd, at, 16);
    std::memcpy(rd.data() + at, f, 12);
    put32(rd, at + 12, static_cast<uint32_t>(infl.size()));
}

// ------------------------------------------------------------------------- skeletons (skb2json, nmo2gltf)

struct XffRodata {
    size_t rodataOff = 0, rodataLen = 0, entry = 0;
    bool ok = false;
};
XffRodata parseXffRodata(const Bytes& data) {
    XffRodata r;
    if (data.size() < 0x70 || std::memcmp(data.data(), "xff", 3) != 0)
        return r;
    r.entry = u32(data, 0x10);
    const uint32_t seccount = u32(data, 64);
    const Words offsets = words(data, 0x50, 8);
    const uint32_t secBase = offsets[3], secstrposBase = offsets[6], secstrBase = offsets[7];
    for (uint32_t i = 0; i < seccount; ++i) {
        const size_t so = secBase + i * 32;
        const uint32_t secLen = u32(data, so + 8), secDataOff = u32(data, so + 28);
        if (secstrposBase + i * 4 < data.size()) {
            const uint32_t nameIdx = u32(data, secstrposBase + i * 4);
            const size_t namePos = static_cast<size_t>(secstrBase) + nameIdx;
            if (namePos < data.size()) {
                const auto it = std::find(data.begin() + namePos, data.end(), 0);
                const std::string name = it == data.end() ? std::string() : std::string(data.begin() + namePos, it);
                if (name.find(".rodata") != std::string::npos || (i == 1 && secLen > 0)) {
                    r.rodataOff = secDataOff;
                    r.rodataLen = secLen;
                    r.ok = true;
                }
            }
        }
    }
    return r;
}

struct Bone {
    std::string name;
    double t[4];
    Quat rot;
    int parent;
};

std::vector<Bone> parseSkb(const Bytes& data) {
    const XffRodata x = parseXffRodata(data);
    if (!x.ok)
        fail("not an SKB xff");
    const Bytes rd = slice(data, x.rodataOff, data.size());
    const size_t skb = x.rodataOff + x.entry;
    if (u32(data, skb) != 1)
        fail("SKB magic is not 1");
    const uint32_t n = u32(data, skb + 4);
    std::vector<Bone> bones;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t addr = u32(data, skb + 44 + i * 8);
        if (addr + 64 > rd.size())
            fail("SKB bone record past the rodata");
        Bone b;
        const uint32_t nameOff = u32(rd, addr);
        b.name = nameOff < rd.size() ? cstrAt(rd, nameOff) : "bone_" + std::to_string(i);
        for (int k = 0; k < 4; ++k)
            b.t[k] = f32(rd, addr + 16 + 4 * k);
        b.rot = {f32(rd, addr + 44), f32(rd, addr + 32), f32(rd, addr + 36), f32(rd, addr + 40)};
        b.parent = i32(rd, addr + 56);
        bones.push_back(b);
    }
    return bones;
}

Vec3 qapply(const Quat& q, const Vec3& v) {
    const double a = -q[0], b = q[1], c = q[2], d = q[3];
    const double vx = v[0], vy = v[1], vz = v[2];
    const double t2 = a * b, t3 = a * c, t4 = a * d, t5 = -b * b, t6 = b * c, t7 = b * d, t8 = -c * c, t9 = c * d,
                 t10 = -d * d;
    return {2 * (t8 + t10) * vx + 2 * (t6 - t4) * vy + 2 * (t7 + t3) * vz + vx,
            2 * (t6 + t4) * vx + 2 * (t5 + t10) * vy + 2 * (t9 - t2) * vz + vy,
            2 * (t7 - t3) * vx + 2 * (t9 + t2) * vy + 2 * (t5 + t8) * vz + vz};
}
Quat qcompose(const Quat& q1, const Quat& q2) {
    const double w1 = q1[0], x1 = q1[1], y1 = q1[2], z1 = q1[3], w2 = q2[0], x2 = q2[1], y2 = q2[2], z2 = q2[3];
    return {w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2, w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
            w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2, w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2};
}

void dorminFk(const std::vector<Bone>& bones, const std::vector<Quat>* rotations, std::vector<Quat>& wq,
              std::vector<Vec3>& wv) {
    const size_t n = bones.size();
    wq.assign(n, Quat{});
    wv.assign(n, Vec3{});
    std::vector<bool> done(n, false);
    std::vector<size_t> remaining(n);
    for (size_t i = 0; i < n; ++i)
        remaining[i] = i;
    while (!remaining.empty()) {
        bool progress = false;
        std::vector<size_t> next;
        for (size_t i : remaining) {
            const Bone& b = bones[i];
            const Quat q = rotations ? (*rotations)[i] : b.rot;
            const int p = b.parent;
            if (p < 0) {
                wv[i] = {b.t[0], b.t[1], b.t[2]};
                wq[i] = q;
                done[i] = progress = true;
            } else if (static_cast<size_t>(p) < n && done[p]) {
                const Vec3 rv = qapply(wq[p], {b.t[0], b.t[1], b.t[2]});
                wv[i] = {rv[0] + wv[p][0], rv[1] + wv[p][1], rv[2] + wv[p][2]};
                wq[i] = qcompose(q, wq[p]);
                done[i] = progress = true;
            } else
                next.push_back(i);
        }
        if (!progress)
            break;
        remaining = next;
    }
}

std::string shortName(const std::string& n) {
    return startsWith(n, "Bone_") ? n.substr(5) : n;
}

struct Skel {
    std::vector<Bone> bones;
    std::vector<std::string> names;
    std::vector<int> parent;
    std::vector<Quat> wq;
    std::vector<Vec3> pos;
    std::map<std::string, int> index;

    explicit Skel(const Bytes& data) {
        bones = parseSkb(data);
        for (const Bone& b : bones) {
            names.push_back(shortName(b.name));
            parent.push_back(b.parent);
        }
        dorminFk(bones, nullptr, wq, pos);
        for (size_t i = 0; i < names.size(); ++i)
            index[names[i]] = static_cast<int>(i);
    }
    int at(const std::string& n) const {
        const auto it = index.find(n);
        if (it == index.end())
            fail("skeleton has no bone " + n);
        return it->second;
    }
    double stature() const { return norm(sub(pos[at("KAO")], pos[at("TOE_L")])); }
};

int depth(const Skel& sk, int i) {
    int d = 0;
    while (sk.parent[i] >= 0) {
        i = sk.parent[i];
        ++d;
    }
    return d;
}

// bone_frame: R (columns qapply(q, e_j)) of bone b; numpy holds it Fortran-ordered.
Mat3 boneFrame(const Skel& sk, int b) {
    Mat3 R;
    for (int j = 0; j < 3; ++j) {
        Vec3 e{0, 0, 0};
        e[j] = 1;
        const Vec3 c = qapply(sk.wq[b], e);
        for (int i = 0; i < 3; ++i)
            R[i][j] = c[i];
    }
    return R;
}

// ------------------------------------------------------------------------- ANB (anb2json) and posing

std::vector<Quat> anbFrame(const Bytes& data, int frame) {
    const XffRodata x = parseXffRodata(data);
    if (!x.ok)
        fail("not an ANB xff");
    const Bytes rd = slice(data, x.rodataOff, data.size());
    const size_t ao = x.entry;
    if (u32(rd, ao) != 12)
        fail("ANB signature is not 12");
    const uint32_t poseCount = u32(rd, ao + 4) & 0xFFFF;
    const uint32_t flagsOff = u32(rd, ao + 8), dataOff = u32(rd, ao + 16), boneCount = u32(rd, ao + 20);
    std::vector<Quat> out;
    const uint32_t fr = poseCount ? std::min<uint32_t>(frame, poseCount - 1) : 0;
    for (uint32_t i = 0; i < boneCount; ++i) {
        const int flag = flagsOff + i < rd.size() ? rd[flagsOff + i] : 0;
        const uint32_t doff = dataOff + i * 4 + 4 <= rd.size() ? u32(rd, dataOff + i * 4) : 0;
        Quat q{1, 0, 0, 0};
        if (!poseCount)
            fail("ANB without poses");
        try {
            if (flag == 0) {
                q = {f32(rd, doff + 12), f32(rd, doff), f32(rd, doff + 4), f32(rd, doff + 8)};
            } else if (flag >= 3 && flag <= 6) {
                double fl[8];
                for (int k = 0; k < 8; ++k)
                    fl[k] = f32(rd, doff + 4 * k);
                const uint32_t packedOff = u32(rd, doff + 32);
                const uint32_t cq = u32(rd, packedOff + fr * 4);
                auto nbf = [&](int shift, int n) {
                    int raw = static_cast<int>((cq >> shift) & 0x1FF);
                    if (raw & 0x100)
                        raw -= 512;
                    const double f = raw / 256.0;
                    return f * fl[n * 2 + 1] + fl[n * 2];
                };
                auto omsqrt = [&](double a, double b, double c, int bitno) {
                    const double v = 1.0 - (a * a + b * b + c * c);
                    if (v > 1e-9) {
                        const double r = std::sqrt(v);
                        return ((cq >> bitno) & 1) ? -r : r;
                    }
                    return 0.0;
                };
                double qi, qj, qk, qs;
                if (flag == 3) {
                    qj = nbf(18, 0);
                    qk = nbf(9, 1);
                    qs = nbf(0, 2);
                    qi = omsqrt(qj, qk, qs, 31);
                } else if (flag == 4) {
                    qi = nbf(23, 0);
                    qk = nbf(9, 1);
                    qs = nbf(0, 2);
                    qj = omsqrt(qi, qk, qs, 22);
                } else if (flag == 5) {
                    qi = nbf(23, 0);
                    qj = nbf(14, 1);
                    qs = nbf(0, 2);
                    qk = omsqrt(qi, qj, qs, 13);
                } else {
                    qi = nbf(23, 0);
                    qj = nbf(14, 1);
                    qk = nbf(5, 2);
                    qs = omsqrt(qi, qj, qk, 4);
                }
                q = {qs, qi, qj, qk};
            } else if (flag == 12) {
                double bias[3], scale[3];
                for (int k = 0; k < 3; ++k) {
                    bias[k] = f32(rd, doff + k * 8);
                    scale[k] = f32(rd, doff + k * 8 + 4);
                }
                const uint32_t d = u32(rd, doff + 24);
                const int a = i16(rd, d + fr * 6), b = i16(rd, d + fr * 6 + 2), c = i16(rd, d + fr * 6 + 4);
                const int signBit = a & 1;
                const int aClean = a & ~1;
                const double xx = (aClean / 32768.0) * scale[0] + bias[0];
                const double yy = (b / 32768.0) * scale[1] + bias[1];
                const double zz = (c / 32768.0) * scale[2] + bias[2];
                const double mag = xx * xx + yy * yy + zz * zz;
                double ww = std::sqrt(std::max(0.0, 1.0 - mag));
                if (signBit)
                    ww = -ww;
                q = {ww, xx, yy, zz};
            } else if (flag == 13) {
                const double bias = f32(rd, doff), scale = f32(rd, doff + 4), ax = f32(rd, doff + 8),
                             ay = f32(rd, doff + 12), az = f32(rd, doff + 16);
                const uint32_t d = u32(rd, doff + 20);
                const int raw = i16(rd, d + fr * 2);
                const double angle = (raw / 32768.0) * scale + bias;
                const double half = angle * 0.5;
                const double s = std::sin(half), c = std::cos(half);
                q = {c, ax * s, ay * s, az * s};
            }
        } catch (const std::runtime_error&) {
            q = {1, 0, 0, 0};
        }
        out.push_back(q);
    }
    return out;
}

struct Pose {
    Mat3 R;  // C-contiguous in numpy
    Vec3 t;
};
// pose(): per-bone skinning (R, t) of a frame (dormin_skin_matrices).
std::vector<Pose> pose(const Skel& sk, const std::vector<Quat>& rot) {
    if (rot.size() != sk.bones.size())
        fail("motion and skeleton bone counts differ");
    std::vector<Quat> bq, aq;
    std::vector<Vec3> bv, av;
    dorminFk(sk.bones, nullptr, bq, bv);
    dorminFk(sk.bones, &rot, aq, av);
    std::vector<Pose> out;
    auto q2m = [](const Quat& q, const Vec3& tr, double m[12]) {
        const double x = q[1], y = q[2], z = q[3], sw = q[0];
        const double xx = x * x, yy = y * y, zz = z * z, xy = x * y, xz = x * z, yz = y * z, xw = x * sw, yw = y * sw,
                     zw = z * sw;
        const double v[12] = {1 - 2 * (yy + zz), 2 * (xy - zw),     2 * (xz + yw),     tr[0],
                              2 * (xy + zw),     1 - 2 * (xx + zz), 2 * (yz - xw),     tr[1],
                              2 * (xz - yw),     2 * (yz + xw),     1 - 2 * (xx + yy), tr[2]};
        std::memcpy(m, v, sizeof v);
    };
    for (size_t i = 0; i < sk.bones.size(); ++i) {
        const Quat conj{bq[i][0], -bq[i][1], -bq[i][2], -bq[i][3]};
        const Quat dq = qcompose(conj, aq[i]);
        double m[12];
        q2m(dq, {0, 0, 0}, m);
        const Vec3& v = bv[i];
        const Vec3 rv{v[0] * m[0] + v[1] * m[4] + v[2] * m[8] + m[3], v[0] * m[1] + v[1] * m[5] + v[2] * m[9] + m[7],
                      v[0] * m[2] + v[1] * m[6] + v[2] * m[10] + m[11]};
        const Vec3 dv{av[i][0] - rv[0], av[i][1] - rv[1], av[i][2] - rv[2]};
        q2m(dq, dv, m);
        Pose p;
        p.R = {Vec3{m[0], m[4], m[8]}, Vec3{m[1], m[5], m[9]}, Vec3{m[2], m[6], m[10]}};
        p.t = {m[3], m[7], m[11]};
        out.push_back(p);
    }
    return out;
}

// ------------------------------------------------------------------------- bone maps

using BoneMap = std::map<int, std::vector<std::pair<int, double>>>;

BoneMap loadBoneMap(const BoneMapData& d, const Skel& src, const Skel& dst, const std::string& part) {
    BoneMap m;
    if (part == "body") {
        for (size_t k = 0; k < d.directCount; ++k) {
            const BoneMapDirect& e = d.direct[k];
            const int si = src.at(e.name), di = dst.at(e.name);
            if (e.girlIndex != si || e.playerIndex != di)
                fail(std::string("bone map ") + e.name + ": indices disagree with the skeletons");
            m[si] = {{di, 1.0}};
        }
        for (size_t k = 0; k < d.collapseCount; ++k) {
            const BoneMapCollapse& e = d.collapse[k];
            const int si = src.at(e.name);
            if (e.girlIndex != si)
                fail(std::string("bone map ") + e.name + ": girl index disagrees");
            std::vector<std::pair<int, double>> t;
            for (int j = 0; j < e.count; ++j)
                t.push_back({dst.at(d.targets[e.first + j].name), d.targets[e.first + j].weight});
            m[si] = t;
        }
    } else if (part == "head") {
        for (size_t si = 0; si < d.headCount; ++si) {
            const int di = d.head[si];
            if (si >= src.names.size() || di < 0 || static_cast<size_t>(di) >= dst.names.size() ||
                src.names[si] != dst.names[di])
                fail("head map disagrees with the skeletons");
            m[static_cast<int>(si)] = {{di, 1.0}};
        }
    } else if (part == "hair") {
        if (d.hairCount != src.names.size())
            fail("hair bone list differs from the hair skeleton");
        for (size_t i = 0; i < d.hairCount; ++i)
            if (shortName(d.hairBones[i]) != src.names[i])
                fail("hair bone list differs from the hair skeleton");
        const int di = dst.at(d.hairTarget.name);
        if (di != d.hairTarget.playerIndex)
            fail("hair target index disagrees");
        for (size_t si = 0; si < src.names.size(); ++si)
            m[static_cast<int>(si)] = {{di, 1.0}};
    }
    for (size_t i = 0; i < src.names.size(); ++i)
        if (!m.count(static_cast<int>(i)))
            fail("bone map " + part + " leaves " + src.names[i] + " unmapped");
    return m;
}

BoneMap reverseBoneMap(const BoneMapData& d, const Skel& src, const Skel& dst, const std::string& part) {
    BoneMap m;
    if (part == "body") {
        for (size_t k = 0; k < d.directCount; ++k) {
            const BoneMapDirect& e = d.direct[k];
            const int si = src.at(e.name), di = dst.at(e.name);
            if (e.playerIndex != si || e.girlIndex != di)
                fail(std::string("bone map ") + e.name + ": indices disagree with the skeletons");
            m[si] = {{di, 1.0}};
        }
    } else if (part == "head") {
        for (size_t gi = 0; gi < d.headCount; ++gi) {
            const int pi = d.head[gi];
            if (gi >= dst.names.size() || pi < 0 || static_cast<size_t>(pi) >= src.names.size() ||
                dst.names[gi] != src.names[pi])
                fail("head map disagrees with the skeletons");
            m[pi] = {{static_cast<int>(gi), 1.0}};
        }
    }
    for (size_t i = 0; i < src.names.size(); ++i)
        if (!m.count(static_cast<int>(i)))
            fail("reverse bone map " + part + " leaves " + src.names[i] + " unmapped");
    return m;
}

Infl remapInfluences(const Infl& infl, const BoneMap& bmap) {
    std::vector<std::pair<int, double>> acc;
    for (const auto& bw : infl) {
        const auto it = bmap.find(bw.first);
        if (it == bmap.end())
            fail("influence on an unmapped bone");
        for (const auto& df : it->second) {
            const double add = bw.second * df.second;
            auto a = std::find_if(acc.begin(), acc.end(), [&](const auto& p) { return p.first == df.first; });
            if (a == acc.end())
                acc.push_back({df.first, 0.0 + add});
            else
                a->second = a->second + add;
        }
    }
    Infl items;
    for (const auto& p : acc)
        if (p.second >= 1e-4)
            items.push_back(p);
    items = sortedByWeight(items);
    if (items.size() > 3)
        items.resize(3);
    double tot = 0;
    for (const auto& p : items)
        tot += p.second;
    for (auto& p : items)
        p.second = p.second / tot;
    return items;
}

// ------------------------------------------------------------------------- warps

Mat3 swing(const Vec3& u, const Vec3& v) {
    const double nu = norm(u), nv = norm(v);
    const Vec3 a{u[0] / nu, u[1] / nu, u[2] / nu}, b{v[0] / nv, v[1] / nv, v[2] / nv};
    const double c = dot(a, b);
    Vec3 k{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    const double s = norm(k);
    if (s < 1e-9)
        return eye();
    k = {k[0] / s, k[1] / s, k[2] / s};
    const Mat3 K{Vec3{0, -k[2], k[1]}, Vec3{k[2], 0, -k[0]}, Vec3{-k[1], k[0], 0}};
    return madd(madd(eye(), mscale(s, K)), gemm(mscale(1 - c, K), K));
}

Mat3 kabsch(const std::vector<Vec3>& U, const std::vector<Vec3>& V) {
    Mat3 H = zeros3();
    for (size_t i = 0; i < U.size(); ++i) {
        const double nu = norm(U[i]);
        const Mat3 o = outer(U[i], V[i]);
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                H[r][c] = H[r][c] + o[r][c] * nu;
    }
    Mat3 W, Z;
    Vec3 s;
    svd3(H, W, s, Z);
    Mat3 ZW;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            ZW[i][j] = Z[i][0] * W[j][0] + Z[i][1] * W[j][1] + Z[i][2] * W[j][2];
    const double dt = det3(ZW);
    const double d = dt > 0 ? 1.0 : dt < 0 ? -1.0 : 0.0;
    for (int i = 0; i < 3; ++i)
        Z[i][2] = Z[i][2] * d;
    Mat3 R;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            R[i][j] = Z[i][0] * W[j][0] + Z[i][1] * W[j][1] + Z[i][2] * W[j][2];
    return R;
}

struct Warp {
    enum Kind { Rigid, Collapse, Bones, Clavicle, Turn, KaoTurn } kind = Rigid;
    std::vector<Vec3> Js, Jd;  // Clavicle: J_b and N_b; KaoTurn: Jd[0] = KAO's bind joint
    std::vector<Mat3> A;       // Clavicle: Q_b; Turn: A[0] = R; KaoTurn: A = {KAO's frame, R, their product}

    void apply(const Vec3& x, const Infl& infl, Vec3& y, Mat3& L) const {
        if (kind == Rigid) {
            y = x;
            L = eye();
            return;
        }
        if (kind == Collapse) {
            y = {0, 0, 0};
            L = eye();
            return;
        }
        if (kind == Turn) {
            y = gemvF(A[0], x);
            L = A[0];
            return;
        }
        if (kind == KaoTurn) {
            y = add(gemvF(A[0], gemvF(A[1], x)), Jd[0]);
            L = A[2];
            return;
        }
        if (kind == Clavicle) {
            y = {0, 0, 0};
            L = zeros3();
            for (const auto& bw : infl) {
                y = add(y, mul(bw.second, point(bw.first, x)));
                L = madd(L, mscale(bw.second, A[bw.first]));
            }
            return;
        }
        y = {0, 0, 0};
        L = zeros3();
        for (const auto& bw : infl) {
            const int b = bw.first;
            const double w = bw.second;
            const Vec3 t = add(Jd[b], gemvC(A[b], sub(x, Js[b])));
            y = add(y, mul(w, t));
            L = madd(L, mscale(w, A[b]));
        }
    }
    // ClavicleWarp.point: N_b + Q_b (x - J_b), the product the tool's plain _mv.
    Vec3 point(int b, const Vec3& x) const { return add(Jd[b], gemvF(A[b], sub(x, Js[b]))); }
};

bool below(const Skel& sk, int b, int k);

// head_turn: R = F_dst^T F_src takes a point in the source's KAO bind frame to the same model point in
// the player's. The head hangs on the body's KAO, and fitSkb keeps Wander's rotations.
Mat3 headTurn(const Skel& dst, const Skel& src) {
    return gemmPlain(transpose(boneFrame(dst, dst.at("KAO"))), boneFrame(src, src.at("KAO")));
}

Warp turnWarp(const Mat3& R) {
    Warp w;
    w.kind = Warp::Turn;
    w.A.assign(1, R);
    return w;
}

// KaoWarp: turned by R about the KAO origin, then carried into model space by KAO's bind frame (Rk, tk).
Warp kaoWarp(const Mat3& Rk, const Vec3& tk, const Mat3& R) {
    Warp w;
    w.kind = Warp::KaoTurn;
    w.A = {Rk, R, gemmPlain(Rk, R)};
    w.Jd = {tk};
    return w;
}

// turn_bounds: (min, max) over the eight corners of [lo, hi] turned by R.
std::pair<Vec3, Vec3> turnBounds(const Mat3& R, const Vec3& lo, const Vec3& hi) {
    Vec3 mn{0, 0, 0}, mx{0, 0, 0};
    int n = 0;
    for (double x : {lo[0], hi[0]})
        for (double y : {lo[1], hi[1]})
            for (double z : {lo[2], hi[2]}) {
                const Vec3 p = gemvF(R, Vec3{x, y, z});
                mn = n ? vmin(mn, p) : p;
                mx = n ? vmax(mx, p) : p;
                ++n;
            }
    return {mn, mx};
}

// ClavicleWarp: each arm segment from KATA down swung to Wander's direction, her lengths kept; the
// joints chain N_c = N_b + Q_b (J_c - J_b) from the unmoved KATA joint.
Warp clavicleWarp(const Skel& sk, const std::vector<Vec3>& J) {
    const int n = static_cast<int>(sk.names.size());
    Warp w;
    w.kind = Warp::Clavicle;
    w.Js = J;
    w.Jd = J;
    w.A.assign(n, eye());
    for (const char* side : {"KATA_L", "KATA_R"}) {
        const int k = sk.at(side);
        std::vector<int> chain;
        for (int b = 0; b < n; ++b)
            if (b == k || below(sk, b, k))
                chain.push_back(b);
        std::stable_sort(chain.begin(), chain.end(), [&](int a, int b) { return depth(sk, a) < depth(sk, b); });
        for (int b : chain) {
            int ch = -1;
            for (int c = 0; c < n && ch < 0; ++c)
                if (sk.parent[c] == b && std::find(chain.begin(), chain.end(), c) != chain.end())
                    ch = c;
            if (b != k) {
                const int p = sk.parent[b];
                w.Jd[b] = add(w.Jd[p], gemvF(w.A[p], sub(J[b], J[p])));
            }
            w.A[b] = ch >= 0 ? swing(sub(J[ch], J[b]), sub(sk.pos[ch], sk.pos[b])) : w.A[sk.parent[b]];
        }
    }
    return w;
}

bool below(const Skel& sk, int b, int k) {
    b = sk.parent[b];
    while (b >= 0) {
        if (b == k)
            return true;
        b = sk.parent[b];
    }
    return false;
}

Warp boneWarp(const std::vector<Vec3>& srcPos, const Skel& src, const Skel& dst, const std::vector<Vec3>* dstPos,
              const std::set<int>* bones) {
    const size_t n = dst.names.size();
    std::set<int> used;
    if (bones)
        used = *bones;
    else
        for (size_t i = 0; i < n; ++i)
            used.insert(static_cast<int>(i));
    Warp w;
    w.kind = Warp::Bones;
    w.Js.assign(n, Vec3{0, 0, 0});
    for (size_t i = 0; i < n; ++i)
        if (used.count(static_cast<int>(i)))
            w.Js[i] = srcPos[src.at(dst.names[i])];
    w.Jd = dstPos ? *dstPos : dst.pos;
    std::vector<bool> hasA(n, false);
    w.A.assign(n, eye());
    auto up = [&](int i) {
        i = dst.parent[i];
        while (i >= 0 && !used.count(i))
            i = dst.parent[i];
        return i;
    };
    std::map<int, std::vector<int>> kids;
    for (int p : used) {
        std::vector<int> ch;
        for (int c : used)
            if (up(c) == p)
                ch.push_back(c);
        kids[p] = ch;
    }
    for (size_t pp = 0; pp < n; ++pp) {
        const int p = static_cast<int>(pp);
        const auto it = kids.find(p);
        if (it == kids.end() || it->second.empty())
            continue;
        const auto& ch = it->second;
        std::vector<Vec3> U, V;
        for (int c : ch) {
            U.push_back(sub(w.Js[c], w.Js[p]));
            V.push_back(sub(w.Jd[c], w.Jd[p]));
        }
        const Mat3 R = ch.size() == 1 ? swing(U[0], V[0]) : kabsch(U, V);
        std::vector<double> uu;
        for (const Vec3& u : U)
            uu.push_back(dot(u, u));
        const double lam = 0.01 * (pairwiseSum(uu.data(), uu.size()) / static_cast<double>(uu.size()));
        Mat3 S = zeros3(), T = zeros3();
        for (size_t k = 0; k < U.size(); ++k) {
            S = madd(S, outer(V[k], U[k]));
            T = madd(T, outer(U[k], U[k]));
        }
        const Mat3 M = madd(mscale(lam, R), S);
        const Mat3 N = madd(mscale(lam, eye()), T);
        w.A[p] = gemm(M, inv3(N));
        hasA[p] = true;
    }
    std::vector<int> order(used.begin(), used.end());
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return depth(dst, a) < depth(dst, b); });
    for (int p : order)
        if (!hasA[p]) {
            const int q = up(p);
            w.A[p] = (q >= 0 && hasA[q]) ? w.A[q] : eye();
            hasA[p] = true;
        }
    return w;
}

// ------------------------------------------------------------------------- mesh rewriting

void writeNormal(Bytes& rd, const Vert& v, const Vec3& n) {
    if (v.nrmKind == 1) {
        putf(rd, v.nrmOff, n[0]);
        putf(rd, v.nrmOff + 4, n[1]);
        putf(rd, v.nrmOff + 8, n[2]);
    } else if (v.nrmKind == 2) {
        put16(rd, v.nrmOff, qnormal(n[0]));
        put16(rd, v.nrmOff + 2, qnormal(n[1]));
        put16(rd, v.nrmOff + 4, qnormal(n[2]));
    }
}
void writePos(Bytes& rd, size_t at, const Vec3& x) {
    putf(rd, at, x[0]);
    putf(rd, at + 4, x[1]);
    putf(rd, at + 8, x[2]);
}

struct MeshStats {
    int verts = 0;
    int infl[4] = {0, 0, 0, 0};
};

MeshStats rewriteVertices(Nmo& nmo, const std::vector<Vert>& verts, double scale, const BoneMap& bmap, const Warp& warp,
                          int maxBone) {
    MeshStats st;
    for (const Vert& v : verts) {
        const Infl infl = remapInfluences(v.infl, bmap);
        for (const auto& bw : infl)
            if (bw.first >= maxBone)
                fail("bone index past the skeleton");
        const Vec3 x0 = mul(scale, v.pos);
        Vec3 x;
        Mat3 L;
        warp.apply(x0, infl, x, L);
        writePos(nmo.rodata, v.posOff, x);
        if (v.nrmKind) {
            const Mat3 Li = inv3(L);
            const Vec3 n = gemvF(transpose(Li), v.nrm);
            const double ln = norm(n);
            const Vec3 nn = ln > 1e-12 ? Vec3{n[0] / ln, n[1] / ln, n[2] / ln} : v.nrm;
            writeNormal(nmo.rodata, v, nn);
        }
        if (v.skinOff < 0)
            fail("vertex without a skin record");
        encodeSkin(nmo.rodata, v.skinOff, infl);
        ++st.verts;
        ++st.infl[infl.size()];
    }
    return st;
}

// The player's shadow hulls (PLAYER_HULLS): shadowDisp extrudes PLAYER_BODY_SHADOW / PLAYER_HEAD_SHADOW,
// Wander's .nso hulls. Each hull shares its mesh's bind space and skeleton, so hers take her meshes' rewrite
// and his the rewrite his meshes take where he stands in GIRL's place.
const char* const kPlayerHulls[2][2] = {{"nso/player_A_shadow.nso", "nso/girl_A_shadow.nso"},
                                        {"nso/player_A_head_shadow.nso", "nso/girl_A_head_shadow.nso"}};
const char* const kGirlBHull = "nso/girl_B_shadow.nso";

// nso_vertices: header +0x10 is the VIF packet (one section relocation), +0x14 its bytes.
std::vector<Vert> nsoVertices(const Nmo& n) {
    if (n.hdr + 0x18 > n.rodata.size() || std::memcmp(n.rodata.data() + n.hdr, "NSO\0", 4) != 0)
        fail("entry is not an NSO header");
    const NmoRel* pk = nullptr;
    int found = 0;
    for (const NmoRel& r : n.rel)
        if (r.off == n.hdr + 0x10) {
            pk = &r;
            ++found;
        }
    if (found != 1 || pk->si != 1)
        fail("nso: the packet pointer is not one section relocation");
    std::vector<Vert> out;
    int subs = 0;
    walkStrip(n.rodata, pk->add, u32(n.rodata, n.hdr + 0x14), 0, out, subs);
    if (out.empty())
        fail("nso: a hull vertex without a skin record");
    for (const Vert& v : out)
        if (v.skinOff < 0)
            fail("nso: a hull vertex without a skin record");
    return readVertices(n.rodata, std::move(out));
}

// hull_nso: a hull rewritten as rewrite_vertices rewrites its mesh, spliced back at its own size.
Bytes hullNso(const Bytes& data, double scale, const BoneMap& bmap, const Warp& warp, int maxBone) {
    Nmo n(data, false);
    rewriteVertices(n, nsoVertices(n), scale, bmap, warp, maxBone);
    Bytes out = data;
    std::copy(n.rodata.begin(), n.rodata.end(), out.begin() + n.secs[1][7]);
    return out;
}

// nso_concat: one hull of two in base's container and header: base's packet without its trailing NOPs, then
// extra's, padded to a quadword. Each packet keeps its own FLUSH, STCYCL, BASE, OFFSET and MSCALF 0.
Nmo nsoConcat(const Nmo& base, const Nmo& extra) {
    for (const Nmo* n : {&base, &extra})
        for (const NmoRel& r : n->rel)
            if (r.off == n->hdr + 0x10 && r.add != 0)
                fail("nso: a packet not at rodata 0");
    uint32_t na = u32(base.rodata, base.hdr + 0x14);
    const uint32_t nb = u32(extra.rodata, extra.hdr + 0x14);
    while (na >= 4 && u32(base.rodata, na - 4) == 0)
        na -= 4;
    Bytes rd = slice(base.rodata, 0, na);
    app(rd, slice(extra.rodata, 0, nb));
    padTo(rd, 16);
    const uint32_t hdr = static_cast<uint32_t>(rd.size());
    app(rd, slice(base.rodata, base.hdr, base.rodata.size()));
    put32(rd, hdr + 0x14, hdr);
    Nmo out(base.x, false);
    out.rodata = rd;
    for (NmoRel& r : out.rel)
        r.off = r.off - base.hdr + hdr;
    out.hdr = hdr;
    // The entry symbol's value and its symbol-address word name the header.
    for (size_t i = 0; i < out.syms.size(); ++i)
        if (out.syms[i].value == base.hdr) {
            out.syms[i].value = hdr;
            put32(out.x, out.w[24] + 4 * i, hdr);
        }
    return out;
}

// --shoulder wander: SHOULDER_BINS = np.arange(-1.4, 0.61, 0.2), numpy's start + i * delta.
std::vector<double> shoulderBins() {
    const double d = (-1.4 + 0.2) - (-1.4);
    std::vector<double> b;
    for (int i = 0; i < 11; ++i)
        b.push_back(-1.4 + i * d);
    return b;
}
// np.digitize(t, bins) - 1: the bin of t; -1 medial of the bins, bins-1 lateral.
int shoulderBin(const std::vector<double>& bins, double t) {
    int n = 0;
    for (double e : bins)
        if (e <= t)
            ++n;
    return n - 1;
}
// shoulder_t: t (horizontal offset from JOWA along KATA->JOWA over that span squared) and the KATA weight.
void shoulderT(const std::vector<Vert>& vs, const Skel& sk, const std::string& side, std::vector<double>& t,
               std::vector<double>& w) {
    const int k = sk.at("KATA_" + side), j = sk.at("JOWA_" + side);
    Vec3 ax = sub(sk.pos[j], sk.pos[k]);
    ax[1] = 0.0;
    const double L2 = dot(ax, ax);
    t.clear();
    w.clear();
    for (const Vert& v : vs) {
        t.push_back(dot(sub(v.pos, sk.pos[j]), ax) / L2);
        double wk = 0.0;
        for (const auto& bw : v.infl)
            if (bw.first == k)
                wk = bw.second;
        w.push_back(wk);
    }
}
// shoulder_profile: per side the largest KATA weight in each bin; an empty bin between occupied ones
// interpolated (np.interp), 0 medial of them and 1 lateral.
std::map<std::string, std::vector<double>> shoulderProfile(const std::vector<Vert>& vs, const Skel& sk) {
    const std::vector<double> bins = shoulderBins();
    const size_t nb = bins.size() - 1;
    std::map<std::string, std::vector<double>> out;
    for (const std::string side : {"L", "R"}) {
        std::vector<double> t, w;
        shoulderT(vs, sk, side, t, w);
        std::vector<double> caps(nb, 0.0);
        std::vector<bool> has(nb, false);
        for (size_t i = 0; i < vs.size(); ++i) {
            const int b = shoulderBin(bins, t[i]);
            if (b < 0 || b >= static_cast<int>(nb) || !(w[i] > 0))
                continue;
            if (!has[b] || w[i] > caps[b])
                caps[b] = w[i];
            has[b] = true;
        }
        std::vector<int> occ;
        for (size_t b = 0; b < nb; ++b)
            if (has[b])
                occ.push_back(static_cast<int>(b));
        if (occ.empty())
            fail("shoulder profile: no KATA weights");
        std::vector<double> filled = caps;
        for (int g = occ.front(); g < occ.back(); ++g) {
            if (has[g])
                continue;
            size_t j = 0;
            while (!(occ[j] <= g && g < occ[j + 1]))
                ++j;
            const double slope = (caps[occ[j + 1]] - caps[occ[j]]) / static_cast<double>(occ[j + 1] - occ[j]);
            filled[g] = slope * (static_cast<double>(g) - static_cast<double>(occ[j])) + caps[occ[j]];
        }
        for (int b = 0; b < occ.front(); ++b)
            filled[b] = 0.0;
        for (size_t b = occ.back() + 1; b < nb; ++b)
            filled[b] = 1.0;
        out[side] = filled;
    }
    return out;
}
// cap_shoulder_weights: each vertex's KATA weight capped by the bin of its t, the excess to MUNE.
void capShoulderWeights(Nmo& nmo, const Skel& sk, const std::map<std::string, std::vector<double>>& caps) {
    std::vector<Vert> vs = nmoVertices(nmo);
    const std::vector<double> bins = shoulderBins();
    const int mune = sk.at("MUNE");
    for (const std::string side : {"L", "R"}) {
        const int kata = sk.at("KATA_" + side);
        const std::vector<double>& cs = caps.at(side);
        std::vector<double> t, w;
        shoulderT(vs, sk, side, t, w);
        for (size_t i = 0; i < vs.size(); ++i) {
            const int b = shoulderBin(bins, t[i]);
            const double ci = b < 0 ? 0.0 : b >= static_cast<int>(cs.size()) ? 1.0 : cs[b];
            if (w[i] <= ci + 1e-6)
                continue;
            Vert& v = vs[i];
            // dict(v.infl): insertion order, a repeated bone keeps its first place and its last weight
            Infl d;
            for (const auto& bw : v.infl) {
                bool found = false;
                for (auto& e : d)
                    if (e.first == bw.first) {
                        e.second = bw.second;
                        found = true;
                    }
                if (!found)
                    d.push_back(bw);
            }
            bool hasMune = false;
            for (auto& e : d) {
                if (e.first == kata)
                    e.second = ci;
            }
            for (auto& e : d)
                if (e.first == mune) {
                    e.second = e.second + w[i] - ci;
                    hasMune = true;
                }
            if (!hasMune)
                d.push_back({mune, 0.0 + w[i] - ci});
            Infl items;
            for (const auto& e : d)
                if (e.second >= 1e-4)
                    items.push_back(e);
            items = sortedByWeight(items);
            if (items.size() > 3)
                items.resize(3);
            double tot = 0.0;
            for (const auto& e : items)
                tot += e.second;
            for (auto& e : items)
                e.second = e.second / tot;
            v.infl = items;
            if (v.skinOff < 0)
                fail("vertex without a skin record");
            encodeSkin(nmo.rodata, v.skinOff, v.infl);
        }
    }
}

struct BBox {
    Vec3 lo, hi;
    uint32_t strips;
};
BBox blockBbox(const Nmo& nmo) {
    const uint32_t b = nmo.table(0x30).first;
    return {{f32(nmo.rodata, b), f32(nmo.rodata, b + 4), f32(nmo.rodata, b + 8)},
            {f32(nmo.rodata, b + 16), f32(nmo.rodata, b + 20), f32(nmo.rodata, b + 24)},
            u32(nmo.rodata, b + 40)};
}

void setBounds(Nmo& nmo, const Vec3& lo, const Vec3& hi, const uint32_t* strips) {
    const uint32_t b = nmo.table(0x30).first;
    for (int k = 0; k < 3; ++k) {
        putf(nmo.rodata, b + 4 * k, lo[k]);
        putf(nmo.rodata, b + 16 + 4 * k, hi[k]);
    }
    putf(nmo.rodata, b + 12, 1.0);
    putf(nmo.rodata, b + 28, 1.0);
    if (strips)
        put32(nmo.rodata, b + 40, *strips);
    const Vec3 c{(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
    const double r = norm(sub(hi, c));
    for (int k = 0; k < 3; ++k)
        putf(nmo.rodata, nmo.hdr + 0x20 + 4 * k, c[k]);
    putf(nmo.rodata, nmo.hdr + 0x2C, r);
}

void pointsMinMax(const std::vector<Vert>& vs, Vec3& lo, Vec3& hi) {
    if (vs.empty())
        fail("mesh without vertices");
    lo = hi = vs[0].pos;
    for (const Vert& v : vs) {
        lo = vmin(lo, v.pos);
        hi = vmax(hi, v.pos);
    }
}

// merge_nmo
Nmo mergeNmo(const Nmo& base, const Nmo& extra) {
    Nmo out(base.x, true);
    out.rodata = base.rodata;
    out.rel = base.rel;
    std::map<std::string, uint32_t> gsym;
    for (size_t i = 0; i < base.names.size(); ++i)
        if (i >= base.nloc)
            gsym[base.names[i]] = static_cast<uint32_t>(i);
    auto symOf = [&](uint32_t si) -> uint32_t {
        if (si < extra.nloc)
            return si;
        const auto it = gsym.find(extra.names.at(si));
        if (it == gsym.end())
            fail("texture " + extra.names.at(si) + " of the appended mesh has no symbol in the base");
        return it->second;
    };
    auto pad16 = [&]() { padTo(out.rodata, 16); };
    pad16();
    const uint32_t H = static_cast<uint32_t>(out.rodata.size());
    app(out.rodata, extra.rodata);
    for (const NmoRel& r : extra.rel) {
        if (r.si < extra.nloc) {
            if (u32(extra.rodata, r.off) != r.add)
                fail("pointer field does not hold its addend");
            put32(out.rodata, r.off + H, r.add + H);
        }
        out.rel.push_back({r.off + H, symOf(r.si), r.rt, r.si < extra.nloc ? r.add + H : r.add, 0});
    }
    const auto btex = base.texNames(), etex = extra.texNames();
    std::map<uint32_t, uint32_t> tmap;
    for (size_t i = 0; i < etex.size(); ++i) {
        const auto it = std::find(btex.begin(), btex.end(), etex[i]);
        if (it == btex.end())
            fail("texture " + etex[i] + " of the appended mesh is not in the base's table");
        tmap[static_cast<uint32_t>(i)] = static_cast<uint32_t>(it - btex.begin());
    }
    auto copyTable = [&](uint32_t slot, uint32_t stride, const std::function<void(Bytes&, size_t)>& fix) {
        const auto bt = base.table(slot), et = extra.table(slot);
        pad16();
        const uint32_t T = static_cast<uint32_t>(out.rodata.size());
        const Bytes bpart = slice(base.rodata, bt.first, bt.first + bt.second * stride);
        app(out.rodata, bpart);
        for (const NmoRel& r : base.rel)
            if (bt.first <= r.off && r.off < bt.first + bt.second * stride)
                out.rel.push_back({T + r.off - bt.first, r.si, r.rt, r.add, 0});
        const uint32_t E = static_cast<uint32_t>(out.rodata.size());
        Bytes ent = slice(extra.rodata, et.first, et.first + et.second * stride);
        for (const NmoRel& r : extra.rel)
            if (et.first <= r.off && r.off < et.first + et.second * stride && r.si < extra.nloc)
                put32(ent, r.off - et.first, r.add + H);
        for (uint32_t k = 0; k < et.second; ++k)
            fix(ent, k * stride);
        app(out.rodata, ent);
        for (const NmoRel& r : extra.rel)
            if (et.first <= r.off && r.off < et.first + et.second * stride)
                out.rel.push_back({E + r.off - et.first, symOf(r.si), r.rt, r.si < extra.nloc ? r.add + H : r.add, 0});
        return std::make_pair(T, bt.second + et.second);
    };
    auto fixSurf = [&](Bytes& b, size_t o) {
        for (uint32_t f : {0x2Cu, 0x3Cu}) {
            const uint32_t t = u32(b, o + f);
            const auto it = tmap.find(t);
            if (it != tmap.end())
                put32(b, o + f, it->second);
        }
    };
    const uint32_t nsurfBase = base.table(0x50).second;
    auto fixGeo = [&](Bytes& b, size_t o) { put32(b, o + 8, u32(b, o + 8) + nsurfBase); };
    const auto S = copyTable(0x50, 288, fixSurf);
    const auto G = copyTable(0x60, 32, fixGeo);
    pad16();
    const uint32_t B = static_cast<uint32_t>(out.rodata.size());
    const uint32_t bb = base.table(0x30).first;
    app(out.rodata, slice(base.rodata, bb, bb + 48));
    pad16();
    const uint32_t Hd = static_cast<uint32_t>(out.rodata.size());
    app(out.rodata, slice(base.rodata, base.hdr, base.hdr + 0x80));
    put32(out.rodata, Hd + 0x30, B);
    put32(out.rodata, Hd + 0x50, S.first);
    put32(out.rodata, Hd + 0x54, S.second);
    put32(out.rodata, Hd + 0x60, G.first);
    put32(out.rodata, Hd + 0x64, G.second);
    std::vector<NmoRel> hdrRel;
    for (const NmoRel& r : base.rel)
        if (base.hdr <= r.off && r.off < base.hdr + 0x80)
            hdrRel.push_back(r);
    for (const NmoRel& r : hdrRel) {
        const uint32_t k = r.off - base.hdr;
        const uint32_t a = k == 0x30 ? B : k == 0x50 ? S.first : k == 0x60 ? G.first : r.add;
        out.rel.push_back({Hd + k, r.si, r.rt, a, 0});
    }
    std::memset(out.rodata.data() + base.hdr, 0, 4);
    std::memset(out.rodata.data() + H + extra.hdr, 0, 4);
    out.hdr = Hd;
    return out;
}

// add_textures
Nmo addTextures(const Nmo& base, const Nmo& extra) {
    const auto btex = base.texNames();
    Nmo out(base.x, true);
    out.rodata = base.rodata;
    out.rel = base.rel;
    out.syms = base.syms;
    out.names = base.names;
    out.preTail.clear();
    out.strTail.clear();
    const uint32_t strEnd = static_cast<uint32_t>(base.strtabEnd() - base.w[22]);
    const auto et = extra.table(0x40), bt = base.table(0x40);
    struct E {
        Bytes ent;
        std::vector<NmoRel> rs;
        bool isNew;
        std::string t;
        uint32_t si;
    };
    std::vector<E> ents;
    for (uint32_t i = 0; i < bt.second; ++i) {
        E e;
        e.ent = slice(base.rodata, bt.first + 32 * i, bt.first + 32 * i + 32);
        for (const NmoRel& r : base.rel)
            if (bt.first + 32 * i <= r.off && r.off < bt.first + 32 * i + 32)
                e.rs.push_back(r);
        e.isNew = false;
        ents.push_back(e);
    }
    const auto etn = extra.texNames();
    for (size_t i = 0; i < etn.size(); ++i) {
        const std::string& t = etn[i];
        if (std::find(btex.begin(), btex.end(), t) != btex.end())
            continue;
        const uint32_t e = et.first + 32 * static_cast<uint32_t>(i);
        std::vector<NmoRel> rs, g;
        for (const NmoRel& r : extra.rel)
            if (e <= r.off && r.off < e + 32) {
                rs.push_back(r);
                if (r.si >= extra.nloc)
                    g.push_back(r);
            }
        if (g.size() != 1 || extra.names.at(g[0].si) != t)
            fail("texture entry " + t + ": no single global");
        const uint32_t si = static_cast<uint32_t>(out.syms.size());
        Sym sym = extra.syms.at(g[0].si);
        sym.name = strEnd + static_cast<uint32_t>(out.strTail.size());
        appStr(out.strTail, t);
        out.strTail.push_back(0);
        out.syms.push_back(sym);
        out.names.push_back(t);
        app32(out.preTail, si);
        E n;
        n.ent = slice(extra.rodata, e, e + 32);
        for (const NmoRel& r : rs)
            n.rs.push_back({r.off - e, r.si, r.rt, r.add, 0});
        n.isNew = true;
        n.t = t;
        n.si = si;
        ents.push_back(n);
    }
    padTo(out.rodata, 16);
    const uint32_t T = static_cast<uint32_t>(out.rodata.size());
    out.rodata.insert(out.rodata.end(), 32 * ents.size(), 0);
    for (size_t k = 0; k < ents.size(); ++k) {
        E& en = ents[k];
        const uint32_t o = T + 32 * static_cast<uint32_t>(k);
        if (!en.isNew) {
            std::copy(en.ent.begin(), en.ent.end(), out.rodata.begin() + o);
            for (const NmoRel& r : en.rs)
                out.rel.push_back({o + r.off - (bt.first + 32 * static_cast<uint32_t>(k)), r.si, r.rt, r.add, 0});
            continue;
        }
        const uint32_t so = static_cast<uint32_t>(out.rodata.size());
        appStr(out.rodata, en.t);
        out.rodata.push_back(0);
        put32(en.ent, 0x18, (u32(en.ent, 0x18) & 0xFFFF0000u) | static_cast<uint32_t>(k));
        put32(en.ent, 4, so);
        put32(en.ent, 0x10, 0);
        std::copy(en.ent.begin(), en.ent.end(), out.rodata.begin() + o);
        for (const NmoRel& r : en.rs) {
            if (r.si >= extra.nloc)
                out.rel.push_back({o + r.off, en.si, r.rt, r.add, 0});
            else if (r.off == 4)
                out.rel.push_back({o + 4, r.si, r.rt, so, 0});
            else
                fail("texture entry " + en.t + ": unexpected relocation");
        }
    }
    padTo(out.rodata, 16);
    NmoRel* hr = nullptr;
    int count = 0;
    for (NmoRel& r : out.rel)
        if (r.off == base.hdr + 0x40) {
            if (!hr)
                hr = &r;
            ++count;
        }
    if (count != 1)
        fail("NMO header texture slot is not relocated once");
    hr->add = T;
    put32(out.rodata, base.hdr + 0x40, T);
    put32(out.rodata, base.hdr + 0x44, static_cast<uint32_t>(ents.size()));
    return out;
}

// ------------------------------------------------------------------------- cloth (.cls)

struct ClsStats {
    int grids = 0, rows = 0, anchors = 0, listsSkipped = 0;
    std::set<int> bones;
};
using RowFn = std::function<void(Bytes&, size_t, std::int32_t, uint32_t)>;
using AnchorFn = std::function<void(Bytes&, size_t, int)>;

Bytes clsWalk(const Bytes& x, const RowFn& rowFn, const AnchorFn& anchorFn, ClsStats& st) {
    const Content c = extract(x);
    const Words w = words(x, 0, 28);
    const uint32_t s1 = decode(x).secs.at(1)[7];
    Bytes rd = c.secs.at(1);
    std::map<uint32_t, uint32_t> ro;
    if (c.rel.count(1))
        for (const Rel& r : c.rel.at(1))
            ro[r.off] = r.add;
    auto RO = [&](uint32_t k) {
        const auto it = ro.find(k);
        if (it == ro.end())
            fail("cls: an unrelocated pointer");
        return it->second;
    };
    const uint32_t e = w[4];
    struct Row {
        uint32_t q;
        std::vector<std::pair<uint32_t, int>> anc;
    };
    std::vector<std::pair<uint32_t, std::vector<Row>>> grids;
    std::vector<std::pair<uint32_t, uint32_t>> used;
    std::set<uint32_t> seen;
    uint32_t i = 0;
    while (i16(rd, e + 0x34 * i) >= 0) {
        const uint32_t d = e + 0x34 * i;
        const uint32_t rows = u32(rd, d + 4), cols = u32(rd, d + 8);
        std::vector<Row> rws;
        for (uint32_t r = 0; r < rows; ++r) {
            const uint32_t q = RO(d + 0x28) + 0x24 * r;
            used.push_back({q, q + 0x24});
            Row row{q, {}};
            for (const auto co : {std::make_pair(0xCu, 0x10u), std::make_pair(0x14u, 0x18u)}) {
                const uint32_t cnt = u32(rd, q + co.first);
                for (uint32_t k = 0; k < cnt; ++k) {
                    const uint32_t a = RO(q + co.second) + 0x20 * k;
                    if (seen.count(a))
                        fail("cls: an anchor is shared between rows");
                    seen.insert(a);
                    used.push_back({a, a + 0x20});
                    row.anc.push_back({a, static_cast<int>(k)});
                }
            }
            rws.push_back(row);
        }
        grids.push_back({cols, rws});
        ++i;
    }
    used.push_back({e, e + 0x34 * (i + 1)});
    std::set<uint32_t> lists;
    for (const auto& g : grids) {
        const uint32_t cols = g.first;
        for (const Row& row : g.second) {
            std::int32_t lst = static_cast<std::int32_t>(RO(row.q));
            const uint32_t lo = static_cast<uint32_t>(lst), hi = lo + 8 * cols;
            bool overlap = lists.count(lo) > 0;
            for (const auto& u : used)
                if (lo < u.second && u.first < hi)
                    overlap = true;
            if (overlap) {
                lst = -1;
                ++st.listsSkipped;
            } else
                lists.insert(lo);
            rowFn(rd, row.q, lst, cols);
            for (const auto& a : row.anc) {
                anchorFn(rd, a.first, a.second);
                st.bones.insert(i32(rd, a.first));
                ++st.anchors;
            }
            ++st.rows;
        }
        ++st.grids;
    }
    Bytes y = x;
    need(y, s1, rd.size());
    std::copy(rd.begin(), rd.end(), y.begin() + s1);
    return y;
}

RowFn scaleRow(double scale) {
    return [scale](Bytes& rd, size_t q, std::int32_t lst, uint32_t cols) {
        const double ln = f32(rd, q + 4), inv = f32(rd, q + 8);
        putf(rd, q + 4, ln * scale);
        putf(rd, q + 8, inv / scale);
        if (lst < 0)
            return;
        for (uint32_t k = 0; k < cols; ++k) {
            const double a = f32(rd, lst + 8 * k), b = f32(rd, lst + 8 * k + 4);
            putf(rd, lst + 8 * k, a * scale);
            putf(rd, lst + 8 * k + 4, b / scale);
        }
    };
}

Bytes scaleCls(const Bytes& x, double scale, ClsStats& st, const Mat3* turn, double lengthScale) {
    return clsWalk(
        x, scaleRow(lengthScale),
        [scale, turn](Bytes& rd, size_t a, int) {
            const double vx = f32(rd, a + 16), vy = f32(rd, a + 20), vz = f32(rd, a + 24);
            Vec3 v{vx * scale, vy * scale, vz * scale};
            if (turn)
                v = gemvF(*turn, v);
            putf(rd, a + 16, v[0]);
            putf(rd, a + 20, v[1]);
            putf(rd, a + 24, v[2]);
        },
        st);
}

Bytes transferCls(const Bytes& x, const Skel& src, const Skel& dst, const std::vector<Vec3>& dstPos, double scale,
                  const BoneMap& bmap, ClsStats& st, const Mat3* turn, double lengthScale) {
    return clsWalk(
        x, scaleRow(lengthScale),
        [&](Bytes& rd, size_t a, int) {
            const int b = i32(rd, a);
            const int d = bmap.at(b).at(0).first;
            const double vx = f32(rd, a + 16), vy = f32(rd, a + 20), vz = f32(rd, a + 24), vw = f32(rd, a + 28);
            put32(rd, a, static_cast<uint32_t>(d));
            if (std::fabs(vw) < 1e-12) {
                putf(rd, a + 16, vx * scale);
                putf(rd, a + 20, vy * scale);
                putf(rd, a + 24, vz * scale);
                return;
            }
            const Mat3 Rs = boneFrame(src, b), Rd = boneFrame(dst, d);
            const Vec3 ts = src.pos[b], td = dstPos[d];
            const Vec3 p = gemvF(Rs, Vec3{vx / vw, vy / vw, vz / vw});
            Vec3 q = mul(scale, add(p, ts));
            if (turn)
                q = gemvF(*turn, q);
            const Vec3 loc = gemvC(transpose(Rd), sub(q, td));
            putf(rd, a + 16, loc[0] * vw);
            putf(rd, a + 20, loc[1] * vw);
            putf(rd, a + 24, loc[2] * vw);
        },
        st);
}

Bytes collapseCls(const Bytes& x, int bone, ClsStats& st) {
    return clsWalk(
        x, scaleRow(1e-3),
        [bone](Bytes& rd, size_t a, int k) {
            put32(rd, a, static_cast<uint32_t>(bone));
            putf(rd, a + 16, 0.0);
            putf(rd, a + 20, 0.0);
            putf(rd, a + 24, 0.0);
            putf(rd, a + 28, k == 0 ? 1.0 : 0.0);
        },
        st);
}

// ------------------------------------------------------------------------- SKB rewrites

struct SkbLayout {
    uint32_t rod, base;
    std::vector<uint32_t> bones;
    std::vector<std::pair<uint32_t, std::string>> opts;
};
SkbLayout skbLayout(const Bytes& data) {
    const Words w = words(data, 0, 28);
    SkbLayout l;
    l.rod = u32(data, w[23] + 32 + 28);
    l.base = l.rod + w[4];
    if (u32(data, l.base) != 1)
        fail("not an SKB");
    const uint32_t n = u32(data, l.base + 4);
    for (uint32_t i = 0; i < n; ++i)
        l.bones.push_back(l.rod + u32(data, l.base + 44 + 8 * i));
    const uint32_t no = u32(data, l.base + 32), oo = u32(data, l.base + 36), on = u32(data, l.base + 40);
    std::vector<std::string> names;
    if (no) {
        size_t p = l.rod + on;
        for (uint32_t k = 0; k < no; ++k) {
            const auto it = std::find(data.begin() + std::min(p, data.size()), data.end(), 0);
            names.push_back(std::string(data.begin() + std::min(p, data.size()), it));
            p = (it - data.begin()) + 1;
        }
    }
    for (uint32_t k = 0; k < no; ++k)
        l.opts.push_back({l.rod + oo + 0x40 * k, names[k]});
    return l;
}
double rootHeight(const Bytes& data) {
    return f32(data, skbLayout(data).base + 0x14);
}

Bytes scaleSkb(const Bytes& data, double s) {
    const SkbLayout l = skbLayout(data);
    if (!l.opts.empty())
        fail("SKB with option nodes cannot be scaled");
    Bytes y = data;
    for (uint32_t a : l.bones)
        for (int k = 0; k < 3; ++k)
            putf(y, a + 16 + 4 * k, f32(data, a + 16 + 4 * k) * s);
    return y;
}

using OptMap = std::function<bool(int, const Vec3&, const std::string&, Vec3&)>;

Bytes fitSkb(const Bytes& data, const Skel& sk, const std::vector<Vec3>& J, const double* height,
             const OptMap* optMap) {
    const SkbLayout l = skbLayout(data);
    Bytes y = data;
    std::vector<Mat3> frames;
    for (size_t b = 0; b < sk.names.size(); ++b)
        frames.push_back(boneFrame(sk, static_cast<int>(b)));
    for (size_t i = 0; i < l.bones.size(); ++i) {
        const int p = sk.parent[i];
        const Vec3 t = p < 0 ? J[i] : gemvC(transpose(frames[p]), sub(J[i], J[p]));
        writePos(y, l.bones[i] + 16, t);
    }
    if (height)
        putf(y, l.base + 0x14, *height);
    for (const auto& o : l.opts) {
        const uint32_t a = o.first;
        const int par = i32(data, a + 0x30);
        if (!optMap || par < 0 || par >= 0x10000)
            continue;
        const Vec3 t{f32(data, a + 16), f32(data, a + 20), f32(data, a + 24)};
        const Vec3 P = add(gemvF(frames[par], t), sk.pos[par]);
        Vec3 Q;
        if (!(*optMap)(par, P, o.second, Q))
            continue;
        writePos(y, a + 16, gemvC(transpose(frames[par]), sub(Q, J[par])));
    }
    return y;
}

// append_bones: the player SKB with the source's bones `add` appended in that order at model-space `joints`
// with world rotations `wqs`, parents outside `add` mapped to the player's `anchor`, the first root hung
// after the anchor's last child (or as its child).
Bytes appendBones(const Bytes& data, const Skel& sk, const Bytes& srcData, const Skel& skSrc,
                  const std::vector<int>& add, const std::string& anchor, const std::vector<Vec3>& joints,
                  const std::vector<Quat>& wqs) {
    Nmo s(data, false);
    const Nmo g(srcData, false);
    const Bytes rd = s.rodata;
    const uint32_t h = s.hdr;
    const uint32_t n = u32(rd, h + 4), rec = u32(rd, h + 8), orecs = u32(rd, h + 0x24), onames = u32(rd, h + 0x28);
    if (n != sk.names.size() || onames != rec + 64 * n - 4 || orecs < onames || h < orecs)
        fail("player SKB layout");
    if (s.rel.size() != n + 3 || s.rel[n].off != h + 8 || s.rel[n + 1].off != h + 0x24 || s.rel[n + 2].off != h + 0x28)
        fail("player SKB relocations are not the names then the header");
    for (uint32_t i = 0; i < n; ++i)
        if (s.rel[i].off != rec + 64 * i)
            fail("player SKB relocations are not the names then the header");
    const uint32_t grec = u32(g.rodata, g.hdr + 8);
    std::map<int, int> nw;
    for (size_t k = 0; k < add.size(); ++k)
        nw[add[k]] = static_cast<int>(n + k);
    const int anchorBone = sk.at(anchor);
    auto remap = [&](int gi, bool& ok) {
        if (gi < 0)
            return -1;
        const auto it = nw.find(gi);
        if (it != nw.end())
            return it->second;
        if (skSrc.names[gi] == anchor)
            return anchorBone;
        ok = false;
        return 0;
    };
    std::vector<std::string> names;
    for (uint32_t i = 0; i < n; ++i)
        names.push_back(cstrAt(rd, u32(rd, rec + 64 * i)));
    for (int gi : add)
        names.push_back("Bone_" + skSrc.names[gi]);
    Bytes strs;
    std::vector<uint32_t> noff;
    for (const std::string& nm : names) {
        noff.push_back(static_cast<uint32_t>(strs.size()));
        appStr(strs, nm);
        strs.push_back(0);
    }
    padTo(strs, 16);
    Bytes recs = slice(rd, rec, rec + 64 * n);
    std::vector<Quat> wq = sk.wq;
    std::vector<Vec3> J = sk.pos;
    for (size_t k = 0; k < add.size(); ++k) {
        const int gi = add[k];
        bool ok = true;
        const int p = remap(skSrc.parent[gi], ok);
        if (!ok)
            fail(skSrc.names[gi] + " hangs from a bone outside the appended ones");
        Bytes r = slice(g.rodata, grec + 64 * gi, grec + 64 * gi + 64);
        const Quat pq = wq[p];
        const Quat q = qcompose(wqs[k], {pq[0], -pq[1], -pq[2], -pq[3]});
        const Vec3 Jk = joints[k];
        Mat3 Rp;
        for (int j = 0; j < 3; ++j) {
            Vec3 e{0, 0, 0};
            e[j] = 1;
            const Vec3 c = qapply(pq, e);
            for (int i = 0; i < 3; ++i)
                Rp[i][j] = c[i];
        }
        writePos(r, 16, gemvC(transpose(Rp), sub(Jk, J[p])));
        putf(r, 32, q[1]);
        putf(r, 36, q[2]);
        putf(r, 40, q[3]);
        putf(r, 44, q[0]);
        const int child = remap(i32(r, 48), ok), sib = remap(i32(r, 52), ok);
        if (!ok)
            fail(skSrc.names[gi] + " links outside the appended bones");
        put32(r, 48, static_cast<uint32_t>(child));
        put32(r, 52, static_cast<uint32_t>(sib));
        put32(r, 56, static_cast<uint32_t>(p));
        put32(r, 60, 0);
        wq.push_back(qcompose(q, pq));
        J.push_back(Jk);
        app(recs, r);
    }
    int first = -1;
    for (int gi : add)
        if (skSrc.parent[gi] == skSrc.at(anchor)) {
            first = gi;
            break;
        }
    if (first < 0)
        fail("no appended bone hangs from " + anchor);
    int sib = i32(recs, 64 * anchorBone + 48);
    if (sib < 0) {
        put32(recs, 64 * anchorBone + 48, static_cast<uint32_t>(nw[first]));
    } else {
        while (i32(recs, 64 * sib + 52) >= 0)
            sib = i32(recs, 64 * sib + 52);
        put32(recs, 64 * sib + 52, static_cast<uint32_t>(nw[first]));
    }
    for (size_t i = 0; i < names.size(); ++i)
        put32(recs, 64 * i, noff[i]);
    const Bytes tail = slice(rd, onames, h);
    const uint32_t rec2 = static_cast<uint32_t>(strs.size());
    const uint32_t on2 = rec2 + static_cast<uint32_t>(recs.size()) - 4;
    const uint32_t or2 = on2 + (orecs - onames);
    const uint32_t h2 = on2 + static_cast<uint32_t>(tail.size());
    Bytes out = strs;
    app(out, recs);
    out.resize(on2);
    app(out, tail);
    Bytes hdr = slice(rd, h, rd.size());
    put32(hdr, 4, static_cast<uint32_t>(names.size()));
    put32(hdr, 8, rec2);
    put32(hdr, 0x24, or2);
    put32(hdr, 0x28, on2);
    app(out, hdr);
    s.rodata = out;
    s.hdr = h2;
    s.rel.clear();
    for (size_t i = 0; i < names.size(); ++i)
        s.rel.push_back({static_cast<uint32_t>(rec2 + 64 * i), 1, 2, noff[i], 0});
    s.rel.push_back({h2 + 8, 1, 2, rec2, 0});
    s.rel.push_back({h2 + 0x24, 1, 2, or2, 0});
    s.rel.push_back({h2 + 0x28, 1, 2, on2, 0});
    return s.buildBytes();
}

// append_skirt_bones: the SKIRT bones under KOSI at scale x her joints, her world rotations.
Bytes appendSkirtBones(const Bytes& data, const Skel& sk, const Bytes& srcData, const Skel& skSrc, double scale) {
    std::vector<int> add;
    std::vector<Vec3> joints;
    std::vector<Quat> wqs;
    for (size_t i = 0; i < skSrc.names.size(); ++i)
        if (startsWith(skSrc.names[i], "SKIRT")) {
            add.push_back(static_cast<int>(i));
            joints.push_back(mul(scale, skSrc.pos[i]));
            wqs.push_back(skSrc.wq[i]);
        }
    return appendBones(data, sk, srcData, skSrc, add, "KOSI", joints, wqs);
}

// append_hair_bones: girl_A_hair's strand bones (all but its KAO) under the player's KAO at `joints`, each
// with KAO's bind world rotation.
Bytes appendHairBones(const Bytes& data, const Skel& sk, const Bytes& srcData, const Skel& skSrc,
                      const std::vector<Vec3>& joints) {
    std::vector<int> add;
    for (size_t i = 1; i < skSrc.names.size(); ++i)
        add.push_back(static_cast<int>(i));
    return appendBones(data, sk, srcData, skSrc, add, "KAO", joints,
                       std::vector<Quat>(add.size(), sk.wq[sk.at("KAO")]));
}

// hang_appended_from_root: each appended chain's first bone (+0x38 still KOSI or KAO, which the rigs look for)
// moved from its anchor's child list to the end of bone 0's sibling list at its model-space bind, so no
// layer's subtree walk (walkSkeletonQuatNlerp) reaches bones past the motions' 29 channels.
Bytes hangAppendedFromRoot(const Bytes& data, int n0) {
    const Skel sk(data);
    const SkbLayout l = skbLayout(data);
    const int n = static_cast<int>(sk.names.size());
    const uint32_t rec = l.rod + u32(data, l.base + 8);
    Bytes y = data;
    auto at = [&](int i, int k) { return rec + 64u * static_cast<uint32_t>(i) + 48u + 4u * static_cast<uint32_t>(k); };
    auto link = [&](int i, int k) { return i32(y, at(i, k)); };
    auto setLink = [&](int i, int k, int v) { put32(y, at(i, k), static_cast<uint32_t>(v)); };
    std::vector<int> roots;
    for (int a = 0; a < n0; ++a) {
        std::vector<int> kids, keep;
        for (int c = link(a, 0); c >= 0; c = link(c, 1))
            kids.push_back(c);
        for (int c : kids)
            if (c < n0)
                keep.push_back(c);
        if (!std::equal(keep.begin(), keep.end(), kids.begin()))
            fail(sk.names[a] + ": appended bones before a retail child");
        roots.insert(roots.end(), kids.begin() + static_cast<std::ptrdiff_t>(keep.size()), kids.end());
        for (size_t i = 0; i < keep.size(); ++i)
            setLink(keep[i], 1, i + 1 < keep.size() ? keep[i + 1] : -1);
        if (keep.size() != kids.size())
            setLink(a, 0, keep.empty() ? -1 : keep[0]);
    }
    std::vector<int> want, got = roots;
    for (int i = n0; i < n; ++i)
        if (sk.parent[i] < n0)
            want.push_back(i);
    std::sort(got.begin(), got.end());
    if (got != want)
        fail("appended chain roots not all in their anchors' child lists");
    int last = 0;
    while (link(last, 1) >= 0)
        last = link(last, 1);
    for (int r : roots) {
        setLink(last, 1, r);
        setLink(r, 1, -1);
        last = r;
        const uint32_t b = rec + 64u * static_cast<uint32_t>(r);
        writePos(y, b + 16, sk.pos[r]);
        putf(y, b + 32, sk.wq[r][1]);
        putf(y, b + 36, sk.wq[r][2]);
        putf(y, b + 40, sk.wq[r][3]);
        putf(y, b + 44, sk.wq[r][0]);
    }
    return y;
}

Bytes fitWeightinfo(const Bytes& text, const Skel& sk) {
    std::vector<std::string> lines;
    {
        std::string cur;
        for (uint8_t c : text) {
            if (c == '\n') {
                lines.push_back(cur);
                cur.clear();
            } else
                cur.push_back(static_cast<char>(c));
        }
        lines.push_back(cur);
    }
    auto split = [](const std::string& s) {
        std::vector<std::string> f;
        std::string cur;
        for (char c : s) {
            if (c == ' ') {
                f.push_back(cur);
                cur.clear();
            } else
                cur.push_back(c);
        }
        f.push_back(cur);
        return f;
    };
    auto hx = [](double v) {
        const float f = static_cast<float>(v);
        uint32_t b;
        std::memcpy(&b, &f, 4);
        return hex8(b);
    };
    auto unhex = [](const std::string& s) {
        const uint32_t b = static_cast<uint32_t>(std::stoul(s, nullptr, 16));
        float f;
        std::memcpy(&f, &b, 4);
        return static_cast<double>(f);
    };
    std::vector<std::string> out;
    size_t k = 0;
    Vec3 off{0, 0, 0};
    for (const std::string& ln : lines) {
        std::vector<std::string> f = split(ln);
        if (f.size() < 14 || !startsWith(f[0], "Bone_")) {
            out.push_back(ln);
            continue;
        }
        if (k >= sk.names.size() || shortName(f[0]) != sk.names[k])
            fail("weightinfo line disagrees with the SKB bone order");
        if (k == 0)
            for (int j = 0; j < 3; ++j)
                off[j] = unhex(f[4 + j]) - sk.pos[0][j];
        for (int j = 0; j < 3; ++j)
            f[1 + j] = hx(sk.bones[k].t[j]);
        for (int j = 0; j < 3; ++j)
            f[4 + j] = hx(sk.pos[k][j] + off[j]);
        std::string joined;
        for (size_t q = 0; q < f.size(); ++q)
            joined += (q ? " " : "") + f[q];
        out.push_back(joined);
        ++k;
    }
    std::string y;
    for (size_t q = 0; q < out.size(); ++q)
        y += (q ? "\n" : "") + out[q];
    if (y.size() != text.size() || k != sk.names.size())
        fail("weightinfo rewrite changed its size");
    return bytesOf(y);
}

using FileMap = std::map<std::string, Bytes>;

Bytes replaceSkel(const Bytes& blob, const FileMap& files, size_t& n) {
    Entries ents = parseGroup(blob);
    n = 0;
    for (Entry& e : ents) {
        if (e.type != 116 || !e.hasPl)
            continue;
        for (Sub& s : e.pl.subs) {
            const auto it = files.find(rstripNul(s.path));
            if (it != files.end()) {
                s.data = it->second;
                ++n;
            }
        }
    }
    return writeGroup(ents);
}

Bytes replaceSubs(const Bytes& blob, const FileMap& files) {
    Entries ents = parseGroup(blob);
    std::set<std::string> done;
    for (Entry& e : ents)
        if (e.hasPl)
            for (Sub& s : e.pl.subs) {
                const auto it = files.find(rstripNul(s.path));
                if (it != files.end()) {
                    s.data = it->second;
                    done.insert(it->first);
                }
            }
    if (done.size() != files.size())
        fail("sub-files not found in the group");
    return writeGroup(ents);
}

// ------------------------------------------------------------------------- texsegs and groups

std::pair<Entry, Entries> texsegClosure(const Entries& ents, const std::string& name) {
    std::vector<const Entry*> ts;
    for (const Entry& e : ents)
        if (e.type == 2 && e.name() == name)
            ts.push_back(&e);
    if (ts.size() != 1)
        fail("texseg " + name + " not found once");
    const DefParts p = defParts(ts[0]->xff);
    Entries tex;
    for (size_t i = 1; i < p.A.size(); ++i) {
        const uint32_t h = p.A[i][1];
        const Entry* m = nullptr;
        for (const Entry& e : ents)
            if (e.type == 1 && e.hash == h) {
                m = &e;
                break;
            }
        if (!m)
            fail("tex hash " + hex8(h) + " of " + name + " missing");
        tex.push_back(*m);
    }
    return {*ts[0], tex};
}

Bytes rebuildGroup(const Bytes& blob, const Bytes& nmoData, const Entry& texsegSrc, const Entries& texSrc,
                   const Bytes* clsData) {
    const Entries ents = parseGroup(blob);
    Entries out;
    bool tex = false;
    int texseg = 0, nmo = 0, cls = 0;
    for (Entry e : ents) {
        if (e.type == 1) {
            if (!tex) {
                out.insert(out.end(), texSrc.begin(), texSrc.end());
                tex = true;
            }
            continue;
        }
        if (e.type == 2) {
            const std::string name = e.name();
            const auto r = renameDef(texsegSrc.xff, name);
            if (r.second != e.hash)
                fail("renamed texseg " + name + " hashes to " + hex8(r.second));
            e.xff = r.first;
            ++texseg;
        } else if (e.type == 117) {
            if (e.pl.subs.size() != 1)
                fail("dispobj with more than one mesh");
            e.pl.subs[0].data = nmoData;
            ++nmo;
        } else if (e.type == 124 && clsData) {
            e.pl.subs.at(0).data = *clsData;
            ++cls;
        }
        out.push_back(e);
    }
    if (!tex || texseg != 1 || nmo != 1 || cls != (clsData ? 1 : 0))
        fail("group rewrite incomplete");
    return writeGroup(out);
}

Bytes rebuildAltarGroup(const Bytes& blob, const FileMap& files, const std::map<std::string, Bytes>& texsegs,
                        const Entries& texSrc) {
    const Entries ents = parseGroup(blob);
    std::set<uint32_t> keepRows, drop;
    for (const Entry& e : ents)
        if (e.type == 2) {
            const DefParts p = defParts(e.xff);
            std::set<uint32_t>& into = texsegs.count(e.name()) ? drop : keepRows;
            for (size_t i = 1; i < p.A.size(); ++i)
                into.insert(p.A[i][1]);
        }
    for (uint32_t h : keepRows)
        drop.erase(h);
    Entries add;
    std::set<uint32_t> seen;
    for (const Entry& t : texSrc)
        if (!seen.count(t.hash)) {
            seen.insert(t.hash);
            add.push_back(t);
        }
    std::set<uint32_t> present;
    for (const Entry& e : ents)
        if (!(e.type == 1 && drop.count(e.hash)))
            present.insert(e.hash);
    Entries add2;
    for (const Entry& t : add)
        if (!present.count(t.hash))
            add2.push_back(t);
    Entries out;
    bool tex = false;
    int texseg = 0;
    std::set<std::string> doneFiles;
    for (Entry e : ents) {
        if (e.type == 1 && drop.count(e.hash)) {
            if (!tex) {
                out.insert(out.end(), add2.begin(), add2.end());
                tex = true;
            }
            continue;
        }
        if (e.type == 2 && texsegs.count(e.name())) {
            const auto r = renameDef(texsegs.at(e.name()), e.name());
            if (r.second != e.hash)
                fail("renamed texseg " + e.name() + " hashes to " + hex8(r.second));
            e.xff = r.first;
            ++texseg;
        }
        if (e.hasPl)
            for (Sub& s : e.pl.subs) {
                const auto it = files.find(rstripNul(s.path));
                if (it != files.end()) {
                    s.data = it->second;
                    doneFiles.insert(it->first);
                }
            }
        out.push_back(e);
    }
    if (!tex || texseg != static_cast<int>(texsegs.size()) || doneFiles.size() != files.size())
        fail("altar rewrite incomplete");
    return writeGroup(out);
}

Bytes texsegBuild(const Bytes& donor, const std::vector<uint32_t>& hashes) {
    const Content c = extract(donor);
    const DefParts p = defParts(donor);
    const Bytes& old = c.secs.at(1);
    const uint32_t sh = p.sh;
    Words shw = words(old, sh, 10);
    const std::vector<Rel>& rel1 = c.rel.at(1);
    const Rel* nameRel = nullptr;
    for (const Rel& r : rel1)
        if (r.off == sh) {
            nameRel = &r;
            break;
        }
    if (!nameRel)
        fail("texseg donor without a name relocation");
    const Bytes name = slice(old, nameRel->add, old.size());
    const uint32_t n = static_cast<uint32_t>(hashes.size());
    Bytes s1(12 * (n + 1), 0);
    for (uint32_t i = 1; i <= n; ++i) {
        put32(s1, 12 * i, 0);
        put32(s1, 12 * i + 4, hashes[i - 1]);
        put32(s1, 12 * i + 8, 1);
    }
    padTo(s1, 8);
    const uint32_t bOff = static_cast<uint32_t>(s1.size());
    s1.insert(s1.end(), 4, 0);
    padTo(s1, 8);
    const uint32_t dOff = static_cast<uint32_t>(s1.size());
    for (uint32_t i = 0; i < n; ++i)
        app32(s1, dOff + 4 * i - 12 * (n - i));
    padTo(s1, 8);
    const uint32_t hOff = static_cast<uint32_t>(s1.size());
    s1.insert(s1.end(), 40, 0);
    const uint32_t nOff = static_cast<uint32_t>(s1.size());
    app(s1, name);
    shw[0] = nOff;
    shw[3] = n;
    shw[4] = dOff;
    shw[6] = n + 1;
    shw[7] = 0;
    shw[9] = bOff;
    putWords(s1, hOff, shw);
    std::map<int64_t, Rel> rel;
    for (const Rel& r : rel1)
        rel[static_cast<int64_t>(r.off) - sh] = r;
    if (rel.size() != 4 || !rel.count(0) || !rel.count(16) || !rel.count(28) || !rel.count(36) || shw[8] != 1)
        fail("texseg donor layout");
    Content out;
    out.secs[1] = s1;
    for (const auto kv :
         {std::make_pair(0, nOff), std::make_pair(16, dOff), std::make_pair(28, 0u), std::make_pair(36, bOff)})
        out.rel[1].push_back({hOff + kv.first, rel[kv.first].si, rel[kv.first].rt, kv.second});
    for (const Global& g : c.globals)
        out.globals.push_back(startsWith(g.name, "SH_") ? Global{g.name, hOff, 40, g.sec}
                                                        : Global{g.name, dOff, 4 * n, g.sec});
    return build(donor, out);
}

// ------------------------------------------------------------------------- skirt cloth

constexpr uint32_t kClothobjType = 124, kAliasType = 98;
const char* const kSkirtCloth = "PLAYER_A_SKIRT";
const char* const kSkirtClsPath = "cloth/girl_A_skirt.cls";
const char* const kSkirtLegTag = "aom:leg-colliders ";

uint32_t surfaceTex(const Nmo& nmo, uint32_t s) {
    return nmo.rd32(nmo.table(0x50).first + 0x120 * s + 0x2C);
}

std::vector<std::pair<double, double>> nmoUvs(const Nmo& nmo, int gi) {
    const auto g = nmo.geos().at(gi);
    const Bytes& rd = nmo.rodata;
    const size_t start = g.strip, end = start + g.size;
    size_t pos = start + 12;
    int cycle = 0;
    std::vector<std::pair<double, double>> out;
    for (std::int32_t k = static_cast<std::int32_t>(start); k < static_cast<std::int32_t>(std::min(pos, end)) - 3;
         k += 4)
        if (rd[k + 3] == 0x01 && rd[k + 2] == 0)
            cycle = rd[k];
    while (end >= 3 && pos < end - 3) {
        const uint8_t a = rd[pos], b = rd[pos + 1], c = rd[pos + 2], d = rd[pos + 3];
        pos += 4;
        if (d == 0 && a == 0 && b == 0 && c == 0)
            break;
        if (d <= 0x05 && c == 0 && d != 0) {
            if (d == 0x01)
                cycle = a;
            continue;
        }
        if (d == 0x17 && c == 0)
            continue;
        if (d == 0x6d && a == (cycle == 3 ? 2 : 3))
            pos += 8 * c;
        else if (d == 0x65) {
            for (int i = 0; i < c; ++i)
                out.push_back({i16(rd, pos + 4 * i) / 4096.0, i16(rd, pos + 4 * i + 2) / 4096.0});
            pos += 4 * c;
        } else if (d == 0x68)
            pos += 12 * c;
        else if (d == 0x6c)
            pos += c == 1 ? 16 : 16 * c;
        else if (d == 0x6d)
            pos += 8 * c;
        else if (d == 0x6e)
            pos += 4 * c;
    }
    return out;
}

// nmo_second_positions: the second position (0x68 addr 6, a morph's key B) of every vertex of geometry gi.
std::vector<Vec3> nmoSecondPositions(const Nmo& nmo, int gi) {
    const auto g = nmo.geos().at(gi);
    const Bytes& rd = nmo.rodata;
    const size_t start = g.strip, end = start + g.size;
    need(rd, start, g.size);
    size_t pos = start + 12;
    std::vector<Vec3> out;
    while (end >= 3 && pos < end - 3) {
        const uint8_t a = rd[pos], b = rd[pos + 1], c = rd[pos + 2], d = rd[pos + 3];
        pos += 4;
        if (d == 0 && a == 0 && b == 0 && c == 0)
            break;
        if (d <= 0x05 && c == 0 && d != 0)
            continue;
        if (d == 0x17 && c == 0)
            continue;
        if (d == 0x68) {
            if (a == 6)
                for (int i = 0; i < c; ++i)
                    out.push_back({f32(rd, pos + 12 * i), f32(rd, pos + 12 * i + 4), f32(rd, pos + 12 * i + 8)});
            pos += 12 * c;
        } else if (d == 0x65 || d == 0x6e)
            pos += 4 * c;
        else if (d == 0x6c)
            pos += c == 1 ? 16 : 16 * c;
        else if (d == 0x6d)
            pos += 8 * c;
    }
    return out;
}

// nmo_colour_offsets: the prelit RGBA records (0x6e) of geometry gi, in strip order.
std::vector<size_t> nmoColourOffsets(const Nmo& nmo, int gi) {
    const auto g = nmo.geos().at(gi);
    const Bytes& rd = nmo.rodata;
    const size_t start = g.strip, end = start + g.size;
    need(rd, start, g.size);
    size_t pos = start + 12;
    int cycle = 0;
    std::vector<size_t> out;
    for (std::int32_t k = static_cast<std::int32_t>(start); k < static_cast<std::int32_t>(std::min(pos, end)) - 3;
         k += 4)
        if (rd[k + 3] == 0x01 && rd[k + 2] == 0)
            cycle = rd[k];
    while (end >= 3 && pos < end - 3) {
        const uint8_t a = rd[pos], c = rd[pos + 2], d = rd[pos + 3];
        const uint8_t b = rd[pos + 1];
        pos += 4;
        if (d == 0 && a == 0 && b == 0 && c == 0)
            break;
        if (d <= 0x05 && c == 0 && d != 0) {
            if (d == 0x01)
                cycle = a;
            continue;
        }
        if (d == 0x17 && c == 0)
            continue;
        if (d == 0x6d && a == (cycle == 3 ? 2 : 3))
            pos += 8 * c;
        else if (d == 0x65)
            pos += 4 * c;
        else if (d == 0x68)
            pos += 12 * c;
        else if (d == 0x6c)
            pos += c == 1 ? 16 : 16 * c;
        else if (d == 0x6d)
            pos += 8 * c;
        else if (d == 0x6e) {
            for (int i = 0; i < c; ++i)
                out.push_back(pos + 4 * i);
            pos += 4 * c;
        }
    }
    return out;
}

std::string surfaceName(const Nmo& nmo, uint32_t s) {
    return cstrAt(nmo.rodata, nmo.rd32(nmo.table(0x50).first + 0x120 * s + 0xC));
}

// match_hair_colours: each drawn mono_hair* surface's RGB scaled so its mean is the same-named
// surface's over `refs` (mono_hair_f takes mono_hair's), in integers, round half up; alpha kept.
void matchHairColours(Nmo& nmo, const std::vector<const Nmo*>& refs) {
    std::map<std::string, std::pair<uint64_t, uint64_t>> ref;
    for (const Nmo* r : refs) {
        const auto gs = r->geos();
        for (size_t gi = 0; gi < gs.size(); ++gi) {
            auto& acc = ref[surfaceName(*r, gs[gi].surf)];
            for (size_t o : nmoColourOffsets(*r, static_cast<int>(gi))) {
                acc.first += static_cast<uint64_t>(r->rodata[o]) + r->rodata[o + 1] + r->rodata[o + 2];
                acc.second += 3;
            }
        }
    }
    const auto names = nmo.texNames();
    const auto gs = nmo.geos();
    for (size_t gi = 0; gi < gs.size(); ++gi) {
        if (!startsWith(names.at(surfaceTex(nmo, gs[gi].surf)), "mono_hair"))
            continue;
        const std::string nm = surfaceName(nmo, gs[gi].surf);
        const auto it = ref.find(nm == "mono_hair_f" ? std::string("mono_hair") : nm);
        const std::vector<size_t> offs = nmoColourOffsets(nmo, static_cast<int>(gi));
        if (it == ref.end() || !it->second.second || offs.empty())
            fail("hair surface " + nm + ": no colours to match");
        uint64_t have = 0;
        for (size_t o : offs)
            have += static_cast<uint64_t>(nmo.rodata[o]) + nmo.rodata[o + 1] + nmo.rodata[o + 2];
        const uint64_t num = it->second.first * 3 * offs.size(), den = it->second.second * have;
        if (!den)
            fail("hair surface " + nm + ": black");
        for (size_t o : offs)
            for (int i = 0; i < 3; ++i)
                nmo.rodata[o + i] =
                    static_cast<uint8_t>(std::min<uint64_t>(255, (2 * nmo.rodata[o + i] * num + den) / (2 * den)));
    }
}

// drop_glow_layer: the geometries on surfaces with bit 24 of +0x18 (display layer 8, the ending's glow
// shell) cut: trailing table rows zeroed with their relocations removed, their one strip block removed
// from .rodata, pointers past it moved down, geometry count and the bounds block's strip count reduced.
std::pair<int, size_t> dropGlowLayer(Nmo& nmo) {
    constexpr uint32_t kGlowLayerBit = 1u << 24;
    const uint32_t soff = nmo.table(0x50).first;
    const auto gt = nmo.table(0x60);
    const uint32_t goff = gt.first, gn = gt.second;
    const auto gs = nmo.geos();
    std::vector<uint32_t> glow;
    for (uint32_t i = 0; i < gs.size(); ++i)
        if (nmo.rd32(soff + 0x120 * gs[i].surf + 0x18) & kGlowLayerBit)
            glow.push_back(i);
    if (glow.empty())
        return {0, 0};
    const uint32_t first = glow[0];
    for (size_t k = 0; k < glow.size(); ++k)
        if (glow[k] != first + k)
            fail("glow geometries are not the table's last entries");
    if (first + glow.size() != gn)
        fail("glow geometries are not the table's last entries");
    size_t a = SIZE_MAX, b = 0, total = 0;
    uint32_t glowStrips = 0;
    for (uint32_t i : glow) {
        a = std::min<size_t>(a, gs[i].strip);
        b = std::max<size_t>(b, static_cast<size_t>(gs[i].strip) + gs[i].size);
        total += gs[i].size;
        glowStrips += nmo.rd32(goff + 32 * i + 24);
    }
    for (uint32_t i = 0; i < first; ++i)
        if (gs[i].size && static_cast<size_t>(gs[i].strip) + gs[i].size > a)
            fail("glow strips are not one block after the base strips");
    if (total != b - a || (b - a) % 16)
        fail("glow strips are not one aligned block");
    const size_t rows0 = goff + 32 * first, rows1 = goff + 32 * gn;
    std::vector<NmoRel> rel;
    for (const NmoRel& r : nmo.rel) {
        if (a <= r.off && r.off < b)
            fail("a relocation inside the glow strips");
    }
    for (const NmoRel& r : nmo.rel) {
        if (rows0 <= r.off && r.off < rows1)
            continue;
        if (r.si < nmo.nloc && a <= r.add && r.add < b)
            fail("a pointer into the glow strips");
        rel.push_back(r);
    }
    need(nmo.rodata, rows0, rows1 - rows0);
    std::fill(nmo.rodata.begin() + rows0, nmo.rodata.begin() + rows1, 0);
    const size_t d = b - a;
    nmo.rodata.erase(nmo.rodata.begin() + a, nmo.rodata.begin() + b);
    for (NmoRel& r : rel) {
        if (r.off >= b)
            r.off -= static_cast<uint32_t>(d);
        if (r.si < nmo.nloc && r.add >= b) {
            r.add -= static_cast<uint32_t>(d);
            put32(nmo.rodata, r.off, r.add);
        }
    }
    nmo.rel = rel;
    if (nmo.hdr < b)
        fail("NMO header before the glow strips");
    nmo.hdr -= static_cast<uint32_t>(d);
    put32(nmo.rodata, nmo.hdr + 0x64, first);
    const uint32_t bb = nmo.table(0x30).first;
    put32(nmo.rodata, bb + 40, nmo.rd32(bb + 40) - glowStrips);
    return {static_cast<int>(glow.size()), d};
}

// ------------------------------------------------------------------------- hair reshape (side strands, ear card)

// mono_hair_hane's alpha down a strand: solid to v 0.66, the strand tips from there to v 0.94.
constexpr double kHaneSolidEnd = 0.66, kHaneTipEnd = 0.94;
constexpr double kLockClear = 0.0058, kLockTipWidth = 0.4, kLockSplit = 0.5;
constexpr double kLockFeather = (kHaneTipEnd - kHaneSolidEnd) / 2.0;
constexpr int kLockRootRows = 2, kLockSubRows = 3;
const char* const kLockSkin[] = {"mono_face", "mono_neck", "mono_wear"};

// mesh_tris: the strips' triangles (vertex indices), degenerate ones dropped (nmo_loader.h).
std::vector<std::array<size_t, 3>> meshTris(const std::vector<const Vert*>& v) {
    std::vector<std::array<size_t, 3>> tris;
    size_t i = 0;
    while (i < v.size()) {
        size_t j = i;
        while (j < v.size() && v[j]->sub == v[i]->sub)
            ++j;
        for (size_t k = i; k + 2 < j; ++k) {
            const Vec3 &a = v[k]->pos, &b = v[k + 1]->pos, &c = v[k + 2]->pos;
            if (a == c || a == b || b == c)
                continue;
            tris.push_back((k - i) % 2 == 0 ? std::array<size_t, 3>{k, k + 1, k + 2}
                                            : std::array<size_t, 3>{k + 2, k + 1, k});
        }
        i = j;
    }
    return tris;
}

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// strip_blocks: geometry gi's 12-byte header and its subs, each from its GIF-tag record to its 0x17.
std::pair<Bytes, std::vector<Bytes>> stripBlocks(const Nmo& nmo, int gi) {
    const auto g = nmo.geos().at(gi);
    const Bytes& rd = nmo.rodata;
    const size_t start = g.strip, end = start + g.size;
    need(rd, start, g.size);
    size_t pos = start + 12, b0 = pos;
    std::vector<Bytes> blocks;
    while (end >= 3 && pos < end - 3) {
        const uint8_t a = rd[pos], b = rd[pos + 1], c = rd[pos + 2], d = rd[pos + 3];
        pos += 4;
        if (d == 0 && a == 0 && b == 0 && c == 0)
            break;
        if (d <= 0x05 && c == 0 && d != 0)
            continue;
        if (d == 0x17 && c == 0) {
            blocks.push_back(slice(rd, b0, pos));
            b0 = pos;
        } else if (d == 0x65 || d == 0x6e)
            pos += 4 * c;
        else if (d == 0x68)
            pos += 12 * c;
        else if (d == 0x6c)
            pos += 16 * c;
        else if (d == 0x6d)
            pos += 8 * c;
        else
            fail("strip: VIF code " + hex8(d));
    }
    return {slice(rd, start, start + 12), blocks};
}

struct LockVert {
    Vec3 pos, nrm, posb{};
    int16_t s = 0, t = 0;
    uint8_t rgba[4] = {0, 0, 0, 0};
    Infl infl;
};

// encode_sub: a strip sub laid out as `tmpl` (a sub block) with `verts`.
Bytes encodeSub(const Bytes& tmpl, const std::vector<LockVert>& verts) {
    Bytes out;
    const uint8_t n = static_cast<uint8_t>(verts.size());
    size_t pos = 0;
    while (pos < tmpl.size()) {
        need(tmpl, pos, 4);
        const uint8_t a = tmpl[pos], b = tmpl[pos + 1], c = tmpl[pos + 2], d = tmpl[pos + 3];
        pos += 4;
        if ((d <= 0x05 && c == 0) || d == 0x17) {
            out.insert(out.end(), {a, b, c, d});
            continue;
        }
        if (d == 0x6c && c == 1) {
            Bytes tag = slice(tmpl, pos, pos + 16);
            put32(tag, 0, (u32(tag, 0) & ~0x7FFFu) | n);
            out.insert(out.end(), {a, b, c, d});
            app(out, tag);
            pos += 16;
            continue;
        }
        out.insert(out.end(), {a, b, n, d});
        if (d == 0x68 && (a == 1 || a == 6)) {
            for (const LockVert& v : verts)
                for (double x : a == 1 ? v.pos : v.posb)
                    appf(out, x);
            pos += 12 * c;
        } else if (d == 0x6d && a == 2) {
            for (const LockVert& v : verts) {
                const int16_t q[4] = {qnormal(v.nrm[0]), qnormal(v.nrm[1]), qnormal(v.nrm[2]), 0};
                const size_t o = out.size();
                out.resize(o + 8);
                std::memcpy(out.data() + o, q, 8);
            }
            pos += 8 * c;
        } else if (d == 0x65) {
            for (const LockVert& v : verts) {
                const int16_t q[2] = {v.s, v.t};
                const size_t o = out.size();
                out.resize(o + 4);
                std::memcpy(out.data() + o, q, 4);
            }
            pos += 4 * c;
        } else if (d == 0x6e) {
            for (const LockVert& v : verts)
                out.insert(out.end(), v.rgba, v.rgba + 4);
            pos += 4 * c;
        } else if (d == 0x6c) {
            for (const LockVert& v : verts) {
                const size_t o = out.size();
                out.resize(o + 16);
                encodeSkin(out, o, v.infl);
            }
            pos += 16 * c;
        } else
            fail("strip sub: VIF code " + hex8(d));
    }
    return out;
}

// rebuild_strip: geometry gi drawn from a new strip (header, blocks, a zero word, zeros to 16 bytes)
// appended to .rodata; the entry takes its size, pointer (and addend), triangle and sub counts. The GIF
// tags' last word alternates by sub as in the source; the old strip stays, unreferenced.
void rebuildStrip(Nmo& nmo, int gi, const Bytes& header, const std::vector<Bytes>& blocks,
                  const std::vector<size_t>& counts) {
    const auto old = stripBlocks(nmo, gi).second;
    std::vector<uint32_t> w3;
    for (size_t k = 0; k < std::min<size_t>(2, old.size()); ++k)
        w3.push_back(u32(old[k], 16));
    Bytes data = header;
    for (size_t j = 0; j < blocks.size(); ++j) {
        Bytes blk = blocks[j];
        put32(blk, 16, w3[j % w3.size()]);
        app(data, blk);
    }
    data.resize((data.size() + 4 + 15) / 16 * 16, 0);
    padTo(nmo.rodata, 16);
    const uint32_t at = static_cast<uint32_t>(nmo.rodata.size());
    app(nmo.rodata, data);
    const uint32_t e = nmo.table(0x60).first + 32 * gi;
    size_t tris = 0;
    for (size_t c : counts)
        tris += c - 2;
    put32(nmo.rodata, e, static_cast<uint32_t>(data.size()));
    put32(nmo.rodata, e + 16, at);
    put32(nmo.rodata, e + 20, static_cast<uint32_t>(tris));
    put32(nmo.rodata, e + 24, static_cast<uint32_t>(counts.size()));
    NmoRel* rel = nullptr;
    int nrel = 0;
    for (NmoRel& r : nmo.rel)
        if (r.off == e + 16) {
            rel = &r;
            ++nrel;
        }
    if (nrel != 1 || rel->si >= nmo.nloc)
        fail("geometry strip pointer without its section relocation");
    rel->add = at;
}

using Tri = std::array<Vec3, 3>;

// skin_triangles: the kLockSkin geometries' triangles of `nmo` in model space; with `frame`, a source head
// mesh carried there as KaoWarp does (Rk, tk, turn, scale).
void skinTriangles(const Nmo& nmo, const Mat3* Rk, const Vec3* tk, const Mat3* turn, double scale,
                   std::vector<Tri>& tris) {
    const std::vector<Vert> vs = nmoVertices(nmo);
    const auto gs = nmo.geos();
    for (size_t gi = 0; gi < gs.size(); ++gi) {
        const std::string nm = surfaceName(nmo, gs[gi].surf);
        if (std::none_of(std::begin(kLockSkin), std::end(kLockSkin), [&](const char* s) { return nm == s; }))
            continue;
        std::vector<const Vert*> gv;
        for (const Vert& v : vs)
            if (v.geo == static_cast<int>(gi))
                gv.push_back(&v);
        std::vector<Vec3> P;
        for (const Vert* v : gv)
            P.push_back(Rk ? add(gemvF(*Rk, gemvF(*turn, mul(scale, v->pos))), *tk) : v->pos);
        for (const auto& t : meshTris(gv))
            tris.push_back({P[t[0]], P[t[1]], P[t[2]]});
    }
}

// ray_reach: the farthest hit of o + t d (t > 0) on `tris` (Moller-Trumbore), 0 for none.
double rayReach(const std::vector<Tri>& tris, const Vec3& o, const Vec3& d) {
    double best = 0.0;
    for (const Tri& tr : tris) {
        const Vec3 &a = tr[0], &b = tr[1], &c = tr[2];
        const Vec3 e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const Vec3 p = cross(d, e2);
        const double det = dot(e1, p);
        if (-1e-12 < det && det < 1e-12)
            continue;
        const double inv = 1.0 / det;
        const Vec3 s{o[0] - a[0], o[1] - a[1], o[2] - a[2]};
        const double u = dot(s, p) * inv;
        if (u < 0.0 || u > 1.0)
            continue;
        const Vec3 q = cross(s, e1);
        const double v = dot(d, q) * inv;
        if (v < 0.0 || u + v > 1.0)
            continue;
        const double t = dot(e2, q) * inv;
        if (t > best)
            best = t;
    }
    return best;
}

// HeadAxis: cylinder coordinates about KUBI -> KAO (h along it, radius, azimuth: 0 forward, + towards +x).
struct HeadAxis {
    Vec3 o, ax, ex, ez;
    explicit HeadAxis(const Skel& sk) {
        o = sk.pos[sk.at("KUBI")];
        const Vec3 a = sub(sk.pos[sk.at("KAO")], o);
        const double la = std::sqrt(dot(a, a));
        ax = {a[0] / la, a[1] / la, a[2] / la};
        const Vec3 x = sub(Vec3{1.0, 0.0, 0.0}, mul(ax[0], ax));
        const double lx = std::sqrt(dot(x, x));
        ex = {x[0] / lx, x[1] / lx, x[2] / lx};
        ez = cross(ex, ax);
    }
    void cyl(const Vec3& p, double& hOut, double& rhoOut, double& phiOut) const {
        const Vec3 q = sub(p, o);
        hOut = dot(q, ax);
        const Vec3 r = sub(q, mul(hOut, ax));
        rhoOut = std::sqrt(dot(r, r));
        phiOut = std::atan2(dot(r, ex), dot(r, ez));
    }
    double h(const Vec3& p) const {
        double a, b, c;
        cyl(p, a, b, c);
        return a;
    }
    double radius(const Vec3& p) const {
        double a, b, c;
        cyl(p, a, b, c);
        return b;
    }
    double phi(const Vec3& p) const {
        double a, b, c;
        cyl(p, a, b, c);
        return c;
    }
    Vec3 out(double f) const { return add(mul(std::sin(f), ex), mul(std::cos(f), ez)); }
    Vec3 point(double hh, double rho, double f) const { return add(add(o, mul(hh, ax)), mul(rho, out(f))); }
};

// reshape_side_locks: the front locks' side strands rebuilt as three-column ribbons (the tool's docstring).
// Returns the subs added.
int reshapeSideLocks(Nmo& hair, const Skel& sk, const std::vector<Tri>& tris) {
    const HeadAxis axis(sk);
    const std::vector<Vert> vs = nmoVertices(hair);
    std::map<std::pair<double, double>, double> reach;
    auto skin = [&](double h, double phi) {
        const auto key = std::make_pair(h, phi);
        const auto it = reach.find(key);
        if (it != reach.end())
            return it->second;
        return reach[key] = rayReach(tris, axis.point(h, 0.0, phi), axis.out(phi));
    };
    struct Rec {
        const Vert* v;
        int16_t s, t;
        uint8_t rgba[4];
    };
    struct SubRecs {
        int sub;
        std::vector<Rec> recs;
    };
    struct GeoRecs {
        int gi;
        std::vector<SubRecs> subs;
        std::vector<std::string> strands;
    };
    auto strandOf = [&](const Vert& v) -> std::string {
        int b = v.infl[0].first;
        double w = v.infl[0].second;
        for (const auto& bw : v.infl)
            if (bw.second > w) {
                b = bw.first;
                w = bw.second;
            }
        const std::string& nm = sk.names[b];
        const size_t at = nm.find("_side_");
        return at == std::string::npos ? std::string() : nm.substr(at);
    };
    std::vector<GeoRecs> geo;
    const auto gs = hair.geos();
    for (size_t gi = 0; gi < gs.size(); ++gi) {
        std::vector<const Vert*> gv;
        for (const Vert& v : vs)
            if (v.geo == static_cast<int>(gi))
                gv.push_back(&v);
        if (gv.empty())
            continue;
        const auto uv = nmoUvs(hair, static_cast<int>(gi));
        const auto co = nmoColourOffsets(hair, static_cast<int>(gi));
        if (uv.size() != gv.size() || co.size() != gv.size())
            fail("hair: ST or colour records differ from the vertices in count");
        GeoRecs g;
        g.gi = static_cast<int>(gi);
        for (size_t i = 0; i < gv.size(); ++i) {
            if (g.subs.empty() || g.subs.back().sub != gv[i]->sub)
                g.subs.push_back({gv[i]->sub, {}});
            Rec r{gv[i],
                  static_cast<int16_t>(roundHalfEven(uv[i].first * 4096)),
                  static_cast<int16_t>(roundHalfEven(uv[i].second * 4096)),
                  {hair.rodata[co[i]], hair.rodata[co[i] + 1], hair.rodata[co[i] + 2], hair.rodata[co[i] + 3]}};
            g.subs.back().recs.push_back(r);
        }
        for (const SubRecs& sr : g.subs) {
            std::vector<std::string> names;
            for (const Rec& r : sr.recs)
                names.push_back(strandOf(*r.v));
            std::string best;
            for (const std::string& nm : names)
                if (!nm.empty() &&
                    2 * std::count(names.begin(), names.end(), nm) > static_cast<std::int32_t>(names.size()))
                    best = nm;
            g.strands.push_back(best);
        }
        geo.push_back(std::move(g));
    }
    std::set<std::string> sideSet;
    for (const GeoRecs& g : geo)
        for (const std::string& s : g.strands)
            if (!s.empty())
                sideSet.insert(s);
    if (sideSet.size() != 2)
        fail("hair: side strands are not two");
    using Key = std::pair<int16_t, int16_t>;
    std::map<int, std::map<std::string, std::vector<std::vector<LockVert>>>> newSubs;
    for (const std::string& strand : sideSet) {
        // per geometry: the strand's vertex records by (s, t), first seen first
        std::map<int, std::pair<std::vector<Key>, std::map<Key, const Rec*>>> keyed;
        for (const GeoRecs& g : geo) {
            std::vector<Key> order;
            std::map<Key, const Rec*> recs;
            for (size_t j = 0; j < g.subs.size(); ++j)
                if (g.strands[j] == strand)
                    for (const Rec& r : g.subs[j].recs) {
                        const Key k{r.s, r.t};
                        if (!recs.count(k)) {
                            recs[k] = &r;
                            order.push_back(k);
                        }
                    }
            if (!recs.empty())
                keyed[g.gi] = {order, recs};
        }
        if (keyed.size() != 2)
            fail("hair " + strand + ": not in a face and a back face");
        const int g0 = keyed.begin()->first, g1 = std::next(keyed.begin())->first;
        {
            std::set<Key> k0(keyed[g0].first.begin(), keyed[g0].first.end());
            std::set<Key> k1(keyed[g1].first.begin(), keyed[g1].first.end());
            if (k0 != k1)
                fail("hair " + strand + ": the two faces differ in UV");
        }
        auto meanRadius = [&](int gi) {
            double s = 0;
            for (const Key& k : keyed[gi].first)
                s += axis.radius(keyed[gi].second[k]->v->pos);
            return s / static_cast<double>(keyed[gi].first.size());
        };
        const bool firstOuter = meanRadius(g0) >= meanRadius(g1);
        const int outer = firstOuter ? g0 : g1, inner = firstOuter ? g1 : g0;
        auto& R = keyed[outer].second;
        const auto& order = keyed[outer].first;
        int smin = order[0].first, smax = order[0].first, tlast = order[0].second;
        for (const Key& k : order) {
            smin = std::min<int>(smin, k.first);
            smax = std::max<int>(smax, k.first);
            tlast = std::max<int>(tlast, k.second);
        }
        const double midU = (smin + smax) / 2.0;
        std::vector<Key> A, B;
        for (const Key& k : order)
            (k.first < midU ? A : B).push_back(k);
        auto byTS = [](const Key& a, const Key& b) {
            return std::make_pair(a.second, a.first) < std::make_pair(b.second, b.first);
        };
        std::sort(A.begin(), A.end(), byTS);
        std::sort(B.begin(), B.end(), byTS);
        if (A.size() != B.size() || A.size() <= static_cast<size_t>(kLockRootRows))
            fail("hair " + strand + ": the columns differ in rows");
        const size_t K = A.size();
        auto P = [&](const Key& k) { return R[k]->v->pos; };
        std::vector<Vec3> centres;
        std::vector<double> hc;
        for (size_t k = 0; k < K; ++k) {
            const Vec3 a = P(A[k]), b = P(B[k]);
            centres.push_back({(a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0, (a[2] + b[2]) / 2.0});
            hc.push_back(axis.h(centres.back()));
        }
        const size_t r0 = kLockRootRows - 1;
        const double pa0 = axis.phi(P(A[r0])), pb0 = axis.phi(P(B[r0]));
        const double sgn = axis.phi(centres[r0]) >= 0.0 ? 1.0 : -1.0;
        const double sig = pb0 >= pa0 ? 1.0 : -1.0;
        const double phiRoot = sgn * std::min(sgn * pa0, sgn * pb0);
        const double vLast = tlast / 4096.0;
        const int tRoot = (A[r0].second + B[r0].second) / 2;
        auto needR = [&](double h, double phi, size_t k) {
            double r = skin(h, phi);
            for (size_t j = 0; j < k; ++j)
                r = std::max(r, skin(hc[j], phi));
            return r > 0.0 ? r + kLockClear : 0.0;
        };
        std::vector<std::array<std::pair<Vec3, double>, 3>> rows;
        for (size_t k = 0; k < K; ++k) {
            const Vec3 a = P(A[k]), b = P(B[k]);
            if (k < static_cast<size_t>(kLockRootRows)) {
                rows.push_back({std::make_pair(a, axis.phi(a)), std::make_pair(centres[k], axis.phi(centres[k])),
                                std::make_pair(b, axis.phi(b))});
                continue;
            }
            double hcc, rc, pc;
            axis.cyl(centres[k], hcc, rc, pc);
            pc = sgn * std::max(sgn * pc, sgn * phiRoot);
            const double vc = (A[k].second + B[k].second) / 2.0 / 4096.0;
            const double t = std::min(1.0, std::max(0.0, (vc - kHaneSolidEnd) / (vLast - kHaneSolidEnd)));
            Vec3 ab = sub(b, a);
            ab = sub(ab, mul(dot(ab, axis.ax), axis.ax));
            const double half = std::sqrt(dot(ab, ab)) / 2.0 * (1.0 - (1.0 - kLockTipWidth) * t);
            const double base = std::max(rc, needR(hc[k], pc, k));
            const double al = half / base;
            const double ha = axis.h(a), hb = axis.h(b);
            const std::pair<double, double> hp[3] = {{ha, pc - sig * al}, {(ha + hb) / 2.0, pc}, {hb, pc + sig * al}};
            std::array<std::pair<Vec3, double>, 3> row;
            for (int c = 0; c < 3; ++c)
                row[c] = {axis.point(hp[c].first, std::max(base, needR(hp[c].first, hp[c].second, k)), hp[c].second),
                          hp[c].second};
            rows.push_back(row);
        }
        {
            const Vec3 m1 = rows[K - 1][1].first, m0 = rows[K - 2][1].first;
            rows[K - 1][1].first = add(m0, mul(kLockSplit, sub(m1, m0)));
        }
        double sn = 0.0;
        for (const Key& k : order)
            sn += dot(R[k]->v->nrm, axis.out(axis.phi(R[k]->v->pos)));
        sn = sn >= 0.0 ? 1.0 : -1.0;
        auto gap = [&](const Key& k) {
            const Vec3 d = sub(keyed[outer].second[k]->v->pos, keyed[inner].second[k]->v->pos);
            return std::sqrt(dot(d, d));
        };
        auto columnRec = [&](int gi, size_t k, int c) {
            auto& Rg = keyed[gi].second;
            const Key ka = A[k], kb = B[k];
            LockVert lv;
            Vec3 p = rows[k][c].first;
            const double phi = rows[k][c].second;
            Vec3 n = mul(sn, axis.out(phi));
            double gp;
            if (c == 1) {
                const Rec &ra = *Rg[ka], &rb = *Rg[kb];
                lv.s = static_cast<int16_t>((ka.first + kb.first) / 2);
                lv.t = static_cast<int16_t>((ka.second + kb.second) / 2);
                for (int i = 0; i < 4; ++i)
                    lv.rgba[i] = static_cast<uint8_t>((ra.rgba[i] + rb.rgba[i] + 1) / 2);
                Infl both, half;
                BoneMap ident;
                for (const auto& bw : ra.v->infl)
                    both.push_back(bw);
                for (const auto& bw : rb.v->infl)
                    both.push_back(bw);
                for (const auto& bw : both) {
                    ident[bw.first] = {{bw.first, 1.0}};
                    half.push_back({bw.first, 0.5 * bw.second});
                }
                lv.infl = remapInfluences(half, ident);
                gp = (gap(ka) + gap(kb)) / 2.0;
            } else {
                const Key key = c == 0 ? ka : kb;
                const Rec& r = *Rg[key];
                lv.s = key.first;
                lv.t = key.second;
                std::copy(r.rgba, r.rgba + 4, lv.rgba);
                lv.infl = r.v->infl;
                gp = gap(key);
                if (k >= static_cast<size_t>(kLockRootRows)) {
                    const double f = static_cast<double>(key.second - tRoot) / static_cast<double>(tlast - tRoot);
                    lv.t = static_cast<int16_t>(
                        std::min<std::int32_t>(tlast, key.second + roundHalfEven(kLockFeather * f * 4096)));
                }
            }
            if (gi == inner) {
                p = sub(p, mul(gp, axis.out(phi)));
                n = mul(-1.0, n);
            }
            lv.pos = p;
            lv.nrm = n;
            return lv;
        };
        for (int gi : {outer, inner}) {
            const GeoRecs* g = nullptr;
            for (const GeoRecs& x : geo)
                if (x.gi == gi)
                    g = &x;
            double face = 0.0;
            for (size_t j = 0; j < g->subs.size(); ++j) {
                if (g->strands[j] != strand)
                    continue;
                std::vector<const Vert*> sv;
                for (const Rec& r : g->subs[j].recs)
                    sv.push_back(r.v);
                for (const auto& t : meshTris(sv)) {
                    const Vec3 &pa = sv[t[0]]->pos, &pb = sv[t[1]]->pos, &pc = sv[t[2]]->pos;
                    const Vec3 n = cross(sub(pb, pa), sub(pc, pa));
                    const Vec3 ctr{(pa[0] + pb[0] + pc[0]) / 3.0, (pa[1] + pb[1] + pc[1]) / 3.0,
                                   (pa[2] + pb[2] + pc[2]) / 3.0};
                    face += dot(n, axis.out(axis.phi(ctr))) >= 0.0 ? 1.0 : -1.0;
                }
            }
            std::vector<std::vector<LockVert>> outSubs;
            for (const auto& lr : {std::make_pair(0, 1), std::make_pair(1, 2)}) {
                std::vector<std::array<LockVert, 2>> col;
                for (size_t k = 0; k < K; ++k)
                    col.push_back({columnRec(gi, k, lr.first), columnRec(gi, k, lr.second)});
                const Vec3 p0 = col[0][0].pos, p1 = col[0][1].pos, p2 = col[1][0].pos;
                const Vec3 n = cross(sub(p1, p0), sub(p2, p0));
                const Vec3 ctr{(p0[0] + p1[0] + p2[0]) / 3.0, (p0[1] + p1[1] + p2[1]) / 3.0,
                               (p0[2] + p1[2] + p2[2]) / 3.0};
                if ((dot(n, axis.out(axis.phi(ctr))) >= 0.0) != (face >= 0.0))
                    for (auto& row : col)
                        std::swap(row[0], row[1]);
                size_t k = 0;
                while (k < K - 1) {
                    const size_t e = std::min(K, k + kLockSubRows);
                    std::vector<LockVert> sv;
                    for (size_t r = k; r < e; ++r) {
                        sv.push_back(col[r][0]);
                        sv.push_back(col[r][1]);
                    }
                    outSubs.push_back(sv);
                    k = e - 1;
                }
            }
            newSubs[gi][strand] = outSubs;
        }
    }
    int added = 0;
    for (const GeoRecs& g : geo) {
        const auto hb = stripBlocks(hair, g.gi);
        if (hb.second.size() != g.subs.size())
            fail("hair: strip blocks differ from the subs in count");
        std::vector<Bytes> nb;
        std::vector<size_t> counts;
        std::set<std::string> done;
        for (size_t j = 0; j < hb.second.size(); ++j) {
            const std::string& s = g.strands[j];
            const auto it = newSubs[g.gi].find(s);
            if (s.empty() || it == newSubs[g.gi].end()) {
                nb.push_back(hb.second[j]);
                counts.push_back(g.subs[j].recs.size());
                continue;
            }
            if (!done.insert(s).second)
                continue;
            for (const auto& vl : it->second) {
                nb.push_back(encodeSub(hb.second[j], vl));
                counts.push_back(vl.size());
            }
        }
        added += static_cast<int>(nb.size()) - static_cast<int>(hb.second.size());
        rebuildStrip(hair, g.gi, hb.first, nb, counts);
    }
    const uint32_t bb = hair.table(0x30).first;
    put32(hair.rodata, bb + 40, hair.rd32(bb + 40) + added);
    return added;
}

// fade_ear_card: mono_hair_y_back's pieces behind the ears (the subs holding the geometry's largest v)
// have each v stretched from the piece's top v to kHaneTipEnd, so their edge ends in the strand tips.
void fadeEarCard(Nmo& head) {
    const std::vector<Vert> vs = nmoVertices(head);
    const auto gs = head.geos();
    int gi = -1, n = 0;
    for (size_t i = 0; i < gs.size(); ++i)
        if (gs[i].size && surfaceName(head, gs[i].surf) == "mono_hair_y_back") {
            gi = static_cast<int>(i);
            ++n;
        }
    if (n != 1)
        fail("head: not one mono_hair_y_back geometry");
    std::vector<const Vert*> gv;
    for (const Vert& v : vs)
        if (v.geo == gi)
            gv.push_back(&v);
    const Bytes& rd = head.rodata;
    const size_t start = gs[gi].strip, end = start + gs[gi].size;
    std::vector<size_t> offs;
    size_t pos = start + 12;
    while (end >= 3 && pos < end - 3) {
        const uint8_t a = rd[pos], b = rd[pos + 1], c = rd[pos + 2], d = rd[pos + 3];
        pos += 4;
        if (d == 0 && a == 0 && b == 0 && c == 0)
            break;
        if ((d <= 0x05 && c == 0) || d == 0x17)
            continue;
        if (d == 0x65) {
            for (int i = 0; i < c; ++i)
                offs.push_back(pos + 4 * i);
            pos += 4 * c;
        } else if (d == 0x6e)
            pos += 4 * c;
        else if (d == 0x68)
            pos += 12 * c;
        else if (d == 0x6c)
            pos += 16 * c;
        else if (d == 0x6d)
            pos += 8 * c;
        else
            fail("strip: VIF code " + hex8(d));
    }
    if (offs.size() != gv.size())
        fail("mono_hair_y_back: ST records differ from the vertices in count");
    std::vector<int> T;
    int tmax = -32768;
    for (size_t o : offs) {
        T.push_back(i16(rd, o + 2));
        tmax = std::max(tmax, T.back());
    }
    std::set<int> subs;
    for (size_t i = 0; i < gv.size(); ++i)
        if (T[i] == tmax)
            subs.insert(gv[i]->sub);
    int t0 = tmax;
    for (size_t i = 0; i < gv.size(); ++i)
        if (subs.count(gv[i]->sub))
            t0 = std::min(t0, T[i]);
    const int te = static_cast<int>(roundHalfEven(kHaneTipEnd * 4096));
    for (size_t i = 0; i < gv.size(); ++i)
        if (subs.count(gv[i]->sub))
            put16(head.rodata, offs[i] + 2,
                  static_cast<int16_t>(t0 + ((T[i] - t0) * (te - t0) + (tmax - t0) / 2) / (tmax - t0)));
}

struct Anchor {
    int bone;
    double v[4];
};
struct Strand {
    std::vector<Anchor> l1, l2;
    std::vector<std::pair<double, double>> st;
};
struct Grid {
    int type = 0, rows = 0, cols = 0;
    double k, grav, damp, stiff, wind, rest;
    int tex = 0;
    uint8_t rgba[4];
    std::string name;
    std::vector<Strand> strands;
    std::vector<std::vector<Vec3>> nodes;
    int geo = 0;
};

// skirt_geometry: the one geometry drawing the one drawn surface textured `texture` -> its index.
int skirtGeometry(const Nmo& nmo, const std::string& texture, uint32_t* surfOut = nullptr) {
    const auto names = nmo.texNames();
    const auto gs = nmo.geos();
    std::set<uint32_t> drawn;  // a dropped glow shell leaves its surface records unreferenced
    for (const auto& g : gs)
        drawn.insert(g.surf);
    std::vector<uint32_t> surf;
    for (uint32_t s : drawn)
        if (names.at(surfaceTex(nmo, s)) == texture)
            surf.push_back(s);
    std::vector<int> geos;
    for (size_t i = 0; i < gs.size(); ++i)
        if (std::find(surf.begin(), surf.end(), gs[i].surf) != surf.end())
            geos.push_back(static_cast<int>(i));
    if (surf.size() != 1 || geos.size() != 1)
        fail("skirt: not one surface and one geometry textured " + texture);
    if (surfOut)
        *surfOut = surf[0];
    return geos[0];
}

// Python's float `%` for a positive divisor: the result takes the divisor's sign.
double pyMod(double x, double m) {
    double r = std::fmod(x, m);
    if (r != 0.0 && r < 0.0)
        r += m;
    return r;
}

// split_skirt_weights: each skirt vertex's SKIRT weight shared between the two strands either side of it by its
// angle round KOSI's y axis (over the middle kSkirtSplitBand of the gap), each joint level keeping its share of the
// ending's weight; the 3 largest kept.
const double kSkirtSplitBand = 0.5;
int splitSkirtWeights(Nmo& nmo, const Skel& sk, const std::string& texture) {
    static const char* const kRing[6] = {"F_R", "F_L", "S_L", "B_L", "B_R", "S_R"};
    const int gi = skirtGeometry(nmo, texture);
    auto boneOf = [&](int l, int k) {
        char b[32];
        std::snprintf(b, sizeof b, "SKIRT%02d_%s", l + 1, kRing[k]);
        return sk.at(b);
    };
    double angY[6][4], angA[6][4];
    std::map<int, int> lvl;
    for (int k = 0; k < 6; ++k)
        for (int l = 0; l < 4; ++l) {
            const Vec3& j = sk.pos[boneOf(l, k)];
            angY[k][l] = j[1];
            angA[k][l] = std::atan2(j[0], j[2]);
            lvl[boneOf(l, k)] = l;
        }
    auto at = [&](int k, double y) {
        if (y >= angY[k][0])
            return angA[k][0];
        for (int i = 0; i < 3; ++i)
            if (y >= angY[k][i + 1]) {
                const double f = (y - angY[k][i]) / (angY[k][i + 1] - angY[k][i]);
                return angA[k][i] + f * (angA[k][i + 1] - angA[k][i]);
            }
        return angA[k][3];
    };
    const double twoPi = 2.0 * 3.141592653589793;
    int n = 0;
    std::vector<Vert> vs = nmoVertices(nmo);
    for (Vert& v : vs) {
        if (v.geo != gi)
            continue;
        double lw[4] = {0.0, 0.0, 0.0, 0.0};
        Infl infl;
        for (const auto& bw : v.infl) {
            const auto it = lvl.find(bw.first);
            if (it != lvl.end())
                lw[it->second] += bw.second;
            else
                infl.push_back(bw);
        }
        if (lw[0] + lw[1] + lw[2] + lw[3] <= 0.0)
            continue;
        const double y = v.pos[1];
        const double th = std::atan2(v.pos[0], v.pos[2]);
        double A[6];
        for (int k = 0; k < 6; ++k)
            A[k] = at(k, y);
        int ka = -1, kb = -1;
        double f = 0.0;
        for (int k = 0; k < 6; ++k) {
            const double a0 = A[k], a1 = A[(k + 1) % 6];
            const double span = pyMod(a0 - a1, twoPi);
            const double d = pyMod(a0 - th, twoPi);
            if (d <= span) {
                ka = k;
                kb = (k + 1) % 6;
                f = d / span;
                break;
            }
        }
        if (ka < 0)
            fail("skirt: a vertex outside the strands' ring");
        f = std::fmin(std::fmax((f - 0.5) / kSkirtSplitBand + 0.5, 0.0), 1.0);
        for (int l = 0; l < 4; ++l)
            if (lw[l] > 0.0) {
                infl.push_back({boneOf(l, ka), lw[l] * (1.0 - f)});
                infl.push_back({boneOf(l, kb), lw[l] * f});
            }
        Infl items;
        for (const auto& e : infl)
            if (e.second >= 1e-4)
                items.push_back(e);
        items = sortedByWeight(items);
        if (items.size() > 3)
            items.resize(3);
        double tot = 0.0;
        for (const auto& e : items)
            tot += e.second;
        for (auto& e : items)
            e.second = e.second / tot;
        v.infl = items;
        if (v.skinOff < 0)
            fail("vertex without a skin record");
        encodeSkin(nmo.rodata, v.skinOff, v.infl);
        ++n;
    }
    return n;
}

Grid skirtGrid(const Nmo& nmo, const Skel& sk, const SkirtParams& p, const std::string& texture, double scale) {
    uint32_t surf0 = 0;
    const int gi = skirtGeometry(nmo, texture, &surf0);
    std::vector<Vert> vs;
    for (const Vert& v : nmoVertices(nmo))
        if (v.geo == gi)
            vs.push_back(v);
    const auto uv = nmoUvs(nmo, gi);
    if (uv.size() != vs.size())
        fail("skirt: positions and ST records differ in count");
    const size_t nv = vs.size();
    const int kosi = sk.at("KOSI");
    std::vector<double> th(nv);
    for (size_t i = 0; i < nv; ++i) {
        const Vec3 rel = sub(vs[i].pos, sk.pos[kosi]);
        th[i] = std::atan2(rel[0], rel[2]);
    }
    const int R = p.rows, Cn = p.cols;
    const double PI = 3.141592653589793;
    std::vector<std::vector<Vec3>> nodes(R, std::vector<Vec3>(Cn, Vec3{0, 0, 0}));
    std::vector<std::vector<std::pair<double, double>>> st(R, std::vector<std::pair<double, double>>(Cn, {0, 0}));
    std::vector<double> w(nv);
    std::vector<size_t> idx(nv);
    for (int r = 0; r < R - 1; ++r) {
        const double t = PI - 2 * PI * r / (R - 1);
        for (int j = 0; j < Cn; ++j) {
            const double vj = static_cast<double>(j) / (Cn - 1);
            for (size_t i = 0; i < nv; ++i) {
                const double dd = th[i] - t;
                const double dth = std::atan2(std::sin(dd), std::cos(dd));
                const double a = dth / 0.26, b = (uv[i].second - vj) / 0.06;
                w[i] = std::exp(-(a * a) - (b * b));
            }
            for (size_t i = 0; i < nv; ++i)
                idx[i] = i;
            std::stable_sort(idx.begin(), idx.end(), [&](size_t x, size_t y) { return -w[x] < -w[y]; });
            const size_t top = std::min<size_t>(12, nv);
            std::vector<double> wt(top);
            for (size_t q = 0; q < top; ++q)
                wt[q] = w[idx[q]];
            const double sum = pairwiseSum(wt.data(), top);
            Vec3 node{0, 0, 0};
            double u = 0;
            for (size_t q = 0; q < top; ++q) {
                const double ww = wt[q] / sum;
                for (int c = 0; c < 3; ++c)
                    node[c] += ww * vs[idx[q]].pos[c];
                u += ww * uv[idx[q]].first;
            }
            nodes[r][j] = node;
            st[r][j] = {u, vj};
        }
    }
    // The skirt's top ring is the top's hem ring; a chord between strands cuts inside it, so the pinned
    // node 0 is tucked up and in under the hem.
    for (int r = 0; r < R - 1; ++r) {
        const Vec3 h = sub(nodes[r][0], sk.pos[kosi]);
        nodes[r][0] = add(sk.pos[kosi], Vec3{h[0] * p.inset, h[1] + p.rise, h[2] * p.inset});
    }
    nodes[R - 1] = nodes[0];
    st[R - 1] = st[0];
    std::vector<double> seg;
    for (int r = 0; r < R; ++r)
        for (int j = 0; j + 1 < Cn; ++j) {
            const Vec3 d = sub(nodes[r][j + 1], nodes[r][j]);
            seg.push_back(std::sqrt((d[0] * d[0] + d[1] * d[1]) + d[2] * d[2]));
        }
    const double rest = pairwiseSum(seg.data(), seg.size()) / static_cast<double>(seg.size());
    const int thighB[2] = {sk.at("MOMO_L"), sk.at("MOMO_R")};
    const double thighX[2] = {sk.pos[thighB[0]][0], sk.pos[thighB[1]][0]};
    auto anchors = [&](const Vec3& point, const std::vector<std::pair<int, double>>& bones) {
        std::vector<Anchor> out;
        for (const auto& bw : bones) {
            const Mat3 Rb = boneFrame(sk, bw.first);
            const Vec3 l = gemvC(transpose(Rb), sub(point, sk.pos[bw.first]));
            out.push_back({bw.first, {bw.second * l[0], bw.second * l[1], bw.second * l[2], bw.second}});
        }
        return out;
    };
    Grid g;
    for (int r = 0; r < R - 1; ++r) {
        const double t = PI - 2 * PI * r / (R - 1);
        Vec3 d = sub(nodes[r][Cn - 1], nodes[r][0]);
        d[0] *= p.flare;
        d[2] *= p.flare;
        const Vec3 q = add(nodes[r][0], d);
        const double a = p.thigh * std::fabs(std::cos(t));
        double near[2];
        for (int k = 0; k < 2; ++k)
            near[k] = std::max(0.0, 1.0 - std::fabs(q[0] - thighX[k]) / 0.2);
        if (0.0 + near[0] + near[1] == 0) {
            const double m = std::min(std::fabs(q[0] - thighX[0]), std::fabs(q[0] - thighX[1]));
            for (int k = 0; k < 2; ++k)
                near[k] = std::fabs(q[0] - thighX[k]) == m ? 1.0 : 0.0;
        }
        const double ns = 0.0 + near[0] + near[1];
        std::vector<std::pair<int, double>> l2{{kosi, 1.0 - a}};
        for (int k = 0; k < 2; ++k)
            if (a * near[k] > 1e-6)
                l2.push_back({thighB[k], a * near[k] / ns});
        Strand s;
        s.l1 = anchors(nodes[r][0], {{kosi, 1.0}});
        s.l2 = anchors(q, l2);
        s.st = st[r];
        g.strands.push_back(s);
    }
    g.strands.push_back(g.strands[0]);
    g.type = 0;
    g.rows = R;
    g.cols = Cn;
    g.k = p.k;
    g.grav = p.grav;
    g.damp = p.damp;
    g.stiff = p.stiff;
    g.wind = p.wind;
    g.tex = static_cast<int>(surf0);
    g.rest = rest;
    // The node colour is the skirt mesh's mean prelit colour, as retail cloth carries its mesh's.
    const std::vector<size_t> offs = nmoColourOffsets(nmo, gi);
    if (offs.empty())
        fail("skirt: no prelit colours");
    for (int c = 0; c < 4; ++c) {
        uint64_t sum = 0;
        for (size_t o : offs)
            sum += nmo.rodata[o + c];
        g.rgba[c] = static_cast<uint8_t>((2 * sum + offs.size()) / (2 * offs.size()));
    }
    char tag[96];
    std::snprintf(tag, sizeof tag, "r=%.3f,%.3f,%.3f,%.3f carry=%.2f,%.2f cone=%.1f ", p.legThigh * scale,
                  p.legShin * scale, p.legHip * scale, p.legKnee * scale, p.carryXZ, p.carryY, p.cone);
    g.name = std::string(kSkirtLegTag) + tag + texture;
    g.nodes = nodes;
    g.geo = gi;
    return g;
}

Bytes buildCls(const Bytes& donor, const std::vector<Grid>& grids) {
    Bytes rd;
    std::vector<NmoRel> rel;
    auto put = [&](const Bytes& b, size_t align) {
        padTo(rd, align);
        const uint32_t o = static_cast<uint32_t>(rd.size());
        app(rd, b);
        return o;
    };
    auto ptr = [&](uint32_t at, uint32_t target) {
        put32(rd, at, target);
        rel.push_back({at, 1, 2, target, 0});
    };
    struct RowLay {
        uint32_t lst, l1, l2, st, rgba;
    };
    std::vector<std::vector<RowLay>> lay;
    for (const Grid& g : grids) {
        std::vector<RowLay> rows(g.strands.size());
        for (size_t s = 0; s < g.strands.size(); ++s) {
            Bytes b;
            for (int c = 0; c < g.cols; ++c) {
                appf(b, g.rest);
                appf(b, 1.0 / g.rest);
            }
            rows[s].lst = put(b, 4);
        }
        for (size_t s = 0; s < g.strands.size(); ++s)
            for (int key = 0; key < 2; ++key) {
                Bytes b;
                for (const Anchor& an : key == 0 ? g.strands[s].l1 : g.strands[s].l2) {
                    app32(b, static_cast<uint32_t>(an.bone));
                    b.insert(b.end(), 12, 0);
                    for (double v : an.v)
                        appf(b, v);
                }
                (key == 0 ? rows[s].l1 : rows[s].l2) = put(b, 16);
            }
        for (size_t s = 0; s < g.strands.size(); ++s) {
            Bytes b;
            for (const auto& uv : g.strands[s].st) {
                appf(b, uv.first);
                appf(b, uv.second);
            }
            rows[s].st = put(b, 4);
        }
        for (size_t s = 0; s < g.strands.size(); ++s) {
            Bytes b;
            for (int c = 0; c < g.cols; ++c)
                b.insert(b.end(), g.rgba, g.rgba + 4);
            rows[s].rgba = put(b, 4);
        }
        lay.push_back(rows);
    }
    std::vector<uint32_t> tables;
    for (size_t gi = 0; gi < grids.size(); ++gi) {
        const Grid& g = grids[gi];
        const uint32_t t = put(Bytes(0x24 * lay[gi].size(), 0), 4);
        for (size_t i = 0; i < g.strands.size(); ++i) {
            const uint32_t q = t + 0x24 * static_cast<uint32_t>(i);
            putf(rd, q + 4, g.rest);
            putf(rd, q + 8, 1.0 / g.rest);
            put32(rd, q + 0xC, static_cast<uint32_t>(g.strands[i].l1.size()));
            put32(rd, q + 0x14, static_cast<uint32_t>(g.strands[i].l2.size()));
            const RowLay& ro = lay[gi][i];
            ptr(q + 0, ro.lst);
            ptr(q + 0x10, ro.l1);
            ptr(q + 0x18, ro.l2);
            ptr(q + 0x1C, ro.st);
            ptr(q + 0x20, ro.rgba);
        }
        tables.push_back(t);
    }
    std::vector<uint32_t> names;
    for (const Grid& g : grids) {
        Bytes b = bytesOf(g.name);
        b.push_back(0);
        names.push_back(put(b, 4));
    }
    Bytes ent(0x34 * grids.size(), 0);
    ent.insert(ent.end(), 4, 0xFF);
    const uint32_t entry = put(ent, 16);
    for (size_t i = 0; i < grids.size(); ++i) {
        const Grid& g = grids[i];
        const uint32_t d = entry + 0x34 * static_cast<uint32_t>(i);
        put16(rd, d, static_cast<int16_t>(g.type));
        put16(rd, d + 2, 0);
        put32(rd, d + 4, static_cast<uint32_t>(g.rows));
        put32(rd, d + 8, static_cast<uint32_t>(g.cols));
        const double fl[7] = {g.k, 0.0, g.grav, g.damp, g.stiff, g.wind, 0.0};
        for (int k = 0; k < 7; ++k)
            putf(rd, d + 12 + 4 * k, fl[k]);
        put32(rd, d + 0x24, 0xFFFFFFFFu);
        put32(rd, d + 0x2C, static_cast<uint32_t>(g.tex));
        ptr(d + 0x28, tables[i]);
        ptr(d + 0x30, names[i]);
    }
    Nmo c(donor, false);
    c.rodata = rd;
    std::sort(rel.begin(), rel.end(), [](const NmoRel& a, const NmoRel& b) {
        return std::tie(a.off, a.si, a.rt, a.add, a.fill) < std::tie(b.off, b.si, b.rt, b.add, b.fill);
    });
    c.rel = rel;
    c.hdr = entry;
    return c.buildBytes();
}

int collapseGeometry(Nmo& nmo, int gi, int bone, const Vec3& pos) {
    int n = 0;
    for (const Vert& v : nmoVertices(nmo)) {
        if (v.geo != gi)
            continue;
        writePos(nmo.rodata, v.posOff, pos);
        encodeSkin(nmo.rodata, v.skinOff, {{bone, 1.0}});
        ++n;
    }
    return n;
}

Bytes addBodyCloth(const Bytes& blob, const Bytes& clsData, const Entry& tmpl) {
    Entries ents = parseGroup(blob);
    std::set<uint32_t> disp;
    for (const Entry& e : ents)
        if (e.type == 117)
            disp.insert(e.hash);
    auto rn = renameDef(tmpl.xff, kSkirtCloth);
    Bytes x = rn.first;
    const uint32_t h = rn.second;
    const std::string old = rstripNul(tmpl.pl.subs.at(0).path);
    Bytes oldz = bytesOf(old);
    oldz.push_back(0);
    size_t count = 0, at = 0;
    for (size_t i = 0; i + oldz.size() <= x.size(); ++i)
        if (std::equal(oldz.begin(), oldz.end(), x.begin() + i)) {
            if (!count)
                at = i;
            ++count;
            i += oldz.size() - 1;
        }
    const std::string newPath = kSkirtClsPath;
    if (newPath.size() > old.size() || count != 1)
        fail("clothobj template path");
    for (size_t k = 0; k < oldz.size(); ++k)
        x[at + k] = k < newPath.size() ? static_cast<uint8_t>(newPath[k]) : 0;
    for (const Entry& e : ents)
        if (e.hash == h)
            fail("skirt cloth hash already in the group");
    Sub sub = tmpl.pl.subs.at(0);
    sub.path = bytesOf(newPath);
    sub.path.push_back(0);
    sub.data = clsData;
    Entry cloth;
    cloth.type = kClothobjType;
    cloth.hash = h;
    cloth.nameRaw = bytesOf(kSkirtCloth);
    cloth.nameRaw.push_back(0);
    cloth.xff = x;
    cloth.hasPl = true;
    cloth.pl.name = cloth.nameRaw;
    cloth.pl.subs = {sub};
    Entries out;
    int done = 0;
    const std::vector<uint32_t> roffs{4, 8, 12, 16};
    for (Entry e : ents) {
        if (e.type == kAliasType) {
            const AliasFields f = aliasFields(e.xff, 24, roffs);
            if (f.count == 1 && f.ref4 && disp.count(f.ref4Hash) && !f.ref8 && f.word8 == 0) {
                out.push_back(cloth);
                e.xff = editDefSetRef(e.xff, 24, roffs, 0, 8, h, kClothobjType, 0);
                ++done;
            }
        }
        out.push_back(e);
    }
    if (done != 1)
        fail("body group: not one alias def drawing its dispobj");
    return writeGroup(out);
}

// ------------------------------------------------------------------------- the disc

struct Source {
    const ReadFn& read;
    std::map<int, Bytes> blobs;
    std::map<std::pair<int, int>, Bytes> texBlobs;
    uint32_t grpCnt = 0, texGrpCnt = 0;
    std::vector<std::pair<uint32_t, uint32_t>> offs;
    std::map<int, Entries> entsCache;

    explicit Source(const ReadFn& r) : read(r) {
        Bytes hd(0x80000);
        hd.resize(read(0, hd.data(), hd.size()));
        static const char kTag[] = "stagetexseg_def";
        const auto it = std::search(hd.begin(), hd.end(), kTag, kTag + sizeof kTag);
        if (it == hd.end())
            fail("the disc's NICO.DAT header has no stagetexseg_def record");
        const size_t off = (it - hd.begin()) + sizeof kTag;
        const uint32_t count = u32(hd, off);
        if (count == 0 || count > 65536)
            fail("implausible category record");
        const size_t tableEnd = off + 4 + 2 * count;
        grpCnt = u32(hd, tableEnd);
        texGrpCnt = u32(hd, tableEnd + 4);
        if (grpCnt + texGrpCnt != count)
            fail("category record counts disagree");
        const size_t pos = tableEnd + 8;
        for (uint32_t i = 0; i < grpCnt + texGrpCnt * 5; ++i)
            offs.push_back({u32(hd, pos + 8 * i), u32(hd, pos + 8 * i + 4)});
    }
    Bytes readAt(uint64_t at, size_t n) {
        Bytes b(n);
        if (read(at, b.data(), n) != n)
            fail("short read from the disc");
        return b;
    }
    const Bytes& blob(int g) {
        auto it = blobs.find(g);
        if (it != blobs.end())
            return it->second;
        if (g < 0 || static_cast<uint32_t>(g) >= grpCnt)
            fail("group " + std::to_string(g) + " is past the record");
        return blobs[g] = readAt(static_cast<uint64_t>(offs[g].first) * 2048, offs[g].second);
    }
    const Bytes& texBlob(int idx, int lang) {
        const auto key = std::make_pair(idx, lang);
        auto it = texBlobs.find(key);
        if (it != texBlobs.end())
            return it->second;
        if (idx < 0 || static_cast<uint32_t>(idx) >= texGrpCnt || lang < 1 || lang > 5)
            fail("tex group past the record");
        const auto& o = offs[grpCnt + 5 * idx + lang - 1];
        return texBlobs[key] = readAt(static_cast<uint64_t>(o.first) * 2048, o.second);
    }
    const Entries& ents(int g) {
        auto it = entsCache.find(g);
        if (it != entsCache.end())
            return it->second;
        return entsCache[g] = parseGroup(blob(g));
    }
};

std::pair<const Entry*, const Sub*> subFile(const Entries& ents, const std::string& path) {
    for (const Entry& e : ents)
        if (e.hasPl)
            for (const Sub& s : e.pl.subs)
                if (rstripNul(s.path) == path)
                    return {&e, &s};
    fail("sub-file " + path + " not found");
}
const Bytes& fileOf(const Entries& ents, const std::string& path) {
    return subFile(ents, path).second->data;
}

std::string groupFile(int g) {
    char b[32];
    std::snprintf(b, sizeof b, "g%04d.bin", g);
    return b;
}

// ------------------------------------------------------------------------- convert

struct Output {
    std::filesystem::path dir;
    std::map<std::string, Bytes> files;  // written at the end, overlay.txt last
};

void checkKaoIdentity(const Skel& sk) {
    const int k = sk.at("KAO");
    if (norm(sk.pos[k]) > 1e-6 || std::fabs(std::fabs(sk.wq[k][0]) - 1) > 1e-6)
        fail("head KAO is not at the origin with identity rotation");
}

struct SkelFit {
    FileMap files;
    std::unique_ptr<Skel> body;
    Warp mesh;  // the body mesh warp: Clavicle (--clavicle wander) or Rigid
};

const char* const kMaskNode = "OptBone_mask";

// eye_centre
Vec3 eyeCentre(const Nmo& nmo) {
    const std::vector<std::string> names = nmo.texNames();
    const auto geos = nmo.geos();
    Vec3 s{0.0, 0.0, 0.0};
    size_t n = 0;
    for (const Vert& v : nmoVertices(nmo))
        if (startsWith(names[surfaceTex(nmo, geos[v.geo].surf)], "p_eye")) {
            for (int k = 0; k < 3; ++k)
                s[k] += v.pos[k];
            ++n;
        }
    if (!n)
        fail("head without a p_eye surface");
    return {s[0] / n, s[1] / n, s[2] / n};
}

// fit_mask: OptBone_mask, the KAO point the shaman masks hang on, moved by the eyes' shift from his head to hers;
// x is kept, the node is on the midline of a mirror-symmetric head.
Bytes fitMask(const Bytes& skb, const Nmo& hisHead, const Nmo& herHead) {
    const SkbLayout l = skbLayout(skb);
    std::vector<uint32_t> at;
    for (const auto& o : l.opts)
        if (o.second == kMaskNode)
            at.push_back(o.first);
    if (at.size() != 1)
        fail("body SKB without one OptBone_mask");
    const Vec3 eh = eyeCentre(herHead), ew = eyeCentre(hisHead);
    const Vec3 d{0.0, eh[1] - ew[1], eh[2] - ew[2]};
    Bytes y = skb;
    writePos(y, at[0] + 16, add({f32(skb, at[0] + 16), f32(skb, at[0] + 20), f32(skb, at[0] + 24)}, d));
    return y;
}

SkelFit fitSkeleton(const Entries& pe, const Entries& ge, const Recipe& rc, const Skel& skDst, const Skel& skDsth,
                    const Skel& skSrc, const Skel& skSrch, double scale, const Warp& warp) {
    SkelFit out;
    std::vector<Vec3> jb, jh;
    for (const std::string& nm : skDst.names)
        jb.push_back(mul(scale, skSrc.pos[skSrc.at(nm)]));
    const std::vector<Vec3> jb0 = jb;
    if (rc.clavicle) {
        out.mesh = clavicleWarp(skDst, jb0);
        jb = out.mesh.Jd;
    }
    std::vector<Mat3> inv;
    for (size_t b = 0; b < skDst.names.size(); ++b)
        inv.push_back(inv3(warp.A[b]));
    const double hb = scale * rootHeight(fileOf(ge, rc.srcSkb));
    const OptMap optMap = [&](int b, const Vec3& P, const std::string& nm, Vec3& Q) {
        if (startsWith(nm, "OptBone_hit") || nm == kMaskNode)
            return false;
        Q = add(jb0[b], gemvC(inv[b], sub(P, skDst.pos[b])));
        if (rc.clavicle)
            Q = out.mesh.point(b, Q);
        return true;
    };
    out.files["skel/player_A.skb"] = fitSkb(fileOf(pe, "skel/player_A.skb"), skDst, jb, &hb, &optMap);
    const Mat3 turn = headTurn(skDst, skSrc);
    for (const std::string& nm : skDsth.names)
        jh.push_back(gemvF(turn, mul(scale, skSrch.pos[skSrch.at(nm)])));
    out.files["skel/player_A_head.skb"] = fitSkb(fileOf(pe, "skel/player_A_head.skb"), skDsth, jh, nullptr, nullptr);
    out.body = std::make_unique<Skel>(out.files["skel/player_A.skb"]);
    const Skel skH(out.files["skel/player_A_head.skb"]);
    const std::pair<const Skel*, const std::vector<Vec3>*> checks[2] = {{out.body.get(), &jb}, {&skH, &jh}};
    for (const auto& pr : checks)
        for (size_t i = 0; i < pr.first->pos.size(); ++i)
            for (int k = 0; k < 3; ++k)
                if (std::fabs(pr.first->pos[i][k] - (*pr.second)[i][k]) > 1e-5)
                    fail("fitted SKB joints off the target");
    out.files["skel/player_A.weightinfo"] = fitWeightinfo(fileOf(pe, "skel/player_A.weightinfo"), *out.body);
    out.files["skel/player_A_head.weightinfo"] = fitWeightinfo(fileOf(pe, "skel/player_A_head.weightinfo"), skH);
    return out;
}

Vec3 upInKao(const Quat& q) {
    return qapply({q[0], -q[1], -q[2], -q[3]}, {0.0, 1.0, 0.0});
}

// World up as KAO of `sk` sees it in `rot`.
Vec3 kaoUp(const Skel& sk, const std::vector<Quat>& rot) {
    std::vector<Quat> aq;
    std::vector<Vec3> av;
    dorminFk(sk.bones, &rot, aq, av);
    return upInKao(aq[sk.at("KAO")]);
}

// level_head: the swing taking world up as KAO sees it at the frame onto `up`.
Mat3 levelHead(const Skel& body, const std::vector<Quat>& rot, const Vec3& up) {
    return swing(kaoUp(body, rot), up);
}

std::pair<Vec3, Vec3> poseHair(Source& src, const Recipe& rc, Nmo& hair, const Skel& sk, const Skel& body,
                               const Skel& player, const Mat3& turn, std::vector<Vec3>* joints = nullptr) {
    const std::vector<Quat> rot = anbFrame(fileOf(src.ents(rc.hairPoseGroup), rc.hairPoseAnb), rc.hairPoseFrame);
    std::vector<Pose> mats = pose(sk, rot);
    std::vector<Quat> wq;
    std::vector<Vec3> wv;
    dorminFk(sk.bones, &rot, wq, wv);
    if (!rc.hairPoseBodyAnb.empty()) {
        const Vec3 up =
            gemvF(transpose(turn), kaoUp(player, anbFrame(fileOf(src.ents(rc.skelGroup), rc.hairLevelAnb), 0)));
        const Mat3 L =
            levelHead(body, anbFrame(fileOf(src.ents(rc.hairPoseGroup), rc.hairPoseBodyAnb), rc.hairPoseFrame), up);
        for (Pose& m : mats) {
            m.R = gemmPlain(L, m.R);
            m.t = gemvF(L, m.t);
        }
        for (Vec3& j : wv)
            j = gemvF(L, j);
    }
    if (joints)
        *joints = wv;
    const std::vector<Vert> vs = nmoVertices(hair);
    Vec3 lo{0, 0, 0}, hi{0, 0, 0};
    for (size_t i = 0; i < vs.size(); ++i) {
        const Vert& v = vs[i];
        Vec3 P{0, 0, 0};
        for (const auto& bw : v.infl) {
            const Pose& m = mats.at(bw.first);
            P = add(P, mul(bw.second, add(gemvC(m.R, v.pos), m.t)));
        }
        writePos(hair.rodata, v.posOff, P);
        if (i == 0)
            lo = hi = P;
        lo = vmin(lo, P);
        hi = vmax(hi, P);
        if (!v.nrmKind)
            continue;
        Vec3 n{0, 0, 0};
        for (const auto& bw : v.infl)
            n = add(n, mul(bw.second, gemvC(mats.at(bw.first).R, v.nrm)));
        const double ln = std::max(norm(n), 1e-12);
        writeNormal(hair.rodata, v, {n[0] / ln, n[1] / ln, n[2] / ln});
    }
    return {lo, hi};
}

Bytes dropBackHairGrids(const Bytes& x) {
    Nmo c(x, false);
    for (int i = 0; i < 2; ++i) {
        const int32_t rows = static_cast<int32_t>(c.rd32(c.hdr + 0x34 * i + 4)),
                      cols = static_cast<int32_t>(c.rd32(c.hdr + 0x34 * i + 8));
        if (rows != 7 || cols != 7)
            fail("head cloth grid is not a 7x7 back sheet");
    }
    c.hdr += 2 * 0x34;
    return c.buildBytes();
}

void collapseNmo(const Bytes& data, Bytes& out) {
    Nmo n(data, true);
    for (const Vert& v : nmoVertices(n))
        writePos(n.rodata, v.posOff, {0, 0, 0});
    setBounds(n, {-1e-3, -1e-3, -1e-3}, {1e-3, 1e-3, 1e-3}, nullptr);
    out = n.buildBytes();
    if (out.size() != data.size())
        fail("collapse changed the NMO size");
}

// read_cls: per grid its rows and cols, per row the rest length, both anchor lists, ST and RGBA per node.
struct ClsAnchor {
    int bone;
    double v[4];
};
struct ClsRow {
    double rest;
    std::vector<ClsAnchor> l1, l2;
    std::vector<std::pair<double, double>> st;
    std::vector<std::array<uint8_t, 4>> rgba;
};
struct ClsGrid {
    int rows, cols;
    std::vector<ClsRow> r;
};
std::vector<ClsGrid> readCls(const Bytes& x) {
    const Content c = extract(x);
    const Bytes& rd = c.secs.at(1);
    std::map<uint32_t, uint32_t> ro;
    if (c.rel.count(1))
        for (const Rel& r : c.rel.at(1))
            ro[r.off] = r.add;
    auto RO = [&](uint32_t k) {
        const auto it = ro.find(k);
        if (it == ro.end())
            fail("cls: an unrelocated pointer");
        return it->second;
    };
    const uint32_t e = u32(x, 16);
    std::vector<ClsGrid> out;
    for (uint32_t i = 0; i16(rd, e + 0x34 * i) >= 0; ++i) {
        const uint32_t d = e + 0x34 * i;
        ClsGrid g{i32(rd, d + 4), i32(rd, d + 8), {}};
        for (int r = 0; r < g.rows; ++r) {
            const uint32_t q = RO(d + 0x28) + 0x24 * r;
            ClsRow row;
            row.rest = f32(rd, q + 4);
            for (const auto co : {std::make_pair(0xCu, 0x10u), std::make_pair(0x14u, 0x18u)}) {
                std::vector<ClsAnchor>& l = co.first == 0xCu ? row.l1 : row.l2;
                for (uint32_t k = 0; k < u32(rd, q + co.first); ++k) {
                    const uint32_t a = RO(q + co.second) + 0x20 * k;
                    l.push_back({i32(rd, a), {f32(rd, a + 16), f32(rd, a + 20), f32(rd, a + 24), f32(rd, a + 28)}});
                }
            }
            if (ro.count(q + 0x1C))
                for (int k = 0; k < g.cols; ++k)
                    row.st.push_back({f32(rd, ro[q + 0x1C] + 8 * k), f32(rd, ro[q + 0x1C] + 8 * k + 4)});
            if (ro.count(q + 0x20))
                for (int k = 0; k < g.cols; ++k) {
                    const uint32_t o = ro[q + 0x20] + 4 * k;
                    need(rd, o, 4);
                    row.rgba.push_back({rd[o], rd[o + 1], rd[o + 2], rd[o + 3]});
                }
            g.r.push_back(row);
        }
        out.push_back(g);
    }
    return out;
}

// The tool's tabard_nmo / shroud_nmo / hang_arms constants.
constexpr int kTabardGroup = 102;
constexpr double kTabardHalf = 0.0005, kTabardClear = 0.01, kTabardRay = 0.03;
constexpr double kShroudRay = 0.025, kShroudMargin = 0.01, kShroudPushMax = 0.08;
constexpr int kShroudSmooth = 2;
constexpr double kFoldAcross = 0.9, kFoldForward = 0.45;
const char* const kShroudTexture = "mono_cloth";

Nmo withMesh(const Nmo& base, const Nmo& extra) {
    Nmo b = addTextures(base, extra);
    Nmo out = mergeNmo(b, extra);
    out.syms = b.syms;
    out.names = b.names;
    out.preTail = b.preTail;
    out.strTail = b.strTail;
    return Nmo(out.buildBytes(), true);
}

// section_symbol_local: girl_B.nmo and mono_cloth.nmo bind the unnamed section-1 symbol global.
Nmo& sectionSymbolLocal(Nmo& n) {
    if (n.nloc == 1 && n.syms.size() > 1 && n.names[1].empty() && n.syms[1].value == 0 && n.syms[1].shndx == 1)
        n.nloc = 2;
    return n;
}

// shroud_reach: the farthest a point of Q lies along n past p within sqrt(r2) of that line.
bool shroudReach(const std::vector<Vec3>& Q, const Vec3& p, const Vec3& n, double r2, double& best) {
    bool any = false;
    for (const Vec3& q : Q) {
        const double d0 = q[0] - p[0], d1 = q[1] - p[1], d2 = q[2] - p[2];
        const double t = d0 * n[0] + d1 * n[1] + d2 * n[2];
        if ((d0 * d0 + d1 * d1 + d2 * d2) - t * t < r2) {
            if (!any || t > best)
                best = t;
            any = true;
        }
    }
    return any;
}

Nmo tabardNmo(Source& src, const Skel& sk, const std::vector<Vec3>& body) {
    Nmo n(fileOf(src.ents(kTabardGroup), "nmo/player_A_mantle.nmo"), true);
    if (n.geos().size() != 1)
        fail("mantle mesh: not one geometry");
    const Vec3 mune = sk.pos[sk.at("MUNE")];
    auto blend = [&](const std::vector<ClsAnchor>& anchors) {
        Vec3 p{0.0, 0.0, 0.0};
        for (const ClsAnchor& a : anchors) {
            const Vec3 q = qapply(sk.wq[a.bone], Vec3{a.v[0], a.v[1], a.v[2]});
            for (int c = 0; c < 3; ++c)
                p[c] = p[c] + (q[c] + a.v[3] * sk.pos[a.bone][c]);
        }
        return p;
    };
    auto sb = stripBlocks(n, 0);
    std::vector<Bytes> blocks = sb.second;
    const Bytes tmpl = blocks.at(0);
    std::vector<size_t> counts;
    {
        int cur = -1;
        for (const Vert& v : nmoVertices(n)) {
            if (v.sub != cur) {
                counts.push_back(0);
                cur = v.sub;
            }
            ++counts.back();
        }
    }
    BoneMap ident;
    for (size_t b = 0; b < sk.names.size(); ++b)
        ident[static_cast<int>(b)] = {{static_cast<int>(b), 1.0}};
    for (const ClsGrid& g : readCls(fileOf(src.ents(kTabardGroup), "cloth/player_A_mantle.cls"))) {
        const int R = g.rows, C = g.cols;
        std::vector<std::vector<Vec3>> P;
        std::vector<std::vector<Infl>> I;
        for (const ClsRow& row : g.r) {
            if (static_cast<int>(row.st.size()) != C || static_cast<int>(row.rgba.size()) != C)
                fail("mantle grid row without ST or RGBA per node");
            const Vec3 a = blend(row.l1), b = blend(row.l2);
            Vec3 o{b[0] - a[0], 0.0, b[2] - a[2]};
            const double ln = std::sqrt(dot(o, o));
            o = {o[0] / ln, o[1] / ln, o[2] / ln};
            std::vector<Vec3> pr{a};
            double off = 0.0;
            for (int j = 1; j < C; ++j) {
                const Vec3 q{a[0], a[1] - j * row.rest, a[2]};
                double t = 0.0;
                if (shroudReach(body, q, o, kTabardRay * kTabardRay, t))
                    off = std::max(off, t + kTabardClear);
                pr.push_back({q[0] + off * o[0], q[1] + off * o[1], q[2] + off * o[2]});
            }
            P.push_back(pr);
            std::vector<Infl> ir;
            for (int j = 0; j < C; ++j) {
                const double f = static_cast<double>(j) / (C - 1);
                Infl in;
                for (const ClsAnchor& an : row.l1)
                    in.push_back({an.bone, an.v[3] * (1.0 - f)});
                for (const ClsAnchor& an : row.l2)
                    in.push_back({an.bone, an.v[3] * f});
                ir.push_back(remapInfluences(in, ident));
            }
            I.push_back(ir);
        }
        std::vector<std::vector<Vec3>> N(R);
        double out = 0.0;
        for (int r = 0; r < R; ++r)
            for (int j = 0; j < C; ++j) {
                const Vec3 &pa = P[r][std::min(j + 1, C - 1)], &pb = P[r][std::max(j - 1, 0)];
                const Vec3 &qa = P[std::min(r + 1, R - 1)][j], &qb = P[std::max(r - 1, 0)][j];
                const Vec3 d = cross(sub(qa, qb), sub(pa, pb));
                const double ln = std::sqrt(dot(d, d));
                N[r].push_back({d[0] / ln, d[1] / ln, d[2] / ln});
                out = out + (N[r][j][0] * (P[r][j][0] - mune[0]) + N[r][j][2] * (P[r][j][2] - mune[2]));
            }
        const double sgn = out >= 0 ? 1.0 : -1.0;
        for (int r = 0; r + 1 < R; ++r)
            for (const double side : {1.0, -1.0}) {
                std::vector<LockVert> vl;
                for (int j = 0; j < C; ++j)
                    for (const int rr : side > 0 ? std::array<int, 2>{r, r + 1} : std::array<int, 2>{r + 1, r}) {
                        LockVert lv;
                        const double ss = sgn * side;
                        lv.nrm = {ss * N[rr][j][0], ss * N[rr][j][1], ss * N[rr][j][2]};
                        for (int c = 0; c < 3; ++c)
                            lv.pos[c] = P[rr][j][c] + kTabardHalf * lv.nrm[c];
                        lv.s = static_cast<int16_t>(roundHalfEven(g.r[rr].st[j].first * 4096.0));
                        lv.t = static_cast<int16_t>(roundHalfEven(g.r[rr].st[j].second * 4096.0));
                        std::memcpy(lv.rgba, g.r[rr].rgba[j].data(), 4);
                        lv.infl = I[rr][j];
                        vl.push_back(lv);
                    }
                blocks.push_back(encodeSub(tmpl, vl));
                counts.push_back(vl.size());
            }
    }
    rebuildStrip(n, 0, sb.first, blocks, counts);
    Vec3 lo, hi;
    pointsMinMax(nmoVertices(n), lo, hi);
    uint32_t strips = 0;
    for (uint32_t k = 0; k < n.table(0x60).second; ++k)
        strips += n.rd32(n.table(0x60).first + 32 * k + 24);
    setBounds(n, lo, hi, &strips);
    return Nmo(n.buildBytes(), true);
}

Entries tabardTextures(Source& src) {
    return texsegClosure(src.ents(kTabardGroup), "texseg_player_A_mantle").second;
}

std::vector<Vec3> positions(const Nmo& n) {
    std::vector<Vec3> out;
    for (const Vert& v : nmoVertices(n))
        out.push_back(v.pos);
    return out;
}

Nmo shroudNmo(Source& src, const Bytes& girlB, double scale, const std::vector<Vec3>& his) {
    const Nmo her(girlB, true);
    const std::vector<std::string> names = her.texNames();
    const auto geos = her.geos();
    std::set<int> sg;
    for (size_t gi = 0; gi < geos.size(); ++gi)
        if (names.at(surfaceTex(her, geos[gi].surf)) == kShroudTexture)
            sg.insert(static_cast<int>(gi));
    if (sg.empty())
        fail("GIRL_B: no shroud geometry");
    const int g0 = *sg.begin();
    const std::vector<Vert> vs = nmoVertices(her);
    std::vector<const Vert*> sv;
    std::vector<Vec3> Hb;
    for (const Vert& v : vs)
        if (sg.count(v.geo))
            sv.push_back(&v);
        else
            Hb.push_back({scale * v.pos[0], scale * v.pos[1], scale * v.pos[2]});
    std::map<Vec3, size_t> key;
    std::vector<Vec3> order, acc;
    for (const Vert* v : sv) {
        auto it = key.find(v->pos);
        if (it == key.end()) {
            it = key.emplace(v->pos, order.size()).first;
            order.push_back(v->pos);
            acc.push_back({0.0, 0.0, 0.0});
        }
        for (int c = 0; c < 3; ++c)
            acc[it->second][c] = acc[it->second][c] + v->nrm[c];
    }
    const size_t K = order.size();
    std::vector<Vec3> nrm(K);
    std::vector<bool> has(K);
    std::vector<double> push(K, 0.0);
    for (size_t k = 0; k < K; ++k) {
        const double ln = std::sqrt(dot(acc[k], acc[k]));
        has[k] = ln > 1e-12;
        if (has[k])
            nrm[k] = {acc[k][0] / ln, acc[k][1] / ln, acc[k][2] / ln};
    }
    const double r2 = kShroudRay * kShroudRay;
    for (size_t k = 0; k < K; ++k) {
        if (!has[k])
            continue;
        const Vec3 p{scale * order[k][0], scale * order[k][1], scale * order[k][2]};
        double hw = 0.0, hb = 0.0;
        const bool w = shroudReach(his, p, nrm[k], r2, hw);
        if (!shroudReach(Hb, p, nrm[k], r2, hb))
            hb = -kShroudMargin;
        push[k] = w ? std::min(kShroudPushMax, std::max(0.0, hw - hb)) : 0.0;
    }
    std::vector<std::vector<size_t>> nb(K);
    for (const auto& t : meshTris(sv)) {
        const size_t e[3][2] = {{t[0], t[1]}, {t[1], t[2]}, {t[2], t[0]}};
        for (const auto& xy : e) {
            const size_t kx = key.at(sv[xy[0]]->pos), ky = key.at(sv[xy[1]]->pos);
            if (std::find(nb[kx].begin(), nb[kx].end(), ky) == nb[kx].end())
                nb[kx].push_back(ky);
            if (std::find(nb[ky].begin(), nb[ky].end(), kx) == nb[ky].end())
                nb[ky].push_back(kx);
        }
    }
    for (int it = 0; it < kShroudSmooth; ++it) {
        std::vector<double> nu(K);
        for (size_t k = 0; k < K; ++k) {
            double s = 0.0;
            for (size_t q : nb[k])
                s = s + push[q];
            nu[k] = nb[k].empty() ? push[k] : std::max(push[k], s / static_cast<double>(nb[k].size()));
        }
        push = nu;
    }
    std::map<int, std::vector<std::pair<double, double>>> uv;
    std::map<int, std::vector<size_t>> col;
    std::map<int, Bytes> tmpl;
    std::map<int, size_t> at;
    for (int gi : sg) {
        uv[gi] = nmoUvs(her, gi);
        col[gi] = nmoColourOffsets(her, gi);
        tmpl[gi] = stripBlocks(her, gi).second.at(0);
        at[gi] = 0;
    }
    Nmo host(fileOf(src.ents(2), "nmo/mono_cloth.nmo"), true);
    sectionSymbolLocal(host);
    if (host.texNames() != std::vector<std::string>{kShroudTexture} || host.geos().size() != 1)
        fail("shroud host: not one mono_cloth geometry");
    const Bytes header = stripBlocks(her, g0).first;
    std::vector<Bytes> blocks;
    std::vector<size_t> counts;
    std::vector<LockVert> cur;
    int sub = -1, curG = -1;
    Vec3 lo{}, hi{};
    bool first = true;
    for (size_t i = 0; i <= sv.size(); ++i) {
        const Vert* v = i < sv.size() ? sv[i] : nullptr;
        if (!cur.empty() && (!v || v->sub != sub)) {
            blocks.push_back(encodeSub(tmpl.at(curG), cur));
            counts.push_back(cur.size());
            cur.clear();
        }
        if (!v)
            break;
        sub = v->sub;
        curG = v->geo;
        const size_t k = key.at(v->pos);
        const Vec3 d = has[k] ? nrm[k] : Vec3{0.0, 0.0, 0.0};
        LockVert lv;
        for (int c = 0; c < 3; ++c)
            lv.pos[c] = static_cast<double>(static_cast<float>(scale * order[k][c] + push[k] * d[c]));
        const size_t j = at[v->geo]++;
        lv.nrm = v->nrm;
        lv.s = static_cast<int16_t>(roundHalfEven(uv[v->geo].at(j).first * 4096.0));
        lv.t = static_cast<int16_t>(roundHalfEven(uv[v->geo].at(j).second * 4096.0));
        const size_t o = col[v->geo].at(j);
        need(her.rodata, o, 4);
        std::memcpy(lv.rgba, her.rodata.data() + o, 4);
        lv.infl = v->infl;
        lo = first ? lv.pos : vmin(lo, lv.pos);
        hi = first ? lv.pos : vmax(hi, lv.pos);
        first = false;
        cur.push_back(lv);
    }
    const uint32_t hs = host.table(0x50).first + 0x120 * host.geos()[0].surf;
    const uint32_t so = her.table(0x50).first + 0x120 * geos[g0].surf;
    Bytes rec = slice(her.rodata, so, so + 0x120);
    for (const auto ab : {std::make_pair(0u, 0x10u), std::make_pair(0x2Cu, 0x30u), std::make_pair(0x3Cu, 0x40u)})
        std::copy(host.rodata.begin() + hs + ab.first, host.rodata.begin() + hs + ab.second, rec.begin() + ab.first);
    need(host.rodata, hs, 0x120);
    std::copy(rec.begin(), rec.end(), host.rodata.begin() + hs);
    const uint32_t ge = host.table(0x60).first, he = her.table(0x60).first + 32 * g0;
    put32(host.rodata, ge + 12, u32(her.rodata, he + 12));
    rebuildStrip(host, 0, header, blocks, counts);
    const uint32_t strips = static_cast<uint32_t>(counts.size());
    setBounds(host, lo, hi, &strips);
    Nmo out(host.buildBytes(), true);
    sectionSymbolLocal(out);
    return out;
}

// cloth_nmo: GIRL_CLOTH's sheet with every vertex kClothLift along its bind +y (positions and bounds only).
constexpr double kClothLift = kShroudMargin;

Bytes clothNmo(Source& src) {
    Nmo n(fileOf(src.ents(2), "nmo/mono_cloth.nmo"), true);
    sectionSymbolLocal(n);
    for (const Vert& v : nmoVertices(n))
        writePos(n.rodata, v.posOff, {v.pos[0], v.pos[1] + kClothLift, v.pos[2]});
    const BBox b = blockBbox(n);
    setBounds(n, {b.lo[0], static_cast<double>(static_cast<float>(b.lo[1] + kClothLift)), b.lo[2]},
              {b.hi[0], static_cast<double>(static_cast<float>(b.hi[1] + kClothLift)), b.hi[2]}, nullptr);
    return n.buildBytes();
}

void hangArms(Nmo& nmo, const Skel& skPl, const Skel& skB, const std::vector<Vert>* verts = nullptr) {
    const int n = static_cast<int>(skPl.names.size());
    std::vector<int> root(n, -1);
    for (int i = 0; i < n; ++i) {
        int j = i;
        while (!skB.index.count(skPl.names[j]))
            j = skPl.parent[j];
        int r = i;
        while (r != j && skPl.parent[r] != j)
            r = skPl.parent[r];
        root[i] = j == i ? -1 : r;
    }
    auto farthest = [&](int of, const std::function<bool(int)>& rel) {
        int far = of;
        double fd = 0.0;
        for (int k = 0; k < n; ++k)
            if (rel(k)) {
                const Vec3 d = sub(skPl.pos[k], skPl.pos[of]);
                const double dd = dot(d, d);
                if (dd > fd) {
                    far = k;
                    fd = dd;
                }
            }
        return far;
    };
    auto below = [&](int k, int e) {
        while (k >= 0 && k != e)
            k = skPl.parent[k];
        return k == e;
    };
    std::vector<Pose> T;
    for (int i = 0; i < n; ++i) {
        const int r = root[i];
        if (r < 0) {
            T.push_back({eye(), {0, 0, 0}});
            continue;
        }
        const Vec3 Jr = skPl.pos[r];
        const Mat3 R1 =
            swing(sub(skPl.pos[farthest(r, [&](int k) { return root[k] == r; })], Jr), Vec3{0.0, -1.0, 0.0});
        const Vec3 t1 = sub(Jr, gemvC(R1, Jr));
        int e = -1;
        for (int k = 0; k < n && e < 0; ++k)
            if (skPl.parent[k] == r)
                e = k;
        if (e < 0 || !below(i, e)) {
            T.push_back({R1, t1});
            continue;
        }
        const Vec3 E = add(gemvC(R1, skPl.pos[e]), t1);
        const Vec3 d = gemvC(R1, sub(skPl.pos[farthest(e, [&](int k) { return below(k, e); })], skPl.pos[e]));
        const double side = Jr[0] > 0 ? 1.0 : -1.0;
        const Mat3 R2 = swing(d, Vec3{-side * kFoldAcross, 0.0, kFoldForward});
        T.push_back({gemm(R2, R1), add(gemvC(R2, t1), sub(E, gemvC(R2, E)))});
    }
    for (const Vert& v : verts ? *verts : nmoVertices(nmo)) {
        Vec3 x{0, 0, 0};
        for (const auto& bw : v.infl)
            x = add(x, mul(bw.second, add(gemvC(T.at(bw.first).R, v.pos), T.at(bw.first).t)));
        writePos(nmo.rodata, v.posOff, x);
        if (v.nrmKind) {
            Vec3 nn{0, 0, 0};
            for (const auto& bw : v.infl)
                nn = add(nn, mul(bw.second, gemvC(T.at(bw.first).R, v.nrm)));
            const double ln = std::max(norm(nn), 1e-12);
            writeNormal(nmo.rodata, v, {nn[0] / ln, nn[1] / ln, nn[2] / ln});
        }
    }
}

std::map<int, std::vector<std::pair<int, double>>> girlBMap(const Skel& skPl, const Skel& skB) {
    std::map<int, std::vector<std::pair<int, double>>> m;
    for (size_t i = 0; i < skPl.names.size(); ++i) {
        int j = static_cast<int>(i);
        while (!skB.index.count(skPl.names[j])) {
            j = skPl.parent[j];
            if (j < 0)
                fail("player bone has no ancestor in GIRL_B");
        }
        m[static_cast<int>(i)] = {{skB.at(skPl.names[j]), 1.0}};
    }
    return m;
}

std::set<int> usedBones(const BoneMap& m) {
    std::set<int> u;
    for (const auto& kv : m)
        for (const auto& d : kv.second)
            u.insert(d.first);
    return u;
}

// The scale every GIRL object carries at lc+0x90 where the game shows it (the tool's SCENE_SCALE).
constexpr double kGirlSceneScale = 0.8;

std::map<std::string, std::pair<int, Bytes>> convertGirlB(Source& src, const Recipe& rc, Output& out) {
    const Entries& pe = src.ents(rc.skelGroup);
    const Skel skPl(fileOf(pe, "skel/player_A.skb")), skPlh(fileOf(pe, "skel/player_A_head.skb"));
    const Bytes bskb = fileOf(src.ents(rc.girlBGroups[0]), "skel/girl_B.skb");
    const Skel skB(bskb);
    const double ratio = skPl.stature() / skB.stature();
    const double meshS = 1.0 / kGirlSceneScale, skelS = ratio / kGirlSceneScale;
    const BoneMap bmap = girlBMap(skPl, skB);
    const std::set<int> used = usedBones(bmap);
    std::vector<Vec3> srcPos, dstPos;
    for (const Vec3& p : skPl.pos)
        srcPos.push_back(mul(meshS, p));
    for (const Vec3& p : skB.pos)
        dstPos.push_back(mul(skelS, p));
    const Warp warp = boneWarp(srcPos, skPl, skB, &dstPos, &used);
    const Nmo plain(fileOf(src.ents(rc.bodyGroups[0]), "nmo/player_A.nmo"), true);
    Nmo body = withMesh(plain, tabardNmo(src, skPl, positions(plain)));
    hangArms(body, skPl, skB);
    rewriteVertices(body, nmoVertices(body), meshS, bmap, warp, static_cast<int>(skB.names.size()));
    Nmo head(fileOf(src.ents(rc.headGroups[0]), "nmo/player_A_head.nmo"), true);
    const int kao = skPl.at("KAO"), kb = skB.at("KAO");
    if (norm(skPlh.pos[skPlh.at("KAO")]) > 1e-6)
        fail("player head KAO is not at the origin");
    for (const Vert& v : nmoVertices(head)) {
        writePos(head.rodata, v.posOff, add(qapply(skPl.wq[kao], v.pos), skPl.pos[kao]));
        if (v.nrmKind)
            writeNormal(head.rodata, v, qapply(skPl.wq[kao], v.nrm));
    }
    BoneMap hmap;
    for (size_t i = 0; i < skPlh.names.size(); ++i)
        hmap[static_cast<int>(i)] = {{kb, 1.0}};
    rewriteVertices(head, nmoVertices(head), meshS, hmap, warp, static_cast<int>(skB.names.size()));
    Nmo merged = withMesh(body, head);
    merged = withMesh(merged,
                      shroudNmo(src, fileOf(src.ents(rc.girlBGroups[0]), "nmo/girl_B.nmo"), skelS, positions(merged)));
    Vec3 lo, hi;
    pointsMinMax(nmoVertices(merged), lo, hi);
    setBounds(merged, lo, hi, nullptr);
    const Bytes data = merged.buildBytes();
    // GIRL_B_SHADOW is one .nso: his body hull as his body above, then his head hull as his head.
    Nmo hullB(fileOf(src.ents(rc.skelGroup), kPlayerHulls[0][0]), false);
    {
        const std::vector<Vert> vs = nsoVertices(hullB);
        hangArms(hullB, skPl, skB, &vs);
    }
    rewriteVertices(hullB, nsoVertices(hullB), meshS, bmap, warp, static_cast<int>(skB.names.size()));
    Nmo hullH(fileOf(src.ents(rc.headGroups[0]), kPlayerHulls[1][0]), false);
    for (const Vert& v : nsoVertices(hullH))
        writePos(hullH.rodata, v.posOff, add(qapply(skPl.wq[kao], v.pos), skPl.pos[kao]));
    rewriteVertices(hullH, nsoVertices(hullH), meshS, hmap, warp, static_cast<int>(skB.names.size()));
    const Bytes hull = nsoConcat(hullB, hullH).buildBytes();
    Entries all;
    for (const auto& gn : {std::make_pair(rc.bodyGroups[0], std::string("texseg_player_A")),
                           std::make_pair(rc.headGroups[0], std::string("texseg_player_A_head"))})
        for (const Entry& t : texsegClosure(src.ents(gn.first), gn.second).second)
            all.push_back(t);
    for (const Entry& t : tabardTextures(src))
        all.push_back(t);
    for (const Entry& e : src.ents(rc.girlBGroups[0]))
        if (e.type == 1 && e.name() == std::string("tex_") + kShroudTexture)
            all.push_back(e);
    Entries tex;
    std::set<uint32_t> seen;
    for (const Entry& t : all)
        if (!seen.count(t.hash)) {
            seen.insert(t.hash);
            tex.push_back(t);
        }
    const Entry* ts = nullptr;
    for (const Entry& e : src.ents(rc.girlBGroups[0]))
        if (e.type == 2 && e.name() == "texseg_girl_B") {
            ts = &e;
            break;
        }
    if (!ts)
        fail("texseg_girl_B not found");
    std::vector<uint32_t> hashes;
    for (const Entry& t : tex)
        hashes.push_back(t.hash);
    const Bytes texseg = texsegBuild(ts->xff, hashes);
    FileMap files{{"nmo/girl_B.nmo", data}, {kGirlBHull, hull}};
    if (skelS != 1.0)
        files["skel/girl_B.skb"] = scaleSkb(bskb, skelS);
    std::map<std::string, std::pair<int, Bytes>> blobs;
    for (int g : rc.girlBGroups) {
        const Bytes blob = rebuildAltarGroup(src.blob(g), files, {{"texseg_girl_B", texseg}}, tex);
        out.files[groupFile(g)] = blob;
        blobs[groupFile(g)] = {g, blob};
    }
    return blobs;
}

// convert_altar's (files, texsegs, tex), which the ending's GIRL takes too.
struct AltarParts {
    FileMap files;
    std::map<std::string, Bytes> texsegs;
    Entries tex;
};

std::vector<std::string> convertAltar(Source& src, const Recipe& rc, Output& out,
                                      const std::map<std::string, std::pair<int, Bytes>>& prior, AltarParts& parts) {
    const Entries ae = parseGroup(src.texBlob(rc.altarTex, 1));
    const Entries& pe = src.ents(rc.skelGroup);
    const Skel skPl(fileOf(pe, "skel/player_A.skb")), skPlh(fileOf(pe, "skel/player_A_head.skb"));
    const std::vector<std::string> skbPaths{"skel/girl_A.skb", "skel/girl_A_head.skb", "skel/girl_A_hair.skb"};
    FileMap skb;
    for (const std::string& p : skbPaths)
        skb[p] = fileOf(ae, p);
    const Skel skG(skb["skel/girl_A.skb"]), skGh(skb["skel/girl_A_head.skb"]), skGhair(skb["skel/girl_A_hair.skb"]);
    const double ratio = skPl.stature() / skG.stature();
    const double meshS = 1.0 / kGirlSceneScale, skelS = ratio / kGirlSceneScale;
    checkKaoIdentity(skPlh);
    checkKaoIdentity(skGh);
    checkKaoIdentity(skGhair);
    const BoneMap bmap = reverseBoneMap(rc.boneMap, skPl, skG, "body");
    const std::set<int> used = usedBones(bmap);
    std::vector<Vec3> srcPos, dstPos, ghPos;
    for (const Vec3& p : skPl.pos)
        srcPos.push_back(mul(meshS, p));
    for (const Vec3& p : skG.pos)
        dstPos.push_back(mul(skelS, p));
    const Warp warp = boneWarp(srcPos, skPl, skG, &dstPos, &used);
    const Nmo plain(fileOf(src.ents(rc.bodyGroups[0]), "nmo/player_A.nmo"), true);
    Nmo body = withMesh(plain, tabardNmo(src, skPl, positions(plain)));
    rewriteVertices(body, nmoVertices(body), meshS, bmap, warp, static_cast<int>(skG.names.size()));
    Vec3 lo, hi;
    pointsMinMax(nmoVertices(body), lo, hi);
    setBounds(body, lo, hi, nullptr);
    const Bytes bodyData = body.buildBytes();

    const BoneMap hmap = reverseBoneMap(rc.boneMap, skPlh, skGh, "head");
    Nmo head(fileOf(src.ents(rc.headGroups[0]), "nmo/player_A_head.nmo"), true);
    const BBox hb = blockBbox(head);
    const Mat3 turn = headTurn(skG, skPl);
    rewriteVertices(head, nmoVertices(head), meshS, hmap, turnWarp(turn), static_cast<int>(skGh.names.size()));
    const auto bounds = turnBounds(turn, mul(meshS, hb.lo), mul(meshS, hb.hi));
    setBounds(head, bounds.first, bounds.second, nullptr);
    const Bytes headData = head.buildBytes();
    for (const Vec3& p : skGh.pos)
        ghPos.push_back(mul(skelS, p));
    ClsStats hcst, acst;
    const Bytes hcls = transferCls(fileOf(src.ents(rc.headGroups[0]), "cloth/player_A_head.cls"), skPlh, skGh, ghPos,
                                   meshS, hmap, hcst, &turn, meshS * kGirlSceneScale);

    const int kao = skGhair.at("KAO");
    Nmo hair(fileOf(ae, "nmo/girl_A_hair.nmo"), true);
    BoneMap all;
    for (size_t i = 0; i < skGhair.names.size(); ++i)
        all[static_cast<int>(i)] = {{kao, 1.0}};
    Warp collapse;
    collapse.kind = Warp::Collapse;
    rewriteVertices(hair, nmoVertices(hair), 1.0, all, collapse, static_cast<int>(skGhair.names.size()));
    setBounds(hair, {-1e-3, -1e-3, -1e-3}, {1e-3, 1e-3, 1e-3}, nullptr);
    const Bytes hairData = hair.buildBytes();
    const Bytes acls = collapseCls(fileOf(ae, "cloth/girl_A_hair.cls"), kao, acst);

    FileMap files{{"nmo/girl_A.nmo", bodyData},
                  {"nmo/girl_A_head.nmo", headData},
                  {"nmo/girl_A_hair.nmo", hairData},
                  {"cloth/girl_A_head.cls", hcls},
                  {"cloth/girl_A_hair.cls", acls},
                  {kPlayerHulls[0][1],
                   hullNso(fileOf(pe, kPlayerHulls[0][0]), meshS, bmap, warp, static_cast<int>(skG.names.size()))},
                  {kPlayerHulls[1][1], hullNso(fileOf(src.ents(rc.headGroups[0]), kPlayerHulls[1][0]), meshS, hmap,
                                               turnWarp(turn), static_cast<int>(skGh.names.size()))}};
    if (skelS != 1.0)
        for (const auto& kv : skb)
            files[kv.first] = scaleSkb(kv.second, skelS);
    std::map<std::string, Bytes> texsegs;
    Entries tex;
    const std::tuple<const char*, int, const char*> altarTexsegs[2] = {
        {"texseg_girl_A", rc.bodyGroups[0], "texseg_player_A"},
        {"texseg_girl_A_head", rc.headGroups[0], "texseg_player_A_head"}};
    for (const auto& t : altarTexsegs) {
        const auto cl = texsegClosure(src.ents(std::get<1>(t)), std::get<2>(t));
        Entries tx = cl.second;
        if (std::get<1>(t) == rc.bodyGroups[0]) {
            std::set<uint32_t> had;
            for (const Entry& e : tx)
                had.insert(e.hash);
            for (const Entry& e : tabardTextures(src))
                if (!had.count(e.hash))
                    tx.push_back(e);
            std::vector<uint32_t> hashes;
            for (const Entry& e : tx)
                hashes.push_back(e.hash);
            texsegs[std::get<0>(t)] = texsegBuild(cl.first.xff, hashes);
        } else
            texsegs[std::get<0>(t)] = cl.first.xff;
        tex.insert(tex.end(), tx.begin(), tx.end());
    }
    std::vector<std::string> lines;
    struct Target {
        std::string key, fn;
        bool tex;
        int g;
    };
    std::vector<Target> targets;
    for (int g : rc.altarGroups)
        targets.push_back({std::to_string(g), groupFile(g), false, g});
    for (int l = 1; l <= 5; ++l) {
        char fn[32];
        std::snprintf(fn, sizeof fn, "t%04d_%d.bin", rc.altarTex, l);
        targets.push_back({"tex " + std::to_string(rc.altarTex) + "." + std::to_string(l), fn, true, l});
    }
    const Bytes cloth = clothNmo(src);
    for (const Target& t : targets) {
        const auto pit = prior.find(t.fn);
        const Bytes& orig = t.tex ? src.texBlob(rc.altarTex, t.g) : src.blob(t.g);
        out.files[t.fn] = rebuildAltarGroup(pit != prior.end() ? pit->second.second : orig, files, texsegs, tex);
        if (!t.tex && t.g == 2)
            out.files[t.fn] = replaceSubs(out.files[t.fn], {{"nmo/mono_cloth.nmo", cloth}});
        lines.push_back(t.key + " = " + t.fn);
    }
    parts = {files, texsegs, tex};
    return lines;
}

// ending_mantle: Wander's mantle as cloth on the ending's GIRL. The empty clothModelRef (+0x18) of GIRL_A_END
// (groups 5, 6, 136, 137) and GIRL_A_END3 (tex 2, demo_end3) takes a copy of PLAYER_A_MANTLE (callbacks kept), its
// .cls anchors moved onto the warped body and its grids' surfaces onto the mantle's in a body NMO that merges the
// shoulder piece as it is (no baked grids).
const char* const kMantleCloth = "GIRL_A_MANTLE";
const char* const kMantleClothPath = "cloth/girl_A_mantle.cls";
const std::set<std::string> kMantleOwners{"GIRL_A_END", "GIRL_A_END3"};
constexpr uint32_t kCharDefSize = 360, kCharDefCloth = 0x18;
const std::vector<uint32_t> kCharDefRefs{12,  16,  20,  24,  28,  32,  36,  40,  44,  48,  52,  176, 200, 208,
                                         216, 220, 224, 228, 232, 236, 240, 244, 248, 260, 268, 272, 276, 280,
                                         296, 300, 304, 308, 316, 320, 324, 328, 332, 336, 344, 356};

std::function<Bytes(const Bytes&)> endingMantle(Source& src, const Recipe& rc) {
    const Entries ae = parseGroup(src.texBlob(rc.altarTex, 1));
    const Skel skPl(fileOf(src.ents(rc.skelGroup), "skel/player_A.skb")), skG(fileOf(ae, "skel/girl_A.skb"));
    const double ratio = skPl.stature() / skG.stature();
    const double meshS = 1.0 / kGirlSceneScale, skelS = ratio / kGirlSceneScale;
    const BoneMap bmap = reverseBoneMap(rc.boneMap, skPl, skG, "body");
    const std::set<int> used = usedBones(bmap);
    std::vector<Vec3> srcPos, dstPos;
    for (const Vec3& p : skPl.pos)
        srcPos.push_back(mul(meshS, p));
    for (const Vec3& p : skG.pos)
        dstPos.push_back(mul(skelS, p));
    const Warp warp = boneWarp(srcPos, skPl, skG, &dstPos, &used);
    const Nmo plain(fileOf(src.ents(rc.bodyGroups[0]), "nmo/player_A.nmo"), true);
    const uint32_t nsurf = plain.table(0x50).second;
    Nmo body = withMesh(plain, Nmo(fileOf(src.ents(kTabardGroup), "nmo/player_A_mantle.nmo"), true));
    rewriteVertices(body, nmoVertices(body), meshS, bmap, warp, static_cast<int>(skG.names.size()));
    Vec3 lo, hi;
    pointsMinMax(nmoVertices(body), lo, hi);
    setBounds(body, lo, hi, nullptr);
    const Bytes bodyData = body.buildBytes();

    ClsStats cst;
    Bytes cls = clsWalk(
        fileOf(src.ents(kTabardGroup), "cloth/player_A_mantle.cls"), scaleRow(meshS * kGirlSceneScale),
        [&](Bytes& rd, size_t a, int) {
            const int b = i32(rd, a);
            const int d = bmap.at(b).at(0).first;
            const double vx = f32(rd, a + 16), vy = f32(rd, a + 20), vz = f32(rd, a + 24), vw = f32(rd, a + 28);
            put32(rd, a, static_cast<uint32_t>(d));
            if (std::fabs(vw) < 1e-12) {
                putf(rd, a + 16, vx * meshS);
                putf(rd, a + 20, vy * meshS);
                putf(rd, a + 24, vz * meshS);
                return;
            }
            const Mat3 Rs = boneFrame(skPl, b), Rd = boneFrame(skG, d);
            const Vec3 p = gemvF(Rs, Vec3{vx / vw, vy / vw, vz / vw});
            Vec3 q;
            Mat3 L;
            warp.apply(mul(meshS, add(p, skPl.pos[b])), {{d, 1.0}}, q, L);
            const Vec3 loc = gemvC(transpose(Rd), sub(q, dstPos[d]));
            putf(rd, a + 16, loc[0] * vw);
            putf(rd, a + 20, loc[1] * vw);
            putf(rd, a + 24, loc[2] * vw);
        },
        cst);
    const uint32_t s1 = decode(cls).secs.at(1)[7], e = words(cls, 0, 28)[4];
    for (int i = 0; i < cst.grids; ++i) {
        const size_t o = s1 + e + 0x34 * static_cast<uint32_t>(i) + 0x2C;
        put32(cls, o, u32(cls, o) + nsurf);
    }

    std::vector<const Entry*> tmpl;
    for (const Entry& t : src.ents(kTabardGroup))
        if (t.type == kClothobjType)
            tmpl.push_back(&t);
    if (tmpl.size() != 1)
        fail("group 102: not one clothobj def");
    auto rn = renameDef(tmpl[0]->xff, kMantleCloth);
    Bytes x = rn.first;
    const uint32_t h = rn.second;
    const std::string old = rstripNul(tmpl[0]->pl.subs.at(0).path);
    Bytes oldz = bytesOf(old);
    oldz.push_back(0);
    size_t count = 0, at = 0;
    for (size_t i = 0; i + oldz.size() <= x.size(); ++i)
        if (std::equal(oldz.begin(), oldz.end(), x.begin() + i)) {
            if (!count)
                at = i;
            ++count;
            i += oldz.size() - 1;
        }
    const std::string newPath = kMantleClothPath;
    if (newPath.size() > old.size() || count != 1)
        fail("clothobj template path");
    for (size_t k = 0; k < oldz.size(); ++k)
        x[at + k] = k < newPath.size() ? static_cast<uint8_t>(newPath[k]) : 0;
    Sub sub = tmpl[0]->pl.subs.at(0);
    sub.path = bytesOf(newPath);
    sub.path.push_back(0);
    sub.data = cls;
    Entry cloth;
    cloth.type = kClothobjType;
    cloth.hash = h;
    cloth.nameRaw = bytesOf(kMantleCloth);
    cloth.nameRaw.push_back(0);
    cloth.xff = x;
    cloth.hasPl = true;
    cloth.pl.name = cloth.nameRaw;
    cloth.pl.subs = {sub};

    return [bodyData, cloth, h](const Bytes& blob) {
        const Bytes rb = replaceSubs(blob, {{"nmo/girl_A_glow.nmo", bodyData}});
        Entries ents = parseGroup(rb);
        std::vector<size_t> own;
        for (size_t k = 0; k < ents.size(); ++k)
            if (ents[k].type == 100 && kMantleOwners.count(ents[k].name()))
                own.push_back(k);
        if (own.empty())
            return rb;
        for (const Entry& t : ents)
            if (t.hash == h)
                fail("the ending's mantle cloth hash already in the group");
        if (own.size() != 1)
            fail("not one GIRL_A_END / GIRL_A_END3 def");
        ents[own[0]].xff =
            editDefSetRef(ents[own[0]].xff, kCharDefSize, kCharDefRefs, 0, kCharDefCloth, h, kClothobjType, 0);
        ents.insert(ents.begin() + static_cast<std::ptrdiff_t>(own[0]), cloth);
        return writeGroup(ents);
    };
}

// convert_ending_girl: Wander in GIRL_GLOW's place (groups 5, 6, 136, 137, tex 2), as on the altar; the glow
// hair and its cloth collapse onto KAO, no glow shell.
std::vector<std::string> convertEndingGirl(Source& src, const Recipe& rc, Output& out, const AltarParts& altar) {
    static const int kGirlGroups[4] = {5, 6, 136, 137};
    constexpr int kGirlTex = 2;
    const Entries& ae = src.ents(kGirlGroups[0]);
    const Skel skGhair(fileOf(ae, "skel/girl_A_hair.skb"));
    const int kao = skGhair.at("KAO");
    Nmo hair(fileOf(ae, "nmo/girl_A_hair_glow.nmo"), true);
    BoneMap all;
    for (size_t i = 0; i < skGhair.names.size(); ++i)
        all[static_cast<int>(i)] = {{kao, 1.0}};
    Warp collapse;
    collapse.kind = Warp::Collapse;
    rewriteVertices(hair, nmoVertices(hair), 1.0, all, collapse, static_cast<int>(skGhair.names.size()));
    setBounds(hair, {-1e-3, -1e-3, -1e-3}, {1e-3, 1e-3, 1e-3}, nullptr);
    ClsStats st;
    FileMap files{{"nmo/girl_A_glow.nmo", altar.files.at("nmo/girl_A.nmo")},
                  {"nmo/girl_A_head_glow.nmo", altar.files.at("nmo/girl_A_head.nmo")},
                  {"cloth/girl_A_head_glow.cls", altar.files.at("cloth/girl_A_head.cls")},
                  {"nmo/girl_A_hair_glow.nmo", hair.buildBytes()},
                  {"cloth/girl_A_hair_glow.cls", collapseCls(fileOf(ae, "cloth/girl_A_hair_glow.cls"), kao, st)}};
    for (const auto& kv : altar.files)
        if (startsWith(kv.first, "skel/") || startsWith(kv.first, "nso/"))
            files[kv.first] = kv.second;
    const std::map<std::string, Bytes> texsegs{{"texseg_girl_A_glow", altar.texsegs.at("texseg_girl_A")},
                                               {"texseg_girl_A_head_glow", altar.texsegs.at("texseg_girl_A_head")}};
    std::vector<std::string> lines;
    const auto mantle = endingMantle(src, rc);
    auto one = [&](const std::string& key, const std::string& fn, const Bytes& orig) {
        const auto it = out.files.find(fn);
        const bool had = it != out.files.end();
        const Bytes blob = mantle(rebuildAltarGroup(had ? it->second : orig, files, texsegs, altar.tex));
        out.files[fn] = blob;
        if (!had)
            lines.push_back(key + " = " + fn);
    };
    for (int g : kGirlGroups)
        one(std::to_string(g), groupFile(g), src.blob(g));
    for (int l = 1; l <= 5; ++l) {
        char fn[32];
        std::snprintf(fn, sizeof fn, "t%04d_%d.bin", kGirlTex, l);
        one("tex " + std::to_string(kGirlTex) + "." + std::to_string(l), fn, src.texBlob(kGirlTex, l));
    }
    return lines;
}

std::vector<std::string> dropAccessories(Source& src, const Recipe& rc, Output& out, const FileMap& skelFiles,
                                         const FileMap& hulls) {
    const Skel sk(fileOf(src.ents(rc.skelGroup), "skel/player_A.skb"));
    std::vector<std::string> lines;
    struct Job {
        int g;
        std::vector<std::string> paths;
    };
    std::vector<Job> jobs{{rc.skelGroup, {"nmo/fringe.nmo"}},
                          {102, {"nmo/player_A_mantle.nmo", "cloth/player_A_mantle.cls"}},
                          {112, {"nmo/player_A_mantle_LV1.nmo", "cloth/player_A_mantle_LV1.cls"}},
                          {113, {"nmo/player_A_mantle_LV4.nmo", "cloth/player_A_mantle_LV4.cls"}},
                          {114, {"nmo/player_A_mantle_LV8.nmo", "cloth/player_A_mantle_LV8.cls"}},
                          {115, {"nmo/player_A_mantle_LV12.nmo", "cloth/player_A_mantle_LV12.cls"}},
                          {120, {"nmo/player_A_shaman_mantle.nmo", "cloth/player_A_shaman_mantle.cls"}},
                          {121, {"nmo/player_A_guard_A_mantle.nmo", "cloth/player_A_guard_A_mantle.cls"}}};
    for (const Job& j : jobs) {
        FileMap files;
        for (const std::string& p : j.paths) {
            const Bytes& d = fileOf(src.ents(j.g), p);
            if (endsWith(p, ".nmo"))
                collapseNmo(d, files[p]);
            else {
                ClsStats st;
                files[p] = collapseCls(d, sk.at("MUNE"), st);
            }
        }
        if (j.g == rc.skelGroup && !hulls.empty())
            files[kPlayerHulls[0][0]] = hulls.at(kPlayerHulls[0][0]);
        Bytes blob = replaceSubs(src.blob(j.g), files);
        if (j.g == rc.skelGroup && !skelFiles.empty()) {
            size_t n = 0;
            blob = replaceSkel(blob, skelFiles, n);
            if (n != skelFiles.size())
                fail("group 99: skeleton files not all replaced");
        }
        out.files[groupFile(j.g)] = blob;
        lines.push_back(std::to_string(j.g) + " = " + groupFile(j.g));
    }
    return lines;
}

// convert_voice: each language's copy of tex group 0 with its com_v.bd bytes patched in place. A disc
// whose bank the patch was not made from, or no patch, keeps Wander's voice: nothing written, logged once.
std::vector<std::string> convertVoice(Source& src, const Recipe& rc, Output& out, const LogFn& log) {
    if (rc.voicePatch.empty())
        return {};
    std::ifstream f(rc.voicePatch, std::ios::binary);
    const Bytes patch((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::string why = f.bad() || patch.empty() ? "no " + rc.voicePatch.filename().string() : std::string();
    std::vector<std::pair<std::string, Bytes>> blobs;
    Bytes bd;
    for (int l = 1; l <= 5 && why.empty(); ++l) {
        Bytes blob = src.texBlob(kVoiceTex, l);
        size_t at = 0, n = 0;
        if (!groupSubFileRange(blob.data(), blob.size(), kVoiceFile, at, n)) {
            why = std::string("tex ") + std::to_string(kVoiceTex) + "." + std::to_string(l) + " has no " + kVoiceFile;
            break;
        }
        why = voicePatchApply(patch, blob.data() + at, n, bd);
        if (!why.empty() || bd.size() != n) {
            why = why.empty() ? "the patched bank changes its size" : why;
            break;
        }
        std::memcpy(blob.data() + at, bd.data(), n);
        char fn[32];
        std::snprintf(fn, sizeof fn, "t%04d_%d.bin", kVoiceTex, l);
        blobs.push_back({fn, std::move(blob)});
    }
    if (!why.empty()) {
        log("voice: Wander's kept: " + why);
        std::fprintf(stderr, "[character] %s: Wander's voice kept: %s\n", rc.name.c_str(), why.c_str());
        std::fflush(stderr);
        return {};
    }
    std::vector<std::string> lines;
    for (int l = 1; l <= 5; ++l) {
        const auto& b = blobs[l - 1];
        out.files[b.first] = b.second;
        lines.push_back("tex " + std::to_string(kVoiceTex) + "." + std::to_string(l) + " = " + b.first);
    }
    log("voice: " + std::string(kVoiceFile) + " patched in tex " + std::to_string(kVoiceTex) + ", 5 languages");
    return lines;
}

// ------------------------------------------------------------------------- curse (convert_character_to_player.py)

using Rgba = std::array<int, 4>;

// The CURSE_SOURCE table: her texture -> (his texture of the same material, cap the ratio at 1).
const std::map<std::string, std::pair<std::string, bool>>& curseSource() {
    static const std::map<std::string, std::pair<std::string, bool>> m{
        {"mono_wear_top", {"wanda_wear", true}},      {"mono_wear_skirt", {"wanda_wear", true}},
        {"mono_wear_sode", {"wanda_wear", true}},     {"icog_fuku22", {"wanda_wear", true}},
        {"mono_face_mip", {"wanda_hand", false}},     {"icog_hada_red", {"wanda_hand", false}},
        {"icog_hada_red2", {"wanda_hand", false}},    {"icog_facft05_36", {"wanda_hand", false}},
        {"mono_hair_all", {"p_hair_all", true}},      {"mono_hair_hane", {"p_hair_all", true}},
        {"mono_hair_front_mip", {"p_hair_all", true}}};
    return m;
}

// CURSE_WANDER: level -> (body group, head group) of Wander's textures.
std::vector<int> curseWander(const std::string& level) {
    static const std::map<std::string, std::vector<int>> m{{"LV0", {100, 101}},  {"LV1", {104, 108}},
                                                           {"LV4", {105, 109}},  {"LV8", {106, 110}},
                                                           {"LV12", {107, 111}}, {"LV16", {5, 5}}};
    return m.at(level);
}

uint32_t addr4(uint32_t x, uint32_t y, uint32_t bw) {
    return ::manager::gs_swizzle::pixelAddress4(x, y, bw);
}
uint32_t addr32(uint32_t x, uint32_t y, uint32_t bw) {
    return ::manager::gs_swizzle::pixelAddress32(x, y, bw);
}

// nto_layout
struct NtoLayout {
    size_t pix = 0, clut = 0;
    uint32_t w = 0, h = 0, levels = 0, flags = 0;
};
NtoLayout ntoLayout(const Bytes& d) {
    static const char kMagic[] = "NTO2";
    const auto it = std::search(d.begin(), d.end(), kMagic, kMagic + 4);
    if (it == d.end())
        fail("no NTO2 header");
    const size_t p = it - d.begin();
    const uint32_t pix = u32(d, p + 0x14), clut = u32(d, p + 0x18), gs = u32(d, p + 0x1C);
    if ((gs & 0xFF) != 0x14)
        fail("NTO psm " + hex8(gs & 0xFF) + ", only PSMT4");
    NtoLayout L;
    L.w = 1u << ((gs >> 16) & 0xF);
    L.h = 1u << ((gs >> 20) & 0xF);
    L.levels = std::max(1u, (gs >> 12) & 0xF);
    size_t total = 0;
    for (uint32_t k = 0; k < L.levels; ++k)
        total += static_cast<size_t>(L.w >> k) * (L.h >> k) / 2;
    if (p + clut + 64 > d.size() || pix + total > clut)
        fail("NTO levels overrun the CLUT");
    L.pix = p + pix;
    L.clut = p + clut;
    L.flags = (gs >> 24) & 0xFF;
    return L;
}

// _level_at
void levelAt(const NtoLayout& L, uint32_t k, uint32_t& w, uint32_t& h, size_t& o) {
    w = L.w >> k;
    h = L.h >> k;
    o = L.pix;
    for (uint32_t j = 0; j < k; ++j)
        o += static_cast<size_t>(L.w >> j) * (L.h >> j) / 2;
}

// _upload_rect
void uploadRect(uint32_t w, uint32_t h, uint32_t& rrw, uint32_t& dbw, size_t& nv) {
    rrw = w / 2;
    dbw = std::max(1u, rrw / 64);
    const uint32_t rrh = (w * h / 8 + rrw - 1) / rrw;
    nv = static_cast<size_t>((rrh + 31) / 32) * dbw * 2048;
}

// nto_indices
std::vector<int> ntoIndices(const Bytes& d, const NtoLayout& L, uint32_t k) {
    uint32_t w, h;
    size_t o;
    levelAt(L, k, w, h, o);
    std::vector<int> out(static_cast<size_t>(w) * h);
    if (!((L.flags >> k) & 1)) {
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = (d[o + (i >> 1)] >> (4 * (i & 1))) & 15;
        return out;
    }
    uint32_t rrw, dbw;
    size_t nv;
    uploadRect(w, h, rrw, dbw, nv);
    Bytes vram(4 * nv, 0);
    for (uint32_t i = 0; i < w * h / 8; ++i) {
        const size_t a = static_cast<size_t>(addr32(i % rrw, i / rrw, dbw)) * 4;
        if (a + 4 > vram.size())
            fail("swizzled level past its VRAM rect");
        std::memcpy(vram.data() + a, d.data() + o + 4 * i, 4);
    }
    const uint32_t bw = std::max(1u, w / 128);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t a = addr4(x, y, bw);
            out[static_cast<size_t>(y) * w + x] = (vram.at(a >> 1) >> (4 * (a & 1))) & 15;
        }
    return out;
}

// nto_put_indices
void ntoPutIndices(Bytes& d, const NtoLayout& L, uint32_t k, const std::vector<int>& idx) {
    uint32_t w, h;
    size_t o;
    levelAt(L, k, w, h, o);
    const size_t n = static_cast<size_t>(w) * h / 2;
    if (!((L.flags >> k) & 1)) {
        Bytes out(n, 0);
        for (size_t i = 0; i < idx.size(); ++i)
            out[i >> 1] = static_cast<uint8_t>(out[i >> 1] | (idx[i] << (4 * (i & 1))));
        std::copy(out.begin(), out.end(), d.begin() + o);
        return;
    }
    uint32_t rrw, dbw;
    size_t nv;
    uploadRect(w, h, rrw, dbw, nv);
    Bytes vram(4 * nv, 0);
    const uint32_t bw = std::max(1u, w / 128);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t a = addr4(x, y, bw);
            vram.at(a >> 1) =
                static_cast<uint8_t>(vram[a >> 1] | (idx[static_cast<size_t>(y) * w + x] << (4 * (a & 1))));
        }
    for (size_t i = 0; i < n / 4; ++i) {
        const size_t a =
            static_cast<size_t>(addr32(static_cast<uint32_t>(i % rrw), static_cast<uint32_t>(i / rrw), dbw)) * 4;
        if (a + 4 > vram.size())
            fail("swizzled level past its VRAM rect");
        std::memcpy(d.data() + o + 4 * i, vram.data() + a, 4);
    }
}

// nto_rgba
std::vector<Rgba> ntoRgba(const Bytes& d, uint32_t& w, uint32_t& h) {
    const NtoLayout L = ntoLayout(d);
    std::array<Rgba, 16> pal;
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 4; ++c)
            pal[i][c] = d[L.clut + 4 * i + c];
    std::vector<Rgba> out;
    for (int i : ntoIndices(d, L, 0))
        out.push_back(pal[i]);
    w = L.w;
    h = L.h;
    return out;
}

// median_cut16
std::array<Rgba, 16> medianCut16(const std::vector<Rgba>& px) {
    std::vector<std::vector<size_t>> boxes(1);
    for (size_t i = 0; i < px.size(); ++i)
        boxes[0].push_back(i);
    while (boxes.size() < 16) {
        int bestR = 0, bestC = 0;
        size_t bestB = 0;
        bool found = false;
        for (size_t bi = 0; bi < boxes.size(); ++bi)
            for (int c = 0; c < 4; ++c) {
                int lo = 1 << 30, hi = -1;
                for (size_t i : boxes[bi]) {
                    lo = std::min(lo, px[i][c]);
                    hi = std::max(hi, px[i][c]);
                }
                const int r = hi - lo;
                if (r > 0 && (!found || r > bestR)) {
                    found = true;
                    bestR = r;
                    bestB = bi;
                    bestC = c;
                }
            }
        if (!found)
            break;
        std::vector<size_t> b = boxes[bestB];
        std::sort(b.begin(), b.end(), [&](size_t a, size_t z) {
            return px[a][bestC] != px[z][bestC] ? px[a][bestC] < px[z][bestC] : a < z;
        });
        size_t m = b.size() / 2;
        while (m < b.size() && px[b[m]][bestC] == px[b[m - 1]][bestC])
            ++m;
        if (m == b.size()) {
            m = b.size() / 2;
            while (px[b[m]][bestC] == px[b[m - 1]][bestC])
                --m;
        }
        boxes[bestB].assign(b.begin(), b.begin() + m);
        boxes.emplace_back(b.begin() + m, b.end());
    }
    std::array<Rgba, 16> pal{};
    for (size_t k = 0; k < boxes.size(); ++k) {
        const int64_t n = static_cast<int64_t>(boxes[k].size());
        for (int c = 0; c < 4; ++c) {
            int64_t s = 0;
            for (size_t i : boxes[k])
                s += px[i][c];
            pal[k][c] = static_cast<int>((2 * s + n) / (2 * n));
        }
    }
    return pal;
}

// nearest16
std::vector<int> nearest16(const std::vector<Rgba>& px, const std::array<Rgba, 16>& pal) {
    std::map<Rgba, int> memo;
    std::vector<int> out;
    out.reserve(px.size());
    for (const Rgba& p : px) {
        auto it = memo.find(p);
        if (it == memo.end()) {
            int best = 0;
            int64_t bd = -1;
            for (int j = 0; j < 16; ++j) {
                int64_t dd = 0;
                for (int c = 0; c < 4; ++c)
                    dd += static_cast<int64_t>(p[c] - pal[j][c]) * (p[c] - pal[j][c]);
                if (bd < 0 || dd < bd) {
                    bd = dd;
                    best = j;
                }
            }
            it = memo.emplace(p, best).first;
        }
        out.push_back(it->second);
    }
    return out;
}

// curse_ratio: per texel and RGB channel (num, den)
struct Ratio {
    std::vector<std::array<std::array<int64_t, 2>, 3>> nd;
    uint32_t w = 0, h = 0;
};
Ratio curseRatio(const std::vector<Rgba>& his0, const std::vector<Rgba>& hisk, uint32_t w, uint32_t h, bool cap) {
    Ratio r;
    r.w = w;
    r.h = h;
    r.nd.resize(static_cast<size_t>(w) * h);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            auto& nd = r.nd[static_cast<size_t>(y) * w + x];
            for (auto& c : nd)
                c = {0, 0};
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const size_t j = static_cast<size_t>((static_cast<int>(y) + dy + static_cast<int>(h)) % h) * w +
                                     (static_cast<int>(x) + dx + static_cast<int>(w)) % w;
                    for (int c = 0; c < 3; ++c) {
                        nd[c][0] += hisk[j][c] + 1;
                        nd[c][1] += his0[j][c] + 1;
                    }
                }
            if (cap)
                for (int c = 0; c < 3; ++c)
                    nd[c][0] = std::min(nd[c][0], nd[c][1]);
        }
    return r;
}

// curse_nto
Bytes curseNto(const Bytes& d, const Ratio& R) {
    const NtoLayout L = ntoLayout(d);
    uint32_t w, h;
    const std::vector<Rgba> px = ntoRgba(d, w, h);
    std::vector<Rgba> lev;
    lev.reserve(px.size());
    for (uint32_t y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>((static_cast<uint64_t>(y) * R.h) / h) * R.w;
        for (uint32_t x = 0; x < w; ++x) {
            const auto& nd = R.nd[row + (static_cast<uint64_t>(x) * R.w) / w];
            const Rgba& p = px[static_cast<size_t>(y) * w + x];
            Rgba q;
            for (int c = 0; c < 3; ++c)
                q[c] = static_cast<int>(std::min<int64_t>(255, (2 * p[c] * nd[c][0] + nd[c][1]) / (2 * nd[c][1])));
            q[3] = p[3];
            lev.push_back(q);
        }
    }
    const std::array<Rgba, 16> pal = medianCut16(lev);
    Bytes out = d;
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 4; ++c)
            out[L.clut + 4 * i + c] = static_cast<uint8_t>(pal[i][c]);
    std::vector<Rgba> prev;
    for (uint32_t k = 0; k < L.levels; ++k) {
        if (k) {
            const uint32_t pw = w;
            w /= 2;
            h /= 2;
            lev.assign(static_cast<size_t>(w) * h, Rgba{});
            for (uint32_t y = 0; y < h; ++y)
                for (uint32_t x = 0; x < w; ++x)
                    for (int c = 0; c < 4; ++c) {
                        int s = 0;
                        for (int a = 0; a < 2; ++a)
                            for (int b = 0; b < 2; ++b)
                                s += prev[static_cast<size_t>(2 * y + a) * pw + 2 * x + b][c];
                        lev[static_cast<size_t>(y) * w + x][c] = (s + 2) / 4;
                    }
        }
        ntoPutIndices(out, L, k, nearest16(lev, pal));
        prev = lev;
    }
    return out;
}

// The cloaks on her dress.
using Ramp = std::array<std::array<int, 3>, 17>;
const Ramp kRampShaman = {{{0, 0, 2},
                           {13, 13, 14},
                           {31, 24, 33},
                           {46, 36, 42},
                           {61, 47, 53},
                           {76, 58, 63},
                           {93, 68, 74},
                           {112, 77, 84},
                           {126, 89, 96},
                           {138, 100, 109},
                           {150, 113, 121},
                           {160, 125, 135},
                           {172, 137, 146},
                           {185, 149, 158},
                           {197, 160, 170},
                           {209, 172, 182},
                           {221, 183, 193}}};
const Ramp kRampShamanBlack = {{{0, 0, 21},
                                {4, 2, 24},
                                {11, 9, 27},
                                {16, 15, 31},
                                {19, 20, 35},
                                {23, 23, 38},
                                {26, 27, 42},
                                {30, 30, 45},
                                {33, 33, 49},
                                {36, 36, 52},
                                {39, 39, 55},
                                {43, 43, 59},
                                {46, 46, 62},
                                {49, 49, 65},
                                {52, 52, 69},
                                {55, 55, 72},
                                {58, 58, 75}}};
const Ramp kRampForce = {{{0, 0, 0},
                          {11, 11, 11},
                          {23, 23, 23},
                          {32, 32, 32},
                          {42, 42, 42},
                          {51, 51, 51},
                          {60, 60, 60},
                          {70, 70, 70},
                          {79, 79, 79},
                          {88, 88, 88},
                          {97, 97, 97},
                          {106, 106, 106},
                          {116, 116, 116},
                          {125, 125, 125},
                          {134, 134, 134},
                          {143, 143, 143},
                          {152, 152, 152}}};

// ramp_rgb
Rgba rampRgb(const Ramp& r, const Rgba& p) {
    const int y = (77 * p[0] + 150 * p[1] + 29 * p[2] + 128) >> 8;
    const int i = y >> 4, t = y & 15;
    const auto& a = r[i];
    const auto& b = r[std::min(i + 1, 16)];
    Rgba q;
    for (int c = 0; c < 3; ++c)
        q[c] = (a[c] * (16 - t) + b[c] * t + 8) >> 4;
    q[3] = p[3];
    return q;
}

// shaman_mask
std::vector<char> shamanMask(const std::string& name, const Bytes& d0) {
    const NtoLayout L = ntoLayout(d0);
    const int w = static_cast<int>(L.w), h = static_cast<int>(L.h);
    std::vector<char> m(static_cast<size_t>(w) * h);
    if (name == "mono_wear_top") {
        const std::vector<int> idx = ntoIndices(d0, L, 0);
        std::vector<char> green(idx.size());
        for (size_t i = 0; i < idx.size(); ++i)
            green[i] = idx[i] == 2 || idx[i] == 5 || idx[i] == 7 || idx[i] == 10;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int n = 0;
                for (int a = -1; a <= 1; ++a)
                    for (int b = -1; b <= 1; ++b)
                        n += green[static_cast<size_t>((y + b + h) % h) * w + (x + a + w) % w];
                m[static_cast<size_t>(y) * w + x] = n >= 5;
            }
    } else if (name == "mono_wear_sode") {
        for (int y = 12; y < 30; ++y)
            std::fill_n(m.begin() + y * w, w, 1);
    } else {
        for (int y = h - 10; y < h; ++y)
            std::fill_n(m.begin() + y * w, w, 1);
    }
    return m;
}

// force_nto
Bytes forceNto(const Bytes& d) {
    const NtoLayout L = ntoLayout(d);
    Bytes out = d;
    for (int i = 0; i < 16; ++i) {
        const size_t o = L.clut + 4 * i;
        const Rgba q = rampRgb(kRampForce, Rgba{d[o], d[o + 1], d[o + 2], d[o + 3]});
        for (int c = 0; c < 3; ++c)
            out[o + c] = static_cast<uint8_t>(q[c]);
    }
    return out;
}

// shaman_nto
Bytes shamanNto(const Bytes& d, const std::vector<char>& mask) {
    const NtoLayout L = ntoLayout(d);
    uint32_t w, h;
    const std::vector<Rgba> px = ntoRgba(d, w, h);
    std::vector<Rgba> lev;
    lev.reserve(px.size());
    for (size_t i = 0; i < px.size(); ++i)
        lev.push_back(rampRgb(mask[i] ? kRampShamanBlack : kRampShaman, px[i]));
    const std::array<Rgba, 16> pal = medianCut16(lev);
    Bytes out = d;
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 4; ++c)
            out[L.clut + 4 * i + c] = static_cast<uint8_t>(pal[i][c]);
    std::vector<Rgba> prev;
    for (uint32_t k = 0; k < L.levels; ++k) {
        if (k) {
            const uint32_t pw = w;
            w /= 2;
            h /= 2;
            lev.assign(static_cast<size_t>(w) * h, Rgba{});
            for (uint32_t y = 0; y < h; ++y)
                for (uint32_t x = 0; x < w; ++x)
                    for (int c = 0; c < 4; ++c) {
                        int s = 0;
                        for (int a = 0; a < 2; ++a)
                            for (int b = 0; b < 2; ++b)
                                s += prev[static_cast<size_t>(2 * y + a) * pw + 2 * x + b][c];
                        lev[static_cast<size_t>(y) * w + x][c] = (s + 2) / 4;
                    }
        }
        ntoPutIndices(out, L, k, nearest16(lev, pal));
        prev = lev;
    }
    return out;
}

using CurseCache = std::map<std::tuple<std::string, std::string, bool>, Ratio>;
Entries curseTextures(Source& src, const Entries& tex, const std::string& level, CurseCache& cache);

struct DressRec {
    uint32_t stage;
    std::string name;
    Bytes clut;
    size_t off, size;
};

// cloak_dress.bin: "CDR1", the record count, 108-byte records (stage, part, CLUT, NTO offset and size), the NTOs.
Bytes cloakDressWrite(const std::vector<DressRec>& recs, const Bytes& blobs) {
    Bytes out;
    const auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<uint8_t>(v >> (8 * i)));
    };
    out.insert(out.end(), {'C', 'D', 'R', '1'});
    u32(static_cast<uint32_t>(recs.size()));
    const size_t base = 8 + recs.size() * 108;
    for (const DressRec& r : recs) {
        u32(r.stage);
        for (size_t i = 0; i < 32; ++i)
            out.push_back(i < r.name.size() ? static_cast<uint8_t>(r.name[i]) : 0);
        out.insert(out.end(), r.clut.begin(), r.clut.end());
        u32(static_cast<uint32_t>(base + r.off));
        u32(static_cast<uint32_t>(r.size));
    }
    out.insert(out.end(), blobs.begin(), blobs.end());
    return out;
}

const char* const kDressParts[3] = {"mono_wear_top", "mono_wear_skirt", "mono_wear_sode"};

// One dirt level's records: the Shaman (203) and Force (204) dress of each part, keyed by that level's CLUT.
void cloakDressLevel(const std::map<std::string, Bytes>& dk, const std::map<std::string, std::vector<char>>& masks,
                     std::vector<DressRec>& recs, Bytes& blobs) {
    for (const char* n : kDressParts)
        for (const auto stage : {203u, 204u}) {
            const Bytes data = stage == 203u ? shamanNto(dk.at(n), masks.at(n)) : forceNto(dk.at(n));
            const Bytes& src0 = dk.at(n);
            const size_t c = ntoLayout(src0).clut;
            recs.push_back({stage, n, Bytes(src0.begin() + c, src0.begin() + c + 64), blobs.size(), data.size()});
            blobs.insert(blobs.end(), data.begin(), data.end());
        }
}

// cloak_dress_blob
Bytes cloakDressBlob(Source& src, const Entries& texBody, CurseCache& cache) {
    static const char* const kParts[3] = {"mono_wear_top", "mono_wear_skirt", "mono_wear_sode"};
    static const char* const kLevels[5] = {"LV0", "LV1", "LV4", "LV8", "LV12"};
    Entries keep;
    for (const Entry& t : texBody) {
        const std::string nm = t.name().substr(4);
        if (nm == kParts[0] || nm == kParts[1] || nm == kParts[2])
            keep.push_back(t);
    }
    const auto dress = [&](const char* level) {
        std::map<std::string, Bytes> m;
        for (const Entry& e : curseTextures(src, keep, level, cache))
            m[e.name().substr(4)] = e.pl.subs.at(0).data;
        if (m.size() != 3)
            fail(std::string("dress textures absent at ") + level);
        return m;
    };
    const auto d0 = dress("LV0");
    std::map<std::string, std::vector<char>> masks;
    for (const char* n : kParts)
        masks[n] = shamanMask(n, d0.at(n));
    std::vector<DressRec> recs;
    Bytes blobs;
    for (const char* lv : kLevels)
        cloakDressLevel(dress(lv), masks, recs, blobs);
    return cloakDressWrite(recs, blobs);
}

// group_texture: entries of a group (or tex group)
const Bytes& groupTexture(const Entries& ents, const std::string& name) {
    for (const Entry& e : ents)
        if (e.type == 1 && e.name() == name)
            return e.pl.subs.at(0).data;
    fail("no " + name);
}

// wander_texture
const Bytes& wanderTexture(Source& src, const std::string& level, const std::string& base) {
    const std::string want = "tex_" + base + "_" + level + "_mip";
    for (int g : curseWander(level))
        for (const Entry& e : src.ents(g))
            if (e.type == 1 && e.name() == want)
                return e.pl.subs.at(0).data;
    fail("no " + want);
}

using CurseCache = std::map<std::tuple<std::string, std::string, bool>, Ratio>;

// curse_textures
Entries curseTextures(Source& src, const Entries& tex, const std::string& level, CurseCache& cache) {
    Entries out;
    for (const Entry& t : tex) {
        const std::string nm = t.name().substr(4);
        const Bytes& d = t.pl.subs.at(0).data;
        Entry e = t;
        const auto it = curseSource().find(nm);
        if (level != "LV0" && it != curseSource().end()) {
            const auto key = std::make_tuple(it->second.first, level, it->second.second);
            auto c = cache.find(key);
            if (c == cache.end()) {
                uint32_t w, h, w2, h2;
                const std::vector<Rgba> h0 = ntoRgba(wanderTexture(src, "LV0", it->second.first), w, h);
                const std::vector<Rgba> hk = ntoRgba(wanderTexture(src, level, it->second.first), w2, h2);
                if (w != w2 || h != h2)
                    fail(it->second.first + ": level sizes differ");
                c = cache.emplace(key, curseRatio(h0, hk, w, h, it->second.second)).first;
            }
            e.pl.subs[0].data = curseNto(d, c->second);
        } else if (level == "LV16" && nm == "p_eye") {
            const Bytes& e16 = groupTexture(src.ents(curseWander("LV16")[1]), "tex_p_eye_LV16_mip");
            const NtoLayout L = ntoLayout(d), M = ntoLayout(e16);
            if (L.w != M.w || L.h != M.h || ((L.flags | M.flags) & 1))
                fail("p_eye and p_eye_LV16 differ in size or layout");
            const size_t k = static_cast<size_t>(L.w) * L.h / 2;
            Bytes y = d;
            std::copy(e16.begin() + M.pix, e16.begin() + M.pix + k, y.begin() + L.pix);
            std::copy(e16.begin() + M.clut, e16.begin() + M.clut + 64, y.begin() + L.clut);
            e.pl.subs[0].data = y;
        }
        out.push_back(e);
    }
    return out;
}

std::vector<std::string> convertEnding(Source& src, const Recipe& rc, Output& out, const Bytes& bodyData,
                                       const Bytes& headData, const Bytes& clsData, const FileMap& skelFiles,
                                       const std::pair<Entry, Entries>& tsBody, const std::pair<Entry, Entries>& tsHead,
                                       int nHeadBones, const FileMap& hulls);

struct LevelSet {
    Bytes nmo;
    Entry texseg;
    Entries tex;
};
LevelSet levelSet(const Bytes& nmoData, const Entry& texseg, const Entries& tex, const std::string& level);

std::vector<std::string> convertAll(Source& src, const Recipe& rc, Output& out, const LogFn& log) {
    const Entries& ge = src.ents(rc.sourceGroup);
    const Entries& pe = src.ents(rc.skelGroup);
    const Skel skDst(fileOf(pe, "skel/player_A.skb")), skDsth(fileOf(pe, "skel/player_A_head.skb"));
    const Skel skSrc(fileOf(ge, rc.srcSkb)), skSrch(fileOf(ge, rc.srcHeadSkb)), skHair(fileOf(ge, rc.srcHairSkb));
    const double scale = rc.sceneScale > 0.0 ? rc.sceneScale : skDst.stature() / skSrc.stature();
    {
        char b[96];
        std::snprintf(b, sizeof b, "scale %.4f", scale);
        log(b);
    }
    BoneMap bmap = loadBoneMap(rc.boneMap, skSrc, skDst, "body");
    std::vector<Vec3> srcScaled;
    for (const Vec3& p : skSrc.pos)
        srcScaled.push_back(mul(scale, p));
    const Warp warp = boneWarp(srcScaled, skSrc, skDst, nullptr, nullptr);
    SkelFit fit = fitSkeleton(pe, ge, rc, skDst, skDsth, skSrc, skSrch, scale, warp);
    if (rc.skirtBones) {
        Bytes& skb = fit.files["skel/player_A.skb"];
        skb = appendSkirtBones(skb, *fit.body, fileOf(ge, rc.srcSkb), skSrc, scale);
        fit.body = std::make_unique<Skel>(skb);
        for (size_t gi = 0; gi < skSrc.names.size(); ++gi)
            if (startsWith(skSrc.names[gi], "SKIRT"))
                bmap[static_cast<int>(gi)] = {{fit.body->at(skSrc.names[gi]), 1.0}};
    }
    const Entries& se = src.ents(rc.meshGroup);
    const Nmo refs[3] = {Nmo(fileOf(ge, rc.refNmo), true), Nmo(fileOf(ge, rc.refHeadNmo), true),
                         Nmo(fileOf(ge, rc.refHairNmo), true)};
    // the tool's mesh(): the source NMO without its glow shell, its hair at GIRL_A's colour
    auto mesh = [&](const std::string& path) {
        Nmo n(fileOf(se, path), true);
        if (dropGlowLayer(n).first)
            n = Nmo(n.buildBytes(), true);
        if (rc.matchHairColours)
            matchHairColours(n, {&refs[0], &refs[1], &refs[2]});
        return n;
    };
    // --hair bones: the locks posed as they hang, on girl_A_hair's strand bones appended under KAO
    Nmo hair = mesh(rc.srcHairNmo);
    const BBox ab = blockBbox(hair);
    const Mat3 turn = headTurn(skDst, skSrc);
    if (rc.hairBones) {
        checkKaoIdentity(skHair);
        std::vector<Vec3> J;
        poseHair(src, rc, hair, skHair, skSrc, skDst, turn, &J);
        const int kao = fit.body->at("KAO");
        const Mat3 Rk = boneFrame(*fit.body, kao);
        const Vec3 tk = fit.body->pos[kao];
        std::vector<Vec3> joints;
        for (size_t b = 1; b < skHair.names.size(); ++b)
            joints.push_back(add(gemvF(Rk, gemvF(turn, mul(scale, J[b]))), tk));
        Bytes& skb = fit.files["skel/player_A.skb"];
        skb = appendHairBones(skb, *fit.body, fileOf(ge, rc.srcHairSkb), skHair, joints);
        fit.body = std::make_unique<Skel>(skb);
        BoneMap hairMap;
        for (size_t gi = 0; gi < skHair.names.size(); ++gi)
            hairMap[static_cast<int>(gi)] = {{gi ? fit.body->at(skHair.names[gi]) : kao, 1.0}};
        rewriteVertices(hair, nmoVertices(hair), scale, hairMap, kaoWarp(Rk, tk, turn),
                        static_cast<int>(fit.body->names.size()));
    }
    const Skel& skBody = *fit.body;
    Nmo body = mesh(rc.srcNmo);
    const BBox b0 = blockBbox(body);
    rewriteVertices(body, nmoVertices(body), scale, bmap, rc.clavicle ? fit.mesh : Warp{},
                    static_cast<int>(skBody.names.size()));
    if (rc.skirtBones) {
        char b[96];
        std::snprintf(b, sizeof b, "skirt: %d vertices' weights split between strands",
                      splitSkirtWeights(body, skBody, rc.skirtTexture));
        log(b);
    }
    if (rc.shoulderCap)
        capShoulderWeights(
            body, skBody,
            shoulderProfile(nmoVertices(Nmo(fileOf(src.ents(rc.bodyGroups[0]), "nmo/player_A.nmo"), true)), skDst));
    Bytes skirtCls;
    if (!rc.skirtBones) {
        const Grid g = skirtGrid(body, skBody, rc.skirt, rc.skirtTexture, scale);
        const int kosi = skBody.at("KOSI");
        collapseGeometry(body, g.geo, kosi, skBody.pos[kosi]);
        skirtCls = buildCls(fileOf(src.ents(rc.sourceGroup), rc.skirtClsDonor), {g});
    }
    Bytes bodyData;
    {
        Vec3 lo, hi;
        pointsMinMax(nmoVertices(body), lo, hi);
        const Vec3 blo = vmin(lo, mul(scale, b0.lo)), bhi = vmax(hi, mul(scale, b0.hi));
        setBounds(body, blo, bhi, nullptr);
        if (rc.hairBones) {
            std::vector<Tri> tris;
            skinTriangles(body, nullptr, nullptr, nullptr, 1.0, tris);
            const int kao = skBody.at("KAO");
            const Mat3 Rk = boneFrame(skBody, kao);
            const Vec3 tk = skBody.pos[kao];
            skinTriangles(mesh(rc.srcHeadNmo), &Rk, &tk, &turn, scale, tris);
            const int added = reshapeSideLocks(hair, skBody, tris);
            Vec3 alo, ahi;
            pointsMinMax(nmoVertices(hair), alo, ahi);
            Nmo merged = mergeNmo(body, hair);
            const uint32_t strips = b0.strips + ab.strips + added;
            setBounds(merged, vmin(blo, alo), vmax(bhi, ahi), &strips);
            bodyData = merged.buildBytes();
        } else {
            bodyData = body.buildBytes();
            if (bodyData.size() != body.x.size())
                fail("in-place body rewrite changed the size");
        }
    }
    log(rc.skirtBones ? "body on the skirt bones done" : "body + skirt cloth done");

    checkKaoIdentity(skSrch);
    checkKaoIdentity(skDsth);
    checkKaoIdentity(skHair);
    const BoneMap hmap = loadBoneMap(rc.boneMap, skSrch, skDsth, "head");
    Nmo head = mesh(rc.srcHeadNmo);
    const BBox hb = blockBbox(head);
    rewriteVertices(head, nmoVertices(head), scale, hmap, turnWarp(turn), static_cast<int>(skDsth.names.size()));
    fit.files["skel/player_A.skb"] = fitMask(
        fit.files["skel/player_A.skb"], Nmo(fileOf(src.ents(rc.headGroups[0]), "nmo/player_A_head.nmo"), true), head);
    Bytes headData;
    if (rc.hairBones) {
        fadeEarCard(head);
        const auto bounds = turnBounds(turn, mul(scale, hb.lo), mul(scale, hb.hi));
        setBounds(head, bounds.first, bounds.second, &hb.strips);
        headData = head.buildBytes();
        if (headData.size() != head.x.size())
            fail("in-place head rewrite changed the size");
        log("head done, hair on the body's bones");
    } else {
        const BoneMap hairMap = loadBoneMap(rc.boneMap, skHair, skDsth, "hair");
        const auto posed = poseHair(src, rc, hair, skHair, skSrc, skDst, turn);
        rewriteVertices(hair, nmoVertices(hair), scale, hairMap, turnWarp(turn), static_cast<int>(skDsth.names.size()));
        Nmo merged = mergeNmo(head, hair);
        const uint32_t strips = hb.strips + ab.strips;
        const auto bounds =
            turnBounds(turn, mul(scale, vmin(hb.lo, posed.first)), mul(scale, vmax(hb.hi, posed.second)));
        setBounds(merged, bounds.first, bounds.second, &strips);
        headData = merged.buildBytes();
        log("head + hair done");
    }
    const FileMap hulls{
        {kPlayerHulls[0][0], hullNso(fileOf(ge, kPlayerHulls[0][1]), scale, bmap, rc.clavicle ? fit.mesh : Warp{},
                                     static_cast<int>(skBody.names.size()))},
        {kPlayerHulls[1][0],
         hullNso(fileOf(ge, kPlayerHulls[1][1]), scale, hmap, turnWarp(turn), static_cast<int>(skDsth.names.size()))}};
    log("shadow hulls done");

    ClsStats cst;
    // girl_A_head.cls carries two back sheets the ending's girl_A_head_glow.cls does not have
    const Bytes& headCls = fileOf(se, rc.srcHeadCls);
    // The source's scene scale reaches the anchors through its palette, not the cloth's world-space rest
    // lengths: at her scene height they stay the .cls's own (the tool's scale / SCENE_SCALE).
    const Bytes clsData =
        scaleCls(rc.meshGroup == rc.sourceGroup ? dropBackHairGrids(headCls) : headCls, scale, cst, &turn, scale / 0.8);
    if (cst.bones != std::set<int>{skDsth.at("KAO")})
        fail("head cloth anchors off KAO");

    if (skBody.names.size() > skDst.names.size())
        fit.files["skel/player_A.skb"] =
            hangAppendedFromRoot(fit.files["skel/player_A.skb"], static_cast<int>(skDst.names.size()));
    const auto tsBody = texsegClosure(se, rc.srcTexseg);
    const auto tsHead = texsegClosure(se, rc.srcHeadTexseg);
    std::vector<std::string> lines{"# " + rc.name + " on Wander's skeleton, converted from the " + rc.build + " build"};
    const Entry& tmpl = *subFile(src.ents(rc.headGroups[0]), "cloth/player_A_head.cls").first;
    static const char* const kCurseLevels[5] = {"LV0", "LV1", "LV4", "LV8", "LV12"};
    CurseCache curseCache;
    for (size_t li = 0; li < 5; ++li) {
        const int gr = rc.bodyGroups[li];
        const LevelSet ls = levelSet(bodyData, tsBody.first,
                                     curseTextures(src, tsBody.second, kCurseLevels[li], curseCache), kCurseLevels[li]);
        Bytes blob = rebuildGroup(src.blob(gr), ls.nmo, ls.texseg, ls.tex, nullptr);
        if (!rc.skirtBones)
            blob = addBodyCloth(blob, skirtCls, tmpl);
        out.files[groupFile(gr)] = blob;
        lines.push_back(std::to_string(gr) + " = " + groupFile(gr));
    }
    for (size_t li = 0; li < 5; ++li) {
        const int gr = rc.headGroups[li];
        const LevelSet ls = levelSet(headData, tsHead.first,
                                     curseTextures(src, tsHead.second, kCurseLevels[li], curseCache), kCurseLevels[li]);
        Bytes blob = rebuildGroup(src.blob(gr), ls.nmo, ls.texseg, ls.tex, &clsData);
        size_t n = 0;
        blob = replaceSkel(blob, fit.files, n);
        if (n != fit.files.size())
            fail("head group: skeleton files not all replaced");
        blob = replaceSubs(blob, {{kPlayerHulls[1][0], hulls.at(kPlayerHulls[1][0])}});
        out.files[groupFile(gr)] = blob;
        lines.push_back(std::to_string(gr) + " = " + groupFile(gr));
    }
    log("player groups done");
    const auto prior = convertGirlB(src, rc, out);
    AltarParts altarParts;
    const std::vector<std::string> alt = convertAltar(src, rc, out, prior, altarParts);
    for (const auto& kv : prior) {
        const std::string line = std::to_string(kv.second.first) + " = " + kv.first;
        if (std::find(alt.begin(), alt.end(), line) == alt.end())
            lines.push_back(line);
    }
    lines.insert(lines.end(), alt.begin(), alt.end());
    log("altar and GIRL_B done");
    const auto acc = dropAccessories(src, rc, out, fit.files, hulls);
    lines.insert(lines.end(), acc.begin(), acc.end());
    out.files["cloak_dress.bin"] = cloakDressBlob(src, tsBody.second, curseCache);
    log("cloak dresses done");
    const auto ending = convertEnding(src, rc, out, bodyData, headData, clsData, fit.files, tsBody, tsHead,
                                      static_cast<int>(skDsth.names.size()), hulls);
    lines.insert(lines.end(), ending.begin(), ending.end());
    log("ending (LV16) done");
    const auto girl = convertEndingGirl(src, rc, out, altarParts);
    lines.insert(lines.end(), girl.begin(), girl.end());
    log("ending's GIRL done");
    const auto voice = convertVoice(src, rc, out, log);
    lines.insert(lines.end(), voice.begin(), voice.end());
    return lines;
}

// ------------------------------------------------------------------------- co-op P2 pack (build_coop_p2_pack.py)

namespace p2pack {

constexpr int kGroups[4] = {99, 102, 101, 100};  // the player stages' groups in creation order
constexpr uint32_t kTexlist = 1, kGameObject = 17, kStageConf = 92, kStageLayout = 93, kDispObj = 117;
constexpr uint32_t kLayoutSize = 0x4C;
const std::vector<uint32_t> kLayoutRefs = {0x4, 0xC, 0x10, 0x3C};
const char* const kSuffix = "_P2";
const char* const kSlotConf = "HOME_E3_DEMO";

using Key = std::pair<uint32_t, std::string>;

// body(): the def and the payload without its alignment pad.
bool sameBody(const Entry& a, const Entry& b) {
    if (a.xff != b.xff || a.hasPl != b.hasPl)
        return false;
    if (!a.hasPl)
        return true;
    if (a.pl.name != b.pl.name || a.pl.subs.size() != b.pl.subs.size())
        return false;
    for (size_t i = 0; i < a.pl.subs.size(); ++i) {
        const Sub &x = a.pl.subs[i], &y = b.pl.subs[i];
        if (x.elem != y.elem || x.field != y.field || x.path != y.path || x.data != y.data)
            return false;
    }
    return true;
}

// xff_names: (global symbol index, name) of a payload xff's imports (sect0) or exports.
std::vector<std::pair<size_t, std::string>> xffNames(const Bytes& data, bool sect0) {
    const Decoded d = decode(data);
    std::vector<std::pair<size_t, std::string>> out;
    for (size_t i = d.w[3] + 1; i < d.syms.size(); ++i)
        if ((d.syms[i].shndx == 0) == sect0)
            out.push_back({i, cstrAt(data, d.w[22] + d.syms[i].name)});
    return out;
}

// The first letter's case turned over: a level-0 name gains a capital, as the story packs spell it; a possessed
// look's all-capital name (curseName) loses it, a spelling no level of either character uses.
std::string p2Name(const std::string& n) {
    std::string out = n;
    if (!n.empty() && n[0] >= 'a' && n[0] <= 'z')
        out[0] = static_cast<char>(out[0] - 'a' + 'A');
    else if (!n.empty() && n[0] >= 'A' && n[0] <= 'Z')
        out[0] = static_cast<char>(out[0] - 'A' + 'a');
    else
        fail("texture name " + n + " does not start with a letter");
    return out;
}

Bytes respell(const Bytes& data, bool sect0, const std::set<std::string>& names) {
    const Decoded d = decode(data);
    Bytes y = data;
    for (const auto& in : xffNames(data, sect0))
        if (names.count(in.second)) {
            const std::string nu = p2Name(in.second);
            std::copy(nu.begin(), nu.end(), y.begin() + d.w[22] + d.syms[in.first].name);
        }
    return y;
}

bool isXff(const Bytes& d) {
    return d.size() >= 4 && d[0] == 'x' && d[1] == 'f' && d[2] == 'f' && d[3] == 0;
}

std::vector<uint32_t> aHashes(const Entry& e) {
    const DefParts p = defParts(e.xff);
    std::vector<uint32_t> out;
    for (size_t i = 1; i < p.A.size(); ++i)
        out.push_back(p.A[i][1]);
    return out;
}

// rename_entry.
std::pair<Entry, uint32_t> renameEntry(const Entry& e, const std::string& nu) {
    const Bytes& x = e.xff;
    const Decoded d = decode(x);
    const uint32_t nloc = d.w[3] + 1;
    Content c = extract(x);
    const Global sh = shGlobal(c);
    Bytes s1 = c.secs.at(1);
    std::vector<Rel> rows1 = c.rel.count(1) ? c.rel.at(1) : std::vector<Rel>();
    size_t at = rows1.size(), hits = 0;
    for (size_t k = 0; k < rows1.size(); ++k)
        if (rows1[k].off == sh.addr)
            at = k, ++hits;
    if (hits != 1 || u32(s1, sh.addr) != rows1[at].add || rows1[at].si >= nloc)
        fail(e.name() + ": SH word 0 is not relocated once against a section");
    const uint32_t ns = d.syms.at(rows1[at].si).shndx;
    Bytes sn = c.secs.at(ns);
    const uint32_t a = rows1[at].add;
    const std::string old = cstrAt(sn, a);
    if (old != e.name() || !endsWith(sh.name, old))
        fail(e.name() + ": SH name " + sh.name + " / " + old);
    const std::string tname = sh.name.substr(3, sh.name.size() - 3 - old.size());
    const uint32_t h = makeHash("SH_" + tname + nu);
    uint32_t na = a;
    if (a + old.size() + 1 == sn.size()) {
        sn.resize(a);
        appStr(sn, nu);
        sn.push_back(0);
    } else {
        sn.resize((sn.size() + 3) / 4 * 4, 0);
        na = static_cast<uint32_t>(sn.size());
        appStr(sn, nu);
        sn.push_back(0);
    }
    if (ns == 1)
        s1 = sn;
    put32(s1, sh.addr, na);
    put32(s1, sh.addr + 4, h);
    rows1[at].add = na;
    c.rel[1] = rows1;
    std::vector<std::string> names;
    for (const Global& g : c.globals)
        names.push_back(endsWith(g.name, old) ? g.name.substr(0, g.name.size() - old.size()) + nu : g.name);
    std::vector<size_t> order(names.size());
    for (size_t k = 0; k < order.size(); ++k)
        order[k] = k;
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t p, size_t q) { return bfdHash(names[p]) % 4051 < bfdHash(names[q]) % 4051; });
    std::vector<uint32_t> where(order.size());
    std::vector<Global> glob;
    for (size_t i = 0; i < order.size(); ++i) {
        where[order[i]] = static_cast<uint32_t>(i);
        Global g = c.globals[order[i]];
        g.name = names[order[i]];
        glob.push_back(g);
    }
    for (auto& kv : c.rel)
        for (Rel& r : kv.second)
            if (r.si >= nloc)
                r.si = nloc + where.at(r.si - nloc);
    c.globals = glob;
    c.secs[1] = s1;
    if (ns != 1)
        c.secs[ns] = sn;
    Entry out = e;
    out.xff = build(x, c);
    out.hash = h;
    out.nameRaw = bytesOf(nu);
    out.nameRaw.push_back(0);
    if (out.hasPl)
        out.pl.name = out.nameRaw;
    const DefParts p = defParts(out.xff);
    if (u32(out.xff, p.s1 + p.sh + 4) != h)
        fail(e.name() + ": SH hash not written");
    return {out, h};
}

int retarget(Entry& e, const std::map<uint32_t, uint32_t>& hmap) {
    const DefParts p = defParts(e.xff);
    int n = 0;
    for (size_t i = 1; i < p.A.size(); ++i) {
        const auto it = hmap.find(p.A[i][1]);
        if (it != hmap.end()) {
            put32(e.xff, p.s1 + 12 * i + 4, it->second);
            ++n;
        }
    }
    return n;
}

// A word of a portable record (pack_nico_group.portable_records): a value, or a reference (hash, A-row type
// word, row).
struct Spec {
    bool ref = false;
    uint32_t v = 0, hash = 0, tw = 0, row = 0;
};
using Record = std::vector<Spec>;

std::vector<Record> portableRecords(const Bytes& x, uint32_t size, const std::vector<uint32_t>& refs) {
    const DefParts p = defParts(x);
    std::vector<Record> out;
    for (uint32_t i = 0; i < p.count; ++i) {
        const uint32_t a = p.defOff + i * size;
        Record rec;
        for (uint32_t k = 0; k < size / 4; ++k) {
            const uint32_t o = a + 4 * k, v = u32(x, p.s1 + o);
            Spec s;
            if (std::find(refs.begin(), refs.end(), 4 * k) != refs.end() && v) {
                const uint32_t back = v & 0x3FFFF;
                if (back > o || (o - back) % 12 != 0 || (o - back) / 12 == 0 || (o - back) / 12 >= p.A.size())
                    fail("record reference does not land on an A row");
                const auto& row = p.A[(o - back) / 12];
                s.ref = true;
                s.hash = row[1];
                s.tw = row[2];
                s.row = (v >> 18) & 0xFFF;
            } else if (p.rel1.count(o)) {
                fail("record word is relocated: not a layout element");
            } else {
                s.v = v;
            }
            rec.push_back(s);
        }
        out.push_back(rec);
    }
    return out;
}

// pack_nico_group.edit_def with inserts at the end only, of value and reference words.
Bytes appendRecords(const Bytes& x, uint32_t size, const std::vector<uint32_t>& refs, const std::vector<Record>& recs) {
    const DefParts p = defParts(x);
    const Decoded& d = p.d;
    const uint32_t nloc = d.w[3] + 1;
    const Content& c = p.c;
    for (const auto& kv : c.rel)
        for (const Rel& r : kv.second)
            if (r.si >= nloc)
                fail("edit_def: a relocation against a global symbol");
    const Bytes& S1 = c.secs.at(1);
    const uint32_t sh = p.sh, dOff = p.defOff, n = p.count;
    const uint32_t nA = static_cast<uint32_t>(p.A.size());
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> akey;
    for (uint32_t j = 1; j < nA; ++j)
        akey.emplace(std::make_pair(p.A[j][1], p.A[j][2] & 0x3FF), j);
    std::vector<std::pair<uint32_t, uint32_t>> newA;
    for (const Record& r : recs)
        for (const Spec& s : r)
            if (s.ref && !akey.count({s.hash, s.tw & 0x3FF})) {
                akey[{s.hash, s.tw & 0x3FF}] = nA + static_cast<uint32_t>(newA.size());
                newA.push_back({s.hash, s.tw});
            }
    const uint32_t added = static_cast<uint32_t>(recs.size());
    auto pad8 = [](Bytes b) {
        b.resize((b.size() + 7) / 8 * 8, 0);
        return b;
    };
    struct Chunk {
        uint32_t pos;
        int order;
        Bytes body;
        bool rec;
    };
    std::vector<Chunk> chunks;
    if (!newA.empty()) {
        Bytes a;
        for (const auto& r : newA) {
            app32(a, 0);
            app32(a, r.first);
            app32(a, r.second);
        }
        chunks.push_back({12 * nA, 0, pad8(a), false});
    }
    {
        Bytes body(static_cast<size_t>(size) * added, 0);
        body.resize(body.size() + (8 - (static_cast<size_t>(size) * added) % 8) % 8, 0);
        chunks.push_back({dOff + n * size, 3, body, true});
    }
    std::stable_sort(chunks.begin(), chunks.end(), [](const Chunk& a, const Chunk& b) {
        return std::tie(a.pos, a.order) < std::tie(b.pos, b.order);
    });
    auto M = [&](uint32_t off) {
        uint32_t m = off;
        for (const Chunk& q : chunks)
            if (q.pos <= off)
                m += static_cast<uint32_t>(q.body.size());
        return m;
    };
    Bytes nw;
    uint32_t prev = 0, recAt = 0;
    for (const Chunk& q : chunks) {
        nw.insert(nw.end(), S1.begin() + prev, S1.begin() + q.pos);
        if (q.rec)
            recAt = static_cast<uint32_t>(nw.size());
        app(nw, q.body);
        prev = q.pos;
    }
    nw.insert(nw.end(), S1.begin() + prev, S1.end());
    const uint32_t start = n == 0 ? recAt : M(dOff);
    for (uint32_t i = 0; i < n; ++i)
        for (const uint32_t k : refs) {
            const uint32_t o = dOff + i * size + k, v = u32(S1, o);
            if (v) {
                const uint32_t arow = o - (v & 0x3FFFF);
                put32(nw, M(o), (v & ~0x3FFFFu) | (M(o) - arow));
            }
        }
    for (uint32_t q = 0; q < added; ++q) {
        if (recs[q].size() != size / 4)
            fail("edit_def: record of the wrong size");
        for (uint32_t k = 0; k < size / 4; ++k) {
            const Spec& s = recs[q][k];
            const uint32_t o = recAt + q * size + 4 * k;
            if (!s.ref) {
                put32(nw, o, s.v);
                continue;
            }
            const uint32_t j = akey.at({s.hash, s.tw & 0x3FF});
            const uint32_t back = o - 12 * j;
            if (back == 0 || back > 0x3FFFF || s.row > 0xFFF)
                fail("edit_def: reference out of encoding range");
            put32(nw, o, (s.row << 18) | back);
        }
    }
    const uint32_t nsh = M(sh);
    put32(nw, nsh + 12, n + added);
    put32(nw, nsh + 24, nA + static_cast<uint32_t>(newA.size()));
    Content out = c;
    out.secs[1] = nw;
    for (auto& kv : out.rel) {
        const uint32_t s = kv.first;
        for (Rel& r : kv.second) {
            const uint32_t off2 = s == 1 ? M(r.off) : r.off;
            if (d.syms.at(r.si).shndx == 1) {
                const uint32_t na = (s == 1 && r.off == sh + 16) ? start : M(r.add);
                if (u32(out.secs.at(s), off2) == r.add)
                    put32(out.secs.at(s), off2, na);
                r.add = na;
            }
            r.off = off2;
        }
    }
    for (Global& g : out.globals)
        if (g.sec == 1) {
            if (g.addr == dOff) {
                g.addr = start;
                g.size += size * added;
            } else {
                g.addr = M(g.addr);
            }
        }
    return build(x, out);
}

using GroupSet = std::map<int, Entries>;

// build_pack's choice of P2's entries: each key once (pick), the keys the pack takes (include) and renames, the
// texture names it respells, and each taken entry renamed, respelled and retargeted (out, hmap).
struct Decision {
    const GroupSet* p2 = nullptr;
    std::vector<Key> keys, include;              // keys in first-seen order, as a Python dict keeps them
    std::map<Key, std::pair<int, size_t>> pick;  // key -> (group, index)
    std::set<Key> rename;
    std::set<std::string> tex;
    std::map<uint32_t, uint32_t> hmap;
    std::map<Key, Entry> out;
    const Entry& entryOf(const std::pair<int, size_t>& gi) const { return p2->at(gi.first)[gi.second]; }
};

Decision decide(const GroupSet& p1, const GroupSet& p2) {
    Decision D;
    D.p2 = &p2;
    std::map<Key, std::vector<const Entry*>> p1bodies;
    for (const auto& kv : p1)
        for (const Entry& e : kv.second)
            p1bodies[{e.type, e.name()}].push_back(&e);
    std::vector<Key>& keys = D.keys;
    std::map<Key, std::pair<int, size_t>>& pick = D.pick;
    auto entryOf = [&](const std::pair<int, size_t>& gi) -> const Entry& { return p2.at(gi.first)[gi.second]; };
    for (const int g : kGroups)
        for (size_t i = 0; i < p2.at(g).size(); ++i) {
            const Entry& e = p2.at(g)[i];
            if (e.type == kStageConf || e.type == kStageLayout)
                continue;
            const Key k{e.type, e.name()};
            const auto it = pick.find(k);
            if (it != pick.end() && it->second.first == 99)
                continue;
            if (it == pick.end())
                keys.push_back(k);
            pick[k] = {g, i};
        }
    std::vector<Key>& include = D.include;
    std::set<Key>& rename = D.rename;
    std::set<Key> included;
    auto add = [&](const Key& k) {
        if (included.insert(k).second)
            include.push_back(k);
    };
    for (const Key& k : keys) {
        const Entry& e = entryOf(pick[k]);
        if (pick[k].first != 99) {
            add(k);
            rename.insert(k);
            continue;
        }
        const auto it = p1bodies.find(k);
        if (it == p1bodies.end()) {
            add(k);
            continue;
        }
        bool same = false;
        for (const Entry* q : it->second)
            same = same || sameBody(e, *q);
        if (same || e.type == kTexlist)
            continue;
        add(k);
        rename.insert(k);
    }
    std::map<uint32_t, Key> byhash;
    for (const Key& k : keys)
        byhash[entryOf(pick[k]).hash] = k;
    for (const Key& k : keys) {
        const Entry& e = entryOf(pick[k]);
        if (e.type != kGameObject)
            continue;
        std::vector<uint32_t> hs = {e.hash};
        for (const uint32_t h : aHashes(e))
            hs.push_back(h);
        for (const uint32_t h : hs) {
            const auto it = byhash.find(h);
            if (it != byhash.end() && !rename.count(it->second)) {
                add(it->second);
                rename.insert(it->second);
            }
        }
    }
    // Every texture a pack model imports is in the pack, its name respelled (models bind textures by name,
    // with no count on them).
    std::map<std::string, Key> exported;
    for (const Key& k : keys) {
        const Entry& e = entryOf(pick[k]);
        if (e.type == kTexlist && e.hasPl)
            for (const Sub& s : e.pl.subs)
                if (isXff(s.data))
                    for (const auto& n : xffNames(s.data, false))
                        exported[n.second] = k;
    }
    std::vector<std::string> texnames;
    const std::vector<Key> snapshot = include;
    for (const Key& k : snapshot) {
        const Entry& e = entryOf(pick[k]);
        if (e.type != kDispObj || !e.hasPl)
            continue;
        for (const Sub& s : e.pl.subs) {
            if (!isXff(s.data))
                continue;
            for (const auto& n : xffNames(s.data, true)) {
                const auto it = exported.find(n.second);
                if (it == exported.end() || std::find(texnames.begin(), texnames.end(), n.second) != texnames.end())
                    continue;
                texnames.push_back(n.second);
                add(it->second);
                rename.insert(it->second);
            }
        }
    }
    const std::vector<Key> withTextures = include;
    for (const Key& k : withTextures) {
        const Entry& e = entryOf(pick[k]);
        if (e.type != kTexlist)
            continue;
        rename.insert(k);
        if (e.hasPl)
            for (const Sub& s : e.pl.subs)
                if (isXff(s.data))
                    for (const auto& n : xffNames(s.data, false))
                        if (std::find(texnames.begin(), texnames.end(), n.second) == texnames.end())
                            texnames.push_back(n.second);
    }
    D.tex = std::set<std::string>(texnames.begin(), texnames.end());
    const std::set<std::string>& tex = D.tex;
    for (;;) {
        std::set<uint32_t> old;
        for (const Key& k : rename)
            old.insert(entryOf(pick[k]).hash);
        std::vector<Key> more;
        for (const Key& k : keys) {
            if (rename.count(k))
                continue;
            for (const uint32_t h : aHashes(entryOf(pick[k])))
                if (old.count(h)) {
                    more.push_back(k);
                    break;
                }
        }
        if (more.empty())
            break;
        for (const Key& k : more) {
            add(k);
            rename.insert(k);
        }
    }
    std::map<uint32_t, uint32_t>& hmap = D.hmap;
    std::map<Key, Entry>& out = D.out;
    for (const Key& k : include) {
        const Entry& e = entryOf(pick[k]);
        if (rename.count(k)) {
            auto r = renameEntry(e, k.second + kSuffix);
            hmap[e.hash] = r.second;
            out[k] = r.first;
        } else {
            out[k] = e;
        }
        Entry& o = out[k];
        const bool texlist = o.type == kTexlist;
        if ((texlist || o.type == kDispObj) && o.hasPl)
            for (Sub& s : o.pl.subs)
                if (isXff(s.data))
                    s.data = respell(s.data, !texlist, tex);
    }
    for (auto& kv : out)
        retarget(kv.second, hmap);
    return D;
}

// carry_p1: the entries of `pool` (by hash) the roots' counted references reach (rows without flag bit 10,
// transitively), as `pool` holds them. A stage's unload releases every module its references reach, each once, so
// the pack's module table lists them as the disc's groups list theirs; at load they are found resident and keep their
// copy. `seen` starts with the hashes the pack holds itself.
Entries carryP1(const std::map<uint32_t, std::pair<const Entry*, const Entry*>>& pool, std::deque<const Entry*> todo,
                std::set<uint32_t> seen) {
    Entries carried;
    while (!todo.empty()) {
        const Entry* e = todo.front();
        todo.pop_front();
        const DefParts p = defParts(e->xff);
        for (size_t i = 1; i < p.A.size(); ++i) {
            const uint32_t h = p.A[i][1];
            if (((p.A[i][2] >> 10) & 1u) != 0 || !seen.insert(h).second)
                continue;
            const auto it = pool.find(h);
            if (it == pool.end())
                continue;
            carried.push_back(*it->second.second);
            todo.push_back(it->second.first);
        }
    }
    return carried;
}

// P1's entries of groups 99-102 by hash: (the entry its references are read from, the entry carried), both P1's.
std::map<uint32_t, std::pair<const Entry*, const Entry*>> p1Pool(const GroupSet& p1) {
    std::map<uint32_t, std::pair<const Entry*, const Entry*>> pool;
    for (const int g : kGroups)
        for (const Entry& e : p1.at(g))
            if (e.type != kStageConf && e.type != kStageLayout)
                pool.emplace(e.hash, std::make_pair(&e, &e));
    return pool;
}

// The pack's entries in order: carried first, each entry after every pack entry it names, then `tail`.
Entries orderPack(const Entries& carried, const std::vector<const Entry*>& sorted, const Entries& tail) {
    std::map<uint32_t, const Entry*> have;
    for (const Entry& e : carried)
        have[e.hash] = &e;
    for (const Entry* e : sorted)
        have[e->hash] = e;
    std::set<uint32_t> done;
    Entries order;
    std::function<void(const Entry&)> visit = [&](const Entry& e) {
        if (!done.insert(e.hash).second)
            return;
        for (const uint32_t h : aHashes(e)) {
            const auto it = have.find(h);
            if (it != have.end() && h != e.hash)
                visit(*it->second);
        }
        order.push_back(e);
    };
    for (const Entry& e : carried)
        visit(e);
    for (const Entry* e : sorted)
        visit(*e);
    for (const Entry& e : tail)
        order.push_back(e);
    std::set<uint32_t> seen;
    for (const Entry& e : order)
        if (!seen.insert(e.hash).second)
            fail("the pack holds a hash twice");
    return order;
}

// build_pack: P2's character `p2` over P1's `p1` (groups 99-102 each), the pack's entries in order.
Entries buildPack(const GroupSet& p1, const GroupSet& p2) {
    Decision D = decide(p1, p2);
    const std::vector<Key>& include = D.include;
    std::map<Key, std::pair<int, size_t>>& pick = D.pick;
    std::map<Key, Entry>& out = D.out;
    std::map<uint32_t, uint32_t> hmap = D.hmap;
    auto entryOf = [&](const std::pair<int, size_t>& gi) -> const Entry& { return D.entryOf(gi); };
    Entries carried;
    {
        std::deque<const Entry*> todo;
        std::set<uint32_t> seen;
        for (const Key& k : include) {
            todo.push_back(&entryOf(pick[k]));
            seen.insert(entryOf(pick[k]).hash);
        }
        for (const int g : kGroups)
            for (const Entry& e : p2.at(g))
                if (e.type == kStageLayout) {
                    todo.push_back(&e);
                    seen.insert(e.hash);
                }
        for (const Entry& e : p2.at(99))
            if (e.type == kStageConf) {
                todo.push_back(&e);
                seen.insert(e.hash);
            }
        carried = carryP1(p1Pool(p1), todo, seen);
    }
    const Entry* lays[4] = {};
    const Entry* conf = nullptr;
    for (int gi = 0; gi < 4; ++gi)
        for (const Entry& e : p2.at(kGroups[gi])) {
            if (e.type == kStageLayout) {
                if (lays[gi])
                    fail("expected one StageLayout per group");
                lays[gi] = &e;
            }
            if (e.type == kStageConf && kGroups[gi] == 99) {
                if (conf)
                    fail("expected one StageConf in 99");
                conf = &e;
            }
        }
    if (!lays[0] || !lays[1] || !lays[2] || !lays[3] || !conf)
        fail("expected one StageLayout per group and one StageConf in 99");
    std::vector<Record> recs;
    for (int gi = 1; gi < 4; ++gi)
        for (const Record& r : portableRecords(lays[gi]->xff, kLayoutSize, kLayoutRefs))
            recs.push_back(r);
    Entry merged = *lays[0];
    merged.xff = appendRecords(lays[0]->xff, kLayoutSize, kLayoutRefs, recs);
    auto mr = renameEntry(merged, lays[0]->name() + kSuffix);
    hmap[lays[0]->hash] = mr.second;
    merged = mr.first;
    retarget(merged, hmap);
    Entry sc = renameEntry(*conf, kSlotConf).first;
    if (retarget(sc, hmap) != 1)
        fail("StageConf retargeted other than one row");
    std::vector<Key> sorted(include);
    auto rank = [&](const Key& k) {
        return std::make_pair(std::find(kGroups, kGroups + 4, pick[k].first) - kGroups, pick[k].second);
    };
    std::stable_sort(sorted.begin(), sorted.end(), [&](const Key& a, const Key& b) { return rank(a) < rank(b); });
    std::vector<const Entry*> sortedOut;
    for (const Key& k : sorted)
        sortedOut.push_back(&out[k]);
    return orderPack(carried, sortedOut, {merged, sc});
}

// The second borrowed stage's StageConf: stage 28 (group 24), an alternate shrine cut that no data or code loads.
const char* const kPartsConf = "HOME_BOSS02_CA_DEMO";

// The co-op P2 pack in two stages, as the game splits the player over stage 182 and the parts' 183-185: the player
// pack (build_pack's group 99 share, its own layout, the HOME_E3_DEMO conf) and the parts pack of `parts` (the
// mantle, head and body groups of P2's character in a look or a level) under kPartsConf. Group 99's choices are the
// level-0 build's, so every parts pack binds to the one player pack. Each pack lists what its counted references reach.
std::pair<Entries, Entries> buildSplitPacks(const GroupSet& p1, const GroupSet& p2, const Entries* const parts[3]) {
    Decision D = decide(p1, p2);
    const Entry* lay99 = nullptr;
    const Entry* conf = nullptr;
    std::set<Key> keys99;
    for (const Entry& e : p2.at(99)) {
        if (e.type == kStageLayout) {
            if (lay99)
                fail("expected one StageLayout in 99");
            lay99 = &e;
        } else if (e.type == kStageConf) {
            if (conf)
                fail("expected one StageConf in 99");
            conf = &e;
        } else {
            keys99.insert({e.type, e.name()});
        }
    }
    if (!lay99 || !conf)
        fail("expected one StageLayout and one StageConf in 99");
    std::map<uint32_t, uint32_t> hmap = D.hmap;

    std::vector<Key> playerKeys;
    for (const Key& k : D.include)
        if (D.pick.at(k).first == 99)
            playerKeys.push_back(k);
    std::stable_sort(playerKeys.begin(), playerKeys.end(),
                     [&](const Key& a, const Key& b) { return D.pick.at(a).second < D.pick.at(b).second; });
    Entries player;
    {
        std::deque<const Entry*> todo;
        std::set<uint32_t> seen;
        for (const Key& k : playerKeys) {
            todo.push_back(&D.entryOf(D.pick.at(k)));
            seen.insert(D.entryOf(D.pick.at(k)).hash);
        }
        for (const Entry* e : {lay99, conf}) {
            todo.push_back(e);
            seen.insert(e->hash);
        }
        const Entries carried = carryP1(p1Pool(p1), todo, seen);
        auto lr = renameEntry(*lay99, lay99->name() + kSuffix);
        hmap[lay99->hash] = lr.second;
        Entry lay = lr.first;
        retarget(lay, hmap);
        Entry sc = renameEntry(*conf, kSlotConf).first;
        if (retarget(sc, hmap) != 1)
            fail("StageConf retargeted other than one row");
        std::vector<const Entry*> sorted;
        for (const Key& k : playerKeys)
            sorted.push_back(&D.out.at(k));
        player = orderPack(carried, sorted, {lay, sc});
    }

    // The parts: each key once, the last-loaded copy (build_pack's rule for groups other than 99). A key group 99
    // holds keeps the player pack's choice: its renamed copy, or P1's when the player pack binds to P1's.
    std::vector<Key> pkeys;
    std::map<Key, std::pair<int, size_t>> ppick;
    const Entry* lays[3] = {};
    for (int s = 0; s < 3; ++s)
        for (size_t i = 0; i < parts[s]->size(); ++i) {
            const Entry& e = (*parts[s])[i];
            if (e.type == kStageLayout) {
                if (lays[s])
                    fail("expected one StageLayout per parts group");
                lays[s] = &e;
            }
            if (e.type == kStageConf || e.type == kStageLayout)
                continue;
            const Key k{e.type, e.name()};
            if (!ppick.count(k))
                pkeys.push_back(k);
            ppick[k] = {s, i};
        }
    if (!lays[0] || !lays[1] || !lays[2])
        fail("expected one StageLayout per parts group");
    auto pentry = [&](const Key& k) -> const Entry& { return (*parts[ppick.at(k).first])[ppick.at(k).second]; };
    std::map<Key, const Entry*> take;  // parts-only entries, renamed into the parts pack
    for (const Key& k : pkeys)
        if (!keys99.count(k))
            take[k] = &pentry(k);
    // Every texture a parts model imports is in a pack: the player pack's, or taken here.
    std::map<std::string, std::pair<Key, const Entry*>> exported;
    for (const Entry& e : p2.at(99))
        if (e.type == kTexlist && e.hasPl)
            for (const Sub& s : e.pl.subs)
                if (isXff(s.data))
                    for (const auto& n : xffNames(s.data, false))
                        exported[n.second] = {{e.type, e.name()}, &e};
    for (const Key& k : pkeys) {
        const Entry& e = pentry(k);
        if (e.type == kTexlist && e.hasPl)
            for (const Sub& s : e.pl.subs)
                if (isXff(s.data))
                    for (const auto& n : xffNames(s.data, false))
                        exported[n.second] = {k, &e};
    }
    std::set<std::string> tex = D.tex;
    for (const Key& k : pkeys) {
        const Entry& e = pentry(k);
        if (e.type != kDispObj || !e.hasPl)
            continue;
        for (const Sub& s : e.pl.subs) {
            if (!isXff(s.data))
                continue;
            for (const auto& n : xffNames(s.data, true)) {
                const auto it = exported.find(n.second);
                if (it == exported.end())
                    continue;
                const Key& tk = it->second.first;
                if (!(keys99.count(tk) && D.out.count(tk)))
                    take[tk] = it->second.second;
            }
        }
    }
    for (const auto& kv : take)
        if (kv.second->type == kTexlist && kv.second->hasPl)
            for (const Sub& s : kv.second->pl.subs)
                if (isXff(s.data))
                    for (const auto& n : xffNames(s.data, false))
                        tex.insert(n.second);
    std::map<Key, Entry> pout;
    for (const auto& kv : take) {
        auto r = renameEntry(*kv.second, kv.first.second + kSuffix);
        hmap[kv.second->hash] = r.second;
        Entry& o = pout[kv.first] = r.first;
        const bool texlist = o.type == kTexlist;
        if ((texlist || o.type == kDispObj) && o.hasPl)
            for (Sub& s : o.pl.subs)
                if (isXff(s.data))
                    s.data = respell(s.data, !texlist, tex);
    }
    for (auto& kv : pout)
        retarget(kv.second, hmap);
    std::vector<Key> porder;
    for (const Key& k : pkeys)
        if (pout.count(k) || D.out.count(k))
            porder.push_back(k);
    for (const auto& kv : pout)
        if (!ppick.count(kv.first))
            porder.push_back(kv.first);  // a group 99 texture a parts model names, after the parts' own
    std::vector<const Entry*> sorted;
    for (const Key& k : porder)
        sorted.push_back(pout.count(k) ? &pout.at(k) : &D.out.at(k));
    Entries partsPack;
    {
        // Pool: P1's entries, and the player pack's renamed entries by their disc hash.
        auto pool = p1Pool(p1);
        for (const Key& k : playerKeys)
            pool[D.entryOf(D.pick.at(k)).hash] = {&D.entryOf(D.pick.at(k)), &D.out.at(k)};
        std::deque<const Entry*> todo;
        std::set<uint32_t> seen;
        for (const Key& k : porder) {
            const Entry* e = take.count(k) ? take.at(k) : &D.entryOf(D.pick.at(k));
            todo.push_back(e);
            seen.insert(e->hash);
        }
        for (const Entry* e : {lays[0], lays[1], lays[2], conf}) {
            todo.push_back(e);
            seen.insert(e->hash);
        }
        const Entries carried = carryP1(pool, todo, seen);
        std::vector<Record> recs;
        for (int s = 1; s < 3; ++s)
            for (const Record& r : portableRecords(lays[s]->xff, kLayoutSize, kLayoutRefs))
                recs.push_back(r);
        Entry merged = *lays[0];
        merged.xff = appendRecords(lays[0]->xff, kLayoutSize, kLayoutRefs, recs);
        auto mr = renameEntry(merged, lays[0]->name() + kSuffix);
        std::map<uint32_t, uint32_t> lmap = hmap;
        lmap[lays[0]->hash] = mr.second;
        merged = mr.first;
        retarget(merged, lmap);
        Entry sc = renameEntry(*conf, kPartsConf).first;
        if (retarget(sc, {{lay99->hash, mr.second}}) != 1)
            fail("parts StageConf retargeted other than one row");
        partsPack = orderPack(carried, sorted, {merged, sc});
    }
    return {player, partsPack};
}

}  // namespace p2pack

// ------------------------------------------------------------------------- the ending (LV16)

const char* const kLv16Body = "nmo/player_A_LV16.nmo";
const char* const kLv16Head = "nmo/player_A_head_LV16.nmo";
const char* const kLv16HeadCls = "cloth/player_A_head_LV16.cls";
const char* const kLv16Mantle[2] = {"nmo/player_A_mantle_LV16.nmo", "cloth/player_A_mantle_LV16.cls"};
const char* const kLv16Texsegs[2] = {"texseg_player_A_LV16", "texseg_player_A_head_LV16"};
constexpr int kEndingPlayer[2] = {5, 62};
// Tex groups carrying the ending player: 2 (body and head) and 38 (body: PLAYER_A_LV16, its texseg).
constexpr int kEndingTex[] = {2, 38};

// CURSE_SPELL: how many leading letters a dirt level's spelling of her texture names upper-cases. A tex
// entry already resident under the same hash is shared, not loaded (sheetFileLoadStream pass 1), so a
// level's textures need names of their own, as Wander's carry _LVn; one capital is the co-op P2 pack's.
int curseSpell(const std::string& level) {
    static const std::map<std::string, int> m{{"LV1", 2}, {"LV4", 3}, {"LV8", 4}, {"LV12", 5}};
    return m.at(level);
}

// curse_name
std::string curseName(const std::string& n, const std::string& level = "LV16") {
    std::string out = n;
    int k = level == "LV16" ? static_cast<int>(out.size()) : curseSpell(level);
    for (char& ch : out)
        if (k && ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
            --k;
        }
    return out;
}

// respell_names -> (data, count)
Bytes respellNames(const Bytes& data, bool sect0, const std::set<std::string>& names, int& n,
                   const std::string& level = "LV16") {
    const Decoded d = decode(data);
    Bytes y = data;
    n = 0;
    for (const auto& in : p2pack::xffNames(data, sect0))
        if (names.count(in.second)) {
            const std::string nu = curseName(in.second, level);
            std::copy(nu.begin(), nu.end(), y.begin() + d.w[22] + d.syms[in.first].name);
            ++n;
        }
    return y;
}

// lv16_textures at a dirt level: only the CURSE_SOURCE entries renamed -> (entries, hash map, names)
Entries levelTextures(const Entries& all, const std::string& level, std::map<uint32_t, uint32_t>& hmap,
                      std::set<std::string>& names) {
    Entries tex;
    for (const Entry& t : all) {
        if (hmap.count(t.hash))
            continue;
        const std::string nm = t.name().substr(4);
        if (level != "LV16" && !curseSource().count(nm)) {
            hmap[t.hash] = t.hash;
            tex.push_back(t);
            continue;
        }
        auto r = p2pack::renameEntry(t, "tex_" + curseName(nm, level));
        int k = 0;
        r.first.pl.subs.at(0).data = respellNames(r.first.pl.subs.at(0).data, false, {nm}, k, level);
        if (k != 1)
            fail(t.name() + ": exports respelled " + std::to_string(k));
        hmap[t.hash] = r.second;
        names.insert(nm);
        tex.push_back(r.first);
    }
    return tex;
}

// level_set
LevelSet levelSet(const Bytes& nmoData, const Entry& texseg, const Entries& tex, const std::string& level) {
    LevelSet ls{nmoData, texseg, tex};
    if (level == "LV0")
        return ls;
    std::map<uint32_t, uint32_t> hmap;
    std::set<std::string> names;
    ls.tex = levelTextures(tex, level, hmap, names);
    int k = 0;
    ls.nmo = respellNames(nmoData, true, names, k, level);
    std::vector<uint32_t> rows;
    for (uint32_t a : p2pack::aHashes(texseg))
        rows.push_back(hmap.at(a));
    ls.texseg.xff = texsegBuild(texseg.xff, rows);
    return ls;
}

// horn_nmo
Nmo hornNmo(Source& src) {
    Nmo n(fileOf(src.ents(kEndingPlayer[0]), kLv16Head), true);
    const std::vector<std::string> names = n.texNames();
    const auto ti = std::find(names.begin(), names.end(), "icob_horn");
    if (ti == names.end())
        fail("LV16 head: no icob_horn");
    const uint32_t t = static_cast<uint32_t>(ti - names.begin());
    if (n.geos().at(0).surf != 0 || surfaceTex(n, 0) != t)
        fail("LV16 head: geometry 0 is not the horn");
    const uint32_t toff = n.table(0x40).first;
    put32(n.rodata, n.hdr + 0x64, 1);
    put32(n.rodata, n.hdr + 0x54, 1);
    put32(n.rodata, n.hdr + 0x40, toff + 32 * t);
    put32(n.rodata, n.hdr + 0x44, 1);
    int hr = 0;
    for (NmoRel& r : n.rel)
        if (r.off == n.hdr + 0x40) {
            r.add = toff + 32 * t;
            ++hr;
        }
    if (hr != 1)
        fail("LV16 head: texture table slot not relocated once");
    const uint32_t so = n.table(0x50).first;
    for (uint32_t f : {0x2Cu, 0x3Cu})
        if (n.rd32(so + f) == t)
            put32(n.rodata, so + f, 0);
    const auto ki = std::find(n.names.begin(), n.names.end(), std::string("icob_horn"));
    const uint32_t keep = static_cast<uint32_t>(ki - n.names.begin());
    std::vector<NmoRel> rel;
    for (const NmoRel& r : n.rel)
        if (r.si < n.nloc || r.si == keep)
            rel.push_back(r);
    n.rel = rel;
    return n;
}

// HORN_CONE (cos 15 degrees), HORN_DEPTH, HORN_RING
constexpr double kHornCone = 0.9659258262890683, kHornDepth = 0.004, kHornRing = 0.004;

// surface_points
std::vector<Vec3> surfacePoints(const Nmo& nmo, const std::string& texture) {
    const std::vector<std::string> names = nmo.texNames();
    const auto geos = nmo.geos();
    std::vector<Vec3> out;
    for (const Vert& v : nmoVertices(nmo))
        if (names[surfaceTex(nmo, geos[v.geo].surf)] == texture)
            out.push_back(v.pos);
    return out;
}

double hornDot(const Vec3& a, const Vec3& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// scalp_reach -> false when no point lies in the cone
bool scalpReach(const std::vector<Vec3>& points, const Vec3& d, double& best) {
    bool any = false;
    for (const Vec3& p : points) {
        const double r = hornDot(p, d);
        if (r >= kHornCone * std::sqrt(hornDot(p, p)) && (!any || r > best)) {
            best = r;
            any = true;
        }
    }
    return any;
}

// fit_horns -> scale; t[0] left (x < 0), t[1] right
double fitHorns(const std::vector<Vec3>& herSkin, const std::vector<Vec3>& hisSkin, const std::vector<Vec3>& horn,
                Vec3 t[2]) {
    Vec3 B[2], d[2];
    double rHis[2], rHer[2];
    for (int k = 0; k < 2; ++k) {
        const bool left = k == 0;
        std::vector<Vec3> H;
        for (const Vec3& p : horn)
            if ((p[0] < 0) == left)
                H.push_back(p);
        std::vector<double> d2;
        for (const Vec3& h : H) {
            double m = 0;
            bool any = false;
            for (const Vec3& w : hisSkin) {
                const double e =
                    (h[0] - w[0]) * (h[0] - w[0]) + (h[1] - w[1]) * (h[1] - w[1]) + (h[2] - w[2]) * (h[2] - w[2]);
                if (!any || e < m) {
                    m = e;
                    any = true;
                }
            }
            d2.push_back(m);
        }
        if (H.empty())
            fail("horn base: no vertices on one side");
        const double lim = std::sqrt(*std::min_element(d2.begin(), d2.end())) + kHornRing;
        std::vector<Vec3> ring;
        for (size_t i = 0; i < H.size(); ++i)
            if (std::sqrt(d2[i]) <= lim)
                ring.push_back(H[i]);
        for (int c = 0; c < 3; ++c) {
            double sum = 0;
            for (const Vec3& h : ring)
                sum += h[c];
            B[k][c] = sum / static_cast<double>(ring.size());
        }
        const double n = std::sqrt(hornDot(B[k], B[k]));
        for (int c = 0; c < 3; ++c)
            d[k][c] = B[k][c] / n;
        if (!scalpReach(hisSkin, d[k], rHis[k]) || !scalpReach(herSkin, d[k], rHer[k]))
            fail("horn base: no scalp within the cone");
    }
    const double s = (rHer[0] / rHis[0] + rHer[1] / rHis[1]) / 2;
    for (int k = 0; k < 2; ++k)
        for (int c = 0; c < 3; ++c)
            t[k][c] = (rHer[k] - kHornDepth) * d[k][c] - s * B[k][c];
    return s;
}

// add_horns
Bytes addHorns(const Bytes& headData, Source& src, int nBones) {
    Nmo head(headData, true);
    const Nmo his(fileOf(src.ents(kEndingPlayer[0]), kLv16Head), true);
    Nmo horn = hornNmo(src);
    const std::vector<Vert> hv = nmoVertices(horn);
    std::vector<Vec3> hp;
    for (const Vert& v : hv)
        hp.push_back(v.pos);
    Vec3 t[2];
    const double s = fitHorns(surfacePoints(head, "mono_face_mip"), surfacePoints(his, "wanda_face2_LV16_mip"), hp, t);
    BoneMap bmap;
    for (int b = 0; b < nBones; ++b)
        bmap[b] = {{0, 1.0}};
    rewriteVertices(horn, hv, s, bmap, Warp{}, nBones);
    for (const Vert& v : nmoVertices(horn)) {
        const Vec3& tt = v.pos[0] < 0 ? t[0] : t[1];
        writePos(horn.rodata, v.posOff, {v.pos[0] + tt[0], v.pos[1] + tt[1], v.pos[2] + tt[2]});
    }
    const BBox hb = blockBbox(head);
    Vec3 lo, hi;
    pointsMinMax(nmoVertices(horn), lo, hi);
    const Nmo base = addTextures(head, horn);
    Nmo out = mergeNmo(base, horn);
    out.syms = base.syms;
    out.names = base.names;
    out.preTail = base.preTail;
    out.strTail = base.strTail;
    const uint32_t strips = hb.strips + horn.rd32(horn.table(0x60).first + 24);
    setBounds(out, vmin(hb.lo, lo), vmax(hb.hi, hi), &strips);
    return out.buildBytes();
}

// ------------------------------------------------------------------ the ending's shadow forms

const char* const kShadowDeath = "nmo/player_A_death.nmo";
const char* const kShadowBlack = "nmo/player_A_death2.nmo";
const char* const kShadowPlayable = "nmo/player_A_death2_playable.nmo";
const char* const kShadowPlayableTexseg = "texseg_player_A_death2_playable";
constexpr int kShadowGroups[2] = {6, 137};
// PLAYER_MORPH (group 6): the shell with a second position per vertex (0x68 addr 6); its geometries are his
// face, head hair, brows and body with horns. Subs: OFFSET 91 quadwords, 6 a vertex after the GIF tag.
const char* const kMorph = "nmo/dormin2wander.nmo";
constexpr int kMorphGroup = 6;
const std::vector<double> kMorphOffset{0.0065, 0.0062, 0.0041, 0.0081};
constexpr size_t kMorphSub = 14;
// SHADOW_OFFSET: per shell geometry, the median distance of its vertices to his nearest LV16 body or head vertex.
const std::vector<double>& shadowOffset(const std::string& path) {
    static const std::map<std::string, std::vector<double>> m{{kShadowDeath, {0.010}}, {kShadowBlack, {0.009, 0.0074}}};
    return m.at(path);
}
// SHADOW_SKIP: her textures inside the hull rather than on it.
bool shadowSkip(const std::string& t) {
    static const std::set<std::string> s{"mono_blow", "p_eye", "transparent", "wanda_toothD", "wanda_toothU", "black"};
    return s.count(t) != 0;
}

struct ShadowVert {
    Vec3 pos, nrm;
    Infl infl;
};
using ShadowStrips = std::vector<std::vector<ShadowVert>>;
// role(texture name, is head) -> part index, or -1 for left out
using PartRole = int (*)(const std::string&, bool);

// part_strips: her silhouette sorted into `count` parts by role, body first, the head carried onto KAO.
std::vector<ShadowStrips> partStrips(const Bytes& bodyData, const Bytes& headData, const Skel& skBody, PartRole role,
                                     int count) {
    const int kao = skBody.at("KAO");
    const Mat3 Rk = boneFrame(skBody, kao);
    const Vec3 tk = skBody.pos[kao];
    std::vector<ShadowStrips> out(static_cast<size_t>(count));
    for (int part = 0; part < 2; ++part) {
        const bool isHead = part == 1;
        const Nmo n(isHead ? headData : bodyData, true);
        const std::vector<std::string> names = n.texNames();
        const auto geos = n.geos();
        std::vector<int> sub(static_cast<size_t>(count), -1);
        for (const Vert& v : nmoVertices(n)) {
            const int r = role(names[surfaceTex(n, geos[v.geo].surf)], isHead);
            if (r < 0)
                continue;
            if (!v.nrmKind)
                fail("shadow: a vertex without a normal");
            ShadowVert s;
            if (isHead) {
                s.pos = add(gemvF(Rk, v.pos), tk);
                s.nrm = gemvF(Rk, v.nrm);
                s.infl = {{kao, 1.0}};
            } else {
                s.pos = v.pos;
                s.nrm = v.nrm;
                s.infl = v.infl;
            }
            for (double& c : s.pos)
                c = static_cast<double>(static_cast<float>(c));
            if (v.sub != sub[r]) {
                sub[r] = v.sub;
                out[r].emplace_back();
            }
            out[r].back().push_back(s);
        }
    }
    return out;
}

int shadowRole(const std::string& t, bool head) {
    return shadowSkip(t) ? -1 : (head ? 1 : 0);
}

// morph_role: 0 face, 1 head hair, 2 brows, 3 body and horns; -1 inside the hull.
int morphRole(const std::string& t, bool head) {
    if (head && t == "icob_horn")
        return 3;
    if (head && t == "mono_blow")
        return 2;
    if (shadowSkip(t))
        return -1;
    if (!head)
        return 3;
    return t.rfind("mono_hair", 0) == 0 ? 1 : 0;
}

// closest_on_tris: the triangle (A, A + AB, A + AC) nearest p and the closest point A + v AB + w AC on it
// (Ericson 5.1.5); the first on a tie, a NaN distance never taken.
void closestOnTris(const Vec3& p, const std::vector<Vec3>& A, const std::vector<Vec3>& AB, const std::vector<Vec3>& AC,
                   size_t& j, double& vj, double& wj) {
    double best = std::numeric_limits<double>::infinity();
    j = 0;
    vj = wj = 0.0;
    for (size_t k = 0; k < A.size(); ++k) {
        const Vec3 ap = sub(p, A[k]);
        const double d1 = dot(AB[k], ap), d2 = dot(AC[k], ap);
        const Vec3 bp = sub(ap, AB[k]);
        const double d3 = dot(AB[k], bp), d4 = dot(AC[k], bp);
        const Vec3 cp = sub(ap, AC[k]);
        const double d5 = dot(AB[k], cp), d6 = dot(AC[k], cp);
        const double vc = d1 * d4 - d3 * d2;
        const double vb = d5 * d2 - d1 * d6;
        const double va = d3 * d6 - d5 * d4;
        const double e43 = d4 - d3, e56 = d5 - d6;
        double v, w;
        if (d1 <= 0 && d2 <= 0) {
            v = 0.0;
            w = 0.0;
        } else if (d3 >= 0 && d4 <= d3) {
            v = 1.0;
            w = 0.0;
        } else if (vc <= 0 && d1 >= 0 && d3 <= 0) {
            v = d1 / (d1 - d3);
            w = 0.0;
        } else if (d6 >= 0 && d5 <= d6) {
            v = 0.0;
            w = 1.0;
        } else if (vb <= 0 && d2 >= 0 && d6 <= 0) {
            v = 0.0;
            w = d2 / (d2 - d6);
        } else if (va <= 0 && e43 >= 0 && e56 >= 0) {
            const double wr = e43 / (e43 + e56);
            v = 1.0 - wr;
            w = wr;
        } else {
            const double den = 1.0 / (va + vb + vc);
            v = vb * den;
            w = vc * den;
        }
        double e2 = 0.0;
        for (int c = 0; c < 3; ++c) {
            const double e = p[c] - (A[k][c] + AB[k][c] * v + AC[k][c] * w);
            e2 = c == 0 ? e * e : e2 + e * e;
        }
        if (e2 < best) {
            best = e2;
            j = k;
            vj = v;
            wj = w;
        }
    }
}

// shadow_nmo: geometry i rebuilt from her strips groups[i]; `morph` adds each vertex's second position (his
// key B at the closest point of his key A surface) and splits a strip into subs of at most kMorphSub.
Nmo shadowNmo(const Bytes& data, const std::vector<double>& offsets, const std::vector<ShadowStrips>& groups,
              bool morph = false) {
    Nmo n(data, true);
    const size_t ng = n.geos().size();
    if (ng != offsets.size() || ng != groups.size())
        fail("shadow shell: unexpected geometry count");
    const std::vector<Vert> vs = nmoVertices(n);
    bool any = false;
    Vec3 lo{}, hi{};
    for (size_t gi = 0; gi < ng; ++gi) {
        std::vector<Vec3> H;
        std::vector<const Vert*> gv;
        for (const Vert& v : vs)
            if (v.geo == static_cast<int>(gi)) {
                H.push_back(v.pos);
                gv.push_back(&v);
            }
        const auto uv = nmoUvs(n, static_cast<int>(gi));
        const auto co = nmoColourOffsets(n, static_cast<int>(gi));
        if (uv.size() != H.size() || co.size() != H.size())
            fail("shadow shell: positions, ST and colours differ in count");
        std::vector<Vec3> A, AB, AC, KA, KAB, KAC;
        if (morph) {
            const std::vector<Vec3> K = nmoSecondPositions(n, static_cast<int>(gi));
            if (K.size() != H.size())
                fail("morph: positions and second positions differ in count");
            for (const auto& t : meshTris(gv)) {
                const Vec3 ab = sub(H[t[1]], H[t[0]]), ac = sub(H[t[2]], H[t[0]]);
                const Vec3 nn = cross(ab, ac);
                if (!(dot(nn, nn) > 0))
                    continue;
                A.push_back(H[t[0]]);
                AB.push_back(ab);
                AC.push_back(ac);
                KA.push_back(K[t[0]]);
                KAB.push_back(sub(K[t[1]], K[t[0]]));
                KAC.push_back(sub(K[t[2]], K[t[0]]));
            }
        }
        std::map<Vec3, Vec3> acc;
        for (const auto& strip : groups[gi])
            for (const ShadowVert& s : strip) {
                auto it = acc.find(s.pos);
                if (it == acc.end())
                    acc.emplace(s.pos, s.nrm);
                else
                    it->second = add(it->second, s.nrm);
            }
        const auto sb = stripBlocks(n, static_cast<int>(gi));
        std::vector<Bytes> nb;
        std::vector<size_t> counts;
        for (const auto& strip : groups[gi]) {
            std::vector<LockVert> vl;
            for (const ShadowVert& s : strip) {
                const Vec3& m = acc.at(s.pos);
                const double ln = std::sqrt(dot(m, m));
                const Vec3 d = ln > 1e-12 ? Vec3{m[0] / ln, m[1] / ln, m[2] / ln} : s.nrm;
                Vec3 x;
                for (int c = 0; c < 3; ++c)
                    x[c] = static_cast<double>(static_cast<float>(s.pos[c] + offsets[gi] * d[c]));
                size_t j = 0;
                double best = 0;
                for (size_t k = 0; k < H.size(); ++k) {
                    const double e0 = H[k][0] - x[0], e1 = H[k][1] - x[1], e2 = H[k][2] - x[2];
                    const double e = e0 * e0 + e1 * e1 + e2 * e2;
                    if (k == 0 || e < best) {
                        best = e;
                        j = k;
                    }
                }
                LockVert lv;
                lv.pos = x;
                lv.nrm = s.nrm;
                lv.s = static_cast<int16_t>(std::lround(uv[j].first * 4096.0));
                lv.t = static_cast<int16_t>(std::lround(uv[j].second * 4096.0));
                std::copy(n.rodata.begin() + co[j], n.rodata.begin() + co[j] + 4, lv.rgba);
                lv.infl = s.infl;
                if (morph) {
                    size_t t = 0;
                    double tv = 0, tw = 0;
                    closestOnTris(x, A, AB, AC, t, tv, tw);
                    for (int c = 0; c < 3; ++c)
                        lv.posb[c] =
                            static_cast<double>(static_cast<float>(KA[t][c] + KAB[t][c] * tv + KAC[t][c] * tw));
                }
                vl.push_back(lv);
                lo = any ? vmin(lo, x) : x;
                hi = any ? vmax(hi, x) : x;
                any = true;
            }
            for (size_t s0 = 0;; s0 += kMorphSub - 2) {
                const size_t e0 = morph ? std::min(vl.size(), s0 + kMorphSub) : vl.size();
                const std::vector<LockVert> part(vl.begin() + static_cast<std::int32_t>(s0),
                                                 vl.begin() + static_cast<std::int32_t>(e0));
                nb.push_back(encodeSub(sb.second.at(0), part));
                counts.push_back(part.size());
                if (!morph || s0 + kMorphSub >= vl.size())
                    break;
            }
        }
        rebuildStrip(n, static_cast<int>(gi), sb.first, nb, counts);
    }
    uint32_t strips = 0;
    const uint32_t gt = n.table(0x60).first;
    for (size_t gi = 0; gi < ng; ++gi)
        strips += n.rd32(gt + 32 * gi + 24);
    setBounds(n, lo, hi, &strips);
    return n;
}

// shadow_playable
Bytes shadowPlayable(const Nmo& shell, const Bytes& bodyData, const Bytes& headData, const Skel& skBody, int nHeadBones,
                     const std::set<std::string>& names) {
    const int kao = skBody.at("KAO");
    Nmo head(headData, true);
    BoneMap bmap;
    for (int b = 0; b < nHeadBones; ++b)
        bmap[b] = {{kao, 1.0}};
    rewriteVertices(head, nmoVertices(head), 1.0, bmap, kaoWarp(boneFrame(skBody, kao), skBody.pos[kao], eye()),
                    static_cast<int>(skBody.names.size()));
    const BBox bb = blockBbox(shell);
    Vec3 lo = bb.lo, hi = bb.hi;
    uint32_t strips = bb.strips;
    Nmo out = shell;
    const Nmo body(bodyData, true);
    for (const Nmo* extra : std::initializer_list<const Nmo*>{&body, &head}) {
        Vec3 elo, ehi;
        pointsMinMax(nmoVertices(*extra), elo, ehi);
        lo = vmin(lo, elo);
        hi = vmax(hi, ehi);
        const uint32_t gt = extra->table(0x60).first;
        for (uint32_t gi = 0; gi < extra->table(0x60).second; ++gi)
            strips += extra->rd32(gt + 32 * gi + 24);
        const Nmo base = addTextures(out, *extra);
        Nmo merged = mergeNmo(base, *extra);
        merged.syms = base.syms;
        merged.names = base.names;
        merged.preTail = base.preTail;
        merged.strTail = base.strTail;
        out = Nmo(merged.buildBytes(), true);
    }
    setBounds(out, lo, hi, &strips);
    int k = 0;
    return respellNames(out.buildBytes(), true, names, k);
}

// convert_ending
std::vector<std::string> convertEnding(Source& src, const Recipe& rc, Output& out, const Bytes& bodyData,
                                       const Bytes& headData, const Bytes& clsData, const FileMap& skelFiles,
                                       const std::pair<Entry, Entries>& tsBody, const std::pair<Entry, Entries>& tsHead,
                                       int nHeadBones, const FileMap& hulls) {
    CurseCache cache;
    Entries all = curseTextures(src, tsBody.second, "LV16", cache);
    const Entries th = curseTextures(src, tsHead.second, "LV16", cache);
    all.insert(all.end(), th.begin(), th.end());
    std::map<uint32_t, uint32_t> hmap;
    std::set<std::string> names;
    Entries tex = levelTextures(all, "LV16", hmap, names);
    const Entry* horn = nullptr;
    for (const Entry& e : src.ents(kEndingPlayer[0]))
        if (e.type == 1 && e.name() == "tex_icob_horn")
            horn = &e;
    if (!horn)
        fail("no tex_icob_horn");
    tex.push_back(*horn);
    std::vector<uint32_t> hb, hh;
    for (uint32_t a : p2pack::aHashes(tsBody.first))
        hb.push_back(hmap.at(a));
    for (uint32_t a : p2pack::aHashes(tsHead.first))
        hh.push_back(hmap.at(a));
    hh.push_back(horn->hash);
    std::map<std::string, Bytes> texsegs{{kLv16Texsegs[0], texsegBuild(tsBody.first.xff, hb)},
                                         {kLv16Texsegs[1], texsegBuild(tsHead.first.xff, hh)}};
    int kh = 0, kb = 0;
    const Bytes horned = addHorns(headData, src, nHeadBones);
    const Bytes head16 = respellNames(horned, true, names, kh);
    const Bytes body16 = respellNames(bodyData, true, names, kb);
    const Skel sk(fileOf(src.ents(rc.skelGroup), "skel/player_A.skb"));
    FileMap filesAll{{kLv16Body, body16}, {kLv16Head, head16}, {kLv16HeadCls, clsData}};
    collapseNmo(fileOf(src.ents(kEndingPlayer[0]), kLv16Mantle[0]), filesAll[kLv16Mantle[0]]);
    {
        ClsStats st;
        filesAll[kLv16Mantle[1]] = collapseCls(fileOf(src.ents(kEndingPlayer[0]), kLv16Mantle[1]), sk.at("MUNE"), st);
    }
    collapseNmo(fileOf(src.ents(kEndingPlayer[0]), "nmo/fringe.nmo"), filesAll["nmo/fringe.nmo"]);
    filesAll.insert(hulls.begin(), hulls.end());
    const Skel skBody(skelFiles.empty() ? fileOf(src.ents(rc.skelGroup), "skel/player_A.skb")
                                        : skelFiles.at("skel/player_A.skb"));
    const std::vector<ShadowStrips> sp = partStrips(bodyData, headData, skBody, shadowRole, 2);
    for (const char* p : {kShadowDeath, kShadowBlack}) {
        std::vector<ShadowStrips> groups;
        if (shadowOffset(p).size() == 1) {
            groups.push_back(sp[0]);
            groups[0].insert(groups[0].end(), sp[1].begin(), sp[1].end());
        } else
            groups = {sp[1], sp[0]};
        filesAll[p] = shadowNmo(fileOf(src.ents(kEndingPlayer[0]), p), shadowOffset(p), groups).buildBytes();
    }
    filesAll[kMorph] = shadowNmo(fileOf(src.ents(kMorphGroup), kMorph), kMorphOffset,
                                 partStrips(bodyData, horned, skBody, morphRole, 4), true)
                           .buildBytes();
    const Nmo shell(filesAll.at(kShadowBlack), true);
    filesAll[kShadowPlayable] = shadowPlayable(shell, bodyData, horned, skBody, nHeadBones, names);
    {
        const Entries& pe = src.ents(kShadowGroups[1]);
        const std::vector<std::string> st = shell.texNames();
        const Entry* tsP = nullptr;
        const Entry* shellTex = nullptr;
        int nts = 0, ntex = 0;
        for (const Entry& e : pe) {
            if (e.type == 2 && e.name() == kShadowPlayableTexseg) {
                tsP = &e;
                ++nts;
            }
            if (e.type == 1 && e.name().size() >= 4 &&
                std::find(st.begin(), st.end(), e.name().substr(4)) != st.end()) {
                shellTex = &e;
                ++ntex;
            }
        }
        if (nts != 1 || ntex != 1)
            fail("group 137: playable texseg or shell texture not found once");
        std::vector<uint32_t> hp{shellTex->hash};
        for (const std::vector<uint32_t>* v : {&hb, &hh})
            for (uint32_t h : *v)
                if (std::find(hp.begin(), hp.end(), h) == hp.end())
                    hp.push_back(h);
        texsegs[kShadowPlayableTexseg] = texsegBuild(tsP->xff, hp);
    }
    struct Target {
        std::string key, fn;
        const Bytes* orig;
    };
    std::vector<Target> targets;
    for (int g : kEndingPlayer)
        targets.push_back({std::to_string(g), groupFile(g), &src.blob(g)});
    for (int g : kShadowGroups)
        targets.push_back({std::to_string(g), groupFile(g), &src.blob(g)});
    for (int tg : kEndingTex)
        for (int l = 1; l <= 5; ++l) {
            char fn[32];
            std::snprintf(fn, sizeof fn, "t%04d_%d.bin", tg, l);
            targets.push_back({"tex " + std::to_string(tg) + "." + std::to_string(l), fn, &src.texBlob(tg, l)});
        }
    std::vector<std::string> lines;
    for (const Target& t : targets) {
        const Entries ents = parseGroup(*t.orig);
        std::set<std::string> paths, tsn;
        for (const Entry& e : ents) {
            if (e.hasPl)
                for (const Sub& s : e.pl.subs)
                    paths.insert(rstripNul(s.path));
            if (e.type == 2)
                tsn.insert(e.name());
        }
        FileMap files;
        for (const auto& kv : filesAll)
            if (paths.count(kv.first))
                files.insert(kv);
        std::map<std::string, Bytes> segs;
        std::set<uint32_t> want;
        for (const auto& kv : texsegs)
            if (tsn.count(kv.first)) {
                segs.insert(kv);
                const DefParts p = defParts(kv.second);
                for (size_t i = 1; i < p.A.size(); ++i)
                    want.insert(p.A[i][1]);
            }
        Entries mine;
        for (const Entry& e : tex)
            if (want.count(e.hash))
                mine.push_back(e);
        for (const Entry& e : ents)
            if (e.type == 1 && want.count(e.hash))
                mine.push_back(e);
        Bytes blob = segs.empty() ? replaceSubs(*t.orig, files) : rebuildAltarGroup(*t.orig, files, segs, mine);
        if (!skelFiles.empty()) {
            size_t n = 0;
            blob = replaceSkel(blob, skelFiles, n);
            if (n != skelFiles.size())
                fail(t.key + ": skeleton files not all replaced");
        }
        out.files[t.fn] = blob;
        lines.push_back(t.key + " = " + t.fn);
    }
    return lines;
}

void writeFile(const std::filesystem::path& p, const Bytes& b) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f)
        fail("cannot write " + p.filename().string());
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
    if (!f)
        fail("write failed");
}

}  // namespace

std::string convert(const Recipe& recipe, const ReadFn& read, const std::filesystem::path& outDir, const LogFn& log) {
    try {
        Source src(read);
        Output out;
        out.dir = outDir;
        const std::vector<std::string> lines = convertAll(src, recipe, out, log);
        {
            // Co-op P2 packs: this character as P2 beside Wander, and Wander beside it.
            p2pack::GroupSet disc, mine;
            for (const int g : p2pack::kGroups) {
                disc[g] = src.ents(g);
                mine[g] = parseGroup(out.files.at(groupFile(g)));
            }
            out.files["p2_" + recipe.name + ".bin"] = writeGroup(p2pack::buildPack(disc, mine));
            out.files["p2_wander.bin"] = writeGroup(p2pack::buildPack(mine, disc));
            log("co-op P2 packs done");
        }
        std::error_code ec;
        std::filesystem::create_directories(outDir, ec);
        if (ec)
            fail("cannot create the output folder");
        for (const auto& kv : out.files)
            writeFile(outDir / kv.first, kv.second);
        writeFile(outDir / ".converter", bytesOf(stamp(recipe)));
        std::string overlay;
        for (const std::string& l : lines)
            overlay += l + "\n";
        writeFile(outDir / "overlay.txt", bytesOf(overlay));
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

std::string readPlayerJoints(const ReadFn& read, PlayerJoints& out) {
    try {
        Source src(read);
        const Bytes& skb = fileOf(src.ents(monoRecipe().skelGroup), "skel/player_A.skb");
        const SkbLayout l = skbLayout(skb);
        const auto joint = [&](size_t rec, size_t parentAt) {
            PlayerJoints::Joint j;
            j.parent = static_cast<int32_t>(u32(skb, rec + parentAt));
            for (int k = 0; k < 3; ++k)
                j.offset[k] = static_cast<float>(f32(skb, rec + 16 + 4 * k));
            return j;
        };
        out = {};
        for (const uint32_t rec : l.bones)
            out.bones.push_back(joint(rec, 0x38));
        for (const auto& o : l.opts)
            out.options.push_back(joint(o.first, 0x30));
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

std::string riderLookStamp(const std::string& look) {
    return "aom-rider-look 1 wander " + look + " RETAIL PAL SCES_533.26\n";
}

// Each level group rebuilt from its own blob with one level's
// mesh, texseg, textures and cloth (corrupted: group 5's LV16; clean: LV0's, groups 100-102), so its SWITCH, motion
// and control defs stay the disc's. A group that is its own source is left to the disc.
std::string convertRiderLook(const std::string& look, const ReadFn& read, const std::filesystem::path& outDir,
                             const LogFn& log) {
    try {
        struct From {
            int group;
            std::string nmo, texseg, cls;
        };
        From from[3];
        if (look == "corrupted") {
            from[0] = {kEndingPlayer[0], kLv16Body, kLv16Texsegs[0], ""};
            from[1] = {kEndingPlayer[0], kLv16Head, kLv16Texsegs[1], kLv16HeadCls};
            from[2] = {kEndingPlayer[0], kLv16Mantle[0], "texseg_player_A_mantle_LV16", kLv16Mantle[1]};
        } else if (look == "clean") {
            from[0] = {100, "nmo/player_A.nmo", "texseg_player_A", ""};
            from[1] = {101, "nmo/player_A_head.nmo", "texseg_player_A_head", "cloth/player_A_head.cls"};
            from[2] = {102, "nmo/player_A_mantle.nmo", "texseg_player_A_mantle", "cloth/player_A_mantle.cls"};
        } else {
            fail("no rider look " + look);
        }
        static const int kLevels[3][5] = {
            {100, 104, 105, 106, 107}, {101, 108, 109, 110, 111}, {102, 112, 113, 114, 115}};
        Source src(read);
        Output out;
        std::string overlay = "# Wander's " + look + " look in every level's player groups (skins, rider_look)\n";
        int n = 0;
        for (int k = 0; k < 3; ++k) {
            const Entries& se = src.ents(from[k].group);
            const auto ts = texsegClosure(se, from[k].texseg);
            const Bytes& nmo = fileOf(se, from[k].nmo);
            const Bytes* cls = from[k].cls.empty() ? nullptr : &fileOf(se, from[k].cls);
            for (const int g : kLevels[k]) {
                if (g == from[k].group)
                    continue;
                out.files[groupFile(g)] = rebuildGroup(src.blob(g), nmo, ts.first, ts.second, cls);
                overlay += std::to_string(g) + " = " + groupFile(g) + "\n";
                ++n;
            }
        }
        log("rider look " + look + ": " + std::to_string(n) + " level groups");
        std::error_code ec;
        std::filesystem::create_directories(outDir, ec);
        if (ec)
            fail("cannot create the output folder");
        for (const auto& kv : out.files)
            writeFile(outDir / kv.first, kv.second);
        writeFile(outDir / ".converter", bytesOf(riderLookStamp(look)));
        writeFile(outDir / "overlay.txt", bytesOf(overlay));
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

std::string characterLookStamp(const std::string& look, const std::string& name, const std::string& characterStamp) {
    return "aom-rider-look 1 " + name + " " + look + " of " + characterStamp;
}

// The route of convertRiderLook from a converted character's folder.
// Each body and head level group is rebuilt from the character's own blob, so her skeleton, hulls and skirt bones
// stay; her mantle groups are collapsed at every level and are left as they are.
std::string convertCharacterLook(const std::string& look, const std::string& name,
                                 const std::filesystem::path& characterDir, const std::filesystem::path& outDir,
                                 const LogFn& log) {
    try {
        std::map<int, Bytes> blobs;
        std::map<int, Entries> ents;
        const auto blob = [&](int g) -> const Bytes& {
            auto it = blobs.find(g);
            if (it != blobs.end())
                return it->second;
            std::ifstream f(characterDir / groupFile(g), std::ios::binary);
            if (!f)
                fail(name + " has no " + groupFile(g));
            return blobs[g] = Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        };
        const auto groupEnts = [&](int g) -> const Entries& {
            auto it = ents.find(g);
            return it != ents.end() ? it->second : ents[g] = parseGroup(blob(g));
        };
        const auto only = [&](int g, uint32_t type) -> const Entry& {
            const Entry* one = nullptr;
            for (const Entry& e : groupEnts(g))
                if (e.type == type) {
                    if (one)
                        fail(groupFile(g) + ": more than one entry of type " + std::to_string(type));
                    one = &e;
                }
            if (!one)
                fail(groupFile(g) + ": no entry of type " + std::to_string(type));
            return *one;
        };
        struct From {
            Bytes nmo, cls;
            std::pair<Entry, Entries> ts;
        };
        From from[2];
        std::vector<int> levels[2];
        if (look == "corrupted") {
            const Entries& e5 = groupEnts(kEndingPlayer[0]);
            from[0] = {fileOf(e5, kLv16Body), {}, texsegClosure(e5, kLv16Texsegs[0])};
            from[1] = {fileOf(e5, kLv16Head), fileOf(e5, kLv16HeadCls), texsegClosure(e5, kLv16Texsegs[1])};
            levels[0] = {100, 104, 105, 106, 107};
            levels[1] = {101, 108, 109, 110, 111};
        } else if (look == "clean") {
            for (int k = 0; k < 2; ++k) {
                const int g = 100 + k;
                const Entry& d = only(g, 117);
                if (d.pl.subs.size() != 1)
                    fail(groupFile(g) + ": dispobj with more than one mesh");
                from[k].nmo = d.pl.subs[0].data;
                from[k].ts = texsegClosure(groupEnts(g), only(g, 2).name());
            }
            from[1].cls = only(101, 124).pl.subs.at(0).data;
            levels[0] = {104, 105, 106, 107};
            levels[1] = {108, 109, 110, 111};
        } else {
            fail("no rider look " + look);
        }
        Output out;
        std::string overlay = "# " + name + "'s " + look + " look in every level's player groups (skins, rider_look)\n";
        for (int k = 0; k < 2; ++k)
            for (const int g : levels[k]) {
                out.files[groupFile(g)] =
                    rebuildGroup(blob(g), from[k].nmo, from[k].ts.first, from[k].ts.second, k ? &from[k].cls : nullptr);
                overlay += std::to_string(g) + " = " + groupFile(g) + "\n";
            }
        if (look == "corrupted") {
            // Her dirt levels' cloak dresses are in her folder; the LV16 CLUT has none there.
            std::map<std::string, Bytes> d0, d16;
            for (const Entry& e : groupEnts(100))
                if (e.type == 1)
                    d0[e.name().substr(4)] = e.pl.subs.at(0).data;
            for (const Entry& e : from[0].ts.second) {
                std::string n = e.name().substr(4);
                for (char& c : n)
                    c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
                d16[n] = e.pl.subs.at(0).data;
            }
            std::map<std::string, std::vector<char>> masks;
            for (const char* n : kDressParts) {
                if (!d0.count(n) || !d16.count(n))
                    fail(std::string("dress texture ") + n + " absent");
                masks[n] = shamanMask(n, d0.at(n));
            }
            std::vector<DressRec> recs;
            Bytes nto;
            cloakDressLevel(d16, masks, recs, nto);
            out.files["cloak_dress.bin"] = cloakDressWrite(recs, nto);
        }
        log("rider look " + look + " of " + name + ": " + std::to_string(levels[0].size() + levels[1].size()) +
            " level groups");
        std::ifstream sf(characterDir / ".converter", std::ios::binary);
        const std::string characterStamp((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>());
        std::error_code ec;
        std::filesystem::create_directories(outDir, ec);
        if (ec)
            fail("cannot create the output folder");
        for (const auto& kv : out.files)
            writeFile(outDir / kv.first, kv.second);
        writeFile(outDir / ".converter", bytesOf(characterLookStamp(look, name, characterStamp)));
        writeFile(outDir / "overlay.txt", bytesOf(overlay));
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

// The one-stage co-op P2 pack of any pair.
std::string convertCoopPack(const ReadFn& read, const std::filesystem::path& p1Dir, const std::filesystem::path& p2Dir,
                            const std::filesystem::path& out) {
    try {
        Source src(read);
        const auto base = [&](const std::filesystem::path& dir, int g) {
            if (dir.empty())
                return src.ents(g);
            std::ifstream f(dir / groupFile(g), std::ios::binary);
            if (!f)
                fail("no " + groupFile(g));
            return parseGroup(Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
        };
        p2pack::GroupSet p1, p2;
        for (const int g : p2pack::kGroups) {
            p1[g] = base(p1Dir, g);
            p2[g] = base(p2Dir, g);
        }
        std::filesystem::path tmp = out;
        tmp += ".tmp";
        writeFile(tmp, writeGroup(p2pack::buildPack(p1, p2)));
        std::error_code ec;
        std::filesystem::rename(tmp, out, ec);
        if (ec)
            fail("cannot move the pack in place: " + ec.message());
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

// The co-op P2 pack in two stages (p2pack::buildSplitPacks), P2's
// parts from the groups `parts` (mantle, head, body), each from P2's look folder when it has the group.
std::string convertCoopSplitPacks(const ReadFn& read, const std::filesystem::path& p1Dir,
                                  const std::filesystem::path& p2Dir, const std::filesystem::path& p2LookDir,
                                  const int parts[3], const std::filesystem::path& playerOut,
                                  const std::filesystem::path& partsOut) {
    try {
        Source src(read);
        const auto fromFile = [](const std::filesystem::path& p) {
            std::ifstream f(p, std::ios::binary);
            if (!f)
                fail("no " + p.filename().string());
            return parseGroup(Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
        };
        const auto base = [&](const std::filesystem::path& dir, int g) {
            return dir.empty() ? src.ents(g) : fromFile(dir / groupFile(g));
        };
        p2pack::GroupSet p1, p2;
        for (const int g : p2pack::kGroups) {
            p1[g] = base(p1Dir, g);
            p2[g] = base(p2Dir, g);
        }
        Entries sets[3];
        const Entries* ptrs[3];
        for (int s = 0; s < 3; ++s) {
            std::error_code ec;
            sets[s] = !p2LookDir.empty() && std::filesystem::is_regular_file(p2LookDir / groupFile(parts[s]), ec)
                          ? fromFile(p2LookDir / groupFile(parts[s]))
                          : base(p2Dir, parts[s]);
            ptrs[s] = &sets[s];
        }
        const auto packs = p2pack::buildSplitPacks(p1, p2, ptrs);
        const auto put = [](const std::filesystem::path& out, const Entries& ents) {
            if (out.empty())
                return;
            std::filesystem::path tmp = out;
            tmp += ".tmp";
            writeFile(tmp, writeGroup(ents));
            std::error_code ec;
            std::filesystem::rename(tmp, out, ec);
            if (ec)
                fail("cannot move the pack in place: " + ec.message());
        };
        put(playerOut, packs.first);
        put(partsOut, packs.second);
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

}  // namespace character
}  // namespace kernel
