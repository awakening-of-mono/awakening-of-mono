// Exact port of AddTwoWayLinkNext (PREVIEW MANAGER 0x402C1300)
// UPGRADED: mods -- AddTwoWayLinkNext is hookable
inline int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr) {
    AOM_MOD_HOOK(AddTwoWayLinkNext, headAddr, nodeAddr);
    ::manager::TwoWayLinkNode* head =
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(headAddr));
    ::manager::TwoWayLinkNode* node =
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(nodeAddr));
    int32_t oldNext = head->next;
    node->prev = headAddr;
    node->next = oldNext;
    oldNext = head->next;
    if (oldNext != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(oldNext))->prev = nodeAddr;
    }
    head->next = nodeAddr;
    return 1;
}

// Exact port of DeleteTwoWayLink (PREVIEW MANAGER 0x402C1328)
// UPGRADED: mods -- DeleteTwoWayLink is hookable
inline int32_t DeleteTwoWayLink(int32_t nodeAddr) {
    AOM_MOD_HOOK(DeleteTwoWayLink, nodeAddr);
    ::manager::TwoWayLinkNode* node =
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(nodeAddr));
    int32_t next = node->next;
    if (next != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(next))->prev = node->prev;
    }
    int32_t prev = node->prev;
    if (prev != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<uint32_t>(prev))->next = node->next;
    }
    node->next = 0;
    node->prev = 0;
    return 1;
}

// Exact port of GetTwoWayLinkNext (PREVIEW MANAGER 0x402c1420):
// UPGRADED: mods -- GetTwoWayLinkNext is hookable
inline int GetTwoWayLinkNext(int linkNode) {
    AOM_MOD_HOOK(GetTwoWayLinkNext, linkNode);
    return ::kernel::ps2mem::ps2ptr<const ::manager::TwoWayLinkNode>(static_cast<std::uint32_t>(linkNode))->next;
}

// Exact port of GetTwoWayLinkData (PREVIEW MANAGER 0x402C1440): jr ra; lw v0,8(a0)
// UPGRADED: mods -- GetTwoWayLinkData is hookable
inline int GetTwoWayLinkData(int linkNode) {
    AOM_MOD_HOOK(GetTwoWayLinkData, linkNode);
    return ::kernel::ps2mem::ps2ptr<const ::manager::TwoWayLinkNode>(static_cast<std::uint32_t>(linkNode))->data;
}

// Exact port of DeleteAllTwoWayLink (PREVIEW MANAGER 0x402c1360):
// UPGRADED: mods -- DeleteAllTwoWayLink is hookable

inline int32_t DeleteAllTwoWayLink(uint8_t* head, void (*callback)(int32_t)) {
    AOM_MOD_HOOK(DeleteAllTwoWayLink, head, callback);
    ::manager::TwoWayLinkNode* const headNode = reinterpret_cast<::manager::TwoWayLinkNode*>(head);
    uint32_t nodeAddr = static_cast<uint32_t>(headNode->next);
    while (nodeAddr != 0) {
        ::manager::TwoWayLinkNode* node =
            ::kernel::ps2mem::ps2ptr<::manager::TwoWayLinkNode>(static_cast<std::uint32_t>(nodeAddr));
        uint32_t nextAddr = static_cast<uint32_t>(node->next);
        node->prev = 0;
        node->next = 0;
        if (callback != nullptr) {
            callback(node->data);
        }
        nodeAddr = nextAddr;
    }
    headNode->next = 0;
    return 1;
}
