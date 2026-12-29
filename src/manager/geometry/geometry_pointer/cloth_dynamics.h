#include "../../animation/net_mirror_backend.h"
#include "../../../kernel/math/ios_math_constants.h"
#include "../../../debug/debug_hooks_backend.h"
#include "../layout_class_struct.h"
// Exact port of ClothForceDrive (PREVIEW MANAGER 0x402B1010)
// Name invented: not in the binary
// UPGRADED: mods -- ClothForceDrive is hookable
inline void ClothForceDrive(float dt, uint8_t* chainRaw, const ::manager::LayoutClass* lc, int32_t flag) {
    AOM_MOD_HOOK(ClothForceDrive, dt, chainRaw, lc, flag);
    using namespace vu0;
    ::manager::ClothChain* const chainP = reinterpret_cast<::manager::ClothChain*>(chainRaw);
    int32_t def = chainP->clothDef;
    auto* defP = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<std::uint32_t>(def));
    int32_t rows = defP->strandCount;
    int32_t cols = defP->nodeCount;
    float damping = defP->damping;

    // Velocity-blend coefficient = (1-damping)*dt (halved when flag==0).
    float keepFactor = ::vu0::ps2_fsub(1.0f, damping);
    if (flag == 0)
        keepFactor = ::vu0::ps2_fmul(keepFactor, 0.5f);
    float dampDt = ::vu0::ps2_fmul(keepFactor, dt);

    ::manager::GeoDynamics* const windP = lc->geoDynamics.get();
    float windCoef = defP->windScale;
    float turbScale = ::vu0::ps2_fmul(::vu0::ps2_fmul(windP->windSpeedAgainstVelocity, windCoef), 0.29999998f);

    // Gravity (Y only). flag==0 -> no gravity; else dt*-14.7*gravityCoef.
    float gravity = (flag == 0) ? 0.0f : ::vu0::ps2_fmul(::vu0::ps2_fmul(dt, -14.699999f), defP->gravityScale);

    // vf2 = wind vector (wind+0x70) scaled by windCoef; vf3..vf6 broadcasts.
    vec4f windForce = load(windP->wind);
    windForce = vmulbc_xyz_x(windForce, qmtc2(windCoef));  // xyz *= windCoef, w kept

    // --- PASS 1: force integration per node ---
    int32_t strandRec = chainP->strands;
    if (rows != 0) {
        int32_t r = rows - 1;
        do {
            auto* srP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(strandRec));
            auto* pCur = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->curPositions));
            auto* pPrev = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->prevPositions));
            if (cols - 1 != -1) {
                auto* pVel = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->velocities));
                int32_t c = cols - 1;
                do {
                    vec4f vel = load(pVel);
                    vec4f prev = load(pPrev);
                    vel.y = ::vu0::ps2_fadd(vel.y, gravity);  // vaddbc.y.x
                    vel = vadd_xyz(vel, windForce);
                    // vrnext turbulence: 3 LFSR advances -> (2*(n-1)-1)*turbScale in [-t,t)
                    float nx = vrnext(), ny = vrnext(), nz = vrnext();
                    vec4f turb = vsub(vec4f{nx, ny, nz, 0.0f}, qmtc2(1.0f));
                    turb = vsub(vadd(turb, turb), qmtc2(1.0f));
                    vel = vadd_xyz(vel, vmulbc_xyz_x(turb, qmtc2(turbScale)));
                    prev = vadd_xyz(prev, vmulbc_xyz_x(vel, qmtc2(dampDt)));
                    store(pVel, vel);
                    store(pCur, prev);
                    pCur += 0x10;
                    pPrev += 0x10;
                    pVel += 0x10;
                    --c;
                } while (c != -1);
            }
            strandRec += 0x18;
            --r;
        } while (r != -1);
    }

    // --- PASS 2: skin-anchored spring pull ---
    // springScale = (flag?stiff:stiff*0.5) * (dt*27); springK = def+0xC.
    float stiff = defP->pullDecay;
    float dt27 = ::vu0::ps2_fmul(dt, 26.999998f);
    float springScale = ::vu0::ps2_fmul((flag == 0) ? ::vu0::ps2_fmul(stiff, 0.5f) : stiff, dt27);
    float springK = defP->pullScale;
    int32_t rowTable = defP->strandAnchorTable;
    strandRec = chainP->strands;
    if (rows != 0) {
        int32_t r = rows - 1;
        do {
            auto* srP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(strandRec));
            auto* rtP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(rowTable));
            auto* curArray = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->curPositions));

            // Two inlined copies of one skinning sum: over `count` anchors of boneMatrix[idx]*weightVec.
            // list2 (far anchor) -> pointA (scratch); list1 -> node[0] (pinned root).
            vec4f pointA;
            {
                auto* pal = reinterpret_cast<uint8_t*>(
                    static_cast<uintptr_t>(static_cast<const int32_t>(lc->nodeMatrices4.addr)));  // 401011BC
                int32_t count = rtP->pullAnchorCount;
                auto* a =
                    ::kernel::ps2mem::ps2ptr<::manager::ClothAnchor>(static_cast<std::uint32_t>(rtP->pullAnchors));
                auto* m = pal + a->node * 0x40;
                pointA =
                    mat4_mul_vec4(load(m), load(m + 0x10), load(m + 0x20), load(m + 0x30), load(a->weightedLocalPos));
                if (count != 1) {
                    int32_t rem = count - 2;
                    if (rem != -1) {
                        ++a;
                        do {
                            m = pal + a->node * 0x40;
                            pointA = vadd(pointA, mat4_mul_vec4(load(m), load(m + 0x10), load(m + 0x20), load(m + 0x30),
                                                                load(a->weightedLocalPos)));
                            --rem;
                            ++a;
                        } while (rem != -1);
                    }
                }
            }
            {
                auto* pal = reinterpret_cast<uint8_t*>(
                    static_cast<uintptr_t>(static_cast<const int32_t>(lc->nodeMatrices4.addr)));  // 40101264
                int32_t count = rtP->rootAnchorCount;
                auto* a =
                    ::kernel::ps2mem::ps2ptr<::manager::ClothAnchor>(static_cast<std::uint32_t>(rtP->rootAnchors));
                auto* m = pal + a->node * 0x40;
                vec4f anchorB =
                    mat4_mul_vec4(load(m), load(m + 0x10), load(m + 0x20), load(m + 0x30), load(a->weightedLocalPos));
                if (count != 1) {
                    int32_t rem = count - 2;
                    if (rem != -1) {
                        ++a;
                        do {
                            m = pal + a->node * 0x40;
                            anchorB = vadd(anchorB, mat4_mul_vec4(load(m), load(m + 0x10), load(m + 0x20),
                                                                  load(m + 0x30), load(a->weightedLocalPos)));
                            --rem;
                            ++a;
                        } while (rem != -1);
                    }
                }
                store(curArray, anchorB);
            }

            // pull = (pointA - node[0]) * springK, propagated down the strand.
            vec4f pull = vsub(pointA, load(curArray));
            pull = vmulbc_xyz_x(pull, qmtc2(springK));
            if (cols - 2 != -1) {
                auto* node = curArray + 0x10;  // start at node[1]
                int32_t n = cols - 2;
                do {
                    vec4f p = load(node);
                    pull = vmulbc_xyz_x(pull, qmtc2(springScale));  // geometric decay
                    p = vadd_xyz(p, pull);
                    store(node, p);
                    --n;
                    node += 0x10;
                } while (n != -1);
            }
            strandRec += 0x18;
            rowTable += 0x24;
            --r;
        } while (r != -1);
    }
}

