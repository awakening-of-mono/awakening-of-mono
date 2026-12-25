#pragma once
// Pure body fragment - namespace / includes provided by the sheet_fs.h umbrella.

extern "C" void aomcc_sheet_execCompletionCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

// Exact port of sheetFsGetStageTexSegIndex (PREVIEW MANAGER 0x402D4A18):
// UPGRADED: mods -- sheetFsGetStageTexSegIndex is hookable
inline int32_t sheetFsGetStageTexSegIndex(int32_t p1, int32_t p2) {
    AOM_MOD_HOOK(sheetFsGetStageTexSegIndex, p1, p2);
    const int32_t sheetState = reinterpret_cast<const int32_t&>(sheetFileIndex());  // 40124a38 lw a1
    const uint32_t tableBase =
        ::kernel::ps2mem::ps2ptr<const ::manager::SheetFileIndexEntry>(static_cast<std::uint32_t>(sheetState))
            ->subEntries;  // 40124a44 lw a0
    // 40124a18/1c/20/4c: `div (p1+5),10` then mfhi — a SIGNED remainder, which is what C++'s %
    // gives (both truncate toward zero).  40124a34/3c/40/48: (4 - p2) * 10.
    const int32_t idx = (4 - p2) * 10 + (p1 + 5) % 10;
    return ::kernel::ps2mem::ps2ptr<const ::manager::SheetFileSubEntry>(tableBase)[idx].segIndex;
}

// Exact port of sheetFsAddStageTexSegIndex (PREVIEW MANAGER 0x402D4A70):
// UPGRADED: mods -- sheetFsAddStageTexSegIndex is hookable
inline int32_t sheetFsAddStageTexSegIndex(int32_t index) {
    AOM_MOD_HOOK(sheetFsAddStageTexSegIndex, index);
    const uint32_t base = stageTexSegTable();  // 40124a78
    auto* const slot =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(base + static_cast<uint32_t>(index) * 8u));
    const int32_t before = *slot;  // 40124a80
    *slot = before + 1;            // 40124a84/8c
    return before;
}

// Exact port of sheetFsDecStageTexSegIndex (PREVIEW MANAGER 0x402D4A90):
// UPGRADED: mods -- sheetFsDecStageTexSegIndex is hookable
inline int32_t sheetFsDecStageTexSegIndex(int32_t index) {
    AOM_MOD_HOOK(sheetFsDecStageTexSegIndex, index);
    const uint32_t base = stageTexSegTable();  // 40124a98
    auto* const slot =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(base + static_cast<uint32_t>(index) * 8u));
    const int32_t after = *slot - 1;  // 40124aa0/a4
    *slot = after;                    // 40124aac
    return after;
}

// Exact port of sheetFsExistTexSegIndexCallBack (PREVIEW MANAGER 0x402D4AB0):
// UPGRADED: mods -- sheetFsExistTexSegIndexCallBack is hookable
inline void sheetFsExistTexSegIndexCallBack(void (*callback)(int32_t)) {
    AOM_MOD_HOOK(sheetFsExistTexSegIndexCallBack, callback);
    // 40124abc/b00/b18 and 40124ae4: sect=13 NOBITS relocations, addends 0xA36C and 0xA368
    // off symBase 0x4031B200.  Both cells are re-read on every iteration.
    const auto* const entryCount = &stageTexSegCount();
    const auto* const tableCell = &stageTexSegTable();
    for (int32_t i = 0; i < *entryCount; i++) {
        auto* const slot =
            reinterpret_cast<int32_t*>(static_cast<uintptr_t>(*tableCell + static_cast<uint32_t>(i) * 8u));
        if (*slot != 0) {
            callback(i);
            *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(*tableCell + static_cast<uint32_t>(i) * 8u)) = 0;
        }
    }
}

