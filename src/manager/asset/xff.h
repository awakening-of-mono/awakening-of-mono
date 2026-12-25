#pragma once

#include <cstdint>
#include <cstring>

namespace manager {

class XffContainer {
public:
    bool parse(const uint8_t* data, size_t size) {
        if (size < 0x70 || data[0] != 'x' || data[1] != 'f' || data[2] != 'f')
            return false;

        m_data = data;
        m_size = size;

        m_entryOffset = read32(0x10);

        uint32_t secCount = read32(0x40);
        uint32_t secBase = read32(0x5C);  // offsets[3]

        m_rodataOff = 0;
        m_rodataLen = 0;

        for (uint32_t i = 0; i < secCount && i < 8; i++) {
            uint32_t secOff = secBase + i * 32;
            if (secOff + 32 > size)
                break;

            uint32_t secLen = read32(secOff + 8);
            uint32_t secDataOff = read32(secOff + 28);

            // Section 1 is typically .rodata (or pick the one with data)
            if (i == 1 && secLen > 0) {
                m_rodataOff = secDataOff;
                m_rodataLen = secLen;
            } else if (secLen > 0 && m_rodataLen == 0) {
                // Fallback: use the first section with data
                m_rodataOff = secDataOff;
                m_rodataLen = secLen;
            }
        }

        return m_rodataLen > 0;
    }

    const uint8_t* rodata() const { return m_data + m_rodataOff; }
    size_t rodataLen() const { return m_rodataLen; }
    size_t entryOffset() const { return m_entryOffset; }

    // Helper: read little-endian uint32 from raw data
    uint32_t read32(size_t off) const {
        if (off + 4 > m_size)
            return 0;
        uint32_t v;
        memcpy(&v, m_data + off, 4);
        return v;
    }

private:
    const uint8_t* m_data = nullptr;
    size_t m_size = 0;
    size_t m_rodataOff = 0;
    size_t m_rodataLen = 0;
    size_t m_entryOffset = 0;
};

// Inline helpers for reading from a byte buffer
inline uint32_t readU32(const uint8_t* p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
inline int32_t readS32(const uint8_t* p) {
    int32_t v;
    memcpy(&v, p, 4);
    return v;
}
inline uint16_t readU16(const uint8_t* p) {
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}
inline int16_t readS16(const uint8_t* p) {
    int16_t v;
    memcpy(&v, p, 2);
    return v;
}
inline float readF32(const uint8_t* p) {
    float v;
    memcpy(&v, p, 4);
    return v;
}

}  // namespace manager
