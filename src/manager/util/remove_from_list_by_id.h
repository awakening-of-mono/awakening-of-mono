#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_vector.h"
#include "../../kernel/math/ios_math.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"
#include "../particle/particle_effect_struct.h"

namespace manager {

// CheckCollisionFinderAlive (preview 0x402a4bf8):
//   returns 1 if BOTH the word at +8 AND the word at +0xc are non-zero, else 0.
int32_t CheckCollisionFinderAlive(
    int*
        param);  // re-emit collapsed -> canonical in src/manager/collision/collision_finder_edge_link.h (disasm-RE PICK_FAITHFUL)
int ReleaseCollisionFinder(
    int*
        finder);  // 0x402A4B28 (spelling matches manager_decls.h:273)

extern "C" void aomcc_particle_execEmitterCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

// Exact port of removeFromListById (PREVIEW MANAGER 0x402B4328), unnamed FUN_402b4328
// Name invented: not in the binary
// UPGRADED: mods -- removeFromListById is hookable
inline void removeFromListById(std::uint32_t listHead, std::int32_t id) {
    AOM_MOD_HOOK(removeFromListById, listHead, id);
    using ::kernel::ps2mem::ps2ptr;
    ParticleList* const freePool = ps2ptr<ParticleList>(cell::manager::particleFreePool);

    std::uint32_t prev = 0;
    std::uint32_t node = *ps2ptr<std::uint32_t>(listHead);
    while (node != 0) {
        ParticleEmitterList* const nodeObj = ps2ptr<ParticleEmitterList>(node);
        std::uint32_t cursor = node;
        if (static_cast<std::int32_t>(nodeObj->effectSheet.addr) == id) {
            if (prev != 0)
                ps2ptr<ParticleEmitterList>(prev)->next = nodeObj->next;
            else
                *ps2ptr<std::uint32_t>(listHead) = nodeObj->next.addr;

            const std::uint32_t e = node + static_cast<std::uint32_t>(offsetof(ParticleEmitterList, emitter));
            if (e != 0) {
                ParticleEmitter* const eObj = &nodeObj->emitter;
                eObj->spawnFinished = 1;  // 0x401043A8, delay slot: stored whatever +0x158 holds
                if (static_cast<std::uint32_t>(eObj->deleteFuncEnable) == 1 &&
                    static_cast<std::uint32_t>(eObj->deleteFunc) != 0)
                    aomcc_particle_execEmitterCallback(
                        static_cast<std::uint32_t>(eObj->deleteFunc), eObj->subLink,
                        static_cast<std::int32_t>(e +
                                                  static_cast<std::uint32_t>(offsetof(ParticleEmitter, particles))));

                ParticleList* const list = &eObj->particles;
                std::uint32_t item = list->head.addr;
                while (item != 0) {
                    ParticleRecord* const itemRec = ps2ptr<ParticleRecord>(item);
                    std::uint32_t scan = item;
                    std::uint32_t before = 0;
                    for (;;) {
                        if (scan == item) {
                            std::uint32_t head = item;
                            if (before != 0) {
                                ps2ptr<ParticleRecord>(before)->next = itemRec->next;
                                head = list->head.addr;
                            }
                            if (head == item)
                                list->head = itemRec->next;
                            if (list->tail.addr == item)
                                list->tail.addr = before;
                            list->count = list->count - 1;
                            break;
                        }
                        before = scan;
                        scan = ps2ptr<ParticleRecord>(scan)->next.addr;
                        if (scan == 0)
                            break;
                    }

                    if (freePool->tail.addr != 0)
                        freePool->tail->next.addr = item;
                    else
                        freePool->head.addr = item;
                    itemRec->next.addr = 0;
                    freePool->tail.addr = item;
                    freePool->count = freePool->count + 1;

                    item = list->head.addr;
                }

                int* const finder = reinterpret_cast<int*>(&eObj->collisionFinder[0]);
                if (CheckCollisionFinderAlive(finder) != 0)
                    ReleaseCollisionFinder(finder);
            }

            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(node)));
            cursor = prev;
        }

        if (cursor != 0) {
            prev = cursor;
            node = ps2ptr<ParticleEmitterList>(cursor)->next.addr;
        } else {
            prev = 0;
            node = *ps2ptr<std::uint32_t>(listHead);
        }
    }
}

}  // namespace manager