// Exact port of ClothChainConstraintSolve (PREVIEW MANAGER 0x402B1370)
// Name invented: not in the binary
// UPGRADED: mods -- ClothChainConstraintSolve is hookable
inline void ClothChainConstraintSolve(uint8_t* chainRaw) {
    AOM_MOD_HOOK(ClothChainConstraintSolve, chainRaw);
    using namespace vu0;
    ::manager::ClothChain* const chainP = reinterpret_cast<::manager::ClothChain*>(chainRaw);
    int32_t def = chainP->clothDef;
    auto* defP = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<std::uint32_t>(def));
    int32_t rowTable = defP->strandAnchorTable;
    auto* rtP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(rowTable));
    float restLen = rtP->segmentLength;
    float invRestLen = rtP->invSegmentLength;
    int32_t rows = defP->strandCount;
    int32_t strandRec = chainP->strands;

    int32_t r = rows - 1;
    if (r == -1)
        return;
    do {
        auto* srP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(strandRec));
        int32_t cols = defP->nodeCount;
        auto* cur = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->curPositions));
        int32_t j = 1;
        if (1 < cols) {
            do {
                auto* next = cur + 0x10;
                vec4f result;
                // --- primary edge constraint (cur -> next), clamp to restLen ---
                {
                    vec4f d = vsub(load(next), load(cur));
                    float invLen = vrsqrt(1.0f, dot3(d, d));
                    if (invLen < invRestLen) {  // length > restLen
                        result = vadd_xyz(load(cur), vmulbc_xyz_x(d, qmtc2(::vu0::ps2_fmul(restLen, invLen))));
                    } else {
                        result = load(next);  // unchanged
                    }
                }
                cols = defP->nodeCount;
                // --- secondary correction (peek at node j+1), only if j < cols-1 ---
                if (j < cols - 1) {
                    vec4f d2 = vsub(load(cur + 0x20), result);
                    float ls2 = dot3(d2, d2);
                    if (::vu0::ps2_fmul(restLen, restLen) < ls2) {
                        float len2 = ::vu0::ps2_sqrt(ls2);
                        float f = ::vu0::ps2_fsub(1.0f, ::vu0::ps2_div(::vu0::ps2_fsub(len2, restLen), len2));
                        float scale = ::vu0::ps2_fsub(1.0f, ::vu0::ps2_fmul(f, f));
                        result = vadd_xyz(result, vmulbc_x(d2, qmtc2(scale)));
                        // re-clamp the primary edge with the updated result
                        vec4f d = vsub(result, load(cur));
                        float invLen = vrsqrt(1.0f, dot3(d, d));
                        if (invLen < invRestLen)
                            result = vadd_xyz(load(cur), vmulbc_xyz_x(d, qmtc2(::vu0::ps2_fmul(restLen, invLen))));
                    }
                }
                store(next, result);
                ++j;
                cols = defP->nodeCount;
                cur = next;
            } while (j < cols);
        }
        strandRec += 0x18;
        --r;
    } while (r != -1);
}

