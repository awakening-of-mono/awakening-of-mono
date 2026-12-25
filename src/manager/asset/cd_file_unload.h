void sheetFileRead(uint32_t* handlePtr, uint64_t param2,
                   int32_t bytesToRead);  // 0x402D5EE8
void kSetTex(int32_t texHandle);          // 0x402156E0 — render/kprintf_text.h
// ...and by the unloadCd* family below (same reason; every one is a real MANAGER symbol
// whose definition currently sits in a file manager_active.h does not reach):
uint32_t
sheetFileGetSize(const uint8_t* sheetFile);   // 0x402D5F88 (`jr ra / lw v0,0x10(a0)`)
void texDelete(void* texObj);                 // 0x4022CBF0
bool IsClusterCollision(const int32_t* obj);  // 0x402A2C80
int texGetWorkSize(uint8_t* texObj);          // 0x4022CAF8 (IN the TU)
void windowSetTex(int32_t texHandle);         // 0x402CF2A0 — window/window.h:1457 (IN the TU)
struct TexObject;
struct NtoSheetData;
void texInitialize(
    TexObject* texObj,
    NtoSheetData* mgrObj);  // 0x4022CB58 (IN the TU)

// Exact port of loadCdNfbFile (PREVIEW MANAGER 0x4027F4F0)
// UPGRADED: mods -- loadCdNfbFile is hookable
inline int32_t loadCdNfbFile(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdNfbFile, sheetHandle, a1, size);
    // jal @0x4027f518: iosMallocAlign(&rootPtn, size, 0x10).
    const int32_t buf = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10)));
    if (buf != 0) {  // beq @0x4027f52c
        sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                      static_cast<uint64_t>(static_cast<uint32_t>(buf)),
                      size);  // jal @0x4027f534
        kSetTex(buf);         // jal @0x4027f53c
    }
    return buf;
}

// Exact port of loadCdWinTexFile (PREVIEW MANAGER 0x4027F3B8):
inline int32_t loadCdWinTexFile(int32_t sheetHandle, int32_t /*param2: dead, a1 never read*/, int32_t size) {
    // s2 is zeroed at 0x400cf3f4 (the alloc jal's delay slot) and is the value every exit
    // returns, so the host initialises it before the call.
    int32_t obj = 0;
    const int32_t buf = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10)));
    if (buf == 0)
        return obj;  // beq s1,zero @0x4027f404 -> the shared tail, s2 still 0
    // jal @0x4027f40c: sheetFileRead(sheetHandle, buf, size).
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);
    const uint32_t hdr = static_cast<uint32_t>(::kernel::isysGetXffEntryPointPreRelocation(buf));
    const int32_t workSize = texGetWorkSize(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(hdr)));
    obj = ::kernel::isysCreateModuleObjExisted(buf, workSize, static_cast<int32_t>(::kernel::rootPtn), 1, 0, 1,
                                               static_cast<int32_t>(::kernel::rootPtn));
    if (obj != 0) {  // beq s2,zero @0x4027f454
        binarySizeNto() += size;
        // jal @0x4027f464: texInitialize(obj, 0). a1 was zeroed at 0x4027f444 and nothing
        // writes it again before the call, so the second argument really is 0 -- unlike
        // loadCdNtoFile, which passes the sheet data address in that lane.
        texInitialize(reinterpret_cast<TexObject*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))), nullptr);
        // jal @0x4027f46c: windowSetTex(obj) -- a0 = s2 in the delay slot @0x4027f470.
        windowSetTex(obj);
    }
    return obj;  // daddu v0,s2,zero @0x4027f474
}

extern int32_t objectManagerResourceInfo;  // manager::objectManagerResourceInfo, storage link/link_globals.cpp:1269
inline void sheetWait();

// Exact port of loadCdXffFile (RETAIL MANAGER 0x40287620)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027F590 -- a failed gbPtn allocation forces next frame's collection and sleeps, then retries (64-byte aligned).
// UPGRADED: mods -- loadCdXffFile is hookable
inline int32_t loadCdXffFile(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdXffFile, sheetHandle, a1, size);
    int32_t buf;
    for (;;) {
        buf = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 64)));  // 40287664
        if (buf != 0)
            break;                                   // 40287670
        ::kernel::vschedSetNextFrameForceGarbage();  // 40287650
        sheetWait();                                 // 40287658
    }

    // 400cf5c8/cc/d0/d4: sheetFileRead(sheetHandle, buf, size)
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);

    // 400cf5d8..f4: isysCreateModuleObjExisted(buf, 0, rootPtn, 1, 0, 1, rootPtn).
    // a2 and t2 are both s1 = the rootPtn DATA import; its decoded 0x40032D48 is +0x10 stale and
    // the reloc NAME is authoritative, so the true cell 0x40032D38 is used, not the operand.
    const int32_t obj = ::kernel::isysCreateModuleObjExisted(buf, 0, ::kernel::rootPtn, 1, 0, 1, ::kernel::rootPtn);

    if (obj != 0) {  // 400cf604 beq s0,zero
        // 400cf60c/10/14: a1 = *(0x403106B0) -- the object-manager resource-info base.
        ::kernel::isysAddGroupWithLinkParam(obj, objectManagerResourceInfo, 0, 0);
        // 400cf61c/20/24/28: bit 30 of obj[0x2C] set -> skip the recover point.
        if ((static_cast<int32_t>(
                 ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(obj))->flags) &
             static_cast<int32_t>(::kernel::kIsysModPrelinked)) == 0) {
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errObjmanRelocFailed)));  // 4027F630
        }
    }
    if (obj != 0) {  // 400cf638 -- the same test again
        // 400cf63c..4c: sect13+0x2530 struct 0x4031D730, +0x28 = XFF byte total.
        binarySizeXff() += size;
    }
    return obj;  // 400cf650 daddu v0,s0,zero
}

