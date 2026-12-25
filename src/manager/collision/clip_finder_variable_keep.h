#include "../geometry/layout_class_struct.h"
#include "damage_class_struct.h"
#include "collision_db_header_struct.h"
#include "damage_letter_rec_struct.h"
#include "collision_finder_hit_struct.h"
#include "collision_point_struct.h"
// ==========================================
// Batch: Check*, ClipCollision* with real Ghidra logic
// ==========================================

// Exact port of setDamageSheetFromObj (RETAIL MANAGER 0x402ED2E8), unnamed FUN_402ed2e8
// Name invented: not in the binary
// UPGRADED: mods -- setDamageSheetFromObj is hookable
inline void setDamageSheetFromObj(int32_t obj, int32_t* hit) {
    AOM_MOD_HOOK(setDamageSheetFromObj, obj, hit);
    ::manager::DamageLetterBody* const body = reinterpret_cast<::manager::DamageLetterBody*>(
        reinterpret_cast<uint8_t*>(hit) - offsetof(::manager::DamageLetterBody, ownerObj));
    const uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    int32_t dmg;

    if (objType == ::kernel::kScriptLayoutObj) {
        dmg = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                ->damageClass));
    } else if (objType < 0x0c) {
        if (objType == ::kernel::kScriptCharObj) {
            dmg = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                &::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->damage));
        } else {
            dmg = 0;
        }
    } else if (objType == ::kernel::kScriptAnimationObj) {
        dmg = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                ->scriptLayout.damageClass));
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        dmg = obj + 0x290;
    } else {
        dmg = 0;
    }

    ::manager::DamageClass* const dc =
        ::kernel::ps2mem::ps2ptr<::manager::DamageClass>(static_cast<std::uint32_t>(dmg));
    // No null test: with no damage class (dmg == 0) retail reads and writes page 0 (402ed374 lw v1,0(s0)).
    const int32_t state = static_cast<int32_t>(dc->damageType);
    if (state >= 2 || state < 0)
        return;

    const int32_t curPower = dc->damageLock;
    if (curPower >= 0) {
        // The sheet pointer is a cell value, not a derived address, and nothing null-tests it.
        const uint32_t sheet = static_cast<uint32_t>(body->damageDef);
        const int16_t newPower = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(sheet)->lockPower;
        if (curPower >= newPower)
            return;
    }

    // 402ed3b4 `addiu a1,s1,16` is the jal's delay slot, i.e. argument setup, not a store.
    CopyGeometryPointer(&dc->hitGeometryPointer, &body->geo20);
    dc->damageType = 1;

    const float prevSheetValue = dc->lastSheetDamage;
    const float accum = dc->damageAmount;
    dc->damageDef = static_cast<uint32_t>(body->damageDef);

    const int32_t sheetIdx = damageTableTypeCell();
    const uint32_t sheetA = static_cast<uint32_t>(body->damageDef);
    const float sheetValue = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(sheetA)->damageTable[sheetIdx].damage;
    dc->lastSheetDamage = sheetValue;
    dc->damageAmount = accum + (sheetValue - prevSheetValue);

    const uint32_t sheetB = static_cast<uint32_t>(body->damageDef);
    dc->damageLock = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(sheetB)->lockPower;

    // 402ed3d4/d8/dc build f3 = 0x3D088888, which is ONE ULP BELOW 1.0f/30.0f (0x3D088889):
    // frames -> seconds, but writing the division would not be bit-exact.
    const uint32_t kFrameToSecBits = 0x3D088888u;
    float kFrameToSec;
    std::memcpy(&kFrameToSec, &kFrameToSecBits, 4);
    const uint32_t sheetC = static_cast<uint32_t>(body->damageDef);
    dc->damageLockTime = ::kernel::ps2mem::ps2ptr<::manager::DamageDef>(sheetC)->lockFrames * kFrameToSec;
}

// Exact port of CheckDamageLetter (RETAIL MANAGER 0x402EDCB8)
// UPGRADED: mods -- CheckDamageLetter is hookable
inline int32_t CheckDamageLetter(int32_t obj, int32_t* letterData) {
    AOM_MOD_HOOK(CheckDamageLetter, obj, letterData);
    if (letterData[0] == 0) {
        // 402edda4 `addiu a1,a1,16` is the jal's delay slot: a1 = letterData + 4.
        setDamageSheetFromObj(obj, letterData + 4);
        return 0;
    }
    if (letterData[0] != 1)
        return 0;

    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    ::manager::DamageLetterBody* const body = reinterpret_cast<::manager::DamageLetterBody*>(letterData);
    int32_t dmg;

    if (objType == ::kernel::kScriptLayoutObj) {
        dmg = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                ->damageClass));
    } else if (objType < 0x0c) {
        if (objType == ::kernel::kScriptCharObj) {
            dmg = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                &::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->damage));
        } else {
            dmg = 0;
        }
    } else if (objType == ::kernel::kScriptAnimationObj) {
        dmg = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                ->scriptLayout.damageClass));
    } else if (objType == ::kernel::kScriptLwsOrientObj) {
        dmg = obj + 0x290;
    } else {
        dmg = 0;
    }

    ::manager::DamageClass* const dc =
        ::kernel::ps2mem::ps2ptr<::manager::DamageClass>(static_cast<std::uint32_t>(dmg));
    // No null test: with no damage class (dmg == 0) retail stores into page 0 (402edd0c, 402edd54..).
    dc->damageDef = 0;
    *reinterpret_cast<int32_t*>(&dc->attackParam) = body->damageDef;
    // 402edd60 lwc1 / 402edd64 cvt.w.s: the word at hit+8 is a float, truncated to int.
    float rawFloat;
    std::memcpy(&rawFloat, &body->damageAmount, 4);
    dc->weaponType = static_cast<int32_t>(rawFloat);

    if (body->ownerObj == obj) {
        dc->damageType = 2;
    } else {
        dc->damageType = 3;
        CopyGeometryPointer(&dc->hitGeometryPointer, &body->geo20);
    }

    return 0;
}

