// Exact port of fsEffectSetParamSheetSeg (RETAIL MANAGER 0x4020D8E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020D090 -- the resolved segment is inserted into the effect list
// UPGRADED: mods -- fsEffectSetParamSheetSeg is hookable
inline void fsEffectSetParamSheetSeg(uint32_t packedRefPtr) {
    AOM_MOD_HOOK(fsEffectSetParamSheetSeg, packedRefPtr);
    // No null test before 0x4020D8F8: callObjectFromPackedRef passes 0x1a8 when no mode is selected.
    const uint32_t v = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(packedRefPtr));
    const uint32_t back = v & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container =
        (back == 0) ? 0u : static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(packedRefPtr - back));

    extern int32_t DldSysUndefSymbol;
    int32_t seg;
    if (container == 0 || container == static_cast<uint32_t>(DldSysUndefSymbol)) {
        seg = 0;
    } else {
        const uint32_t desc = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(container)->type.addr;
        const int32_t stride = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(desc)->recordSize);
        seg = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(container)->dataAdrs) +
              static_cast<int32_t>((v >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                  stride;
    }
    if (seg == 0)
        return;
    ::fsEffectListInsert(seg);
}
