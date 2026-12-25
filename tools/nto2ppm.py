#!/usr/bin/env python3
"""
Convert SotC NTO2 texture files to PPM images.

NTO2 format discovered from MANAGER.XFF decompilation + binary analysis:
- XFF container wraps the NTO2 data
- NTO2 header (32 bytes): magic, version, offsets, GS register setup
- GS register/material area (variable size)
- Pixel indices (PSMT4 = 4bpp, PSMT8 = 8bpp)
- CLUT colors stored AFTER pixel data (before filename string at end of file)
- PS2 alpha range: 0-128 (not 0-255!)
- gs_field bits 24-31 (header byte +0x1f) = PER-MIP-LEVEL swizzle bitmask:
  bit N set => mip level N stored PRE-SWIZZLED in GS VRAM page/block/column
  layout (texTransResolve, MANAGER 0x40227510). Flagged levels must be
  deswizzled; FLAG=0 levels are plain linear rasters.

Usage: python nto2ppm.py <input.nto> [output.ppm]
"""
import struct
import sys
import os


# ---------------------------------------------------------------------------
# GS swizzle tables + address math (PCSX2 GSTables.cpp / GSLocalMemory.h,
# GPL-3.0+, verbatim). Pure-python mirror of
# src/manager/asset/gs_swizzle_backend.h, verified by the correlation of a texture's
# mip levels (0.95-0.999, against ~0.0 when read as linear).
# ---------------------------------------------------------------------------
BLOCK_TABLE_4 = [
    [0, 2, 8, 10], [1, 3, 9, 11], [4, 6, 12, 14], [5, 7, 13, 15],
    [16, 18, 24, 26], [17, 19, 25, 27], [20, 22, 28, 30], [21, 23, 29, 31],
]
COLUMN_TABLE_4 = [
    [0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106,
     4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110],
    [16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122,
     20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126],
    [65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43,
     69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47],
    [81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59,
     85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63],
    [192, 200, 224, 232, 128, 136, 160, 168, 194, 202, 226, 234, 130, 138, 162, 170,
     196, 204, 228, 236, 132, 140, 164, 172, 198, 206, 230, 238, 134, 142, 166, 174],
    [208, 216, 240, 248, 144, 152, 176, 184, 210, 218, 242, 250, 146, 154, 178, 186,
     212, 220, 244, 252, 148, 156, 180, 188, 214, 222, 246, 254, 150, 158, 182, 190],
    [129, 137, 161, 169, 193, 201, 225, 233, 131, 139, 163, 171, 195, 203, 227, 235,
     133, 141, 165, 173, 197, 205, 229, 237, 135, 143, 167, 175, 199, 207, 231, 239],
    [145, 153, 177, 185, 209, 217, 241, 249, 147, 155, 179, 187, 211, 219, 243, 251,
     149, 157, 181, 189, 213, 221, 245, 253, 151, 159, 183, 191, 215, 223, 247, 255],
    [256, 264, 288, 296, 320, 328, 352, 360, 258, 266, 290, 298, 322, 330, 354, 362,
     260, 268, 292, 300, 324, 332, 356, 364, 262, 270, 294, 302, 326, 334, 358, 366],
    [272, 280, 304, 312, 336, 344, 368, 376, 274, 282, 306, 314, 338, 346, 370, 378,
     276, 284, 308, 316, 340, 348, 372, 380, 278, 286, 310, 318, 342, 350, 374, 382],
    [321, 329, 353, 361, 257, 265, 289, 297, 323, 331, 355, 363, 259, 267, 291, 299,
     325, 333, 357, 365, 261, 269, 293, 301, 327, 335, 359, 367, 263, 271, 295, 303],
    [337, 345, 369, 377, 273, 281, 305, 313, 339, 347, 371, 379, 275, 283, 307, 315,
     341, 349, 373, 381, 277, 285, 309, 317, 343, 351, 375, 383, 279, 287, 311, 319],
    [448, 456, 480, 488, 384, 392, 416, 424, 450, 458, 482, 490, 386, 394, 418, 426,
     452, 460, 484, 492, 388, 396, 420, 428, 454, 462, 486, 494, 390, 398, 422, 430],
    [464, 472, 496, 504, 400, 408, 432, 440, 466, 474, 498, 506, 402, 410, 434, 442,
     468, 476, 500, 508, 404, 412, 436, 444, 470, 478, 502, 510, 406, 414, 438, 446],
    [385, 393, 417, 425, 449, 457, 481, 489, 387, 395, 419, 427, 451, 459, 483, 491,
     389, 397, 421, 429, 453, 461, 485, 493, 391, 399, 423, 431, 455, 463, 487, 495],
    [401, 409, 433, 441, 465, 473, 497, 505, 403, 411, 435, 443, 467, 475, 499, 507,
     405, 413, 437, 445, 469, 477, 501, 509, 407, 415, 439, 447, 471, 479, 503, 511],
]
BLOCK_TABLE_8 = [
    [0, 1, 4, 5, 16, 17, 20, 21], [2, 3, 6, 7, 18, 19, 22, 23],
    [8, 9, 12, 13, 24, 25, 28, 29], [10, 11, 14, 15, 26, 27, 30, 31],
]
COLUMN_TABLE_8 = [
    [0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54],
    [8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62],
    [33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23],
    [41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31],
    [96, 100, 112, 116, 64, 68, 80, 84, 98, 102, 114, 118, 66, 70, 82, 86],
    [104, 108, 120, 124, 72, 76, 88, 92, 106, 110, 122, 126, 74, 78, 90, 94],
    [65, 69, 81, 85, 97, 101, 113, 117, 67, 71, 83, 87, 99, 103, 115, 119],
    [73, 77, 89, 93, 105, 109, 121, 125, 75, 79, 91, 95, 107, 111, 123, 127],
    [128, 132, 144, 148, 160, 164, 176, 180, 130, 134, 146, 150, 162, 166, 178, 182],
    [136, 140, 152, 156, 168, 172, 184, 188, 138, 142, 154, 158, 170, 174, 186, 190],
    [161, 165, 177, 181, 129, 133, 145, 149, 163, 167, 179, 183, 131, 135, 147, 151],
    [169, 173, 185, 189, 137, 141, 153, 157, 171, 175, 187, 191, 139, 143, 155, 159],
    [224, 228, 240, 244, 192, 196, 208, 212, 226, 230, 242, 246, 194, 198, 210, 214],
    [232, 236, 248, 252, 200, 204, 216, 220, 234, 238, 250, 254, 202, 206, 218, 222],
    [193, 197, 209, 213, 225, 229, 241, 245, 195, 199, 211, 215, 227, 231, 243, 247],
    [201, 205, 217, 221, 233, 237, 249, 253, 203, 207, 219, 223, 235, 239, 251, 255],
]
BLOCK_TABLE_32 = [
    [0, 1, 4, 5, 16, 17, 20, 21], [2, 3, 6, 7, 18, 19, 22, 23],
    [8, 9, 12, 13, 24, 25, 28, 29], [10, 11, 14, 15, 26, 27, 30, 31],
]
COLUMN_TABLE_32 = [
    [0, 1, 4, 5, 8, 9, 12, 13], [2, 3, 6, 7, 10, 11, 14, 15],
    [16, 17, 20, 21, 24, 25, 28, 29], [18, 19, 22, 23, 26, 27, 30, 31],
    [32, 33, 36, 37, 40, 41, 44, 45], [34, 35, 38, 39, 42, 43, 46, 47],
    [48, 49, 52, 53, 56, 57, 60, 61], [50, 51, 54, 55, 58, 59, 62, 63],
]


