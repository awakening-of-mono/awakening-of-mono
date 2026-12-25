#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <utility>
#include "xff.h"
#include "asset_jobs_backend.h"

namespace manager {

struct MeshVertex {
    float px, py, pz;      // position
    float nx, ny, nz;      // normal
    float u, v;            // UV
    float u2 = 0, v2 = 0;  // second ST set (zw of the V4-16 ST slot): a multi-texture surface's pass 2
    uint8_t joints[4];     // bone indices (JOINTS_0)
    float weights[4];      // bone weights (WEIGHTS_0)
    uint8_t color[4] = {128, 128, 128, 128};  // vertex RGBA (GS modulate; 128 = 1.0)
    bool lit = false;                         // strip uses a lit VU1 layout (STCYCL cycle >= 4: a normal in slot 2)
    // UNPACK addr 6: the morph displacement VU1 programs 5/6 add times VU 996.x (entry 0xF0).
    float dx = 0, dy = 0, dz = 0;
    bool batchFirst = false;  // vertex 0 of its sub-strip, the one VU1 batch an MSCNT runs over
};

struct MeshSurface {
    uint32_t surfaceIndex = 0;
    // Subgeometry entry +0x04: modelDisp draws the entry only at this LOD level (0x4006B910).
    int32_t lod = 0;
    uint32_t textureIndex = 0;
    std::string textureName;
    uint64_t gsAlpha = 0;
    uint64_t gsTest = 0;
    uint64_t gsClamp = 0;
    // PRIM of the strips' GIFtag (PRE set; VU1 microcode 0 passes the tag through unchanged).
    // Bit 5 is FGE. 0xFFFF = no tag seen. A two-pass strip re-unpacks its tag before the second
    // MSCNT with CTXT set: that PRIM is gsPrim2.
    uint16_t gsPrim = 0xFFFF;
    uint16_t gsPrim2 = 0xFFFF;
    bool multiTexture = false;
    // Flag bit 5 with bit 12 clear: getModelDisplayLayerIndex picks an environment entry (MSCAL 0x20..0x28),
    // whose second pass draws +0x3C with ST the microcode generates (GsMeshBackend::submitEnvPass).
    // modelSetSurface requests both textures for it whatever its kind.
    bool envMap = false;
    // The strips unpack ST under STMOD 1 (offset), so VU1 reads ST + the VIF row the texture's
    // register packet loads (texTransResolve's STROW).
    bool stOffset = false;
    uint32_t textureIndex2 = 0;
    uint64_t gsAlpha2 = 0, gsClamp2 = 0;
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;  // triangle list
};

// In-RAM NTO2 texture blob for a relocated NMO (parallel to textureNames). The relocated tex
// entry's resource ptr (+0x10) -> resStruct; resStruct+0x20 = NTO2 blob, resStruct+0x1c = its XFF
// container (whose +0x14 holds the blob size). 0 addr => no in-RAM texture (use white fallback).
struct InRamTexture {
    uintptr_t ntoAddr = 0;  // host pointer to the 'NTO2' blob (1:1 ps2mem)
    uint32_t ntoSize = 0;
};

struct NmoModel {
    std::vector<MeshSurface> surfaces;
    std::vector<std::string> textureNames;
    std::vector<InRamTexture> inRamTextures;  // relocated path only; parallel to textureNames
};

struct VifSubStrip {
    std::vector<float> px, py, pz;
    std::vector<float> dx, dy, dz;
    std::vector<float> snx, sny, snz;
    std::vector<uint8_t> cr, cg, cb, ca;  // vertex RGBA (0x6e blocks; GS 128 = identity)
    std::vector<float> su, sv;
    std::vector<float> su2, sv2;
    std::vector<uint8_t> boneIdx;                  // first/dominant influence (back-compat)
    std::vector<std::array<uint8_t, 4>> boneIdxN;  // up to 4 influences per vertex
    std::vector<std::array<float, 4>> boneWgtN;    // parallel weights (frac of each float)
    bool lit = false;
    // Empties every array but keeps its capacity, so one scratch serves every strip of a load.
    void clear() {
        px.clear();
        py.clear();
        pz.clear();
        dx.clear();
        dy.clear();
        dz.clear();
        snx.clear();
        sny.clear();
        snz.clear();
        cr.clear();
        cg.clear();
        cb.clear();
        ca.clear();
        su.clear();
        sv.clear();
        su2.clear();
        sv2.clear();
        boneIdx.clear();
        boneIdxN.clear();
        boneWgtN.clear();
        lit = false;
    }
};

// Appends one sub-strip as vertices plus a triangle list (degenerate triangles dropped).
inline void emitVifSubStrip(const VifSubStrip& strip, std::vector<MeshVertex>& outVerts,
                            std::vector<uint32_t>& outIndices) {
    size_t vertCount = strip.px.size();
    if (vertCount < 3)
        return;

    uint32_t stripBase = static_cast<uint32_t>(outVerts.size());

    for (size_t i = 0; i < vertCount; i++) {
        MeshVertex mv{};
        mv.px = strip.px[i];
        mv.py = strip.py[i];
        mv.pz = strip.pz[i];
        mv.batchFirst = i == 0;
        if (i < strip.dx.size()) {
            mv.dx = strip.dx[i];
            mv.dy = strip.dy[i];
            mv.dz = strip.dz[i];
        }
        mv.lit = strip.lit;
        mv.nx = i < strip.snx.size() ? strip.snx[i] : 0.0f;
        mv.ny = i < strip.sny.size() ? strip.sny[i] : 1.0f;
        mv.nz = i < strip.snz.size() ? strip.snz[i] : 0.0f;
        if (i < strip.cr.size()) {
            mv.color[0] = strip.cr[i];
            mv.color[1] = strip.cg[i];
            mv.color[2] = strip.cb[i];
            mv.color[3] = strip.ca[i];
        }
        mv.u = i < strip.su.size() ? strip.su[i] : 0.0f;
        mv.v = i < strip.sv.size() ? strip.sv[i] : 0.0f;
        mv.u2 = i < strip.su2.size() ? strip.su2[i] : 0.0f;
        mv.v2 = i < strip.sv2.size() ? strip.sv2[i] : 0.0f;
        if (i < strip.boneIdxN.size()) {
            // Multi-influence: carry all decoded (bone, weight) pairs through to skinning.
            for (int k = 0; k < 4; k++) {
                mv.joints[k] = strip.boneIdxN[i][k];
                mv.weights[k] = strip.boneWgtN[i][k];
            }
        } else {
            mv.joints[0] = i < strip.boneIdx.size() ? strip.boneIdx[i] : 0;
            mv.joints[1] = mv.joints[2] = mv.joints[3] = 0;
            mv.weights[0] = 1.0f;
            mv.weights[1] = mv.weights[2] = mv.weights[3] = 0.0f;
        }
        outVerts.push_back(mv);
    }

    // Triangle strip to triangle list with degenerate filtering
    for (size_t j = 0; j + 2 < vertCount; j++) {
        uint32_t a = stripBase + static_cast<uint32_t>(j);
        uint32_t b = stripBase + static_cast<uint32_t>(j + 1);
        uint32_t c = stripBase + static_cast<uint32_t>(j + 2);

        // Skip degenerate triangles
        auto& va = outVerts[a];
        auto& vb = outVerts[b];
        auto& vc = outVerts[c];
        if (va.px == vc.px && va.py == vc.py && va.pz == vc.pz)
            continue;
        if (va.px == vb.px && va.py == vb.py && va.pz == vb.pz)
            continue;
        if (vb.px == vc.px && vb.py == vc.py && vb.pz == vc.pz)
            continue;

        if (j % 2 == 0) {
            outIndices.push_back(a);
            outIndices.push_back(b);
            outIndices.push_back(c);
        } else {
            outIndices.push_back(c);
            outIndices.push_back(b);
            outIndices.push_back(a);
        }
    }
}

// Parse a VIF strip block, extracting sub-strips with bone data. Each sub-strip is emitted as it
// closes; nothing in the walk reads the output, so the result equals converting them all at the end.
inline void parseVifStrip(const uint8_t* data, size_t start, size_t stripSize, std::vector<MeshVertex>& outVerts,
                          std::vector<uint32_t>& outIndices, uint16_t* outPrim = nullptr, bool* outStOffset = nullptr,
                          uint16_t* outPrim2 = nullptr) {
    thread_local VifSubStrip cur;
    cur.clear();

    size_t pos = start + 12;  // dormin skips first 12 bytes
    size_t end = start + stripSize;
    uint8_t curBoneIdx = 0;
    // STCYCL cycle = quadwords per vertex, and so the VU1 loop: 3 = pos/ST/colour, unlit (microcode 0
    // 0x10A8); 4 = pos/normal/ST/colour, lit (0x1778); 5 = the skinned layout (+ weights). The
    // UNPACK address (low byte) is the slot within the vertex, the tag in slot 0.
    uint32_t cycle = 0;
    uint32_t stmod = 0;
    // The skipped words are STCYCL, BASE, OFFSET: the strip's STCYCL is the first of them.
    for (size_t k = start; k + 4 <= pos && k + 4 <= end; k += 4)
        if (data[k + 3] == 0x01 && data[k + 2] == 0)
            cycle = data[k];

    while (pos < end - 3) {
        uint8_t a = data[pos], b = data[pos + 1], c = data[pos + 2], d = data[pos + 3];
        pos += 4;

        if (d == 0x00 && a == 0 && b == 0 && c == 0) {
            if (!cur.px.empty())
                emitVifSubStrip(cur, outVerts, outIndices);
            cur.clear();
            break;
        } else if (d <= 0x05 && c == 0 && d != 0x00) {
            // VIF control: STCYCL, OFFSET, BASE, STMOD — no payload
            if (d == 0x01)
                cycle = a;
            if (d == 0x05)
                stmod = a & 3u;
            continue;
        } else if (d == 0x17 && c == 0) {
            // KICK — end of sub-strip
            if (!cur.px.empty()) {
                emitVifSubStrip(cur, outVerts, outIndices);
                cur.clear();
            }
        } else if (d == 0x6d && a == (cycle == 3 ? 2u : 3u)) {  // ST as V4-16 in the ST slot (itof12)
            if (stmod == 1 && outStOffset)
                *outStOffset = true;
            for (uint8_t i = 0; i < c && pos + 8 <= end; i++) {
                cur.su.push_back(readS16(data + pos) / 4096.0f);
                cur.sv.push_back(readS16(data + pos + 2) / 4096.0f);
                cur.su2.push_back(readS16(data + pos + 4) / 4096.0f);
                cur.sv2.push_back(readS16(data + pos + 6) / 4096.0f);
                pos += 8;
            }
        } else if (d == 0x65) {  // UVs (int16 pairs)
            if (stmod == 1 && outStOffset)
                *outStOffset = true;
            for (uint8_t i = 0; i < c && pos + 4 <= end; i++) {
                int16_t su = readS16(data + pos);
                int16_t sv = readS16(data + pos + 2);
                cur.su.push_back(su / 4096.0f);
                cur.sv.push_back(sv / 4096.0f);
                pos += 4;
            }
        } else if (d == 0x68) {  // Float32 data
            if (a == 1) {        // positions
                cur.lit = cycle >= 4;
                const bool dumpPos = AOM_DBG_ON(NmoPosdump) && stripSize < 400;
                for (uint8_t i = 0; i < c && pos + 12 <= end; i++) {
                    float fx = readF32(data + pos), fy = readF32(data + pos + 4), fz = readF32(data + pos + 8);
                    if (dumpPos) {
                        const uint8_t* p = data + pos;
                        SDL_Log(
                            "[posbytes] stripSz=%zu v%u  x=%.3f(%02x%02x%02x%02x) y=%.3f(%02x%02x%02x%02x) z=%.3f(%02x%02x%02x%02x)",
                            stripSize, i, fx, p[3], p[2], p[1], p[0], fy, p[7], p[6], p[5], p[4], fz, p[11], p[10],
                            p[9], p[8]);
                    }
                    cur.px.push_back(fx);
                    cur.py.push_back(fy);
                    cur.pz.push_back(fz);
                    pos += 12;
                }
            } else if (a == 2 && cycle >= 4) {  // normals (V3-32, lit layout slot 2)
                for (uint8_t i = 0; i < c && pos + 12 <= end; i++) {
                    cur.snx.push_back(readF32(data + pos));
                    cur.sny.push_back(readF32(data + pos + 4));
                    cur.snz.push_back(readF32(data + pos + 8));
                    pos += 12;
                }
            } else if (a == 6) {
                for (uint8_t i = 0; i < c && pos + 12 <= end; i++) {
                    cur.dx.push_back(readF32(data + pos));
                    cur.dy.push_back(readF32(data + pos + 4));
                    cur.dz.push_back(readF32(data + pos + 8));
                    pos += 12;
                }
            } else {
                pos += c * 12;  // skip non-position float data
            }
        } else if (d == 0x6c) {  // bone data
            if (c == 1) {
                // StartState: the GIFtag. PRE is bit 46, PRIM bits 47..57.
                uint64_t tag = 0;
                std::memcpy(&tag, data + pos, 8);
                if ((tag >> 46) & 1u) {
                    const uint16_t prim = static_cast<uint16_t>((tag >> 47) & 0x7FFu);
                    uint16_t* out = ((prim & 0x200u) && outPrim2) ? outPrim2 : outPrim;
                    if (out)
                        *out = prim;
                }
                pos += 16;
            } else {
                for (uint8_t i = 0; i < c && pos + 16 <= end; i++) {
                    std::array<uint8_t, 4> bidx{};
                    std::array<float, 4> bwgt{};
                    int n = 0;
                    for (int f = 0; f < 3 && n < 4; f++) {
                        float wf = readF32(data + pos + f * 4);
                        if (wf == 0.0f)
                            continue;  // unused influence slot
                        bidx[n] =
                            static_cast<uint8_t>(static_cast<int32_t>(std::floor(wf)));  // -1 -> 0xFF on arm64 too
                        bwgt[n] = wf - std::floor(wf);
                        n++;
                    }
                    // Defensive: a vertex pinned rigidly to bone B encodes as floor(B.0)=B,
                    // frac=0.0 -> single influence with weight 0; promote it to weight 1.0.
                    if (n == 1 && bwgt[0] == 0.0f)
                        bwgt[0] = 1.0f;
                    else if (n == 0) {
                        bidx[0] = 0;
                        bwgt[0] = 1.0f;
                        n = 1;
                    }
                    if (n > 1) {
                        float wsum = 0.0f;
                        for (int k = 0; k < n; k++)
                            wsum += bwgt[k];
                        if (wsum < 0.95f || wsum > 1.05f) {
                            int dom = 0;
                            for (int k = 1; k < n; k++)
                                if (bwgt[k] > bwgt[dom])
                                    dom = k;
                            bidx[0] = bidx[dom];
                            bwgt[0] = 1.0f;
                            for (int k = 1; k < 4; k++) {
                                bidx[k] = 0;
                                bwgt[k] = 0.0f;
                            }
                            n = 1;
                        }
                    }
                    cur.boneIdx.push_back(bidx[0]);
                    cur.boneIdxN.push_back(bidx);
                    cur.boneWgtN.push_back(bwgt);
                    pos += 16;
                }
            }
        } else if (d == 0x6d) {  // normals (int16)
            for (uint8_t i = 0; i < c && pos + 8 <= end; i++) {
                int16_t snx = readS16(data + pos);
                int16_t sny = readS16(data + pos + 2);
                int16_t snz = readS16(data + pos + 4);
                cur.snx.push_back(snx / 4096.0f);
                cur.sny.push_back(sny / 4096.0f);
                cur.snz.push_back(snz / 4096.0f);
                pos += 8;
            }
        } else if (d == 0x6e) {  // vertex colors (count * 4 bytes RGBA; GS modulate, 128 = 1.0)
            for (uint32_t k = 0; k < c && pos + 4 <= end; k++) {
                cur.cr.push_back(data[pos + 0]);
                cur.cg.push_back(data[pos + 1]);
                cur.cb.push_back(data[pos + 2]);
                cur.ca.push_back(data[pos + 3]);
                pos += 4;
            }
        }
    }
    // Flush remaining
    if (!cur.px.empty())
        emitVifSubStrip(cur, outVerts, outIndices);
    cur.clear();
}

struct NmoSnapshot {
    struct Span {
        uint32_t lo, hi;
        size_t off;
    };
    std::vector<Span> spans;
    std::unique_ptr<uint8_t[]> bytes;  // the spans back to back, then 64 KB of zeros
    size_t size = 0;
    std::atomic<bool> missed{false};
    void take(std::vector<std::pair<uint32_t, uint32_t>> ranges) {
        std::sort(ranges.begin(), ranges.end());
        for (const auto& r : ranges) {
            if (!spans.empty() && r.first <= spans.back().hi)
                spans.back().hi = std::max(spans.back().hi, r.second);
            else
                spans.push_back({r.first, r.second, 0});
        }
        size_t total = 0;
        for (Span& s : spans) {
            s.off = total;
            total += s.hi - s.lo;
        }
        size = total + 0x10000;
        bytes.reset(new uint8_t[size]);
        for (const Span& s : spans)
            std::memcpy(bytes.get() + s.off, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(s.lo)),
                        s.hi - s.lo);
        std::memset(bytes.get() + total, 0, 0x10000);
    }
    const uint8_t* find(uint32_t a) {
        auto it = std::upper_bound(spans.begin(), spans.end(), a, [](uint32_t v, const Span& s) { return v < s.lo; });
        if (it != spans.begin() && a < (it - 1)->hi)
            return bytes.get() + (it - 1)->off + (a - (it - 1)->lo);
        missed = true;
        static const std::vector<uint8_t> zeros(9u << 20);  // past the largest strip (8 MB)
        return zeros.data();
    }
};
inline thread_local NmoSnapshot* tl_nmoSnapshot = nullptr;

