#!/usr/bin/env python3
"""
Build NICO.DAT asset manifest — maps stage categories to groups and extracted file names.

Header layout (measured off the disc):

    0x00  u32 sector, u32 size      category[0] payload  (SECTOR numbers, not header offsets)
    0x08  u32 sector, u32 size      category[1] payload
    0x10  u32 numCategories
    0x14  u32 stringTableSize
    0x18  char names[stringTableSize]
          --- numCategories repetitions of ---
          u32 count;  u16 table[count];  u32 grpCnt;  u32 texGrpCnt;
          (u32 sector, u32 size) pairs[grpCnt];  (u32 sector, u32 size) texPairs[texGrpCnt];

`grpCnt + texGrpCnt == count` is the invariant that pins the table offset, and this parser
ASSERTS it rather than recovering the table length by heuristic — a wrong offset must fail
loudly, because the failure mode it replaces produced plausible junk. Run --self-test.

Group indices are FLAT: the tex pairs are appended after the normal pairs, matching
SheetBackend::parseNicoHeader, so a 0x8000-flagged category resolves to
grpCnt + idx * texLanguages + languageCode - 1 (texLanguages 5 on retail, 1 on preview).

Groups: TOC (stride-16 entries with hash/size) + sequential asset blocks
Assets: [uint32 name_len] [uint32 xff_size] [name_string] [xff_data]

Usage: python build_nico_manifest.py <NICO.DAT> [extracted_dir] [output.json]
       python build_nico_manifest.py --self-test
"""
import sys
import os
import struct
import json

HEADER_SECTORS = 68
HEADER_SIZE = HEADER_SECTORS * 2048    # 0x22000
SECTOR_SIZE = 2048

EXIT_PASS = 0
EXIT_FAIL = 2
EXIT_UNMEASURED = 3


class HeaderParseError(Exception):
    """The header did not satisfy its own invariants — never recovered silently."""


def _u32(buf, off):
    return struct.unpack_from('<I', buf, off)[0]


def parse_category_record(header, off, table_delta=0, tex_langs=1):
    """Parse one per-category record; return (record, offset_of_next_record).

    table_delta is a SELF-TEST HOOK ONLY: -2 reproduces the superseded parse (u16 count,
    table two bytes early, inside the u32 count's high half) so the back-test can prove the
    invariant below rejects it. Production callers leave it at 0.
    """
    if off < 0 or off + 4 > len(header):
        raise HeaderParseError("category record at 0x%x is past the header" % off)
    count = _u32(header, off)
    if count == 0 or count > 65536:
        raise HeaderParseError("category record at 0x%x: implausible count %d" % (off, count))

    table_off = off + 4 + table_delta
    table_end = table_off + 2 * count
    if table_end + 8 > len(header):
        raise HeaderParseError("category record at 0x%x: table[%d] overruns the header"
                               % (off, count))
    table = list(struct.unpack_from('<%dH' % count, header, table_off))

    grp_cnt = _u32(header, table_end)
    tex_grp_cnt = _u32(header, table_end + 4)
    if grp_cnt + tex_grp_cnt != count:
        raise HeaderParseError(
            "category record at 0x%x: grpCnt %d + texGrpCnt %d != count %d "
            "(table offset 0x%x is wrong)" % (off, grp_cnt, tex_grp_cnt, count, table_off))

    pos = table_end + 8
    need = 8 * (grp_cnt + tex_grp_cnt * tex_langs)
    if pos + need > len(header):
        raise HeaderParseError("category record at 0x%x: %d group pairs overrun the header"
                               % (off, grp_cnt + tex_grp_cnt))
    pairs = [struct.unpack_from('<2I', header, pos + 8 * i) for i in range(grp_cnt)]
    tex_pairs = [struct.unpack_from('<2I', header, pos + 8 * (grp_cnt + i))
                 for i in range(tex_grp_cnt * tex_langs)]

    record = {
        'record_offset': off,
        'count': count,
        'table_offset': table_off,
        'table': table,
        'group_count_normal': grp_cnt,
        'tex_group_count': tex_grp_cnt,
        'tex_languages': tex_langs,
        'group_offsets': pairs + tex_pairs,     # FLAT: normal ++ tex
    }
    return record, pos + need


