int32_t rayGeomIntersectionTest(float, uint8_t*, uint8_t*, uint8_t*, uint8_t*, const int32_t*);

inline int32_t rayGeomIntersectionTest(float, uint8_t*, uint8_t*, uint8_t*, uint8_t*, const int32_t*);
// Exact port of ClipCollisionFinderFarPlaneWithKeep4D (RETAIL MANAGER 0x402ADCA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1948 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderFarPlaneWithKeep4D is hookable
//   UNRECOVERABLE: the C position of the f12 argument (independent PS2 EABI GPR/FP pools).
//   CHOICE: leading slot, matching the pre-existing local declaration and its twin above.
inline uint32_t ClipCollisionFinderFarPlaneWithKeep4D(float margin, uint32_t* outHit, uint64_t* endPos,
                                                      uint64_t bestVec, int* finder) {
    AOM_MOD_HOOK(ClipCollisionFinderFarPlaneWithKeep4D, margin, outHit, endPos, bestVec, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);

    alignas(16) float sp0[4];
    alignas(16)::manager::CollisionPoint sp10;
    bool hitAny = false;

    // Determine iteration count: min(finderObj->entryCount, finderObj->capacity)
    int remaining = finderObj->entryCount;
    if (finderObj->capacity < finderObj->entryCount) {
        remaining = finderObj->capacity;
    }

    int* finderEntry = ::kernel::ps2mem::ps2ptr<int>(finderObj->entryArray.addr);  // Entry list pointer

    if (remaining != 0) {
        // Copy initial position from endPos to outHit (16 bytes)
        uint64_t endXY = endPos[0];
        uint32_t endZ = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(endPos) + 8);
        uint32_t endW = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(endPos) + 12);
        remaining = remaining - 1;

        outHit[0] = static_cast<uint32_t>(endXY);
        outHit[1] = static_cast<uint32_t>(endXY >> 32);
        outHit[2] = endZ;
        outHit[3] = endW;

        if (remaining != -1) {
            do {
                if (finderEntry[0] != 0) {
                    // jal 0x402a41b0: a0=sp+16, a1=sp, a2=s2(outHit), a3=s5(bestVec),
                    // t0=s0(finderEntry), f12=f20(margin).
                    int32_t hit = rayGeomIntersectionTest(
                        margin, reinterpret_cast<uint8_t*>(&sp10), reinterpret_cast<uint8_t*>(sp0),
                        reinterpret_cast<uint8_t*>(outHit), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(bestVec)),
                        finderEntry);
                    if (hit != 0) {
                        hitAny = true;
                        outHit[0] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[0]);
                        outHit[1] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[1]);
                        outHit[2] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[2]);
                        outHit[3] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[3]);
                        outHit[4] = *reinterpret_cast<uint32_t*>(&sp0[0]);
                        outHit[5] = *reinterpret_cast<uint32_t*>(&sp0[1]);
                        outHit[6] = *reinterpret_cast<uint32_t*>(&sp0[2]);
                        outHit[7] = *reinterpret_cast<uint32_t*>(&sp0[3]);
                        // 400f19f4/f8 sw v1,0(s3) and 400f19fc/1a00 sw v0,4(s3), s3 = s2+32
                        outHit[8] = finderEntry[0];
                        outHit[9] = finderEntry[1];
                    }
                }
                remaining = remaining - 1;
                finderEntry = finderEntry + 2;  // Stride 2 (8 bytes per entry)
            } while (remaining != -1);
        }

        if (hitAny) {
            return 1;
        }
    }

    return 0;
}

