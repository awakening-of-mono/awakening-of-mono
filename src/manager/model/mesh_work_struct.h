#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"

namespace manager {

// The work of a polygon mesh object (kind 0x23, at object +0x20), filled by meshCreate. bufferIndex picks one of the
// two display-list buffers; the binary gives the debug name no bound.
struct MeshWork {
    std::uint32_t buffers[2];   // guess
    std::uint32_t rows;         // guess
    std::uint32_t cols;         // guess
    std::uint32_t bufferIndex;  // guess
    std::uint32_t dmaQwc;       // guess
    std::uint32_t stripNloop;   // guess
    std::uint8_t pad1C[0x14];
    char name[1];  // guess
};
static_assert(offsetof(MeshWork, buffers) == 0x00);
static_assert(offsetof(MeshWork, rows) == 0x08);
static_assert(offsetof(MeshWork, cols) == 0x0C);
static_assert(offsetof(MeshWork, bufferIndex) == 0x10);
static_assert(offsetof(MeshWork, dmaQwc) == 0x14);
static_assert(offsetof(MeshWork, stripNloop) == 0x18);
static_assert(offsetof(MeshWork, name) == 0x30);

// Kind 0x23: meshCreate and CreateMeshObj make 0x90 bytes; GetMeshClass returns +0x20 (0x4021F9FC). MeshWork has
// no proven size, so neither has this.
struct MeshObject {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    MeshWork mesh20;
};
static_assert(offsetof(MeshObject, header) == 0x0);
static_assert(offsetof(MeshObject, pad1C) == 0x1C);
static_assert(offsetof(MeshObject, mesh20) == 0x20);

// meshCreateInstanceCopy's 0xD0-byte block: two 96-byte DMA/VIF packets (raw, PS2 hardware), meshDispInstance
// chains packet bufferIndex, and the mesh object they draw.
struct MeshInstance {               // guess
    std::uint8_t packets[2][0x60];  // guess
    std::uint32_t mesh;             // the MeshObject  // guess
    std::uint8_t padC4[0xC];
};
static_assert(offsetof(MeshInstance, packets) == 0x0);
static_assert(offsetof(MeshInstance, mesh) == 0xC0);
static_assert(sizeof(MeshInstance) == 0xD0);

}  // namespace manager