// Exact port of sheetFsSetStageTexSegTexSegDef (PREVIEW MANAGER 0x402d4b50):
// UPGRADED: mods -- sheetFsSetStageTexSegTexSegDef is hookable
inline void sheetFsSetStageTexSegTexSegDef(int index, uint32_t value) {
    AOM_MOD_HOOK(sheetFsSetStageTexSegTexSegDef, index, value);
    const uint32_t base = stageTexSegTable();  // 40124b58
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(base + static_cast<uint32_t>(index) * 8u + 4u)) =
        value;
}

// Exact port of sheetFsGetStageTexSegTexSegDef (PREVIEW MANAGER 0x402d4b68):
// UPGRADED: mods -- sheetFsGetStageTexSegTexSegDef is hookable
inline uint32_t sheetFsGetStageTexSegTexSegDef(int index) {
    AOM_MOD_HOOK(sheetFsGetStageTexSegTexSegDef, index);
    const uint32_t base = stageTexSegTable();  // 40124b70
    return *::kernel::ps2mem::ps2ptr<const uint32_t>(
        static_cast<std::uint32_t>(base + static_cast<uint32_t>(index) * 8u + 4u));
}

// Exact port of sheetFsLoadMap (PREVIEW MANAGER 0x402D4E00)
// UPGRADED: mods -- sheetFsLoadMap is hookable
inline void sheetFsLoadMap(const char* stageName, int dataType, int blockType, int qualityIdx, int specialFsKey3,
                           void (*callback)(int, int)) {
    AOM_MOD_HOOK(sheetFsLoadMap, stageName, dataType, blockType, qualityIdx, specialFsKey3, callback);
    int32_t seg = -1;  // 40124e14

    const int32_t descTable = sheetFsSpecialFs();
    if (descTable != 0) {  // 40124e50
        // The 8-byte key record at sp+0.  Bytes 4..5 are the only ones this function leaves
        // unwritten, and sheetFsFindDescriptorByKey's type-2 arm zeroes them (`sh zero,4(key)` @0x40125320)
        // before its 8-byte memcmp, so the zero-init here is exactly what the binary compares.
        uint8_t key[8] = {};
        key[0] = ::manager::kSheetFsKeyMap;                                                            // 40124e60
        key[1] = static_cast<uint8_t>(dataType);                                                       // 40124e68
        key[2] = static_cast<uint8_t>(blockType);                                                      // 40124e6c
        key[3] = static_cast<uint8_t>(specialFsKey3);                                                  // 40124e64
        reinterpret_cast<::manager::SheetFsKey*>(key)->qualityIdx = static_cast<int16_t>(qualityIdx);  // 40124e74
        seg = sheetFsFindDescriptorByKey(descTable, key);                                              // 40124e70
    }

    if (seg < 0) {  // 40124e78 bgez
        // 40124e7c/80: HI16 addend 0x00010000 + LO16 addend 0xFFFFA398, sect 13 (NOBITS,
        // base 0x4031B200) -> 0x40325598 entry count, 0x4032559C entry array, stride 0x28.
        auto* const pCount = &sheetMapCount();
        auto* const pBase = &sheetMapTable();

        uint32_t entry = 0;  // s4, 40124e24
        bool found = false;
        int32_t count = *pCount;     // 40124e84
        if (count > 0) {             // 40124e88 blez
            uint32_t base = *pBase;  // 40124e98
            int32_t i = 0;           // s2
            int32_t off = 0;         // s0
            for (;;) {
                entry = base + static_cast<uint32_t>(off);  // 40124ea4
                off += 0x28;                                // 40124ea8
                const uint32_t entName =
                    *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(entry));  // 40124eb0
                if (std::strcmp(stageName, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(entName))) ==
                    0) {
                    found = true;  // 40124eb4
                    break;
                }
                // 40124ebc / 40124ecc re-read BOTH cells on every iteration.
                count = *pCount;
                ++i;
                base = *pBase;
                if (i >= count)
                    break;  // 40124ec4/c8
            }
        }

        if (!found) {
            // 40124ed8, a0 = .rodata 0x4031A400 (sect-10 symBase 0x40314740 + addend 0x5CC0).
            ::kernel::iosJumpRecoverPoint("sheetFsLoadMap:world name %s not found\n", stageName);
            return;
        }

        const auto* const e = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(entry));

        // 40124ee4..40124f5c.  Only (dataType, blockType) in {2,1,0} x {0,1} selects a field;
        // every other pair reaches the param-error diagnostic at 0x40124f60.
        int field;
        if (dataType == 2)
            field = (blockType == 0) ? 4 : (blockType == 1 ? 5 : -1);
        else if (dataType == 1)
            field = (blockType == 0) ? 6 : (blockType == 1 ? 7 : -1);
        else if (dataType == 0)
            field = (blockType == 0) ? 8 : (blockType == 1 ? 9 : -1);
        else
            field = -1;

        if (field < 0) {
            // 40124f6c, a0 = .rodata 0x4031A428 (symBase + addend 0x5CE8), a1 = stageName,
            // a2 = dataType, a3 = blockType (the last in the jal's delay slot @0x40124f70).
            ::kernel::iosJumpRecoverPoint("sheetFsLoadMap:world name %s param error dataType:%d blockType:%d\n",
                                          stageName, dataType, blockType);
            return;
        }

        // 40124f74/78/7c
        seg = *::kernel::ps2mem::ps2ptr<const int32_t>(
            static_cast<std::uint32_t>(static_cast<uint32_t>(e[field]) + static_cast<uint32_t>(qualityIdx) * 8u));
    }

    ::kernel::iosCdStStart(seg);  // 40124f80
    // 40124f8c/90: the reloaded pointer is NOT null-tested -- the binary calls it outright, and
    // the port keeps that.  The word goes to the link-bridge seam (0x402D5AC8 here) instead of
    // being cast to a function pointer and executed at a raw PS2 module address.
    aomcc_sheet_execCompletionCallback(  // 40124f90 jalr
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(callback)), 0, 0);
    ::kernel::iosCdStStop();  // 40124f98
}