inline int32_t rayGeomIntersectionTest(float, uint8_t*, uint8_t*, uint8_t*, uint8_t*, const int32_t*);
// Exact port of NippingCheckCollisionFindetWithKeep4D (RETAIL MANAGER 0x402AD328)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0EC0 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- NippingCheckCollisionFindetWithKeep4D is hookable
//   UNRECOVERABLE: the C position of the f12 argument (independent PS2 EABI GPR/FP pools).
//   CHOICE: leading slot on the worker declaration, matching its twin call above.
//   [RESIDUAL CLOSED 2026-09-11.  All three declarations now spell this shape and the sole
//   definition was retyped onto it.  Two halves of the old
//   note were wrong: that file IS in the build closure (a #pragma message spliced into it fires
//   when src/main.cpp is compiled), and its shape was not merely "incompatible" — it had six
//   GPR parameters where 0x400F41B0 takes five plus f12.]
inline int32_t NippingCheckCollisionFindetWithKeep4D(uint8_t* obj, const float* input, uint32_t* array_info,
                                                     float threshold) {
    AOM_MOD_HOOK(NippingCheckCollisionFindetWithKeep4D, obj, input, array_info, threshold);
    ::manager::CollisionFinder* const array_infoObj = reinterpret_cast<::manager::CollisionFinder*>(array_info);
    using namespace vu0;

    // 400f0ef0..0efc  s0 = min(finder[0], finder[1])
    int32_t count = static_cast<int32_t>(array_infoObj->entryCount);
    if (static_cast<int32_t>(array_infoObj->capacity) < count) {
        count = static_cast<int32_t>(array_infoObj->capacity);
    }
    if (count == 0)
        return 0;  // 400f0f00 -> 400f0fc8

    const int32_t* entry = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(array_infoObj->entryArray.addr));

    alignas(16) uint8_t keptNormal[16];  // sp+0x00
    alignas(16) uint8_t curPos[16];      // sp+0x10
    alignas(16) uint8_t normalBuf[16];   // sp+0x20  (s3, worker a1)
    alignas(16) uint8_t hitBuf[80];      // sp+0x30..0x7f (worker a0)

    std::memcpy(curPos, input, 16);  // 400f0f08 lq v0,0(a1) / 400f0f20 sq v0,16(sp)

    uint32_t* const iterationCounter = reinterpret_cast<uint32_t*>(&collisionDebugIterationCount());

    bool haveKept = false;  // s2
    count = count - 1;      // 400f0f0c
    if (count == -1)
        return 0;  // 400f0f1c (dead: count!=0 above)

    do {
        if (entry[0] != 0) {  // 400f0f38 lw v0,0(s1)
            // 400f0f5c is beql: the miss path only bumps the counter below.
            if (rayGeomIntersectionTest(threshold, hitBuf, normalBuf, obj, curPos, entry) != 0) {
                alignas(16) uint8_t hitPoint[16];
                std::memcpy(hitPoint, hitBuf + 0x40, 16);

                if (haveKept) {  // 400f0f64 beq s2,zero -> update
                    vec4f vf5 = load(normalBuf);
                    vec4f vf6 = load(keptNormal);
                    vec4f p = vmul(vf5, vf6);
                    float dot = (p.x + p.y) + p.z;
                    if (dot < 0.0f) {
                        return 1;  // 400f0f98 delay slot v0 = 1
                    }
                    std::memcpy(hitPoint, hitBuf + 0x40, 16);
                }

                haveKept = true;                         // 400f0fa0 addiu s2,zero,1
                std::memcpy(curPos, hitPoint, 16);       // 400f0fa8 sq v1,16(sp)
                std::memcpy(keptNormal, normalBuf, 16);  // 400f0fa4/0fac sq v0,0(sp)
            }
        }
        // 400f0fb0 lw v0,0(s4) / 400f0fbc addiu v0,v0,1 / 400f0fc4 sw v0,0(s4) — reached from the
        // skip path, the miss (beql) path AND the hit path, i.e. every iteration that does not
        // take the dot<0 early return.
        *iterationCounter = *iterationCounter + 1;
        count = count - 1;  // 400f0fb4
        entry += 2;         // 400f0fb8 addiu s1,s1,8
    } while (count != -1);  // 400f0fc0 bne s0,s6(-1)

    return 0;  // 400f0fc8
}
