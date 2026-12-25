#!/usr/bin/env python3
"""Reads a PDB for tools/scan_package.py, and masks build machine folders in it for tools/package_windows.sh.

  python -I tools/pdb_paths.py <in.pdb> <out.pdb> [private folder ...]

/d1trimfile shortens only what the compiler writes: a PDB still names every object, library and command line by its full
path. mask() overwrites each letter of a private folder, or of any C:\\Users\\<name>, with an x, also inside the name the
compiler makes of a string literal (?_C@_...C?3?2Users?2<name>). The length stays, so every offset in the file holds and
DbgHelp finds the same names and lines. The compiler's command lines are cut into records at any letter, a folder's name
included, so mask() overwrites them whole. Blocks no stream uses, and the rest of each stream's
last block, can hold leftovers of an earlier link: mask() fills them with zeros.
"""
import re
import struct
import sys

# C:\Users\<name> inside a decorated name: ?3 is a colon, ?1 and ?2 are the slashes.
DECORATED = rb"[a-z]\?3(?:\?[12])+users(?:\?[12])+(?:\w|\?[459])+"
MAGIC = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"


def layout(data):
    """(block size, [(blocks, size) of each stream], blocks of the stream directory and its map)"""
    if not data.startswith(MAGIC):
        raise ValueError("not a PDB")
    size, _, count, dir_size, _, map_block = struct.unpack_from("<6I", data, 32)
    if size not in (512, 1024, 2048, 4096, 8192, 16384, 32768) or count * size != len(data):
        raise ValueError("a PDB of an unknown shape")
    dir_blocks = struct.unpack_from(f"<{-(-dir_size // size)}I", data, map_block * size)
    directory = b"".join(data[b * size:(b + 1) * size] for b in dir_blocks)[:dir_size]
    n, = struct.unpack_from("<I", directory)
    sizes = struct.unpack_from(f"<{n}I", directory, 4)
    at, streams = 4 + 4 * n, []
    for s in sizes:
        s = 0 if s == 0xFFFFFFFF else s
        k = -(-s // size)
        streams.append((struct.unpack_from(f"<{k}I", directory, at), s))
        at += 4 * k
    # The map of a big directory takes several blocks in a row.
    map_blocks = range(map_block, map_block + max(1, -(-4 * len(dir_blocks) // size)))
    return size, streams, {*dir_blocks, *map_blocks}


def streams(data):
    """Every stream in one piece: in the file, a string can be cut in two at the end of a block."""
    size, all_streams, _ = layout(data)
    return [b"".join(data[b * size:(b + 1) * size] for b in blocks)[:s] for blocks, s in all_streams]


def identity(data):
    """(GUID, age), which an exe's debug record repeats"""
    s = streams(data)
    return s[1][12:28], struct.unpack_from("<I", s[3], 8)[0]


def command_lines(ids):
    """(start, end) of each text of the compiler's build records in stream 4, the id stream"""
    if len(ids) < 20:
        return []
    _, at, first, _, length = struct.unpack_from("<5I", ids)
    end, records, wanted = at + length, [], []
    while at < end:
        size, kind = struct.unpack_from("<HH", ids, at)
        records.append((kind, at + 4, at + 2 + size))
        at += 2 + size
        if kind == 0x1603:  # LF_BUILDINFO: folder, tool, source, PDB, command line
            _, start, stop = records[-1]
            n, = struct.unpack_from("<H", ids, start)
            wanted += struct.unpack_from(f"<{n}I", ids, start + 2)
    texts, seen = [], set()
    while wanted:
        i = wanted.pop()
        if i < first or i in seen:
            continue
        seen.add(i)
        kind, start, stop = records[i - first]
        if kind == 0x1604:  # LF_SUBSTR_LIST
            n, = struct.unpack_from("<I", ids, start)
            wanted += struct.unpack_from(f"<{n}I", ids, start + 4)
        elif kind == 0x1605:  # LF_STRING_ID, the earlier pieces of its text and the last one
            wanted += struct.unpack_from("<I", ids, start)
            texts.append((start + 4, ids.index(b"\0", start + 4, stop)))
    return texts


def mask(data, folders):
    size, all_streams, used = layout(data)
    private = [re.escape(f.rstrip("/\\").encode()).replace(b"/", rb"[\\/]+") for f in folders]
    folder = re.compile(rb"(?:" + rb"|".join(private + [rb"[a-z]:[\\/]+users[\\/]+[^\\/\0\r\n\"]+"]) + rb")(?=[\\/\0\r\n\"; ])", re.I)

    decorated = re.compile(DECORATED, re.I)

    def hide(m):
        return m[0][:2] + re.sub(rb"[^\\/]", b"x", m[0][2:])

    def hide_decorated(m):
        return m[0][:3] + re.sub(rb"(\?\d)|\w", lambda c: c[1] or b"x", m[0][3:])

    out = bytearray(len(data))
    for b in {0, *used, *(b for i in range(0, len(data) // size, size) for b in (i + 1, i + 2) if b * size < len(data))}:
        out[b * size:(b + 1) * size] = data[b * size:(b + 1) * size]
    for number, ((blocks, _), stream) in enumerate(zip(all_streams, streams(data))):
        if number == 4:
            stream = bytearray(stream)
            for start, end in command_lines(stream):
                stream[start:end] = b"x" * (end - start)
        stream = decorated.sub(hide_decorated, folder.sub(hide, stream))
        for i, b in enumerate(blocks):
            part = stream[i * size:(i + 1) * size]
            out[b * size:b * size + len(part)] = part
    return bytes(out)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        masked = mask(f.read(), sys.argv[3:])
    with open(sys.argv[2], "wb") as f:
        f.write(masked)
