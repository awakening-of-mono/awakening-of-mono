#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
static const int32_t kEdgeNextVertex[3] = {1, 2, 0};
static const int32_t kEdgeOppositeVertex[3] = {2, 0, 1};

// Included inside namespace manager (collision_and_character_includes.h).
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130

// Exact port of collGetVertexPointComp (RETAIL MANAGER 0x4029AB38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402907E8 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collGetVertexPointComp is hookable
inline uint8_t* collGetVertexPointComp(const ::manager::LayoutClass* layoutClass, int32_t groupIdx, int32_t surfIdx) {
    AOM_MOD_HOOK(collGetVertexPointComp, layoutClass, groupIdx, surfIdx);
    const ::manager::CollisionDbGroup* const collInfo =
        &::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbHeader>(
             static_cast<std::uint32_t>(
                 static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                          static_cast<std::uint32_t>(layoutClass->collisionData.addr))
                                          ->header20.addr)))
             ->groups.get()[groupIdx];
    int32_t workGroup =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)->groups + groupIdx * 0x60;
    const ::kernel::Mat4* const matBase = &layoutClass->nodeMatrices4.get()[groupIdx];

    int8_t isShort = static_cast<int8_t>(collInfo->shortVertices);
    int8_t isCompact = static_cast<int8_t>(collInfo->compact);

    uint32_t vertIdx;
    if (isCompact == 0) {
        vertIdx = *::kernel::ps2mem::ps2ptr<uint32_t>(
            static_cast<std::uint32_t>(static_cast<int32_t>(collInfo->surfaces.addr) + surfIdx * 0x34));
    } else {
        vertIdx = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<uint16_t>(
            static_cast<std::uint32_t>(static_cast<int32_t>(collInfo->surfaces.addr) + surfIdx * 0x14 + 2)));
    }

    int32_t cachedVert =
        ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(workGroup))->elements +
        vertIdx * 0x10;
    if (*::kernel::ps2mem::ps2ptr<int8_t>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(workGroup))->modifiedFlags +
            vertIdx)) != 0) {
        return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cachedVert));
    }

    float localVert[4];
    if (isShort == 0) {
        if (isCompact == 0) {
            const float* src = ::kernel::ps2mem::ps2ptr<const float>(
                static_cast<std::uint32_t>(static_cast<int32_t>(collInfo->vertices.addr) + vertIdx * 0x10));
            localVert[0] = src[0];
            localVert[1] = src[1];
            localVert[2] = src[2];
            localVert[3] = src[3];
        } else {
            const float* src = ::kernel::ps2mem::ps2ptr<const float>(
                static_cast<std::uint32_t>(static_cast<int32_t>(collInfo->vertices.addr) + vertIdx * 0xC));
            localVert[0] = src[0];
            localVert[1] = src[1];
            localVert[2] = src[2];
            localVert[3] = 1.0f;
        }
    } else {
        const int16_t* src;
        if (isCompact == 0) {
            src = ::kernel::ps2mem::ps2ptr<const int16_t>(
                static_cast<std::uint32_t>(static_cast<int32_t>(collInfo->vertices.addr) + vertIdx * 6));
        } else {
            src = ::kernel::ps2mem::ps2ptr<const int16_t>(
                static_cast<std::uint32_t>(static_cast<int32_t>(collInfo->vertices.addr) + vertIdx * 6));
        }
        const float scale = 1.0f / 32768.0f;
        float raw[4] = {static_cast<float>(src[0]) * scale, static_cast<float>(src[1]) * scale,
                        static_cast<float>(src[2]) * scale, 0.0f};
        int32_t compParams = static_cast<int32_t>(collInfo->compressInfo.addr);
        const float* compScale =
            ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbCompressInfo>(static_cast<std::uint32_t>(compParams))
                ->vertexScale;
        const float* compOffset = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(compParams));
        localVert[0] = ::vu0::ps2_fadd(::vu0::ps2_fmul(raw[0], compScale[0]), compOffset[0]);
        localVert[1] = ::vu0::ps2_fadd(::vu0::ps2_fmul(raw[1], compScale[1]), compOffset[1]);
        localVert[2] = ::vu0::ps2_fadd(::vu0::ps2_fmul(raw[2], compScale[2]), compOffset[2]);
        localVert[3] = 1.0f;
    }
    ::vu0::store(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cachedVert)),
                 ::vu0::mat4_mul_vec4(::vu0::load(matBase->m[0]), ::vu0::load(matBase->m[1]),
                                      ::vu0::load(matBase->m[2]), ::vu0::load(matBase->m[3]), ::vu0::load(localVert)));
    ::manager::EntryModifiedManager(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(workGroup)), vertIdx);
    return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cachedVert));
}

