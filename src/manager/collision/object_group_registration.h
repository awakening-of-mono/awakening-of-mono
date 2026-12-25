::manager::GlobalLightClass* GetGlobalLightClass(int objPtr);  // 0x40276080
::manager::GameLightClass* GetGameLightClass(int objPtr);      // 0x40274A58

// Exact port of CreateLightColMan (PREVIEW MANAGER 0x40273198)
// UPGRADED: mods -- CreateLightColMan is hookable
inline void CreateLightColMan(int64_t partition) {
    AOM_MOD_HOOK(CreateLightColMan, partition);
    // lw s2,1696(v0) after lui v0,0x4031 -> *(0x403106A0) (sect6 0x40309A80 + 0x6C20), the
    // LightColMan work block InitLightColMan publishes.  Read ONCE, before either loop.
    const int32_t work = reinterpret_cast<int32_t&>(::lightColMan());
    ::manager::LightColMan* const workObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(work));
    for (int32_t i = 0x7F; i >= 0; --i) {  // bgez s1 @0x400C322C
        const int32_t obj =
            ::kernel::_isysCreateObj(static_cast<int32_t>(partition), ::kernel::kGlobalLightObj, 0x170, 0x170,
                                     static_cast<int32_t>(::kernel::name_registry::handleOf(
                                         ::kernel::name_registry::fn::manager::deleteGlobalLightObj)),
                                     0x10);  // @0x400C31E0
        if (obj == 0)
            continue;                                                                  // beq s0,zero @0x400C31EC
        ::manager::GlobalLightClass* const cls = ::manager::GetGlobalLightClass(obj);  // @0x400C31F4
        if (cls != nullptr) {                                                          // beq v0,zero @0x400C3204
            std::memset(cls, 0, 0x150);                                                // @0x400C320C
        }
        ::kernel::isysAddGroupWithLinkParam(
            obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&workObj->globalLightFreeGroup)), 0,
            0);  // @0x400C3220
    }
    for (int32_t i = 0xFF; i >= 0; --i) {  // bgez s1 @0x400C329C
        const int32_t obj =
            ::kernel::_isysCreateObj(static_cast<int32_t>(partition), ::kernel::kGameLightObj, 0x80, 0x80,
                                     static_cast<int32_t>(::kernel::name_registry::handleOf(
                                         ::kernel::name_registry::fn::manager::deleteGameLightObj)),
                                     0x10);  // @0x400C3250
        if (obj == 0)
            continue;                                                              // beq s0,zero @0x400C325C
        ::manager::GameLightClass* const cls = ::manager::GetGameLightClass(obj);  // @0x400C3264
        if (cls != nullptr) {                                                      // beq v0,zero @0x400C3274
            std::memset(cls, 0, 0x60);                                             // @0x400C327C
        }
        ::kernel::isysAddGroupWithLinkParam(
            obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&workObj->gameLightFreeGroup)), 0,
            0);  // @0x400C3290
    }
}

// ==========================================
// Batch: Debug*, Decrease* with Ghidra logic
// ==========================================

// Exact port of DebugSetCollisionWideAreaSearchGroup (PREVIEW MANAGER 0x402A4C88)
// UPGRADED: mods -- DebugSetCollisionWideAreaSearchGroup is hookable
// The cell is sect 6 + 0x6F80; collision_finder_edge_link.h reads it.
inline void DebugSetCollisionWideAreaSearchGroup(int32_t group) {
    AOM_MOD_HOOK(DebugSetCollisionWideAreaSearchGroup, group);
    collisionWideAreaSearchGroup() = group;
}

// Exact port of DecreaseDamageLockTime (RETAIL MANAGER 0x402EDE70)
// UPGRADED: mods -- DecreaseDamageLockTime is hookable
inline void DecreaseDamageLockTime(float dt, int32_t* work) {
    AOM_MOD_HOOK(DecreaseDamageLockTime, dt, work);
    ::manager::DamageClass* const damage =
        ::kernel::ps2mem::ps2ptr<::manager::DamageClass>(reinterpret_cast<std::uintptr_t>(work));
    damage->damageAmount = 0.0f;
    damage->damageType = 0;
    if (damage->damageLock >= 0) {
        float timer = damage->damageLockTime;
        const float zero = damage->damageAmount;
        timer = ::vu0::ps2_fsub(timer, dt);
        damage->damageLockTime = timer;
        if (timer < zero) {
            damage->lastSheetDamage = zero;
            damage->damageLockTime = zero;
            damage->attackParam = zero;
            damage->weaponType = ::manager::kDamageWeaponNone;
            damage->damageLock = -1;
        }
    }
}

