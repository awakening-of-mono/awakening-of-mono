#pragma once
// BODY FRAGMENT: must be included at global scope inside namespace kernel.

// Exact port of sjisEncode (PREVIEW KERNEL 0x4001AFC0), unnamed FUN_4001afc0
// Name invented: not in the binary
// UPGRADED: mods -- sjisEncode is hookable
// The three cells are sect-11 (.bss 0x40036C40) + 0x865A8/AC/B0; the binary's bare 0x0008xxxx
// operands are that offset with the section base dropped.
static std::int32_t sjisEncode(std::int32_t code) {
    AOM_MOD_HOOK(sjisEncode, code);
    std::int32_t* const in = &sjisEncodeInput();
    std::int32_t* const out = &sjisEncodeOutput();
    std::int32_t* const sec =
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::kernel::sjisEncodeSection));
    auto shl8or = [](std::int32_t v, std::int32_t b) {
        return static_cast<std::int32_t>((static_cast<std::uint32_t>(v) << 8) | static_cast<std::uint32_t>(b));
    };

    *in = code >> 8;  // 4001afcc/d8
    std::int32_t curByte = code & 0xFF;
    *out = 0;  // 4001afe0
    for (std::int32_t pass = 0;;) {
        std::int32_t v;
        if (curByte < 128) {  // 4001aff4 slti
            v = shl8or(*out, curByte);
        } else if (static_cast<std::uint32_t>(curByte - 161) < 94u) {  // 4001b000
            const std::int32_t pend = *in;
            *in = pend >> 8;  // 4001b020, delay slot of the bne
            std::int32_t trailByte = pend & 0xFF;
            if (trailByte == 0) {
                *out = shl8or(*out, curByte);  // 4001b024..34
                return *out;
            }
            if (static_cast<std::uint32_t>(trailByte - 161) < 94u) {  // 4001b038
                curByte &= 0x7F;
                trailByte = pend & 0x7F;  // 4001b058, delay slot of the beq
                if ((curByte & 1) != 0) {
                    trailByte += 31;
                    const bool lt = static_cast<std::uint32_t>(trailByte) < 127u;
                    curByte = (curByte >> 1) + 113;  // 4001b06c, delay slot of the bne
                    if (!lt)
                        trailByte = (trailByte + 1) & 0xFF;
                } else {
                    curByte = (curByte >> 1) + 112;
                    trailByte = (trailByte + 126) & 0xFF;
                }
                if (!(static_cast<std::uint32_t>(curByte) < 160u))
                    curByte = (curByte + 64) & 0xFF;
                curByte &= 0xFF;
                const std::int32_t o = *out;
                *sec = trailByte;  // 4001b0ac
                v = shl8or(shl8or(o, curByte), trailByte);
            } else {
                v = shl8or(shl8or(*out, curByte), trailByte);  // 4001b0c8..d8
            }
        } else if (curByte == 0x8E) {  // 4001b0e0
            const std::int32_t pend = *in;
            curByte = pend & 0xFF;
            *in = pend >> 8;
            if (curByte == 0)
                return *out;  // 4001b0fc
            v = shl8or(*out, curByte);
        } else if (curByte != 0x8F) {  // 4001b108
            v = shl8or(*out, curByte);
        } else {
            const std::int32_t pend = *in;
            const std::int32_t pendRest = pend >> 8;
            curByte = pend & 0xFF;
            *in = pendRest;  // 4001b124
            if (curByte == 0)
                return *out;   // 4001b184
            *in = pend >> 16;  // 4001b134
            const std::int32_t outSoFar = shl8or(*out, curByte);
            curByte = pendRest & 0xFF;
            *out = outSoFar;  // 4001b144
            if (curByte == 0)
                return outSoFar;            // 4001b1a4
            v = shl8or(outSoFar, curByte);  // 4001b150..5c, stored there; the shared store below repeats it
        }
        *out = v;  // 4001b16c
        const std::int32_t pend = *in;
        curByte = pend & 0xFF;
        *in = pend >> 8;  // 4001b180
        if (curByte == 0)
            return *out;  // 4001b184
        if (++pass >= 2)  // 4001b190/94
            return *out;  // 4001b1a0
    }
}