// clothmath_doubleTensionMove is defined later in this file; ClothConstraintSolve calls it.
inline void clothmath_doubleTensionMove(float* pos1, const float* pos2, const float* anchor, float thresholdSq,
                                        float strength, float minDist);

// Exact port of ClothConstraintSolve (RETAIL MANAGER 0x402BEA00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B1718 -- the chain fixed flag at +0x70 is a signed byte
// UPGRADED: mods -- ClothConstraintSolve is hookable
inline void ClothConstraintSolve(uint8_t* chainRaw, const uint8_t* lc) {
    AOM_MOD_HOOK(ClothConstraintSolve, chainRaw, lc);
    using namespace vu0;
    ::manager::ClothChain* const chainP = reinterpret_cast<::manager::ClothChain*>(chainRaw);
    // a1 (the layout class) reaches 0x402B1370 only as its a1, which `lw a1,8(t5)` overwrites unread.
    int32_t def = chainP->clothDef;
    auto* defP = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<std::uint32_t>(def));
    int16_t type = defP->chainType;

    if (type == 0 || type != 1) {
        // --- GRID branch: one-pass edge-length clamp ---
        int32_t rows = defP->strandCount;
        int32_t cols = defP->nodeCount;
        int32_t rowTable = defP->strandAnchorTable;
        auto* rtP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(rowTable));
        float invRestLen = rtP->invSegmentLength;
        float restLen = rtP->segmentLength;
        int32_t strandRec = chainP->strands;
        int32_t r = rows - 1;
        while (r != -1) {
            auto* srP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(strandRec));
            auto* cur = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->curPositions));
            for (int32_t e = cols - 2; e != -1; --e) {
                auto* next = cur + 0x10;
                vec4f d = vsub(load(next), load(cur));
                float invLen = vrsqrt(1.0f, dot3(d, d));
                if (invLen < invRestLen)  // length > restLen
                    store(next, vadd_xyz(load(cur), vmulbc_xyz_x(d, qmtc2(::vu0::ps2_fmul(restLen, invLen)))));
                cur = next;
            }
            strandRec += 0x18;
            --r;
        }
    } else if (static_cast<int8_t>(chainP->leafFixed) == 0) {
        // type-1, no children -> chain sub-solve
        ClothChainConstraintSolve(chainRaw);
    } else {
        // --- type-1 WITH children: pin tail + forward/backward double-tension ---
        int32_t cols = defP->nodeCount;
        int32_t strandRec = chainP->strands;
        int32_t rowTable = defP->strandAnchorTable;
        auto* srP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(strandRec));
        auto* rtP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(rowTable));
        float restLen = rtP->segmentLength;
        float invRestLen = rtP->invSegmentLength;
        int32_t curArray = srP->curPositions;
        // pin tail node[cols-1] to the geometry pointer at chain+0x30
        GetGeometryPointerPosition(reinterpret_cast<float*>(static_cast<uintptr_t>(curArray + (cols - 1) * 0x10)),
                                   &chainP->leafFixGeometryPointer);
        curArray = srP->curPositions;
        float restLenSq = ::vu0::ps2_fmul(restLen, restLen);  // 40101864 mul.s
        // forward pass: node[i] pulled by node[i+1] toward node[i-1], i=1..cols-2
        if (cols - 3 != -1) {
            uintptr_t node = static_cast<uintptr_t>(curArray) + 0x10;
            int32_t i = cols - 3;
            do {
                --i;
                clothmath_doubleTensionMove(reinterpret_cast<float*>(node), reinterpret_cast<float*>(node + 0x10),
                                            reinterpret_cast<float*>(node - 0x10), restLenSq, restLen, invRestLen);
                node += 0x10;
            } while (i != -1);
            curArray = srP->curPositions;
        }
        // backward pass: node[i] pulled by node[i-1] toward node[i+1], i=cols-2..1
        if (cols - 2 != 0) {
            uintptr_t node = static_cast<uintptr_t>(curArray) + static_cast<uintptr_t>((cols - 2) * 0x10);
            int32_t i = cols - 3;
            do {
                --i;
                clothmath_doubleTensionMove(reinterpret_cast<float*>(node), reinterpret_cast<float*>(node - 0x10),
                                            reinterpret_cast<float*>(node + 0x10), restLenSq, restLen, invRestLen);
                node -= 0x10;
            } while (i != -1);
        }
    }
}