// Exact port of sheetFileLoadMap (PREVIEW MANAGER 0x402D6058)
// UPGRADED: mods -- sheetFileLoadMap is hookable
inline void sheetFileLoadMap(const char* stageName, int32_t dataType, int32_t blockType, int32_t qualityIdx, int32_t t0,
                             int32_t partition, int32_t completion) {
    AOM_MOD_HOOK(sheetFileLoadMap, stageName, dataType, blockType, qualityIdx, t0, partition, completion);
    sheetFileCompletion() = completion;  // 4012606C
    sheetFilePtn() = partition;          // 40126088
    sheetFileMapArg() = dataType;        // 4012608C
    sheetFileMapCount() = t0;            // 40126090

    sheetFsLoadMap(stageName, dataType, blockType, qualityIdx, t0,
                   reinterpret_cast<void (*)(int, int)>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                       ::kernel::name_registry::fn::manager::sheetFileMapLoadCallback))));  // 40126094
}

// Exact port of sheetFsGetDirectFileSize (PREVIEW MANAGER 0x402D51A8)
// UPGRADED: mods -- sheetFsGetDirectFileSize is hookable
inline int32_t sheetFsGetDirectFileSize(int32_t index) {
    AOM_MOD_HOOK(sheetFsGetDirectFileSize, index);
    const int32_t* table =
        reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(sheetDirectFileTable()));  // 401251b0 lw v1
    return table[index * 2 + 1];                                                           // 401251bc lw v0,4(v1)
}

// Exact port of sheetFsSrhSpecialFs (PREVIEW MANAGER 0x402d51c0):
// UPGRADED: mods -- sheetFsSrhSpecialFs is hookable
inline intptr_t sheetFsSrhSpecialFs(const char* name) {
    AOM_MOD_HOOK(sheetFsSrhSpecialFs, name);
    const int32_t* const gSpecial = &sheetSpecialFs();

    int32_t count = gSpecial[0];  // 401251d0 lw v0,0(v1)
    if (count <= 0) {             // 401251ec blez v0 -> 40125238
        return 0;                 // 40125238 daddu v0,zero,zero
    }

    int32_t offset = 0;                    // s1
    for (int32_t i = 0; i < count; ++i) {  // s2; 4012522c slt v0,s2,v0
        // 401251fc / 40125234 lw v0,4(s3) -- the table pointer is re-read every iteration
        // (once up front, then again in the loop-back delay slot at 40125234).
        const int32_t tablePs2 = gSpecial[1];
        const std::uint8_t* const entry =  // 40125204 addu s0
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(tablePs2))) +
            offset;
        offset += 12;  // 40125208 addiu s1,s1,12

        const int32_t namePs2 = *reinterpret_cast<const int32_t*>(entry);
        const char* const entryName = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(namePs2));

        if (std::strcmp(entryName, name) == 0) {  // 40125214 bnel v0,zero (NOT taken)
            return static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(entry));
        }

        count = gSpecial[0];
    }
    return 0;  // 40125238
}

