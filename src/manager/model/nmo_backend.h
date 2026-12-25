#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <cmath>

namespace manager {

struct Vertex {
    float pos[3];
    float normal[3];
    float uv[2];
    uint8_t color[4];
};

struct ParsedMesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;  // triangle list (3 per triangle)
    float bboxMin[3], bboxMax[3];
    uint32_t geoCount = 0;
    uint32_t stripCount = 0;
    bool valid = false;
};

// Parse XFF container, return .rodata offset and NMO position
inline bool parseXFF(const uint8_t* data, size_t size, uint32_t& rodataOff, uint32_t& rodataLen, int& nmoPos) {
    if (size < 0x80 || data[0] != 'x' || data[1] != 'f' || data[2] != 'f')
        return false;

    uint32_t seccount;
    std::memcpy(&seccount, data + 16 * 4, 4);

    // Offsets table at 0x50
    uint32_t offsets[8];
    std::memcpy(offsets, data + 0x50, 32);
    uint32_t secBase = offsets[3];
    uint32_t secstrposBase = offsets[6];
    uint32_t secstrBase = offsets[7];

    rodataOff = 0;
    rodataLen = 0;
    for (uint32_t i = 0; i < seccount && i < 16; i++) {
        uint32_t secOff = secBase + i * 32;
        if (secOff + 32 > size)
            continue;

        uint32_t secLen, secDataOff;
        std::memcpy(&secLen, data + secOff + 2 * 4, 4);
        std::memcpy(&secDataOff, data + secOff + 7 * 4, 4);

        // Check section name for .rodata
        uint32_t nameIdxOff = secstrposBase + i * 4;
        if (nameIdxOff + 4 <= size) {
            uint32_t nameIdx;
            std::memcpy(&nameIdx, data + nameIdxOff, 4);
            uint32_t namePos = secstrBase + nameIdx;
            if (namePos < size) {
                // Check if this is .rodata or section 1 with data
                bool isRodata = false;
                if (namePos + 7 <= size && data[namePos] == '.' && data[namePos + 1] == 'r' &&
                    data[namePos + 2] == 'o' && data[namePos + 3] == 'd')
                    isRodata = true;
                if (isRodata || (i == 1 && secLen > 0)) {
                    rodataOff = secDataOff;
                    rodataLen = secLen;
                }
            }
        }
    }

    // Find NMO magic
    nmoPos = -1;
    for (size_t i = 0; i + 4 <= size; i++) {
        if (data[i] == 'N' && data[i + 1] == 'M' && data[i + 2] == 'O' && data[i + 3] == 0) {
            nmoPos = static_cast<int>(i);
            break;
        }
    }

    return rodataOff > 0 || rodataLen > 0;
}