// Exact port of clipCollDirectExceptFilter (RETAIL MANAGER 0x402B8F18)
// Name invented: not in the binary
inline int32_t clipCollDirectExceptFilter(void* obj, void* exceptObj) {
    return (obj != exceptObj) ? 1 : 0;
}

// Exact port of ClipCollisionDirectExceptObj (PREVIEW MANAGER 0x402ABC48)
// UPGRADED: mods -- ClipCollisionDirectExceptObj is hookable
inline int64_t ClipCollisionDirectExceptObj(int32_t* out, float* pos, float* ray, int32_t params, void* exceptObj) {
    AOM_MOD_HOOK(ClipCollisionDirectExceptObj, out, pos, ray, params, exceptObj);
    return ClipCollisionDirectCallBack(out, pos, ray, params, &clipCollDirectExceptFilter, nullptr, nullptr, nullptr,
                                       exceptObj);
}

// Exact port of ClipCollisionDirectForParticle (PREVIEW MANAGER 0x402BAD98):
// UPGRADED: mods -- ClipCollisionDirectForParticle is hookable
inline int64_t ClipCollisionDirectForParticle(int32_t* out, float* pos, float* ray, int32_t params) {
    AOM_MOD_HOOK(ClipCollisionDirectForParticle, out, pos, ray, params);
    return ClipCollisionDirectCallBack(out, pos, ray, params, nullptr, nullptr, nullptr, nullptr, nullptr);
}

inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);

// Exact port of clipTestsEdgeIntersect (RETAIL MANAGER 0x402A6338)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029A110 -- layout class: collision data +0x17C -> +0x184