// Exact port of sheetFsSetSpecialFs (PREVIEW MANAGER 0x402D5260)
// UPGRADED: mods -- sheetFsSetSpecialFs is hookable
inline void sheetFsSetSpecialFs(int32_t enable, int32_t mode) {
    AOM_MOD_HOOK(sheetFsSetSpecialFs, enable, mode);
    sheetFsSpecialFs() = enable;                                // 4012527C
    const int32_t cdMode = (enable != 0 && mode != 0) ? 1 : 0;  // 4012526C/74
    kernel::iosCdSetMode(cdMode);                               // 40125280
}

}  // namespace manager
// Field +8 (entry unload) word seam, defined in link/link_bridges.h.
extern "C" void aomcc_sheet_execEntryUnloadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                    std::int32_t a2);
namespace manager {

// Exact port of sheetFileUnloadCallBack (PREVIEW MANAGER 0x402D5390)
// UPGRADED: mods -- sheetFileUnloadCallBack is hookable
inline void sheetFileUnloadCallBack(uint32_t sheetObj) {
    AOM_MOD_HOOK(sheetFileUnloadCallBack, sheetObj);
    const uint32_t descAddr = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const SheetModule>(sheetObj)->desc);
    const ::kernel::SheetHeader* const descSheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(descAddr);
    const int32_t rowCount = static_cast<int32_t>(descSheet->count);
    if (rowCount <= 0)
        return;
    // 401253d0 -- the blez delay slot, a plain branch, so it always runs.
    const ::kernel::SheetType* const s4 = descSheet->type.get();

    for (int32_t row = 0; row < rowCount; ++row) {  // s8, 40125484/4012548c
        int32_t fieldCount = static_cast<int32_t>(s4->entryCount);
        const int32_t stride = static_cast<int32_t>(s4->recordSize);
        // 401253e4/401253e8/401253ec: v1 = *(s6+0x10) + stride*row, spilled to sp+4.
        const uint32_t rowBase = descSheet->dataAdrs + static_cast<uint32_t>(stride * row);
        if (fieldCount <= 0)
            continue;        // 401253f0 blez a0
        int32_t cursor = 0;  // s5 -- byte cursor
        int32_t field = 0;   // s7 -- entry counter
        do {
            // 401253fc/40125400: descriptor = *(s4+0x1c) + cursor ; 40125404 cursor += 12
            const int32_t* const desc = ::kernel::ps2mem::ps2ptr<const int32_t>(
                static_cast<std::uint32_t>(s4->entries + static_cast<uint32_t>(cursor)));
            cursor += 12;
            const uint32_t handler = static_cast<uint32_t>(desc[2]);
            if (handler != 0) {                    // 4012540c beq s3,zero -> 40125470
                const int32_t fieldOff = desc[0];  // 40125410 (plain-beq delay, always runs)
                // 40125414/40125418: s1 = sp[1] + v1 ; 4012541c lw s2,0(s1)
                const uint32_t* const rec = ::kernel::ps2mem::ps2ptr<const uint32_t>(
                    static_cast<std::uint32_t>(rowBase + static_cast<uint32_t>(fieldOff)));
                const uint32_t handle = rec[0];
                if (handle != 0) {
                    const int32_t recWord1 = static_cast<int32_t>(rec[1]);  // 40125428
                    // 4012542c/40125430: MANAGER .bss + 0xA3B8 through the low-RAM shadow.
                    int32_t* const work = &sheetFileUnloadWork();  // .bss+0xa3b8 (sect=13 LO16 @0x402d5430)
                    work[3] = fieldOff;
                    work[4] = recWord1;
                    work[0] = 0;
                    work[1] = static_cast<int32_t>(descAddr);
                    work[2] = row;
                    // 40125444 bne s0,zero -> 4012545c.  s0 is the fixed .bss address above,
                    // so this arm never runs on PS2 either; kept because it is what the code
                    // says.
                    if (work == nullptr) {
                        ::kernel::iosJumpRecoverPoint(  // 402D5454; a1 = s2 (handle)
                            ::kernel::ps2mem::ps2ptr<const char>(
                                static_cast<std::uint32_t>(cell::manager::errSheetFileNotOpen)),
                            reinterpret_cast<const char*>(static_cast<uintptr_t>(handle)));
                    }
                    aomcc_sheet_execEntryUnloadCallback(handler,
                                                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(work)),
                                                        static_cast<int32_t>(handle), static_cast<int32_t>(rec[2]));
                    fieldCount = static_cast<int32_t>(s4->entryCount);
                }
            }
            ++field;  // 40125470, or 40125424's delay slot
        } while (field < fieldCount);  // 40125474 slt / 40125478 bnel
    }
}

