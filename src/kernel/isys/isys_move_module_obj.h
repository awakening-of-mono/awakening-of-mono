#pragma once
// BODY FRAGMENT: included INSIDE `namespace kernel` (isys/isys_backend.h), after isysPlaceModuleObj,
// ps2mem and gamecore::DldSysUndefSymbol are declared. Do not open a namespace here.

// Exact port of isysMoveModuleObj (RETAIL KERNEL 0x40008488)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40008438 -- a re-pointed export record clears +0x04 and unbinds every importer on its chain (symbol +0x0D = 1, value = DldSysUndefSymbol, link words cleared)
// UPGRADED: mods -- isysMoveModuleObj is hookable
// a1 is the module's XFF image at its new address; the image has already been moved.
inline void isysMoveModuleObj(int32_t obj, int32_t xffData) {
    AOM_MOD_HOOK(isysMoveModuleObj, obj, xffData);
    auto W = [](int32_t base, uint32_t off) -> int32_t& {
        return *ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(base) + off);
    };
    auto U8 = [](int32_t a) -> uint32_t { return *ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(a)); };
    auto U16 = [](int32_t a) -> uint32_t { return *ps2mem::ps2ptr<uint16_t>(static_cast<uint32_t>(a)); };
    IsysModuleObj* const mo = ps2mem::ps2ptr<IsysModuleObj>(static_cast<uint32_t>(obj));

    isysPlaceModuleObj(
        xffData, obj, static_cast<int32_t>(mo->header.partition),
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::allocVarSize)),
        static_cast<int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::destroyAndReturnZero)),
        ::gamecore::DldSysUndefSymbol,
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::printfNoop)), 0);

    mo->entry = static_cast<uint32_t>(W(xffData, 0x10));
    mo->elfInfo = static_cast<uint32_t>(xffData);
    const uint32_t f = mo->flags & ~kIsysModRelocated;
    mo->flags = f;
    if (static_cast<int32_t>(f) >= 0)
        return;

    int32_t symtab = W(xffData, 0x28);
    int32_t rec = static_cast<int32_t>(mo->symbolKeys);
    if (rec != 0) {
        const uint32_t b = U8(xffData + 0x0C);
        const int32_t skip = (b != 0) ? static_cast<int32_t>(b) + 1 : 2;
        int32_t sym = symtab + (skip << 4);
        for (int32_t n = W(xffData, 0x24) - skip - 1; n != -1; --n, sym += 16) {
            if (U16(sym + 14) == 0)
                continue;
            StrHashKey* const key = ps2mem::ps2ptr<StrHashKey>(static_cast<uint32_t>(rec));
            if (key->symbol != 0) {
                int32_t link = static_cast<int32_t>(key->firstImport);
                key->symbol = static_cast<uint32_t>(sym);
                key->firstImport = 0;
                while (link != 0) {
                    const int32_t next = W(link, 0x0C);
                    const int32_t importSym = W(link, 0x04);
                    ElfInfoSymbol* const importSymRec = ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<uint32_t>(importSym));
                    importSymRec->other = 1;
                    importSymRec->value = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
                    W(link, 0x08) = 0;
                    W(link, 0x0C) = 0;
                    link = next;
                }
            }
            rec += 16;
        }
        symtab = W(xffData, 0x28);
    }

    int32_t imp = static_cast<int32_t>(mo->importRecords);
    int32_t idx = W(xffData, 0x20);
    for (int32_t n = W(xffData, 0x1C) - 1; n != -1; --n, idx += 4, imp += 16)
        W(imp, 0x04) = symtab + (W(idx, 0x00) << 4);
}