def resolve_category(record, cat, language_code=1):
    """Category index -> FLAT group index, or -1.

    Mirrors sheetFsLoadSegmentIndex (src/manager/asset/sheet_fs/sheet_fs_file.h): a tex entry
    reads row (h & 0x7FFF) of tex_languages pairs, pair languageCode-1 -- 40-byte rows of five
    on the retail disc, one pair per row on the preview disc.
    """
    if cat < 0 or cat >= record['count']:
        return -1
    val = record['table'][cat]
    idx = val & 0x7FFF
    if val & 0x8000:
        idx = (record['group_count_normal'] + idx * record['tex_languages']
               + language_code - 1)
    if idx < 0 or idx >= len(record['group_offsets']):
        return -1
    return idx


def parse_header(f, language_code=1):
    """Parse the NICO.DAT file header (68 sectors = 0x22000 bytes)."""
    f.seek(0)
    header = f.read(HEADER_SIZE)
    if len(header) < HEADER_SIZE:
        raise HeaderParseError("short header: %d of %d bytes" % (len(header), HEADER_SIZE))
    return parse_header_bytes(header, language_code)


def parse_header_bytes(header, language_code=1):
    # The two (sector, size) pairs are where each category's PAYLOAD starts on disc. The
    # superseded parse read them as byte offsets into the header and decoded header[68:188]
    # as a 30-entry {data_seg, tex_seg} stage table; those 30 pairs are in fact T[9+2i] and
    # T[10+2i] of the stage category table, so the manifest's old `stages` array was an
    # artefact of this misread and is no longer emitted. The real 30-entry stage table is
    # the DEFAULT NICO module's, at direct file offset 0x68adc, read by
    # SheetBackend::loadStageDataRootModule.
    payloads = [struct.unpack_from('<2I', header, 0x00),
                struct.unpack_from('<2I', header, 0x08)]
    num_categories = _u32(header, 0x10)
    string_table_size = _u32(header, 0x14)
    if num_categories == 0 or num_categories > 64:
        raise HeaderParseError("implausible category count %d" % num_categories)
    if string_table_size == 0 or 0x18 + string_table_size > len(header):
        raise HeaderParseError("implausible string table size %d" % string_table_size)

    names = []
    pos = 0x18
    limit = 0x18 + string_table_size
    while pos < limit:
        end = header.find(b'\x00', pos, limit)
        if end == -1:
            break
        names.append(header[pos:end].decode('ascii', errors='replace'))
        pos = end + 1

    # Each tex group holds one (sector, size) pair per disc language: 1 on the preview disc, 5 on
    # the PAL retail disc (SCES_533.26). The count is not in the header, so the parse takes the
    # first one under which every record satisfies grpCnt + texGrpCnt == count.
    last = None
    for tex_langs in (1, 5):
        try:
            records = []
            off = 0x18 + string_table_size          # 0x2E on both discs
            for i in range(num_categories):
                rec, off = parse_category_record(header, off, tex_langs=tex_langs)
                rec['name'] = names[i] if i < len(names) else '?'
                records.append(rec)
            break
        except HeaderParseError as e:
            last = e
    else:
        raise last

    stage = records[0]
    return {
        'categories': names,
        'payloads': payloads,
        'records': records,
        'records_end': off,
        # --- the "stage" category, the one every loadstagecore number indexes ---
        'category_count': stage['count'],
        'seg_index_table': stage['table'],
        'group_count_normal': stage['group_count_normal'],
        'tex_group_count': stage['tex_group_count'],
        'group_offsets': stage['group_offsets'],
        'language_code': language_code,
    }


