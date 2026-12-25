// Exact port of meshCreateInstanceCopy (PREVIEW MANAGER 0x4021e5a0):
// UPGRADED: mods -- meshCreateInstanceCopy is hookable
inline uint8_t* meshCreateInstanceCopy(uint8_t* partition, uint32_t mesh) {
    AOM_MOD_HOOK(meshCreateInstanceCopy, partition, mesh);
    uint8_t* inst = static_cast<uint8_t*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(partition))), 0xd0, 0x10));

    // Initialize fields
    *reinterpret_cast<uint64_t*>(inst + 0) = 0x0000000060000005ULL;  // +0x00 (4006e5f0 sd a1,0(s1))
    *reinterpret_cast<uint32_t*>(inst + 8) = 0x01000101;             // +0x08
    *reinterpret_cast<uint32_t*>(inst + 12) = 0x6c048000;            // +0x0c
    reinterpret_cast<::manager::MeshInstance*>(inst)->mesh = mesh;

    // Call iosUnitMatrix (initializes 4x4 identity matrix at s1+0x10)
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(inst + 0x10));

    // Zero fields at +0x50 through +0x5c
    *reinterpret_cast<uint32_t*>(inst + 0x50) = 0x15000006;
    *reinterpret_cast<uint32_t*>(inst + 0x54) = 0;
    *reinterpret_cast<uint32_t*>(inst + 0x58) = 0;
    *reinterpret_cast<uint32_t*>(inst + 0x5c) = 0;

    // Copy first 96 bytes (3 × 32-byte blocks) to offset +0x60
    std::memcpy(inst + 0x60, inst + 0, 96);

    return inst;
}
