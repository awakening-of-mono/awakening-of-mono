#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "xff.h"
#include "../../kernel/math/quat.h"
#include "../../kernel/math/vec.h"

namespace manager {

struct Bone {
    int index = -1;
    std::string name;
    math::Vec3 translation;
    math::Quat rotation;     // standard (x,y,z,w) after IJKS->WXYZ conversion
    math::Quat rotationRaw;  // raw SotC (I,J,K,S) stored as (x=I,y=J,z=K,w=S) for dormin math
    int parent = -1;
    int childLeft = -1;
    int childRight = -1;
};

struct Skeleton {
    std::vector<Bone> bones;
};

inline bool loadSkb(const uint8_t* fileData, size_t fileSize, Skeleton& skel) {
    XffContainer xff;
    if (!xff.parse(fileData, fileSize))
        return false;

    const uint8_t* rd = xff.rodata();
    size_t rdLen = xff.rodataLen();
    size_t entryOff = xff.entryOffset();
    // SKB header + bone pointers may extend beyond rodata into XFF metadata.
    // Use full rodata-relative addressing but bound against file size.
    size_t rdFileOff = static_cast<size_t>(rd - fileData);
    size_t maxReadable = fileSize - rdFileOff;  // bytes readable from rd

    if (entryOff + 24 > maxReadable)
        return false;
    const uint8_t* skbHdr = rd + entryOff;

    uint32_t magic = readU32(skbHdr);
    if (magic != 1)
        return false;

    uint32_t boneCount = readU32(skbHdr + 4);
    if (boneCount == 0 || boneCount > 256)
        return false;

    skel.bones.resize(boneCount);

    for (uint32_t i = 0; i < boneCount; i++) {
        size_t ptrOff = 44 + i * 8;
        if (entryOff + ptrOff + 8 > maxReadable)
            break;

        uint32_t addr = readU32(skbHdr + ptrOff);
        if (addr + 64 > maxReadable)
            continue;

        Bone& bone = skel.bones[i];
        bone.index = static_cast<int>(i);

        // Name
        uint32_t nameOff = readU32(rd + addr);
        if (nameOff < rdLen) {
            const char* nameStr = reinterpret_cast<const char*>(rd + nameOff);
            bone.name = std::string(nameStr, strnlen(nameStr, rdLen - nameOff));
        }

        // Translation
        bone.translation.x = readF32(rd + addr + 16);
        bone.translation.y = readF32(rd + addr + 20);
        bone.translation.z = readF32(rd + addr + 24);

        // Rotation: file stores (I, J, K, S), convert to standard (W, X, Y, Z)
        float ri = readF32(rd + addr + 32);
        float rj = readF32(rd + addr + 36);
        float rk = readF32(rd + addr + 40);
        float rs = readF32(rd + addr + 44);

        bone.rotation = math::Quat(ri, rj, rk, rs);     // standard: x=I, y=J, z=K, w=S
        bone.rotationRaw = math::Quat(ri, rj, rk, rs);  // keep raw for dormin math

        // Hierarchy
        bone.childLeft = readS32(rd + addr + 48);
        bone.childRight = readS32(rd + addr + 52);
        bone.parent = readS32(rd + addr + 56);
    }

    return !skel.bones.empty();
}

}  // namespace manager
