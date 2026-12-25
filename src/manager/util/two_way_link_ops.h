#pragma once

// Exact port of DeleteTwoWayLink (PREVIEW MANAGER 0x402C1328)

// Exact port of RelocateTwoWayLinkHeader (PREVIEW MANAGER 0x402c1428)
// UPGRADED: mods -- RelocateTwoWayLinkHeader is hookable
inline void RelocateTwoWayLinkHeader(int32_t header) {
    AOM_MOD_HOOK(RelocateTwoWayLinkHeader, header);
    const int32_t next = ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(header))->next;
    if (next != 0)
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(next))->prev = header;
}

// Exact port of DeleteAllTwoWayLink (PREVIEW MANAGER 0x402c1360)

// Exact port of ScanAllTwoWayLink (PREVIEW MANAGER 0x402C13C8)
// UPGRADED: mods -- ScanAllTwoWayLink is hookable
inline int32_t ScanAllTwoWayLink(int32_t listHeader, void (*callback)(int32_t, int32_t), int32_t param3) {
    AOM_MOD_HOOK(ScanAllTwoWayLink, listHeader, callback, param3);
    int32_t node = ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<std::uint32_t>(listHeader))->next;
    while (node != 0) {
        int32_t data = ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<std::uint32_t>(node))->data;
        callback(data, param3);
        node = ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<std::uint32_t>(node))->next;
    }
    return 1;
}