void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
inline int64_t clipTestsEdgeIntersect(void* rayEnd, void* outPlane, void* rayStart, uint64_t* rayHead,
                                      const int32_t* entry) {
    using namespace vu0;

    // 0x400EA140: a0 is the untouched incoming argument, a1 = a2, a2 = a3, a3 = t0.
    const int64_t hit =
        ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(rayEnd), reinterpret_cast<const float*>(rayStart),
                                   reinterpret_cast<const float*>(rayHead), const_cast<std::int32_t*>(entry));
    if (hit == 0)
        return 0;  // 0x400EA14C

    const int32_t packed = entry[1];                                      // 0x400EA154
    const int32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;  // 0x400EA164  s3
    const int32_t node = (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) &
                         ::manager::kCollisionSurfGroupMask;  // 0x400EA160/6C
    ::manager::LayoutClass* const layout =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0])));  // 0x400EA158/68

    uint8_t* plane;    // s0 -- the cached {nx,ny,nz,-d} slot
    int32_t planeMgr;  // s2 -- the block handed to EntryModifiedManager
    int32_t planeIdx;  // the index handed with it
    void* v0ptr;       // the first triangle vertex, re-read for the w term
    // The fetchers write 4-byte vertex words (sw, stride 4) and take both blocks as 4-byte
    // words, so both live in the low-4GB arena: +0x00 the vertex words (sp+0 / sp+32), +0x20 the
    // second output block (sp+16 / sp+48).
    static thread_local const std::uintptr_t s_fetch = ::kernel::ps2mem::createPartition(0x40, 0x10);
    std::memset(reinterpret_cast<void*>(s_fetch), 0, 0x40);
    int32_t* const outPtrs = reinterpret_cast<int32_t*>(s_fetch);
    uint8_t* const scratch = reinterpret_cast<uint8_t*>(s_fetch + 0x20);

    if (packed < 0) {  // 0x400EA178 bgez
        // ---- dynamic geometry, 0x400EA180..0x400EA25C ----
        const int32_t geo = static_cast<int32_t>(layout->collisionWork);  // 0x400EA180
        const int32_t rec =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(geo))->groups +
            node * 0x60;        // 0x400EA17C/84/8C/90/94
        planeMgr = rec + 0x30;  // 0x400EA198  s2
        planeIdx = surfIdx;
        plane = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<uint32_t>(planeMgr))->elements)) +
                surfIdx * 0x10;  // 0x400EA1A0/B0
        if (*(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                  ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<uint32_t>(planeMgr))
                      ->modifiedFlags)) +
              surfIdx) != 0) {                 // 0x400EA19C/A4/A8/AC
            std::memcpy(outPlane, plane, 16);  // 0x400EA378..80
            return hit;
        }
        collGetVertexPoints3Comp(outPtrs, scratch, layout, static_cast<unsigned int>(node),
                                 static_cast<unsigned int>(surfIdx));                  // 0x400EA1C4
        v0ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(outPtrs[0]));  // 0x400EA1CC
    } else {
        // ---- static geometry, 0x400EA260..0x400EA364 ----
        const int32_t geo = static_cast<int32_t>(layout->collisionWork);  // 0x400EA26C
        ::manager::CollisionDbHeader* const root =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                         static_cast<uint32_t>(static_cast<int32_t>(layout->collisionData.addr)))
                                         ->header20.addr)));  // 0x400EA260/70  t2
        planeMgr = geo + 0x58;                                // 0x400EA27C  s2
        // 0x400EA264..0x400EA298: the surface index is REMAPPED through the mesh's own table.
        const int32_t remap =
            static_cast<int32_t>(root->groups.get()[node].multiDepSurfaceSlots.addr);  // 0x400EA264/68/74/80/88/90
        planeIdx = *reinterpret_cast<int32_t*>(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(remap + surfIdx * 4)));  // 0x400EA278/94/98
        plane = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<uint32_t>(planeMgr))->elements)) +
                planeIdx * 0x10;  // 0x400EA28C/A0/AC
        if (*(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                  ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(static_cast<uint32_t>(planeMgr))
                      ->modifiedFlags)) +
              planeIdx) != 0) {                // 0x400EA284/9C/A4/A8
            std::memcpy(outPlane, plane, 16);  // 0x400EA378..80
            return hit;
        }
        collGetVertexPoints3Full(
            outPtrs, scratch,
            static_cast<int32_t>(layout->collisionWork) +
                static_cast<int32_t>(
                    offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),  // 0x400EA2B0/B8/CC
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layout->collisionWork)->groups,  // 0x400EA2C8
            static_cast<int32_t>(layout->nodeMatrices4.addr),                                         // 0x400EA2C0
            static_cast<int32_t>(root->groups.addr),                                                  // 0x400EA280  t1
            static_cast<int32_t>(root->vertexGroupLists.addr),                                        // 0x400EA2D0
            static_cast<int32_t>(root->cornerSurfaces.addr) + planeIdx * 0x40);        // 0x400EA2B4/BC/C4
        v0ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(outPtrs[0]));  // 0x400EA2E0
    }

    // ---- the shared VU0 plane build (0x400EA1CC..0x400EA250 == 0x400EA2E0..0x400EA364) ----
    // Two edges, their cross product through the vopmula/vopmsub pair, normalised by vrsqrt.
    const vec4f p0 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(outPtrs[0])));  // lqc2 vf29
    const vec4f p1 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(outPtrs[1])));  // lqc2 vf30
    // Every lane op is VU0-rounded, as in ClipCollisionDB's cd_buildPlane, which writes the same cache.
    const vec4f p2 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(outPtrs[2])));  // lqc2 vf30
    const vec4f e0 = {::vu0::ps2_fsub(p0.x, p1.x), ::vu0::ps2_fsub(p0.y, p1.y), ::vu0::ps2_fsub(p0.z, p1.z),
                      0.0f};  // vsub.xyzw vf31
    const vec4f e1 = {::vu0::ps2_fsub(p1.x, p2.x), ::vu0::ps2_fsub(p1.y, p2.y), ::vu0::ps2_fsub(p1.z, p2.z),
                      0.0f};  // vsub.xyzw vf31
    vec4f n = {::vu0::ps2_fsub(::vu0::ps2_fmul(e0.y, e1.z), ::vu0::ps2_fmul(e1.y, e0.z)),
               ::vu0::ps2_fsub(::vu0::ps2_fmul(e0.z, e1.x), ::vu0::ps2_fmul(e1.z, e0.x)),
               ::vu0::ps2_fsub(::vu0::ps2_fmul(e0.x, e1.y), ::vu0::ps2_fmul(e1.x, e0.y)),
               0.0f};  // vopmula/vopmsub.xyz, vsub.w
    // vf7 = n*n (xyz); the three .w-masked ops sum those into lane w with vf0.w = 1.0f.
    const float len2 = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(n.x, n.x), ::vu0::ps2_fmul(n.y, n.y)),
                                       ::vu0::ps2_fmul(n.z, n.z));  // vmul.xyz, vmulabc.w/vmaddabc.w/vmaddbc.w
    const float q = ::vu0::vrsqrt(VF00.w, len2);                    // vrsqrt Q,vf0w,vf7w + vwaitq
    n = {::vu0::ps2_fmul(n.x, q), ::vu0::ps2_fmul(n.y, q), ::vu0::ps2_fmul(n.z, q), n.w};  // vmulq.xyz vf29
    store(plane, n);                                                                       // sqc2 vf31,0(s0)

    // w = -(N . V0).  `vsubbc.xyzw.w vf6,vf0,vf0` makes (-1,-1,-1,0) out of vf0 = (0,0,0,1), and
    // only vf4's w lane is then rewritten, so the xyz just stored survive.
    const vec4f nn = load(plane);  // lqc2 vf4,0(s0)
    const vec4f vv = load(v0ptr);  // lqc2 vf5
    // VU0-rounded, the sum GetPointDistanceFromPlane (0x402AE0A0) forms.
    vec4f d = {::vu0::ps2_fmul(nn.x, vv.x), ::vu0::ps2_fmul(nn.y, vv.y), ::vu0::ps2_fmul(nn.z, vv.z),
               0.0f};                 // vmul.xyz vf5
    d.x = ::vu0::ps2_fadd(d.x, d.y);  // vaddbc.x vf5,vf5,vf5(y)
    d.x = ::vu0::ps2_fadd(d.x, d.z);  // vaddbc.x vf5,vf5,vf5(z)
    const vec4f vf6 = {VF00.x - VF00.w, VF00.y - VF00.w, VF00.z - VF00.w,
                       VF00.w - VF00.w};  // vsubbc.xyzw.w vf6,vf0,vf0
    vec4f out = nn;
    out.w = ::vu0::ps2_fsub(vf6.w, d.x);  // vsubbc.w vf4,vf6,vf5(x)
    store(plane, out);                    // sqc2 vf4,0(s0)

    EntryModifiedManager(reinterpret_cast<int32_t*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(planeMgr))),
                         planeIdx);    // 0x400EA370
    std::memcpy(outPlane, plane, 16);  // 0x400EA378..80 lq/sq
    return hit;                        // 0x400EA384
}

