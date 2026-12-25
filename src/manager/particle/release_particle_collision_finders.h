#pragma once

#include <cstdint>
#include "particle_effect_struct.h"

namespace manager {

// Forward declarations - unported MANAGER functions
int32_t CheckCollisionFinderAlive(int32_t* finder);  // 0x402a4bf8 / 0x400f4bf8
extern "C" void aomcc_particle_execEmitterCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

}  // namespace manager

namespace kernel {
void iosFree(void* ptr);
}

namespace manager {

// Exact port of releaseParticleCollisionFinders (PREVIEW MANAGER 0x402B41C8)
// Name invented: not in the binary
// UPGRADED: mods -- releaseParticleCollisionFinders is hookable

inline void releaseParticleCollisionFinders(uint8_t* emitterListRef) {
    AOM_MOD_HOOK(releaseParticleCollisionFinders, emitterListRef);
    uint32_t ONE{};  // assigned below; not const
    uint32_t deleteFuncFlag{};
    int32_t is_alive{};
    uint8_t* emitterBytes{};
    ::manager::ParticleEmitter* emitterRec = reinterpret_cast<::manager::ParticleEmitter*>(emitterBytes);
    uint8_t* nextNode{};
    // 401041c8-401041e4: prologue, save s0-s4, ra
    uint8_t* s4 = emitterListRef;

    uint8_t* listNode = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(s4 + 0)));
    ::manager::ParticleEmitterList* listNodeRec = reinterpret_cast<::manager::ParticleEmitterList*>(listNode);

    if (listNode != nullptr) {
        ONE = 1;  // s3 = 1

        do {
            // 401041f4-401041fc: s0 = s1 + 16, s2 = *(s1+432)
            emitterBytes = reinterpret_cast<uint8_t*>(&listNodeRec->emitter);
            emitterRec = reinterpret_cast<::manager::ParticleEmitter*>(emitterBytes);
            nextNode = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(listNodeRec->next.addr));  // next node

            if (emitterBytes != nullptr) {
                // 40104200-40104218: check *(s0+344)==1, possibly call indirect function
                deleteFuncFlag = static_cast<uint32_t>(emitterRec->deleteFuncEnable);
                emitterRec->spawnFinished = ONE;  // 0x40104208, delay slot of the +344 test
                if (deleteFuncFlag == ONE) {
                    uint32_t func_ptr = static_cast<uint32_t>(emitterRec->deleteFunc);
                    if (func_ptr != 0) {
                        aomcc_particle_execEmitterCallback(
                            func_ptr, static_cast<int32_t>(static_cast<uint32_t>(emitterRec->subLink)),
                            static_cast<int32_t>(
                                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&emitterRec->particles))));
                    }
                }

                // 40104220-401042d4: process linked list at s0+292
                {
                    ParticleList* const list_base = &emitterRec->particles;
                    uint8_t* node = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(list_base->head.addr));

                    // Global structure at NOBITS base + 0x2620 (reloc HI16/LO16 at 40104230/401042a0)
                    // NOBITS section 13 starts at 0x4031B200, so global is at 0x4031D820
                    ::manager::ParticleList* const global_pool = particleFreePool();

                    while (node != nullptr) {
                        uint8_t* to_remove = node;
                        uint8_t* prev = nullptr;
                        uint8_t* scan = node;

                        // Find 'to_remove' in the chain and track its predecessor
                        while (scan != nullptr && scan != to_remove) {
                            prev = scan;
                            scan = reinterpret_cast<uint8_t*>(
                                static_cast<uintptr_t>(reinterpret_cast<::manager::ParticleRecord*>(scan)->next.addr));
                        }

                        // Unlink 'to_remove' from the list
                        if (prev != nullptr) {
                            uint8_t* next_node = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
                                reinterpret_cast<::manager::ParticleRecord*>(to_remove)->next.addr));
                            reinterpret_cast<::manager::ParticleRecord*>(prev)->next.addr =
                                static_cast<uint32_t>(static_cast<std::uintptr_t>(
                                    reinterpret_cast<::manager::ParticleRecord*>(to_remove)->next.addr));
                            node = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(list_base->head.addr));
                        }

                        if (reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(list_base->head.addr)) == to_remove) {
                            uint8_t* next = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
                                reinterpret_cast<::manager::ParticleRecord*>(to_remove)->next.addr));
                            list_base->head.addr = static_cast<uint32_t>(static_cast<std::uintptr_t>(
                                reinterpret_cast<::manager::ParticleRecord*>(to_remove)->next.addr));
                        }

                        if (reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(list_base->tail.addr)) == to_remove) {
                            list_base->tail.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(prev));
                        }

                        uint32_t count = static_cast<uint32_t>(list_base->count);
                        list_base->count = static_cast<int32_t>(count - 1);

                        // Re-add to_remove to the global pool
                        if (to_remove != nullptr) {
                            uint8_t* pool_tail =
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(global_pool->tail.addr));
                            if ((global_pool->tail.addr) == 0) {
                                global_pool->head.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(to_remove));
                            } else {
                                reinterpret_cast<::manager::ParticleRecord*>(pool_tail)->next.addr =
                                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(to_remove));
                            }
                            reinterpret_cast<::manager::ParticleRecord*>(to_remove)->next.addr = 0u;
                            global_pool->tail.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(to_remove));

                            uint32_t pool_count = static_cast<uint32_t>(global_pool->count);
                            global_pool->count = static_cast<int32_t>(pool_count + 1);
                        }

                        // Move to next node in original list
                        node = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(list_base->head.addr));
                    }
                }

                // 401042d4-401042ec: s0 += 368, check and possibly release
                emitterBytes = emitterRec->collisionFinder;
                emitterRec = reinterpret_cast<::manager::ParticleEmitter*>(emitterBytes);

                is_alive = CheckCollisionFinderAlive(reinterpret_cast<int32_t*>(emitterBytes));

                if (is_alive != 0) {
                    ReleaseCollisionFinder(reinterpret_cast<int32_t*>(emitterBytes));
                }
            }
            // 401042f0-401042fc: free current node, advance to next
            ::kernel::iosFree(listNode);
            listNode = nextNode;
            listNodeRec = reinterpret_cast<::manager::ParticleEmitterList*>(listNode);

        } while (listNode != nullptr);
    }
    *reinterpret_cast<uint32_t*>(s4 + 0) = 0u;

    // 40104308-40104320: restore s0-s4, ra and return
}

}  // namespace manager
