#pragma once
// Host LWS camera-cut probes: the AOM_DIAG_DEMOSCENE pose sampler and the keyframe residency
// predicate the Cutscene Director uses. Not binary symbols. Included once, from main.cpp.
#if AOM_DEBUG_TOOLS
#include <cstdint>
#include <cstdio>
#include "../../gamecore/camera/lws_anime_mode_base_struct.h"
namespace aom::dbg {

void lwsP3SampleSlot(int32_t slotAddr, int slotIdx, const char* when) {
    if (!AOM_DBG_ON(DiagDemoscene))
        return;
    using ::kernel::ps2mem::isMapped;
    auto R32 = [](uint32_t a) -> int32_t { return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a)); };

    const int32_t res0 = R32(static_cast<uint32_t>(slotAddr));  // slot[0]
    if (res0 == 0)
        return;                                                          // slot emptied — nothing to sample
    const int32_t resPtr = R32(static_cast<uint32_t>(slotAddr) + 0x44);  // slot[0x11]

    auto typeDerefsKf = [](int32_t t) -> bool {
        const uint32_t u = static_cast<uint32_t>(t);
        return (u >= 1u && u <= 0x30u);  // the full recognized case range in the switch
    };
    bool kfResident = (resPtr != 0);
    const char* failStep = (resPtr == 0) ? "resPtr==0" : "ok";
    int32_t dbgDescTable = 0, dbgKfBlock = 0;
    uint32_t dbgEntry = 0;
    int dbgIdx = -1;
    int32_t dbgType0 = -1, dbgType1 = -1, dbgKf0 = 0, dbgKf1 = 0;
    if (resPtr != 0 && isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(resPtr)) + 0x10, 4)) {
        const int32_t dt = R32(static_cast<uint32_t>(resPtr) + 0x10);
        if (isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(dt)), 0x18)) {
            dbgType0 = R32(static_cast<uint32_t>(dt) + 0x00);
            dbgKf0 = R32(static_cast<uint32_t>(dt) + 0x08);
            dbgType1 = R32(static_cast<uint32_t>(dt) + 0x0c);
            dbgKf1 = R32(static_cast<uint32_t>(dt) + 0x14);
        }
    }
    // The EYE channel (idx0) MUST be a resident keyframe case (the sampler always reads it).
    // The TARGET channel (idx1) is checked only if its type is a real keyframe case.
    for (int idx = 0; kfResident && idx <= 1; ++idx) {
        dbgIdx = idx;
        if (!isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(resPtr)) + 0x10, 4)) {
            kfResident = false;
            failStep = "resPtr+0x10 unmapped";
            break;
        }
        const int32_t descTable = R32(static_cast<uint32_t>(resPtr) + 0x10);
        dbgDescTable = descTable;
        const uint32_t entry = static_cast<uint32_t>(descTable) + static_cast<uint32_t>(idx) * 0xc;
        dbgEntry = entry;
        if (!isMapped(entry, 0xc)) {
            kfResident = false;
            failStep = "descTable+idx*0xc unmapped";
            break;
        }
        const int32_t type = R32(entry + 0);  // entry[0] = channel type code
        if (!typeDerefsKf(type)) {
            if (idx == 0) {
                kfResident = false;
                failStep = "idx0 type not a keyframe case";
            }
            break;  // idx1 no-op -> stop (resident so far)
        }
        const int32_t kfBlock = R32(entry + 8);  // entry[2] keyframe data
        dbgKfBlock = kfBlock;
        if (!isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(kfBlock)), 0x20)) {
            kfResident = false;
            failStep = "kfBlock unmapped";
            break;
        }
        {
            const uint32_t word0 = static_cast<uint32_t>(R32(static_cast<uint32_t>(kfBlock) + 0));
            const int32_t posData = R32(static_cast<uint32_t>(kfBlock) + 4);      // d[1]
            const int32_t quatData = R32(static_cast<uint32_t>(kfBlock) + 8);     // d[2]
            const int32_t scaleData = R32(static_cast<uint32_t>(kfBlock) + 0xc);  // d[3]
            const uint32_t posType = (word0 >> 12) & 0xf;
            const uint32_t quatType = (word0 >> 8) & 0xf;
            const uint32_t scaleType = (word0 >> 4) & 0xf;
            auto chanOk = [&](int32_t data, bool packed, uint32_t tblOff) -> bool {
                if (data == 0)
                    return true;  // channel absent -> decoder skips
                const uint32_t d = static_cast<uint32_t>(data);
                if (d == 0xffffffffu || !::kernel::ps2mem::isEeResident(d))
                    return false;
                if (!isMapped(static_cast<uintptr_t>(d), 0x24))
                    return false;  // header (covers +0..+0x20)
                if (!packed)
                    return true;  // direct-vec format: no sub-table
                const int32_t inner = R32(d + tblOff);
                const uint32_t in = static_cast<uint32_t>(inner);
                if (in == 0xffffffffu || !::kernel::ps2mem::isEeResident(in))
                    return false;
                return isMapped(static_cast<uintptr_t>(in), 0x10);
            };
            // interpAnimVec3 / decodeVec3Frame: packed = format 2 (int16 @ data+0x18).
            const bool posPacked = (posType == 2u);
            // unpackPositionData: packed = type 2 or 3 (@ data+0x18).
            const bool scalePacked = (scaleType == 2u || scaleType == 3u);
            // decodeAnimKeyframeQuat: several packed types read a sub-table; the
            // common int16/32 packed ones (cases 12/14) read data+0x18 — guard those.
            const bool quatPacked = (quatType == 12u || quatType == 14u);
            if (!chanOk(posData, posPacked, 0x18) || !chanOk(quatData, quatPacked, 0x18) ||
                !chanOk(scaleData, scalePacked, 0x18)) {
                kfResident = false;
                failStep = "kfBlock channel sub-table not fully linked";
                break;
            }
        }
    }

    if (!kfResident) {
        std::fprintf(stderr,
                     "[lws-p3:%s] slot[%d]@0x%08x res=0x%08x mode=%d : POPULATED but keyframes UNRESIDENT "
                     "(resPtr=0x%08x; FAIL@idx=%d step='%s' descTable=0x%08x entry=0x%08x kfBlock=0x%08x | "
                     "idx0{type=0x%08x kf=0x%08x} idx1{type=0x%08x kf=0x%08x}) "
                     "— sampler not driven (would walk unmapped keyframe block)\n",
                     when, slotIdx, static_cast<uint32_t>(slotAddr), static_cast<uint32_t>(res0),
                     R32(static_cast<uint32_t>(res0) + 4), static_cast<uint32_t>(resPtr), dbgIdx, failStep,
                     static_cast<uint32_t>(dbgDescTable), dbgEntry, static_cast<uint32_t>(dbgKfBlock),
                     static_cast<uint32_t>(dbgType0), static_cast<uint32_t>(dbgKf0), static_cast<uint32_t>(dbgType1),
                     static_cast<uint32_t>(dbgKf1));
        return;
    }

    // PRE-SAMPLE channel dump (idx0 EYE kfBlock) — pin the exact scale/pos/quat channel
    // chain interpAnimQuatWithMask will walk, so a crash here is fully characterized in the log
    // BEFORE the (potentially faulting) sample call.
    {
        const int32_t dt = R32(static_cast<uint32_t>(resPtr) + 0x10);
        const int32_t kfb = R32(static_cast<uint32_t>(dt) + 8);  // idx0 entry[2]
        const uint32_t w0 = static_cast<uint32_t>(R32(static_cast<uint32_t>(kfb) + 0));
        const int32_t pos = R32(static_cast<uint32_t>(kfb) + 4);
        const int32_t quat = R32(static_cast<uint32_t>(kfb) + 8);
        const int32_t scl = R32(static_cast<uint32_t>(kfb) + 0xc);
        auto innerOf = [&](int32_t base) -> int32_t {
            if (!::kernel::ps2mem::isEeResident(static_cast<uint32_t>(base)))
                return -1;
            return R32(static_cast<uint32_t>(base) + 0x18);
        };
        // count = resPtr[2] (short @ +4 = ANB frame count); time = *(animClass+8) = slot+4+8.
        const int16_t cnt = *reinterpret_cast<int16_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(resPtr)) + 4);
        const float tval = *reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(slotAddr)) + 4 + 8);
        std::fprintf(
            stderr,
            "[lws-p3:%s]   PRE-SAMPLE idx0 kfBlock=0x%08x word0=0x%08x posT=%u quatT=%u sclT=%u count=%d time=%.3f | "
            "pos=0x%08x(+0x18=0x%08x) quat=0x%08x(+0x18=0x%08x) scale=0x%08x(+0x18=0x%08x)\n",
            when, static_cast<uint32_t>(kfb), w0, (w0 >> 12) & 0xf, (w0 >> 8) & 0xf, (w0 >> 4) & 0xf, (int)cnt, tval,
            static_cast<uint32_t>(pos), static_cast<uint32_t>(innerOf(pos)), static_cast<uint32_t>(quat),
            static_cast<uint32_t>(innerOf(quat)), static_cast<uint32_t>(scl), static_cast<uint32_t>(innerOf(scl)));
    }

    // pose struct = 0x90 bytes; align for the qword stores in the leaves.
    using LwsPose = ::gamecore::CameraLwsAnimeData;
    alignas(16) LwsPose out;
    // get_camera_lws_animation_data(out, slot, probeA, probeB, posIdx, refArg, rotIdx).
    // probes = ZeroPoint (0x40033080); idx args 0 (the eye/rot index the cut uses).
    // ZeroPoint (0,0,0,1) TRUE slot 0x40033070; reloc-trap fix (decoded 0x40033080=+0x10=All1 slot, arena zero), see op1-camera-up-reloc-trap
    ::manager::get_camera_lws_animation_data(reinterpret_cast<int32_t*>(&out), slotAddr, cell::kernel::ZeroPoint,
                                             cell::kernel::ZeroPoint, 0, static_cast<int>(cell::kernel::ZeroPoint), 0);

    const float* eye = out.sampledEyeEuler;
    const float* rot = out.sampledEyePos;
    const float* up = out.sampledInterestPos;
    std::fprintf(stderr,
                 "[lws-p3:%s] slot[%d]@0x%08x res=0x%08x mode=%d KEYFRAMES-RESIDENT -> SAMPLED : "
                 "eye=(% .4f,% .4f,% .4f,% .4f) rotQ=(% .4f,% .4f,% .4f,% .4f) upQ=(% .4f,% .4f,% .4f,% .4f) "
                 "flag=%d\n",
                 when, slotIdx, static_cast<uint32_t>(slotAddr), static_cast<uint32_t>(res0),
                 R32(static_cast<uint32_t>(res0) + 4), eye[0], eye[1], eye[2], eye[3], rot[0], rot[1], rot[2], rot[3],
                 up[0], up[1], up[2], up[3], out.hasInterest);
}