// Exact port of ClipCollisionFinderWithVariableKeepCB (RETAIL MANAGER 0x402ABA18)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029F5D8 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderWithVariableKeepCB is hookable
inline int32_t ClipCollisionFinderWithVariableKeepCB(uint64_t* outRayState, void* basis, const uint64_t* rayHead,
                                                     int32_t* collArray, float (*distanceFn)(int32_t, uint64_t),
                                                     int64_t (*filterCB)(const int32_t*, uint64_t),
                                                     void (*postCB)(const int32_t*, int32_t, uint64_t),
                                                     uint64_t userData) {
    AOM_MOD_HOOK(ClipCollisionFinderWithVariableKeepCB, outRayState, basis, rayHead, collArray, distanceFn, filterCB,
                 postCB, userData);
    ::manager::CollisionFinder* const collArrayObj = reinterpret_cast<::manager::CollisionFinder*>(collArray);
    ::manager::CollisionFinderHit* const outHit = reinterpret_cast<::manager::CollisionFinderHit*>(outRayState);
    // Seed ray state with the caller's ray head
    uint64_t head0 = rayHead[0];
    uint32_t head1 = *reinterpret_cast<const uint32_t*>(rayHead + 1);
    uint32_t head2 = *(reinterpret_cast<const uint32_t*>(rayHead) + 3);
    reinterpret_cast<int32_t*>(outHit->hitPos)[0] = static_cast<int32_t>(head0);
    reinterpret_cast<int32_t*>(outHit->hitPos)[1] = static_cast<int32_t>(head0 >> 32);
    reinterpret_cast<uint32_t*>(outHit->hitPos)[2] = head1;
    reinterpret_cast<uint32_t*>(outHit->hitPos)[3] = head2;

    int32_t count = collArrayObj->entryCount;
    if (collArrayObj->capacity < collArrayObj->entryCount)
        count = collArrayObj->capacity;
    int32_t hitKind = 0;
    if (count == 0)
        return 0;
    int32_t iter = count - 1;
    int32_t* entry = reinterpret_cast<int32_t*>(static_cast<intptr_t>(collArrayObj->entryArray.addr));
    if (iter == -1)
        return 0;

    float cachedWeight = 0.0f;
    int32_t cachedId = 0;

    uint8_t hitOut[16] = {};
    uint8_t aux[80] = {};
    const ::manager::CollisionPoint* const auxPoint = reinterpret_cast<const ::manager::CollisionPoint*>(aux);
    uint64_t scratchHead[2] = {};

    while (true) {
        int32_t id = entry[0];
        if (id != 0 && (filterCB == nullptr || filterCB(entry, userData) != 0)) {
            if (cachedId != id) {
                cachedWeight = distanceFn(id, userData);
                cachedId = id;
            }

            uint64_t accepted = 0;
            if (0.0f < cachedWeight) {
                uint32_t* sh = reinterpret_cast<uint32_t*>(scratchHead);
                sh[0] = static_cast<uint32_t>(*outRayState);
                sh[1] = static_cast<uint32_t>(*outRayState >> 32);
                sh[2] = reinterpret_cast<const uint32_t*>(outHit->hitPos)[2];
                sh[3] = reinterpret_cast<const uint32_t*>(outHit->hitPos)[3];

                int64_t r1 = testSegmentGeometryIntersection(
                    cachedWeight, reinterpret_cast<int32_t*>(aux), reinterpret_cast<int32_t*>(hitOut),
                    reinterpret_cast<const float*>(basis), reinterpret_cast<const float*>(scratchHead),
                    *reinterpret_cast<const uint64_t*>(entry));  // t0 = entry {obj,packed} by value
                if (r1 == 1) {
                    sh[0] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[0];
                    sh[1] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[1];
                    sh[2] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[2];
                    sh[3] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[3];
                }
                accepted = (r1 == 1) ? 1u : 0u;
                if (r1 == 0) {
                    int64_t r2 = collConstraintSolver(
                        cachedWeight, reinterpret_cast<uint32_t*>(aux), reinterpret_cast<uint32_t*>(hitOut),
                        reinterpret_cast<const float*>(basis), reinterpret_cast<uint32_t*>(scratchHead),
                        reinterpret_cast<uint64_t>(entry));
                    if (r2 != 0)
                        accepted = 1;
                }
            } else {
                accepted = static_cast<uint64_t>(clipTestsEdgeIntersect(aux, hitOut, basis, outRayState, entry));
            }

            if (accepted != 0) {
                hitKind = static_cast<int32_t>(accepted);
                for (int lane = 0; lane < 4; ++lane) {
                    reinterpret_cast<int32_t*>(outHit->hitPos)[lane] =
                        reinterpret_cast<const int32_t*>(auxPoint->hitPoint)[lane];
                }
                for (int lane = 0; lane < 4; ++lane) {
                    reinterpret_cast<int32_t*>(outHit->plane)[lane] = reinterpret_cast<const int32_t*>(hitOut)[lane];
                }
                outHit->collResult[0] = entry[0];
                outHit->collResult[1] = entry[1];

                if (postCB != nullptr) {
                    postCB(entry, hitKind, userData);
                }
            }
        }
        iter--;
        entry += 2;
        if (iter == -1)
            break;
    }
    return hitKind;
}