// Exact port of sheetFileGetSize (PREVIEW MANAGER 0x402D5F88)
// UPGRADED: mods -- sheetFileGetSize is hookable
inline uint32_t sheetFileGetSize(const uint8_t* sheetFile) {
    AOM_MOD_HOOK(sheetFileGetSize, sheetFile);
    uint32_t val;
    std::memcpy(&val, sheetFile + 0x10, sizeof(uint32_t));
    return val;
}

// Exact port of sheetFsLoadSegmentIndex (RETAIL MANAGER 0x402E28C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D4C60 -- a language-indexed segment row is 40 bytes (5 languages)
// UPGRADED: mods -- sheetFsLoadSegmentIndex is hookable
inline void sheetFsLoadSegmentIndex(int32_t nameStr, int32_t a1 /*a1 — never read in the body*/, int32_t segIndex,
                                    void (*done)(int, int)) {
    AOM_MOD_HOOK(sheetFsLoadSegmentIndex, nameStr, a1, segIndex, done);
    const char* const name = reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(nameStr)));

    int32_t sector = -1;

    // The descriptor table is the word after sheetFsLanguageCode.
    const int32_t descTable = sheetFsSpecialFs();
    if (descTable != 0) {
        // A 6-byte copy of the .rodata string "stage" onto the frame, strcmp'd against the name.
        char stageName[6];
        std::memcpy(stageName, "stage", 6);

        uint8_t key[8] = {};
        reinterpret_cast<::manager::SheetFsKey*>(key)->segIndex = static_cast<int16_t>(segIndex);
        key[0] =
            (std::strcmp(stageName, name) != 0) ? ::manager::kSheetFsKeySegment : ::manager::kSheetFsKeyStageSegment;

        sector = sheetFsFindDescriptorByKey(descTable, key);
    }

    if (sector < 0) {
        // Linear scan of the .bss entry array (retail .bss+0xA4E8 count, +0xA4F0 base), stride 28.
        auto* const pCount = &sheetSegDefCount();
        auto* const pBase = reinterpret_cast<const uint32_t*>(&sheetSegDefTable());

        uint32_t entry = 0;  // s1
        bool found = false;
        int32_t count = *pCount;
        if (count > 0) {
            uint32_t base = *pBase;
            int32_t i = 0;    // s2
            int32_t off = 0;  // s0
            for (;;) {
                entry = base + static_cast<uint32_t>(off);
                off += 28;
                const uint32_t entName = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(entry));
                if (std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(entName))) == 0) {
                    found = true;
                    break;
                }
                count = *pCount;
                ++i;
                base = *pBase;
                if (i >= count)
                    break;
            }
        }

        if (!found) {
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                              static_cast<std::uint32_t>(cell::manager::errSheetSegIndexNotFound)),
                                          name);
            return;
        }

        auto* const e = ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(entry));

        const auto* const idxTable = reinterpret_cast<const int16_t*>(static_cast<uintptr_t>(e[2]));
        const int16_t h = idxTable[segIndex];

        if ((static_cast<uint32_t>(h) & 0x8000u) != 0) {
            // 402e2a00..402e2a24: language-indexed table at entry+0x18, one 40-byte row per
            // segment, 8 bytes per language (sheetFsLanguageCode counts from 1):
            //   a0 = *(int32_t*)(entry[6] + (h & 0x7FFF) * 40 + sheetFsLanguageCode * 8 - 8)
            const int32_t lang = ::sheetFsLanguageCode;
            const uint32_t slot = e[6] + static_cast<uint32_t>(h & 0x7FFF) * 40u + static_cast<uint32_t>(lang) * 8u;
            sector = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(slot - 8u));
        } else {
            sector = *reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(e[5] + static_cast<uint32_t>(h) * 8u));
        }
    }

    ::kernel::iosCdStStart(sector);
    aomcc_sheet_execCompletionCallback(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(done)), 0, 0);
    ::kernel::iosCdStStop();
}