def _pixel_address4(x, y, bw_pg):
    """PSMT4 nibble address, bp=0, bw_pg pages (page 128x128, block 32x16)."""
    page_index = (y >> 7) * bw_pg + (x >> 7)
    in_x, in_y = x & 127, y & 127
    block = BLOCK_TABLE_4[(in_y >> 4) & 7][in_x >> 5]
    return page_index * 16384 + block * 512 + COLUMN_TABLE_4[in_y & 15][in_x & 31]


def _pixel_address8(x, y, bw_pg):
    """PSMT8 byte address, bp=0, bw_pg pages (page 128x64, block 16x16)."""
    page_index = (y >> 6) * bw_pg + (x >> 7)
    in_x, in_y = x & 127, y & 63
    block = BLOCK_TABLE_8[(in_y >> 4) & 3][in_x >> 4]
    return page_index * 8192 + block * 256 + COLUMN_TABLE_8[in_y & 15][in_x & 15]


def _pixel_address32(x, y, bw_pg):
    """PSMCT32 word address, bp=0, bw_pg pages (page 64x32, block 8x8)."""
    page_index = (y >> 5) * bw_pg + (x >> 6)
    in_x, in_y = x & 63, y & 31
    block = BLOCK_TABLE_32[(in_y >> 3) & 3][in_x >> 3]
    return page_index * 2048 + block * 64 + COLUMN_TABLE_32[in_y & 7][in_x & 7]