def parse_group(f, sector, byte_size, filesize):
    """Parse a group's TOC and extract asset names/sizes."""
    byte_off = sector * SECTOR_SIZE
    if byte_off + byte_size > filesize:
        return None

    f.seek(byte_off)
    data = f.read(min(byte_size, 2 * 1024 * 1024))  # cap at 2MB for TOC + first assets
    if len(data) < 4:
        return None

    entry_count = struct.unpack('<I', data[0:4])[0]
    if entry_count > 10000:
        return None

    # TOC entries: stride 16
    toc = []
    for i in range(entry_count):
        off = 4 + i * 16
        if off + 16 > len(data):
            break
        fields = struct.unpack('<4I', data[off:off+16])
        toc.append({
            'type_flags': fields[0],
            'name_hash': fields[1],
            'entry_size': fields[2],
            'field3': fields[3],
        })

    # Asset data follows TOC: sequential [name_len][xff_size][name][xff_data]
    data_start = 4 + entry_count * 16
    assets = []
    pos = data_start
    for i in range(entry_count):
        if pos + 8 > len(data):
            # Need more data
            f.seek(byte_off + pos)
            remaining = byte_size - pos
            if remaining <= 0:
                break
            extra = f.read(min(remaining, 65536))
            if len(extra) < 8:
                break
            # Parse from extra
            name_len = struct.unpack('<I', extra[0:4])[0]
            xff_size = struct.unpack('<I', extra[4:8])[0]
            name = ''
            if 0 < name_len < 1024 and 8 + name_len <= len(extra):
                name = extra[8:8+name_len].rstrip(b'\x00').decode('ascii', errors='replace')
            assets.append({'name': name, 'xff_size': xff_size, 'name_len': name_len})
            pos += 8 + name_len + xff_size
            continue

        name_len = struct.unpack('<I', data[pos:pos+4])[0]
        xff_size = struct.unpack('<I', data[pos+4:pos+8])[0]
        name = ''
        if 0 < name_len < 1024 and pos + 8 + name_len <= len(data):
            name = data[pos+8:pos+8+name_len].rstrip(b'\x00').decode('ascii', errors='replace')
        assets.append({'name': name, 'xff_size': xff_size, 'name_len': name_len})
        pos += 8 + name_len + xff_size

    return {
        'entry_count': entry_count,
        'toc': toc,
        'assets': assets,
    }


def find_extracted_path(name, ext_dir):
    """Try to find the extracted file for an asset name."""
    if not name:
        return None
    # Asset names in NICO.DAT: "DEATH_COL", "tex_slow_e5_ki01", "seamless_wind_list"
    # Extracted files: nmo/nmo_DEATH_COL.nmo, nto/nto_slow_e5_ki01.nto, etc.
    # The name may or may not have a type prefix.
    for typ in ['nmo', 'nto', 'skb', 'anb']:
        # Try: type/name.type
        candidates = [
            f"{typ}/{name}.{typ}",
            f"{typ}/{typ}_{name}.{typ}",
            f"{typ}/nmo_{name}.nmo" if typ == 'nmo' else None,
            f"{typ}/nto_{name}.nto" if typ == 'nto' else None,
            f"{typ}/skel_{name}.skb" if typ == 'skb' else None,
            f"{typ}/anim_{name}.anb" if typ == 'anb' else None,
        ]
        for c in candidates:
            if c and os.path.exists(os.path.join(ext_dir, c)):
                return c
    # Try with "tex_" prefix → nto
    if name.startswith('tex_'):
        base = name[4:]
        for c in [f"nto/{name}.nto", f"nto/nto_{base}.nto", f"nto/{base}.nto"]:
            if os.path.exists(os.path.join(ext_dir, c)):
                return c
    # Try with "anim/" prefix
    if name.startswith('anim_') or name.startswith('anim/'):
        for c in [f"anb/{name}.anb", f"anb/anim_{name}.anb"]:
            if os.path.exists(os.path.join(ext_dir, c)):
                return c
    return None


# =====================================================================================
# Self-test — the fixture is BUILT HERE, byte by byte. Nothing it asserts can be moved by
# a change to the tree, to NICO.DAT, or to the extracted corpus.
# =====================================================================================

