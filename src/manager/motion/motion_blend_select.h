// Exact port of getBlendBaseMotion (PREVIEW MANAGER 0x40233ba0):
// UPGRADED: mods -- getBlendBaseMotion is hookable
inline uint32_t getBlendBaseMotion(const uint32_t* blendRef) {
    AOM_MOD_HOOK(getBlendBaseMotion, blendRef);
    extern int32_t DldSysUndefSymbol;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blendRef));
    const ::kernel::ps2mem::BackRef<void> w0 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t n0 = w0.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - w0.back()) : 0u;
    const uint32_t list = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                              ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                                    w0.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                              : 0u;
    for (uint32_t at = list;; at += 12u) {
        const ::kernel::ps2mem::BackRef<void> w = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(at);
        const uint32_t n = w.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(at - w.back()) : 0u;
        const uint32_t e = (n != 0 && n != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n)->dataAdrs +
                                     w.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n)->type->recordSize
                               : 0u;
        if (e == 0)
            break;
        if ((::kernel::ps2mem::ps2ptr<::manager::BlendMotionDef>(at)->flags & 1u) != 0)
            return e + 0x50u;
    }
    const ::kernel::ps2mem::BackRef<void> wf = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(list);
    const uint32_t nf = wf.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(list - wf.back()) : 0u;
    const uint32_t first = (nf != 0 && nf != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(nf)->dataAdrs +
                                     wf.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(nf)->type->recordSize
                               : 0u;
    return first + 0x50u;
}

// Exact port of getBlendFirstMotion (RETAIL MANAGER 0x4023E228)
// (retail_MANAGER_XFF_symbols.txt
// UPGRADED: mods -- getBlendFirstMotion is hookable
inline uint32_t getBlendFirstMotion(const uint32_t* blendRef) {
    AOM_MOD_HOOK(getBlendFirstMotion, blendRef);
    extern int32_t DldSysUndefSymbol;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blendRef));
    const ::kernel::ps2mem::BackRef<void> w0 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t n0 = w0.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - w0.back()) : 0u;
    const uint32_t entry1 = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                                ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                                      w0.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                                : 0u;
    const ::kernel::ps2mem::BackRef<void> w1 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(entry1);
    const uint32_t n1 = w1.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(entry1 - w1.back()) : 0u;
    const uint32_t entry2 = (n1 != 0 && n1 != static_cast<uint32_t>(DldSysUndefSymbol))
                                ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n1)->dataAdrs +
                                      w1.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n1)->type->recordSize
                                : 0u;
    return entry2 + 0x50u;
}

// Exact port of getBlendLastMotion (PREVIEW MANAGER 0x40233cf0):
// UPGRADED: mods -- getBlendLastMotion is hookable
inline uint32_t getBlendLastMotion(const uint32_t* blendRef) {
    AOM_MOD_HOOK(getBlendLastMotion, blendRef);
    extern int32_t DldSysUndefSymbol;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blendRef));
    const ::kernel::ps2mem::BackRef<void> w0 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t n0 = w0.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - w0.back()) : 0u;
    uint32_t cur = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                       ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                             w0.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                       : 0u;
    for (;;) {
        const uint32_t next = cur + 12u;
        const ::kernel::ps2mem::BackRef<void> w = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(next);
        const uint32_t n = w.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(next - w.back()) : 0u;
        const uint32_t e = (n != 0 && n != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n)->dataAdrs +
                                     w.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n)->type->recordSize
                               : 0u;
        if (e == 0)
            break;
        cur = next;
    }
    const ::kernel::ps2mem::BackRef<void> wl = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(cur);
    const uint32_t nl = wl.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(cur - wl.back()) : 0u;
    const uint32_t last = (nl != 0 && nl != static_cast<uint32_t>(DldSysUndefSymbol))
                              ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(nl)->dataAdrs +
                                    wl.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(nl)->type->recordSize
                              : 0u;
    return last + 0x50u;
}

// Exact port of DebugGetAnimObjName (PREVIEW MANAGER 0x40234348)
// UPGRADED: mods -- DebugGetAnimObjName is hookable
// UNRECOVERABLE: the RETURN TYPE's spelling.  `lw v0,0(v0)` yields a 32-bit word that the sole
// caller (DEBUG_disp_object_info @0x402009E0, the only reloc reference in either module) hands
// to kprintfContext as a %s, i.e. a PS2 `char*`.  A host `const char*` and an `int32_t` holding
// the PS2 address are byte-identical on the PS2 and cannot be told apart from the disassembly.
// CHOICE: int32_t, matching GetAnimObjResource and getBlendLastMotion in this same chain — a
// host `const char*` would imply the PS2 word is directly dereferenceable on the host, which it
// is not.
inline int32_t DebugGetAnimObjName(const uint32_t* isysNode) {
    AOM_MOD_HOOK(DebugGetAnimObjName, isysNode);
    extern int32_t DldSysUndefSymbol;  // KERNEL DldSysUndefSymbol; host storage link_globals.cpp
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t a0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(isysNode));
    const uint32_t hdr = *ps2ptr<uint32_t>(a0);  // 40084358

    uint32_t klass = (hdr & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                         ? *ps2ptr<uint32_t>(a0 - (hdr & ::kernel::ps2mem::kBackRefOffsetMask))
                         : 0u;
    if (klass == undef)
        klass = 0;
    const int32_t klassKind = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(klass)->type.addr);

    // An UNRESOLVED import must not match: on the PS2 the loader binds it to the
    // DldSysUndefSymbol stub, a non-zero address that no descriptor word equals.
    std::uint32_t animObjDefU = 0;
    const bool haveAnimObjDef =
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_AnimObjDef"), animObjDefU);

    uint32_t node = a0;
    uint32_t nodeHdr = hdr;
    if (!(haveAnimObjDef && klassKind == static_cast<int32_t>(animObjDefU))) {
        std::uint32_t blendMotionDefU = 0;
        const bool haveBlendMotionDef =
            ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("_BlendMotionDef"), blendMotionDefU);
        if (!(haveBlendMotionDef && klassKind == static_cast<int32_t>(blendMotionDefU)))
            return 0;                         // 40084420 -> 40084494
        node = getBlendLastMotion(isysNode);  // 40084428
        nodeHdr = *ps2ptr<uint32_t>(node);    // 40084438
    }

    // 400843A0-400843D4 / 4008443C-40084474: a null or sentinel object leaves v0 = 0, and the
    // shared tail at 40084490 still loads *(v0).
    const uint32_t obj = (nodeHdr & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                             ? *ps2ptr<uint32_t>(node - (nodeHdr & ::kernel::ps2mem::kBackRefOffsetMask))
                             : 0u;
    uint32_t entry = 0;
    if (obj != 0 && obj != undef)
        entry = ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs +
                ((nodeHdr >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ps2ptr<::kernel::SheetHeader>(obj)->type->recordSize;
    return *ps2ptr<int32_t>(entry);
}