inline const uint8_t* nmoHostPtr(uint32_t ps2addr) {
    if (tl_nmoSnapshot)
        return tl_nmoSnapshot->find(ps2addr);
    return reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(ps2addr));
}

// Detect the relocated layout from the XFF header: +0x10 holds the NMO-header
// pointer. In the file format it is a small (<0x100000) rodata-relative offset;
// when relocated it is an absolute in-window address that itself carries "NMO\0".
inline bool nmoIsRelocatedXff(const uint8_t* xffBase) {
    if (!xffBase || xffBase[0] != 'x' || xffBase[1] != 'f' || xffBase[2] != 'f')
        return false;
    uint32_t nmoPtr = readU32(xffBase + 0x10);
    if (nmoPtr < 0x100000)
        return false;  // small value => file-relative offset
    const uint8_t* nmo = nmoHostPtr(nmoPtr);
    return nmo[0] == 'N' && nmo[1] == 'M' && nmo[2] == 'O' && nmo[3] == '\0';
}

// Parse a relocated NMO whose header is at `nmoHdr` (absolute pointers throughout).
inline bool loadNmoRelocatedHeader(const uint8_t* nmoHdr, NmoModel& model) {
    if (!nmoHdr || nmoHdr[0] != 'N' || nmoHdr[1] != 'M' || nmoHdr[2] != 'O' || nmoHdr[3] != '\0')
        return false;

    // Section pointers are absolute. (Matches the file header's section table at
    // +0x30, but each [ptr,count] pair holds an absolute address instead of a
    // rodata-relative offset.)
    uint32_t texPtr = readU32(nmoHdr + 0x40);
    uint32_t texCnt = readU32(nmoHdr + 0x44);
    uint32_t surfPtr = readU32(nmoHdr + 0x50);
    uint32_t surfCnt = readU32(nmoHdr + 0x54);
    uint32_t geoPtr = readU32(nmoHdr + 0x60);
    uint32_t geoCnt = readU32(nmoHdr + 0x64);

    if (geoPtr < 0x100000 || geoCnt == 0 || geoCnt > 0x10000)
        return false;

    // Texture names (name ptr is absolute at entry+0x04; 32B stride).
    if (texCnt <= 0x1000 && texPtr >= 0x100000) {
        for (uint32_t i = 0; i < texCnt; i++) {
            const uint8_t* te = nmoHostPtr(texPtr + i * 32);
            uint32_t nameAddr = readU32(te + 4);
            if (nameAddr >= 0x100000) {
                const char* s = reinterpret_cast<const char*>(nmoHostPtr(nameAddr));
                model.textureNames.push_back(std::string(s, strnlen(s, 64)));
            } else {
                model.textureNames.push_back("unknown");
            }
            // In-RAM NTO2: tex entry +0x10 -> resStruct; resStruct+0x20 = NTO2 blob, +0x1c = its XFF
            // container (+0x14 = blob size). Kept parallel to textureNames (one push per iteration).
            InRamTexture irt;
            uint32_t resPtr = readU32(te + 0x10);
            if (resPtr >= 0x100000) {
                const uint8_t* res = nmoHostPtr(resPtr);
                uint32_t ntoAddr = readU32(res + 0x20);
                uint32_t xffAddr = readU32(res + 0x1c);
                if (ntoAddr >= 0x100000) {
                    const uint8_t* nto = nmoHostPtr(ntoAddr);
                    if (nto[0] == 'N' && nto[1] == 'T' && nto[2] == 'O' && nto[3] == '2') {
                        irt.ntoAddr = reinterpret_cast<uintptr_t>(nto);
                        irt.ntoSize = (xffAddr >= 0x100000) ? readU32(nmoHostPtr(xffAddr) + 0x14) : 0;
                    }
                }
            }
            if (AOM_DBG_ON(NmoTexdiag)) {
                static int s_teDiag = 0;
                if (s_teDiag < 8) {
                    ++s_teDiag;
                    uint32_t na = resPtr >= 0x100000 ? readU32(nmoHostPtr(resPtr) + 0x20) : 0;
                    SDL_Log("[nmo-tedraw] te[%u] name='%s' resPtr=0x%08x ntoAddr=0x%08x "
                            "magic=%02x%02x%02x%02x -> irt.ntoAddr=%s ntoSize=%u",
                            i, model.textureNames.back().c_str(), resPtr, na, na >= 0x100000 ? nmoHostPtr(na)[0] : 0,
                            na >= 0x100000 ? nmoHostPtr(na)[1] : 0, na >= 0x100000 ? nmoHostPtr(na)[2] : 0,
                            na >= 0x100000 ? nmoHostPtr(na)[3] : 0, irt.ntoAddr ? "SET" : "NULL", irt.ntoSize);
                }
            }
            model.inRamTextures.push_back(irt);
        }
    }

    // Surface -> texture index. The relocated surface entry is the same 288B record
    // as the file format ("SRF\0" + name ptr at +0x0c + tex index at +0x2c).
    std::vector<MeshSurface> surfMap(surfCnt);
    for (uint32_t i = 0; i < surfCnt; i++) {
        surfMap[i].surfaceIndex = i;
        uint32_t ti = 0;
        if (surfPtr >= 0x100000) {
            const uint8_t* se = nmoHostPtr(surfPtr + i * 288);
            ti = readU32(se + 0x2c);
            // Embedded GIF A+D: ALPHA_1 value at +0x80 (reg id 0x42 at +0x88).
            if (readU32(se + 0x88) == 0x42)
                std::memcpy(&surfMap[i].gsAlpha, se + 0x80, 8);
            // Same A+D block: scan its register writes for TEST_1 (reg id 0x47) and capture it
            // (the alpha-test cutout for foliage). Each A+D entry is 16 bytes {value@+0, regid@+8};
            // the record is 288B so +0x80..+0xF0 covers the block. 0 left if no TEST write.
            for (uint32_t ad = 0x80; ad <= 0xF0; ad += 0x10) {
                if (readU32(se + ad + 8) == 0x47) {
                    std::memcpy(&surfMap[i].gsTest, se + ad, 8);
                    break;
                }
            }
            // Same A+D block: capture CLAMP_1 (reg id 0x08) for the texture wrap mode (WMS/WMT).
            for (uint32_t ad = 0x80; ad <= 0xF0; ad += 0x10) {
                if (readU32(se + ad + 8) == 0x08) {
                    std::memcpy(&surfMap[i].gsClamp, se + ad, 8);
                    break;
                }
            }
            for (uint32_t ad = 0x80; ad <= 0xF0; ad += 0x10) {
                const uint32_t id = readU32(se + ad + 8);
                if (id == 0x43)
                    std::memcpy(&surfMap[i].gsAlpha2, se + ad, 8);
                if (id == 0x09)
                    std::memcpy(&surfMap[i].gsClamp2, se + ad, 8);
            }
            const uint32_t flagsLo = readU32(se + 0x18);
            surfMap[i].envMap = ((flagsLo >> 5) & 1u) != 0 && ((flagsLo >> 12) & 1u) == 0;
            surfMap[i].multiTexture = readU32(se + 0x1c) == 2 && !surfMap[i].envMap;
            surfMap[i].textureIndex2 = readU32(se + 0x3c);
            if (surfMap[i].textureIndex2 >= model.textureNames.size())
                surfMap[i].multiTexture = surfMap[i].envMap = false;
            // [ad-dump diag] show the GIFtag NLOOP/NREG + every GS register id in this surface's
            // A+D block, to confirm where (if anywhere) the TEST_1 (0x47) register lives.
            // AOM_DIAG_SCHAR (capped) or AOM_NMO_ALPHADUMP (uncapped, tagged with tex index).
            if (AOM_DBG_ON(DiagSchar) || AOM_DBG_ON(NmoAlphadump)) {
                static int s_adLog = 0;
                const bool uncap = AOM_DBG_ON(NmoAlphadump);
                if (uncap || s_adLog < 8) {
                    ++s_adLog;
                    // GIFtag: low word = NLOOP (bits 0-14); +0x74 bits 0-3 = NREG (regs per loop).
                    const uint32_t gifLo = readU32(se + 0x70), gifHi = readU32(se + 0x74);
                    char regs[128];
                    int o = 0;
                    for (uint32_t ad = 0x80; ad + 8 <= 288 && o < 110; ad += 0x10)
                        o += std::snprintf(regs + o, sizeof(regs) - o, "%02x ", readU32(se + ad + 8) & 0xff);
                    SDL_Log("[ad-dump] surf%u tex%u nloop=%u nreg=%u regids: %s", i, ti, gifLo & 0x7fff, gifHi & 0xf,
                            regs);
                }
            }
        }
        if (ti >= model.textureNames.size())
            ti = 0;
        surfMap[i].textureIndex = ti;
        if (ti < model.textureNames.size())
            surfMap[i].textureName = model.textureNames[ti];
    }

    struct GeoBlock {
        uint32_t surfIdx;
        int32_t lod;
        const uint8_t* strip;
        uint32_t stripSize;
        std::vector<MeshVertex> verts;
        std::vector<uint32_t> indices;
        uint16_t prim = 0xFFFF;
        bool stOffset = false;
        uint16_t prim2 = 0xFFFF;
    };
    std::vector<GeoBlock> blocks;
    size_t geoBytes = 0;
    for (uint32_t i = 0; i < geoCnt; i++) {
        const uint8_t* ge = nmoHostPtr(geoPtr + i * 32);
        uint32_t stripSize = readU32(ge + 0x00);
        uint32_t surfIdx = readU32(ge + 0x08);
        const int32_t lod = static_cast<int32_t>(readU32(ge + 0x04));
        uint32_t stripAddr = readU32(ge + 0x10);
        if (stripSize == 0 || stripSize > (8u * 1024 * 1024))
            continue;
        if (stripAddr < 0x100000)
            continue;
        if (surfCnt > 0 && surfIdx >= surfCnt)
            continue;
        blocks.push_back({surfIdx, lod, nmoHostPtr(stripAddr), stripSize, {}, {}, 0xFFFF, false});
        geoBytes += stripSize;
    }
    const bool serial = geoBytes < 0x10000 || AOM_DBG_ON(NmoPosdump);  // posdump keeps its log order
    runParallelJobs(blocks.size(), serial, [&](size_t k) {
        GeoBlock& g = blocks[k];
        parseVifStrip(g.strip, 0, g.stripSize, g.verts, g.indices, &g.prim, &g.stOffset, &g.prim2);
    });
    // One host surface per (LOD, surface record): an entry joins the surface of its own level.
    std::map<int32_t, std::vector<MeshSurface>> byLod;
    for (GeoBlock& g : blocks) {
        std::vector<MeshSurface>& lodMap = byLod.try_emplace(g.lod, surfMap).first->second;
        MeshSurface& dst = (surfCnt > 0) ? lodMap[g.surfIdx] : lodMap.emplace_back();
        dst.lod = g.lod;
        const uint32_t base = static_cast<uint32_t>(dst.vertices.size());
        dst.vertices.insert(dst.vertices.end(), g.verts.begin(), g.verts.end());
        dst.indices.reserve(dst.indices.size() + g.indices.size());
        for (uint32_t ix : g.indices)
            dst.indices.push_back(ix + base);
        if (g.prim != 0xFFFF)
            dst.gsPrim = g.prim;
        if (g.prim2 != 0xFFFF)
            dst.gsPrim2 = g.prim2;
        if (g.stOffset)
            dst.stOffset = true;
    }

    for (auto& lodMap : byLod) {
        for (auto& surf : lodMap.second) {
            if (!surf.vertices.empty() && !surf.indices.empty())
                model.surfaces.push_back(std::move(surf));
        }
    }
    return !model.surfaces.empty();
}