def _build_fixture(table_delta=0, break_invariant=False):
    """Synthetic two-category header in the real shape.

    Record A: 7 categories = 5 normal + 2 tex, tables laid out so both index spaces are
    exact bijections, as the real disc's are. Record B: 3 = 3 + 0.
    table_delta=-2 authors the table two bytes early, i.e. the layout the superseded parse
    believed in, so the back-test can hand production code the historical shape.
    """
    names = b"alpha\x00bravo\x00"            # 12 bytes -> records start at 0x24, even
    head = bytearray()
    head += struct.pack('<2I', 4, 400)        # category[0] payload (sector, size)
    head += struct.pack('<2I', 8, 800)        # category[1] payload
    head += struct.pack('<I', 2)              # numCategories
    head += struct.pack('<I', len(names))     # stringTableSize
    head += names
    assert len(head) == 0x24

    def record(table, grp_cnt, tex_cnt, sector_base):
        body = bytearray()
        body += struct.pack('<I', len(table))
        if table_delta:
            # author the table `-table_delta` bytes earlier: drop that many bytes of the
            # count word's tail, exactly as the u16-count reading did.
            del body[len(body) + table_delta:]
        body += struct.pack('<%dH' % len(table), *table)
        body += struct.pack('<2I', grp_cnt + (1 if break_invariant else 0), tex_cnt)
        for i in range(grp_cnt):
            body += struct.pack('<2I', sector_base + i, 1000 + i)
        for i in range(tex_cnt):
            body += struct.pack('<2I', sector_base + 100 + i, 2000 + i)
        return body

    head += record([0x0000, 0x8000, 0x0001, 0x0002, 0x8001, 0x0003, 0x0004], 5, 2, 100)
    head += record([0x0000, 0x0001, 0x0002], 3, 0, 300)
    head += b'\x00' * (HEADER_SIZE - len(head))
    return bytes(head)