// Exact port of ClothVelocityIntegrate (RETAIL MANAGER 0x402BE7E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B1568 -- a fixed chain (+0x70) writes the first segment length over the rest length into the first child layout class +0x98
// UPGRADED: mods -- ClothVelocityIntegrate is hookable
// coef is f13 (`mfc1 t2,f13` at 0x40101590). Both callers also load f12 = dt and a1 = lc; the body reads neither.
inline void ClothVelocityIntegrate(float coef, uint8_t* chainRaw) {
    AOM_MOD_HOOK(ClothVelocityIntegrate, coef, chainRaw);
    using namespace vu0;
    ::manager::ClothChain* const chainP = reinterpret_cast<::manager::ClothChain*>(chainRaw);
    int32_t def = chainP->clothDef;
    auto* defP = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<std::uint32_t>(def));
    int32_t strandRec = chainP->strands;
    int32_t rows = defP->strandCount;
    int32_t cols = defP->nodeCount;

    // --- PART 1: velocity = (cur - prev) * coef, w = 0 ---
    int32_t r = rows - 1;
    while (r != -1) {
        auto* srP = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(strandRec));
        auto* cur = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->curPositions));
        auto* prev = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->prevPositions));
        if (cols - 1 != -1) {
            auto* vel = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(srP->velocities));
            int32_t c = cols - 1;
            do {
                const vec4f a = load(cur);
                vec4f v = vmulbc_xyz_x(vmove_xyz(a, vsub(a, load(prev))), qmtc2(coef));  // vsub.xyz; vmulbc.xyz.x
                v.w = 0.0f;                                                              // sw zero,12(v0)
                store(vel, v);
                cur += 0x10;
                prev += 0x10;
                vel += 0x10;
                --c;
            } while (c != -1);
        }
        strandRec += 0x18;
        --r;
    }

    // --- PART 2: type-1 child-object orientation drive ---
    int16_t type = defP->chainType;
    if (type != 0 && type == 1) {
        int8_t fixedLeaf = static_cast<int8_t>(chainP->leafFixed);
        int32_t node = ::kernel::isysGroupForFirst(
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&chainP->childGroup))));
        auto* srP0 = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(chainP->strands));
        int32_t curArray = srP0->curPositions;
        int32_t lastChild = 0;
        if (node != 0) {
            uintptr_t curNode = static_cast<uintptr_t>(static_cast<uint32_t>(curArray));
            lastChild = node;
            do {
                int32_t childObj = lastChild;
                uintptr_t nextNode = curNode + 0x10;
                uint8_t* lc = reinterpret_cast<uint8_t*>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childObj))));
                ::manager::LayoutClass* const lcP = reinterpret_cast<::manager::LayoutClass*>(lc);
                vec4f a = load(reinterpret_cast<const void*>(curNode));   // node[i]
                vec4f b = load(reinterpret_cast<const void*>(nextNode));  // node[i+1]
                const vec4f d = vmove_xyz(a, vsub(a, b));                 // vsub.xyz
                if (fixedLeaf != 0) {
                    fixedLeaf = 0;
                    const float restLen = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(
                                              static_cast<std::uint32_t>(defP->strandAnchorTable))
                                              ->segmentLength;
                    lcP->scale[2] = ps2_div(vsqrt(dot3(d, d)), restLen);
                }
                float dir[4];
                store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));  // vrsqrt Q,vf0w,vf7w; vmulq.xyz
                int32_t quatPtr = static_cast<int32_t>(lcP->quatPtr.addr);
                kernel::GetQuaternionByAxisDirZY(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(quatPtr)), dir,
                                                 ::ZUnitVector);
                int32_t worldPosPtr = static_cast<int32_t>(lcP->posPtr.addr);
                curNode = nextNode;  // advance node[i] = node[i+1]
                store(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(worldPosPtr)), a);
                UpdateLayoutClassSimpleGeometry(lc, 0.0f);
                // [AOM_DIAG_FRINGE] child-drive trace: does the sim place the fringe children,
                // where (node pos + posMtx row3), and do they carry a matBlock (lc+0x144)?
                if (AOM_DBG_ON(DiagFringe)) {
                    static int s_fd = 0;
                    if (s_fd++ < 45) {
                        auto RfF = [](uint32_t adr) -> float {
                            return *::kernel::ps2mem::ps2ptr<volatile float>(static_cast<std::uint32_t>(adr));
                        };
                        auto RuF = [](uint32_t adr) -> uint32_t {
                            return *::kernel::ps2mem::ps2ptr<volatile uint32_t>(static_cast<std::uint32_t>(adr));
                        };
                        // r2 = the world matrix Z-axis (mesh local +Z direction in world).
                        // fringe.nmo extends -Z, so the mesh points along -r2. If r2.y<0 (Z down)
                        // the mesh -Z points UP = upside-down; if r2.y>0 (Z up) it hangs DOWN.
                        auto zx = [&](uint32_t m) { return m >= 0x10000u ? (double)RfF(m + 0x20) : 0.0; };
                        auto zy = [&](uint32_t m) { return m >= 0x10000u ? (double)RfF(m + 0x24) : 0.0; };
                        auto zz = [&](uint32_t m) { return m >= 0x10000u ? (double)RfF(m + 0x28) : 0.0; };
                        uint32_t m15c = ::kernel::ps2mem::ps2ptr<volatile ::manager::LayoutClass>(
                                            static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(lc)))
                                            ->nodeMatrices4.addr;  // WORLD mats (modelDisp reads this)
                        uint32_t q13c = ::kernel::ps2mem::ps2ptr<volatile ::manager::LayoutClass>(
                                            static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(lc)))
                                            ->quatPtr.addr;  // the quat GetQuaternionByAxisDirZY wrote
                        AOM_DBG_ERR("[fringe-drive] child=0x%08x node0=(%.3f,%.3f,%.3f) node1=(%.3f,%.3f,%.3f) "
                                    "dir=(%.3f,%.3f,%.3f) quat=(%.3f,%.3f,%.3f,%.3f) m15c_Zaxis(r2)=(%.3f,%.3f,%.3f)\n",
                                    static_cast<unsigned>(childObj), (double)a.x, (double)a.y, (double)a.z, (double)b.x,
                                    (double)b.y, (double)b.z, (double)dir[0], (double)dir[1], (double)dir[2],
                                    q13c >= 0x10000u ? (double)RfF(q13c + 0) : 0.0,
                                    q13c >= 0x10000u ? (double)RfF(q13c + 4) : 0.0,
                                    q13c >= 0x10000u ? (double)RfF(q13c + 8) : 0.0,
                                    q13c >= 0x10000u ? (double)RfF(q13c + 12) : 0.0, zx(m15c), zy(m15c), zz(m15c));
                    }
                }
                node = ::kernel::isysGroupForNext(node);
                if (node != 0)
                    lastChild = node;  // host isys: node IS the child object
            } while (node != 0);
        }
        if (lastChild != 0)
            ::kernel::isysGroupForExit(lastChild);
    }
}

