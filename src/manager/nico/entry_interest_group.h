// Exact port of EntryInterestGroup (PREVIEW MANAGER 0x4027F9C0).
// UPGRADED: mods -- EntryInterestGroup is hookable
inline void EntryInterestGroup(int32_t baseGroupID, int64_t isysGroup, const uint32_t* packedPtr) {
    AOM_MOD_HOOK(EntryInterestGroup, baseGroupID, isysGroup, packedPtr);
    extern void isysAddGroupWithLinkParam(int32_t group, int32_t id, int p3, int p4);
    extern int32_t DldSysUndefSymbol;

    uint32_t offset = *packedPtr & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t* scriptData = nullptr;
    if (offset != 0) {
        scriptData = reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(packedPtr) - offset);
    }

    if (scriptData == nullptr ||
        scriptData == reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol)))) {
        return;
    }

    uint32_t index = (*packedPtr >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
    int32_t* layoutData = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(scriptData[2]));
    int32_t stride = layoutData[3];
    int32_t* entryBase = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(scriptData[4] + index * stride));

    int32_t* interestArray = reinterpret_cast<::manager::LayoutObjSheetRec*>(entryBase)->groupFlags;

    int32_t groupID = baseGroupID + 4;
    for (int i = 0; i < 16; i++) {
        if (interestArray[i] != 0) {
            isysAddGroupWithLinkParam(static_cast<int32_t>(isysGroup), groupID, 0, 0);
        }
        groupID += 4;
    }
}
