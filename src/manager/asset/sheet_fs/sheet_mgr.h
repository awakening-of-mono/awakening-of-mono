#pragma once
// Pure body fragment - namespace / includes provided by the sheet_fs.h umbrella.

// Exact port of sheetHeaderObjSearchSheetId (PREVIEW MANAGER 0x402d7e00):
// UPGRADED: mods -- sheetHeaderObjSearchSheetId is hookable
inline uint32_t sheetHeaderObjSearchSheetId(int sheetId) {
    AOM_MOD_HOOK(sheetHeaderObjSearchSheetId, sheetId);
    int globalBase = sheetRegistryTable();
    return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(sheetId * 4 + globalBase));
}

// Exact port of sheetMgrSheetHeaderSearchSheetDataObj (PREVIEW MANAGER 0x402d7e18):
// UPGRADED: mods -- sheetMgrSheetHeaderSearchSheetDataObj is hookable
inline int sheetMgrSheetHeaderSearchSheetDataObj(int header, int dataId) {
    AOM_MOD_HOOK(sheetMgrSheetHeaderSearchSheetDataObj, header, dataId);
    int node = ::kernel::ps2mem::ps2ptr<SheetTypeDescriptor>(static_cast<std::uint32_t>(header))->firstModule;
    while (node != 0) {
        if (static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                 static_cast<std::uint32_t>(
                                     ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->desc))
                                 ->nameHash) == dataId) {
            return node;
        }
        node = ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->nextInOwner;
    }
    return 0;
}

// Exact port of sheetMgrSearchSheetDataObj (PREVIEW MANAGER 0x402d7e40):
// UPGRADED: mods -- sheetMgrSearchSheetDataObj is hookable
inline int sheetMgrSearchSheetDataObj(int sheetId, int dataId) {
    AOM_MOD_HOOK(sheetMgrSearchSheetDataObj, sheetId, dataId);
    int globalBase = sheetRegistryTable();
    int header = *::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(sheetId * 4 + globalBase));
    int node = ::kernel::ps2mem::ps2ptr<SheetTypeDescriptor>(static_cast<std::uint32_t>(header))->firstModule;
    while (node != 0) {
        if (static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                 static_cast<std::uint32_t>(
                                     ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->desc))
                                 ->nameHash) == dataId) {
            return node;
        }
        node = ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->nextInOwner;
    }
    return 0;
}

// Exact port of sheetMgrGetSegLoadHeader (PREVIEW MANAGER 0x402D7EE0):
// UPGRADED: mods -- sheetMgrGetSegLoadHeader is hookable
inline int32_t sheetMgrGetSegLoadHeader() {
    AOM_MOD_HOOK(sheetMgrGetSegLoadHeader);
    return sheetListState::segLoadListHead;
}

// Exact port of sheetMgrAddSegInitList (PREVIEW MANAGER 0x402D7EF0):
// UPGRADED: mods -- sheetMgrAddSegInitList is hookable
inline void sheetMgrAddSegInitList(int32_t entry) {
    AOM_MOD_HOOK(sheetMgrAddSegInitList, entry);
    ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(entry))->nextInit = 0;
    if (sheetListState::segInitListHead != 0) {
        ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(sheetListState::segInitListTail))->nextInit =
            entry;
    } else {
        sheetListState::segInitListHead = entry;
    }
    sheetListState::segInitListTail = entry;
}

// Exact port of sheetMgrGetSegInitHeader (PREVIEW MANAGER 0x402D7F68):
// UPGRADED: mods -- sheetMgrGetSegInitHeader is hookable
inline int32_t sheetMgrGetSegInitHeader() {
    AOM_MOD_HOOK(sheetMgrGetSegInitHeader);
    return sheetListState::segInitListHead;
}

// Exact port of sheetMgrCheckSegInitList (PREVIEW MANAGER 0x402d7f28):
// UPGRADED: mods -- sheetMgrCheckSegInitList is hookable
inline int32_t sheetMgrCheckSegInitList(int32_t module) {
    AOM_MOD_HOOK(sheetMgrCheckSegInitList, module);
    int32_t node = sheetListState::segInitListHead;
    if (node == 0) {
        return 0;
    }

    if (node == module) {
        return 1;
    }

    for (int32_t initModule = ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->nextInit;
         initModule != 0;
         initModule = ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(initModule))->nextInit) {
        if (initModule == module) {
            return 1;
        }
    }

    return 0;
}

// Exact port of sheetMgrSetNoWaitMode (PREVIEW MANAGER 0x402d8930):
// UPGRADED: mods -- sheetMgrSetNoWaitMode is hookable
inline void sheetMgrSetNoWaitMode(uint32_t mode) {
    AOM_MOD_HOOK(sheetMgrSetNoWaitMode, mode);
    reinterpret_cast<uint32_t&>(sheetMgrNoWaitMode()) = mode;
}