// Entry point for an in-RAM relocated NMO given its XFF container base.
inline bool loadNmoRelocated(const uint8_t* xffBase, NmoModel& model) {
    if (!nmoIsRelocatedXff(xffBase))
        return false;
    const uint8_t* nmoHdr = nmoHostPtr(readU32(xffBase + 0x10));
    return loadNmoRelocatedHeader(nmoHdr, model);
}

inline bool loadNmo(const uint8_t* fileData, size_t fileSize, NmoModel& model) {
    // In-RAM relocated container: absolute pointers, parsed directly.
    if (nmoIsRelocatedXff(fileData))
        return loadNmoRelocated(fileData, model);

    XffContainer xff;
    if (!xff.parse(fileData, fileSize))
        return false;

    const uint8_t* rd = xff.rodata();
    size_t rdLen = xff.rodataLen();

    // NMO header is near the end of rodata, located by searching for "NMO\0"
    size_t nmoPos = 0;
    bool found = false;
    for (size_t i = rdLen > 256 ? rdLen - 256 : 0; i + 4 <= rdLen; i++) {
        if (rd[i] == 'N' && rd[i + 1] == 'M' && rd[i + 2] == 'O' && rd[i + 3] == '\0') {
            nmoPos = i;
            found = true;
        }
    }
    if (!found)
        return false;

    const uint8_t* hdr = rd + nmoPos;

    uint32_t texOff = readU32(hdr + 0x40);
    uint32_t texCount = readU32(hdr + 0x44);
    uint32_t surfOff = readU32(hdr + 0x50);
    uint32_t surfCnt = readU32(hdr + 0x54);
    uint32_t geoOff = readU32(hdr + 0x60);
    uint32_t geoCnt = readU32(hdr + 0x64);

    // Read texture names
    for (uint32_t i = 0; i < texCount; i++) {
        size_t toff = texOff + i * 32;
        if (toff + 32 > rdLen)
            break;
        uint32_t nameRel = readU32(rd + toff + 4);
        if (nameRel < rdLen) {
            const char* nameStr = reinterpret_cast<const char*>(rd + nameRel);
            size_t maxLen = rdLen - nameRel;
            model.textureNames.push_back(std::string(nameStr, strnlen(nameStr, maxLen)));
        } else {
            model.textureNames.push_back("unknown");
        }
    }

    // Read surface -> texture mapping
    std::vector<uint32_t> surfTexIdx(surfCnt, 0);
    std::vector<uint64_t> surfAlpha(surfCnt, 0);
    for (uint32_t i = 0; i < surfCnt; i++) {
        size_t soff = surfOff + i * 288;
        if (soff + 288 > rdLen)
            break;
        uint32_t ti = readU32(rd + soff + 0x2c);
        surfTexIdx[i] = ti < texCount ? ti : 0;
        if (readU32(rd + soff + 0x88) == 0x42)
            std::memcpy(&surfAlpha[i], rd + soff + 0x80, 8);
    }

    // Parse geometry entries
    std::vector<MeshSurface> surfMap(surfCnt);
    for (uint32_t i = 0; i < surfCnt; i++) {
        surfMap[i].surfaceIndex = i;
        surfMap[i].textureIndex = surfTexIdx[i];
        surfMap[i].gsAlpha = surfAlpha[i];
        if (surfTexIdx[i] < model.textureNames.size())
            surfMap[i].textureName = model.textureNames[surfTexIdx[i]];
    }

    for (uint32_t i = 0; i < geoCnt; i++) {
        size_t ghOff = geoOff + i * 32;
        if (ghOff + 32 > rdLen)
            continue;

        uint32_t stripSize = readU32(rd + ghOff);
        uint32_t surfIdx = readU32(rd + ghOff + 8);
        uint32_t stripOffs = readU32(rd + ghOff + 16);

        if (stripSize == 0 || surfIdx >= surfCnt)
            continue;
        if (stripOffs + stripSize > rdLen)
            continue;

        parseVifStrip(rd, stripOffs, stripSize, surfMap[surfIdx].vertices, surfMap[surfIdx].indices,
                      &surfMap[surfIdx].gsPrim, &surfMap[surfIdx].stOffset, &surfMap[surfIdx].gsPrim2);
    }

    // Collect non-empty surfaces
    for (auto& surf : surfMap) {
        if (!surf.vertices.empty() && !surf.indices.empty()) {
            model.surfaces.push_back(std::move(surf));
        }
    }

    return !model.surfaces.empty();
}

}  // namespace manager