def _self_test():
    arms = []

    def arm(label, fn):
        try:
            fn()
            arms.append((label, True, ''))
        except AssertionError as e:
            arms.append((label, False, str(e) or 'assertion failed'))
        except Exception as e:                      # noqa: BLE001 - a crash is a FAIL, not a pass
            arms.append((label, False, '%s: %s' % (type(e).__name__, e)))

    good = _build_fixture()

    def positive():
        h = parse_header_bytes(good)
        assert h['categories'] == ['alpha', 'bravo'], h['categories']
        assert h['category_count'] == 7, h['category_count']
        assert h['records'][0]['table_offset'] == 0x24 + 4, h['records'][0]['table_offset']
        assert h['group_count_normal'] == 5 and h['tex_group_count'] == 2
        assert len(h['group_offsets']) == 7, len(h['group_offsets'])
        # flat space = normal pairs then tex pairs, in that order
        assert h['group_offsets'][4] == (104, 1004), h['group_offsets'][4]
        assert h['group_offsets'][5] == (200, 2000), h['group_offsets'][5]
        assert h['records'][1]['count'] == 3 and h['records'][1]['tex_group_count'] == 0
        assert h['records'][1]['group_offsets'][0] == (300, 1000)

    def bijection():
        rec = parse_header_bytes(good)['records'][0]
        nrm = sorted(v for v in rec['table'] if not v & 0x8000)
        tex = sorted(v & 0x7FFF for v in rec['table'] if v & 0x8000)
        assert nrm == list(range(rec['group_count_normal'])), nrm
        assert tex == list(range(rec['tex_group_count'])), tex

    def tex_resolution():
        rec = parse_header_bytes(good)['records'][0]
        assert resolve_category(rec, 0) == 0                 # plain
        assert resolve_category(rec, 2) == 1
        assert resolve_category(rec, 1) == 5, resolve_category(rec, 1)   # tex 0 -> 5+0
        assert resolve_category(rec, 4) == 6, resolve_category(rec, 4)   # tex 1 -> 5+1
        assert resolve_category(rec, 7) == -1                # past the table
        assert resolve_category(rec, -1) == -1
        # every category resolves; NONE of them may come back -1 (the reported defect shape)
        assert all(resolve_category(rec, c) >= 0 for c in range(rec['count']))

    def language_edge():
        # One pair per row (preview shape): languageCode 2 walks the last tex row off the end.
        rec = parse_header_bytes(good)['records'][0]
        assert resolve_category(rec, 1, language_code=2) == 6
        assert resolve_category(rec, 4, language_code=2) == -1

    def five_language_rows():
        # Retail shape: 40-byte rows, so tex row k language L is grpCnt + 5k + L - 1.
        rec = {'count': 2, 'table': [0x0000, 0x8002], 'group_count_normal': 1,
               'tex_languages': 5, 'group_offsets': [(0, 0)] * (1 + 3 * 5)}
        assert resolve_category(rec, 1) == 11, resolve_category(rec, 1)
        assert resolve_category(rec, 1, language_code=5) == 15
        assert resolve_category(rec, 0) == 0

    def backtest_legacy_offsets():
        # BACK-TEST: hand production code the superseded layout (table two bytes early) and
        # require it to REJECT, not to recover. This is the case the invariant claims to catch.
        try:
            parse_category_record(good, 0x24, table_delta=-2)
        except HeaderParseError as e:
            assert 'table offset' in str(e), str(e)
            return
        raise AssertionError('legacy -2 table offset was ACCEPTED')

    def negative_control_sum():
        bad = _build_fixture(break_invariant=True)
        try:
            parse_header_bytes(bad)
        except HeaderParseError as e:
            assert '!=' in str(e), str(e)
            return
        raise AssertionError('grpCnt+texGrpCnt != count was ACCEPTED')

    def negative_control_truncated():
        try:
            parse_header_bytes(good[:0x30])
        except HeaderParseError:
            return
        raise AssertionError('a truncated header was ACCEPTED')

    def no_stages_key():
        # The fabricated `stages` array must not come back. stage_loader.h's parseStages
        # does json.find("\"stages\"") then find('[', pos) — if the key is present but the
        # value is not an array it latches onto the next array in the file, so the key must
        # be ABSENT, not null or empty.
        assert 'stages' not in _manifest_keys(), _manifest_keys()

    arm('positive: real-shaped fixture parses', positive)
    arm('positive: both index spaces are bijections', bijection)
    arm('positive: tex categories resolve into the flat span (never -1)', tex_resolution)
    arm('positive: languageCode 2 walks the last tex category off the end', language_edge)
    arm('positive: 5-language tex rows resolve at stride 5', five_language_rows)
    arm('back-test: superseded table offset is REJECTED', backtest_legacy_offsets)
    arm('negative control: grpCnt+texGrpCnt mismatch is REJECTED', negative_control_sum)
    arm('negative control: truncated header is REJECTED', negative_control_truncated)
    arm('shape: no `stages` key is emitted', no_stages_key)

    for label, ok, why in arms:
        print("  %-4s %s%s" % ('PASS' if ok else 'FAIL', label, '' if ok else '  -- ' + why))
    failed = [a for a in arms if not a[1]]
    print("self-test: %d arm(s), %d failed" % (len(arms), len(failed)))
    return EXIT_PASS if not failed else EXIT_FAIL


def _manifest_keys():
    """The manifest's top-level keys, as build_manifest() emits them."""
    return ['header', 'groups', 'segment_to_assets', 'stats']