extern "C" int32_t aomcc_cloth_execChainCallback(uint32_t ps2CodeWord, uint8_t* chain,
                                                 int32_t a1);  // link_bridges.h

extern "C" bool aomcc_cloth_legCollidersOn();                                 // link_bridges.h
extern "C" void aomcc_cloth_legColliders(uint8_t* chain, const uint8_t* lc);  // link_bridges.h
extern "C" void aomcc_cloth_carry(uint8_t* chain, const uint8_t* lc);         // link_bridges.h

// Exact port of GetClothDynamics (RETAIL MANAGER 0x402BEC10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B1928 -- cloth def table lc+0x180; custom simulation and chain callback at work +0x14/+0x10
// UPGRADED: player_character -- a tagged grid (the converted skirt) is carried with the pelvis and pushed out of the player's hips and legs
// UPGRADED: online -- the cloth of another player whom this machine's camera does not see stands still
// UPGRADED: mods -- GetClothDynamics is hookable
int32_t GetClothDynamics(int32_t objHandle, float dt, float param2, int32_t targetParam = 0, int32_t flagParam = 0) {
    AOM_MOD_HOOK(GetClothDynamics, objHandle, dt, param2, targetParam, flagParam);
    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    uint8_t* lc = reinterpret_cast<uint8_t*>(lcObj);
    // clothData (lc+0x180) gates the whole subsystem; chain data lives in the work hdr.
    int32_t clothData = static_cast<int32_t>(lcObj->clothDefs.addr);
    if (clothData == 0)
        return 0;
    if (::gamecore::aom_netUnseen(static_cast<std::uint32_t>(objHandle)))
        return 1;

    ::manager::ClothWork* const workPObj = lcObj->clothWork.get();

    if (AOM_DBG_ON(DiagCloth)) {
        static int s_gcd = 0;
        if (s_gcd < 60) {
            ++s_gcd;
            AOM_DBG_ERR("[cloth-dyn] obj=0x%08x dt=%.4f p2=%.3f tgt=%d custom=0x%08x\n",
                        static_cast<unsigned>(static_cast<uint32_t>(objHandle)), dt, param2, targetParam,
                        static_cast<unsigned>(workPObj->customExecFunc));
        }
    }
    uint32_t customFunc = workPObj->customExecFunc;
    if (customFunc != 0 && aomcc_cloth_execCustomSim(customFunc, objHandle, dt, param2, targetParam, flagParam)) {
        return 1;
    }

    uint8_t* chainBase = ::kernel::ps2mem::ps2ptr<uint8_t>(workPObj->chains.addr);
    int16_t chainCount = workPObj->chainCount;
    int32_t chainFn = static_cast<int32_t>(workPObj->chainDetectFunc);

    static const bool s_legColliders = aomcc_cloth_legCollidersOn();
    uint8_t* chain = chainBase;
    if (targetParam == 2) {
        for (int16_t i = chainCount - 1; i != -1; --i) {
            ::manager::ClothChain* const chainObj = reinterpret_cast<::manager::ClothChain*>(chain);
            int32_t detect = 0;
            // 0x401019D8 `jalr` (a0 = chain, a1 = flagParam) has no null test; a 0 word would
            // fault on PS2, and the host keeps detect 0 for it (a choice).
            if (chainFn) {
                detect = aomcc_cloth_execChainCallback(static_cast<uint32_t>(chainFn), chain, flagParam);
            }
            if (dt != 0.0f) {
                {
                    // Double-buffer ping-pong: cur/prev (strandRec+0x10/+0x14) <- bufA/bufB (strandRec+0/+4),
                    // order toggled by chain+0x80.
                    uint8_t bufFlag = static_cast<uint8_t>((chainObj->bufFlip + 1) & 1);
                    int32_t rows = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(
                                       static_cast<std::uint32_t>(chainObj->clothDef))
                                       ->strandCount;
                    chainObj->bufFlip = bufFlag;
                    auto* sr =
                        ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(chainObj->strands));
                    for (int32_t n = rows - 1; n != -1; --n) {
                        int32_t bufA = sr->posBufA;
                        int32_t bufB = sr->posBufB;
                        sr->curPositions = bufFlag != 0 ? bufB : bufA;
                        sr->prevPositions = bufFlag != 0 ? bufA : bufB;
                        ++sr;
                    }
                }
                if (s_legColliders)
                    aomcc_cloth_carry(chain, lc);
                ClothForceDrive(dt, chain, lcObj, (detect != 0) ? 1 : 0);
                ClothConstraintSolve(chain, lc);
                if (s_legColliders)
                    aomcc_cloth_legColliders(chain, lc);
                ClothVelocityIntegrate(param2, chain);
            }
            chain += 0x90;
        }
    } else {
        for (int16_t i = chainCount - 1; i != -1; --i) {
            ::manager::ClothChain* const chainObj = reinterpret_cast<::manager::ClothChain*>(chain);
            if (dt != 0.0f) {
                {
                    // Double-buffer ping-pong: cur/prev (strandRec+0x10/+0x14) <- bufA/bufB (strandRec+0/+4),
                    // order toggled by chain+0x80.
                    uint8_t bufFlag = static_cast<uint8_t>((chainObj->bufFlip + 1) & 1);
                    int32_t rows = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(
                                       static_cast<std::uint32_t>(chainObj->clothDef))
                                       ->strandCount;
                    chainObj->bufFlip = bufFlag;
                    auto* sr =
                        ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(chainObj->strands));
                    for (int32_t n = rows - 1; n != -1; --n) {
                        int32_t bufA = sr->posBufA;
                        int32_t bufB = sr->posBufB;
                        sr->curPositions = bufFlag != 0 ? bufB : bufA;
                        sr->prevPositions = bufFlag != 0 ? bufA : bufB;
                        ++sr;
                    }
                }
                if (s_legColliders)
                    aomcc_cloth_carry(chain, lc);
                ClothForceDrive(dt, chain, lcObj, targetParam);
                ClothConstraintSolve(chain, lc);
                if (s_legColliders)
                    aomcc_cloth_legColliders(chain, lc);
                ClothVelocityIntegrate(param2, chain);
            }
            chain += 0x90;
        }
    }
    return 1;
}

