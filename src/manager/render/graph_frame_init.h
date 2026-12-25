inline void texReset(int32_t animatePalettes, float deltaTime);  // 0x4022cc60

// Exact port of graphFrameInit (RETAIL MANAGER 0x40214A60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40213C30 -- also accumulates the delta into 0x4031EE94
// UPGRADED: mods -- graphFrameInit is hookable
inline void graphFrameInit(float frameDelta) {
    AOM_MOD_HOOK(graphFrameInit, frameDelta);
    if (::graphReady() == 0)
        return;

    effectReset();  // 0x4020d130

    // Both stores retire before texReset: the second is its jal's delay slot (40214ab0).
    graphFrameDelta() = frameDelta;                // 40214aa4
    ::manager::genv()->elapsedTime += frameDelta;  // 40214aa0-ab0

    texReset(1, frameDelta);  // 0x4022cc60 — a0 = 1 (gate), f12 = the delta
    glReset();                // 0x40212310
    windowSetMouseStatus();   // 0x402cc488
    resetMicroCodeManager();  // 0x402902c0

    // PC host glue (no counterpart instruction in the PS2 body): replaces the GS
    // viewport/ortho projection registers the PS2 programs per frame.
    getSpriteBackend().beginFrame();

    // 0x40063c8c..0x40063ce0 — per-layer display-list setup.  The test lives at the BOTTOM
    // of the loop (0x40063ccc), so iosDlGetLayerNum is re-read on every pass.
    for (int32_t i = 0; i < ::kernel::iosDlGetLayerNum(); ++i) {  // 0x400132d8
        ::kernel::iosDlPushLayer(i);                              // 0x40013220
        (void)::kernel::iosDlChainTailCurrent(                    // 0x40012e98
            ::kernel::iosDlGetWorkBufId() * 0xb0 +
            static_cast<std::int32_t>(cell::manager::graphLayerInitPackets));  // 0x40013148
        ::kernel::iosDlPopLayer();                                             // 0x400128d0
    }
}

// Exact port of getFullScreenEffect (PREVIEW MANAGER 0x40213e00):
// UPGRADED: mods -- getFullScreenEffect is hookable
inline int32_t* getFullScreenEffect() {
    AOM_MOD_HOOK(getFullScreenEffect);
    return &fullScreenEffect();  // LO16 sect 6 + 0x58B4
}

// Exact port of getFBOfsU (PREVIEW MANAGER 0x40213e10):
// UPGRADED: mods -- getFBOfsU is hookable
inline int32_t* getFBOfsU() {
    AOM_MOD_HOOK(getFBOfsU);
    return FBOfs();  // LO16 sect 6 + 0x58C0
}

// Exact port of getFBOfsV (PREVIEW MANAGER 0x40213e20):
// UPGRADED: mods -- getFBOfsV is hookable
inline int32_t* getFBOfsV() {
    AOM_MOD_HOOK(getFBOfsV);
    return &FBOfs()[1];  // LO16 sect 6 + 0x58C4
}

// Exact port of getFBOfsX (PREVIEW MANAGER 0x40213e30):
// UPGRADED: mods -- getFBOfsX is hookable
inline int32_t* getFBOfsX() {
    AOM_MOD_HOOK(getFBOfsX);
    return &FBOfs()[2];  // LO16 sect 6 + 0x58C8
}

// Exact port of getFBOfsY (PREVIEW MANAGER 0x40213e40):
// UPGRADED: mods -- getFBOfsY is hookable
inline int32_t* getFBOfsY() {
    AOM_MOD_HOOK(getFBOfsY);
    return &FBOfs()[3];  // LO16 sect 6 + 0x58CC
}

void effectSet();
void bgBegin();
void shadowReset();
void refractionBegin(float);
void reflectionBegin(float);
void depthOfField();
void bossDeathEffectBegin(float);

// Exact port of graphFsEffectReset (RETAIL MANAGER 0x40214B40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40213D00 -- waterRefractionBegin runs between shadowReset and refractionBegin
// UPGRADED: mods -- graphFsEffectReset is hookable
inline void graphFsEffectReset() {
    AOM_MOD_HOOK(graphFsEffectReset);
    if (::graphReady() == 0)
        return;  // not ready

    effectSet();  // 40063d18 jal 0x4020ced0 (reloc name effectSet)

    if (fullScreenEffect() == 0 || fullScreenEffectLock() != 0)
        return;

    // Full-screen-effect passes (effect-enabled and not locked). Host models; the GS
    // post-FX bodies are host-deferred (return 0) pending the bgfx render-target work.
    bgBegin();
    shadowReset();
    ::waterRefractionBegin(graphFrameDelta());  // 40214b8c; global scope in sprite/sprite_object.h
    // 40063d4c `jal 0x4021fa20` with `c60c0000 lwc1 f12,0(s0)` in the delay slot, s0 built
    // at 40063d40/48 as lui 0x4031 + addiu -2896 = 0x4030F4B0.
    refractionBegin(graphFrameDelta());
    // 40063d54 `jal 0x4021e6f8` with `c60c0000 lwc1 f12,0(s0)` in the delay slot, s0 built
    // at 40063d40/48 as lui 0x4031 + addiu -2896 = 0x4030F4B0.
    reflectionBegin(graphFrameDelta());
    depthOfField();  // 40063d5c, nop delay slot
    bossDeathEffectBegin(graphFrameDelta());
}

