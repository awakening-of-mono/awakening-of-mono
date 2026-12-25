"""The export guard: a game texture used as a preview image never leaves the modder's machine. No bpy here.

Blender's glTF export embeds every image a material uses. A material drawn with a game texture (aom_game_texture,
aom_game_overlay) uses the exported game image only as the modder's preview; the importer ignores that image, but a
.glb that a mod ships would carry it. strip_game_images rewrites the exported .glb so each such image is a flat 4x4
grey PNG, before the file is put where the mod is. check_no_game_images is the proof: no image left in the .glb
decodes to the pixels of any image in the exported game textures folder.
"""
import hashlib
import json
import os
import struct
import zlib

GLB_MAGIC, CHUNK_JSON, CHUNK_BIN = b"glTF", 0x4E4F534A, 0x004E4942


def _png(w, h, rgba):
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    raw = b"".join(b"\0" + bytes(rgba) * w for _ in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


PLACEHOLDER = _png(4, 4, (128, 128, 128, 255))


def read_glb(path):
    raw = open(path, "rb").read()
    if raw[:4] != GLB_MAGIC:
        raise ValueError("%s is not a binary glTF (.glb)" % path)
    jl, jt = struct.unpack_from("<II", raw, 12)
    if jt != CHUNK_JSON:
        raise ValueError("%s: the first chunk is not JSON" % path)
    j = json.loads(raw[20:20 + jl])
    o = 20 + jl
    binc = b""
    if o < len(raw):
        bl, bt = struct.unpack_from("<II", raw, o)
        if bt != CHUNK_BIN:
            raise ValueError("%s: the second chunk is not BIN" % path)
        binc = raw[o + 8:o + 8 + bl]
    return j, binc


def write_glb(path, j, binc):
    js = json.dumps(j, separators=(",", ":")).encode("utf-8")
    js += b" " * (-len(js) % 4)
    binc = binc + b"\0" * (-len(binc) % 4)
    total = 12 + 8 + len(js) + (8 + len(binc) if binc else 0)
    out = GLB_MAGIC + struct.pack("<II", 2, total) + struct.pack("<II", len(js), CHUNK_JSON) + js
    if binc:
        out += struct.pack("<II", len(binc), CHUNK_BIN) + binc
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(out)
    os.replace(tmp, path)


def image_bytes(j, binc, i):
    im = j["images"][i]
    if "bufferView" not in im:
        return None
    bv = j["bufferViews"][im["bufferView"]]
    o = bv.get("byteOffset", 0)
    return binc[o:o + bv["byteLength"]]


def _relayout(j, binc, replace):
    """The BIN chunk again with bufferView v's bytes replaced by replace[v]; every view 4-byte aligned."""
    out = bytearray()
    for v, bv in enumerate(j.get("bufferViews", [])):
        if bv.get("buffer", 0) != 0:
            continue
        o = bv.get("byteOffset", 0)
        data = replace.get(v, binc[o:o + bv["byteLength"]])
        out += b"\0" * (-len(out) % 4)
        bv["byteOffset"] = len(out)
        bv["byteLength"] = len(data)
        out += data
    if j.get("buffers"):
        j["buffers"][0]["byteLength"] = len(out)
    return bytes(out)


def material_images(j, mat):
    """The image indices a material's textures name: {image: [slot, ...]}."""
    out = {}

    def add(ref, slot):
        if ref and "index" in ref:
            src = j["textures"][ref["index"]].get("source")
            if src is not None:
                out.setdefault(src, []).append(slot)
    pbr = mat.get("pbrMetallicRoughness") or {}
    add(pbr.get("baseColorTexture"), "baseColor")
    add(pbr.get("metallicRoughnessTexture"), "metallicRoughness")
    add(mat.get("normalTexture"), "normal")
    add(mat.get("occlusionTexture"), "occlusion")
    add(mat.get("emissiveTexture"), "emissive")
    return out


def game_preview_images(j, game_names=()):
    """Image indices that are game-texture previews: every image a material with aom_game_texture or
    aom_game_overlay draws as its base colour or occlusion, and every image named (or with a file name) in
    game_names. -> ({image: reason}, [(material, image) a plain material draws as its own texture])."""
    names = {n.lower() for n in game_names}
    found = {}
    for i, im in enumerate(j.get("images", [])):
        stem = os.path.splitext(os.path.basename(im.get("uri", "") or ""))[0].lower()
        for key in (im.get("name", "").lower(), stem):
            if key and key in names:
                found[i] = "named as the game texture %s" % key
    for mat in j.get("materials", []):
        ex = mat.get("extras") or {}
        gt, go = ex.get("aom_game_texture"), ex.get("aom_game_overlay")
        for img, slots in material_images(j, mat).items():
            if gt and "baseColor" in slots:
                found.setdefault(img, "the preview of %s (material %s)" % (gt, mat.get("name")))
            if go and "occlusion" in slots:
                found.setdefault(img, "the preview of %s (material %s)" % (go, mat.get("name")))
            if (gt or go) and img not in found:
                found[img] = "drawn by %s, a game-texture material" % mat.get("name")
    clash = []
    for mat in j.get("materials", []):
        ex = mat.get("extras") or {}
        for img, slots in material_images(j, mat).items():
            if img in found and "baseColor" in slots and not ex.get("aom_game_texture"):
                clash.append((mat.get("name"), j["images"][img].get("name", str(img))))
            elif img in found and "occlusion" in slots and ex.get("aom_overlay") and not ex.get("aom_game_overlay"):
                clash.append((mat.get("name"), j["images"][img].get("name", str(img))))
    return found, clash


def drop_extras(j, keys):
    """Removes extras keys (the add-on's own settings, which Blender exports as the armature's extras) everywhere.
    -> how many were removed."""
    n = 0
    for coll in ("nodes", "scenes", "meshes", "skins", "materials", "animations", "images", "textures"):
        for x in j.get(coll, []):
            ex = x.get("extras")
            if isinstance(ex, dict):
                for k in keys:
                    if k in ex:
                        del ex[k]
                        n += 1
                if not ex:
                    del x["extras"]
    return n


def strip_game_images(src, dst, game_names=(), private=("aom_colossus",)):
    """Write src's .glb to dst with every game preview image a flat placeholder and the add-on's own settings
    (`private` extras keys: they hold the modder's folders) dropped. Refuses (ValueError) when a material that is not
    drawn with a game texture uses such an image as its own: the importer would put the game's pixels into the mod.
    -> [(image name, reason)] replaced."""
    j, binc = read_glb(src)
    drop_extras(j, private)
    found, clash = game_preview_images(j, game_names)
    if clash:
        raise ValueError("these materials use a game texture's image as their own texture (it would go into the "
                         "mod): %s. Give them aom_game_texture instead, or an image of your own" % ", ".join(
                             "%s (%s)" % c for c in clash))
    replace, done = {}, []
    for i in sorted(found):
        im = j["images"][i]
        if "uri" in im:  # an external or data: image becomes an embedded placeholder
            im.pop("uri")
            j.setdefault("bufferViews", []).append({"buffer": 0, "byteOffset": 0, "byteLength": 0})
            im["bufferView"] = len(j["bufferViews"]) - 1
        replace[im["bufferView"]] = PLACEHOLDER
        im["mimeType"] = "image/png"
        im["name"] = "aom_placeholder_%d" % i
        done.append((i, found[i]))
    if replace:
        if not j.get("buffers"):
            j["buffers"] = [{"byteLength": 0}]
        binc = _relayout(j, binc, replace)
    write_glb(dst, j, binc)
    return done


def _pil():
    try:
        from PIL import Image
        return Image
    except ImportError:
        return None


def _pixel_key(Image, src):
    """(size, sha256 of the RGBA pixels) of an image file or bytes, or None when unreadable."""
    import io
    try:
        im = Image.open(io.BytesIO(src) if isinstance(src, bytes) else src)
        return im.size, hashlib.sha256(im.convert("RGBA").tobytes()).hexdigest()
    except Exception:  # noqa: BLE001 - an image Pillow cannot read matches nothing
        return None


def check_no_game_images(glb_path, textures_dir):
    """Every image embedded in glb_path against every PNG in textures_dir: by file bytes, and by decoded pixels
    when Pillow is present (only game images of an embedded image's size are decoded).
    -> (images checked, [(image index, game file)] matches, whether pixels were compared)."""
    j, binc = read_glb(glb_path)
    imgs = [image_bytes(j, binc, i) for i in range(len(j.get("images", [])))]
    files = []
    if textures_dir and os.path.isdir(textures_dir):
        files = sorted(os.path.join(textures_dir, fn) for fn in os.listdir(textures_dir) if fn.lower().endswith(".png"))
    want = {hashlib.sha256(d).hexdigest(): i for i, d in enumerate(imgs) if d is not None}
    hits = []
    for p in files:
        h = hashlib.sha256(open(p, "rb").read()).hexdigest()
        if h in want:
            hits.append((want[h], os.path.basename(p)))
    Image = _pil()
    if Image is None:
        return len(imgs), hits, not imgs
    keys = {}
    for i, d in enumerate(imgs):
        k = d is not None and _pixel_key(Image, d)
        if k:
            keys.setdefault(k, i)
    sizes = {k[0] for k in keys}
    for p in files:
        try:
            with Image.open(p) as im:
                if im.size not in sizes:
                    continue
        except Exception:  # noqa: BLE001
            continue
        k = _pixel_key(Image, p)
        if k in keys and (keys[k], os.path.basename(p)) not in hits:
            hits.append((keys[k], os.path.basename(p)))
    return len(imgs), hits, True