inline std::uint32_t collConstraintSolver4D(float scale, std::uint32_t* out, std::uint32_t* outPlane,
                                            const float* point, const float* startPos, const std::uint32_t* state,
                                            const std::int32_t* entry);  // coll_constraint_solver.h

// Exact port of ClipCollisionFinderWithVariableKeep4DCB (RETAIL MANAGER 0x402ABC00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029F7C0 -- the keep fallback is collConstraintSolver4D, given the ray start
// UPGRADED: mods -- ClipCollisionFinderWithVariableKeep4DCB is hookable

// t0 is the distance function (called at 0x400EF87C, result in f0) and t1 the filter (called at
// 0x400EF85C), the KeepCB order.
inline int32_t ClipCollisionFinderWithVariableKeep4DCB(uint64_t* outRayState, int32_t rayParams,
                                                       const uint64_t* rayHead, int32_t* collArray,
                                                       float (*distanceFn)(int32_t, uint64_t),
                                                       int64_t (*filterCB)(const int32_t*, uint64_t),
                                                       void (*postCB)(const int32_t*, int32_t, uint64_t),
                                                       uint64_t userData) {
    AOM_MOD_HOOK(ClipCollisionFinderWithVariableKeep4DCB, outRayState, rayParams, rayHead, collArray, distanceFn,
                 filterCB, postCB, userData);
    ::manager::CollisionFinder* const collArrayObj = reinterpret_cast<::manager::CollisionFinder*>(collArray);
    ::manager::CollisionFinderHit* const outHit = reinterpret_cast<::manager::CollisionFinderHit*>(outRayState);
    // Copy ray head (16 bytes) into outRayState
    uint64_t head0 = rayHead[0];
    uint32_t head1 = *reinterpret_cast<const uint32_t*>(rayHead + 1);
    uint32_t head2 = *(reinterpret_cast<const uint32_t*>(rayHead) + 3);
    reinterpret_cast<int32_t*>(outHit->hitPos)[0] = static_cast<int32_t>(head0);
    reinterpret_cast<int32_t*>(outHit->hitPos)[1] = static_cast<int32_t>(head0 >> 32);
    reinterpret_cast<uint32_t*>(outHit->hitPos)[2] = head1;
    reinterpret_cast<uint32_t*>(outHit->hitPos)[3] = head2;

    int32_t count = collArrayObj->entryCount;
    if (collArrayObj->capacity < collArrayObj->entryCount)
        count = collArrayObj->capacity;

    int32_t hitKind = 0;
    if (count == 0)
        return 0;
    int32_t iter = count - 1;
    int32_t* entry = reinterpret_cast<int32_t*>(static_cast<intptr_t>(collArrayObj->entryArray.addr));
    if (iter == -1)
        return 0;

    float cachedWeight = 0.0f;
    int32_t cachedId = 0;

    uint8_t hitOut[16] = {};
    uint8_t aux[80] = {};
    const ::manager::CollisionPoint* const auxPoint = reinterpret_cast<const ::manager::CollisionPoint*>(aux);
    // Low-4GB arena: transformCollisionPoint and collConstraintSolver take the two basis
    // points as 4-byte words.
    static thread_local const std::uintptr_t s_basis = ::kernel::ps2mem::createPartition(0x20, 0x10);
    uint8_t* const basisA = reinterpret_cast<uint8_t*>(s_basis);
    uint8_t* const basisB = reinterpret_cast<uint8_t*>(s_basis + 0x10);
    std::memset(basisA, 0, 0x20);
    uint64_t scratchHead[2] = {};
    uint64_t scratchHeadB[2] = {};

    while (true) {
        int32_t id = entry[0];
        if (id != 0 && (filterCB == nullptr || filterCB(entry, userData) != 0)) {
            if (cachedId != id) {
                cachedWeight = distanceFn(id, userData);
                cachedId = id;
            }

            uint64_t accepted = 0;
            if (0.0f < cachedWeight) {
                transformCollisionPoint(reinterpret_cast<float*>(basisA), entry,
                                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(rayParams)), 1);
                uint32_t* sh = reinterpret_cast<uint32_t*>(scratchHead);
                sh[0] = static_cast<uint32_t>(*outRayState);
                sh[1] = static_cast<uint32_t>(*outRayState >> 32);
                sh[2] = reinterpret_cast<const uint32_t*>(outHit->hitPos)[2];
                sh[3] = reinterpret_cast<const uint32_t*>(outHit->hitPos)[3];

                int64_t r1 = testSegmentGeometryIntersection(
                    cachedWeight, reinterpret_cast<int32_t*>(aux), reinterpret_cast<int32_t*>(hitOut),
                    reinterpret_cast<const float*>(basisA), reinterpret_cast<const float*>(scratchHead),
                    *reinterpret_cast<const uint64_t*>(entry));  // t0 = entry {obj,packed} by value
                if (r1 == 1) {
                    sh[0] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[0];
                    sh[1] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[1];
                    sh[2] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[2];
                    sh[3] = reinterpret_cast<const uint32_t*>(auxPoint->hitPoint)[3];
                }
                accepted = (r1 == 1) ? 1u : 0u;
                if (r1 == 0) {
                    const uint32_t r2 = ::manager::collConstraintSolver4D(
                        cachedWeight, reinterpret_cast<uint32_t*>(aux), reinterpret_cast<uint32_t*>(hitOut),
                        reinterpret_cast<const float*>(basisA),
                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(rayParams)),
                        reinterpret_cast<const uint32_t*>(scratchHead), entry);
                    if (r2 != 0)
                        accepted = 1;
                }
            } else {
                transformCollisionPoint(reinterpret_cast<float*>(basisB), entry,
                                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(rayParams)), 1);
                uint32_t* sh = reinterpret_cast<uint32_t*>(scratchHeadB);
                sh[0] = static_cast<uint32_t>(*outRayState);
                sh[1] = static_cast<uint32_t>(*outRayState >> 32);
                sh[2] = reinterpret_cast<const uint32_t*>(outHit->hitPos)[2];
                sh[3] = reinterpret_cast<const uint32_t*>(outHit->hitPos)[3];
                accepted = static_cast<uint64_t>(::manager::ClipCollisionDB(
                    reinterpret_cast<std::uint8_t*>(aux), reinterpret_cast<const float*>(basisB),
                    reinterpret_cast<const float*>(scratchHeadB), const_cast<std::int32_t*>(entry)));
            }

            if (accepted != 0) {
                hitKind = static_cast<int32_t>(accepted);
                for (int lane = 0; lane < 4; ++lane) {
                    reinterpret_cast<int32_t*>(outHit->hitPos)[lane] =
                        reinterpret_cast<const int32_t*>(auxPoint->hitPoint)[lane];
                }
                for (int lane = 0; lane < 4; ++lane) {
                    reinterpret_cast<int32_t*>(outHit->plane)[lane] = reinterpret_cast<const int32_t*>(hitOut)[lane];
                }
                outHit->collResult[0] = entry[0];
                outHit->collResult[1] = entry[1];

                if (postCB != nullptr) {
                    postCB(entry, hitKind, userData);
                }
            }
        }
        iter--;
        entry += 2;
        if (iter == -1)
            break;
    }
    return hitKind;
}