// Exact port of unloadCdNmoFile (PREVIEW MANAGER 0x4027F218)
// UPGRADED: mods -- unloadCdNmoFile is hookable
inline void unloadCdNmoFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdNmoFile, sheetHandle, a1, obj);
    if (obj == 0)
        return;  // beq @0x4027f224
    const uint32_t size = sheetFileGetSize(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f22c
    binarySizeNmo() -= static_cast<int32_t>(size);  // lw/subu/sw @0x4027f240..0x4027f24c
    const uintptr_t o = static_cast<uintptr_t>(obj);
    ::kernel::iosMallocSetExecGarbageCallback(reinterpret_cast<const ::kernel::IsysModuleObj*>(o)->elfInfo, 0xFFFFFFFFu,
                                              0u);              // jal @0x4027f250
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));  // j   @0x4027f264
}

// Exact port of unloadCdNsoFile (PREVIEW MANAGER 0x4027F2B0)
// UPGRADED: mods -- unloadCdNsoFile is hookable
inline void unloadCdNsoFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdNsoFile, sheetHandle, a1, obj);
    if (obj == 0)
        return;  // beq @0x4027f2bc
    const uint32_t size = sheetFileGetSize(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f2c4
    binarySizeNso() -= static_cast<int32_t>(size);  // lw/subu/sw @0x4027f2d8..0x4027f2e4
    const uintptr_t o = static_cast<uintptr_t>(obj);
    ::kernel::iosMallocSetExecGarbageCallback(reinterpret_cast<const ::kernel::IsysModuleObj*>(o)->elfInfo, 0xFFFFFFFFu,
                                              0u);              // jal @0x4027f2e8
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));  // j   @0x4027f2fc
}

// Exact port of unloadCdNtoFile (PREVIEW MANAGER 0x4027F348)
// UPGRADED: mods -- unloadCdNtoFile is hookable
inline void unloadCdNtoFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdNtoFile, sheetHandle, a1, obj);
    if (obj == 0)
        return;  // beq @0x4027f354
    const uint32_t size = sheetFileGetSize(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f35c
    binarySizeNto() -= static_cast<int32_t>(size);  // lw/subu/sw @0x4027f370..0x4027f37c
    const uintptr_t o = static_cast<uintptr_t>(obj);
    texDelete(reinterpret_cast<void*>(o));  // jal @0x4027f378
    ::kernel::iosMallocSetExecGarbageCallback(reinterpret_cast<const ::kernel::IsysModuleObj*>(o)->elfInfo, 0xFFFFFFFFu,
                                              0u);              // jal @0x4027f388
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));  // j   @0x4027f39c
}

// Exact port of unloadCdWinTexFile (PREVIEW MANAGER 0x4027F498)
// UPGRADED: mods -- unloadCdWinTexFile is hookable
inline void unloadCdWinTexFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdWinTexFile, sheetHandle, a1, obj);
    if (obj == 0)
        return;  // beq @0x4027f4a4
    const uint32_t size = sheetFileGetSize(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f4ac
    binarySizeNto() -= static_cast<int32_t>(size);              // lw/subu/sw @0x4027f4c0..0x4027f4d0
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));  // j   @0x4027f4d4
}

// Exact port of unloadCdXffFile (PREVIEW MANAGER 0x4027F670)
// UPGRADED: mods -- unloadCdXffFile is hookable
inline void unloadCdXffFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdXffFile, sheetHandle, a1, obj);
    const uint32_t size = sheetFileGetSize(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f67c
    binarySizeXff() -= static_cast<int32_t>(size);  // lw/subu/sw @0x4027f690..0x4027f69c
    if (obj == 0)
        return;                                                 // beq @0x4027f698
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));  // j   @0x4027f6a8
}

// Exact port of garbageColResCallBack (PREVIEW MANAGER 0x4027F6C0)
// UPGRADED: mods -- garbageColResCallBack is hookable
//   Tail thunk: j isysMoveModuleObj (R_MIPS_26 @0x4027f6cc), a0/a1 pass through untouched.
//   Registered by loadCdColResFile via iosMallocSetExecGarbageCallback as the garbage-move
//   callback for the collision-resource block (the invented-hook body had dropped it to 0).
inline void garbageColResCallBack(int32_t obj, int32_t dst) {
    AOM_MOD_HOOK(garbageColResCallBack, obj, dst);
    ::kernel::isysMoveModuleObj(obj, dst);
}

// Exact port of unloadCdColResFile (PREVIEW MANAGER 0x4027F6D8)
// UPGRADED: mods -- unloadCdColResFile is hookable
inline void unloadCdColResFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdColResFile, sheetHandle, a1, obj);
    const uintptr_t o = static_cast<uintptr_t>(obj);
    const int32_t* colRes = ::kernel::ps2mem::ps2ptr<const int32_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::IsysModuleObj*>(o)->entry));  // lw a0,32(s1)
    if (IsClusterCollision(colRes)) {                                     // jal @0x4027f6f0
        const uint32_t size = sheetFileGetSize(
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f700
        binarySizeColResCluster() -= static_cast<int32_t>(size);  // lw/subu/sw @0x4027f710..0x4027f71c
    } else {
        const uint32_t size = sheetFileGetSize(
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));  // jal @0x4027f720
        binarySizeColResNormal() -= static_cast<int32_t>(size);  // lw/subu/sw @0x4027f730..0x4027f738
    }
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));  // j   @0x4027f74c
}
