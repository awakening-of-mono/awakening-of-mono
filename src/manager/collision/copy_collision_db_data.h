// InitAnimationData (0x4023a1d0): No-op void function — defined in animation/animation_class.h

// Exact port of get_view_angle (PREVIEW MANAGER 0x402dcdf0):
float get_view_angle(const uint8_t* obj);

// Exact port of CopyCollisionEdge (PREVIEW MANAGER 0x402a2a70):
// UPGRADED: mods -- CopyCollisionEdge is hookable
//   Copies 16 bytes (vec4) from src to dst.
inline void CopyCollisionEdge(uint32_t* dst, const uint32_t* src) {
    AOM_MOD_HOOK(CopyCollisionEdge, dst, src);
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

// Exact port of SpriteMenuSetSelectSubMenuId (RETAIL MANAGER 0x40298978)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028ECF0 -- a 0x100 part keeps the value in its entry+0xC,
// any other the sub id in bits 21..30 of layer+0x38
// UPGRADED: mods -- SpriteMenuSetSelectSubMenuId is hookable
inline void SpriteMenuSetSelectSubMenuId(uint8_t* spriteObj, uint32_t subMenuId) {
    AOM_MOD_HOOK(SpriteMenuSetSelectSubMenuId, spriteObj, subMenuId);
    namespace pm = ::kernel::ps2mem;
    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spriteObj));
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(o)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t sel = cls->selectLayer;
    if (sel == -1)
        return;
    const uint32_t layer = cls->layers.addr + static_cast<uint32_t>(sel) * 68u;
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer);
    uint32_t entry = 0;
    for (int32_t i = 0; i < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                 ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const uint32_t e = lay->parts.addr + static_cast<uint32_t>(i) * 28u;
        ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(e);
        const uint32_t rec = pp->partsDef;
        if ((pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->flags & 2u) != 0 &&
            static_cast<int32_t>(pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->selectId) ==
                (static_cast<int32_t>(lay->selectFlags << 11) >> 22)) {
            entry = e;
            break;
        }
    }
    if (entry == 0)
        return;
    if ((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(
             ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->partsDef)
             ->flags &
         0x100u) != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->sliderValue = subMenuId;
        return;
    }
    lay->selectFlags = (lay->selectFlags & ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift)) |
                       ((subMenuId & ::manager::kSpriteSelectSubIdMask) << ::manager::kSpriteSelectSubIdShift);
}

inline void glBlendFunc(int32_t srcFactor, int64_t dstFactor);  // MANAGER 0x402111A8
inline void DebugDispCollisionFinder(int* finder, int64_t mode, uint32_t drawFlag);

// Name invented: not in the binary
inline void debugDispClothElement(int32_t clothMesh) {
    const uintptr_t elem = static_cast<uintptr_t>(static_cast<uint32_t>(clothMesh));
    ::manager::ClothChain* const chain = reinterpret_cast<::manager::ClothChain*>(elem);
    const uintptr_t desc = static_cast<uintptr_t>(static_cast<uint32_t>(chain->clothDef));
    const uintptr_t segs = static_cast<uintptr_t>(static_cast<uint32_t>(chain->strands));
    const int32_t* const nSeg = &reinterpret_cast<const ::manager::ClothChainDef*>(desc)->strandCount;
    const int32_t* const nVert = &reinterpret_cast<const ::manager::ClothChainDef*>(desc)->nodeCount;

    // 40101c28: a0 = elem+16, a1 = 0, a2 = 0 (both zeroed at 40101bfc/40101c0c).
    DebugDispCollisionFinder(reinterpret_cast<int*>(&chain->collisionFinder), 0, 0);

    glEnable(3);                   // 40101c30
    glEnable(7);                   // 40101c38
    glLoadMatrixf(::UnitMatrix);   // 40101c44, LO16 UnitMatrix at 0x402B1C48
    ::kernel::iosDlPushLayer(23);  // 40101c4c
    glBegin(8);                    // 40101c54
    glBlendFunc(5, 1);             // 40101c60
    glEnd();                       // 40101c68

    // 40101c70..40101c8c -- see the ULP note above; f12 is `mtc1 zero`, i.e. 0.0f.
    glColor4f(0.0f, 0x1.999998p-3f, 0x1.999998p-3f, 1.0f);

    // === PASS 1, 40101c90..40101d14: one prim-5 strip per segment PAIR, zig-zagging between
    // segment i and segment i+1 -- hence the `- 1` on the outer bound and the two glVertex3fv
    // per step (s5 = seg, s4 = seg+24).
    {
        uintptr_t seg = segs;                                 // 40101ca0 daddu s2,s7,zero
        for (int32_t i = 0; i < *nSeg - 1; ++i, seg += 24) {  // 40101c98 / 40101d0c
            glBegin(5);                                       // 40101cac
            for (int32_t j = 0; j < *nVert; ++j) {            // 40101cb8 / 40101cf0
                const int32_t off = j * 16;                   // 40101cd0 sll s0,s1,4
                glVertex3fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(  // 40101cd8
                    static_cast<uintptr_t>(
                        static_cast<uint32_t>(reinterpret_cast<const ::manager::ClothStrand*>(seg)->curPositions)) +
                    off)));
                glVertex3fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(  // 40101ce4
                    static_cast<uintptr_t>(
                        static_cast<uint32_t>(reinterpret_cast<const ::manager::ClothStrand*>(seg)[1].curPositions)) +
                    off)));
            }
            glEnd();  // 40101cfc
        }
    }

    // === PASS 2, 40101d18..40101d9c: one prim-2 loop per segment, over that segment's verts.
    glColor4f(0.5f, 0.5f, 0.5f, 1.0f);  // 40101d30
    {
        uintptr_t seg = segs;                             // 40101d44 daddu s2,s7,zero
        for (int32_t i = 0; i < *nSeg; ++i, seg += 24) {  // 40101d3c / 40101d94
            glBegin(2);                                   // 40101d4c
            for (int32_t j = 0; j < *nVert; ++j) {        // 40101d58 / 40101d7c
                glVertex3fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(  // 40101d70
                    static_cast<uintptr_t>(
                        static_cast<uint32_t>(reinterpret_cast<const ::manager::ClothStrand*>(seg)->curPositions)) +
                    j * 16)));
            }
            glEnd();  // 40101d88
        }
    }

    // === PASS 3, 40101da0..40101e04: the transposed sweep -- one prim-2 loop per VERTEX index,
    // walking the same vertex slot across every segment (stride 24 through the +16 pointers).
    for (int32_t j = 0; j < *nVert; ++j) {                                                 // 40101da4 / 40101dfc
        glBegin(2);                                                                        // 40101db0
        const int32_t off = j * 16;                                                        // 40101dc4 sll s2,s1,4
        uintptr_t segPtr = segs + 16;                                                      // 40101dc8 addiu s0,s7,16
        for (int32_t i = 0; i < *nSeg; ++i, segPtr += 24) {                                // 40101dbc / 40101de4
            glVertex3fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(  // 40101dd8
                static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(segPtr)) + off)));
        }
        glEnd();  // 40101df0
    }

    ::kernel::iosDlPopLayer();  // 40101e2c  j 0x400128d0 TAIL CALL
}