def _upload_as_ct32(src, rrw):
    """Scatter the level bytes into VRAM exactly as the game's PSMCT32
    transfer would (rect rrw wide, DBW=rrw/64). Returns the VRAM byte image."""
    nwords = len(src) // 4
    dbw_pg = max(1, rrw // 64)
    rrh = (nwords + rrw - 1) // rrw
    page_rows = (rrh + 31) // 32
    vram = bytearray(page_rows * dbw_pg * 2048 * 4)
    for i in range(nwords):
        addr = _pixel_address32(i % rrw, i // rrw, dbw_pg) * 4
        if addr + 4 <= len(vram):
            vram[addr:addr + 4] = src[i * 4:i * 4 + 4]
    return vram


def deswizzle_t4_level(src, w, h):
    """Swizzled PSMT4 level -> per-pixel CLUT indices (game upload: PSMCT32
    rect W/2 x H/4, texTransResolve @0x4022a658). Low nibble first."""
    vram = _upload_as_ct32(src, w // 2)
    bw_pg = max(1, w // 128)
    out = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            a4 = _pixel_address4(x, y, bw_pg)
            b = vram[a4 >> 1] if (a4 >> 1) < len(vram) else 0
            out[y * w + x] = (b >> 4) & 0xF if (a4 & 1) else b & 0xF
    return out


def deswizzle_t8_level(src, w, h):
    """Swizzled PSMT8 level -> per-pixel CLUT indices (game upload: PSMCT32
    rect W/2 x H/2, texTransResolve @0x4022a580)."""
    vram = _upload_as_ct32(src, w // 2)
    bw_pg = max(1, w // 128)
    out = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            a8 = _pixel_address8(x, y, bw_pg)
            out[y * w + x] = vram[a8] if a8 < len(vram) else 0
    return out


def find_nto2(data):
    """Find NTO2 magic in data (may be inside XFF container)."""
    return data.find(b'NTO2')


def parse_nto2(data, nto2_pos):
    """Parse NTO2 header."""
    hdr = data[nto2_pos:nto2_pos + 32]
    if len(hdr) < 32 or hdr[0:4] != b'NTO2':
        return None

    info = {}
    info['version'] = struct.unpack_from('<I', hdr, 4)[0]
    info['header_size'] = struct.unpack_from('<I', hdr, 0x10)[0]
    info['clut_offset'] = struct.unpack_from('<I', hdr, 0x14)[0]
    info['pixel_offset'] = struct.unpack_from('<I', hdr, 0x18)[0]
    info['gs_field'] = struct.unpack_from('<I', hdr, 0x1c)[0]

    field_1e = struct.unpack_from('<H', hdr, 0x1e)[0]
    info['tw'] = field_1e & 0xf
    info['th'] = (info['gs_field'] >> 20) & 0xf
    info['width'] = 1 << info['tw']
    info['height'] = 1 << info['th']
    info['psm'] = info['gs_field'] & 0xff
    # Per-mip-level swizzle bitmask (bit 0 = base level).
    info['swizzle_flags'] = (info['gs_field'] >> 24) & 0xff

    return info


def find_clut_at_end(data, nto2_pos, pixel_end_offset, psm):
    """Find CLUT colors stored after pixel data, before filename string."""
    abs_pixel_end = nto2_pos + pixel_end_offset

    # Everything after NTO2 pixel data
    remaining = data[abs_pixel_end:]
    if len(remaining) == 0:
        return None

    # Find the .nto filename string near the end
    nto_str_pos = remaining.rfind(b'.nto')
    if nto_str_pos < 0:
        # No filename — CLUT is everything remaining
        return remaining

    # Find the start of the filename (look for null byte before it)
    search_start = max(0, nto_str_pos - 256)
    name_region = remaining[search_start:nto_str_pos]
    null_pos = name_region.rfind(b'\x00')
    if null_pos >= 0:
        clut_end = search_start + null_pos
    else:
        clut_end = nto_str_pos

    # CLUT colors are from abs_pixel_end to the filename
    clut_data = remaining[:clut_end]

    # Validate: PSMT4 needs 16*4=64 bytes, PSMT8 needs 256*4=1024 bytes
    expected = 64 if psm == 0x14 else 1024
    if len(clut_data) < expected:
        # Try without the null-byte search
        clut_data = remaining[:nto_str_pos]

    return clut_data


def decode_clut(clut_data, num_colors):
    """Decode PS2 CLUT colors. Alpha is 0-128, scale to 0-255."""
    colors = []
    for i in range(num_colors):
        off = i * 4
        if off + 4 <= len(clut_data):
            r = clut_data[off]
            g = clut_data[off + 1]
            b = clut_data[off + 2]
            a = clut_data[off + 3]
            # PS2 alpha: 0-128 range, 128 = fully opaque
            a = min(a * 2, 255)
            colors.append((r, g, b, a))
        else:
            colors.append((0, 0, 0, 255))
    return colors


def unswizzle_psmt8_clut(colors):
    """Unswizzle PS2 PSMT8 CLUT order (CSM1 mode)."""
    if len(colors) < 256:
        return colors

    unswizzled = [None] * 256
    for i in range(256):
        # PS2 CSM1 swizzle: swap blocks of 8 within 32-entry groups
        block = i & ~0x1f
        sub = i & 0x1f
        if 8 <= sub < 16:
            new_sub = (sub - 8) | 0x10
        elif 16 <= sub < 24:
            new_sub = (sub - 16) | 0x08
        else:
            new_sub = sub
        unswizzled[block | new_sub] = colors[i]

    return unswizzled


def convert_nto2(data):
    """Convert NTO2 file data to RGBA pixels."""
    nto2_pos = find_nto2(data)
    if nto2_pos is None or nto2_pos < 0:
        return None

    info = parse_nto2(data, nto2_pos)
    if info is None:
        return None

    width = info['width']
    height = info['height']
    psm = info['psm']

    # Pixel data: from clut_offset to pixel_offset (both relative to NTO2 start)
    pixel_start = nto2_pos + info['clut_offset']
    pixel_end = nto2_pos + info['pixel_offset']
    pixel_data = data[pixel_start:pixel_end]

    # Find CLUT at end of file
    clut_data = find_clut_at_end(data, nto2_pos, info['pixel_offset'], psm)

    pixels = bytearray(width * height * 4)

    base_swizzled = (info['swizzle_flags'] >> 0) & 1

    if psm == 0x14:  # PSMT4 — 4-bit indexed, 16 colors
        num_colors = 16
        if clut_data and len(clut_data) >= num_colors * 4:
            colors = decode_clut(clut_data, num_colors)
        else:
            colors = [(i * 17, i * 17, i * 17, 255) for i in range(16)]

        if base_swizzled:
            base_bytes = pixel_data[:width * height // 2]
            indices = deswizzle_t4_level(base_bytes, width, height)
        else:
            indices = None  # linear: read straight from pixel_data below

        for y in range(height):
            for x in range(width):
                pix_idx = y * width + x
                if indices is not None:
                    color_idx = indices[pix_idx]
                else:
                    byte_idx = pix_idx // 2
                    if byte_idx >= len(pixel_data):
                        continue
                    byte_val = pixel_data[byte_idx]
                    if pix_idx % 2 == 0:
                        color_idx = byte_val & 0x0f
                    else:
                        color_idx = (byte_val >> 4) & 0x0f
                r, g, b, a = colors[min(color_idx, len(colors) - 1)]
                out = pix_idx * 4
                pixels[out] = r
                pixels[out + 1] = g
                pixels[out + 2] = b
                pixels[out + 3] = a

    elif psm == 0x13:  # PSMT8 — 8-bit indexed, 256 colors
        num_colors = 256
        if clut_data and len(clut_data) >= num_colors * 4:
            colors = decode_clut(clut_data, num_colors)
            colors = unswizzle_psmt8_clut(colors)
        else:
            colors = [(i, i, i, 255) for i in range(256)]

        if base_swizzled:
            base_bytes = pixel_data[:width * height]
            indices = deswizzle_t8_level(base_bytes, width, height)
        else:
            indices = pixel_data

        for y in range(height):
            for x in range(width):
                pix_idx = y * width + x
                if pix_idx < len(indices):
                    color_idx = indices[pix_idx]
                    r, g, b, a = colors[color_idx]
                    out = pix_idx * 4
                    pixels[out] = r
                    pixels[out + 1] = g
                    pixels[out + 2] = b
                    pixels[out + 3] = a

    elif psm == 0x00:  # PSMCT32 — 32-bit RGBA direct
        for i in range(min(len(pixel_data) // 4, width * height)):
            r = pixel_data[i * 4]
            g = pixel_data[i * 4 + 1]
            b = pixel_data[i * 4 + 2]
            a = min(pixel_data[i * 4 + 3] * 2, 255)
            pixels[i * 4] = r
            pixels[i * 4 + 1] = g
            pixels[i * 4 + 2] = b
            pixels[i * 4 + 3] = a

    else:
        print(f"  Unknown PSM: 0x{psm:02x}")
        return None

    return pixels, width, height, info


def save_ppm(filename, pixels, width, height):
    """Save RGBA pixels as PPM (RGB only, no alpha)."""
    with open(filename, 'wb') as f:
        f.write(f'P6\n{width} {height}\n255\n'.encode())
        for i in range(width * height):
            f.write(bytes([pixels[i * 4], pixels[i * 4 + 1], pixels[i * 4 + 2]]))


def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <input.nto> [output.ppm]")
        sys.exit(1)

    input_path = sys.argv[1]
    output_path = sys.argv[2] if len(sys.argv) > 2 else os.path.splitext(input_path)[0] + '.ppm'

    with open(input_path, 'rb') as f:
        data = f.read()

    result = convert_nto2(data)
    if result is None:
        print(f"Failed to convert {input_path}")
        sys.exit(1)

    pixels, width, height, info = result
    psm_names = {0x00: 'PSMCT32', 0x13: 'PSMT8', 0x14: 'PSMT4'}
    psm_name = psm_names.get(info['psm'], hex(info['psm']))
    print(f"NTO2: {width}x{height}, {psm_name}, v{info['version']}")

    save_ppm(output_path, pixels, width, height)
    print(f"Saved: {output_path}")


if __name__ == '__main__':
    main()