// Exact port of GetClothWorkSize (RETAIL MANAGER 0x402C02D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B2C58 -- the fixed part is 0x4B (the work header grew by 4)
// UPGRADED: mods -- GetClothWorkSize is hookable
inline int32_t GetClothWorkSize(const void* clothDefRaw) {
    AOM_MOD_HOOK(GetClothWorkSize, clothDefRaw);
    const auto* clothDef = static_cast<const ::manager::ClothChainDef*>(clothDefRaw);
    int32_t count = 0;
    const ::manager::ClothChainDef* entry = clothDef;
    while (entry->chainType >= 0) {
        ++entry;
        ++count;
    }

    int32_t size = count * 0xC3 + 0x4B;
    if (count > 0) {
        entry = clothDef;
        int32_t remaining = count;
        do {
            const int32_t width = entry->strandCount;
            const int32_t height = entry->nodeCount;
            ++entry;
            size += width * 0x18 + width * height * 0x40 + 0x33;
            --remaining;
        } while (remaining != 0);
    }
    return size;
}

// Exact port of DebugDumpClothResources (PREVIEW MANAGER 0x402B2CE8)
// UPGRADED: mods -- DebugDumpClothResources is hookable
inline void DebugDumpClothResources(int32_t obj) {
    AOM_MOD_HOOK(DebugDumpClothResources, obj);
    uint32_t defAddr = static_cast<uint32_t>(obj);
    while (::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(defAddr)->chainType >= 0) {
        const int32_t rows = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(defAddr)->strandCount;
        if (rows > 0) {
            const uint32_t rowTable =
                static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(defAddr)->strandAnchorTable);
            const int32_t colsGate = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(defAddr)->surface;
            uint32_t row = rowTable;
            int32_t done = 0;
            do {
                if (::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(row)->rootAnchorCount > 0) {
                    int32_t n = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(row)->rootAnchorCount - 1;
                    do {
                    } while (n-- != 0);
                }
                if (::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(row)->pullAnchorCount > 0) {
                    int32_t n = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(row)->pullAnchorCount - 1;
                    do {
                    } while (n-- != 0);
                }
                if (colsGate >= 0) {
                    const int32_t cols = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(defAddr)->nodeCount;
                    if (cols > 0) {
                        int32_t n = cols - 1;
                        do {
                        } while (n-- != 0);
                    }
                }
                ++done;
                row += 0x24;
            } while (done < rows);
        }
        defAddr += 0x34;
    }
}

// Exact port of DebugDispCloth (PREVIEW MANAGER 0x402B2E58):
// Exact port of DebugDispCloth (PREVIEW MANAGER 0x402B2E58):
// UPGRADED: mods -- DebugDispCloth is hookable
inline int32_t DebugDispCloth(int32_t* clothObj) {
    AOM_MOD_HOOK(DebugDispCloth, clothObj);
    int16_t count = static_cast<int16_t>(clothObj[1]);
    int32_t base = clothObj[0];
    if (count > 0) {
        do {
            count--;
            debugDispClothElement(base);
            base += 0x90;
        } while (count != 0);
    }
    return 1;
}
