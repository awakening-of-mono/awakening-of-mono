#pragma once
#include <cstdint>

// Exact port of computeListDiffCallbacks (PREVIEW GAMECORE 0x401273F0)
// Name invented: not in the binary
// UPGRADED: mods -- computeListDiffCallbacks is hookable
inline void computeListDiffCallbacks(int32_t* prevList, int32_t* curList, void (*onAdded)(int32_t),
                                     void (*onRemoved)(int32_t), bool removeFirst) {
    AOM_MOD_HOOK(computeListDiffCallbacks, prevList, curList, onAdded, onRemoved, removeFirst);
    int32_t diff_list[8];  // Local buffer for differences
    int32_t diff_count = 0;
    int32_t* diff_ptr = diff_list;

    // If removeFirst true, call removal callback BEFORE finding additions
    if (removeFirst && *prevList >= 0) {
        int idx = 0;
        int32_t* p1 = prevList;
        do {
            // Check if *p1 is in curList
            bool found = false;
            if (*curList >= 0) {
                int32_t val = *curList;
                int32_t* p2 = curList;
                do {
                    p2++;
                    if (val == *p1) {
                        found = true;
                        break;
                    }
                    val = *p2;
                } while (val >= 0);
            }

            // If not found, call removal callback
            if (!found && onRemoved != nullptr) {
                onRemoved(prevList[idx]);
            }

            idx++;
            p1++;
        } while (*p1 >= 0);
    }

    // Find items in curList but not in prevList (additions)
    if (*curList >= 0) {
        int32_t* p2 = curList;
        do {
            // Check if *p2 is in prevList
            bool found = false;
            if (*prevList >= 0) {
                int32_t val = *prevList;
                int32_t* p1 = prevList;
                do {
                    p1++;
                    if (val == *p2) {
                        found = true;
                        break;
                    }
                    val = *p1;
                } while (val >= 0);
            }

            // If not found, add to diff list
            if (!found) {
                *diff_ptr = *p2;
                diff_ptr++;
                diff_count++;
            }

            p2++;
        } while (*p2 >= 0);
    }

    // Sort diff list (bubble sort)
    if (diff_count > 1) {
        for (int i = 0; i < diff_count - 1; i++) {
            for (int j = i + 1; j < diff_count; j++) {
                if (diff_list[j] < diff_list[i]) {
                    int32_t tmp = diff_list[i];
                    diff_list[i] = diff_list[j];
                    diff_list[j] = tmp;
                }
            }
        }
    }

    // Call addition callback for each item in diff list
    if (diff_count > 0) {
        int32_t* ptr = diff_list;
        int count = diff_count;
        do {
            if (onAdded != nullptr) {
                onAdded(*ptr);
            }
            count--;
            ptr++;
        } while (count > 0);
    }

    // If removeFirst false, call removal callback AFTER additions
    if (!removeFirst && *prevList >= 0) {
        int idx = 0;
        do {
            // Check if prevList[idx] is in curList
            bool found = false;
            if (*curList >= 0) {
                int32_t val = *curList;
                int32_t* p2 = curList;
                do {
                    p2++;
                    if (val == prevList[idx]) {
                        found = true;
                        break;
                    }
                    val = *p2;
                } while (val >= 0);
            }

            // If not found, call removal callback
            if (!found && onRemoved != nullptr) {
                onRemoved(prevList[idx]);
            }

            idx++;
        } while (prevList[idx] >= 0);
    }

    // Clear prevList (set first 5 elements to -1)
    for (int i = 0; i < 5; i++) {
        prevList[i] = -1;
    }

    // Copy curList to prevList (first 5 elements)
    for (int i = 0; i < 5; i++) {
        prevList[i] = curList[i];
    }
}