// rule 4(b) seam for the t0 object filter; defined in link/link_bridges.h.
extern "C" std::int32_t aomcc_clip_execObjFilter(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t userData);

// Exact port of ClipCollisionVariableXZSurfaceCB (RETAIL MANAGER 0x402AB7F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029F3C0 -- forwards the triangle test's mode and hit callback; the
// user data moved to the first stack argument
// UPGRADED: mods -- ClipCollisionVariableXZSurfaceCB is hookable
inline int32_t ClipCollisionVariableXZSurfaceCB(int32_t outHit,            // a0 -> s3
                                                const float* startPos,     // a1 -> sp+0x50
                                                const float* endPos,       // a2 -> sp+0x54
                                                int32_t group,             // a3
                                                int32_t mode,              // t0 -> sp+0x58
                                                uint32_t objFilter,        // t1 -> s2, a PS2 code word
                                                uint32_t triCB,            // t2 -> s8, a PS2 code word
                                                uint32_t hitCB,            // t3 -> s6, a PS2 code word
                                                int32_t stack_userData) {  // sp+0xB0 -> s4
    AOM_MOD_HOOK(ClipCollisionVariableXZSurfaceCB, outHit, startPos, endPos, group, mode, objFilter, triCB, hitCB,
                 stack_userData);
    using namespace vu0;

    alignas(16) float hitQuad[4] = {};  // sp+0x00
    alignas(16) float invM[16] = {};    // sp+0x10 (s5)

    int32_t found = 0;  // sp+0x54 -- `sw zero,84(sp)` 0x400EF41C
    int32_t obj = 0;    // s1      -- `daddu s1,zero,zero` 0x400EF3E0

    int32_t node = ::kernel::isysGroupForFirst(group);  // 0x400EF40C
    while (node != 0) {
        // 0x400EF428 / 0x400EF590 `lw s1,0(s0)` -- HOST isys seam: ForFirst/ForNext hand
        // back the object itself, so the PS2 node deref is the identity here.
        obj = node;

        ::manager::LayoutClass* const lc =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x400EF430
        if (lc->collisionEnable != 0) {                                                     // 0x400EF438/3C
            // 0x400EF444 null-tests the object filter; 0x400EF458 rejects on a 0 return.
            if (objFilter == 0 || aomcc_clip_execObjFilter(objFilter, obj, stack_userData) != 0) {
                ::manager::LayoutClass* const lc2 =
                    GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x400EF460
                const int32_t meshList = static_cast<int32_t>(lc2->collisionData.addr);             // 0x400EF468
                ::manager::CollisionDbHeader* const meshBlk = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(meshList))
                            ->header20.addr)));  // 0x400EF46C

                bool hit = false;  // v1
                // 0x400EF474 `slti v0,v0,2`: the block's leading count must be >= 2, and
                // 0x400EF480/84 requires the +0x38 triangle count to be non-zero.
                if (meshBlk->version >= 2 && static_cast<int32_t>(meshBlk->polygonCount) != 0) {
                    hit = testTriangleCollisionWithCallback(
                              hitQuad, startPos, endPos, static_cast<uintptr_t>(static_cast<uint32_t>(obj)), mode,
                              triCB, hitCB,
                              static_cast<uintptr_t>(static_cast<uint32_t>(stack_userData))) != 0;  // 0x400EF49C/A4/A8
                }

                if (hit) {              // 0x400EF4B0
                    if (outHit != 0) {  // 0x400EF4B8
                        uint8_t* out =
                            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(outHit)));
                        memcpy(out + 0x40, hitQuad, 16);         // 0x400EF4BC/C8
                        *reinterpret_cast<int32_t*>(out) = obj;  // 0x400EF4CC

                        ::manager::LayoutClass* const lc3 = GetLayoutClass(
                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x400EF4C4
                        const float* m = ::kernel::ps2mem::ps2ptr<const float>(
                            static_cast<uint32_t>(static_cast<int32_t>(lc3->nodeMatrices2.addr)));  // 0x400EF4D0

                        const vec4f vf24 = load(m + 12);       // lqc2 vf24,48(v1)
                        const float vf25_x = VF00.x - VF00.w;  // vsubbc.x.w -> -1.0f
                        vec4f vf28 = vmulbc_xyz_x(vf24, vec4f{vf25_x, 0.0f, 0.0f, 0.0f});
                        vf28.w = 0.0f;  // vsub.w vf28,vf28,vf28

                        // MMI transpose 0x400EF4E4..0x400EF510 over (m[0], m[1], m[2], vf0).
                        const vec4f m0 = load(m + 0), m1 = load(m + 4), m2 = load(m + 8);
                        const vec4f T0 = {m0.x, m1.x, m2.x, VF00.x};
                        const vec4f T1 = {m0.y, m1.y, m2.y, VF00.y};
                        const vec4f T2 = {m0.z, m1.z, m2.z, VF00.z};
                        // pcpyud t3,t5,t7 = {m0.w,m1.w,m2.w,vf0.w}: built, never read.

                        vec4f acc = vmulabc_x(T0, vf28);          // 0x400EF520
                        acc = vmaddabc_y(acc, T1, vf28);          // 0x400EF524
                        acc = vmaddabc_z(acc, T2, vf28);          // 0x400EF528
                        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);  // 0x400EF52C
                        vf29.w = 0.0f;                            // vsub.w  0x400EF530
                        vf29.w = vf29.w + VF00.w;                 // vadd.w  0x400EF534

                        store(invM + 0, T0);
                        store(invM + 4, T1);
                        store(invM + 8, T2);
                        store(invM + 12, vf29);

                        const vec4f vf8 = load(hitQuad);  // lqc2 vf8,0(sp)
                        const vec4f vf14 = load(invM + 0);
                        const vec4f vf15 = load(invM + 4);
                        const vec4f vf16 = load(invM + 8);
                        const vec4f vf17 = load(invM + 12);
                        acc = vmulabc_x(vf14, vf8);                    // 0x400EF55C
                        acc = vmaddabc_y(acc, vf15, vf8);              // 0x400EF560
                        acc = vmaddabc_z(acc, vf16, vf8);              // 0x400EF564
                        const vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // 0x400EF568
                        store(out + 0x10, vf10);                       // sqc2 vf10,0(s7)

                        reinterpret_cast<::manager::GeometryPointer*>(out)->state =
                            ::manager::kGeoPtrVariableXzSurf;  // 0x400EF570/74
                    }
                    found = obj;  // 0x400EF57C
                    break;        // 0x400EF578
                }
            }
        }

        node = ::kernel::isysGroupForNext(node);  // 0x400EF580
    }

    if (obj != 0) {                       // 0x400EF594
        ::kernel::isysGroupForExit(obj);  // 0x400EF59C
    }
    return found;  // 0x400EF5A4
}