int32_t vramCreateBlock(int32_t idArg, int32_t type, int32_t base, int32_t size);

extern "C" void memprintf(const char* fmt, ...);

// Exact port of vramInit (RETAIL MANAGER 0x402312B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022D9C0 -- the cells move to 0x4031F9F8 and the node array grows to 384 nodes (0x3000 bytes)
// UPGRADED: mods -- vramInit is hookable
inline void vramInit() {
    AOM_MOD_HOOK(vramInit);
    vramBlockListHead() = 0;
    vramFreeNodeHead() = 0;   // free-list head
    vramFreeNodeCount() = 0;  // element count

    void* block = ::kernel::iosMallocAlign(::kernel::rootPtn, 0x3000, 4);
    vramNodeBlock() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block));

    VramNode* const base = static_cast<VramNode*>(block);
    for (int32_t i = 0; i < 384; ++i) {
        // 0x4007da14/1c: clobbers base+0/+4 every iteration (matches the binary).
        base->prev.addr = 0;
        base->next.addr = 0;

        VramNode* elem = base + i;
        uint32_t head = vramFreeNodeHead();
        if (head != 0) {
            ::kernel::ps2mem::ps2ptr<VramNode>(head)->prev.addr =
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(elem));
        }
        elem->prev.addr = 0;
        elem->next.addr = head;
        vramFreeNodeHead() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(elem));
        vramFreeNodeCount() += 1;
    }

    memprintf(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::strVramInit)));
}

void modelInit(int32_t layerCount);

void shadowInit();

void texInit(int32_t layerCount);

void windowInit();

void zFogInit();

inline void graphInitAllLayer(int32_t (*gl)(), void (*sl)(int32_t), int32_t (*gi)(), void (*id)(int32_t),
                              void (*fl)()) {
    for (int32_t i = 0; gl() > i; i++) {
        sl(i);
        id(gi() * 0xb0 + 0x58d0);
        fl();
    }
}

// Exact port of graphInitLayer (PREVIEW MANAGER 0x40213E50)
// UPGRADED: mods -- graphInitLayer is hookable
inline void graphInitLayer(int32_t layerNo) {
    AOM_MOD_HOOK(graphInitLayer, layerNo);
    ::kernel::iosDlPushLayer(layerNo);      // 0x40013220
    (void)::kernel::iosDlChainTailCurrent(  // 0x40012e98
        ::kernel::iosDlGetWorkBufId() * 0xb0 +
        static_cast<std::int32_t>(cell::manager::graphLayerInitPackets));  // 0x40013148
    ::kernel::iosDlPopLayer();                                             // 0x400128d0 (tail call)
}

// Exact port of LockFullScreenEffect (PREVIEW MANAGER 0x40213B50) and UnlockFullScreenEffect
// UPGRADED: mods -- LockFullScreenEffect is hookable
inline void LockFullScreenEffect() {
    AOM_MOD_HOOK(LockFullScreenEffect);
    fullScreenEffectLock() = 1;  // 40213b54/5c
}

// Exact port of UnlockFullScreenEffect (PREVIEW MANAGER 0x40213B60):
// UPGRADED: mods -- UnlockFullScreenEffect is hookable
inline void UnlockFullScreenEffect() {
    AOM_MOD_HOOK(UnlockFullScreenEffect);
    fullScreenEffectLock() = 0;  // 40213b68
}

// Exact port of getMBlur (PREVIEW MANAGER 0x40213C00):
// UPGRADED: mods -- getMBlur is hookable
inline int32_t* getMBlur() {
    AOM_MOD_HOOK(getMBlur);
    return &mBlur();  // LO16 sect 6 + 0x58AC
}

// Exact port of getBrightness (PREVIEW MANAGER 0x40213C20)
// UPGRADED: mods -- getBrightness is hookable
inline void* getBrightness() {
    AOM_MOD_HOOK(getBrightness);
    return reinterpret_cast<void*>(&::brightness());
}