// Exact port of collGetVertexPosWorld (RETAIL MANAGER 0x4029C078)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40291D28 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collGetVertexPosWorld is hookable
//   Get collision vertex world position with multi-vertex averaging and VU0 transforms.
//   Handles both single-group and multi-group (averaged) vertices with caching.
inline uint8_t* collGetVertexPosWorld(const ::manager::LayoutClass* layoutClassPtr, int32_t segIndex) {
    AOM_MOD_HOOK(collGetVertexPosWorld, layoutClassPtr, segIndex);
    using namespace vu0;

    int32_t segOfs = segIndex << 6;

    // Load structure pointers from layoutClass
    ::manager::CollisionDbHeader* collHeader =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                     static_cast<std::uint32_t>(layoutClassPtr->collisionData.addr))
                                     ->header20.addr)));
    int32_t workGroup = static_cast<int32_t>(layoutClassPtr->collisionWork);
    const ::kernel::Mat4* const matScale = layoutClassPtr->nodeMatrices4.get();
    int32_t workGroupAlt =
        workGroup + static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints));
    int32_t surfaceList = static_cast<int32_t>(collHeader->cornerSurfaces.addr) + segOfs;
    int32_t groupDataBase =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(workGroup))->groups;
    const ::manager::CollisionDbGroup* const vertexBase = collHeader->groups.get();
    int32_t vertGroupIdx =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbVertexRef>(static_cast<std::uint32_t>(surfaceList))->group;
    int32_t redirectTable = static_cast<int32_t>(collHeader->vertexGroupLists.addr);

    int32_t vertIdx, result;

    if (vertGroupIdx == static_cast<int32_t>(0xFFFFFFFF)) {
        // Multi-group vertex (averaged across bones)
        vertIdx = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbVertexRef>(static_cast<std::uint32_t>(surfaceList))->vertex);
        int32_t cacheFlags =
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(workGroupAlt))
                ->modifiedFlags +
            vertIdx;
        int32_t cacheBase =
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(workGroupAlt))->elements;
        result = cacheBase + (vertIdx << 4);

        if (*::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cacheFlags)) != 0) {
            return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(result));  // Already cached
        }

        // Load redirect list for this multi-vertex
        int32_t* redirect = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(redirectTable + (vertIdx << 2)))));
        int32_t* pairPtr = redirect + 1;

        // Process first sub-vertex
        int32_t firstGroup = pairPtr[0];
        int32_t firstVert = pairPtr[1];
        int32_t groupOffset = ((firstGroup << 1) + firstGroup) << 5;  // *96
        int32_t groupStruct = groupOffset + groupDataBase;
        const ::manager::CollisionDbGroup* const vertData = &vertexBase[firstGroup];
        int32_t groupCache =
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(groupStruct))
                ->modifiedFlags +
            firstVert;
        int32_t groupCacheBase =
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(groupStruct))->elements;
        int32_t firstVertOut = groupCacheBase + (firstVert << 4);
        const ::kernel::Mat4* const matPtr = &matScale[firstGroup];

        if (*::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(groupCache)) == 0) {
            int32_t localVert = static_cast<int32_t>(vertData->vertices.addr) + (firstVert << 4);
            vec4f vf8 = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(localVert)));
            vec4f vf14 = load(matPtr->m[0]);
            vec4f vf15 = load(matPtr->m[1]);
            vec4f vf16 = load(matPtr->m[2]);
            vec4f vf17 = load(matPtr->m[3]);
            vec4f vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
            store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(firstVertOut)), vf10);
            ::manager::EntryModifiedManager(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(groupStruct)),
                                            firstVert);
        }

        vec4f accum = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(firstVertOut)));

        // Loop over remaining sub-vertices
        int32_t count = redirect[0] - 2;
        pairPtr += 2;

        if (count != static_cast<int32_t>(0xFFFFFFFF)) {
            while (true) {
                vec4f prevAccum = accum;
                int32_t subGroup = pairPtr[0];
                int32_t subVert = pairPtr[1];
                int32_t subGroupOffset = ((subGroup << 1) + subGroup) << 5;
                int32_t subGroupStruct = subGroupOffset + groupDataBase;
                const ::manager::CollisionDbGroup* const subVertData = &vertexBase[subGroup];
                int32_t subGroupCache =
                    ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(subGroupStruct))
                        ->modifiedFlags +
                    subVert;
                int32_t subGroupCacheBase =
                    ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(subGroupStruct))
                        ->elements;
                int32_t subVertOut = subGroupCacheBase + (subVert << 4);
                const ::kernel::Mat4* const subMatPtr = &matScale[subGroup];

                if (*::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subGroupCache)) == 0) {
                    int32_t subLocalVert = static_cast<int32_t>(subVertData->vertices.addr) + (subVert << 4);
                    vec4f vf8 = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(subLocalVert)));
                    vec4f vf14 = load(subMatPtr->m[0]);
                    vec4f vf15 = load(subMatPtr->m[1]);
                    vec4f vf16 = load(subMatPtr->m[2]);
                    vec4f vf17 = load(subMatPtr->m[3]);
                    vec4f vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
                    store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subVertOut)), vf10);
                    ::manager::EntryModifiedManager(
                        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(subGroupStruct)), subVert);
                }

                vec4f subValue = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(subVertOut)));
                accum = vadd(prevAccum, subValue);

                count--;
                if (count == static_cast<int32_t>(0xFFFFFFFF))
                    break;
                pairPtr += 2;
            }
        }

        // Store averaged result
        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(result)), accum);
        ::manager::EntryModifiedManager(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(workGroupAlt)),
                                        vertIdx);

    } else {
        // Single-group vertex (direct transform)
        vertIdx = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbVertexRef>(static_cast<std::uint32_t>(surfaceList))->vertex);
        int32_t groupOffset = ((vertGroupIdx << 1) + vertGroupIdx) << 5;  // *96
        int32_t groupStruct = groupOffset + groupDataBase;
        const ::manager::CollisionDbGroup* const vertData = &vertexBase[vertGroupIdx];
        int32_t groupCache =
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(groupStruct))
                ->modifiedFlags +
            vertIdx;
        int32_t groupCacheBase =
            ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(groupStruct))->elements;
        result = groupCacheBase + (vertIdx << 4);
        const ::kernel::Mat4* const matPtr = &matScale[vertGroupIdx];

        if (*::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(groupCache)) == 0) {
            int32_t localVert = static_cast<int32_t>(vertData->vertices.addr) + (vertIdx << 4);
            vec4f vf8 = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(localVert)));
            vec4f vf14 = load(matPtr->m[0]);
            vec4f vf15 = load(matPtr->m[1]);
            vec4f vf16 = load(matPtr->m[2]);
            vec4f vf17 = load(matPtr->m[3]);
            vec4f vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
            store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(result)), vf10);
            ::manager::EntryModifiedManager(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(groupStruct)),
                                            vertIdx);
        }
    }

    return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(result));
}

// =====================================================================
// End of internal collision helpers
// =====================================================================

// Note: GetCollisionDBAttributeAdr also appears at 0x402A0860 (identical logic)
