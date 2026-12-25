// Exact port of initShadowObjResource (PREVIEW MANAGER 0x4027E278)
// UPGRADED: mods -- initShadowObjResource is hookable
inline int32_t initShadowObjResource(const uint32_t* handle) {
    AOM_MOD_HOOK(initShadowObjResource, handle);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle));
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t entry = 0;
    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
        entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    return entry != 0 ? ps2ptr<::manager::ShadowObjDef>(entry)->resourceObj : 0;
}

// Exact port of initClothObjResource (PREVIEW MANAGER 0x4027E3C8)
// UPGRADED: mods -- initClothObjResource is hookable
inline int32_t initClothObjResource(const uint32_t* handle) {
    AOM_MOD_HOOK(initClothObjResource, handle);
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle));
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t entry = 0;
    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
        entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    return entry != 0 ? ps2ptr<::manager::ClothObjDef>(entry)->resourceObj : 0;
}

int64_t CreateLightObj(int64_t partition, int32_t extra, int64_t params);

// Exact port of initLightObj (RETAIL MANAGER 0x402869F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027E988 -- setup block and init info offsets; v0 is CreateLightObj's object
// UPGRADED: mods -- initLightObj is hookable
inline int32_t initLightObj(int32_t pool, const LightObjDef* lightData, const LightObjInitRec* animData) {
    AOM_MOD_HOOK(initLightObj, pool, lightData, animData);
    LightObjCreateParam staging;  // sp+0xB0 (s2)
    std::memset(&staging, 0, 0x7C);
    staging.layout00.name = cell::manager::objNameLight;       // 400cea04 name "ライト"
    staging.layout00.nodeCount = 1;                            // 400cea08
    staging.layout00.focusSkeleton = animData->focusSkeleton;  // 400cea0c
    staging.layout00.cameraEyeDistance =
        *reinterpret_cast<const float*>(&animData->cameraEyeDistance);  // 400cea10 (swc1 f2)
    staging.layout00.ownerObj = animData->ownerObj;
    staging.unused_7C = lightData->unused_04;     // 400cea18
    staging.unused_80[0] = lightData->unused_08;  // 400cea1c (swc1 f3)
    staging.unused_80[1] = lightData->unused_0C;  // 400cea20
    staging.unused_80[2] = lightData->unused_10;  // 400cea24
    staging.unused_80[3] = 0.0f;                  // 400cea28
    staging.unused_90[0] = lightData->unused_14;  // 400cea2c
    staging.unused_90[1] = lightData->unused_18;  // 400cea30
    staging.unused_90[2] = lightData->unused_1C;  // 400cea34
    staging.unused_A0 = lightData->unused_20;     // 400cea38
    staging.unused_A4 = lightData->unused_24;     // 400cea3c
    staging.unused_90[3] = 0.0f;                  // 400cea40
    // Low-4GB arena: params goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_params = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 0xC0, 0x10);
    LightObjCreateParam* const params = reinterpret_cast<LightObjCreateParam*>(s_params);
    std::memcpy(params, &staging, sizeof(LightObjCreateParam));  // 400cea44..74 ld/sd loop
    return static_cast<int32_t>(
        CreateLightObj(static_cast<int64_t>(pool), 0x10,
                       static_cast<int64_t>(reinterpret_cast<uintptr_t>(params))));  // 0x40286AF8
}

void* CreateAmbientLightObj(int allocator, int dataSize, const uint32_t* params);

// Exact port of initAmbientLightObj (RETAIL MANAGER 0x40286E58)
// UPGRADED: mods -- initAmbientLightObj is hookable
inline int32_t initAmbientLightObj(int32_t pool, int32_t sd) {
    AOM_MOD_HOOK(initAmbientLightObj, pool, sd);
    extern int32_t DldSysUndefSymbol;          // *(0x40032F94) DldSysUndefSymbol VALUE
    extern int32_t objectManagerResourceInfo;  // *(0x403106B0) disp/layout group base
    const int32_t refSlot = sd + static_cast<int32_t>(offsetof(AmbientTextureDef, texListRef));
    uint32_t v = ::kernel::ps2mem::ps2ptr<AmbientTextureDef>(static_cast<std::uint32_t>(sd))->texListRef.word,
             br = v & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t c = br ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(refSlot - br)) : 0;
    int32_t b =
        (c && c != DldSysUndefSymbol)
            ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(c))->dataAdrs)
            : 0;
    int32_t cd = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<TexListDef>(static_cast<uint32_t>(b))->texture);  // 400cee4c, no null test
    int32_t p[3] = {cd, ::kernel::ps2mem::ps2ptr<AmbientTextureDef>(static_cast<std::uint32_t>(sd))->tileX,
                    ::kernel::ps2mem::ps2ptr<AmbientTextureDef>(static_cast<std::uint32_t>(sd))->tileY};
    int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        CreateAmbientLightObj(pool, 0x10, reinterpret_cast<const uint32_t*>(p))));  // 400cee7c, a1 = literal 16
    if (obj)
        ::kernel::isysAddGroupWithLinkParam(obj, objectManagerResourceInfo + 0x14, 0, 0);  // 400ceea0
    return obj;
}