// ==========================================
// Batch: Entry*, Exchange*, Exec* with Ghidra logic
// ==========================================

// Exact port of EntryJudgeVolumeClassObjectGroup (PREVIEW MANAGER 0x4026c860):
// UPGRADED: mods -- EntryJudgeVolumeClassObjectGroup is hookable
//   Adds object to volume judge group: if volClass+4 != 0,
//   calls isysAddGroupWithLinkParam (ListAdd) at listBase + groupId*4.
inline bool EntryJudgeVolumeClassObjectGroup(uint8_t* volClass, int32_t groupId, int64_t obj) {
    AOM_MOD_HOOK(EntryJudgeVolumeClassObjectGroup, volClass, groupId, obj);
    int32_t listBase =
        static_cast<int32_t>(reinterpret_cast<const ::manager::JudgeVolumeClass*>(volClass)->objectGroup);
    if (listBase == 0)
        return false;
    isysAddGroupWithLinkParam(obj, listBase + groupId * 4, 0, 0);  // KERNEL ListAdd
    return true;
}

// Exact port of EntryModifiedManager (PREVIEW MANAGER 0x402C1130):
// UPGRADED: mods -- EntryModifiedManager is hookable
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value) {
    AOM_MOD_HOOK(EntryModifiedManager, mgr, value);
    // HOST EQUIVALENT: the binary has NO null check on a0 — with a0 == 0 the PS2 reads the zeroed
    // low arena. On the host that address range is reserved, so the guard stands in for it.
    if (!mgr)
        return 0;
    int32_t idx = mgr[0];   // 40111138 lw t0,0(a3)
    int32_t type = mgr[3];  // 4011113c lw a2,12(a3)
    mgr[0] = idx + 1;       // 40111154 sw v1,0(a3)  (always; delay slot of a plain beq)
    if (type == 2) {
        ::kernel::ps2mem::ps2ptr<int16_t>(static_cast<std::uint32_t>(mgr[4]))[idx] = static_cast<int16_t>(value);
    } else if (type >= 3) {
        if (type == 4) {
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(mgr[4]))[idx] = value;
        }
        // type 3 and any other >=3 except 4: no element store (40111180 b 0x401111b8).
    } else if (type == 1) {
        ::kernel::ps2mem::ps2ptr<int8_t>(static_cast<std::uint32_t>(mgr[4]))[idx] = static_cast<int8_t>(value);
    }
    // type 0 (and any negative): no element store (4011116c b 0x401111b8).

    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(mgr[2]))[value] = 1;

    return idx;  // 40111148 daddu v0,t0,zero
}

// Exact port of ExchangeGeometryPointerCollisionEdgeOtherSideInfo (PREVIEW MANAGER 0x402ACC88):
// UPGRADED: mods -- ExchangeGeometryPointerCollisionEdgeOtherSideInfo is hookable
inline bool ExchangeGeometryPointerCollisionEdgeOtherSideInfo(::manager::GeometryPointer* outInfo,
                                                              const ::manager::GeometryPointer* srcInfo) {
    AOM_MOD_HOOK(ExchangeGeometryPointerCollisionEdgeOtherSideInfo, outInfo, srcInfo);
    // Stack buffer (16 bytes = 4 uint32) receives the other-side edge data
    int32_t otherSide[4] = {0};

    // First call: GetCollisionEdgePointerOtherSideCollisionEdge(otherSide, srcInfo). Returns non-zero when
    // an other-side edge was located.
    if (GetCollisionEdgePointerOtherSideCollisionEdge(otherSide, reinterpret_cast<const int32_t*>(srcInfo)) == 0) {
        // No other side -> verbatim 64-byte copy
        std::memcpy(outInfo, srcInfo, 64);
        return false;
    }

    float scalarFloat = srcInfo->t;
    bool noOtherSide = srcInfo->otherSide == 0;
    MakeGeometryPointerCollisionEdgeInfo(scalarFloat, outInfo,
                                         reinterpret_cast<uint32_t*>(const_cast<int32_t*>(otherSide)), noOtherSide);
    return true;
}
