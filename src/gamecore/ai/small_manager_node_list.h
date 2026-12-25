#pragma once

#include "small_manager_work_struct.h"

// Exact port of clearNodeSlotState (RETAIL GAMECORE 0x401B5E78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1EC8 -- stage-object node +0x50/+0x52 halfwords, +0x54 lock word
// UPGRADED: mods -- clearNodeSlotState is hookable
inline void clearNodeSlotState(::gamecore::SmallManagerNode* node) {
    AOM_MOD_HOOK(clearNodeSlotState, node);
    node->obj = 0;
    node->pointIndex = -1;
    node->secondPartObj = 0;
    node->stageLoadRequested = 0;
    node->flagId = -1;
    node->tailsFlagSet = 0;
    node->locked = 0;
    node->area = -1;
}

// Exact port of moveActiveNodeToFreeList (RETAIL GAMECORE 0x401B5528)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1738 -- the first pass skips locked nodes (+0x54); a3 adds a pass over every loaded node
// UPGRADED: mods -- moveActiveNodeToFreeList is hookable
inline uint32_t moveActiveNodeToFreeList(::gamecore::SmallManager* mgr, ::gamecore::SmallManagerNodeList* list,
                                         intptr_t loadedOnly, intptr_t includeLocked) {
    AOM_MOD_HOOK(moveActiveNodeToFreeList, mgr, list, loadedOnly, includeLocked);
    using ::gamecore::SmallManagerNode;
    auto nodeAt = [](std::uint32_t a) { return ::kernel::ps2mem::ps2ptr<SmallManagerNode>(a); };
    auto unlink = [list, nodeAt](std::uint32_t node) {
        std::uint32_t prev = 0;
        for (std::uint32_t cur = list->head; cur != 0; cur = nodeAt(cur)->next) {
            if (cur == node) {
                if (prev != 0) {
                    nodeAt(prev)->next = nodeAt(node)->next;
                }
                if (list->head == node) {
                    list->head = nodeAt(node)->next;
                }
                if (list->tail == node) {
                    list->tail = prev;
                }
                list->count = list->count - 1;
                return true;
            }
            prev = cur;
        }
        return false;
    };
    auto toPool = [mgr, nodeAt](std::uint32_t node) {
        ::gamecore::SmallManagerNodeList* const pool = &mgr->list244;
        if (pool->tail == 0) {
            pool->head = node;
        } else {
            nodeAt(pool->tail)->next = node;
        }
        nodeAt(node)->next = 0;
        pool->tail = node;
        pool->count = pool->count + 1;
    };

    const std::uint32_t head = list->head;
    std::uint32_t moved = 0;
    for (std::uint32_t node = head; node != 0; node = nodeAt(node)->next) {
        if (nodeAt(node)->obj != 0 && nodeAt(node)->locked == 0) {
            moved = node;
            break;
        }
    }
    if (moved == 0 && includeLocked != 0) {
        for (std::uint32_t node = head; node != 0; node = nodeAt(node)->next) {
            if (nodeAt(node)->obj != 0) {
                moved = node;
                break;
            }
        }
    }
    if (moved != 0) {
        if (!unlink(moved)) {
            return 1;
        }
        ::gamecore::unloadSingleStageSlot(static_cast<uintptr_t>(moved));
        toPool(moved);
    } else {
        if (loadedOnly != 0 || head == 0) {
            return 0;
        }
        moved = head;
        if (!unlink(moved)) {
            return 1;
        }
        ::gamecore::unloadSingleStageSlot(static_cast<uintptr_t>(moved));
        toPool(moved);
    }
    ::clearNodeSlotState(nodeAt(moved));
    return 1;
}

// Exact port of removeNodeToFreeList (PREVIEW GAMECORE 0x401A1D50)
// Name invented: not in the binary
// UPGRADED: mods -- removeNodeToFreeList is hookable
inline uint32_t removeNodeToFreeList(::gamecore::SmallManager* mgr, ::gamecore::SmallManagerNodeList* list,
                                     ::gamecore::SmallManagerNode* node) {
    AOM_MOD_HOOK(removeNodeToFreeList, mgr, list, node);
    using ::gamecore::SmallManagerNode;
    auto nodeAt = [](std::uint32_t a) { return ::kernel::ps2mem::ps2ptr<SmallManagerNode>(a); };
    if (node == nullptr) {
        return 0;
    }
    const std::uint32_t self = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(node));
    std::uint32_t head = list->head;
    bool removed = false;
    if (head != 0) {
        std::uint32_t cursor = head;
        std::uint32_t prev = 0;
        do {
            if (cursor == self) {
                if (prev != 0) {
                    nodeAt(prev)->next = node->next;
                    head = list->head;
                }
                if (head == self) {
                    list->head = node->next;
                    head = list->tail;
                } else {
                    head = list->tail;
                }
                if (head == self) {
                    list->tail = prev;
                }
                removed = true;
                list->count = list->count - 1;
                break;
            }
            prev = cursor;
            cursor = nodeAt(cursor)->next;
        } while (nodeAt(prev)->next != 0);
    }
    if (!removed) {
        return 0;
    }
    ::gamecore::unloadSingleStageSlot(reinterpret_cast<uintptr_t>(node));
    ::gamecore::SmallManagerNodeList* const pool = &mgr->list244;
    if (pool->tail == 0) {
        pool->head = self;
    } else {
        nodeAt(pool->tail)->next = self;
    }
    node->next = 0;
    pool->tail = self;
    pool->count = pool->count + 1;
    ::clearNodeSlotState(node);
    return 1;
}
