#pragma once

#include <cstdint>

namespace manager {

// sheetSearchLoadedObjectByHash — the faithful sheetMgrSearchSheetDataObj
// (0x402D7E40) over a 32-bit reader functor. regBase = the registry base
// (*(0x40313980)). Returns the matched list NODE (node[+0x38] is the object), or 0.
template <class Reader>
inline uint32_t sheetSearchLoadedObjectByHash(uint32_t regBase, uint32_t sheetType, uint32_t nameHash, Reader rd32) {
    uint32_t descriptor = rd32(regBase + sheetType * 4);  // registry[type]
    if (descriptor == 0)
        return 0;
    uint32_t node = rd32(descriptor + 0x40);  // loaded-objects list head
    while (node != 0) {
        uint32_t hdr = rd32(node + 0x38);           // node[+0x38] = object header
        if (hdr != 0 && rd32(hdr + 4) == nameHash)  // header[+4] = object self-hash
            return node;
        node = rd32(node + 0x54);  // next
    }
    return 0;
}

// Sheet-type registry descriptor field offsets (RE'd, capture-verified).
constexpr uint32_t SHEET_DESC_MODDESC = 0x38;     // -> modDesc (modDesc+0 = name str)
constexpr uint32_t SHEET_DESC_TYPE = 0x3c;        // = the sheet type id
constexpr uint32_t SHEET_DESC_LOADEDLIST = 0x40;  // loaded-objects list head
constexpr uint32_t SHEET_DESC_SIZE = 0x44;        // _isysCreateObj size arg (68)

// Sheet-object wrapper NODE field offsets (RE'd, capture-verified).
constexpr uint32_t SHEET_NODE_OBJ_A = 0x20;  // *(node+0x20) = the placed object
constexpr uint32_t SHEET_NODE_OBJ = 0x38;    // node+0x38 = the placed object
constexpr uint32_t SHEET_NODE_DESC = 0x3c;   // node+0x3c = registry[type] descriptor
constexpr uint32_t SHEET_NODE_NEXT = 0x54;   // node+0x54 = next node
constexpr uint32_t SHEET_NODE_SIZE = 0x58;   // _isysCreateObj size arg (88)

template <class Alloc, class Writer, class ByteWriter>
inline uint32_t registerSheetCallbackHost(uint32_t regBase, uint32_t type, const char* typeName, uint32_t nodeSize,
                                          Alloc alloc, Writer wr32, ByteWriter wrBytes) {
    // Lay the name string + a small modDesc record. modDesc+0x00 = name ptr.
    uint32_t nameLen = 0;
    while (typeName && typeName[nameLen])
        nameLen++;
    uint32_t namePtr = alloc(nameLen + 1);
    wrBytes(namePtr, typeName, nameLen + 1);
    uint32_t modDesc = alloc(0x30);  // sheetCreateTypeDescriptor's *(desc+0x20) modDesc
    wr32(modDesc + 0x00, namePtr);   // modDesc+0 = name string (sheetIdToName)
    wr32(modDesc + 0x0c, nodeSize);  // modDesc+0x0c = node-record size (class)
    // The descriptor itself (the _isysCreateObj 68-byte module object).
    uint32_t desc = alloc(SHEET_DESC_SIZE);
    wr32(desc + SHEET_DESC_MODDESC, modDesc);  // +0x38 -> modDesc
    wr32(desc + SHEET_DESC_TYPE, type);        // +0x3c = type
    wr32(desc + SHEET_DESC_LOADEDLIST, 0);     // +0x40 = empty list
    wr32(modDesc + 0x2c, desc);                // modDesc+0x2c back-ptr (sheetCreateTypeDescriptor)
    wr32(regBase + type * 4, desc);            // registry[type] = desc
    return desc;
}

template <class Alloc, class Reader, class Writer>
inline uint32_t sheetLoadedListInsertHost(uint32_t regBase, uint32_t type, uint32_t obj, Alloc alloc, Reader rd32,
                                          Writer wr32) {
    uint32_t desc = rd32(regBase + type * 4);  // registry[type] descriptor
    if (desc == 0)
        return 0;                            // type not registered -> drop
    uint32_t node = alloc(SHEET_NODE_SIZE);  // _isysCreateObj 88-byte wrapper
    if (node == 0)
        return 0;
    wr32(node + SHEET_NODE_OBJ_A, obj);  // *(node+0x20) = object
    wr32(node + SHEET_NODE_OBJ, obj);    // *(node+0x38) = *(node+0x20)
    wr32(node + SHEET_NODE_DESC, desc);  // *(node+0x3c) = descriptor
    wr32(obj + 0x14, node);              // *(obj+0x14) = node (back-ptr)
    uint32_t oldHead = rd32(desc + SHEET_DESC_LOADEDLIST);
    wr32(node + SHEET_NODE_NEXT, oldHead);     // node->next = old head
    wr32(desc + SHEET_DESC_LOADEDLIST, node);  // head = node (PREPEND)
    return node;
}

// Result of one bind pass over a stage-data module's reference table.
struct StageDataBindResult {
    int records = 0;    // total records walked (excludes the null terminator)
    int bound = 0;      // records whose (type,hash) resolved to a resident object
    int defaulted = 0;  // records left at the default fn (no resident match)
    bool ok = false;
};

template <class Reader, class Writer>
inline StageDataBindResult bindStageDataReferences(uint32_t modBase, uint32_t regBase, uint32_t defaultFn, Reader rd32,
                                                   Writer wr32) {
    StageDataBindResult r;
    uint32_t rec = modBase + 0x0c;  // reference table head
    for (int i = 0; i < 100000; i++) {
        uint32_t word0 = rd32(rec);
        uint32_t hash = rd32(rec + 4);
        if (word0 == 0 && hash == 0)
            break;  // null terminator
        uint32_t type = rd32(rec + 8);
        uint32_t node = sheetSearchLoadedObjectByHash(regBase, type, hash, rd32);
        if (node != 0) {
            uint32_t obj = rd32(node + 0x38);  // node[+0x38] = the loaded object
            wr32(rec, obj);                    // record word0 = object
            r.bound++;
        } else {
            if (defaultFn != 0)
                wr32(rec, defaultFn);  // per-type missing-object default
            r.defaulted++;
        }
        rec += 12;
        r.records++;
    }
    r.ok = (r.records > 0);
    return r;
}

}  // namespace manager
