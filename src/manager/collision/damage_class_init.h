// Exact port of InitDamageClass (RETAIL MANAGER 0x402EDDC0)
// UPGRADED: mods -- InitDamageClass is hookable
inline void InitDamageClass(void* damageClassPtr) {
    AOM_MOD_HOOK(InitDamageClass, damageClassPtr);
    ::manager::DamageClass* const damage = static_cast<::manager::DamageClass*>(damageClassPtr);
    damage->offsetNode = 0xffffffffu;
    damage->damageLock = -1;
    damage->damageLockTime = 0.0f;
    damage->damageType = 0;
    damage->attackParam = 0.0f;
    damage->weaponType = ::manager::kDamageWeaponNone;
    damage->damageAmount = 0.0f;
    damage->lastSheetDamage = 0.0f;
    damage->judgeExternalFunc = 0;
    std::memcpy(damage->offset, ::ZeroPoint, 16);
    damage->judgeRadius = 0.0f;
    damage->hasOffset = 0;
}

// Exact port of SetDamageOffsetStatus (PREVIEW MANAGER 0x402df6a0):
// UPGRADED: mods -- SetDamageOffsetStatus is hookable
// UNRECOVERABLE: the float (f12) can sit anywhere in the argument list; the binary has no caller.
// Choice: kept first, where the earlier port put it.
inline int SetDamageOffsetStatus(float judgeRadius, uint8_t* damageBase, uint32_t param3, float* pos) {
    AOM_MOD_HOOK(SetDamageOffsetStatus, judgeRadius, damageBase, param3, pos);
    ::manager::DamageClass* const dc = reinterpret_cast<::manager::DamageClass*>(damageBase);
    dc->offsetNode = param3;
    if (pos == nullptr) {
        dc->hasOffset = 0;
    } else {
        dc->hasOffset = 1;
        std::memcpy(dc->offset, pos, 16);  // copy vec4
    }
    dc->judgeRadius = judgeRadius;
    return 0;
}

// Exact port of GetCollisionEdgeLinkDBWorkSize (PREVIEW MANAGER 0x402A4410):
// UPGRADED: mods -- GetCollisionEdgeLinkDBWorkSize is hookable
//   Computes the work buffer size needed for collision edge link DB.
//   Returns count * 0x14 + 0x96, or 0 if count is 0.
inline int32_t GetCollisionEdgeLinkDBWorkSize(int64_t count) {
    AOM_MOD_HOOK(GetCollisionEdgeLinkDBWorkSize, count);
    if (count != 0) {
        return static_cast<int32_t>(count) * 0x14 + 0x96;
    }
    return 0;
}

// Exact port of ReleaseCollisionFinder (RETAIL MANAGER 0x402B1528)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4B28 -- collision finder: entries +0x8 -> +0xC, links +0xC -> +0x10
// UPGRADED: mods -- ReleaseCollisionFinder is hookable
inline int ReleaseCollisionFinder(int* finder) {
    AOM_MOD_HOOK(ReleaseCollisionFinder, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    int entriesAddr = static_cast<int>(finderObj->entryArray.addr);
    bool hasData = (entriesAddr != 0) && (finderObj->twoWayLinkArray.addr != 0);
    if (hasData) {
        int i = finderObj->entryCount;
        if (finderObj->capacity < i)
            i = finderObj->capacity;
        i -= 1;
        int nodeBase = static_cast<int>(finderObj->twoWayLinkArray.addr);  // 402b1588 (delay slot)
        int entryAddr = entriesAddr;
        if (i != -1) {
            do {
                int entry = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(entryAddr));
                entryAddr += 8;
                if (entry != 0) {
                    DeleteTwoWayLink(nodeBase);
                }
                i -= 1;
                nodeBase += 0xc;
            } while (i != -1);
            entriesAddr = static_cast<int>(finderObj->entryArray.addr);  // 402b15b0 (loop path only)
        }
        finderObj->entryCount = 0;
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(entriesAddr)));
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(finderObj->twoWayLinkArray.addr)));
        finderObj->entryArray.addr = 0;
        finderObj->twoWayLinkArray.addr = 0;
    }
    return 1;
}