inline int32_t initAnimDefSegOneElement(int32_t el);

// Exact port of initAnimDefSeg (PREVIEW MANAGER 0x4027F758)
// UPGRADED: mods -- initAnimDefSeg is hookable
inline void initAnimDefSeg(int32_t seg) {
    AOM_MOD_HOOK(initAnimDefSeg, seg);
    const ::kernel::SheetHeader* const sheet =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(seg));
    int32_t n = static_cast<int32_t>(sheet->count), d = static_cast<int32_t>(sheet->dataAdrs);
    // 400cf778 / 400cf794 both compare the counter against -1, not against 0.
    for (int32_t i = n - 1; i != -1; i--) {
        initAnimDefSegOneElement(d);
        d += 0x74;
    }
}

// Exact port of deleteAnimDefSeg (PREVIEW MANAGER 0x4027F7B8)
// UPGRADED: mods -- deleteAnimDefSeg is hookable
inline void deleteAnimDefSeg(int32_t segment) {
    AOM_MOD_HOOK(deleteAnimDefSeg, segment);
    const ::kernel::SheetHeader* const sheet =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(segment));
    int32_t count = static_cast<int32_t>(sheet->count);
    ScriptAnimationObjDef* element = ::kernel::ps2mem::ps2ptr<ScriptAnimationObjDef>(sheet->dataAdrs);
    // 400cf7d8 / 400cf800 both compare the counter against -1, not against 0.
    for (int32_t i = count - 1; i != -1; i--, ++element) {
        int32_t obj = element->animDefObj;  // 400cf7e8 lw a0,108(s0)
        if (obj != 0) {
            ::kernel::isysRequestDeleteObj(obj);  // 400cf7f4 jal, a0 = obj
            element->animDefObj = 0;
        }
    }
}

// initLwsOriDefSegElement (0x4027A410) -- defined animation/init_lws_ori_def_seg_element.h, which main.cpp's TU parses
// AFTER this fragment.
inline void initLwsOriDefSegElement(uint32_t def);

// Exact port of initLwsOriDefSeg (PREVIEW MANAGER 0x4027F820)
// UPGRADED: mods -- initLwsOriDefSeg is hookable
inline void initLwsOriDefSeg(int32_t segment) {
    AOM_MOD_HOOK(initLwsOriDefSeg, segment);
    const ::kernel::SheetHeader* const sheet =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(segment));
    int32_t count = static_cast<int32_t>(sheet->count);
    int32_t ptr = static_cast<int32_t>(sheet->dataAdrs);
    // 400cf840 / 400cf85c both compare the counter against -1, not against 0.
    for (int32_t i = count - 1; i != -1; i--) {
        initLwsOriDefSegElement(static_cast<uint32_t>(ptr));  // 400cf854 jal
        ptr += 0x18;
    }
}

// Exact port of deleteLwsOriDefSeg (PREVIEW MANAGER 0x4027F880)
// UPGRADED: mods -- deleteLwsOriDefSeg is hookable
inline void deleteLwsOriDefSeg(int32_t segment) {
    AOM_MOD_HOOK(deleteLwsOriDefSeg, segment);
    extern int32_t DldSysUndefSymbol;  // *(0x40032F94) DldSysUndefSymbol VALUE
    const ::kernel::SheetHeader* const sheet =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(segment));
    int32_t count = static_cast<int32_t>(sheet->count);
    ScriptLwsorientObjDef* element = ::kernel::ps2mem::ps2ptr<ScriptLwsorientObjDef>(sheet->dataAdrs);
    // 400cf8b4 / 400cf98c and 400cf958 / 400cf980: both counters are tested against -1.
    for (int32_t i = count - 1; i != -1; i--, ++element) {
        const uint32_t br = element->nodesRef.back();
        int32_t container = br ? *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(&element->nodesRef) - br) : 0;
        const bool hasContainer = container && container != DldSysUndefSymbol;
        const ::kernel::SheetHeader* const containerSheet =
            hasContainer ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(container)) : nullptr;
        LwsOriDefSegNode* node =
            hasContainer ? ::kernel::ps2mem::ps2ptr<LwsOriDefSegNode>(containerSheet->dataAdrs) : nullptr;
        int32_t nodeCount = hasContainer ? static_cast<int32_t>(containerSheet->count) : 0;
        for (int32_t j = nodeCount - 1; j != -1; j--, ++node) {
            int32_t obj = node->defObj;  // 400cf968 lw a0,40(s1)
            if (obj != 0) {
                ::kernel::isysRequestDeleteObj(obj);  // 400cf974 jal, a0 = obj
                node->defObj = 0;
            }
        }
    }
}

// Exact port of deleteAmbientLightObj (PREVIEW MANAGER 0x4027FA90):
// UPGRADED: mods -- deleteAmbientLightObj is hookable
inline void deleteAmbientLightObj() {
    AOM_MOD_HOOK(deleteAmbientLightObj);
}
