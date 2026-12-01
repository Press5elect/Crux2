#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - the banner (1920x1080) for the repository, release pages and posts: the name CRUX2 as the
# console's pictures draw it (make-title-art.py's crux_name, Saira ExtraBold), what Crux2 is, the
# ARCADE 2x6 badge (Namco System 246 and 256) and the features. No version number: it does not
# go stale with a release.
#
#   python3 ps5/tools/make-banner.py [--out FILE]      (default docs/art/banner.png)
#
# Needs numpy and Pillow. Drawn at twice the size and scaled down.
import argparse
import importlib.util
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent.parent
spec = importlib.util.spec_from_file_location("title_art", Path(__file__).with_name("make-title-art.py"))
art = importlib.util.module_from_spec(spec)
spec.loader.exec_module(art)

S = 2                                   # drawn at twice the size
W, H = 1920 * S, 1080 * S
FONTS = ROOT / "ps5" / "package" / "resources" / "fonts"
SAIRA = FONTS / "Saira-ExtraBold.ttf"
ROBOTO = FONTS / "Roboto-Bold.ttf"
CREAM, ORANGE, GROUND = art.CREAM, art.ORANGE, art.GROUND


def ground() -> Image.Image:
    """Warm black, an orange light behind the name, the mark's stripes faint across the right."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    top, bottom = np.array([36.0, 26.0, 21.0]), np.array([14.0, 11.0, 9.0])
    v = (yy / H)[..., None]
    img = top * (1 - v) + bottom * v
    d = np.sqrt(((xx - W * 0.5) / (W * 0.42)) ** 2 + ((yy - H * 0.40) / (H * 0.46)) ** 2)
    img += (np.array([150.0, 60.0, 32.0]) - img) * (np.exp(-d * d * 1.4) * 0.55)[..., None]
    # thin diagonal bars, the mark's two cream lines repeated, fading towards the middle
    t = (xx + yy) / (26.0 * S)
    bars = (np.abs(((t + 0.5) % 1.0) - 0.5) < 0.07).astype(np.float32)
    fade = np.clip((np.abs(xx - W * 0.5) / (W * 0.5) - 0.35) * 1.6, 0.0, 1.0) * 0.045
    img += np.array(CREAM, dtype=np.float32) * (bars * fade)[..., None]
    rim = ((xx / W - 0.5) ** 2 + (yy / H - 0.5) ** 2) * 1.3
    img *= (1.0 - np.clip(rim, 0.0, 0.5))[..., None]
    img += np.random.default_rng(1994).uniform(-0.6, 0.6, size=(H, W, 1))
    return Image.fromarray(np.clip(np.round(img), 0, 255).astype(np.uint8), "RGB").convert("RGBA")


def text_box(face, text):
    box = face.getbbox(text)
    return box, box[2] - box[0], box[3] - box[1]


def centred(canvas, text, cx, top, face, fill, spacing=0.0):
    """Text centred on cx with extra letter spacing (a fraction of the size); returns its bottom."""
    size = face.size
    widths = [face.getlength(c) for c in text]
    total = sum(widths) + spacing * size * (len(text) - 1)
    box, _, h = text_box(face, text)
    draw = ImageDraw.Draw(canvas)
    x = cx - total / 2
    for c, w in zip(text, widths):
        draw.text((x, top - box[1]), c, font=face, fill=fill)
        x += w + spacing * size
    return top + h


def badge(canvas, cx, top):
    """ARCADE 2x6: an orange plate, ARCADE in the ground's black, 2x6 cream on a black plate inside it."""
    face = ImageFont.truetype(str(SAIRA), 66 * S)
    word, num = "ARCADE", "2x6"
    pad, gap, h = 34 * S, 22 * S, 104 * S
    bw, nw = face.getlength(word) + 0.08 * face.size * (len(word) - 1), face.getlength(num)
    inner = nw + 2 * pad * 0.8
    width = pad + bw + gap + inner + 12 * S
    left = cx - width / 2
    layer = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    r = 18 * S
    d.rounded_rectangle([left, top, left + width, top + h], r, fill=ORANGE + (255,))
    il = left + pad + bw + gap
    d.rounded_rectangle([il, top + 12 * S, left + width - 12 * S, top + h - 12 * S], r - 8 * S, fill=GROUND + (255,))
    shadow = layer.getchannel("A").filter(ImageFilter.GaussianBlur(14 * S))
    canvas.alpha_composite(Image.merge("RGBA", [Image.new("L", canvas.size, 0)] * 3 + [shadow.point(lambda a: a * 0.6)]), (0, 8 * S))
    canvas.alpha_composite(layer)
    mid = top + h / 2
    x = left + pad
    for c in word:
        d2 = ImageDraw.Draw(canvas)
        d2.text((x, mid), c, font=face, fill=GROUND + (255,), anchor="lm")
        x += face.getlength(c) + 0.08 * face.size
    ImageDraw.Draw(canvas).text((il + (left + width - 12 * S - il) / 2, mid), num, font=face, fill=CREAM + (255,), anchor="mm")
    return top + h


def draw() -> Image.Image:
    canvas = ground()
    name = art.crux_name(250 * S)
    left, top = int(W / 2 - name.size[0] / 2), int(190 * S)
    canvas = art.paste_with_shadow(canvas, name, left, top, name.size[1] / 10)
    y = top + name.size[1] + 40 * S

    y = centred(canvas, "PLAYSTATION 2 EMULATION FOR PS5", W / 2, y, ImageFont.truetype(str(SAIRA), 62 * S), CREAM + (255,), 0.06)
    y = badge(canvas, W / 2, y + 56 * S)

    feats = "4K   ·   FSR   ·   RADV   ·   BIG PICTURE   ·   SYSTEM 246 / 256"
    y = centred(canvas, feats, W / 2, y + 64 * S, ImageFont.truetype(str(ROBOTO), 34 * S), (243, 236, 228, 200), 0.04)

    # the foot: a hairline and the credit
    d = ImageDraw.Draw(canvas)
    d.line([(W / 2 - 60 * S, H - 128 * S), (W / 2 + 60 * S, H - 128 * S)], fill=ORANGE + (255,), width=3 * S)
    centred(canvas, "by Press5elect   —   github.com/Press5elect/Crux2", W / 2, H - 98 * S,
            ImageFont.truetype(str(ROBOTO), 30 * S), (243, 236, 228, 150), 0.02)
    return canvas.convert("RGB").resize((W // S, H // S), Image.LANCZOS)


def main() -> int:
    parser = argparse.ArgumentParser(description="Draw Crux2's banner.")
    parser.add_argument("--out", type=Path, default=ROOT / "docs" / "art" / "banner.png")
    args = parser.parse_args()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    draw().save(args.out, optimize=True)
    print(f"{args.out}: 1920x1080")
    return 0


if __name__ == "__main__":
    sys.exit(main())