// Parse VIF strip data, appending to vertices/indices
inline void parseVIFStrip(const uint8_t* data, size_t dataSize, uint32_t stripStart, uint32_t stripSize,
                          std::vector<Vertex>& outVerts, std::vector<uint32_t>& outIndices, uint32_t& stripCount) {
    if (stripStart + stripSize > dataSize)
        return;

    // Temporary per-strip vertex data
    std::vector<float> curPos;       // x,y,z triples
    std::vector<float> curNormals;   // nx,ny,nz triples
    std::vector<float> curUVs;       // u,v pairs
    std::vector<uint8_t> curColors;  // r,g,b,a quads

    auto flushStrip = [&]() {
        size_t vertCount = curPos.size() / 3;
        if (vertCount < 3) {
            curPos.clear();
            curNormals.clear();
            curUVs.clear();
            curColors.clear();
            return;
        }

        uint32_t base = static_cast<uint32_t>(outVerts.size());
        bool hasNormals = curNormals.size() / 3 == vertCount;
        bool hasUVs = curUVs.size() / 2 == vertCount;
        bool hasColors = curColors.size() / 4 == vertCount;

        for (size_t i = 0; i < vertCount; i++) {
            Vertex v = {};
            v.pos[0] = curPos[i * 3 + 0];
            v.pos[1] = curPos[i * 3 + 1];
            v.pos[2] = curPos[i * 3 + 2];
            if (hasNormals) {
                v.normal[0] = curNormals[i * 3 + 0];
                v.normal[1] = curNormals[i * 3 + 1];
                v.normal[2] = curNormals[i * 3 + 2];
            }
            if (hasUVs) {
                v.uv[0] = curUVs[i * 2 + 0];
                v.uv[1] = curUVs[i * 2 + 1];
            }
            if (hasColors) {
                v.color[0] = curColors[i * 4 + 0];
                v.color[1] = curColors[i * 4 + 1];
                v.color[2] = curColors[i * 4 + 2];
                v.color[3] = curColors[i * 4 + 3];
            } else {
                v.color[0] = v.color[1] = v.color[2] = v.color[3] = 255;
            }
            outVerts.push_back(v);
        }

        // Triangle strip → triangle list (alternating winding, skip degenerates)
        for (size_t j = 0; j + 2 < vertCount; j++) {
            const float* p0 = &curPos[(j + 0) * 3];
            const float* p1 = &curPos[(j + 1) * 3];
            const float* p2 = &curPos[(j + 2) * 3];
            // Skip degenerate triangles
            if ((p0[0] == p1[0] && p0[1] == p1[1] && p0[2] == p1[2]) ||
                (p1[0] == p2[0] && p1[1] == p2[1] && p1[2] == p2[2]) ||
                (p0[0] == p2[0] && p0[1] == p2[1] && p0[2] == p2[2]))
                continue;

            if (j % 2 == 0) {
                outIndices.push_back(base + static_cast<uint32_t>(j));
                outIndices.push_back(base + static_cast<uint32_t>(j + 1));
                outIndices.push_back(base + static_cast<uint32_t>(j + 2));
            } else {
                outIndices.push_back(base + static_cast<uint32_t>(j + 2));
                outIndices.push_back(base + static_cast<uint32_t>(j + 1));
                outIndices.push_back(base + static_cast<uint32_t>(j));
            }
        }

        stripCount++;
        curPos.clear();
        curNormals.clear();
        curUVs.clear();
        curColors.clear();
    };

    uint32_t pos = stripStart + 12;  // skip first 12 bytes (3 VIF control words)
    uint32_t end = stripStart + stripSize;

    while (pos < end && pos + 4 <= dataSize) {
        uint8_t a = data[pos], b = data[pos + 1], c = data[pos + 2], d = data[pos + 3];
        pos += 4;

        if (d == 0x00 && a == 0 && b == 0 && c == 0) {
            flushStrip();
            break;
        } else if (d == 0x17 && c == 0) {
            // KICK — end of sub-strip
            flushStrip();
        } else if (d >= 0x01 && d <= 0x05 && c == 0) {
            // VIF control (STCYCL, OFFSET, BASE, STMOD) — no payload
            continue;
        } else if (d == 0x65) {
            // UV map (int16 pairs, 4 bytes each)
            for (int i = 0; i < c && pos + 4 <= dataSize; i++) {
                int16_t u, v;
                std::memcpy(&u, data + pos, 2);
                std::memcpy(&v, data + pos + 2, 2);
                curUVs.push_back(u / 4096.0f);
                curUVs.push_back(v / 4096.0f);
                pos += 4;
            }
        } else if (d == 0x68) {
            // Float32 (12 bytes each: 3 floats)
            if (a == 1) {
                // Vertex positions
                for (int i = 0; i < c && pos + 12 <= dataSize; i++) {
                    float x, y, z;
                    std::memcpy(&x, data + pos, 4);
                    std::memcpy(&y, data + pos + 4, 4);
                    std::memcpy(&z, data + pos + 8, 4);
                    curPos.push_back(x);
                    curPos.push_back(y);
                    curPos.push_back(z);
                    pos += 12;
                }
            } else {
                pos += c * 12;  // skip other float32 types
            }
        } else if (d == 0x6c) {
            // Bone weights (16 bytes each) — skip for now
            pos += c * 16;
        } else if (d == 0x6d) {
            // Normals (int16, 8 bytes each: 4 int16s, last is padding)
            for (int i = 0; i < c && pos + 8 <= dataSize; i++) {
                int16_t nx, ny, nz;
                std::memcpy(&nx, data + pos, 2);
                std::memcpy(&ny, data + pos + 2, 2);
                std::memcpy(&nz, data + pos + 4, 2);
                curNormals.push_back(nx / 4096.0f);
                curNormals.push_back(ny / 4096.0f);
                curNormals.push_back(nz / 4096.0f);
                pos += 8;
            }
        } else if (d == 0x6e) {
            // Colors (4 bytes each: RGBA)
            for (int i = 0; i < c && pos + 4 <= dataSize; i++) {
                curColors.push_back(data[pos]);
                curColors.push_back(data[pos + 1]);
                curColors.push_back(data[pos + 2]);
                curColors.push_back(data[pos + 3]);
                pos += 4;
            }
        }
        // Unknown commands: skip (no payload assumed)
    }

    // Flush remaining
    flushStrip();
}

// Parse complete NMO model from XFF data
inline ParsedMesh parseNMO(const uint8_t* data, size_t size) {
    ParsedMesh result;

    uint32_t rodataOff = 0, rodataLen = 0;
    int nmoPos = -1;

    if (!parseXFF(data, size, rodataOff, rodataLen, nmoPos))
        return result;
    if (nmoPos < 0)
        return result;

    // NMO geometry section header at nmoPos + 0x60
    if (static_cast<size_t>(nmoPos) + 0x68 > size)
        return result;

    uint32_t geoSecOff, geoCount;
    std::memcpy(&geoSecOff, data + nmoPos + 0x60, 4);
    std::memcpy(&geoCount, data + nmoPos + 0x64, 4);

    if (geoCount == 0 || geoCount > 10000)
        return result;

    result.bboxMin[0] = result.bboxMin[1] = result.bboxMin[2] = 1e30f;
    result.bboxMax[0] = result.bboxMax[1] = result.bboxMax[2] = -1e30f;

    for (uint32_t i = 0; i < geoCount; i++) {
        // Geometry header: 32 bytes each, at rodata + geoSecOff + i*32
        uint32_t ghOff = rodataOff + geoSecOff + i * 32;
        if (ghOff + 32 > size)
            continue;

        uint32_t stripSizeVal, stripOffsVal;
        std::memcpy(&stripSizeVal, data + ghOff, 4);
        std::memcpy(&stripOffsVal, data + ghOff + 16, 4);

        if (stripSizeVal == 0)
            continue;

        uint32_t absStripOff = rodataOff + stripOffsVal;
        if (absStripOff + stripSizeVal > size)
            continue;

        parseVIFStrip(data, size, absStripOff, stripSizeVal, result.vertices, result.indices, result.stripCount);
    }

    result.geoCount = geoCount;

    // Compute bounding box
    for (const auto& v : result.vertices) {
        for (int k = 0; k < 3; k++) {
            if (v.pos[k] < result.bboxMin[k])
                result.bboxMin[k] = v.pos[k];
            if (v.pos[k] > result.bboxMax[k])
                result.bboxMax[k] = v.pos[k];
        }
    }

    result.valid = !result.vertices.empty() && !result.indices.empty();
    return result;
}

}  // namespace manager