// Exact port of sheetFileLoadSegmentIndex (PREVIEW MANAGER 0x402D5F90)
// UPGRADED: mods -- sheetFileLoadSegmentIndex is hookable
inline void sheetFileLoadSegmentIndex(uint8_t* obj, int32_t category, int32_t param2, int32_t param3) {
    AOM_MOD_HOOK(sheetFileLoadSegmentIndex, obj, category, param2, param3);
    sheetFileCompletion() = param3;  // 0xA3CC
    sheetFilePtn() = param2;         // 0xA3D0
    const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(obj);
    const int32_t arg0 = static_cast<int32_t>(sheet->type->name);
    const int32_t arg1 = static_cast<int32_t>(sheet->name);
    sheetFsLoadSegmentIndex(
        arg0, arg1, category,
        reinterpret_cast<void (*)(int, int)>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::sheetFsLoadSegmentIndexDone))));  // 40125fcc j (tail call)
}

// Exact port of sheetFsLoadStageTex (RETAIL MANAGER 0x402E3080)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D4FD0 -- the body is a tail call of sheetFsLoadSegmentIndex
// UPGRADED: mods -- sheetFsLoadStageTex is hookable
// a1 = .rodata 0x4032A070 and t0 = this function's a2 are passed but never read by the callee.
inline void sheetFsLoadStageTex(int32_t texIndex, void (*done)(int, int), int32_t a2) {
    AOM_MOD_HOOK(sheetFsLoadStageTex, texIndex, done, a2);
    sheetFsLoadSegmentIndex(static_cast<int32_t>(cell::manager::sheetStageTexSegDefName),  // 402e30a0 "stagetexseg_def"
                            static_cast<int32_t>(cell::manager::sheetDefaultName), texIndex, done);  // 402e30a8 j
}

// Exact port of sheetFileLoadStageTex (PREVIEW MANAGER 0x402D60A0)
// UPGRADED: mods -- sheetFileLoadStageTex is hookable
inline void sheetFileLoadStageTex(int32_t texIndex, int32_t param1, int32_t param2) {
    AOM_MOD_HOOK(sheetFileLoadStageTex, texIndex, param1, param2);
    sheetFileCompletion() = param2;  // 0xA3CC
    sheetFilePtn() = param1;         // 0xA3D0
    sheetFsLoadStageTex(texIndex,
                        reinterpret_cast<void (*)(int, int)>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                            ::kernel::name_registry::fn::manager::sheetFsLoadStageTexDone))),
                        param1);
}

inline void sheetfileInit() {
    // 0x401260E4 `j 0x402d49f0`, R_MIPS_26 whose symbol NAME is literally 'sheetFsInit'
    // (sect=1, symBase 0x402D49F0). Five instructions total; the tail call IS the function.
    sheetFsInit();
}