void lwsP3Selftest() {
    if (!AOM_DBG_ON(DiagDemoscene))
        return;
    auto R32 = [](uint32_t a) -> int32_t { return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a)); };
    int32_t slotAddr = cell::manager::cameraLwsSlots;  // sect13 0x4031B200 + 0x16700
    int populated = -1, popAddr = 0;
    for (int i = 0; i <= 9; ++i, slotAddr += 0xc0) {
        if (R32(static_cast<uint32_t>(slotAddr)) != 0) {
            populated = i;
            popAddr = slotAddr;
            break;
        }
    }
    static int s_calls = 0;
    const bool logNow = ((s_calls++ % 256) == 0);
    if (populated < 0) {
        if (logNow)
            std::fprintf(stderr, "[lws-p3:tick] no populated slot this frame (all slot[0]==0)\n");
        return;
    }
    lwsP3SampleSlot(popAddr, populated, "tick");
}

// Host predicate for the Cutscene Director (src/debug): true when the active cut's keyframe
// block is resident and linked, so the snapshot seek and the future-path sampler can drive
// get_camera_lws_animation_data without faulting.  Read-only probes; not a binary symbol.
bool lwsKeyframesResident(int32_t slotAddr) {
    using ::kernel::ps2mem::isMapped;
    auto R32 = [](uint32_t a) -> int32_t { return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a)); };

    const int32_t res0 = R32(static_cast<uint32_t>(slotAddr));  // slot[0]
    if (res0 == 0)
        return false;
    const int32_t resPtr = R32(static_cast<uint32_t>(slotAddr) + 0x44);  // slot[0x11]
    if (resPtr == 0)
        return false;
    if (!isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(resPtr)) + 0x10, 4))
        return false;

    auto typeDerefsKf = [](int32_t t) -> bool {
        const uint32_t u = static_cast<uint32_t>(t);
        return (u >= 1u && u <= 0x30u);
    };
    const int32_t descTable = R32(static_cast<uint32_t>(resPtr) + 0x10);
    for (int idx = 0; idx <= 1; ++idx) {
        const uint32_t entry = static_cast<uint32_t>(descTable) + static_cast<uint32_t>(idx) * 0xc;
        if (!isMapped(entry, 0xc))
            return false;
        const int32_t type = R32(entry + 0);
        if (!typeDerefsKf(type)) {
            if (idx == 0)
                return false;  // idx0 must be a real keyframe channel
            break;             // idx1 no-op (1-channel camera cut)
        }
        const int32_t kfBlock = R32(entry + 8);
        if (!isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(kfBlock)), 0x20))
            return false;
        const uint32_t word0 = static_cast<uint32_t>(R32(static_cast<uint32_t>(kfBlock) + 0));
        const int32_t posData = R32(static_cast<uint32_t>(kfBlock) + 4);
        const int32_t quatData = R32(static_cast<uint32_t>(kfBlock) + 8);
        const int32_t sclData = R32(static_cast<uint32_t>(kfBlock) + 0xc);
        const uint32_t posType = (word0 >> 12) & 0xf;
        const uint32_t quatType = (word0 >> 8) & 0xf;
        const uint32_t scaleType = (word0 >> 4) & 0xf;
        auto chanOk = [&](int32_t data, bool packed, uint32_t tblOff) -> bool {
            if (data == 0)
                return true;
            const uint32_t d = static_cast<uint32_t>(data);
            if (d == 0xffffffffu || !::kernel::ps2mem::isEeResident(d))
                return false;
            if (!isMapped(static_cast<uintptr_t>(d), 0x24))
                return false;
            if (!packed)
                return true;
            const int32_t inner = R32(d + tblOff);
            const uint32_t in = static_cast<uint32_t>(inner);
            if (in == 0xffffffffu || !::kernel::ps2mem::isEeResident(in))
                return false;
            // (sub-table base now read 32-bit in the decoders; no +0x1c high-word guard needed)
            return isMapped(static_cast<uintptr_t>(in), 0x10);
        };
        const bool posPacked = (posType == 2u);
        const bool scalePacked = (scaleType == 2u || scaleType == 3u);
        const bool quatPacked = (quatType == 12u || quatType == 14u);
        if (!chanOk(posData, posPacked, 0x18) || !chanOk(quatData, quatPacked, 0x18) ||
            !chanOk(sclData, scalePacked, 0x18)) {
            return false;
        }
    }
    return true;
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