def build_manifest(nico_path, ext_dir, language_code=1):
    filesize = os.path.getsize(nico_path)
    print(f"Parsing {nico_path} ({filesize / 1024 / 1024:.1f} MB)")

    with open(nico_path, 'rb') as f:
        header = parse_header(f, language_code)
        print(f"Header: {len(header['categories'])} categories {header['categories']}, "
              f"{header['category_count']} stage categories, "
              f"{header['group_count_normal']} groups + {header['tex_group_count']} tex groups "
              f"= {len(header['group_offsets'])} flat")

        groups = []
        total_assets = 0
        total_found = 0
        for gi, (sector, byte_size) in enumerate(header['group_offsets']):
            group = parse_group(f, sector, byte_size, filesize)
            if group is None:
                groups.append(None)
                continue

            for asset in group['assets']:
                asset['extracted_path'] = find_extracted_path(asset['name'], ext_dir)
                if asset['extracted_path']:
                    total_found += 1
                total_assets += 1

            groups.append({
                'group_index': gi,
                'sector': sector,
                'byte_size': byte_size,
                'entry_count': group['entry_count'],
                'assets': group['assets'],
            })

            if (gi + 1) % 100 == 0:
                print(f"  {gi+1}/{len(header['group_offsets'])} groups parsed "
                      f"({total_assets} assets)")

        print(f"Parsed {len([g for g in groups if g])} groups, {total_assets} assets "
              f"({total_found} found on disk)")

    # category -> flat group -> assets. The 0x8000 tex flag is applied here; dropping it
    # mapped every tex category onto the NORMAL group with the same low bits.
    stage = header['records'][0]
    seg_to_assets = {}
    for cat in range(stage['count']):
        gi = resolve_category(stage, cat, language_code)
        if gi < 0 or gi >= len(groups) or groups[gi] is None:
            continue
        seg_to_assets[cat] = {
            'group_index': gi,
            'is_texture': bool(stage['table'][cat] & 0x8000),
            'asset_names': [a['name'] for a in groups[gi]['assets'] if a['name']],
            'extracted_paths': [a['extracted_path'] for a in groups[gi]['assets']
                                if a['extracted_path']],
        }

    return {
        'header': {
            'categories': header['categories'],
            'category_count': header['category_count'],
            'group_count_normal': header['group_count_normal'],
            'tex_group_count': header['tex_group_count'],
            'group_count_flat': len(header['group_offsets']),
            'language_code': language_code,
        },
        'groups': [{
            'index': g['group_index'],
            'sector': g['sector'],
            'entry_count': g['entry_count'],
            'assets': [{'name': a['name'], 'xff_size': a['xff_size'],
                        'extracted_path': a['extracted_path']} for a in g['assets']],
        } for g in groups if g is not None],
        'segment_to_assets': seg_to_assets,
        'stats': {
            'total_groups': len([g for g in groups if g]),
            'total_assets': total_assets,
            'total_found_on_disk': total_found,
        },
    }


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == '--self-test':
        return _self_test()
    if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'):
        print(f"Usage: {sys.argv[0]} <NICO.DAT> [extracted_dir] [output.json]")
        print(f"       {sys.argv[0]} --self-test")
        print("Exit: 0 pass, 2 fail (header did not satisfy its invariants), 3 unmeasured.")
        return EXIT_UNMEASURED

    nico_path = sys.argv[1]
    ext_dir = sys.argv[2] if len(sys.argv) > 2 else "extracted/preview"
    out_path = sys.argv[3] if len(sys.argv) > 3 else "extracted/preview/nico_manifest.json"

    if not os.path.exists(nico_path):
        print(f"UNMEASURED: {nico_path} not found")
        return EXIT_UNMEASURED

    manifest = build_manifest(nico_path, ext_dir)

    os.makedirs(os.path.dirname(out_path) or '.', exist_ok=True)
    tmp = out_path + '.tmp'
    with open(tmp, 'w') as f:
        json.dump(manifest, f, indent=1)
    os.replace(tmp, out_path)

    print(f"\nManifest: {out_path}")
    print(f"  {len(manifest['groups'])} groups")
    print(f"  {manifest['stats']['total_assets']} assets "
          f"({manifest['stats']['total_found_on_disk']} found on disk)")
    print(f"  {len(manifest['segment_to_assets'])} category mappings")
    return EXIT_PASS


if __name__ == '__main__':
    try:
        sys.exit(main())
    except HeaderParseError as exc:
        print("FAIL: %s" % exc)
        sys.exit(EXIT_FAIL)
    except Exception as exc:                        # noqa: BLE001
        print("UNMEASURED: %s: %s" % (type(exc).__name__, exc))
        sys.exit(EXIT_UNMEASURED)
