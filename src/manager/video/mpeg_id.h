// Exact port of _sceMpegId2type (PREVIEW MANAGER 0x402E8BE0):
// UPGRADED: mods -- _sceMpegId2type is hookable
inline int32_t _sceMpegId2type(int32_t* outType, int32_t* outSubId, uint64_t streamId) {
    AOM_MOD_HOOK(_sceMpegId2type, outType, outSubId, streamId);
    const uint64_t classFFFF = 0xffffULL << 24;
    const uint64_t classFF00 = 0xff00ULL << 24;
    const uint64_t classAll = 0xffffffffffULL;
    const uint64_t maskFFFF0000 = 0x000000ffffff0000ULL;
    const uint64_t idBD20 = 0xbd20ULL << 24;
    const uint64_t idBD80 = 0xbd80ULL << 24;
    const uint64_t idBD88 = 0xbd88ULL << 24;
    const uint64_t idBD90 = 0xbd90ULL << 24;
    const uint64_t idBDA0 = 0xbda0ULL << 24;
    const uint64_t maskFFE0 = 0xffe0ULL << 24;
    const uint64_t maskFFF8 = 0xfff8ULL << 24;
    const uint64_t maskF000 = 0xf000ULL << 24;
    const uint64_t idC000 = 0xc000ULL << 24;

    int32_t found = 0;
    for (uint32_t index = 0; index < 10 && found == 0; ++index) {
        const uint64_t id = g_sceMpegStreamTypeTable[index][0];
        const uint64_t cls = g_sceMpegStreamTypeTable[index][1];
        int32_t subId = 0;
        uint64_t masked = 0;

        if (cls == classFFFF) {
            if (id == idBD88 || id == idBD80 || id == idBDA0) {
                // 0x40138d2c: `and a3,a2,t9` runs on this join point and overwrites the
                // `a2 & t3` that 0x40138cfc / 0x40138d14's delay slots deposited.
                masked = streamId & maskFFF8;
                subId = static_cast<int32_t>((streamId >> 24) & 7);
            } else if (id == idBD90) {
                masked = streamId & maskFFF8;
                subId = static_cast<int32_t>((streamId >> 24) & 7);
            } else if (id == idBD20) {
                masked = streamId & maskFFE0;
                subId = static_cast<int32_t>((streamId >> 24) & 31);
            } else {
                masked = streamId & classFFFF;
            }
        } else if (cls == classFF00) {
            if (id == (0xe000ULL << 24)) {
                masked = streamId & maskF000;
                subId = static_cast<int32_t>((streamId >> 32) & 15);
            } else if (id == idC000) {
                masked = streamId & (0xe000ULL << 24);
                subId = static_cast<int32_t>((streamId >> 32) & 31);
            } else {
                masked = streamId & classFF00;
            }
        } else if (cls == classAll) {
            masked = streamId & maskFFFF0000;
            // 0x40138bec `andi v0,a2,0xffff` zero-extends; 0x40138c04/0x40138c08's
            // dsll32/dsra32 pair then sign-extends from bit 31, which is a no-op here.
            subId = static_cast<int32_t>(streamId & 0xffff);
        } else {
            continue;
        }

        if (masked == id) {
            *outType = static_cast<int32_t>(index);
            *outSubId = subId;
            found = 1;
        }
    }
    return found;
}
