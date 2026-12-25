"""Write the APK's launcher icon resources into RES_DIR from tools/data/app_icon/awakening_of_mono.png, the image
the Windows exe and the Linux AppImage use. Run by tools/android/apk/build.sh; nothing it writes is committed.

  python tools/android/apk/make_launcher_icon.py RES_DIR

Legacy icons (mipmap-<dpi>/ic_launcher.png, 48dp) are the image as is. The adaptive icon (API 26+) puts the image
inside the 66dp safe zone of the 108dp foreground layer, so no launcher mask crops it, over a plain background of the
mean colour of the image's outer opaque ring (the stone rim).
"""

import os
import sys

from PIL import Image

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "app_icon", "awakening_of_mono.png")
SCALES = {"mdpi": 1.0, "hdpi": 1.5, "xhdpi": 2.0, "xxhdpi": 3.0, "xxxhdpi": 4.0}


def rim_colour(im):
    w, h = im.size
    cx, cy, r = (w - 1) / 2, (h - 1) / 2, min(w, h) / 2
    total, n = [0, 0, 0], 0
    for y in range(h):
        for x in range(w):
            px = im.getpixel((x, y))
            d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5
            if px[3] == 255 and 0.85 * r <= d <= 0.97 * r:
                total = [t + c for t, c in zip(total, px)]
                n += 1
    return "#%02X%02X%02X" % tuple(round(t / n) for t in total)


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(data)


def main(res):
    im = Image.open(SRC).convert("RGBA")
    for dpi, s in SCALES.items():
        d = os.path.join(res, "mipmap-" + dpi)
        os.makedirs(d, exist_ok=True)
        n = round(48 * s)
        im.resize((n, n), Image.LANCZOS).save(os.path.join(d, "ic_launcher.png"))
        layer, inner = round(108 * s), round(66 * s)
        fg = Image.new("RGBA", (layer, layer), (0, 0, 0, 0))
        fg.paste(im.resize((inner, inner), Image.LANCZOS), ((layer - inner) // 2,) * 2)
        fg.save(os.path.join(d, "ic_launcher_foreground.png"))
    write(os.path.join(res, "values", "ic_launcher.xml"),
          '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n'
          '    <color name="ic_launcher_background">%s</color>\n</resources>\n' % rim_colour(im))
    adaptive = ('<?xml version="1.0" encoding="utf-8"?>\n'
                '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
                '    <background android:drawable="@color/ic_launcher_background" />\n'
                '    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
                '</adaptive-icon>\n')
    write(os.path.join(res, "mipmap-anydpi-v26", "ic_launcher.xml"), adaptive)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: make_launcher_icon.py RES_DIR")
    main(sys.argv[1])