// Exact port of ClipCollisionVariableXZSurfaceNoBottomCheck (RETAIL MANAGER 0x402AE418)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1C60 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- ClipCollisionVariableXZSurfaceNoBottomCheck is hookable
//   ClipCollisionVariableXZSurfaceCB above without the object filter; the triangle test is
//   rayPolygonIntersect (reloc 0x400F1D10, addend 0x931A8).  Returns the object that hit, else 0.
//   a0 -> s2 out record (nullable), a1 -> s6 ray start, a2 -> s4 ray end, a3 isys group.
inline int32_t ClipCollisionVariableXZSurfaceNoBottomCheck(int32_t workCtx, int32_t segment, int32_t collList,
                                                           int32_t params) {
    AOM_MOD_HOOK(ClipCollisionVariableXZSurfaceNoBottomCheck, workCtx, segment, collList, params);
    using namespace vu0;

    alignas(16) float hitQuad[4] = {};  // sp+0x00 (s7)
    alignas(16) float invM[16] = {};    // sp+0x10 (s3)

    int32_t found = 0;  // s8 -- `daddu s8,zero,zero` 0x400F1CA8
    int32_t obj = 0;    // s1 -- `daddu s1,zero,zero` 0x400F1C84

    int32_t node = ::kernel::isysGroupForFirst(params);  // 0x400F1CA4
    while (node != 0) {
        obj = node;  // 0x400F1CC4 / 0x400F1E0C `lw s1,0(s0)`: folded into the host iterator

        ::manager::LayoutClass* const lc =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x400F1CC8
        if (lc->collisionEnable != 0) {                                                     // 0x400F1CD0/D4
            ::manager::LayoutClass* const lc2 =
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x400F1CDC
            const int32_t meshList = static_cast<int32_t>(lc2->collisionData.addr);             // 0x400F1CE4
            ::manager::CollisionDbHeader* const meshBlk =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(meshList))
                        ->header20.addr)));  // 0x400F1CE8

            bool hit = false;  // v1: 1 only from the delay slot of `bne v0,zero` at 0x400F1D18
            if (meshBlk->version >= 2 && static_cast<int32_t>(meshBlk->polygonCount) != 0) {
                hit = rayPolygonIntersect(reinterpret_cast<uint8_t*>(hitQuad),
                                          ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(segment)),
                                          ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(collList)),
                                          obj) != 0;  // 0x400F1D10
            }

            if (hit) {               // 0x400F1D24
                if (workCtx != 0) {  // 0x400F1D2C
                    uint8_t* out = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(workCtx)));
                    memcpy(out + 0x40, hitQuad, 16);  // 0x400F1D30/3C
                    ::manager::LayoutClass* const lc3 =
                        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x400F1D38
                    *reinterpret_cast<int32_t*>(out) = obj;                                             // 0x400F1D40
                    const float* m = ::kernel::ps2mem::ps2ptr<const float>(
                        static_cast<uint32_t>(static_cast<int32_t>(lc3->nodeMatrices2.addr)));  // 0x400F1D44

                    // Rigid inverse (R^T, -R^T.t, w = 1), 0x400F1D48..0x400F1DB8, as in
                    // ClipCollisionVariableXZSurfaceCB.
                    const vec4f vf24 = load(m + 12);
                    const float vf25_x = VF00.x - VF00.w;  // vsubbc.x.w -> -1.0f
                    vec4f vf28 = vmulbc_xyz_x(vf24, vec4f{vf25_x, 0.0f, 0.0f, 0.0f});
                    vf28.w = 0.0f;  // vsub.w vf28,vf28,vf28

                    const vec4f m0 = load(m + 0), m1 = load(m + 4), m2 = load(m + 8);
                    const vec4f T0 = {m0.x, m1.x, m2.x, VF00.x};  // pcpyld t0,t6,t4
                    const vec4f T1 = {m0.y, m1.y, m2.y, VF00.y};  // pcpyud t1,t4,t6
                    const vec4f T2 = {m0.z, m1.z, m2.z, VF00.z};  // pcpyld t2,t7,t5

                    vec4f acc = vmulabc_x(T0, vf28);  // 0x400F1D94
                    acc = vmaddabc_y(acc, T1, vf28);
                    acc = vmaddabc_z(acc, T2, vf28);
                    vec4f vf29 = vmaddbc_w(acc, VF00, vf28);  // 0x400F1DA0
                    vf29.w = 0.0f;                            // vsub.w  0x400F1DA4
                    vf29.w = vf29.w + VF00.w;                 // vadd.w  0x400F1DA8

                    store(invM + 0, T0);  // sqc2 vf24,0(s3)
                    store(invM + 4, T1);
                    store(invM + 8, T2);
                    store(invM + 12, vf29);

                    const vec4f vf8 = load(hitQuad);  // lqc2 vf8,0(s7)
                    const vec4f vf14 = load(invM + 0);
                    const vec4f vf15 = load(invM + 4);
                    const vec4f vf16 = load(invM + 8);
                    const vec4f vf17 = load(invM + 12);
                    acc = vmulabc_x(vf14, vf8);  // 0x400F1DD0
                    acc = vmaddabc_y(acc, vf15, vf8);
                    acc = vmaddabc_z(acc, vf16, vf8);
                    const vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // 0x400F1DDC
                    store(out + 0x10, vf10);                       // sqc2 vf10,0(s5)

                    reinterpret_cast<::manager::GeometryPointer*>(out)->state =
                        ::manager::kGeoPtrVariableXzSurf;  // 0x400F1DE4/E8
                }
                found = obj;  // 0x400F1DF0
                break;        // 0x400F1DEC
            }
        }

        node = ::kernel::isysGroupForNext(node);  // 0x400F1DFC
    }

    if (obj != 0) {                       // 0x400F1E10
        ::kernel::isysGroupForExit(obj);  // 0x400F1E18
    }
    return found;  // 0x400F1E20
}
