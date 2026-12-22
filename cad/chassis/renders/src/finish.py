"""Crop the renders, add callouts, save them with transparent backgrounds.

    python finish.py [build_dir]

The hero is a PNG, the rest are WebP. The labelled shot comes out twice, with
callout colours for GitHub's light and dark themes.
"""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
B = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "build"
OUT = HERE / ".."
FONT = HERE / "../../../../hardware/scripts/silk/fonts/InterDisplay-ExtraBold.otf"
THEMES = dict(light=("#ffffff", "#1f2328"), dark=("#0d1117", "#f0f6fc"))   # page, text

LABELS = {
    "exploded": dict(size=36, left=["led", "battery", "rx", "esc", "wheel", "board"],
                     right=["switch", "liner", "motor", "bearing"], text=dict(
        led="heading led", rx="elrs receiver", battery="battery", esc="am32 dual esc", wheel="vytaflex wheels",
        board="control board of all awesomeness", switch="fingertech power sw", liner="tpu ear liners",
        motor="PBB D2822", bearing="bearing")),
}


def text_w(f, s):
    return f.getlength(s)


def annotate(im, name, theme):
    BG, FG = THEMES[theme]
    L = LABELS[name]
    A = {k: (x * im.width, (1 - y) * im.height) for k, (x, y) in json.loads((B / f"{name}.anchors.json").read_text()).items()}
    k = im.width / 2400
    f1 = ImageFont.truetype(str(FONT), int(L["size"] * k))
    d = ImageDraw.Draw(im)
    lw, r, pad = max(1, round(2.4 * k)), 6 * k, 60 * k

    def lead(p, q):
        d.line([p, q], fill=FG, width=lw)
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=FG, outline=BG, width=lw)

    for side in ("left", "right"):
        for n in L[side]:                               # lines stay level: to space labels out, move ANCHORS in render.py
            y = A[n][1]
            a = L["text"][n]
            w = text_w(f1, a)
            x = pad if side == "left" else im.width - pad - w
            lead(A[n], (x + w + 18 * k, y) if side == "left" else (x - 18 * k, y))
            d.text((x, y), a, font=f1, fill=FG, anchor="lm")


def save(im, name, fmt="webp"):
    kw = dict(optimize=True) if fmt == "png" else dict(quality=90, alpha_quality=100, method=6)
    im.save(OUT / f"{name}.{fmt}", **kw)
    print(name, im.size)


for src in sorted(B.glob("*.png")):
    im, name = Image.open(src).convert("RGBA"), src.stem
    if name in LABELS:
        for theme in THEMES:
            t = im.copy()
            annotate(t, name, theme)
            save(t, f"{name}-{theme}")
        continue
    im = im.crop(im.getchannel("A").getbbox())
    if name == "hero":
        im = im.resize((2000, round(im.height * 2000 / im.width)), Image.LANCZOS)
    save(im, name, "png" if name == "hero" else "webp")
